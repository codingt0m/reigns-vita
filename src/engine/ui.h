// Mini-uGUI : hiérarchie GameObject/RectTransform relue depuis la scène exportée, calcul des rectangles
// selon les règles de RectTransform, rendu des graphiques dans l'ordre
// de la hiérarchie, masques (Mask : pochoir ; RectMask2D : découpe), couleur CanvasRenderer.
#pragma once
#include <array>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "engine/assets.h"
#include "engine/gfx.h"
#include "engine/json.h"
#include "engine/text.h"

namespace reigns {

struct Node;

struct Component {
  std::string key, type;
  Node* node = nullptr;
  bool enabled = true;
  const Json* data = nullptr;  // champs lus dans la scène
  virtual ~Component() = default;
};

struct Graphic : Component {
  Color color;
  Color crColor;          // CanvasRenderer.SetColor / CrossFadeColor
  float crAlpha = 1;      // CanvasRenderer.SetAlpha / CrossFadeAlpha
  bool raycastTarget = true;
  // fondus (CrossFadeColor / CrossFadeAlpha) : interpolation linéaire dans le temps
  Color fadeFrom, fadeTo; float fadeT = 0, fadeDur = 0; bool fadeAlphaOnly = false;
  void crossFadeColor(const Color& target, float dur, bool useAlpha);
  void crossFadeAlpha(float a, float dur);
  void updateFade(float dt);
};

struct SvgImage : Graphic {
  const SvgAsset* vg = nullptr;
  bool preserveAspect = false, usePivot = false;
};

struct ImageC : Graphic {
  const SpriteAsset* sprite = nullptr;
  int imageType = 0;  // 0 simple, 1 sliced, 2 tiled, 3 filled
  bool preserveAspect = false, fillCenter = true;
  float fillAmount = 1;
  int fillMethod = 4, fillOrigin = 0;
  bool fillClockwise = true;
};

struct RawImageC : Graphic {
  const Texture* tex = nullptr;
  float uvX = 0, uvY = 0, uvW = 1, uvH = 1;
};

struct TextC : Graphic {
  std::string text;
  TextSettings st;
  std::vector<TextQuad> cache;
  std::string cacheText; float cacheW = -1, cacheH = -1, cacheScale = -1; int cacheSize = -1;
  int cacheStyle = -1;
  float lastScale = -1; int stableFrames = 0;  // échelle en cours d'animation : glyphes réutilisés
  long prepFrame = -1;                         // dernière image où la passe de préparation l'a traité
};

struct MaskC : Component { bool showGraphic = true; };

// Animator (Mecanim) : états d'un contrôleur, clips échantillonnés (data/ui/anims.json)
struct AnimatorC : Component {
  const Json* ctrl = nullptr;
  int state = -1;
  float time = 0;
  bool initDone = false;
  std::map<std::string, float> defaults;  // valeurs par défaut des propriétés animées (Write Defaults)
  void play(const std::string& stateName);
};
// liste d'images, index flottant piloté par animation
struct FrameAnimC : Component {
  std::vector<std::string> frames;
  float frameIndex = 0;
};
struct RectMask2DC : Component {};

struct Node {
  std::string key, name;
  bool activeSelf = true;
  int layer = 0;
  Node* parent = nullptr;
  std::vector<Node*> children;
  std::vector<Component*> comps;
  bool isRect = false;
  bool destroyed = false;
  bool culled = false;  // ajout : hors de la zone visible d'un masque, ni préparé ni dessiné (rendu identique)
  // Transform
  float px = 0, py = 0, pz = 0;                 // localPosition (z seulement pour un RectTransform)
  float qx = 0, qy = 0, qz = 0, qw = 1;         // localRotation
  float sx = 1, sy = 1, sz = 1;                 // localScale
  // RectTransform
  float aminX = 0.5f, aminY = 0.5f, amaxX = 0.5f, amaxY = 0.5f;
  float apX = 0, apY = 0;                       // anchoredPosition
  float sdX = 100, sdY = 100;                   // sizeDelta
  float pivX = 0.5f, pivY = 0.5f;
  // calculé
  float rw = 0, rh = 0;                         // rect.size
  Mat4 world;

  bool activeInHierarchy() const { for (const Node* n = this; n; n = n->parent) if (!n->activeSelf) return false; return true; }
  template <class T> T* get() const { for (Component* c : comps) if (T* t = dynamic_cast<T*>(c)) return t; return nullptr; }
  Component* comp(const std::string& type) const { for (Component* c : comps) if (c->type == type) return c; return nullptr; }
  Node* child(const std::string& n) const { for (Node* c : children) if (c->name == n) return c; return nullptr; }
  Node* find(const std::string& path);  // "a/b/c" (Transform.Find)
  void setRotationZ(float deg);
  float rectXMin() const { return -pivX * rw; }
  float rectYMin() const { return -pivY * rh; }
  void setSiblingIndex(int i);
  void setAsLastSibling();
};

class UiScene {
 public:
  Gfx* gfx = nullptr;
  Assets* assets = nullptr;
  TextEngine* text = nullptr;
  Json json;
  Json anims;
  std::vector<std::unique_ptr<Node>> nodes;
  std::vector<std::unique_ptr<Component>> comps;
  std::map<std::string, Node*> byKey;          // GameObject et Transform
  std::map<std::string, Component*> compByKey;
  Node* canvas = nullptr;
  float refW = 600, refH = 600, match = 1;     // CanvasScaler
  float planeDistance = 100;
  float canvasW = 0, canvasH = 0, scaleFactor = 1;

  bool load(const std::string& file);
  Json prefabs;
  std::map<std::string, std::string> prefabTr_;  // GameObject du préfabriqué -> sa (Rect)Transform
  // lecture de prefabs.json et chargement des images, dessins et polices qu'ils utilisent (écran de
  // chargement) : instantiate ne lit ni ne décode plus rien en pleine partie
  void preloadPrefabs();
  Node* instantiate(const std::string& prefabGoKey, Node* parent);  // Object.Instantiate + SetParent
  void destroy(Node* n);                                             // Object.Destroy
  Node* node(const std::string& key) const { auto it = byKey.find(key); return it == byKey.end() ? nullptr : it->second; }
  template <class T> T* comp(const std::string& key) const {
    auto it = compByKey.find(key);
    return it == compByKey.end() ? nullptr : dynamic_cast<T*>(it->second);
  }
  Node* root(const std::string& name) const;
  // événements d'animation (AnimationEvent : nom de méthode appelée sur l'objet animé)
  std::function<void(Node*, const std::string&)> onAnimEvent;
  void layout();
  void render();
  void update(float dt);
  // conversions
  bool screenRect(const Node* n, float& x0, float& y0, float& x1, float& y1) const;  // pixels (origine bas-gauche)
  bool screenToLocal(const Node* n, float sx, float sy, float& lx, float& ly) const;

 private:
  void build(const Json& objs);
  int instCounter_ = 0;
  std::deque<Json> instJson_;
  void updateAnimator(AnimatorC* a, float dt);
  float animProp(Node* n, const std::string& prop, bool& ok);
  void setAnimProp(Node* n, const std::string& prop, float v);
  void layoutNode(Node* n, float pw, float ph, float pxMin, float pyMin, const Mat4& parent);
  void renderNode(Node* n, Color inherit);
  void drawGraphic(Node* n, Graphic* g);
  // texte préparé avant tout dessin de l'image : les nouveaux glyphes sont envoyés au GPU en une fois,
  // jamais pendant que la page de glyphes sert déjà aux dessins de l'image en cours
  void prepareTexts(Node* n);
  void prepareText(Node* n, TextC* t);
  long frameNo_ = 0;
  void emitQuad(unsigned tex, const Mat4& m, float x0, float y0, float x1, float y1, float u0, float v0, float u1,
                float v1, const Color& c, float skew = 0);
  void emitRadial(unsigned tex, const Mat4& m, float x, float y, float w, float h, float k, int origin,
                  bool clockwise, const Color& c);
  float pixelScaleOf(const Node* n) const;
  float canvasK_ = 1;
  std::vector<std::array<int, 4>> scissor_;
};

}  // namespace reigns
