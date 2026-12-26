// Panneaux du menu du royaume : listes des personnages rencontrés, des morts et des
// objectifs, défilement des panneaux (ScrollRect / Scrollbar de uGUI), fenêtre de
// confirmation et réinitialisation de la progression.
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>

#include "core/net.h"
#include "core/save.h"
#include "game/pres.h"

namespace reigns {

namespace {

Component* findType(UiScene& ui, const char* type) {
  for (auto& c : ui.comps) if (c->type == type) return c.get();
  return nullptr;
}

Color colorOf(const Json& j) { return Color{j["r"].f(), j["g"].f(), j["b"].f(), j["a"].f(1)}; }

std::string upperAscii(std::string s) {  // String.ToUpper (les libellés concernés sont déjà en capitales)
  for (char& ch : s) ch = (char)std::toupper((unsigned char)ch);
  return s;
}

// Mathf.SmoothDamp (maxSpeed infini)
float smoothDamp(float current, float target, float& vel, float smoothTime, float dt) {
  smoothTime = std::max(0.0001f, smoothTime);
  float omega = 2.0f / smoothTime;
  float x = omega * dt;
  float e = 1.0f / (1.0f + x + 0.48f * x * x + 0.235f * x * x * x);
  float change = current - target;
  float originalTo = target;
  target = current - change;
  float temp = (vel + omega * change) * dt;
  vel = (vel - omega * temp) * e;
  float out = target + (change + temp) * e;
  if ((originalTo - current > 0.0f) == (out > originalTo)) {
    out = originalTo;
    vel = dt > 0 ? (out - originalTo) / dt : 0;
  }
  return out;
}

// ScrollRect.RubberDelta
float rubberDelta(float over, float viewSize) {
  return (1.0f - 1.0f / (std::fabs(over) * 0.55f / viewSize + 1.0f)) * viewSize * (over < 0 ? -1.0f : 1.0f);
}

}  // namespace

// ---------------------------------------------------------------- listes
void Pres::statListsInit() {
  struct Def { StatList* l; const char* type; const char* field; };
  for (Def d : {Def{&bearersList, "BearersStats", "portraitPrefab"}, Def{&deathsList, "DeathsStats", "portraitPrefab"},
                Def{&objectivesList, "ObjectivesStats", "objectivePrefab"}}) {
    d.l->comp = findType(ui, d.type);
    if (!d.l->comp) continue;
    d.l->content = d.l->comp->node;
    d.l->prefab = (*d.l->comp->data)[d.field].str();
  }
  if ((effectsList.comp = findType(ui, "EffectsStats"))) {
    const Json& j = *effectsList.comp->data;
    effectsList.content = ui.node(j["content"].str());
    effectsList.prefab = j["effectBoxPrefab"].str();
    noEffect = ui.node(j["noeffect"].str());
  }
  dialog = findType(ui, "DialogAct");
  // la fenêtre ne sert qu'à la réinitialisation : la sélection va à « ANNULER » (offerReset) et non à l'action
  // , pour qu'une Croix de trop n'efface rien
  if (dialog)
    for (auto& c : ui.comps)
      if (c->type == "AutoSelectMe")
        for (Node* n = c->node; n; n = n->parent)
          if (n == dialog->node) { c->enabled = false; break; }
  // Le bouton du classement Google Play Games n'a pas d'équivalent sur la Vita :
  // le bouton est masqué ; les meilleurs règnes restent affichés dans le menu (highscore_stats).
  // Son fond (butfond, graphique de sa teinte ColorTint, transparent au repos) est masqué avec lui.
  if (Component* lb = findType(ui, "Leadbut")) {
    lb->node->activeSelf = false;
    if (Component* b = lb->node->comp("Button"))
      if (Component* g = ui.compByKey[(*b->data)["m_TargetGraphic"].str()]) g->node->activeSelf = false;
  }
  // Ajout Vita : bouton « RÉINITIALISER » dans les options, à la place d'un lien (link1 et son
  // fond butlink, inactifs dans la version mobile). Il ouvre la confirmation du jeu.
  for (auto& c : ui.comps) {
    if (c->type != "KingdomAct") continue;
    Node* opt = ui.node((*c->data)["optionsBloc"].str());
    if (!opt) break;
    if (Node* bl = opt->child("butlink")) bl->activeSelf = true;
    if (Node* l1 = opt->child("link1")) {
      l1->activeSelf = true;
      for (Node* ch : l1->children)
        if (TextC* t = ch->get<TextC>()) t->text = game.sceneText("reset");
    }
  }
}

Pres::StatItem* Pres::statItem(StatList& l, size_t i) {
  while (l.items.size() <= i) {
    Node* n = ui.instantiate(l.prefab, l.content);
    if (!n) return nullptr;
    StatItem it;
    it.node = n;
    if (Component* eb = n->comp("EffectBox")) {  // effectBox
      const Json& j = *eb->data;
      it.image = ui.comp<SvgImage>(j["icon"].str());
      it.nick = ui.comp<TextC>(j["title"].str());
      it.text = ui.comp<TextC>(j["description"].str());
    } else if (Component* ob = n->comp("ObjectiveBox")) {  // objectiveStatsElement
      const Json& j = *ob->data;
      it.text = ui.comp<TextC>(j["text"].str());
      it.nick = ui.comp<TextC>(j["nick"].str());
      it.check = ui.comp<ImageC>(j["checkbox"].str());
    } else {  // portrait
      it.image = n->get<SvgImage>();
      if (Node* t = n->child("text")) it.text = t->get<TextC>();
    }
    if (Node* s = n->child("star")) it.star = s->get<SvgImage>();
    if (it.image) it.defImage = it.image->vg;
    if (it.text) { it.defText = it.text->text; it.defTextCol = it.text->color; }
    if (it.nick) { it.defNick = it.nick->text; it.defNickCol = it.nick->color; }
    if (it.check) it.defFill = it.check->fillAmount;
    if (it.star) it.defStar = it.star->enabled;
    l.items.push_back(it);
  }
  StatItem* it = &l.items[i];
  // objet neuf (Instantiate) : valeurs du préfabriqué
  it->node->activeSelf = true;
  it->node->culled = false;
  if (it->image) it->image->vg = it->defImage;
  if (it->text) { it->text->text = it->defText; it->text->color = it->defTextCol; }
  if (it->nick) { it->nick->text = it->defNick; it->nick->color = it->defNickCol; }
  if (it->check) it->check->fillAmount = it->defFill;
  if (it->star) it->star->enabled = it->defStar;
  return it;
}

void Pres::statListsPrewarm() {
  size_t ends = 0;
  for (auto& c : game.hiddenCards) if (c->bearer == B_end) ends++;
  struct W { StatList* l; size_t n; };
  for (W w : {W{&bearersList, bearerNames().size()}, W{&deathsList, ends}, W{&objectivesList, game.objectives.size()}}) {
    if (!w.l->comp || !w.n) continue;
    statItem(*w.l, w.n - 1);
    for (auto& it : w.l->items) it.node->activeSelf = false;
  }
}

void Pres::statListEnd(StatList& l, size_t used, float height) {
  for (size_t i = used; i < l.items.size(); i++) l.items[i].node->activeSelf = false;
  if (l.content) { l.content->sdX = 0; l.content->sdY = height; }                       // set_sizeDelta(0, h)
}

void Pres::fillBearers() {
  StatList& l = bearersList;
  if (!l.comp) return;
  // Enum.GetValues(Bearers) sauf none, anyone, end, lover
  std::vector<int> allB;
  for (int b = 0; b < (int)bearerNames().size(); b++)
    if (b != B_none && b != B_anyone && b != B_end && b != B_lover) allB.push_back(b);
  int col = 0, row = 0;
  float h = 180;
  size_t i = 0;
  for (; i < allB.size(); i++) {
    StatItem* it = statItem(l, i);
    if (!it) break;
    it->node->apX = (float)(-66 + 136 * col);
    it->node->apY = (float)(-180 * row - 80);
    h = (float)(260 + 180 * row);
    int b = allB[i];
    // personnage présent et déjà vu, ou dans seenBearers
    bool seen = std::find(game.seenBearers.begin(), game.seenBearers.end(), b) != game.seenBearers.end();
    for (auto& s : game.bearers) if (s.bearer == b && s.wasSeen) seen = true;
    if (seen) {
      std::string bname = bearerName(b);
      if (it->image) it->image->vg = ui.assets->resourceSvg("bearers/svg_" + bname);  // Resources.Load
      if (it->text) it->text->text = game.sceneText(bname + "_generic");
      // personnage découvert pendant cette session
      for (auto& a : game.achieves)
        if (a.type == AT_character && a.name == bname && it->star) it->star->enabled = true;
    }
    if (++col > 1) { col = 0; row++; }
  }
  statListEnd(l, i, h);
}

void Pres::fillDeaths() {
  StatList& l = deathsList;
  if (!l.comp) return;
  std::vector<Card*> allD;
  for (auto& c : game.hiddenCards) if (c->bearer == B_end) allD.push_back(c.get());
  int col = 0, row = 0;
  float h = 180;
  size_t i = 0;
  for (; i < allD.size(); i++) {
    StatItem* it = statItem(l, i);
    if (!it) break;
    it->node->apX = (float)(-66 + 136 * col);
    it->node->apY = (float)(-180 * row - 80);
    h = (float)(260 + 180 * row);
    Card* c = allD[i];
    bool seen = c->wasSeen || std::find(game.seenEnds.begin(), game.seenEnds.end(), c->bearerVariation) != game.seenEnds.end();
    if (seen) {
      if (it->image) it->image->vg = ui.assets->resourceSvg("bearers/end/" + c->bearerVariation);
      // « nom surnom (début-fin) » du roi mort ainsi, sinon « nomemory »
      std::string txt = game.sceneText("nomemory");
      for (auto& r : game.reigns)
        if (r.endCard == c->bearerVariation) {
          txt = r.name + " " + r.nick + " (" + intToString(r.start) + "-" + intToString(r.end) + ")";
          break;
        }
      if (it->text) it->text->text = txt;
      for (auto& a : game.achieves)
        if (a.type == AT_endcard && a.name == c->name && it->star) it->star->enabled = true;
    }
    if (++col > 1) { col = 0; row++; }
  }
  statListEnd(l, i, h);
}

void Pres::fillObjectives() {
  StatList& l = objectivesList;
  if (!l.comp) return;
  std::vector<Objective*> allO;  // tri stable par état
  for (auto& o : game.objectives) allO.push_back(&o);
  std::stable_sort(allO.begin(), allO.end(), [](const Objective* a, const Objective* b) { return a->state < b->state; });
  int y = -80;
  size_t i = 0;
  for (; i < allO.size(); i++) {
    StatItem* it = statItem(l, i);
    if (!it) break;
    it->node->apX = 0;
    it->node->apY = (float)y;
    Objective* o = allO[i];
    Component* ob = it->node->comp("ObjectiveBox");
    const Json& j = *ob->data;
    bool validated = o->state < OS_active, hidden = o->state >= OS_waiting;
    Color col;
    if (hidden && !validated) {
      col = colorOf(j["hiddenCol"]);  // texte du préfabriqué conservé (« ??? »)
    } else {
      if (!hidden && it->text) it->text->text = o->description;
      if (validated) {
        if (it->check) it->check->fillAmount = 1;
        col = colorOf(j["validCol"]);
      } else {
        col = colorOf(j["activeCol"]);
      }
    }
    if (it->text) it->text->color = col;
    if (it->nick) { it->nick->color = col; it->nick->text = o->title; }
    if (o->state == OS_active && it->star) it->star->enabled = true;  // objectif en cours
    y -= 65;
  }
  statListEnd(l, i, i ? (float)-y : 65.0f);
}

void Pres::fillEffects() {
  StatList& l = effectsList;
  if (!l.comp) return;
  std::vector<const Effect*> live;  // effects.FindAll(active)
  for (auto& e : game.effects) if (e.active) live.push_back(&e);
  if (noEffect) noEffect->activeSelf = live.empty();
  if (live.empty()) {  // noeffect.SetActive(true), contenu et sizeDelta inchangés
    for (auto& it : l.items) it.node->activeSelf = false;
    return;
  }
  float y = 0;
  size_t i = 0;
  for (; i < live.size(); i++) {
    StatItem* it = statItem(l, i);
    if (!it) break;
    // icône Resources.Load("effects/" + tag), titre et description traduits
    const Effect* e = live[i];
    if (it->image) it->image->vg = ui.assets->resourceSvg("effects/" + e->tag);
    if (it->nick) it->nick->text = game.effectText(e->tag, false);
    if (it->text) it->text->text = game.effectText(e->tag, true);
    y = (float)i * -160.0f - 90.0f;  // anchoredPosition (0, i·-160 - 90)
    it->node->apX = 0;
    it->node->apY = y;
  }
  statListEnd(l, i, 160.0f - y);  // content.sizeDelta = (0, 160 - y)
}

void Pres::openStatBloc(const char* field) {
  setBloc("kingdomBloc", false);
  setBloc(field, true);
  // OnEnable des scripts du contenu
  if (!std::strcmp(field, "bearersBloc")) fillBearers();
  else if (!std::strcmp(field, "deathsBloc")) fillDeaths();
  else fillObjectives();
  ui.layout();     // rectangles du panneau qui vient d'apparaître
  scrollFrame();   // éléments hors de la vue écartés dès cette image
}

// ---------------------------------------------------------------- ScrollRect
// Un contenu plus petit que la vue est agrandi autour de son pivot.
bool Pres::scrollContentBounds(Component* sr, float& cMin, float& cMax, float& vMin, float& vMax) {
  const Json& j = *sr->data;
  Node* content = ui.node(j["m_Content"].str());
  Node* view = ui.node(j["m_Viewport"].str());
  if (!view) view = sr->node;
  if (!content || content->parent != view || view->rh <= 0) return false;
  float vh = view->rh;
  vMin = view->rectYMin();
  vMax = vMin + vh;
  float aMin = vMin + content->aminY * vh, aMax = vMin + content->amaxY * vh;
  cMin = aMin + content->apY - content->sdY * content->pivY;
  cMax = aMax + content->apY + content->sdY * (1 - content->pivY);
  float ch = cMax - cMin;
  if (ch < vh) {
    float center = (cMin + cMax) * 0.5f - (vh - ch) * (content->pivY - 0.5f);
    cMin = center - vh * 0.5f;
    cMax = center + vh * 0.5f;
  }
  return true;
}

void Pres::scrollFrame() {  // ScrollRect.OnBeginDrag / OnDrag / OnEndDrag / LateUpdate (axe vertical)
  for (auto& cp : ui.comps) {
    Component* sr = cp.get();
    if (sr->type != "ScrollRect" || !sr->enabled || !sr->node->activeInHierarchy()) continue;
    const Json& j = *sr->data;
    if (!j["m_Vertical"].flag()) continue;
    Node* content = ui.node(j["m_Content"].str());
    float cMin, cMax, vMin, vMax;
    if (!content || !scrollContentBounds(sr, cMin, cMax, vMin, vMax)) continue;
    ScrollState& s = scrolls[sr];
    int movement = j["m_MovementType"].i();  // 0 libre, 1 élastique, 2 limité
    float elasticity = j["m_Elasticity"].f(0.1f);
    float vh = vMax - vMin;
    auto offsetFor = [&](float delta) {  // CalculateOffset
      if (movement == 0) return 0.0f;
      if (cMax + delta < vMax) return vMax - (cMax + delta);
      if (cMin + delta > vMin) return vMin - (cMin + delta);
      return 0.0f;
    };
    // glissement au doigt (seuil de glissement de l'EventSystem : 10 pixels)
    float x0, y0, x1, y1;
    bool inside = ui.screenRect(sr->node, x0, y0, x1, y1) && touchX >= x0 && touchX <= x1 && touchY >= y0 && touchY <= y1;
    float pxPerUnit = (y1 - y0) / std::max(1.0f, sr->node->rh);
    if (touchDown && !s.wasDown) { s.startTouch = touchY; s.dragging = false; s.wasDown = inside; }
    if (!touchDown) { s.dragging = false; s.wasDown = false; }
    if (touchDown && s.wasDown && !s.dragging && std::fabs(touchY - s.startTouch) >= 10) {
      s.dragging = true;  // OnBeginDrag
      s.startTouch = touchY;
      s.startPos = content->apY;
      s.velocity = 0;
    }
    if (s.dragging) {  // OnDrag
      float pos = s.startPos + (touchY - s.startTouch) / pxPerUnit;
      float off = offsetFor(pos - content->apY);
      pos += off;
      if (movement == 1 && off != 0) pos -= rubberDelta(off, vh);
      else if (movement == 2) pos += 0;  // déjà limité par offset
      content->apY = pos;
      scrollContentBounds(sr, cMin, cMax, vMin, vMax);
    }
    // LateUpdate
    float off = offsetFor(0);
    if (!s.dragging && (off != 0 || s.velocity != 0)) {
      float pos = content->apY;
      if (movement == 1 && off != 0) {
        float v = s.velocity;
        pos = smoothDamp(pos, pos + off, v, elasticity, dt);
        if (std::fabs(v) < 1) v = 0;
        s.velocity = v;
      } else if (j["m_Inertia"].flag()) {
        s.velocity *= std::pow(j["m_DecelerationRate"].f(0.135f), dt);
        if (std::fabs(s.velocity) < 1) s.velocity = 0;
        pos += s.velocity * dt;
      } else {
        s.velocity = 0;
      }
      if (movement == 2) { content->apY = pos; scrollContentBounds(sr, cMin, cMax, vMin, vMax); pos += offsetFor(0); }
      content->apY = pos;
      scrollContentBounds(sr, cMin, cMax, vMin, vMax);
      off = offsetFor(0);
    }
    if (s.dragging && j["m_Inertia"].flag() && dt > 0) {
      float nv = (content->apY - s.prevPos) / dt;
      s.velocity += (nv - s.velocity) * std::min(1.0f, dt * 10);
    }
    s.prevPos = content->apY;
    // Ajout : les éléments du contenu entièrement hors de la vue (masque) ne sont ni préparés ni dessinés ;
    // le masque les découpait déjà, l'image est identique (une liste compte jusqu'à 47 dessins vectoriels).
    {
      float aMin = vMin + content->aminY * vh;
      float top = aMin + (content->amaxY - content->aminY) * vh + content->apY + content->sdY * (1 - content->pivY);
      float ch = (content->amaxY - content->aminY) * vh + content->sdY, bottom = top - ch;
      const float margin = 100;  // texte sous le portrait, étoile, ombres
      for (Node* it : content->children) {
        if (it->aminY != it->amaxY) { it->culled = false; continue; }
        float ref = bottom + it->aminY * ch;
        float b0 = ref + it->apY - it->sdY * it->pivY, b1 = ref + it->apY + it->sdY * (1 - it->pivY);
        it->culled = b1 + margin < vMin || b0 - margin > vMax;
      }
    }
    // UpdateScrollbars : taille et valeur de la barre, poignée (Scrollbar.UpdateVisuals)
    if (Component* bar = ui.compByKey[j["m_VerticalScrollbar"].str()]) {
      float ch = cMax - cMin;
      float size = ch > 0 ? std::min(1.0f, std::max(0.0f, (vh - std::fabs(off)) / ch)) : 1;
      float value = ch <= vh ? (vMin > cMin ? 1.0f : 0.0f) : (vMin - cMin) / (ch - vh);
      const Json& b = *bar->data;
      if (Node* hnd = ui.node(b["m_HandleRect"].str())) {
        int d = b["m_Direction"].i();
        bool reverse = d == 1 || d == 3;
        float mv = std::min(1.0f, std::max(0.0f, value)) * (1 - size);
        if (reverse) { hnd->aminY = 1 - mv - size; hnd->amaxY = 1 - mv; }
        else { hnd->aminY = mv; hnd->amaxY = mv + size; }
      }
    }
  }
}

// Scrollbar.OnMove -> Set(value ± stepSize) -> ScrollRect.SetVerticalNormalizedPosition
void Pres::scrollbarStep(Component* bar, float delta) {
  for (auto& cp : ui.comps) {
    Component* sr = cp.get();
    if (sr->type != "ScrollRect" || !sr->node->activeInHierarchy()) continue;
    const Json& j = *sr->data;
    if (ui.compByKey[j["m_VerticalScrollbar"].str()] != bar) continue;
    Node* content = ui.node(j["m_Content"].str());
    float cMin, cMax, vMin, vMax;
    if (!content || !scrollContentBounds(sr, cMin, cMax, vMin, vMax)) return;
    float ch = cMax - cMin, vh = vMax - vMin;
    float value = ch <= vh ? (vMin > cMin ? 1.0f : 0.0f) : (vMin - cMin) / (ch - vh);
    value = std::min(1.0f, std::max(0.0f, value + delta));
    float hidden = ch - vh;
    float target = vMin - value * hidden;
    if (std::fabs(target - cMin) > 0.01f) {
      content->apY += target - cMin;
      scrolls[sr].velocity = 0;
    }
    return;
  }
}

// ---------------------------------------------------------------- confirmation et réinitialisation
bool Pres::dialogOpen() const { return dialog && dialog->node->activeInHierarchy(); }

Node* Pres::navRoot() {
  if (dialogOpen()) return dialog->node;  // la fenêtre (et son fond) recouvre tout l'écran
  return ui.canvas;
}

void Pres::offerReset() {
  if (!dialog || dialog->node->activeSelf) return;
  const Json& j = *dialog->data;
  dialog->node->activeSelf = true;
  dialog->node->setAsLastSibling();
  dialogTime = realtime;
  if (TextC* t = ui.comp<TextC>(j["actionTxt"].str())) t->text = upperAscii(game.sceneText("reset"));
  if (TextC* t = ui.comp<TextC>(j["cancelTxt"].str())) {
    if (t->node->parent) t->node->parent->activeSelf = true;
    t->text = upperAscii(game.sceneText("cancel"));
  }
  if (TextC* t = ui.comp<TextC>(j["labelTxt"].str())) t->text = game.sceneText("reset_label");
  clearWindows();
  menuOpen = true;
  slide.suspended = true;
  selected = nullptr;
  if (keyNav)
    for (Node* ch : dialog->node->children)
      if (ch->name == "cancel")
        if (Component* b = ch->comp("Button")) setSelected(b);
}

void Pres::dialogClose(bool valid) {
  if (!dialogOpen() || realtime - dialogTime < 0.2f) return;
  dialog->node->activeSelf = false;
  invoke("", "DisableMenuNav", nullptr);
  keyConfirm = keyRightUp = false;  // la touche qui ferme ne vaut pas pour l'écran retrouvé
  if (valid) resetGame();
}

// Réinitialisation : la sauvegarde est remplacée par une partie
// vierge (personnages, morts, objectifs, règnes, statistiques), puis le jeu est relancé. Les
// préférences (PlayerPrefs : volumes, voix, langue) ne font pas partie de la sauvegarde : gardées.
void Pres::resetGame() {
  savePending = false;  // plus aucune écriture de la partie en cours après celle-ci
  if (!savePath.empty()) writeFileAtomicAsync(savePath, prefsOnlyToString(game));
  restartRequested = true;
}

}  // namespace reigns
