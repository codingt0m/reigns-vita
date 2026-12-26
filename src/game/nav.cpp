// Navigation des menus aux boutons, sur le modèle de l'EventSystem de Unity : sélection courante,
// sélection à l'ouverture d'un panneau en mode boutons, déclencheurs
// « Select » et transitions de couleur des Selectable (ColorTint).
// Règles reprises de UnityEngine.UI.Selectable (FindSelectable, GetPointOnRectEdge, FindSelectableOnLeft…,
// currentSelectionState), Slider.OnMove / Slider.FindSelectableOnLeft, StandaloneInputModule (répétition
// 0,5 s puis 10 par seconde).
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game/pres.h"

namespace reigns {

namespace {

bool isSelectableType(const std::string& t) {
  return t == "Button" || t == "Slider" || t == "Toggle" || t == "Dropdown" || t == "Scrollbar";
}

void collectSelectables(Node* n, std::vector<Component*>& out) {  // ordre de dessin
  if (!n->activeSelf) return;
  for (Component* c : n->comps)
    if (c->enabled && isSelectableType(c->type)) out.push_back(c);
  for (Node* ch : n->children) collectSelectables(ch, out);
}

int navMode(Component* c) { return (*c->data)["m_Navigation"]["m_Mode"].i(); }
bool interactable(Component* c) { return (*c->data)["m_Interactable"].i(1) != 0; }

Component* findCompIn(UiScene& ui, const char* type) {
  for (auto& c : ui.comps) if (c->type == type) return c.get();
  return nullptr;
}

Color colorOf(const Json& j) { return Color{j["r"].f(), j["g"].f(), j["b"].f(), j["a"].f(1)}; }

}  // namespace

bool Pres::selUsable(Component* c) {
  return c && c->enabled && c->node && c->node->activeInHierarchy() && interactable(c);
}

Component* Pres::selectableOn(Node* n) {
  if (!n) return nullptr;
  for (Component* c : n->comps)
    if (isSelectableType(c->type)) return c;
  return nullptr;
}

void Pres::setSelected(Component* c) {  // EventSystem.SetSelectedGameObject
  if (c == selected) return;
  selected = c;
  if (!c) return;
  for (Component* et : c->node->comps) {
    if (et->type != "EventTrigger") continue;
    const Json& dl = (*et->data)["m_Delegates"];
    for (size_t i = 0; i < dl.size(); i++) {
      if (dl[i]["eventID"].i() != 9) continue;  // EventTriggerType.Select
      const Json& calls = dl[i]["callback"]["m_PersistentCalls"]["m_Calls"];
      for (size_t k = 0; k < calls.size(); k++) {
        Component* target = ui.compByKey[calls[k]["m_Target"].str()];
        invoke(target ? target->type : "", calls[k]["m_MethodName"].str(), target);
      }
    }
  }
}

// Selectable.FindSelectable(dir) : depuis le point du bord de son rectangle dans la direction, le Selectable
// (navigation ≠ None, actif, interactif) qui maximise dot(dir, v) / |v|² parmi ceux devant (dot > 0).
Component* Pres::findSelectable(Component* from, float dx, float dy) {
  float x0, y0, x1, y1;
  if (!ui.screenRect(from->node, x0, y0, x1, y1)) return nullptr;
  float m = std::max(std::fabs(dx), std::fabs(dy));
  float px = (x0 + x1) * 0.5f + (x1 - x0) * 0.5f * dx / m;
  float py = (y0 + y1) * 0.5f + (y1 - y0) * 0.5f * dy / m;
  std::vector<Component*> all;
  collectSelectables(navRoot(), all);
  Component* best = nullptr;
  float bestScore = -1;
  for (Component* s : all) {
    if (s == from || !selUsable(s) || navMode(s) == 0) continue;
    float a0, b0, a1, b1;
    if (!ui.screenRect(s->node, a0, b0, a1, b1)) continue;
    float vx = (a0 + a1) * 0.5f - px, vy = (b0 + b1) * 0.5f - py;
    float dot = dx * vx + dy * vy;
    if (dot <= 0) continue;
    float score = dot / (vx * vx + vy * vy);
    if (score > bestScore) { bestScore = score; best = s; }
  }
  return best;
}

// Selectable.FindSelectableOnUp/Down/Left/Right (dir : 0 haut, 1 bas, 2 gauche, 3 droite)
Component* Pres::findSelectableOn(Component* from, int dir) {
  const Json& nav = (*from->data)["m_Navigation"];
  int mode = nav["m_Mode"].i();
  bool horiz = dir >= 2;
  // Slider / Scrollbar : en navigation automatique, pas de voisin sur l'axe du curseur (la touche le règle)
  if ((from->type == "Slider" || from->type == "Scrollbar") && mode == 3) {
    int d = (*from->data)["m_Direction"].i();
    bool axisH = d == 0 || d == 1;
    if (axisH == horiz) return nullptr;
  }
  if (mode == 4) {
    static const char* keys[] = {"m_SelectOnUp", "m_SelectOnDown", "m_SelectOnLeft", "m_SelectOnRight"};
    Component* c = ui.compByKey[nav[keys[dir]].str()];
    return selUsable(c) ? c : nullptr;
  }
  if (horiz ? !(mode & 1) : !(mode & 2)) return nullptr;
  static const float dirs[4][2] = {{0, 1}, {0, -1}, {-1, 0}, {1, 0}};
  return findSelectable(from, dirs[dir][0], dirs[dir][1]);
}

Component* Pres::defaultSelectable() {  // sélection de repli : l'objet prévu par la scène, sinon le premier Selectable
  for (auto& c : ui.comps)
    if (c->type == "AutoSelectMe" && c->enabled && c->node->activeInHierarchy())
      if (Component* s = selectableOn(c->node))
        if (selUsable(s)) return s;
  std::vector<Component*> all;
  collectSelectables(navRoot(), all);
  for (Component* s : all)
    if (selUsable(s) && navMode(s) != 0) return s;
  return nullptr;
}

void Pres::navMove(int dir) {  // Selectable.OnMove / Slider.OnMove
  if (!selUsable(selected)) { setSelected(defaultSelectable()); return; }
  Component* s = selected;
  bool horiz = dir >= 2;
  if (s->type == "Dropdown" && horiz) {  // ajout Vita : pas de liste déroulante, ←/→ changent la langue
    if (Component* lo = findCompIn(ui, "LanguageOption"))
      if (ui.compByKey[(*lo->data)["dropLang"].str()] == s) {
        langSetValue((langValue + (dir == 3 ? 1 : 11)) % 12);
        if (playSound) playSound(37, -1);
        return;
      }
  }
  if (s->type == "Dropdown" && dir == 1) {  // ajout Vita : ↓ mène au bouton « Appliquer » (à droite de la liste)
    if (Component* lo = findCompIn(ui, "LanguageOption"))
      if (ui.compByKey[(*lo->data)["dropLang"].str()] == s)
        if (Component* ab = selectableOn(ui.node((*lo->data)["applyBut"].str())))
          if (selUsable(ab)) { setSelected(ab); return; }
  }
  Component* to = findSelectableOn(s, dir);
  if (s->type == "Scrollbar" && !to) {  // Scrollbar.OnMove : valeur ± 0,1 (m_NumberOfSteps nul)
    int d = (*s->data)["m_Direction"].i();
    bool axisH = d == 0 || d == 1;
    if (axisH == horiz) {
      bool reverse = d == 1 || d == 3;
      bool plus = dir == 3 || dir == 0;
      int steps = (*s->data)["m_NumberOfSteps"].i();
      float step = steps > 1 ? 1.0f / (steps - 1) : 0.1f;
      scrollbarStep(s, (plus != reverse) ? step : -step);
      return;
    }
  }
  if (s->type == "Slider" && !to) {
    int d = (*s->data)["m_Direction"].i();
    bool axisH = d == 0 || d == 1;
    if (axisH == horiz) {
      bool reverse = d == 1 || d == 3;
      bool plus = dir == 3 || dir == 0;
      float step = 0.1f;  // (maxValue − minValue) · 0,1 (wholeNumbers faux)
      sliderStep(s, (plus != reverse) ? step : -step);
      return;
    }
  }
  if (to) setSelected(to);
}

void Pres::navSubmit() {  // ISubmitHandler : Button.OnSubmit, Toggle.OnSubmit, Dropdown.OnSubmit
  Component* s = selected;
  if (!selUsable(s)) return;
  if (s->type == "Button") clickButton(s);
  else if (s->type == "Toggle" && s->node->name == "togglevo") { toggleVo(); if (playSound) playSound(37, -1); }
  else if (s->type == "Dropdown") {
    if (Component* lo = findCompIn(ui, "LanguageOption"))
      if (ui.compByKey[(*lo->data)["dropLang"].str()] == s) {
        langSetValue((langValue + 1) % 12);  // même effet qu'un toucher (pas de liste déroulante)
        if (playSound) playSound(37, -1);
      }
  }
}

// À appeler quand le menu est ouvert, avant que menuKeys n'efface les touches.
void Pres::navKeys(bool submit) {
  unsigned held = navHeld & 15;
  int fire = -1;
  if (held && held != navPrevHeld) {
    unsigned fresh = held & ~navPrevHeld;
    unsigned pick = fresh ? fresh : held;
    for (int d = 0; d < 4; d++) if (pick & (1u << d)) { fire = d; break; }
    navRepeatT = 0.5f;  // StandaloneInputModule.m_RepeatDelay
  } else if (held) {
    navRepeatT -= dt;
    if (navRepeatT <= 0) {
      for (int d = 0; d < 4; d++) if (held & (1u << d)) { fire = d; break; }
      navRepeatT = 0.1f;  // m_InputActionsPerSecond = 10
    }
  }
  navPrevHeld = held;
  if (fire >= 0) { keyNav = true; navMove(fire); }
  if (submit) {
    keyNav = true;
    if (!selUsable(selected)) setSelected(defaultSelectable());
    else navSubmit();
  }
}

// Une image : pointeur (sélection à l'appui comme Selectable.OnPointerDown), sélection automatique, teintes.
void Pres::selectablesFrame() {
  bool pressedNow = touchDown && !selTouchWas;
  selTouchWas = touchDown;
  // en jeu (menu fermé, rien de sélectionné ni de teinté à l'écran) : seul l'appui compte
  if (!pressedNow && !menuOpen && !selected && !pressedSel && selState.empty() && autoActive.empty()) return;
  std::vector<Component*> all;
  collectSelectables(navRoot(), all);
  auto inside = [&](Component* s, float x, float y) {
    float x0, y0, x1, y1;
    return ui.screenRect(s->node, x0, y0, x1, y1) && x >= x0 && x <= x1 && y >= y0 && y <= y1;
  };
  if (pressedNow) {
    keyNav = false;
    Component* hit = nullptr;
    for (auto it = all.rbegin(); it != all.rend(); ++it)
      if (selUsable(*it) && inside(*it, touchX, touchY)) { hit = *it; break; }
    pressedSel = hit;
    // StandaloneInputModule.DeselectIfSelectionChanged puis Selectable.OnPointerDown
    if (hit && navMode(hit) != 0) setSelected(hit);
    else if (hit != selected) setSelected(nullptr);
  }
  if (!touchDown) pressedSel = nullptr;
  // en mode clavier/manette (curInput ≤ 1), sélectionne son objet
  std::vector<Component*> autos;
  for (auto& c : ui.comps)
    if (c->type == "AutoSelectMe" && c->enabled && c->node->activeInHierarchy()) autos.push_back(c.get());
  for (Component* a : autos) {
    bool was = std::find(autoActive.begin(), autoActive.end(), a) != autoActive.end();
    if (was || !keyNav || !menuOpen) continue;
    Component* s = selectableOn(a->node);
    // ajout Vita : pas de liste déroulante, la langue change sur place ; le bouton « Appliquer » qui apparaît
    // ne prend pas la sélection tant que la liste est sélectionnée
    if (selected && selected->type == "Dropdown" && selUsable(selected)) continue;
    if (selUsable(s)) setSelected(s);
  }
  autoActive.swap(autos);
  // Selectable.DoStateTransition (ColorTint) : Disabled, Pressed, Selected, Highlighted, Normal
  std::map<Component*, int> now;
  for (Component* s : all) {
    if (!s->node->activeInHierarchy()) continue;
    const Json& j = *s->data;
    int st;
    if (!interactable(s)) st = 4;
    else if (pressedSel == s) st = 2;
    else if (selected == s) st = 3;
    else if (touchDown && inside(s, touchX, touchY)) st = 1;
    else st = 0;
    if (j["m_Transition"].i() != 1) continue;
    now[s] = st;
    auto prev = selState.find(s);
    if (prev != selState.end() && prev->second == st) continue;
    Graphic* g = dynamic_cast<Graphic*>(ui.compByKey[j["m_TargetGraphic"].str()]);
    if (!g) continue;
    static const char* names[] = {"m_NormalColor", "m_HighlightedColor", "m_PressedColor", "m_SelectedColor",
                                  "m_DisabledColor"};
    const Json& cs = j["m_Colors"];
    float mul = cs["m_ColorMultiplier"].f(1);
    Color c = colorOf(cs[names[st]]);
    c = Color{c.r * mul, c.g * mul, c.b * mul, c.a * mul};
    // instantané à l'activation (OnEnable), sinon fondu de m_FadeDuration
    g->crossFadeColor(c, prev == selState.end() ? 0.0f : cs["m_FadeDuration"].f(0.1f), true);
  }
  selState.swap(now);
}

}  // namespace reigns
