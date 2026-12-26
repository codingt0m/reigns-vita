#include "engine/ui.h"

#include <algorithm>
#include <cmath>

namespace reigns {

static Color colorOf(const Json& j, Color def = Color{}) {
  if (j.type != Json::Object) return def;
  return {j["r"].f(), j["g"].f(), j["b"].f(), j["a"].f()};
}

// ---------------------------------------------------------------- Graphic
void Graphic::crossFadeColor(const Color& target, float dur, bool useAlpha) {
  fadeFrom = crColor;
  fadeTo = target;
  if (!useAlpha) fadeTo.a = crColor.a;
  fadeAlphaOnly = false;
  fadeT = 0;
  fadeDur = dur;
  if (dur <= 0) { crColor = fadeTo; fadeDur = 0; }
}

void Graphic::crossFadeAlpha(float a, float dur) {
  fadeFrom = crColor;
  fadeTo = crColor;
  fadeTo.a = a;
  fadeT = 0;
  fadeDur = dur;
  if (dur <= 0) { crColor.a = a; fadeDur = 0; }
}

void Graphic::updateFade(float dt) {
  if (fadeDur <= 0) return;
  fadeT += dt;
  float k = fadeT / fadeDur;
  if (k >= 1) { k = 1; fadeDur = 0; }
  crColor = {fadeFrom.r + (fadeTo.r - fadeFrom.r) * k, fadeFrom.g + (fadeTo.g - fadeFrom.g) * k,
             fadeFrom.b + (fadeTo.b - fadeFrom.b) * k, fadeFrom.a + (fadeTo.a - fadeFrom.a) * k};
}

// ---------------------------------------------------------------- Node
Node* Node::find(const std::string& path) {
  Node* n = this;
  size_t s = 0;
  while (n && s <= path.size()) {
    size_t e = path.find('/', s);
    std::string part = path.substr(s, e == std::string::npos ? std::string::npos : e - s);
    n = n->child(part);
    if (e == std::string::npos) break;
    s = e + 1;
  }
  return n;
}

void Node::setRotationZ(float deg) {
  float r = deg * 3.14159265f / 180.0f * 0.5f;
  qx = qy = 0;
  qz = std::sin(r);
  qw = std::cos(r);
}

void Node::setSiblingIndex(int i) {
  if (!parent) return;
  auto& c = parent->children;
  c.erase(std::find(c.begin(), c.end(), this));
  if (i < 0) i = 0;
  if (i > (int)c.size()) i = (int)c.size();
  c.insert(c.begin() + i, this);
}

void Node::setAsLastSibling() { if (parent) setSiblingIndex((int)parent->children.size()); }

// ---------------------------------------------------------------- chargement
bool UiScene::load(const std::string& file) {
  std::string txt = assets->readFile(file);
  if (txt.empty()) return false;
  json = Json::parse(txt);
  anims = Json::parse(assets->readFile("ui/anims.json"));
  build(json);
  return canvas != nullptr;
}

// Préfabriqué : copie du sous-arbre avec des clés neuves ; les références internes sont réécrites.
static void rewriteRefs(Json& j, const std::map<std::string, std::string>& ren) {
  if (j.type == Json::String) {
    auto it = ren.find(j.s);
    if (it != ren.end()) j.s = it->second;
  } else if (j.type == Json::Array) {
    for (auto& x : j.a) rewriteRefs(x, ren);
  } else if (j.type == Json::Object) {
    for (auto& kv : j.o) rewriteRefs(kv.second, ren);
  }
}

void UiScene::preloadPrefabs() {
  if (prefabs.isNull()) prefabs = Json::parse(assets->readFile("ui/prefabs.json"));
  for (auto& kv : prefabs.o) {
    const Json& c = kv.second;
    const std::string& t = c["type"].str();
    if (t == "RectTransform" || t == "Transform") {
      const std::string& go = c["m_GameObject"].str();
      if (!prefabTr_.count(go)) prefabTr_[go] = kv.first;
    } else if (t == "SVGImage") assets->svg(c["_vectorGraphics"].str());
    else if (t == "Image") assets->sprite(c["m_Sprite"].str());
    else if (t == "RawImage") assets->texture(c["m_Texture"].str());
    else if (t == "Text" && text) text->font(c["m_FontData"]["m_Font"].str());
  }
}

Node* UiScene::instantiate(const std::string& goKey, Node* parent) {
  if (prefabs.isNull()) preloadPrefabs();
  auto itr = prefabTr_.find(goKey);
  if (itr == prefabTr_.end()) return nullptr;
  std::string trKey = itr->second;
  std::vector<std::string> keys;
  std::function<void(const std::string&)> walk = [&](const std::string& tk) {
    const Json& t = prefabs[tk];
    keys.push_back(tk);
    std::string g = t["m_GameObject"].str();
    keys.push_back(g);
    const Json& cl = prefabs[g]["m_Component"];
    for (size_t k = 0; k < cl.size(); k++) keys.push_back(cl[k]["component"].str());
    for (size_t k = 0; k < t["m_Children"].size(); k++) walk(t["m_Children"][k].str());
  };
  walk(trKey);
  std::string suffix = "#" + std::to_string(++instCounter_);
  std::map<std::string, std::string> ren;
  for (auto& k : keys) ren[k] = k + suffix;
  instJson_.emplace_back();
  Json& objs = instJson_.back();
  objs.type = Json::Object;
  for (auto& k : keys) {
    if (prefabs[k].isNull() || objs.o.count(ren[k])) continue;
    Json c = prefabs[k];
    rewriteRefs(c, ren);
    objs.o[ren[k]] = c;
  }
  // racine rattachée au parent
  Json& rt = objs.o[ren[trKey]];
  rt.o["m_Father"].type = parent ? Json::String : Json::Null;
  if (parent) rt.o["m_Father"].s = parent->key;
  Node* savedCanvas = canvas;
  build(objs);
  canvas = savedCanvas;
  Node* root = node(ren[goKey]);
  if (root && parent) { root->parent = parent; parent->children.push_back(root); }
  return root;
}

void UiScene::destroy(Node* n) {
  if (!n) return;
  if (n->parent) {
    auto& c = n->parent->children;
    c.erase(std::remove(c.begin(), c.end(), n), c.end());
    n->parent = nullptr;
  }
  n->activeSelf = false;  // objet détaché : plus rendu ni mis à jour
  n->destroyed = true;
  for (Node* c : n->children) destroy(c);
}

void UiScene::build(const Json& json) {
  {
  // GameObjects
  for (auto& kv : json.o) {
    const Json& d = kv.second;
    if (d["type"].str() != "GameObject") continue;
    std::unique_ptr<Node> n(new Node);
    n->key = kv.first;
    n->name = d["m_Name"].str();
    n->activeSelf = d["m_IsActive"].flag(true);
    n->layer = d["m_Layer"].i();
    byKey[kv.first] = n.get();
    nodes.push_back(std::move(n));
  }
  // Transforms
  std::map<std::string, std::string> trToGo;
  for (auto& kv : json.o) {
    const Json& d = kv.second;
    const std::string& t = d["type"].str();
    if (t != "RectTransform" && t != "Transform") continue;
    Node* n = node(d["m_GameObject"].str());
    if (!n) continue;
    trToGo[kv.first] = d["m_GameObject"].str();
    byKey[kv.first] = n;
    n->isRect = t == "RectTransform";
    const Json& p = d["m_LocalPosition"];
    n->px = p["x"].f(); n->py = p["y"].f(); n->pz = p["z"].f();
    const Json& q = d["m_LocalRotation"];
    n->qx = q["x"].f(); n->qy = q["y"].f(); n->qz = q["z"].f(); n->qw = q["w"].f(1);
    const Json& s = d["m_LocalScale"];
    n->sx = s["x"].f(1); n->sy = s["y"].f(1); n->sz = s["z"].f(1);
    if (n->isRect) {
      n->aminX = d["m_AnchorMin"]["x"].f(); n->aminY = d["m_AnchorMin"]["y"].f();
      n->amaxX = d["m_AnchorMax"]["x"].f(); n->amaxY = d["m_AnchorMax"]["y"].f();
      n->apX = d["m_AnchoredPosition"]["x"].f(); n->apY = d["m_AnchoredPosition"]["y"].f();
      n->sdX = d["m_SizeDelta"]["x"].f(); n->sdY = d["m_SizeDelta"]["y"].f();
      n->pivX = d["m_Pivot"]["x"].f(); n->pivY = d["m_Pivot"]["y"].f();
    }
  }
  for (auto& kv : json.o) {
    const Json& d = kv.second;
    const std::string& t = d["type"].str();
    if (t != "RectTransform" && t != "Transform") continue;
    Node* n = node(kv.first);
    if (!n) continue;
    if (!d["m_Father"].isNull()) n->parent = node(d["m_Father"].str());
    const Json& ch = d["m_Children"];
    for (size_t k = 0; k < ch.size(); k++)
      if (Node* c = node(ch[k].str())) n->children.push_back(c);
  }
  // Composants (dans l'ordre m_Component du GameObject)
  for (auto& kv : json.o) {
    const Json& d = kv.second;
    if (d["type"].str() != "GameObject") continue;
    Node* n = node(kv.first);
    const Json& cl = d["m_Component"];
    for (size_t k = 0; k < cl.size(); k++) {
      std::string ck = cl[k]["component"].str();
      const Json& c = json[ck];
      if (c.isNull()) continue;
      const std::string& t = c["type"].str();
      if (t == "RectTransform" || t == "Transform") continue;
      std::unique_ptr<Component> comp;
      if (t == "SVGImage") {
        SvgImage* g = new SvgImage;
        g->vg = assets->svg(c["_vectorGraphics"].str());
        g->preserveAspect = c["m_PreserveAspect"].flag();
        g->usePivot = c["m_UsePivot"].flag();
        comp.reset(g);
      } else if (t == "Image") {
        ImageC* g = new ImageC;
        g->sprite = assets->sprite(c["m_Sprite"].str());
        g->imageType = c["m_Type"].i();
        g->preserveAspect = c["m_PreserveAspect"].flag();
        g->fillCenter = c["m_FillCenter"].flag(true);
        g->fillAmount = c["m_FillAmount"].f(1);
        g->fillMethod = c["m_FillMethod"].i();
        g->fillOrigin = c["m_FillOrigin"].i();
        g->fillClockwise = c["m_FillClockwise"].flag(true);
        comp.reset(g);
      } else if (t == "RawImage") {
        RawImageC* g = new RawImageC;
        g->tex = assets->texture(c["m_Texture"].str());
        const Json& uv = c["m_UVRect"];
        g->uvX = uv["m_XMin"].f(); g->uvY = uv["m_YMin"].f(); g->uvW = uv["m_Width"].f(1); g->uvH = uv["m_Height"].f(1);
        comp.reset(g);
      } else if (t == "Text") {
        TextC* g = new TextC;
        g->text = c["m_Text"].str();
        const Json& fd = c["m_FontData"];
        g->st.font = text->font(fd["m_Font"].str());
        g->st.fontSize = fd["m_FontSize"].i(14);
        g->st.style = fd["m_FontStyle"].i();
        g->st.alignment = fd["m_Alignment"].i();
        g->st.richText = fd["m_RichText"].flag(true);
        g->st.hOverflow = fd["m_HorizontalOverflow"].i();
        g->st.vOverflow = fd["m_VerticalOverflow"].i();
        g->st.lineSpacing = fd["m_LineSpacing"].f(1);
        g->st.bestFit = fd["m_BestFit"].flag();
        g->st.minSize = fd["m_MinSize"].i(1);
        g->st.maxSize = fd["m_MaxSize"].i(40);
        comp.reset(g);
      } else if (t == "Mask") {
        MaskC* m = new MaskC;
        m->showGraphic = c["m_ShowMaskGraphic"].flag(true);
        comp.reset(m);
      } else if (t == "Animator") {
        AnimatorC* a = new AnimatorC;
        const Json& cs = anims["controllers"][c["m_Controller"].str()];
        a->ctrl = cs.isNull() ? nullptr : &cs;
        if (a->ctrl) a->state = cs["default"].i();
        comp.reset(a);
      } else if (t == "SVGFrameAnimator") {
        FrameAnimC* fa = new FrameAnimC;
        for (size_t q = 0; q < c["frames"].size(); q++) fa->frames.push_back(c["frames"][q].str());
        fa->frameIndex = c["frameIndex"].f();
        comp.reset(fa);
      } else if (t == "RectMask2D") {
        comp.reset(new RectMask2DC);
      } else {
        comp.reset(new Component);
      }
      comp->key = ck;
      comp->type = t;
      comp->node = n;
      comp->data = &c;
      comp->enabled = c.has("m_Enabled") ? c["m_Enabled"].flag(true) : true;
      if (Graphic* g = dynamic_cast<Graphic*>(comp.get())) {
        g->color = colorOf(c["m_Color"]);
        g->raycastTarget = c["m_RaycastTarget"].flag(true);
      }
      if (t == "Canvas") canvas = n;
      if (t == "CanvasScaler") {
        refW = c["m_ReferenceResolution"]["x"].f(600);
        refH = c["m_ReferenceResolution"]["y"].f(600);
        match = c["m_MatchWidthOrHeight"].f(1);
      }
      if (t == "Canvas") planeDistance = c["m_PlaneDistance"].f(100);
      n->comps.push_back(comp.get());
      compByKey[ck] = comp.get();
      comps.push_back(std::move(comp));
    }
  }
  }
}

Node* UiScene::root(const std::string& name) const {
  for (auto& n : nodes) if (!n->parent && n->name == name) return n.get();
  return nullptr;
}

// ---------------------------------------------------------------- mise en page
void UiScene::layout() {
  if (!canvas) return;
  // CanvasScaler « Scale With Screen Size », correspondance logarithmique largeur/hauteur
  float lw = std::log2((float)gfx->screenW / refW), lh = std::log2((float)gfx->screenH / refH);
  scaleFactor = std::pow(2.0f, lw + (lh - lw) * match);
  canvasW = gfx->screenW / scaleFactor;
  canvasH = gfx->screenH / scaleFactor;
  // RectTransform d'un canvas racine piloté par Unity : ancres nulles, pivot au centre, taille de l'écran
  canvas->pivX = canvas->pivY = 0.5f;
  canvas->rw = canvasW;
  canvas->rh = canvasH;
  // canvas placé à planeDistance, mis à l'échelle pour couvrir le champ de la caméra
  float frustumH = 2.0f * planeDistance * std::tan(30.0f * 3.14159265f / 180.0f);
  canvasK_ = frustumH / canvasH;
  canvas->world = Mat4::trs(0, 0, planeDistance, 0, 0, 0, 1, canvasK_, canvasK_, canvasK_);
  for (Node* c : canvas->children) layoutNode(c, canvasW, canvasH, -canvas->pivX * canvasW, -canvas->pivY * canvasH, canvas->world);
}

void UiScene::layoutNode(Node* n, float pw, float ph, float pxMin, float pyMin, const Mat4& parent) {
  float lx, ly;
  if (n->isRect) {
    n->rw = (n->amaxX - n->aminX) * pw + n->sdX;
    n->rh = (n->amaxY - n->aminY) * ph + n->sdY;
    lx = pxMin + pw * (n->aminX + (n->amaxX - n->aminX) * n->pivX) + n->apX;
    ly = pyMin + ph * (n->aminY + (n->amaxY - n->aminY) * n->pivY) + n->apY;
    n->px = lx;
    n->py = ly;
  } else {
    lx = n->px;
    ly = n->py;
  }
  n->world = parent * Mat4::trs(lx, ly, n->pz, n->qx, n->qy, n->qz, n->qw, n->sx, n->sy, n->sz);
  for (Node* c : n->children) layoutNode(c, n->rw, n->rh, -n->pivX * n->rw, -n->pivY * n->rh, n->world);
}

void UiScene::update(float dt) {
  for (auto& c : comps) {
    if (Graphic* g = dynamic_cast<Graphic*>(c.get())) g->updateFade(dt);
    else if (AnimatorC* a = dynamic_cast<AnimatorC*>(c.get())) {
      if (a->enabled && a->node->activeInHierarchy()) updateAnimator(a, dt);
    } else if (FrameAnimC* fa = dynamic_cast<FrameAnimC*>(c.get())) {
      if (!fa->frames.empty())
        if (SvgImage* s = fa->node->get<SvgImage>()) {
          int i = (int)fa->frameIndex;
          if (i < 0) i = 0;
          if (i >= (int)fa->frames.size()) i = (int)fa->frames.size() - 1;
          s->vg = assets->svg(fa->frames[i]);
        }
    }
  }
}

void AnimatorC::play(const std::string& name) {
  if (!ctrl) return;
  const Json& st = (*ctrl)["states"];
  for (size_t i = 0; i < st.size(); i++)
    if (st[i]["name"].str() == name) { state = (int)i; time = 0; return; }
}

static float evalCurve(const Json& c, float t) {
  const std::string& k = c["kind"].str();
  if (k == "const") return c["value"].f();
  if (k == "dense") {
    float rate = c["rate"].f(12), b = c["begin"].f();
    const Json& sm = c["samples"];
    if (!sm.size()) return 0;
    float fi = (t - b) * rate;
    int i0 = (int)std::floor(fi);
    if (i0 < 0) return sm[0].f();
    if (i0 >= (int)sm.size() - 1) return sm[sm.size() - 1].f();
    float f = fi - i0;
    return sm[i0].f() + (sm[i0 + 1].f() - sm[i0].f()) * f;
  }
  const Json& keys = c["keys"];
  if (!keys.size()) return 0;
  size_t i = 0;
  while (i + 1 < keys.size() && keys[i + 1][0].f() <= t) i++;
  const Json& kk = keys[i];
  float dt = t - kk[0].f();
  if (dt < 0) dt = 0;
  return ((kk[1].f() * dt + kk[2].f()) * dt + kk[3].f()) * dt + kk[4].f();
}

float UiScene::animProp(Node* n, const std::string& p, bool& ok) {
  ok = true;
  if (p == "m_AnchoredPosition.x") return n->apX;
  if (p == "m_AnchoredPosition.y") return n->apY;
  if (p == "m_SizeDelta.x") return n->sdX;
  if (p == "m_SizeDelta.y") return n->sdY;
  if (p == "position.x") return n->px;
  if (p == "position.y") return n->py;
  if (p == "position.z") return n->pz;
  if (p == "scale.x") return n->sx;
  if (p == "scale.y") return n->sy;
  if (p == "scale.z") return n->sz;
  if (p == "rotation.x") return n->qx;
  if (p == "rotation.y") return n->qy;
  if (p == "rotation.z") return n->qz;
  if (p == "rotation.w") return n->qw;
  if (p.compare(0, 8, "m_Color.") == 0)
    if (Graphic* g = n->get<Graphic>()) {
      char c = p[8];
      return c == 'r' ? g->color.r : c == 'g' ? g->color.g : c == 'b' ? g->color.b : g->color.a;
    }
  if (p == "frameIndex")
    if (FrameAnimC* f = n->get<FrameAnimC>()) return f->frameIndex;
  ok = false;
  return 0;
}

void UiScene::setAnimProp(Node* n, const std::string& p, float v) {
  if (p == "m_AnchoredPosition.x") n->apX = v;
  else if (p == "m_AnchoredPosition.y") n->apY = v;
  else if (p == "m_SizeDelta.x") n->sdX = v;
  else if (p == "m_SizeDelta.y") n->sdY = v;
  else if (p == "position.x") n->px = v;
  else if (p == "position.y") n->py = v;
  else if (p == "position.z") n->pz = v;
  else if (p == "scale.x") n->sx = v;
  else if (p == "scale.y") n->sy = v;
  else if (p == "scale.z") n->sz = v;
  else if (p == "rotation.x") n->qx = v;
  else if (p == "rotation.y") n->qy = v;
  else if (p == "rotation.z") n->qz = v;
  else if (p == "rotation.w") n->qw = v;
  else if (p.compare(0, 8, "m_Color.") == 0) {
    if (Graphic* g = n->get<Graphic>()) {
      char c = p[8];
      (c == 'r' ? g->color.r : c == 'g' ? g->color.g : c == 'b' ? g->color.b : g->color.a) = v;
    }
  } else if (p == "frameIndex") {
    if (FrameAnimC* f = n->get<FrameAnimC>()) f->frameIndex = v;
  }
}

// composantes d'une liaison (Transform : position/rotation/scale/euler)
static std::vector<std::string> bindingProps(const Json& b) {
  const std::string& p = b["prop"].str();
  if (b["typeID"].i() == 4) {
    if (p == "rotation") return {"rotation.x", "rotation.y", "rotation.z", "rotation.w"};
    if (p == "position" || p == "scale") return {p + ".x", p + ".y", p + ".z"};
    if (p == "euler") return {"euler.x", "euler.y", "euler.z"};
  }
  return {p};
}

void UiScene::updateAnimator(AnimatorC* a, float dt) {
  if (!a->ctrl) return;
  const Json& states = (*a->ctrl)["states"];
  Node* n = a->node;
  if (!a->initDone) {
    // valeurs par défaut de toutes les propriétés animées par le contrôleur (Write Defaults)
    for (size_t s = 0; s < states.size(); s++) {
      const Json& clip = anims["clips"][states[s]["clip"].str()];
      const Json& bs = clip["bindings"];
      for (size_t b = 0; b < bs.size(); b++)
        for (const std::string& p : bindingProps(bs[b])) {
          if (p.compare(0, 6, "euler.") == 0) {
            if (!a->defaults.count("rotation.x")) {
              a->defaults["rotation.x"] = n->qx; a->defaults["rotation.y"] = n->qy;
              a->defaults["rotation.z"] = n->qz; a->defaults["rotation.w"] = n->qw;
            }
            continue;
          }
          bool ok;
          float v = animProp(n, p, ok);
          if (ok && !a->defaults.count(p)) a->defaults[p] = v;
        }
    }
    a->initDone = true;
  }
  if (a->state < 0 || a->state >= (int)states.size()) return;
  const Json& st = states[a->state];
  const Json& clip = anims["clips"][st["clip"].str()];
  float len = clip["stop"].f() - clip["start"].f();
  a->time += dt * st["speed"].f(1);
  // transition de sortie sans condition (HasExitTime) -> état par défaut de la machine
  const Json& tr = st["transitions"];
  for (size_t k = 0; k < tr.size(); k++)
    if (tr[k]["hasExit"].flag() && tr[k]["conditions"].i() == 0 && len > 0 && a->time >= tr[k]["exitTime"].f() * len) {
      int dest = tr[k]["dest"].i();
      a->state = dest >= 30000 ? (*a->ctrl)["default"].i() : dest;
      a->time = 0;
      updateAnimator(a, 0);
      return;
    }
  // AnimationEvent franchis pendant ce pas
  if (onAnimEvent) {
    const Json& ev = clip["events"];
    float t0 = a->time - dt * st["speed"].f(1), t1 = a->time;
    for (size_t k = 0; k < ev.size(); k++) {
      float et = ev[k]["time"].f();
      if (et > t0 && et <= t1) onAnimEvent(n, ev[k]["fn"].str());
      else if (t0 <= 0 && et == 0 && t1 > 0) onAnimEvent(n, ev[k]["fn"].str());
    }
  }
  float t = a->time;
  if (st["loop"].flag() || clip["loop"].flag()) {
    if (len > 0) t = std::fmod(t, len);
  } else if (t > len) t = len;
  t += clip["start"].f();
  std::map<std::string, float> vals = a->defaults;
  const Json& bs = clip["bindings"];
  const Json& curves = clip["curves"];
  bool euler = false;
  float ex = 0, ey = 0, ez = 0;
  for (size_t b = 0; b < bs.size(); b++) {
    std::vector<std::string> props = bindingProps(bs[b]);
    const Json& ci = bs[b]["curves"];
    for (size_t k = 0; k < props.size() && k < ci.size(); k++) {
      float v = evalCurve(curves[ci[k].i()], t);
      if (props[k].compare(0, 6, "euler.") == 0) {
        euler = true;
        (props[k][6] == 'x' ? ex : props[k][6] == 'y' ? ey : ez) = v;
      } else vals[props[k]] = v;
    }
  }
  if (euler) {
    // Quaternion.Euler (rotations Z, puis X, puis Y)
    const float h = 3.14159265f / 360.0f;
    float cx = std::cos(ex * h), sx = std::sin(ex * h), cy = std::cos(ey * h), sy = std::sin(ey * h);
    float cz = std::cos(ez * h), sz = std::sin(ez * h);
    vals["rotation.x"] = sx * cy * cz + cx * sy * sz;
    vals["rotation.y"] = cx * sy * cz - sx * cy * sz;
    vals["rotation.z"] = cx * cy * sz - sx * sy * cz;
    vals["rotation.w"] = cx * cy * cz + sx * sy * sz;
  }
  for (auto& kv : vals) setAnimProp(n, kv.first, kv.second);
}


// ---------------------------------------------------------------- rendu
float UiScene::pixelScaleOf(const Node* n) const {
  float ax = n->world.m[0], ay = n->world.m[1], az = n->world.m[2];
  float len = std::sqrt(ax * ax + ay * ay + az * az);
  return len / canvasK_ * scaleFactor;
}

void UiScene::emitQuad(unsigned tex, const Mat4& m, float x0, float y0, float x1, float y1, float u0, float v0,
                       float u1, float v1, const Color& c, float skew) {
  uint8_t r = (uint8_t)std::lround(std::min(1.0f, std::max(0.0f, c.r)) * 255);
  uint8_t g = (uint8_t)std::lround(std::min(1.0f, std::max(0.0f, c.g)) * 255);
  uint8_t b = (uint8_t)std::lround(std::min(1.0f, std::max(0.0f, c.b)) * 255);
  uint8_t a = (uint8_t)std::lround(std::min(1.0f, std::max(0.0f, c.a)) * 255);
  Vec3 p0 = m.apply(x0, y0, 0), p1 = m.apply(x1, y0, 0), p2 = m.apply(x1 + skew, y1, 0), p3 = m.apply(x0 + skew, y1, 0);
  Vtx v[4] = {{p0.x, p0.y, p0.z, u0, v0, r, g, b, a}, {p1.x, p1.y, p1.z, u1, v0, r, g, b, a},
              {p2.x, p2.y, p2.z, u1, v1, r, g, b, a}, {p3.x, p3.y, p3.z, u0, v1, r, g, b, a}};
  static const uint16_t idx[6] = {0, 1, 2, 0, 2, 3};
  gfx->draw(tex, v, 4, idx, 6);
}

// Image « Filled » Radial360 : éventail depuis le centre, balayé à partir de l'origine (0 bas, 1 droite,
// 2 haut, 3 gauche) sur la fraction k du tour ; les coins du rectangle sont les sommets intermédiaires.
void UiScene::emitRadial(unsigned tex, const Mat4& m, float x, float y, float w, float h, float k, int origin,
                         bool clockwise, const Color& c) {
  if (k <= 0) return;
  uint8_t r = (uint8_t)std::lround(std::min(1.0f, std::max(0.0f, c.r)) * 255);
  uint8_t g = (uint8_t)std::lround(std::min(1.0f, std::max(0.0f, c.g)) * 255);
  uint8_t b = (uint8_t)std::lround(std::min(1.0f, std::max(0.0f, c.b)) * 255);
  uint8_t a = (uint8_t)std::lround(std::min(1.0f, std::max(0.0f, c.a)) * 255);
  Vtx v[7];
  uint16_t idx[15];
  size_t nv = 0, ni = 0;
  auto put = [&](float u, float t) {  // point en coordonnées 0..1 du rectangle
    Vec3 p = m.apply(x + w * u, y + h * t, 0);
    v[nv++] = {p.x, p.y, p.z, u, t, r, g, b, a};
  };
  // angles en degrés, sens trigonométrique, 0 = haut
  const float base = origin == 0 ? 180.0f : origin == 1 ? 270.0f : origin == 2 ? 0.0f : 90.0f;
  const float sign = clockwise ? -1.0f : 1.0f, sweep = k * 360.0f;
  auto edge = [&](float turned) {  // point du bord du rectangle dans la direction atteinte
    float rad = (base + sign * turned) * 3.14159265f / 180.0f;
    float dx = -std::sin(rad), dy = std::cos(rad);
    float s = 0.5f / std::max(std::fabs(dx), std::fabs(dy));
    put(0.5f + dx * s, 0.5f + dy * s);
  };
  put(0.5f, 0.5f);
  edge(0);
  for (float corner = 45; corner < sweep; corner += 90) edge(corner);
  edge(sweep);
  for (uint16_t i = 1; i + 1 < nv; i++) { idx[ni++] = 0; idx[ni++] = i; idx[ni++] = (uint16_t)(i + 1); }
  gfx->draw(tex, v, nv, idx, ni);
}

void UiScene::drawGraphic(Node* n, Graphic* g) {
  Color col = g->color * g->crColor;
  col.a *= g->crAlpha;
  float rx = n->rectXMin(), ry = n->rectYMin(), rw = n->rw, rh = n->rh;
  if (SvgImage* s = dynamic_cast<SvgImage*>(g)) {
    if (!s->vg || !s->vg->mesh) return;
    const MeshData* md = s->vg->mesh;
    // GetDrawingDimensions (rectangle ajusté aux pixels, aspect conservé si demandé)
    float bw = md->maxX - md->minX, bh = md->maxY - md->minY;
    float dx = rx, dy = ry, dw = rw, dh = rh;
    if (s->preserveAspect && bw * bw + bh * bh > 0) {
      float meshRatio = bw / bh, rectRatio = dw / dh;
      if (meshRatio > rectRatio) { float nh = dw * (1.0f / meshRatio); dy += (dh - nh) * n->pivY; dh = nh; }
      else { float nw = meshRatio * dh; dx += (dw - nw) * n->pivX; dw = nw; }
    }
    // OnPopulateMesh, type simple : la boîte englobante du mesh couvre le rectangle
    float cx = (md->minX + md->maxX) * 0.5f, cy = (md->minY + md->maxY) * 0.5f;
    float ex = bw * 0.5f, ey = bh * 0.5f;
    if (s->usePivot) { cx += 2 * ex * (s->vg->pivotX - 0.5f); cy += 2 * ey * (0.5f - s->vg->pivotY); }
    float minX = cx - ex, maxX = cx + ex, minY = cy - ey, maxY = cy + ey;
    size_t nv = md->xy.size() / 2;
    std::vector<Vtx> vs(nv);
    for (size_t k = 0; k < nv; k++) {
      float vx = md->xy[k * 2], vy = md->xy[k * 2 + 1];
      float tx = maxX > minX ? (vx - minX) / (maxX - minX) : 1 - (vx - maxX) / (minX - maxX);
      float ty = minY < maxY ? (vy - minY) / (maxY - minY) : 1 - (vy - maxY) / (minY - maxY);
      Vec3 p = n->world.apply(dx + dw * tx, dy + dh * ty, 0);
      const uint8_t* c = &md->rgba[k * 4];
      vs[k] = {p.x, p.y, p.z, 0, 0, (uint8_t)std::lround(c[0] * std::min(1.0f, col.r)),
               (uint8_t)std::lround(c[1] * std::min(1.0f, col.g)), (uint8_t)std::lround(c[2] * std::min(1.0f, col.b)),
               (uint8_t)std::lround(c[3] * std::min(1.0f, std::max(0.0f, col.a)))};
    }
    gfx->draw(0, vs.data(), nv, md->idx.data(), md->idx.size());
    return;
  }
  if (ImageC* im = dynamic_cast<ImageC*>(g)) {
    const SpriteAsset* sp = im->sprite;
    unsigned tex = sp ? sp->tex.id : 0;
    if (!sp || im->imageType == 0) {
      float dx = rx, dy = ry, dw = rw, dh = rh;
      if (sp && im->preserveAspect && sp->h > 0) {
        float sr = sp->w / sp->h, rr = dw / dh;
        if (sr > rr) { float nh = dw / sr; dy += (dh - nh) * n->pivY; dh = nh; }
        else { float nw = dh * sr; dx += (dw - nw) * n->pivX; dw = nw; }
      }
      emitQuad(tex, n->world, dx, dy, dx + dw, dy + dh, 0, 0, 1, 1, col);
    } else if (im->imageType == 1 || im->imageType == 2) {
      // Sliced : bordures en unités = bordure / (ppu / 100)
      float ppu = sp->ppu / 100.0f;
      float bl = sp->border[0] / ppu, bb = sp->border[1] / ppu, br = sp->border[2] / ppu, bt = sp->border[3] / ppu;
      if (im->imageType == 2 && bl + bb + br + bt == 0) {
        float tw = sp->w / ppu, th = sp->h / ppu;
        for (float yy = ry; yy < ry + rh - 0.001f; yy += th)
          for (float xx = rx; xx < rx + rw - 0.001f; xx += tw) {
            float x1 = std::min(xx + tw, rx + rw), y1 = std::min(yy + th, ry + rh);
            emitQuad(tex, n->world, xx, yy, x1, y1, 0, 0, (x1 - xx) / tw, (y1 - yy) / th, col);
          }
        return;
      }
      float sum = bl + br;
      if (sum > rw && sum > 0) { bl *= rw / sum; br *= rw / sum; }
      sum = bb + bt;
      if (sum > rh && sum > 0) { bb *= rh / sum; bt *= rh / sum; }
      float xs[4] = {rx, rx + bl, rx + rw - br, rx + rw}, ys[4] = {ry, ry + bb, ry + rh - bt, ry + rh};
      float us[4] = {0, sp->border[0] / sp->w, 1 - sp->border[2] / sp->w, 1};
      float vs[4] = {0, sp->border[1] / sp->h, 1 - sp->border[3] / sp->h, 1};
      for (int yi = 0; yi < 3; yi++)
        for (int xi = 0; xi < 3; xi++) {
          if (xi == 1 && yi == 1 && !im->fillCenter) continue;
          emitQuad(tex, n->world, xs[xi], ys[yi], xs[xi + 1], ys[yi + 1], us[xi], vs[yi], us[xi + 1], vs[yi + 1], col);
        }
    } else {
      // Filled horizontal/vertical (barres) et Radial360 (cases à cocher des objectifs)
      float k = std::max(0.0f, std::min(1.0f, im->fillAmount));
      if (im->fillMethod == 4 && k < 1)
        emitRadial(tex, n->world, rx, ry, rw, rh, k, im->fillOrigin, im->fillClockwise, col);
      else if (im->fillMethod == 1)
        emitQuad(tex, n->world, rx, ry, rx + rw, ry + rh * k, 0, 0, 1, k, col);
      else
        emitQuad(tex, n->world, rx, ry, rx + rw * k, ry + rh, 0, 0, k, 1, col);
    }
    return;
  }
  if (RawImageC* ri = dynamic_cast<RawImageC*>(g)) {
    emitQuad(ri->tex ? ri->tex->id : 0, n->world, rx, ry, rx + rw, ry + rh, ri->uvX, ri->uvY, ri->uvX + ri->uvW,
             ri->uvY + ri->uvH, col);
    return;
  }
  if (TextC* t = dynamic_cast<TextC*>(g)) {
    if (t->prepFrame != frameNo_) {  // non préparé (ne devrait pas arriver) : généré ici
      prepareText(n, t);
      text->upload();
    }
    for (const TextQuad& q : t->cache) {
      Color c = q.color * col;
      emitQuad(q.tex, n->world, q.x0, q.y0, q.x1, q.y1, q.u0, q.v0, q.u1, q.v1, c, q.skew);
    }
  }
}

void UiScene::prepareText(Node* n, TextC* t) {
  t->prepFrame = frameNo_;
  float rx = n->rectXMin(), ry = n->rectYMin(), rw = n->rw, rh = n->rh;
  // Taille des glyphes en pixels : échelle à l'écran arrondie (1/32). Pendant une animation d'échelle
  // (apparition d'une carte, zoom), les glyphes déjà rastérisés sont étirés ; ils sont refaits à la
  // bonne taille une fois l'échelle stable depuis 4 images (sinon rastérisation à chaque image).
  float ps = std::round(pixelScaleOf(n) * 32.0f) / 32.0f;
  if (ps <= 0) ps = 1.0f / 32.0f;
  if (ps == t->lastScale) t->stableFrames++;
  else { t->stableFrames = 0; t->lastScale = ps; }
  bool content = t->cacheText != t->text || t->cacheW != rw || t->cacheH != rh || t->cacheSize != t->st.fontSize ||
                 t->cacheStyle != t->st.style;
  bool rescale = t->cacheScale != ps && (t->stableFrames >= 4 || t->cacheScale < 0);
  if (content || rescale) {
    t->st.color = Color{1, 1, 1, 1};
    text->generate(t->text, t->st, rx, ry, rw, rh, ps, t->cache);
    t->cacheText = t->text; t->cacheW = rw; t->cacheH = rh; t->cacheScale = ps; t->cacheSize = t->st.fontSize;
    t->cacheStyle = t->st.style;
  }
}

void UiScene::prepareTexts(Node* n) {  // mêmes règles de visibilité que renderNode
  if (!n->activeSelf || n->culled) return;
  for (Component* c : n->comps) {
    if (!c->enabled) continue;
    if (Graphic* g = dynamic_cast<Graphic*>(c)) {
      if (TextC* t = dynamic_cast<TextC*>(g)) prepareText(n, t);
      break;
    }
  }
  for (Node* ch : n->children) prepareTexts(ch);
}

void UiScene::renderNode(Node* n, Color inherit) {
  if (!n->activeSelf || n->culled) return;
  Graphic* gr = nullptr;
  MaskC* mask = nullptr;
  RectMask2DC* rmask = nullptr;
  for (Component* c : n->comps) {
    if (!c->enabled) continue;
    if (!gr) gr = dynamic_cast<Graphic*>(c);
    if (!mask) mask = dynamic_cast<MaskC*>(c);
    if (!rmask) rmask = dynamic_cast<RectMask2DC*>(c);
  }
  bool masking = mask && gr;
  // Mask : le graphique est dessiné normalement (s'il est visible), puis une seconde passe sans couleur
  // porte le pochoir au niveau suivant (un triangle suffit par pixel, les superpositions sont sans effet).
  if (gr && (!masking || mask->showGraphic)) drawGraphic(n, gr);
  if (masking) {
    gfx->beginMaskWrite(false);
    drawGraphic(n, gr);
    gfx->endMaskWrite();
  }
  bool scissor = false;
  if (rmask) {
    float x0, y0, x1, y1;
    if (screenRect(n, x0, y0, x1, y1)) {
      std::array<int, 4> r = {(int)std::floor(x0), (int)std::floor(y0), (int)std::ceil(x1), (int)std::ceil(y1)};
      if (!scissor_.empty()) {
        auto& p = scissor_.back();
        r[0] = std::max(r[0], p[0]); r[1] = std::max(r[1], p[1]); r[2] = std::min(r[2], p[2]); r[3] = std::min(r[3], p[3]);
      }
      scissor_.push_back(r);
      gfx->setScissor(true, r[0], r[1], r[2] - r[0], r[3] - r[1]);
      scissor = true;
    }
  }
  for (Node* c : n->children) renderNode(c, inherit);
  if (scissor) {
    scissor_.pop_back();
    if (scissor_.empty()) gfx->setScissor(false, 0, 0, 0, 0);
    else { auto& p = scissor_.back(); gfx->setScissor(true, p[0], p[1], p[2] - p[0], p[3] - p[1]); }
  }
  if (masking) {
    gfx->beginMaskPop();
    drawGraphic(n, gr);
    gfx->endMaskPop();
  }
}

void UiScene::render() {
  if (!canvas) return;
  layout();
  frameNo_++;
  for (Node* c : canvas->children) prepareTexts(c);
  if (text) text->upload();
  scissor_.clear();
  for (Node* c : canvas->children) renderNode(c, Color{});
  gfx->flush();
}

bool UiScene::screenRect(const Node* n, float& x0, float& y0, float& x1, float& y1) const {
  float t = std::tan(30.0f * 3.14159265f / 180.0f), aspect = (float)gfx->screenW / gfx->screenH;
  float xs[2] = {n->rectXMin(), n->rectXMin() + n->rw}, ys[2] = {n->rectYMin(), n->rectYMin() + n->rh};
  x0 = y0 = 1e9f;
  x1 = y1 = -1e9f;
  for (float x : xs)
    for (float y : ys) {
      Vec3 p = n->world.apply(x, y, 0);
      if (p.z <= 0.01f) return false;
      float sx = (p.x / (p.z * t * aspect) * 0.5f + 0.5f) * gfx->screenW;
      float sy = (p.y / (p.z * t) * 0.5f + 0.5f) * gfx->screenH;
      x0 = std::min(x0, sx); x1 = std::max(x1, sx); y0 = std::min(y0, sy); y1 = std::max(y1, sy);
    }
  return true;
}

bool UiScene::screenToLocal(const Node* n, float sx, float sy, float& lx, float& ly) const {
  // rayon caméra -> plan du nœud (z local = 0)
  float t = std::tan(30.0f * 3.14159265f / 180.0f), aspect = (float)gfx->screenW / gfx->screenH;
  float dx = (sx / gfx->screenW * 2 - 1) * t * aspect, dy = (sy / gfx->screenH * 2 - 1) * t, dz = 1;
  const float* m = n->world.m;
  Vec3 o = {m[12], m[13], m[14]}, ax = {m[0], m[1], m[2]}, ay = {m[4], m[5], m[6]};
  // résout o + a*ax + b*ay = s*(dx,dy,1)
  float A[3][3] = {{ax.x, ay.x, -dx}, {ax.y, ay.y, -dy}, {ax.z, ay.z, -dz}};
  float B[3] = {-o.x, -o.y, -o.z};
  float det = A[0][0] * (A[1][1] * A[2][2] - A[1][2] * A[2][1]) - A[0][1] * (A[1][0] * A[2][2] - A[1][2] * A[2][0]) +
              A[0][2] * (A[1][0] * A[2][1] - A[1][1] * A[2][0]);
  if (std::fabs(det) < 1e-12f) return false;
  auto d3 = [&](int col) {
    float M[3][3];
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) M[r][c] = c == col ? B[r] : A[r][c];
    return M[0][0] * (M[1][1] * M[2][2] - M[1][2] * M[2][1]) - M[0][1] * (M[1][0] * M[2][2] - M[1][2] * M[2][0]) +
           M[0][2] * (M[1][0] * M[2][1] - M[1][1] * M[2][0]);
  };
  lx = d3(0) / det;
  ly = d3(1) / det;
  return true;
}

}  // namespace reigns
