#include "engine/text.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <tuple>

#define STB_TRUETYPE_IMPLEMENTATION
#include "third_party/stb/stb_truetype.h"

namespace reigns {

FontFace::~FontFace() = default;

bool FontFace::hasGlyph(unsigned cp) const { return stbtt_FindGlyphIndex(info.get(), (int)cp) != 0; }

FontFace* TextEngine::font(const std::string& key) {
  auto it = fonts_.find(key);
  if (it != fonts_.end()) return it->second.get();
  const Json& j = assets->info(key);
  if (j["type"].str() != "Font" || !j.has("file")) { fonts_[key] = nullptr; return nullptr; }
  std::unique_ptr<FontFace> f(new FontFace);
  f->key = key;
  f->name = j["name"].str();
  f->data = assets->readFile("ui/" + j["file"].str());
  f->info.reset(new stbtt_fontinfo);
  if (!stbtt_InitFont(f->info.get(), (const unsigned char*)f->data.data(),
                      stbtt_GetFontOffsetForIndex((const unsigned char*)f->data.data(), 0))) {
    fonts_[key] = nullptr;
    return nullptr;
  }
  f->unitySize = j["fontSize"].f(16);
  f->unityLineSpacing = j["lineSpacing"].f(f->unitySize);
  f->unityAscent = j["ascent"].f(f->unitySize * 0.8f);
  int asc, desc, gap;
  stbtt_GetFontVMetrics(f->info.get(), &asc, &desc, &gap);
  int unitsPerEm = 0;
  {
    // unitsPerEm : table head, octets 18-19
    const unsigned char* d = (const unsigned char*)f->data.data();
    int head = stbtt__find_table((unsigned char*)d, (stbtt_uint32)f->info->fontstart, "head");
    unitsPerEm = head ? (d[head + 18] << 8 | d[head + 19]) : 1000;
  }
  f->unitsPerEm = unitsPerEm;
  f->hhAscent = (float)asc / unitsPerEm;
  f->hhDescent = (float)-desc / unitsPerEm;
  FontFace* r = f.get();
  fonts_[key] = std::move(f);
  const Json& fb = j["fallbacks"];
  for (size_t k = 0; k < fb.size(); k++)
    if (!fb[k].isNull()) if (FontFace* ff = font(fb[k].str())) r->fallbacks.push_back(ff);
  return r;
}

const TextEngine::Glyph& TextEngine::glyph(FontFace* f, unsigned cp, int px) {
  auto key = std::make_tuple(f, cp, px);
  auto it = glyphs_.find(key);
  if (it != glyphs_.end()) return it->second;
  Glyph g{};
  float scale = stbtt_ScaleForMappingEmToPixels(f->info.get(), (float)px);
  int gi = stbtt_FindGlyphIndex(f->info.get(), (int)cp);
  int adv, lsb;
  stbtt_GetGlyphHMetrics(f->info.get(), gi, &adv, &lsb);
  g.adv = adv * scale;
  int x0, y0, x1, y1;
  stbtt_GetGlyphBitmapBox(f->info.get(), gi, scale, scale, &x0, &y0, &x1, &y1);
  g.w = x1 - x0;
  g.h = y1 - y0;
  g.xoff = x0;
  g.yoff = y0;
  if (g.w > 0 && g.h > 0) {
    const int S = 1024;
    if (pages_.empty() ||
        (pages_.back()->x + g.w + 2 > S && pages_.back()->y + pages_.back()->rowH + g.h + 2 > S)) {
      std::unique_ptr<Page> p(new Page);
      p->px.assign((size_t)S * S * 4, 0);
      for (size_t k = 0; k < p->px.size(); k += 4) p->px[k] = p->px[k + 1] = p->px[k + 2] = 255;
      p->tex = gfx->createRgba(S, S, p->px.data());
      pages_.push_back(std::move(p));
    }
    Page* p = pages_.back().get();
    if (p->x + g.w + 2 > S) { p->x = 0; p->y += p->rowH + 2; p->rowH = 0; }
    if (p->y + g.h + 2 > S) {
      std::unique_ptr<Page> np(new Page);
      np->px.assign((size_t)S * S * 4, 0);
      for (size_t k = 0; k < np->px.size(); k += 4) np->px[k] = np->px[k + 1] = np->px[k + 2] = 255;
      np->tex = gfx->createRgba(S, S, np->px.data());
      pages_.push_back(std::move(np));
      p = pages_.back().get();
    }
    std::vector<unsigned char> bm((size_t)g.w * g.h);
    stbtt_MakeGlyphBitmap(f->info.get(), bm.data(), g.w, g.h, g.w, scale, scale, gi);
    // la texture est stockée de bas en haut (v=0 en bas) : on écrit la ligne 0 du glyphe en haut
    for (int yy = 0; yy < g.h; yy++)
      for (int xx = 0; xx < g.w; xx++)
        p->px[((size_t)(p->y + (g.h - 1 - yy)) * S + p->x + xx) * 4 + 3] = bm[(size_t)yy * g.w + xx];
    g.tex = p->tex.id;
    g.u0 = (float)p->x / S;
    g.u1 = (float)(p->x + g.w) / S;
    g.v0 = (float)p->y / S;            // bas du glyphe
    g.v1 = (float)(p->y + g.h) / S;    // haut du glyphe
    // lignes modifiées de la page : seules celles-ci sont renvoyées au GPU
    if (!p->dirty) { p->dy0 = p->y; p->dy1 = p->y + g.h; }
    else { p->dy0 = std::min(p->dy0, p->y); p->dy1 = std::max(p->dy1, p->y + g.h); }
    p->x += g.w + 2;
    if (g.h > p->rowH) p->rowH = g.h;
    p->dirty = true;
  }
  return glyphs_[key] = g;
}

FontFace* TextEngine::faceFor(FontFace* f, unsigned cp) {
  auto it = f->faceOf.find(cp);
  if (it != f->faceOf.end()) return it->second;
  FontFace* r = f;
  if (!f->hasGlyph(cp))
    for (FontFace* fb : f->fallbacks) if (fb->hasGlyph(cp)) { r = fb; break; }
  f->faceOf[cp] = r;
  return r;
}

float TextEngine::advancePx(FontFace* f, unsigned cp, int px) {
  auto it = f->advUnits.find(cp);
  int adv;
  if (it != f->advUnits.end()) adv = it->second;
  else {
    int lsb;
    stbtt_GetGlyphHMetrics(f->info.get(), stbtt_FindGlyphIndex(f->info.get(), (int)cp), &adv, &lsb);
    f->advUnits[cp] = adv;
  }
  return adv * stbtt_ScaleForMappingEmToPixels(f->info.get(), (float)px);  // calcul identique à glyph()
}

void TextEngine::upload() {
  for (auto& p : pages_)
    if (p->dirty) {
      int h = p->dy1 - p->dy0;
      gfx->updateRgba(p->tex, 0, p->dy0, 1024, h, p->px.data() + (size_t)p->dy0 * 1024 * 4);
      p->dirty = false;
    }
}

namespace {

struct Ch {
  unsigned cp;
  int size;
  bool bold, italic;
  Color color;
};

unsigned nextCp(const std::string& s, size_t& i) {
  unsigned char c = (unsigned char)s[i];
  unsigned cp;
  int n;
  if (c < 0x80) { cp = c; n = 1; }
  else if ((c >> 5) == 6) { cp = c & 0x1F; n = 2; }
  else if ((c >> 4) == 14) { cp = c & 0x0F; n = 3; }
  else { cp = c & 0x07; n = 4; }
  for (int k = 1; k < n && i + k < s.size(); k++) cp = (cp << 6) | ((unsigned char)s[i + k] & 0x3F);
  i += n;
  return cp;
}

bool parseColor(const std::string& v, Color& c) {
  static const std::map<std::string, unsigned> names = {
      {"black", 0x000000ff}, {"blue", 0x0000ffff}, {"brown", 0xa52a2aff}, {"cyan", 0x00ffffff},
      {"green", 0x008000ff}, {"grey", 0x808080ff}, {"lime", 0x00ff00ff}, {"magenta", 0xff00ffff},
      {"orange", 0xffa500ff}, {"purple", 0x800080ff}, {"red", 0xff0000ff}, {"white", 0xffffffff},
      {"yellow", 0xffff00ff}};
  unsigned u;
  if (!v.empty() && v[0] == '#') {
    std::string h = v.substr(1);
    if (h.size() == 6) h += "ff";
    if (h.size() != 8) return false;
    u = (unsigned)std::strtoul(h.c_str(), nullptr, 16);
  } else {
    auto it = names.find(v);
    if (it == names.end()) return false;
    u = it->second;
  }
  c = {((u >> 24) & 255) / 255.f, ((u >> 16) & 255) / 255.f, ((u >> 8) & 255) / 255.f, (u & 255) / 255.f};
  return true;
}

// Décode le texte enrichi (balises reconnues par uGUI ; une balise inconnue reste du texte)
std::vector<Ch> decode(const std::string& s, const TextSettings& st, int size) {
  std::vector<Ch> out;
  std::vector<int> sizes{size};
  std::vector<Color> colors{st.color};
  int bold = (st.style & 1) ? 1 : 0, italic = (st.style & 2) ? 1 : 0;
  size_t i = 0;
  while (i < s.size()) {
    if (st.richText && s[i] == '<') {
      size_t e = s.find('>', i);
      if (e != std::string::npos) {
        std::string tag = s.substr(i + 1, e - i - 1);
        bool ok = true;
        if (tag == "b") bold++;
        else if (tag == "/b") bold = bold > 0 ? bold - 1 : 0;
        else if (tag == "i") italic++;
        else if (tag == "/i") italic = italic > 0 ? italic - 1 : 0;
        else if (tag.compare(0, 6, "color=") == 0) {
          Color c;
          std::string v = tag.substr(6);
          if (!v.empty() && v[0] == '"') v = v.substr(1, v.size() - 2);
          if (parseColor(v, c)) colors.push_back(c); else ok = false;
        } else if (tag == "/color") { if (colors.size() > 1) colors.pop_back(); }
        else if (tag.compare(0, 5, "size=") == 0) sizes.push_back(std::atoi(tag.c_str() + 5));
        else if (tag == "/size") { if (sizes.size() > 1) sizes.pop_back(); }
        else ok = false;
        if (ok) { i = e + 1; continue; }
      }
    }
    unsigned cp = nextCp(s, i);
    if (cp == '\r') continue;
    out.push_back({cp, sizes.back(), bold > 0, italic > 0, colors.back()});
  }
  return out;
}

bool isCjk(unsigned cp) {
  return (cp >= 0x3000 && cp <= 0x9FFF) || (cp >= 0xAC00 && cp <= 0xD7AF) || (cp >= 0xF900 && cp <= 0xFAFF) ||
         (cp >= 0xFF00 && cp <= 0xFFEF);
}

}  // namespace

void TextEngine::generate(const std::string& text, const TextSettings& st0, float rx, float ry, float rw, float rh,
                          float pixelScale, std::vector<TextQuad>& out, int* usedSize) {
  out.clear();
  if (!st0.font || text.empty()) return;
  TextSettings st = st0;
  int size = st.fontSize;
  int tryMax = st.bestFit ? st.maxSize : size, tryMin = st.bestFit ? st.minSize : size;
  // texte décodé une fois (taille 0 = taille essayée) ; les tailles essayées ne font que mesurer, seule la
  // taille retenue est rastérisée
  const std::vector<Ch> chars = decode(text, st, 0);
  FontFace* f = st.font;
  std::vector<FontFace*> faces(chars.size());
  for (size_t k = 0; k < chars.size(); k++) faces[k] = faceFor(f, chars[k].cp);
  auto pxOf = [&](int s) { int p = (int)std::lround(s * pixelScale); return p < 1 ? 1 : p; };
  std::vector<float> adv(chars.size());
  for (int sz = tryMax; sz >= tryMin; sz--) {
    std::vector<TextQuad> quads;
    auto sizeOf = [&](const Ch& c) { return c.size ? c.size : sz; };
    for (size_t k = 0; k < chars.size(); k++)
      adv[k] = chars[k].cp == '\n' ? 0.0f : advancePx(faces[k], chars[k].cp, pxOf(sizeOf(chars[k]))) / pixelScale;
    auto advance = [&](size_t k) -> float { return adv[k]; };
    float lineH = f->unityLineSpacing / f->unitySize * sz * st.lineSpacing;
    // découpage en lignes
    struct Line { size_t b, e; float w; };
    std::vector<Line> lines;
    size_t i = 0, n = chars.size();
    bool wrap = st.hOverflow == 0;
    bool overflowH = false;
    while (i <= n) {
      size_t start = i;
      float w = 0;
      size_t lastBreak = std::string::npos;
      float wAtBreak = 0;
      while (i < n && chars[i].cp != '\n') {
        float a = advance(i);
        if (wrap && w + a > rw + 0.001f && i > start) {
          if (chars[i].cp == ' ') { break; }
          if (lastBreak != std::string::npos) { i = lastBreak; w = wAtBreak; }
          else if (!isCjk(chars[i].cp)) overflowH = true;
          break;
        }
        w += a;
        i++;
        if (i < n && (chars[i].cp == ' ' || isCjk(chars[i].cp) || isCjk(chars[i - 1].cp))) { lastBreak = i; wAtBreak = w; }
      }
      // retire les espaces de fin de ligne
      size_t e = i;
      float we = w;
      while (e > start && chars[e - 1].cp == ' ') { e--; we -= advance(e); }
      lines.push_back({start, e, we});
      if (i < n && chars[i].cp == '\n') i++;
      else if (i < n && chars[i].cp == ' ') { while (i < n && chars[i].cp == ' ') i++; }
      else if (i >= n) break;
    }
    float asc = f->unityAscent / f->unitySize * sz;
    float desc = f->hhDescent * sz;
    size_t keep = lines.size();
    if (st.vOverflow == 0) {
      keep = 0;
      while (keep < lines.size() && keep * lineH + asc + desc <= rh + 0.5f) keep++;
    }
    bool fits = keep == lines.size() && !overflowH;
    if (st.bestFit && !fits && sz > tryMin) continue;
    lines.resize(keep);
    float blockH = lines.empty() ? 0 : (lines.size() - 1) * lineH + asc + desc;
    int va = st.alignment / 3, ha = st.alignment % 3;
    float top = ry + rh;
    if (va == 1) top = ry + rh * 0.5f + blockH * 0.5f;
    else if (va == 2) top = ry + blockH;
    for (size_t l = 0; l < lines.size(); l++) {
      float x = rx;
      if (ha == 1) x = rx + (rw - lines[l].w) * 0.5f;
      else if (ha == 2) x = rx + rw - lines[l].w;
      // alignement sur les pixels (TextGenerator arrondit l'origine)
      x = std::round(x * pixelScale) / pixelScale;
      float base = top - asc - l * lineH;
      base = std::round(base * pixelScale) / pixelScale;
      for (size_t k = lines[l].b; k < lines[l].e; k++) {
        const Ch& c = chars[k];
        const Glyph& g = glyph(faces[k], c.cp, pxOf(sizeOf(c)));
        if (g.w > 0 && g.h > 0) {
          TextQuad q;
          q.x0 = x + g.xoff / pixelScale;
          q.x1 = q.x0 + g.w / pixelScale;
          q.y1 = base - g.yoff / pixelScale;
          q.y0 = q.y1 - g.h / pixelScale;
          q.u0 = g.u0; q.u1 = g.u1; q.v0 = g.v0; q.v1 = g.v1;
          q.skew = c.italic ? 0.207f * (q.y1 - base) : 0;
          q.color = c.color;
          q.tex = g.tex;
          quads.push_back(q);
          if (c.bold) {
            TextQuad b = q;
            b.x0 += 1 / pixelScale;
            b.x1 += 1 / pixelScale;
            quads.push_back(b);
          }
        }
        x += g.adv / pixelScale;
      }
    }
    out.swap(quads);
    if (usedSize) *usedSize = sz;
    break;
  }
  // envoi au GPU : TextEngine::upload, une fois par image avant les dessins
}

float TextEngine::preferredWidth(const std::string& text, const TextSettings& st, float pixelScale) {
  if (!st.font) return 0;
  std::vector<Ch> chars = decode(text, st, st.fontSize);
  float best = 0, w = 0;
  for (auto& c : chars) {
    if (c.cp == '\n') { best = std::max(best, w); w = 0; continue; }
    int px = (int)std::lround(c.size * pixelScale);
    w += advancePx(faceFor(st.font, c.cp), c.cp, px < 1 ? 1 : px) / pixelScale;
  }
  return std::max(best, w);
}

}  // namespace reigns
