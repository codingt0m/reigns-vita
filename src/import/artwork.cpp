#include "import/artwork.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace reigns {

namespace {

// Image dessinée trois fois plus grande dans chaque sens, puis réduite : bords lissés, sans couture entre triangles.
class Canvas {
 public:
  Canvas(int w, int h, uint32_t rgb) : w_(w), h_(h), px_((size_t)w * h * kS * kS * 3) {
    for (size_t i = 0; i < px_.size(); i += 3)
      for (int k = 0; k < 3; k++) px_[i + k] = (uint8_t)(rgb >> (16 - 8 * k));
  }

  // Dessin centré en (cx, cy), de largeur donnée, tourné de angle degrés dans le sens des aiguilles d'une montre
  void draw(const Drawing& d, float cx, float cy, float width, float angle = 0) {
    if (d.xy.size() < 2) return;
    float x0 = d.xy[0], x1 = x0, y0 = d.xy[1], y1 = y0;
    for (size_t i = 0; i + 1 < d.xy.size(); i += 2) {
      x0 = std::min(x0, d.xy[i]); x1 = std::max(x1, d.xy[i]);
      y0 = std::min(y0, d.xy[i + 1]); y1 = std::max(y1, d.xy[i + 1]);
    }
    if (x1 <= x0) return;
    const float k = width / (x1 - x0) * kS, c = std::cos(angle * 3.14159265f / 180), s = std::sin(angle * 3.14159265f / 180);
    std::vector<Point> p(d.xy.size() / 2);
    for (size_t i = 0; i < p.size(); i++) {
      float x = (d.xy[2 * i] - (x0 + x1) / 2) * k, y = -(d.xy[2 * i + 1] - (y0 + y1) / 2) * k;
      p[i].x = cx * kS + x * c - y * s;
      p[i].y = cy * kS + x * s + y * c;
      for (int q = 0; q < 4; q++) p[i].c[q] = d.rgba[4 * i + q];
    }
    for (size_t i = 0; i + 2 < d.idx.size(); i += 3) triangle(p[d.idx[i]], p[d.idx[i + 1]], p[d.idx[i + 2]]);
  }

  Picture finish() const {
    Picture o;
    o.w = w_;
    o.h = h_;
    o.rgba.resize((size_t)w_ * h_ * 4);
    for (int y = 0; y < h_; y++)
      for (int x = 0; x < w_; x++) {
        int sum[3] = {0, 0, 0};
        for (int j = 0; j < kS; j++) {
          const uint8_t* s = &px_[(((size_t)y * kS + j) * w_ * kS + (size_t)x * kS) * 3];
          for (int i = 0; i < kS * 3; i++) sum[i % 3] += s[i];
        }
        uint8_t* d = &o.rgba[((size_t)y * w_ + x) * 4];
        for (int k = 0; k < 3; k++) d[k] = (uint8_t)((sum[k] + kS * kS / 2) / (kS * kS));
        d[3] = 255;
      }
    return o;
  }

 private:
  static const int kS = 3;
  struct Point { float x, y, c[4]; };
  int w_, h_;
  std::vector<uint8_t> px_;

  void triangle(const Point& a, const Point& b, const Point& c) {
    const int W = w_ * kS, H = h_ * kS;
    const Point* e[3][2] = {{&a, &b}, {&b, &c}, {&c, &a}};
    int from = std::max(0, (int)std::ceil(std::min({a.y, b.y, c.y}) - 0.5f));
    int to = std::min(H - 1, (int)std::ceil(std::max({a.y, b.y, c.y}) - 0.5f) - 1);
    for (int y = from; y <= to; y++) {
      Point cut[2];
      int n = 0;
      const float yc = y + 0.5f;
      for (auto& s : e) {
        const Point *p = s[0], *q = s[1];
        if ((p->y <= yc) == (q->y <= yc) || n == 2) continue;
        float t = (yc - p->y) / (q->y - p->y);
        cut[n].x = p->x + (q->x - p->x) * t;
        for (int k = 0; k < 4; k++) cut[n].c[k] = p->c[k] + (q->c[k] - p->c[k]) * t;
        n++;
      }
      if (n < 2) continue;
      if (cut[0].x > cut[1].x) std::swap(cut[0], cut[1]);
      int x0 = std::max(0, (int)std::ceil(cut[0].x - 0.5f)), x1 = std::min(W - 1, (int)std::ceil(cut[1].x - 0.5f) - 1);
      if (x0 > x1) continue;
      bool flat = cut[0].c[3] > 254.5f && cut[1].c[3] > 254.5f;
      for (int k = 0; k < 3; k++) flat = flat && std::fabs(cut[0].c[k] - cut[1].c[k]) < 0.5f;
      if (flat) {  // aplat opaque : le cas courant
        const uint8_t v[3] = {(uint8_t)(cut[0].c[0] + 0.5f), (uint8_t)(cut[0].c[1] + 0.5f), (uint8_t)(cut[0].c[2] + 0.5f)};
        uint8_t* d = &px_[((size_t)y * W + x0) * 3];
        for (int x = x0; x <= x1; x++, d += 3) { d[0] = v[0]; d[1] = v[1]; d[2] = v[2]; }
        continue;
      }
      const float len = std::max(1e-6f, cut[1].x - cut[0].x);
      for (int x = x0; x <= x1; x++) {
        const float t = (x + 0.5f - cut[0].x) / len;
        float v[4];
        for (int k = 0; k < 4; k++) v[k] = cut[0].c[k] + (cut[1].c[k] - cut[0].c[k]) * t;
        uint8_t* d = &px_[((size_t)y * W + x) * 3];
        for (int k = 0; k < 3; k++) d[k] = (uint8_t)(d[k] + (v[k] - d[k]) * v[3] / 255 + 0.5f);
      }
    }
  }
};

const uint32_t kDark = 0x1E0F05;

}  // namespace

Picture Artwork::screen() const {
  Canvas c(960, 544, 0x000000);
  c.draw(night, 480, 272, 962);
  c.draw(back, 700, 282, 330, -9);
  c.draw(stag, 726, 274, 340, 4);
  c.draw(logo, 214, 128, 300);
  return c.finish();
}

Picture Artwork::bubble() const {
  Canvas c(840, 500, 0x000000);
  c.draw(night, 420, 250, 864);
  c.draw(back, 684, 262, 226, -9);
  c.draw(stag, 700, 256, 232, 4);
  c.draw(logo, 142, 250, 226);
  return c.finish();
}

Picture Artwork::gate() const {
  Canvas c(280, 158, kDark);
  c.draw(logo, 140, 79, 236);
  return c.finish();
}

Picture Artwork::bubbleIcon() const {
  if (!icon.w || !icon.h) {
    Canvas c(128, 128, kDark);
    c.draw(stag, 64, 64, 128);
    return c.finish();
  }
  Picture o;
  o.w = o.h = 128;
  o.rgba.resize(128 * 128 * 4);
  const int n = 4;  // moyenne de 16 points par pixel, sur fond noir
  for (int y = 0; y < 128; y++)
    for (int x = 0; x < 128; x++) {
      float sum[3] = {0, 0, 0};
      for (int j = 0; j < n * n; j++) {
        int u = std::min(icon.w - 1, (int)((x + (j % n + 0.5f) / n) * icon.w / 128));
        int v = std::min(icon.h - 1, (int)((y + (j / n + 0.5f) / n) * icon.h / 128));
        const uint8_t* s = &icon.rgba[((size_t)v * icon.w + u) * 4];
        for (int k = 0; k < 3; k++) sum[k] += s[k] * s[3] / 255.0f;
      }
      for (int k = 0; k < 3; k++) o.rgba[(y * 128 + x) * 4 + k] = (uint8_t)(sum[k] / (n * n) + 0.5f);
      o.rgba[(y * 128 + x) * 4 + 3] = 255;
    }
  return o;
}

std::string encodeIndexedPng(const Picture& p) {
  struct Shade { uint8_t c[3]; uint32_t count; };
  std::map<uint32_t, uint32_t> count;
  const size_t n = (size_t)p.w * p.h;
  auto rgb = [&](size_t i) { return (uint32_t)p.rgba[4 * i] << 16 | (uint32_t)p.rgba[4 * i + 1] << 8 | p.rgba[4 * i + 2]; };
  for (size_t i = 0; i < n;) {  // par suites de pixels identiques
    const uint32_t c = rgb(i);
    size_t e = i + 1;
    while (e < n && rgb(e) == c) e++;
    count[c] += (uint32_t)(e - i);
    i = e;
  }
  std::vector<Shade> all;
  for (auto& kv : count) all.push_back({{(uint8_t)(kv.first >> 16), (uint8_t)(kv.first >> 8), (uint8_t)kv.first}, kv.second});
  // coupes médianes : la boîte la plus étendue, pondérée par ses pixels, est partagée jusqu'à 256 couleurs
  struct Box { size_t from, to; int axis; double weight; };
  auto measure = [&](size_t from, size_t to) {
    Box b{from, to, 0, 0};
    int range = -1;
    double pixels = 0;
    for (size_t i = from; i < to; i++) pixels += all[i].count;
    for (int k = 0; k < 3; k++) {
      int lo = 255, hi = 0;
      for (size_t i = from; i < to; i++) { lo = std::min(lo, (int)all[i].c[k]); hi = std::max(hi, (int)all[i].c[k]); }
      if (hi - lo > range) { range = hi - lo; b.axis = k; }
    }
    b.weight = to - from > 1 ? range * std::sqrt(pixels) : 0;
    return b;
  };
  std::vector<Box> boxes{measure(0, all.size())};
  while (boxes.size() < 256) {
    auto it = std::max_element(boxes.begin(), boxes.end(), [](const Box& a, const Box& b) { return a.weight < b.weight; });
    if (it->weight <= 0) break;
    Box b = *it;
    std::sort(all.begin() + (long)b.from, all.begin() + (long)b.to,
              [&](const Shade& x, const Shade& y) { return x.c[b.axis] < y.c[b.axis]; });
    double half = 0, seen = 0;
    for (size_t i = b.from; i < b.to; i++) half += all[i].count;
    size_t cut = b.from;
    while (cut + 2 < b.to && seen + all[cut].count < half / 2) seen += all[cut++].count;
    cut++;
    *it = measure(b.from, cut);
    boxes.push_back(measure(cut, b.to));
  }
  std::string palette;
  std::map<uint32_t, uint8_t> index;
  for (size_t b = 0; b < boxes.size(); b++) {
    double sum[3] = {0, 0, 0}, total = 0;
    for (size_t i = boxes[b].from; i < boxes[b].to; i++) {
      for (int k = 0; k < 3; k++) sum[k] += (double)all[i].c[k] * all[i].count;
      total += all[i].count;
      index[(uint32_t)all[i].c[0] << 16 | (uint32_t)all[i].c[1] << 8 | all[i].c[2]] = (uint8_t)b;
    }
    for (double s : sum) palette += (char)(uint8_t)(s / total + 0.5);
  }
  std::string rows;
  rows.reserve(n + (size_t)p.h);
  uint32_t last = rgb(0);
  char lastIndex = (char)index[last];
  for (int y = 0; y < p.h; y++) {
    rows += '\0';
    for (int x = 0; x < p.w; x++) {
      const uint32_t c = rgb((size_t)y * p.w + x);
      if (c != last) { last = c; lastIndex = (char)index[c]; }
      rows += lastIndex;
    }
  }
  return indexedPng(p.w, p.h, palette, rows);
}

}  // namespace reigns
