#include "import/picture.h"

#include <algorithm>
#include <cstring>

#include "import/source.h"
#include "third_party/stb/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "third_party/stb/stb_image_write.h"

namespace reigns {

namespace {

uint8_t clamp8(int v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }

// Bloc ETC2 RGB 4x4 (8 octets, gros-boutiste) ; pixels rangés par colonnes. Format décrit dans la
// spécification OpenGL ES 3.0, annexe C.
void etc2Color(const uint8_t* s, uint8_t out[16][4]) {
  static const int mod[8][2] = {{2, 8}, {5, 17}, {9, 29}, {13, 42}, {18, 60}, {24, 80}, {33, 106}, {47, 183}};
  static const int dist[8] = {3, 6, 11, 16, 23, 32, 41, 64};
  // hi, lo : les deux moitiés du bloc ; bits(x, p, n) : n bits de x à partir du bit p
  const uint32_t hi = (uint32_t)s[0] << 24 | s[1] << 16 | s[2] << 8 | s[3];
  const uint32_t lo = (uint32_t)s[4] << 24 | s[5] << 16 | s[6] << 8 | s[7];
  auto bits = [](uint32_t x, int p, int n) { return (int)(x >> p & ((1u << n) - 1)); };
  auto index = [&](int i) { return bits(lo, i + 16, 1) << 1 | bits(lo, i, 1); };
  auto e4 = [](int v) { return v << 4 | v; };
  auto e5 = [](int v) { return v << 3 | v >> 2; };
  auto e6 = [](int v) { return v << 2 | v >> 4; };
  auto e7 = [](int v) { return v << 1 | v >> 6; };
  auto palette = [&](int c[4][3]) {
    for (int i = 0; i < 16; i++)
      for (int k = 0; k < 3; k++) out[i][k] = clamp8(c[index(i)][k]);
  };
  int base[2][3];
  if (hi & 2) {  // mode différentiel, ou modes T, H et plan quand une somme déborde
    int r = bits(hi, 27, 5), g = bits(hi, 19, 5), b = bits(hi, 11, 5);
    auto delta = [](int v) { return v & 4 ? v - 8 : v; };
    int r2 = r + delta(bits(hi, 24, 3)), g2 = g + delta(bits(hi, 16, 3)), b2 = b + delta(bits(hi, 8, 3));
    if (r2 < 0 || r2 > 31) {  // mode T
      int a[3] = {e4(bits(hi, 27, 2) << 2 | bits(hi, 24, 2)), e4(bits(hi, 20, 4)), e4(bits(hi, 16, 4))};
      int c[3] = {e4(bits(hi, 12, 4)), e4(bits(hi, 8, 4)), e4(bits(hi, 4, 4))};
      int d = dist[bits(hi, 2, 2) << 1 | bits(hi, 0, 1)], p[4][3];
      for (int k = 0; k < 3; k++) { p[0][k] = a[k]; p[1][k] = c[k] + d; p[2][k] = c[k]; p[3][k] = c[k] - d; }
      palette(p);
      return;
    }
    if (g2 < 0 || g2 > 31) {  // mode H
      int a[3] = {bits(hi, 27, 4), bits(hi, 24, 3) << 1 | bits(hi, 20, 1), bits(hi, 19, 1) << 3 | bits(hi, 15, 3)};
      int c[3] = {bits(hi, 11, 4), bits(hi, 7, 4), bits(hi, 3, 4)};
      int va = a[0] << 8 | a[1] << 4 | a[2], vc = c[0] << 8 | c[1] << 4 | c[2];
      int d = dist[bits(hi, 2, 1) << 2 | bits(hi, 0, 1) << 1 | (va >= vc ? 1 : 0)], p[4][3];
      for (int k = 0; k < 3; k++) {
        p[0][k] = e4(a[k]) + d; p[1][k] = e4(a[k]) - d;
        p[2][k] = e4(c[k]) + d; p[3][k] = e4(c[k]) - d;
      }
      palette(p);
      return;
    }
    if (b2 < 0 || b2 > 31) {  // mode plan : dégradé entre trois couleurs
      int o[3] = {e6(bits(hi, 25, 6)), e7(bits(hi, 24, 1) << 6 | bits(hi, 17, 6)),
                  e6(bits(hi, 16, 1) << 5 | bits(hi, 11, 2) << 3 | bits(hi, 7, 3))};
      int h[3] = {e6(bits(hi, 2, 5) << 1 | bits(hi, 0, 1)), e7(bits(lo, 25, 7)), e6(bits(lo, 19, 6))};
      int v[3] = {e6(bits(lo, 13, 6)), e7(bits(lo, 6, 7)), e6(bits(lo, 0, 6))};
      for (int x = 0; x < 4; x++)
        for (int y = 0; y < 4; y++)
          for (int k = 0; k < 3; k++)
            out[x * 4 + y][k] = clamp8((x * (h[k] - o[k]) + y * (v[k] - o[k]) + 4 * o[k] + 2) >> 2);
      return;
    }
    int a[3] = {r, g, b}, c[3] = {r2, g2, b2};
    for (int k = 0; k < 3; k++) { base[0][k] = e5(a[k]); base[1][k] = e5(c[k]); }
  } else {
    for (int k = 0; k < 3; k++) {
      base[0][k] = e4(bits(hi, 28 - 8 * k, 4));
      base[1][k] = e4(bits(hi, 24 - 8 * k, 4));
    }
  }
  const int table[2] = {bits(hi, 5, 3), bits(hi, 2, 3)};
  const bool flip = hi & 1;
  for (int i = 0; i < 16; i++) {
    int x = i >> 2, y = i & 3, half = flip ? y >> 1 : x >> 1, ix = index(i);
    int m = mod[table[half]][ix & 1] * (ix & 2 ? -1 : 1);
    for (int k = 0; k < 3; k++) out[i][k] = clamp8(base[half][k] + m);
  }
}

void eacAlpha(const uint8_t* s, uint8_t out[16][4]) {
  static const int8_t t[16][8] = {
      {-3, -6, -9, -15, 2, 5, 8, 14}, {-3, -7, -10, -13, 2, 6, 9, 12}, {-2, -5, -8, -13, 1, 4, 7, 12},
      {-2, -4, -6, -13, 1, 3, 5, 12}, {-3, -6, -8, -12, 2, 5, 7, 11},  {-3, -7, -9, -11, 2, 6, 8, 10},
      {-4, -7, -8, -11, 3, 6, 7, 10}, {-3, -5, -8, -11, 2, 4, 7, 10},  {-2, -6, -8, -10, 1, 5, 7, 9},
      {-2, -5, -8, -10, 1, 4, 7, 9},  {-2, -4, -8, -10, 1, 3, 7, 9},   {-2, -5, -7, -10, 1, 4, 6, 9},
      {-3, -4, -7, -10, 2, 3, 6, 9},  {-1, -2, -3, -10, 0, 1, 2, 9},   {-4, -6, -8, -9, 3, 5, 7, 8},
      {-3, -5, -7, -9, 2, 4, 6, 8}};
  const int base = s[0], mul = s[1] >> 4;
  uint64_t bits = 0;
  for (int i = 2; i < 8; i++) bits = bits << 8 | s[i];
  for (int i = 0; i < 16; i++) out[i][3] = clamp8(base + t[s[1] & 15][bits >> (45 - 3 * i) & 7] * mul);
}

}  // namespace

Picture decodeTexture(const std::string& data, int w, int h, int format) {
  Picture p;
  p.w = w;
  p.h = h;
  if (w <= 0 || h <= 0 || w > 4096 || h > 4096) throw ImportError(ImportError::Damaged, "dimensions d'une image");
  p.rgba.resize((size_t)w * h * 4);
  const uint8_t* s = (const uint8_t*)data.data();
  auto need = [&](size_t n) { if (data.size() < n) throw ImportError(ImportError::Damaged, "image incomplète"); };
  // les textures commencent par la ligne du bas
  auto at = [&](int x, int y) { return &p.rgba[((size_t)(h - 1 - y) * w + x) * 4]; };
  if (format == 3 || format == 4) {
    const int n = format;
    need((size_t)w * h * n);
    for (int y = 0; y < h; y++)
      for (int x = 0; x < w; x++, s += n) {
        uint8_t* o = at(x, y);
        o[0] = s[0]; o[1] = s[1]; o[2] = s[2]; o[3] = n == 4 ? s[3] : 255;
      }
  } else if (format == 47) {
    const int bw = (w + 3) / 4, bh = (h + 3) / 4;
    need((size_t)bw * bh * 16);
    uint8_t px[16][4];
    for (int by = 0; by < bh; by++)
      for (int bx = 0; bx < bw; bx++, s += 16) {
        eacAlpha(s, px);
        etc2Color(s + 8, px);
        for (int i = 0; i < 16; i++) {
          int x = bx * 4 + (i >> 2), y = by * 4 + (i & 3);
          if (x < w && y < h) std::memcpy(at(x, y), px[i], 4);
        }
      }
  } else {
    throw ImportError(ImportError::Damaged, "format d'image " + std::to_string(format));
  }
  return p;
}

Picture crop(const Picture& p, int x, int y, int w, int h) {
  Picture o;
  o.w = w;
  o.h = h;
  if (w <= 0 || h <= 0 || x < 0 || y < 0 || x + w > p.w || y + h > p.h)
    throw ImportError(ImportError::Damaged, "découpe d'une image");
  o.rgba.resize((size_t)w * h * 4);
  for (int r = 0; r < h; r++) std::memcpy(&o.rgba[(size_t)r * w * 4], &p.rgba[((size_t)(y + r) * p.w + x) * 4], (size_t)w * 4);
  return o;
}

std::string encodePng(const Picture& p) {
  int n = 0;
  unsigned char* d = stbi_write_png_to_mem(p.rgba.data(), p.w * 4, p.w, p.h, 4, &n);
  if (!d) throw ImportError(ImportError::Damaged, "écriture d'une image");
  std::string s((const char*)d, (size_t)n);
  std::free(d);
  return s;
}

Picture decodePng(const std::string& data) {
  Picture p;
  int n = 0;
  if (stbi_uc* px = stbi_load_from_memory((const stbi_uc*)data.data(), (int)data.size(), &p.w, &p.h, &n, 4)) {
    p.rgba.assign(px, px + (size_t)p.w * p.h * 4);
    stbi_image_free(px);
  } else {
    p.w = p.h = 0;
  }
  return p;
}

std::string indexedPng(int w, int h, const std::string& palette, const std::string& rows) {
  auto big = [](uint32_t v) { return std::string{(char)(v >> 24), (char)(v >> 16), (char)(v >> 8), (char)v}; };
  std::string out("\x89PNG\r\n\x1a\n", 8);
  auto chunk = [&](const std::string& body) {  // type sur quatre lettres, puis contenu
    out += big((uint32_t)body.size() - 4) + body + big(crc32Update(0, body.data(), body.size()));
  };
  chunk("IHDR" + big((uint32_t)w) + big((uint32_t)h) + std::string("\x08\x03\0\0\0", 5));
  chunk("PLTE" + palette);
  int n = 0;
  unsigned char* z = stbi_zlib_compress((unsigned char*)rows.data(), (int)rows.size(), &n, 8);
  if (!z) throw ImportError(ImportError::Damaged, "écriture d'une image");
  chunk("IDAT" + std::string((const char*)z, (size_t)n));
  std::free(z);
  chunk("IEND");
  return out;
}

}  // namespace reigns
