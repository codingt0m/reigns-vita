#include "engine/gfx.h"

#include <cmath>
#include <cstring>

#if defined(PLATFORM_VITA)
#include <vitaGL.h>
#else
#include <SDL2/SDL_opengl.h>
#endif

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "third_party/stb/stb_image.h"

namespace reigns {

Mat4 Mat4::trs(float tx, float ty, float tz, float qx, float qy, float qz, float qw, float sx, float sy, float sz) {
  Mat4 r;
  float xx = qx * qx, yy = qy * qy, zz = qz * qz, xy = qx * qy, xz = qx * qz, yz = qy * qz, wx = qw * qx,
        wy = qw * qy, wz = qw * qz;
  r.m[0] = (1 - 2 * (yy + zz)) * sx; r.m[1] = 2 * (xy + wz) * sx;       r.m[2] = 2 * (xz - wy) * sx;
  r.m[4] = 2 * (xy - wz) * sy;       r.m[5] = (1 - 2 * (xx + zz)) * sy; r.m[6] = 2 * (yz + wx) * sy;
  r.m[8] = 2 * (xz + wy) * sz;       r.m[9] = 2 * (yz - wx) * sz;       r.m[10] = (1 - 2 * (xx + yy)) * sz;
  r.m[12] = tx; r.m[13] = ty; r.m[14] = tz;
  return r;
}

Mat4 Mat4::operator*(const Mat4& o) const {
  Mat4 r;
  for (int c = 0; c < 4; c++)
    for (int rr = 0; rr < 4; rr++) {
      float s = 0;
      for (int k = 0; k < 4; k++) s += m[k * 4 + rr] * o.m[c * 4 + k];
      r.m[c * 4 + rr] = s;
    }
  return r;
}

void Gfx::init(int w, int h) {
  screenW = w;
  screenH = h;
  uint8_t px[4] = {255, 255, 255, 255};
  white_ = createRgba(1, 1, px).id;
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glEnable(GL_TEXTURE_2D);
  glEnableClientState(GL_VERTEX_ARRAY);
  glEnableClientState(GL_TEXTURE_COORD_ARRAY);
  glEnableClientState(GL_COLOR_ARRAY);
  glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
}

void Gfx::beginFrame(const Color& c) {
  glViewport(0, 0, screenW, screenH);
  glClearColor(c.r, c.g, c.b, c.a);
  glClearStencil(0);
  glStencilMask(0xFF);
  glClear(GL_COLOR_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
  // Projection perspective Unity : fov vertical 60°, near 0,3, far 1000 ; caméra regardant +z.
  glMatrixMode(GL_PROJECTION);
  glLoadIdentity();
  float aspect = (float)screenW / (float)screenH;
  float n = 0.3f, f = 1000.0f, t = n * std::tan(30.0f * 3.14159265f / 180.0f);
  glFrustum(-t * aspect, t * aspect, -t, t, n, f);
  glMatrixMode(GL_MODELVIEW);
  glLoadIdentity();
  glScalef(1, 1, -1);  // z Unity (vers l'avant) -> -z OpenGL
  stencilLevel = 0;
  curTex_ = 0;
  glDisable(GL_STENCIL_TEST);
  glDisable(GL_SCISSOR_TEST);
}

void Gfx::endFrame() { flush(); }

Texture Gfx::createRgba(int w, int h, const uint8_t* px) {
  Texture t;
  t.w = w;
  t.h = h;
  glGenTextures(1, &t.id);
  glBindTexture(GL_TEXTURE_2D, t.id);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
  curTex_ = 0;
  return t;
}

void Gfx::updateRgba(const Texture& t, int x, int y, int w, int h, const uint8_t* px) {
  flush();
  glBindTexture(GL_TEXTURE_2D, t.id);
#if defined(PLATFORM_VITA)
  // vitaGL : glTexSubImage2D sur une texture déjà utilisée par l'image en cours alloue une nouvelle texture et
  // y recopie TOUTE l'ancienne depuis la mémoire non cachée (≈ 59 ms pour une page de glyphes de 4 Mo,
  // quel que soit le nombre de lignes envoyées). On écrit directement les lignes dans la
  // mémoire de la texture (linéaire, pas de ALIGN(largeur, 8) · 4 octets) : les zones modifiées ne servent
  // à aucun dessin en cours (nouveaux glyphes), les autres pixels de ces lignes gardent la même valeur.
  if (uint8_t* dst = (uint8_t*)vglGetTexDataPointer(GL_TEXTURE_2D)) {
    size_t stride = (size_t)((t.w + 7) & ~7) * 4;
    for (int r = 0; r < h; r++)
      std::memcpy(dst + (size_t)(y + r) * stride + (size_t)x * 4, px + (size_t)r * w * 4, (size_t)w * 4);
    curTex_ = 0;
    return;
  }
#endif
  glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
  curTex_ = 0;
}

Texture Gfx::loadPng(const std::string& path) {
  int w, h, n;
  stbi_uc* px = stbi_load(path.c_str(), &w, &h, &n, 4);
  if (!px) return Texture{};
  // stb_image : première ligne = haut de l'image ; les UV Unity ont v=0 en bas -> retournement
  std::vector<uint8_t> flip((size_t)w * h * 4);
  for (int yy = 0; yy < h; yy++) std::memcpy(&flip[(size_t)yy * w * 4], px + (size_t)(h - 1 - yy) * w * 4, (size_t)w * 4);
  stbi_image_free(px);
  return createRgba(w, h, flip.data());
}

void Gfx::draw(unsigned tex, const Vtx* v, size_t nv, const uint16_t* idx, size_t ni) {
  if (!tex) tex = white_;
  if (tex != curTex_ || vb_.size() + nv > 60000) {
    flush();
    curTex_ = tex;
  }
  uint16_t base = (uint16_t)vb_.size();
  vb_.insert(vb_.end(), v, v + nv);
  for (size_t k = 0; k < ni; k++) ib_.push_back((uint16_t)(base + idx[k]));
}

void Gfx::flush() {
  if (ib_.empty()) { vb_.clear(); return; }
  glBindTexture(GL_TEXTURE_2D, curTex_);
  glVertexPointer(3, GL_FLOAT, sizeof(Vtx), &vb_[0].x);
  glTexCoordPointer(2, GL_FLOAT, sizeof(Vtx), &vb_[0].u);
  glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vtx), &vb_[0].r);
  glDrawElements(GL_TRIANGLES, (GLsizei)ib_.size(), GL_UNSIGNED_SHORT, ib_.data());
  vb_.clear();
  ib_.clear();
}

void Gfx::applyStencil() {
  if (stencilLevel == 0) { glDisable(GL_STENCIL_TEST); return; }
  glEnable(GL_STENCIL_TEST);
  glStencilFunc(GL_EQUAL, stencilLevel, 0xFF);
  glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
  glStencilMask(0);
}

void Gfx::beginMaskWrite(bool show) {
  flush();
  if (!show) glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
  glEnable(GL_STENCIL_TEST);
  glStencilMask(0xFF);
  glStencilFunc(GL_EQUAL, stencilLevel, 0xFF);
  glStencilOp(GL_KEEP, GL_KEEP, GL_INCR);
}

void Gfx::endMaskWrite() {
  flush();
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
  stencilLevel++;
  applyStencil();
}

void Gfx::beginMaskPop() {
  flush();
  glEnable(GL_STENCIL_TEST);
  glStencilMask(0xFF);
  glStencilFunc(GL_EQUAL, stencilLevel, 0xFF);
  glStencilOp(GL_KEEP, GL_KEEP, GL_DECR);
  glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
}

void Gfx::endMaskPop() {
  flush();
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
  stencilLevel--;
  applyStencil();
}

void Gfx::setScissor(bool on, int x, int y, int w, int h) {
  flush();
  if (!on) { glDisable(GL_SCISSOR_TEST); return; }
  glEnable(GL_SCISSOR_TEST);
  glScissor(x, y, w < 0 ? 0 : w, h < 0 ? 0 : h);
}

void Gfx::readPixels(std::vector<uint8_t>& rgba) {
  flush();
  rgba.resize((size_t)screenW * screenH * 4);
  glReadPixels(0, 0, screenW, screenH, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
}

}  // namespace reigns
