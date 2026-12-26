// Texte uGUI (UnityEngine.UI.Text) : polices dynamiques rastérisées avec stb_truetype à la
// taille réelle en pixels de l'écran (rendu net), mise en page reproduisant TextGenerator : retour à la
// ligne par mots, alignement TextAnchor, interligne de la police × lineSpacing, troncature verticale,
// Best Fit, texte enrichi (<b>, <i>, <color>, <size>), polices de secours de l'asset Font.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/assets.h"
#include "engine/gfx.h"

struct stbtt_fontinfo;

namespace reigns {

struct FontFace {
  std::string key, name;
  std::string data;
  std::unique_ptr<stbtt_fontinfo> info;
  float unitySize = 16, unityLineSpacing = 16, unityAscent = 12;  // métriques de l'asset Font
  float hhAscent = 0, hhDescent = 0;                               // métriques TrueType (unités em)
  std::vector<FontFace*> fallbacks;
  int unitsPerEm = 1000;
  ~FontFace();
  bool hasGlyph(unsigned cp) const;
  // caches de mise en page : police (ou secours) qui porte le caractère, avance en unités de la police
  std::unordered_map<unsigned, FontFace*> faceOf;
  std::unordered_map<unsigned, int> advUnits;
};

struct TextSettings {
  FontFace* font = nullptr;
  int fontSize = 14;
  int style = 0;          // FontStyle : 0 normal, 1 gras, 2 italique, 3 gras italique
  int alignment = 0;      // TextAnchor
  bool richText = true;
  int hOverflow = 0;      // 0 Wrap, 1 Overflow
  int vOverflow = 0;      // 0 Truncate, 1 Overflow
  float lineSpacing = 1;
  bool bestFit = false;
  int minSize = 1, maxSize = 40;
  Color color;
};

struct TextQuad {
  float x0, y0, x1, y1;   // coordonnées locales du rectangle (unités canvas)
  float u0, v0, u1, v1;
  float skew;             // décalage x du haut (italique)
  Color color;
  unsigned tex;
};

class TextEngine {
 public:
  Gfx* gfx = nullptr;
  Assets* assets = nullptr;
  FontFace* font(const std::string& key);
  // Génère les quadrilatères ; rect = (xMin, yMin, largeur, hauteur) local ; pixelScale = pixels/unité.
  void generate(const std::string& text, const TextSettings& st, float rx, float ry, float rw, float rh,
                float pixelScale, std::vector<TextQuad>& out, int* usedSize = nullptr);
  float preferredWidth(const std::string& text, const TextSettings& st, float pixelScale);
  void upload();  // envoie au GPU les lignes modifiées des pages de glyphes

 private:
  struct Glyph { unsigned tex; float u0, v0, u1, v1; int w, h, xoff, yoff; float adv; };
  struct Page { Texture tex; std::vector<uint8_t> px; int x = 0, y = 0, rowH = 0; bool dirty = false; int dy0 = 0, dy1 = 0; };
  std::map<std::string, std::unique_ptr<FontFace>> fonts_;
  std::map<std::tuple<FontFace*, unsigned, int>, Glyph> glyphs_;
  std::vector<std::unique_ptr<Page>> pages_;
  const Glyph& glyph(FontFace* f, unsigned cp, int px);
  // mesure sans rastériser (Best Fit essaie de nombreuses tailles) : même valeur que glyph().adv
  FontFace* faceFor(FontFace* f, unsigned cp);
  float advancePx(FontFace* f, unsigned cp, int px);
};

}  // namespace reigns
