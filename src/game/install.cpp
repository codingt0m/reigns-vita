#include "game/install.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "import/prepare.h"
#include "import/source.h"
#include "third_party/stb/stb_truetype.h"

namespace reigns {

namespace {

const uint32_t kTitle = 0xE9C46AFF, kText = 0xF1E9DAFF, kSoft = 0xB5A894FF;
const Color kBack{0.090f, 0.067f, 0.082f, 1};

std::string readFile(const std::string& path) {
  std::string s;
  if (FILE* f = std::fopen(path.c_str(), "rb")) {
    char b[8192];
    for (size_t n; (n = std::fread(b, 1, sizeof b, f)) > 0;) s.append(b, n);
    std::fclose(f);
  }
  return s;
}

int nextChar(const std::string& s, size_t& i) {  // UTF-8 : un ou deux octets suffisent au français et à l'anglais
  unsigned char c = (unsigned char)s[i++];
  if (c < 0x80) return c;
  int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1, cp = c & (0x3F >> n);
  while (n-- && i < s.size()) cp = cp << 6 | ((unsigned char)s[i++] & 0x3F);
  return cp;
}

}  // namespace

void InstallScreen::quad(unsigned tex, float x0, float y0, float x1, float y1, uint32_t c) {
  // plan du canvas (z = 100) : demi-hauteur 100·tan 30°, coordonnées en pixels depuis le bas à gauche
  const float hh = 100.0f * 0.57735027f, hw = hh * gfx.screenW / gfx.screenH;
  auto X = [&](float px) { return (px / gfx.screenW * 2 - 1) * hw; };
  auto Y = [&](float py) { return (py / gfx.screenH * 2 - 1) * hh; };
  uint8_t r = c >> 24, g = c >> 16 & 255, b = c >> 8 & 255, a = c & 255;
  Vtx v[4] = {{X(x0), Y(y0), 100, 0, 0, r, g, b, a}, {X(x1), Y(y0), 100, 1, 0, r, g, b, a},
              {X(x1), Y(y1), 100, 1, 1, r, g, b, a}, {X(x0), Y(y1), 100, 0, 1, r, g, b, a}};
  const uint16_t idx[6] = {0, 1, 2, 0, 2, 3};
  gfx.draw(tex, v, 4, idx, 6);
}

void InstallScreen::draw(const Texture& background, float progress) {
  gfx.beginFrame(kBack);
  if (background.id) quad(background.id, 0, 0, (float)gfx.screenW, (float)gfx.screenH, 0xFFFFFFFF);
  if (progress >= 0) {
    const float w = 360, x0 = (gfx.screenW - w) * 0.5f, y0 = 60, h = 6;
    quad(0, x0, y0, x0 + w, y0 + h, 0xF1E9DA30);
    quad(0, x0, y0, x0 + w * std::min(1.0f, progress), y0 + h, kTitle);
  }
  gfx.endFrame();
}

void InstallScreen::loading(float progress) {
  if (!art_.id) art_ = gfx.loadPng(appDir + "/chargement.png");
  draw(art_, progress);
}

// Compose une page de texte centrée, une ligne par entrée, dans une image de la taille de l'écran.
void InstallScreen::compose(const std::vector<Line>& lines) {
  const int W = gfx.screenW, H = gfx.screenH;
  std::vector<uint8_t> px((size_t)W * H * 4, 0);
  if (font_.empty()) font_ = readFile(appDir + "/police.ttf");
  stbtt_fontinfo font;
  const unsigned char* ttf = (const unsigned char*)font_.data();
  if (!font_.empty() && stbtt_InitFont(&font, ttf, stbtt_GetFontOffsetForIndex(ttf, 0))) {
    float height = 0;
    for (auto& l : lines) height += l.size * 1.3f + l.gap;
    float top = (H - height) * 0.45f;
    for (auto& l : lines) {
      top += l.gap;
      const float k = stbtt_ScaleForMappingEmToPixels(&font, l.size);
      auto each = [&](const std::function<void(int, float)>& glyph) {
        float x = 0;
        int prev = 0;
        for (size_t i = 0; i < l.text.size();) {
          int cp = nextChar(l.text, i), adv, lsb;
          if (prev) x += k * stbtt_GetCodepointKernAdvance(&font, prev, cp);
          glyph(cp, x);
          stbtt_GetCodepointHMetrics(&font, cp, &adv, &lsb);
          x += k * adv;
          prev = cp;
        }
        return x;
      };
      const float x0 = (W - each([](int, float) {})) * 0.5f, base = std::round(top + l.size);
      each([&](int cp, float x) {
        int w, h, ox, oy;
        unsigned char* bmp = stbtt_GetCodepointBitmapSubpixel(&font, k, k, x0 + x - std::floor(x0 + x), 0, cp, &w, &h, &ox, &oy);
        if (!bmp) return;
        for (int r = 0; r < h; r++)
          for (int c = 0; c < w; c++) {
            int X = (int)std::floor(x0 + x) + ox + c, Y = (int)base + oy + r;
            if (X < 0 || Y < 0 || X >= W || Y >= H) continue;
            uint8_t* p = &px[((size_t)(H - 1 - Y) * W + X) * 4];  // image rangée de bas en haut
            for (int n = 0; n < 3; n++) p[n] = (uint8_t)(l.color >> (24 - 8 * n));
            p[3] = std::max(p[3], bmp[r * w + c]);
          }
        stbtt_FreeBitmap(bmp, nullptr);
      });
      top += l.size * 1.3f;
    }
  }
  if (page_.id) gfx.updateRgba(page_, 0, 0, W, H, px.data());
  else page_ = gfx.createRgba(W, H, px.data());
}

bool InstallScreen::run() {
  if (Prepare::ready(dataDir)) return true;
  auto t = [&](const char* fr, const char* en) { return std::string(french ? fr : en); };
  for (;;) {
    compose({{t("Préparation du jeu", "Preparing the game"), 40, kTitle, 0},
             {t("Vos données sont lues dans votre APK.", "Your data is being read from your APK."), 24, kText, 18},
             {t("Cette étape n'a lieu qu'une seule fois. N'éteignez pas la console.",
                "This only happens once. Do not turn off the console."), 24, kText, 4}});
    Prepare p;
    p.apkDir = userDir;
    p.outDir = dataDir;
    p.setupFile = appDir + "/vorbis-setup.bin";
    p.freeSpace = freeSpace;
    p.log = log;
    float shown = -1;
    p.progress = [&](float v) {
      if (v < 1 && v - shown < 0.004f) return;  // au plus 250 images pour toute la préparation
      shown = v;
      draw(page_, v);
      swap();
      if (stayAwake) stayAwake();
    };
    std::vector<Line> page;
    auto say = [&](const std::string& s, float gap = 4) { page.push_back({s, 24, kText, gap}); };
    try {
      p.run();
      return true;
    } catch (const ImportError& e) {
      if (log) log("erreur " + std::to_string((int)e.kind) + " " + e.detail);
      switch (e.kind) {
        case ImportError::NoApk:
          page.push_back({t("Il manque l'APK du jeu", "The game's APK is missing"), 40, kTitle, 0});
          say(t("Ce portage ne contient pas le jeu. Copiez l'APK de votre exemplaire",
                "This port does not contain the game. Copy the APK of your own copy"), 18);
          say(t("de Reigns (Android, version 2.0.88) dans le dossier :", "of Reigns (Android, version 2.0.88) to this folder:"));
          page.push_back({userDir + "/", 26, kTitle, 10});
          break;
        case ImportError::NotReigns:
          page.push_back({t("Cet APK n'est pas celui de Reigns", "This is not the Reigns APK"), 40, kTitle, 0});
          say(e.detail, 18);
          say(t("Il faut l'APK Android de Reigns, version 2.0.88.", "The Android APK of Reigns, version 2.0.88, is required."));
          break;
        case ImportError::WrongVersion:
          page.push_back({t("Mauvaise version du jeu", "Wrong version of the game"), 40, kTitle, 0});
          say(t("Version trouvée : ", "Version found: ") + e.detail, 18);
          say(t("Version nécessaire : ", "Version required: ") + Prepare::kVersion);
          break;
        case ImportError::Damaged:
          page.push_back({t("L'APK est incomplet ou modifié", "The APK is incomplete or altered"), 40, kTitle, 0});
          say(t("Copiez-le de nouveau, puis réessayez.", "Copy it again, then retry."), 18);
          page.push_back({e.detail, 20, kSoft, 8});
          break;
        case ImportError::NoSpace:
          page.push_back({t("Il n'y a plus assez de place", "Not enough free space"), 40, kTitle, 0});
          say(t("Libérez au moins ", "Free at least ") + e.detail + t(" Mo sur la carte mémoire.", " MB on the memory card."), 18);
          break;
        case ImportError::WriteFailed:
          page.push_back({t("Écriture impossible", "Cannot write the data"), 40, kTitle, 0});
          say(t("La carte mémoire est pleine ou illisible.", "The memory card is full or unreadable."), 18);
          break;
      }
    } catch (const std::exception& e) {  // mémoire insuffisante, données inattendues
      if (log) log(std::string("erreur ") + e.what());
      page.push_back({t("La préparation a échoué", "The preparation failed"), 40, kTitle, 0});
      page.push_back({e.what(), 20, kSoft, 18});
    }
    page.push_back({t("Croix : réessayer     Rond : quitter", "Cross: retry     Circle: quit"), 24, kSoft, 34});
    compose(page);
    for (Button b = None; b != Retry;) {
      draw(page_, -1);
      swap();
      b = waitButton();
      if (b == Quit) return false;
    }
  }
}

}  // namespace reigns
