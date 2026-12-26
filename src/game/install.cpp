#include "game/install.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "import/prepare.h"
#include "import/source.h"
#include "third_party/stb/stb_truetype.h"

namespace reigns {

namespace {

const uint32_t kTitle = 0xD8C078FF, kText = 0xFBF6D0FF, kSoft = 0xA99F86FF;
const Color kBack{0, 0, 0, 1};
const int kLeft = 64, kWidth = 430;  // colonne de texte ; les cartes occupent la droite de l'écran
const float kBarTop = 452;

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

// Images et police tirées du jeu dès qu'elles existent ; avant, dessin livré avec le programme.
void InstallScreen::theme() {
  const std::string made = dataDir + Prepare::kScreen;
  Texture t = gfx.loadPng(made);
  gameArt_ = t.id != 0;
  art_ = gameArt_ ? t : gfx.loadPng(appDir + "/fond.png");
  font_ = gameArt_ ? readFile(dataDir + Prepare::kTitleFont) : "";
  if (font_.empty()) font_ = readFile(appDir + "/police.ttf");
}

void InstallScreen::draw(float progress, bool text) {
  if (!art_.id) theme();
  gfx.beginFrame(kBack);
  const float W = (float)gfx.screenW, H = (float)gfx.screenH;
  if (art_.id) quad(art_.id, 0, 0, W, H, 0xFFFFFFFF);
  if (text && page_.id) quad(page_.id, 0, 0, W, H, 0xFFFFFFFF);
  if (progress >= 0) {
    const float x0 = kLeft, x1 = kLeft + 300, y1 = H - kBarTop, y0 = y1 - 10;
    quad(0, x0 - 2, y0 - 2, x1 + 2, y1 + 2, 0xBCA866FF);
    quad(0, x0, y0, x1, y1, 0x1E0F05FF);
    quad(0, x0, y0, x0 + (x1 - x0) * std::min(1.0f, progress), y1, 0xFFED14FF);
  }
  gfx.endFrame();
}

void InstallScreen::loading(float progress) { draw(progress, false); }

// Compose la colonne de texte dans une image de la taille de l'écran ; les lignes trop longues sont coupées aux espaces.
void InstallScreen::compose(const std::vector<Line>& lines) {
  if (!art_.id) theme();
  const int W = gfx.screenW, H = gfx.screenH;
  std::vector<uint8_t> px((size_t)W * H * 4, 0);
  stbtt_fontinfo font;
  const unsigned char* ttf = (const unsigned char*)font_.data();
  if (!font_.empty() && stbtt_InitFont(&font, ttf, stbtt_GetFontOffsetForIndex(ttf, 0))) {
    auto each = [&](const std::string& s, float k, const std::function<void(int, float)>& glyph) {
      float x = 0;
      for (size_t i = 0; i < s.size();) {
        int cp = nextChar(s, i), adv, lsb;
        if (glyph) glyph(cp, x);
        stbtt_GetCodepointHMetrics(&font, cp, &adv, &lsb);
        x += k * adv;
      }
      return x;
    };
    std::vector<Line> rows;
    float height = 0;
    for (auto& l : lines) {
      const float k = stbtt_ScaleForMappingEmToPixels(&font, l.size);
      std::string row;
      float gap = l.gap;
      auto flush = [&] {
        rows.push_back({row, l.size, l.color, gap});
        height += gap + l.size * 1.3f;
        row.clear();
        gap = 0;
      };
      for (size_t i = 0; i < l.text.size();) {
        size_t e = l.text.find(' ', i);
        if (e == std::string::npos) e = l.text.size();
        const std::string word = l.text.substr(i, e - i);
        if (!row.empty() && each(row + " " + word, k, nullptr) > kWidth) flush();
        row += (row.empty() ? "" : " ") + word;
        i = e + 1;
      }
      flush();
    }
    // sous le logo du jeu quand il est affiché, sinon au milieu de la hauteur
    float top = gameArt_ ? 226 : (H - height) * 0.5f;
    for (auto& l : rows) {
      top += l.gap;
      const float k = stbtt_ScaleForMappingEmToPixels(&font, l.size), base = std::round(top + l.size);
      each(l.text, k, [&](int cp, float x) {
        x += kLeft;
        int w, h, ox, oy;
        unsigned char* bmp = stbtt_GetCodepointBitmapSubpixel(&font, k, k, x - std::floor(x), 0, cp, &w, &h, &ox, &oy);
        if (!bmp) return;
        for (int r = 0; r < h; r++)
          for (int c = 0; c < w; c++) {
            int X = (int)std::floor(x) + ox + c, Y = (int)base + oy + r;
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
    auto preparing = [&] {
      compose({{t("Préparation du jeu", "Preparing the game"), 26, kTitle, 0},
               {t("Vos données sont lues dans votre APK. Cette étape n'a lieu qu'une seule fois.",
                  "Your data is being read from your APK. This only happens once."), 18, kText, 14},
               {t("N'éteignez pas la console.", "Do not turn off the console."), 18, kSoft, 10}});
    };
    preparing();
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
      draw(v, true);
      swap();
      if (stayAwake) stayAwake();
    };
    p.artReady = [&] { theme(); preparing(); };
    std::vector<Line> page;
    auto say = [&](const std::string& s, float gap = 6) { page.push_back({s, 18, kText, gap}); };
    try {
      p.run();
      prepared = true;
      return true;
    } catch (const ImportError& e) {
      if (log) log("erreur " + std::to_string((int)e.kind) + " " + e.detail);
      switch (e.kind) {
        case ImportError::NoApk:
          page.push_back({t("Il manque l'APK du jeu", "The game's APK is missing"), 26, kTitle, 0});
          say(t("Ce portage ne contient pas le jeu. Copiez l'APK de votre exemplaire de Reigns (Android, version 2.0.88) dans :",
                "This port does not contain the game. Copy the APK of your own copy of Reigns (Android, version 2.0.88) to:"), 14);
          page.push_back({userDir + "/", 22, kTitle, 10});
          break;
        case ImportError::NotReigns:
          page.push_back({t("Cet APK n'est pas celui de Reigns", "This is not the Reigns APK"), 26, kTitle, 0});
          say(e.detail, 14);
          say(t("Il faut l'APK Android de Reigns, version 2.0.88.", "The Android APK of Reigns, version 2.0.88, is required."));
          break;
        case ImportError::WrongVersion:
          page.push_back({t("Mauvaise version du jeu", "Wrong version of the game"), 26, kTitle, 0});
          say(t("Version trouvée : ", "Version found: ") + e.detail, 14);
          say(t("Version nécessaire : ", "Version required: ") + Prepare::kVersion);
          break;
        case ImportError::Damaged:
          page.push_back({t("L'APK est incomplet ou modifié", "The APK is incomplete or altered"), 26, kTitle, 0});
          say(t("Copiez-le de nouveau, puis réessayez.", "Copy it again, then retry."), 14);
          page.push_back({e.detail, 16, kSoft, 10});
          break;
        case ImportError::NoSpace:
          page.push_back({t("Il n'y a plus assez de place", "Not enough free space"), 26, kTitle, 0});
          say(t("Libérez au moins ", "Free at least ") + e.detail + t(" Mo sur la carte mémoire.", " MB on the memory card."), 14);
          break;
        case ImportError::WriteFailed:
          page.push_back({t("Écriture impossible", "Cannot write the data"), 26, kTitle, 0});
          say(t("La carte mémoire est pleine ou illisible.", "The memory card is full or unreadable."), 14);
          break;
      }
    } catch (const std::exception& e) {  // mémoire insuffisante, données inattendues
      if (log) log(std::string("erreur ") + e.what());
      page.push_back({t("La préparation a échoué", "The preparation failed"), 26, kTitle, 0});
      page.push_back({e.what(), 16, kSoft, 14});
    }
    page.push_back({t("Croix : réessayer   Rond : quitter", "Cross: retry   Circle: quit"), 18, kSoft, 30});
    compose(page);
    for (Button b = None; b != Retry;) {
      draw(-1, true);
      swap();
      b = waitButton();
      if (b == Quit) return false;
    }
  }
}

}  // namespace reigns
