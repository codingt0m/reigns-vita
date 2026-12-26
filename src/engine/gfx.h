// Rendu : OpenGL à pipeline fixe (vitaGL), tableaux client,
// transformations faites sur le processeur. Projection perspective identique à la caméra Unity de la
// scène (champ vertical 60°, plans 0,3–1000) ; le canvas « Screen Space - Camera » est placé à 100 unités.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace reigns {

struct Color {
  float r = 1, g = 1, b = 1, a = 1;
  Color operator*(const Color& o) const { return {r * o.r, g * o.g, b * o.b, a * o.a}; }
  bool operator==(const Color& o) const { return r == o.r && g == o.g && b == o.b && a == o.a; }
};

struct Vec3 { float x = 0, y = 0, z = 0; };

// Matrice 4x4 colonne-major (convention OpenGL / Unity Matrix4x4)
struct Mat4 {
  float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
  static Mat4 trs(float tx, float ty, float tz, float qx, float qy, float qz, float qw, float sx, float sy, float sz);
  Mat4 operator*(const Mat4& o) const;
  Vec3 apply(float x, float y, float z) const {
    return {m[0] * x + m[4] * y + m[8] * z + m[12], m[1] * x + m[5] * y + m[9] * z + m[13],
            m[2] * x + m[6] * y + m[10] * z + m[14]};
  }
};

struct Texture {
  unsigned id = 0;
  int w = 0, h = 0;
};

struct Vtx {
  float x, y, z;
  float u, v;
  uint8_t r, g, b, a;
};

class Gfx {
 public:
  int screenW = 960, screenH = 544;
  void init(int w, int h);
  void beginFrame(const Color& clear);
  void endFrame();
  Texture loadPng(const std::string& path);
  Texture createRgba(int w, int h, const uint8_t* px);
  void updateRgba(const Texture& t, int x, int y, int w, int h, const uint8_t* px);
  unsigned white() const { return white_; }
  // triangles en coordonnées caméra (x droite, y haut, z profondeur positive)
  void draw(unsigned tex, const Vtx* v, size_t nv, const uint16_t* idx, size_t ni);
  void flush();
  // masques uGUI (pochoir) : le dessin du graphique du masque incrémente le niveau
  int stencilLevel = 0;
  void beginMaskWrite(bool showGraphic);  // le graphique suivant écrit le pochoir (incrément)
  void endMaskWrite();
  void beginMaskPop();     // décrément
  void endMaskPop();
  void setScissor(bool on, int x, int y, int w, int h);
  void readPixels(std::vector<uint8_t>& rgba);
  bool colorWrite = true;

 private:
  unsigned white_ = 0;
  unsigned curTex_ = 0;
  std::vector<Vtx> vb_;
  std::vector<uint16_t> ib_;
  void applyStencil();
};

}  // namespace reigns
