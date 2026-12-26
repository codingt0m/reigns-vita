// Présentation : cartes, jauges, fonds, duels, fenêtres, menus et écran entre deux règnes.
#include "game/pres.h"

#include "core/save.h"
#include "engine/assets.h"

#include <algorithm>
#include <cstring>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstdlib>

namespace reigns {

static float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }

float quintEaseOut(float t, float b, float c, float d) {
  t = t / d - 1;
  return c * (t * t * t * t * t + 1) + b;
}


Pres::Pres(UiScene& u, Game& g) : ui(u), game(g) {
  // réglages lus dans la scène
  Component* ga = nullptr;
  for (auto& c : ui.comps) if (c->type == "GameAct") { ga = c.get(); break; }
  const Json& d = *ga->data;
  for (auto& c : ui.comps) if (c->type == "DuelAct") game.configure(d, *c->data);
  gameUI = ui.node(d["gameUI"].str());
  interUI = ui.node(d["interUI"].str());
  optionKingdom = ui.node(d["optionKingdom"].str());
  characterRepo = ui.node(d["characterRepo"].str());
  question = ui.comp<TextC>(d["question"].str());
  yearSign = ui.comp<TextC>(d["yearSign"].str());
  inpower = ui.comp<TextC>(d["inpower"].str());
  kingSign = ui.comp<TextC>(d["kingSign"].str());
  ageSign = ui.comp<TextC>(d["ageSign"].str());
  character = ui.comp<TextC>(d["character"].str());
  // position verticale de la question
  questionY = question->node->apY;
  for (Node* n : characterRepo->children) {
    Component* cc = n->comp("CharacterCard");
    if (!cc) continue;
    int b;
    if (!enumParse(bearerNames(), n->name, b)) continue;
    characterCards[b].reset(loadCard(n, "CharacterCard"));
    characterCards[b]->bearer = b;
  }
  auto special = [&](const std::string& field, const std::string& kind) {
    Component* c = ui.compByKey[d[field].str()];
    return std::unique_ptr<PCard>(c ? loadCard(c->node, kind) : nullptr);
  };
  specialsInit();
  intercaleSc = special("intercaleSc", "IntercaleCard");
  effectSc = special("effectSc", "EffectCard");
  endSc = special("endSc", "EndCard");
  objectiveSc = special("objectiveSc", "ObjectiveCard");
  // jauges
  for (size_t k = 0; k < d["uielements"].size(); k++) {
    const Json& ue = d["uielements"][k];
    Component* da = ui.compByKey[ue["datanim"].str()];
    if (!da) continue;
    const Json& j = *da->data;
    std::unique_ptr<PGauge> g(new PGauge);
    g->var = ue["var"].i();
    g->gauge = ui.node(j["gauge"].str());
    g->mask = ui.comp<SvgImage>(j["mask"].str());
    g->skull = ui.comp<SvgImage>(j["skull"].str());
    g->add = ui.comp<TextC>(j["add"].str());
    g->addTrans = g->add ? g->add->node : nullptr;
    g->arrow = ui.comp<SvgImage>(j["arrow"].str());
    g->amount = ui.comp<TextC>(j["amount"].str());
    g->lockIcon = ui.comp<SvgImage>(j["lockIcon"].str());
    g->moveIcon = ui.comp<SvgImage>(j["moveIcon"].str());
    g->unknownArrow = ui.assets->svg(j["unknownArrow"].str());
    auto col = [&](const char* n) { const Json& c = j[n]; return Color{c["r"].f(), c["g"].f(), c["b"].f(), c["a"].f()}; };
    g->dangerCol = col("dangerCol");
    g->lockCol = col("lockCol");
    g->normCol = col("normCol");
    g->normMaskCol = col("normMaskCol");
    if (g->gauge) g->gaugeGra = g->gauge->get<Graphic>();
    if (g->skull) g->skull->enabled = true;
    if (g->arrow) g->arrow->enabled = true;
    if (g->add) g->add->enabled = false;
    if (g->amount) g->amount->enabled = false;
    // OnEnable : couleurs normales (fondu 0,3 s), crâne rouge, aperçu caché
    g->jaugeCol = g->normCol;
    g->maskCol = g->normMaskCol;
    if (g->gaugeGra) g->gaugeGra->crossFadeColor(g->normCol, 0.3f, true);
    if (g->mask) g->mask->crossFadeColor(g->normMaskCol, 0.3f, true);
    if (g->skull) g->skull->color = {1, 0, 0, 1};
    if (g->addTrans) g->addTrans->apY = (float)g->hiddenAdd;
    gauges.push_back(std::move(g));
  }
  // fonds
  for (auto& c : ui.comps)
    if (c->type == "BackgroundAct") {
      const Json& b = *c->data;
      back.mainColor = {b["mainColor"]["r"].f(), b["mainColor"]["g"].f(), b["mainColor"]["b"].f(), b["mainColor"]["a"].f()};
      back.secondColor = {b["secondColor"]["r"].f(), b["secondColor"]["g"].f(), b["secondColor"]["b"].f(), b["secondColor"]["a"].f()};
      back.question = ui.comp<TextC>(b["question"].str());
      back.who = ui.comp<TextC>(b["who"].str());
      back.backUI = ui.comp<Graphic>(b["backUI"].str());
      back.backBottom = ui.node(b["backBottom"].str());
      back.backTop = ui.node(b["backTop"].str());
      back.backDuel = ui.node(b["backDuel"].str());
      for (size_t k = 0; k < b["backs"].size(); k++) back.backs.push_back(ui.comp<SvgImage>(b["backs"][k].str()));
    }
  // écran entre deux règnes
  for (auto& c : ui.comps) {
    if (c->type == "ChronoAct") {
      const Json& j = *c->data;
      chrono.fondInter = ui.node(j["fondInter"].str());
      chrono.deadKingGroup = ui.node(j["deadKingGroup"].str());
      chrono.main = ui.node(j["main"].str());
      chrono.yearSign = ui.node(j["yearSign"].str());
      chrono.year = ui.comp<TextC>(j["year"].str());
      chrono.newkingTxt = ui.node(j["newkingTxt"].str());
      chrono.restartTxt = ui.node(j["restartTxt"].str());
      chrono.gameOver = ui.node(j["gameOver"].str());
      chrono.reignPrefab = j["reignPrefab"].str();
    } else if (c->type == "DeadKingAct") {
      const Json& j = *c->data;
      chrono.dkYears = ui.comp<TextC>(j["yearsTxt"].str());
      chrono.dkIsDead = ui.comp<TextC>(j["isdead"].str());
      chrono.dkHighscore = ui.comp<TextC>(j["highscoreTxt"].str());
    }
  }
  duelInit();
  autoTexts();
  statListsInit();
  // événement des clips turnleft/turnright : le fond de la carte disparaît
  ui.onAnimEvent = [this](Node* n, const std::string& fn) {
    if (fn == "DestroyStar") { ui.destroy(n->parent); return; }
    if (fn != "HideFond") return;
    PCard* c = nullptr;
    for (auto& kv : characterCards) if (kv.second->root == n) c = kv.second.get();
    for (PCard* s : {intercaleSc.get(), effectSc.get(), endSc.get(), objectiveSc.get()}) if (s && s->root == n) c = s;
    if (c && c->fond) c->fond->enabled = false;
  };
}

PCard* Pres::loadCard(Node* n, const std::string& kind) {
  Component* sc = n->comp(kind);
  const Json& d = *sc->data;
  PCard* c = new PCard;
  c->kind = kind;
  c->root = n;
  c->mytrans = ui.node(d["mytrans"].str());
  c->anima = ui.comp<AnimatorC>(d["anima"].str());
  c->sprite = ui.comp<SvgImage>(d["sprite"].str());
  c->fond = ui.comp<SvgImage>(d["fond"].str());
  c->yesSign = ui.comp<TextC>(d["yesSign"].str());
  c->noSign = ui.comp<TextC>(d["noSign"].str());
  c->fondyesno = ui.node(d["fondyesno"].str());
  if (kind == "CharacterCard") {
    c->voType = d["voType"].i();
    c->voPitch = d["voPitch"].f(100);
    c->voCenterFrequ = d["voCenterFrequ"].f();
    c->voFrequGain = d["voFrequGain"].f(1);
    c->voOverlap = d["voOverlap"].f();
    c->voVolume = d["voVolume"].f(1);
    c->voForceVO = d["voForceVO"].flag();
    c->hasEyes = d["hasEyes"].flag();
    c->keepEyes = d["keepEyes"].flag();
    c->blink = ui.assets->svg(d["blink"].str());
    c->eyes = ui.node(d["eyes"].str());
    c->eyesUpMove = d["eyesUpMove"].f(1);
    c->eyesLatMove = d["eyesLatMove"].f(1);
    if (c->eyes) {
      c->eposX = c->eyes->apX;
      c->eposY = c->eyes->apY;
      c->eyesIm = c->eyes->get<SvgImage>();
      c->curEye = c->eyesIm ? c->eyesIm->vg : nullptr;
      c->csizeX = c->eyes->sdX;
      c->csizeY = c->eyes->sdY;
    }
  }
  c->defaultImage = c->sprite ? c->sprite->vg : nullptr;
  c->cardGraphics = c->sprite ? c->sprite->node : nullptr;
  if (c->yesSign) { c->oriCol = c->yesSign->color; c->clCol = c->yesSign->color; }
  c->clCol.a = 0;
  n->sx = n->sy = n->sz = 1;
  if (c->mytrans) { c->mytrans->apX = 0; c->mytrans->apY = -1000; }
  if (c->cardGraphics) c->cardGraphics->activeSelf = false;
  return c;
}

// ---------------------------------------------------------------- cartes
void Pres::cardStopCorout(PCard* c) {
  sched.stop(c->moveFond);
  sched.stop(c->changeYes);
  sched.stop(c->changeNo);
}

CoPtr Pres::moveFondCo(PCard* c, float x, float y) {
  return fnco([this, c, x, y](FnCo& k, float dt) {
    if (k.state == 0) { k.t = 0; k.state = 1; }
    else if (k.t >= 0.5f) { c->fondyesno->apX = x; c->fondyesno->apY = y; return false; }
    float f = clamp01(dt * 10);
    c->fondyesno->apX += (x - c->fondyesno->apX) * f;
    c->fondyesno->apY += (y - c->fondyesno->apY) * f;
    k.t += dt;
    return yieldNull(k);
  });
}

CoPtr Pres::colorCo(TextC* t, Color target) {
  return fnco([t, target](FnCo& k, float dt) {
    if (k.state == 0) { k.t = 0; k.state = 1; }
    else if (k.t >= 0.5f) { t->color = target; return false; }
    float f = clamp01(dt * 20);
    Color c = t->color;
    t->color = {c.r + (target.r - c.r) * f, c.g + (target.g - c.g) * f, c.b + (target.b - c.b) * f,
                c.a + (target.a - c.a) * f};
    k.t += dt;
    return yieldNull(k);
  });
}

void Pres::cardShowDecision(PCard* c, int dec) {
  if (c->decision == dec) return;
  c->decision = dec;
  cardStopCorout(c);
  if (!c->fondyesno) return;
  if (dec == -1) {
    c->moveFond = sched.start(c, moveFondCo(c, c->tposX, c->tposY), dt);
    c->changeYes = sched.start(c, colorCo(c->yesSign, c->clCol), dt);
    c->changeNo = sched.start(c, colorCo(c->noSign, c->oriCol), dt);
  } else if (dec == 0) {
    c->moveFond = sched.start(c, moveFondCo(c, c->oposX, c->oposY), dt);
    c->changeYes = sched.start(c, colorCo(c->yesSign, c->clCol), dt);
    c->changeNo = sched.start(c, colorCo(c->noSign, c->clCol), dt);
  } else if (dec == 1) {
    c->moveFond = sched.start(c, moveFondCo(c, c->tposX, c->tposY), dt);
    c->changeYes = sched.start(c, colorCo(c->yesSign, c->oriCol), dt);
    c->changeNo = sched.start(c, colorCo(c->noSign, c->clCol), dt);
  } else return;
  c->timeSinceGrab = realtime;
}

void Pres::cardUpdate(PCard* c, const std::string& yes, const std::string& no, const std::string& q) {
  if (c->kind == "CharacterCard" && !q.empty()) { /* CharacterCard::Speak (voix : étape audio) */ }
  if (!c->fondyesno) return;
  cardStopCorout(c);
  c->fondyesno->apX = c->oposX;
  c->fondyesno->apY = c->oposY;
  c->fondyesno->qx = c->fondyesno->qy = c->fondyesno->qz = 0;
  c->fondyesno->qw = 1;
  c->noSign->color = c->clCol;
  c->yesSign->color = c->clCol;
  c->yesSign->text = yes;
  c->noSign->text = no;
}

void Pres::cardInit(PCard* c, const std::string& yes, const std::string& no, const std::string& other, int dec) {
  if (c->cardGraphics) c->cardGraphics->activeSelf = true;
  cardUpdate(c, yes, no, other == "" ? std::string() : other);
  if (c->fond) c->fond->enabled = true;
  if (playSound) playSound(3, -1);
  c->timeSinceGrab = realtime;
  if (c->anima) c->anima->play(dec == -1 ? "turnleft" : "turnright");
}

void Pres::cardCustomImage(PCard* c, const std::string& src) {
  if (c->kind == "CharacterCard" && c->hasEyes) {
    if (!c->keepEyes) {
      stopEyes(c);
      if (c->eyes) c->eyes->activeSelf = false;
    }
  }
  if (!c->root->activeInHierarchy() || src.empty()) return;
  if (const SvgAsset* a = ui.assets->resourceSvg("bearers/" + src)) {
    c->sprite->vg = a;
    c->hasCustomImage = true;
  }
}

void Pres::cardDefaultImage(PCard* c) {
  if (c->kind == "CharacterCard" && c->hasEyes && c->hasCustomImage && !c->keepEyes) {
    if (c->eyes) c->eyes->activeSelf = true;
    c->moveEyesCo = sched.start(c, moveEyes(c), dt);
  }
  c->sprite->vg = c->defaultImage;
  c->hasCustomImage = false;
}

void Pres::cardHide(PCard* c) {
  if (c->kind == "CharacterCard") {
    stopEyes(c);
    specialsOnDecision(c, c->decision);
  }
  // la fin « libre » ne passe au noir qu'à la sortie de sa carte
  if (c == endSc.get() && game.card && contains(game.card->bearerVariation, "final_free")) fadeToBlack();
  cardShowDecision(c, 0);
}

void Pres::cardLerpToPos(PCard* c, float x, float y, float k) {
  k = clamp01(k);
  c->mytrans->apX += (x - c->mytrans->apX) * k;
  c->mytrans->apY += (y - c->mytrans->apY) * k;
}

static void quatAngleZ(float deg, float& qz, float& qw) {
  float r = deg * 3.14159265f / 360.0f;
  qz = std::sin(r);
  qw = std::cos(r);
}

void Pres::cardSlerpToPos(PCard* c, float xp, float yp) {
  if (c->fondyesno) { c->fondyesno->qx = c->fondyesno->qy = c->fondyesno->qz = 0; c->fondyesno->qw = 1; }
  float tz, tw;
  quatAngleZ(xp * yp * -0.0012f, tz, tw);
  Node* m = c->mytrans;
  float k = dt * 8;
  if (k > 1) k = 1;
  // Quaternion.Slerp entre deux rotations autour de z
  float a0 = 2 * std::atan2(m->qz, m->qw), a1 = 2 * std::atan2(tz, tw);
  float d = a1 - a0;
  while (d > 3.14159265f) d -= 6.2831853f;
  while (d < -3.14159265f) d += 6.2831853f;
  float a = a0 + d * k;
  m->qx = m->qy = 0;
  m->qz = std::sin(a / 2);
  m->qw = std::cos(a / 2);
}

void Pres::cardRotateTo(PCard* c, float ang) {
  float qz, qw;
  quatAngleZ(ang, qz, qw);
  c->mytrans->qx = c->mytrans->qy = 0;
  c->mytrans->qz = qz;
  c->mytrans->qw = qw;
}

void Pres::cardDisappear(PCard* c, float vx, float vy) {
  float tg = realtime - c->timeSinceGrab - 0.3f;
  float k = tg < 0.2f ? 2.0f : std::min(tg, 4.0f) * 10.0f;
  float x = c->mytrans->apX;
  float s2 = 3.0f / k;
  float ny = vy + dt * (x * x * k) * -0.01f;
  float ax = vx * s2;
  c->mytrans->apX += ax;
  c->mytrans->apY += s2 * ny;
  // Transform.Rotate(0, 0, z) (rotation locale)
  float z = ax * -10.0f / (k + 10.0f) * 0.4f;
  float a = 2 * std::atan2(c->mytrans->qz, c->mytrans->qw) + z * 3.14159265f / 180.0f;
  c->mytrans->qz = std::sin(a / 2);
  c->mytrans->qw = std::cos(a / 2);
}

// ---------------------------------------------------------------- cartes de personnage
void Pres::normalEyes(PCard* c) {
  if (c->hasEyes && c->hasEvil) {
    if (c->eyesIm) c->eyesIm->color = {0.1f, 0.1f, 0.1f, 1};
    c->hasEvil = false;
  }
}

void Pres::stopEyes(PCard* c) {
  sched.stop(c->moveEyesCo);
  sched.stop(c->blinkCo);
  if (c->eyesIm) {
    c->eyesIm->vg = c->curEye;
    c->eyes->sdX = c->csizeX;
    c->eyes->sdY = c->csizeY;
  }
}

CoPtr Pres::blinkCo(PCard* c) {
  return fnco([this, c](FnCo& k, float) {
    switch (k.state) {
      case 0: k.a = 40; k.b = 16; break;  // bsize
      case 1:
        c->eyesIm->vg = c->blink;
        c->eyes->sdX = k.a;
        c->eyes->sdY = k.b;
        k.state = 2;
        return yieldSec(k, globalRandom().range(0.3f, 0.5f));
      case 2:
        c->eyesIm->vg = c->curEye;
        c->eyes->sdX = c->csizeX;
        c->eyes->sdY = c->csizeY;
        break;
    }
    if (c->hasEvil) return false;
    int bi = game.findBearer(c->bearer);
    float vote = bi >= 0 ? game.bearers[bi].vote : 0;
    float w = vote < 0 ? (6.5f - vote) * 0.25f : (vote < 2 ? 10.0f : 20.0f) - vote;
    k.state = 1;
    return yieldSec(k, w + globalRandom().range(0.4f, 0.9f));
  });
}

CoPtr Pres::moveEyes(PCard* c) {
  return fnco([this, c](FnCo& k, float dt) {
    if (k.state == 0) {
      c->blinkCo = sched.start(c, blinkCo(c), dt);
      k.t = 0;
      c->eyes->activeSelf = true;
    } else if (k.state == 1) {
      if (k.t >= 1) { k.state = 2; return yieldSec(k, globalRandom().range(0.2f, 2.0f)); }
    } else if (k.state == 2) {
      k.t = 0;
    }
    float cx = c->mytrans->apX;
    float tx = c->eposX + cx * -0.07f * c->eyesLatMove, ty = c->eposY + std::fabs(cx * 0.08f) * c->eyesUpMove;
    c->eyes->apX += (tx - c->eyes->apX) * 0.2f;
    c->eyes->apY += (ty - c->eyes->apY) * 0.2f;
    k.t += dt * 3;
    k.state = 1;
    return yieldNull(k);
  });
}

void Pres::charInit(PCard* c, const std::string& yes, const std::string& no, const std::string& q, int, int dec) {
  specialsOnInit(c);  // OnInit
  if (c->hasEyes) {
    if (c->eyes) c->eyes->activeSelf = true;
    c->moveEyesCo = sched.start(c, moveEyes(c), dt);
    normalEyes(c);
  } else if (c->eyes) {
    c->eyes->activeSelf = false;
  }
  cardInit(c, yes, no, "", dec);
  // pas de voix pour un texte entièrement en italique, sauf voForceVO
  bool italic = netLength(q) >= 7 && substr(q, 0, 3) == "<i>" && substr(q, netLength(q) - 4) == "</i>";
  if (speak && (c->voForceVO || !italic)) speak(q, c->voType, c->voPitch * 0.01f, c->voOverlap, c->voVolume);
}

// ---------------------------------------------------------------- enchaînement des cartes
PCard* Pres::instantiateCard(int bearer, const std::string& overridesprite) {
  auto it = characterCards.find(bearer);
  if (it == characterCards.end()) return nullptr;
  PCard* c = it->second.get();
  c->root->activeSelf = true;
  c->bearer = bearer;
  if (!overridesprite.empty()) cardCustomImage(c, bearerName(bearer) + "/" + overridesprite);
  return c;
}

void Pres::unsetCard(PCard* c) {
  cardGoToPos(c, 1000.0f, 0);
  cardRotateTo(c, 0);
  if (game.cardType != CT_duel) cardUnset(c);
}

CoPtr Pres::hideCardCo(PCard* c) {
  return fnco([this, c](FnCo& k, float dt) {
    if (k.state == 0) {
      if (!c) return false;
      if (playSound) playSound(2, -1);
      cardHide(c);
      k.t = 0;
      k.a = (float)game.decision;  // dec
      k.state = 1;
    } else if (k.t >= 1) {
      unsetCard(c);
      return false;
    }
    cardDisappear(c, k.a * dt * 2000.0f * k.t, 0);
    k.t += dt * 4;
    return yieldNull(k);
  });
}

void Pres::changeQuestion(const std::string& q) {
  sched.stop(questionCo);
  questionCo = sched.start(this, doChangeQuestion(q), dt);
}

CoPtr Pres::doChangeQuestion(std::string text) {
  return fnco([this, text](FnCo& k, float dt) {
    Node* q = question->node;
    if (k.state == 0) {
      // opos = (0, questionY) ; hidepos = (0, questionY-4) ; showpos = (0, questionY+4)
      question->crossFadeAlpha(0.01f, 0.3f);
      k.t = 0;
      k.state = 1;
    } else if (k.state == 1 && k.t >= 1) {
      question->text = text;
      question->crossFadeAlpha(1.0f, 0.6f);
      q->apX = 0;
      q->apY = questionY + 4;
      k.t = 0;
      k.state = 2;
    } else if (k.state == 2 && k.t >= 1) {
      return false;
    }
    float f = clamp01(k.t);
    if (k.state == 1) {  // vers hidepos
      q->apX += (0 - q->apX) * f;
      q->apY += (questionY - 4 - q->apY) * f;
    } else {  // de showpos vers opos
      q->apX = 0;
      q->apY = (questionY + 4) + (questionY - (questionY + 4)) * f;
    }
    k.t += dt * 4;
    return yieldNull(k);
  });
}

void Pres::displayCharacterVisuals() {
  // Partie visuelle de l'affichage d'une carte (la logique a déjà été exécutée par Game)
  specialsOnCardSelect();
  if (game.cardType == CT_end) {
    cardSc = endSc.get();
    if (!contains(game.card->bearerVariation, "final_free")) fadeToBlack();  // sinon à la sortie (cardHide)
    if (fadeOutMusic) fadeOutMusic(1.25f);
    character->text = "";
    changeQuestion(game.questionText);
    cardInit(cardSc, "", "", "", game.curdec);
    if (!game.card->bearerVariation.empty()) {
      // Resources « bearers/end/<variation> »
      if (const SvgAsset* a = ui.assets->resourceSvg("bearers/end/" + game.card->bearerVariation)) {
        cardSc->sprite->vg = a;
        cardSc->hasCustomImage = true;
      }
    }
    return;
  }
  const BearerState& b = game.bearers[game.curBearer];
  tutoNewCard(b.bearer);
  PCard* c = instantiateCard(b.bearer, "");
  if (!c) return;
  cardSc = c;
  charInit(c, game.yesText, game.noText, game.questionText, game.card->id, game.curdec);
  if (!game.card->bearerVariation.empty()) cardCustomImage(c, bearerName(b.bearer) + "/" + game.card->bearerVariation);
  else if (!b.overridesprite.empty()) cardCustomImage(c, bearerName(b.bearer) + "/" + b.overridesprite);
  else if (c->hasCustomImage) cardDefaultImage(c);
  character->text = game.characterName;
  changeQuestion(game.questionText);
}

CoPtr Pres::doShowNextCard() {
  return fnco([this](FnCo& k, float) {
    switch (k.state) {
      case 0:
        // l'état 0 logique a été fait par Game::transitionBegin
        character->text = "";
        k.state = 1;
        if (cardSc) return yieldCo(k, sched.start(this, hideCardCo(cardSc), dt));
        // fallthrough
      case 1:
        if (game.cardType == CT_end) { game.transitionDisplay(); return false; }  // fin de règne en cours
        if (game.cardType == CT_duel) { k.state = 2; return yieldNull(k); }
        game.transitionDisplay();
        if (game.lastType == CT_character) displayCharacterVisuals();
        else if (game.lastType == CT_intercale) {
          // texte sur la carte (intercaleTxt)
          cardSc = intercaleSc.get();
          cardInit(cardSc, "", "", game.intercale, game.curdec);
          if (Component* ic = cardSc->root->comp("IntercaleCard"))
            if (TextC* t = ui.comp<TextC>((*ic->data)["intercaleTxt"].str())) t->text = game.intercale;
          character->text = "";
        } else if (game.lastType == CT_effect) {
          cardSc = effectSc.get();
          cardInit(cardSc, "", "", "", game.curdec);
          if (game.curEffect >= 0 && game.curEffect < (int)game.effects.size())
            if (Component* ec = cardSc->root->comp("EffectCard")) {
              const Effect& e = game.effects[game.curEffect];
              const Json& j = *ec->data;
              if (SvgImage* icon = ui.comp<SvgImage>(j["icon"].str()))
                if (const SvgAsset* a = ui.assets->resourceSvg("effects/" + e.tag)) icon->vg = a;
              if (TextC* t = ui.comp<TextC>(j["title"].str())) t->text = game.effectText(e.tag, false);
              if (TextC* t = ui.comp<TextC>(j["description"].str())) t->text = game.effectText(e.tag, true);
              bool moving = false;
              for (auto& o : e.outcomes) if (o.display == D_moving) moving = true;
              if (TextC* t = ui.comp<TextC>(j["question"].str())) t->text = game.sceneText(moving ? "effects_move" : "effects");
            }
        }
        cardGoToPos(cardSc, centralX, centralY);
        k.state = 3;
        return yieldSec(k, 0.3f);
      case 2:
        if (!game.transitionReady()) return yieldNull(k);
        game.transitionDisplay();
        if (game.lastType == CT_duel && game.cardType != CT_duel) {
          // le duel est fini, carte suivante normale
          displayCharacterVisuals();
          cardGoToPos(cardSc, centralX, centralY);
        } else if (cardSc) {
          if (cardSc->cardGraphics) cardSc->cardGraphics->activeSelf = true;
          cardUpdate(cardSc, game.yesText, game.noText, game.questionText);
          changeQuestion(game.questionText);
          PCard* c = cardSc;
          float ox = centralX + (float)(game.curdec * 100), oy = centralY;
          sched.start(this, fnco([this, c, ox, oy](FnCo& m, float dt) {
            if (m.state == 0) { m.t = 0; m.state = 1; }
            else if (m.t >= 1) { cardGoToPos(c, centralX, centralY); return false; }
            float f = clamp01(m.t);
            cardGoToPos(c, ox + (centralX - ox) * f, oy + (centralY - oy) * f);
            m.t += dt * 6;
            return yieldNull(m);
          }), dt);
          k.state = 3;
          return yieldSec(k, 0.3f);
        }
        k.state = 3;
        return yieldSec(k, 0.3f);
      case 3:
        saveGame();
        k.state = 4;
        return yieldSec(k, 0.1f);
      case 4:
        game.transitionEnd();
        setDataTexts();
        return false;
    }
    return false;
  });
}

void Pres::setDataTexts() {
  // textes du roi, de l'année et de l'âge
  ageSign->text = intToString(game.getAge());
  // décalage du texte des années de règne selon le nombre de chiffres
  if (!ageSign->node->children.empty()) {
    static float agexpos = ageSign->node->children[0]->apX;  // agexpos
    int a = game.getAge();
    ageSign->node->children[0]->apX = agexpos + (a >= 100 ? 28.0f : (a >= 10 ? 14.0f : 0.0f));
  }
  inpower->text = game.sceneNum("year_in_power", game.getAge());
  yearSign->text = floatToString(game.getFloat(V_year));
  kingSign->text = game.fullKingName();
}

void Pres::initNumbers() {
  game.setNick(game.nickname, "");  // le règne en cours prend le surnom courant (vide pour un nouveau roi)
  for (auto& g : gauges) gaugeSetData(g.get(), floatToInt(game.getFloat(g->var)));
  setDataTexts();
}

// ---------------------------------------------------------------- jauges
void Pres::gaugeUpdateAmount(PGauge* g) {
  if (g->amount) g->amount->text = intToString(g->dataShown);
  if (g->gauge) {
    g->gauge->apX = 0;
    g->gauge->apY = g->dataShown * 0.4f - 40.0f;
  }
}

void Pres::gaugeSetData(PGauge* g, int v) {
  g->dataShown = g->dataReal = v;
  gaugeUpdateAmount(g);
  if (g->skull) g->skull->crossFadeAlpha(0.01f, 1.0f);
}

CoPtr Pres::moveAddCo(PGauge* g, float y) {
  return fnco([g, y](FnCo& k, float dt) {
    if (k.state == 0) {
      k.t = 0;
      k.a = g->addTrans->apX;
      k.state = 1;
    } else if (k.t >= 1) {
      g->addTrans->apX = k.a;
      g->addTrans->apY = y;
      return false;
    }
    g->addTrans->apY += (y - g->addTrans->apY) * clamp01(k.t);
    k.t += dt * 4;
    return yieldNull(k);
  });
}

void Pres::gaugeShowAdd(PGauge* g, bool show) {
  if (!g->addTrans) return;
  if (!show) g->visible = false;
  sched.stop(g->moveAdd);
  g->moveAdd = sched.start(g, moveAddCo(g, (float)(show ? g->shownAdd : g->hiddenAdd)), dt);
}

void Pres::gaugesPreview() {
  // variation annoncée par le choix, pour chaque jauge (valeurs calculées par la logique)
  for (auto& pgp : gauges) {
    PGauge* g = pgp.get();
    Gauge* lg = game.gauge(g->var);
    if (!lg) continue;
    g->dataShown = g->dataReal;
    gaugeUpdateAmount(g);
    if (g->skull) g->skull->crossFadeAlpha(0.01f, 1.0f);
    if (!lg->previewVisible) {
      gaugeShowAdd(g, false);
      continue;
    }
    gaugeShowAdd(g, true);
    // point « inconnu », petit (0,8) ou grand (1,3) selon |variation| < 15
    if (g->arrow) {
      g->arrow->vg = g->unknownArrow;
      float sc = std::abs(lg->previewAdd) < 15 ? 0.8f : 1.3f;
      g->arrow->node->sx = g->arrow->node->sy = sc;
    }
  }
}

CoPtr Pres::reachCo(PGauge* g) {
  // éclair vert (hausse) ou rouge (baisse) de 0,1 s sur la
  // jauge et son masque, retour aux couleurs de repos en 1,2 s, puis la jauge avance d'un point à la fois
  // (attente deltaTime·6 / (écart restant + 1) entre deux points).
  return fnco([this, g](FnCo& k, float) {
    switch (k.state) {
      case 0: k.state = 1; return yieldNull(k);
      case 1: {
        bool up = g->dataReal > g->dataShown;
        Color target = up ? Color{0, 1, 0, 1} : Color{1, 0, 0, 1};
        Color mc = g->maskCol;
        Color m{mc.r + (target.r - mc.r) * 0.2f, mc.g + (target.g - mc.g) * 0.2f, mc.b + (target.b - mc.b) * 0.2f,
                mc.a + (target.a - mc.a) * 0.2f};
        if (g->mask) g->mask->crossFadeColor(m, 0.1f, false);
        if (g->gaugeGra) g->gaugeGra->crossFadeColor(target, 0.1f, true);
        k.state = 2;
        return yieldSec(k, 0.1f);
      }
      case 2:
        if (g->mask) g->mask->crossFadeColor(g->normMaskCol, 1.2f, false);
        if (g->gaugeGra) g->gaugeGra->crossFadeColor(g->jaugeCol, 1.2f, true);
        k.state = 3;
        // fallthrough
      default:
        if (g->dataShown == g->dataReal) return false;
        g->dataShown += g->dataReal < g->dataShown ? -1 : 1;
        gaugeUpdateAmount(g);
        return yieldSec(k, dt * 6.0f / ((float)std::abs(g->dataShown - g->dataReal) + 1.0f));
    }
  });
}

void Pres::gaugesResolve() {
  for (auto& pgp : gauges) {
    PGauge* g = pgp.get();
    Gauge* lg = game.gauge(g->var);
    if (!lg) continue;
    int nv = lg->dataReal;
    if (g->addTrans) {
      sched.stop(g->moveAdd);
      g->addTrans->apY = (float)g->hiddenAdd;
    }
    if (nv != g->dataReal) {
      g->dataReal = nv;
      sched.stop(g->reach);
      g->reach = sched.start(g, reachCo(g), dt);
    }
  }
}

void Pres::startInteraction() {
  cPoX = centralX;
  cPoY = centralY;
  slide.focus = true;
  slide.suspended = false;
  slide.yMin = 0;
  slide.yMax = 1;
  interactionStarted = true;
}

CoPtr Pres::yieldStart() {
  return fnco([this](FnCo& k, float) {
    switch (k.state) {
      case 0: k.state = 1; return yieldSec(k, 0.2f);  // boutons
      case 1:
        if (optionKingdom) optionKingdom->activeSelf = false;
        k.state = 2;
        return yieldSec(k, 0.6f);
      case 2:
        // tutoriel
        startInteraction();
        if (gameMusic) gameMusic(false);
        game.state = GS_transition;
        game.transitionBegin();
        sched.start(this, doShowNextCard(), dt);
        return false;
    }
    return false;
  });
}

// ---------------------------------------------------------------- fonds
CoPtr Pres::fadeTextsCo(Color tcol) {
  return fnco([this, tcol](FnCo& k, float dt) {
    if (k.state == 0) { k.t = 0; k.state = 1; }
    else if (k.t >= 1) { back.question->color = tcol; back.who->color = tcol; return false; }
    float f = clamp01(k.t + 0.05f);
    for (TextC* t : {back.question, back.who}) {
      Color c = t->color;
      t->color = {c.r + (tcol.r - c.r) * f, c.g + (tcol.g - c.g) * f, c.b + (tcol.b - c.b) * f, c.a + (tcol.a - c.a) * f};
    }
    k.t += dt * 0.7f;
    return yieldNull(k);
  });
}

CoPtr Pres::fadeBackgroundCo(Color tcol) {
  return fnco([this, tcol](FnCo& k, float dt) {
    if (k.state == 0) { k.t = 0; k.state = 1; }
    else if (k.t >= 1) { back.backUI->color = tcol; return false; }
    float f = clamp01(k.t + 0.05f);
    Color c = back.backUI->color;
    back.backUI->color = {c.r + (tcol.r - c.r) * f, c.g + (tcol.g - c.g) * f, c.b + (tcol.b - c.b) * f, c.a + (tcol.a - c.a) * f};
    k.t += dt * 0.7f;
    return yieldNull(k);
  });
}

CoPtr Pres::enlargeCo(float targ) {  // largeur des bandeaux et de la colonne
  return fnco([this, targ](FnCo& k, float dt) {
    std::vector<Node*> ns = {back.backBottom, back.backTop, back.backDuel, back.backUI ? back.backUI->node : nullptr};
    if (k.state == 0) { k.t = 0; k.state = 1; }
    else if (k.t >= 1) { for (Node* n : ns) if (n) n->sdX = targ; return false; }
    float f = clamp01(k.t + 0.05f);
    for (Node* n : ns) if (n) n->sdX += (targ - n->sdX) * f;
    k.t += dt * 0.7f;
    return yieldNull(k);
  });
}

void Pres::fadeToLight() {
  // distribution du paquet de dos de cartes
  sched.stop(back.fadeTexts); sched.stop(back.fadeBack); sched.stop(back.enlarge);
  back.fadeTexts = sched.start(&back, fadeTextsCo(back.secondColor), dt);
  back.fadeBack = sched.start(&back, fadeBackgroundCo(back.mainColor), dt);
  back.enlarge = sched.start(&back, enlargeCo(back.isTablet ? 350.0f : 430.0f), dt);
}

void Pres::fadeToBlack() {
  for (SvgImage* b : back.backs) if (b) b->enabled = false;
  sched.stop(back.fadeTexts); sched.stop(back.fadeBack); sched.stop(back.enlarge);
  back.fadeTexts = sched.start(&back, fadeTextsCo(back.mainColor), dt);
  back.fadeBack = sched.start(&back, fadeBackgroundCo(back.secondColor), dt);
  back.enlarge = sched.start(&back, enlargeCo(1600.0f), dt);
}

// l'écriture est faite au début de l'image suivante (flushSave), pas sur l'image où la
// carte apparaît, déjà la plus chargée ; entre les deux, la logique n'a pas bougé (même contenu).
void Pres::saveGame() { savePending = true; }

void Pres::flushSave() {
  if (!savePending) return;
  savePending = false;
  if (onSave) onSave();
  if (!savePath.empty()) writeFileAtomicAsync(savePath, saveToString(game));
}

void Pres::startReignVisuals() {
  // interface de jeu active, écran intermédiaire masqué
  gameUI->activeSelf = true;
  if (interUI) interUI->activeSelf = false;
  question->text = "";
  initNumbers();
  fadeToLight();
}

void Pres::start() {
  // Nouvelle partie. La logique ne lance pas encore la transition :
  // elle part après les attentes du début de règne.
  // gameObject.SetActive(false) (réglages d'écran absents du build mobile)
  for (auto& c : ui.comps)
    if (c->type == "ResolutionOption") c->node->activeSelf = false;
  game.cards = game.readCards(false);
  game.hiddenCards = game.readCards(true);
  for (int b : game.defaultBearers) game.addBearer(b);
  game.oldstate = game.state;
  game.state = GS_start;
  game.decision = 0;
  game.title = game.kingName(game.title);
  game.kingdomStartReign(game.title, game.enumeral(1) + " " + game.sceneText("king"), game.startyear);
  game.effects = game.readEffects();
  game.subscribe(game.updateSubs, Game::SUB_checkEffects);
  game.objectives = game.readObjectives(false);
  statListsPrewarm();
  game.updateActives();
  game.subscribe(game.updateSubs, Game::SUB_checkObjectives);
  // reprise de la partie sauvegardée (fichier principal, sinon fichier temporaire)
  std::string saved = savePath.empty() ? "" : readWholeFile(savePath);
  if (saved.empty() && !savePath.empty()) saved = readWholeFile(savePath + ".tmp");
  if (!saved.empty() && loadFromString(game, saved)) {
    game.questionText = "";
    game.isLive = true;
    for (auto& g : game.gauges) g.setData(floatToInt(game.getFloat(g.var)));
    game.cardType = CT_character;
    game.decision = 0;
    startReignVisuals();
    sched.start(this, yieldStart(), dt);
    return;
  }
  if (!saved.empty()) loadPrefsFromString(game, saved);  // partie réinitialisée : préférences seules
  game.questionText = "";
  game.isLive = true;
  for (auto& g : game.gauges) g.setData(floatToInt(game.getFloat(g.var)));
  game.cardType = CT_character;
  game.decision = 0;
  startReignVisuals();
  sched.start(this, yieldStart(), dt);
}

// ---------------------------------------------------------------- glissement
void Pres::updateSlide(float x, float y) {
  float ax = std::fabs(x);
  float s0 = game.onlyYes ? ax : x;
  float s8 = game.onlyNo ? -ax : s0;
  float mag = ax * 2.4f;
  mag = mag > 1 ? 1 : (mag < 0 ? 1 : mag);
  float e = quintEaseOut(mag, 0, 1, 1);
  if (s8 < 0) e = -e;
  cPoX = centralX + e * 80.0f;
  cPoY = centralY + y * 400.0f;
}

void Pres::startSlide(float x) {
  float ax = std::fabs(x);
  float s0 = game.onlyYes ? ax : x;
  if (game.onlyNo) s0 = -std::fabs(s0);
  if (s0 < 0) game.showDec(-1, 4);
  else if (s0 > 0) game.showDec(1, 5);
  gaugesPreview();
  if (cardSc && game.decisionTextShown) cardShowDecision(cardSc, game.decision);
}

void Pres::stopSlide() {
  cPoX = centralX;
  cPoY = centralY;
  if (game.decision != 0 && cardSc) cardShowDecision(cardSc, 0);
  game.hideDecision();
  gaugesPreview();
}

void Pres::validSlide() {
  if (game.state != GS_interaction) return;
  cPoX = centralX;
  cPoY = centralY;
  bool ending = game.cardType == CT_end;
  game.validateDecision();
  gaugesResolve();
  if (ending) {
    // sortie de la carte de fin, attentes 0,4 s et 0,2 s, logique, écran intermédiaire
    PCard* endc = cardSc;
    sched.start(this, fnco([this, endc](FnCo& k, float) {
      switch (k.state) {
        case 0: k.state = 1; return yieldCo(k, sched.start(this, hideCardCo(endc), dt));
        case 1: k.state = 2; return yieldSec(k, 0.4f);
        case 2: k.state = 3; return yieldSec(k, 0.2f);
        case 3:
          if (endc) unsetCard(endc);
          cardSc = nullptr;
          game.endReignApply();
          saveGame();
          enterInterreign();
          return false;
      }
      return false;
    }), dt);
    return;
  }
  sched.start(this, doShowNextCard(), dt);
}

void Pres::slideFrame() {
  // glissement au doigt, un pas par image
  Slide& s = slide;
  if (!s.focus || s.suspended) return;
  if (realtime < s.waitUntil) return;
  float H = (float)ui.gfx->screenH;
  auto pos = [&](float& x, float& y) {
    x = touchX * 3.0f / H;
    y = (touchY * 0.3f + 0.5f) / H;
  };
  if (s.keyMode) return;
  if (!s.down) {
    if (!touchDown || game.state != GS_interaction) return;
    pos(s.oriX, s.oriY);
    s.tdown = realtime;
    s.isActive = false;
    s.decalX = s.decalY = 0;
    s.down = true;
  }
  if (!touchDown) {
    if (s.isActive && realtime - s.tdown > 0.05f) validSlide();
    else stopSlide();
    s.down = false;
    s.waitUntil = realtime + 0.4f;
    return;
  }
  float px, py;
  pos(px, py);
  float dx = px - s.oriX, dy = py - s.oriY;
  // zone morte stopamo
  float x = dx < 0 ? std::max(-1.0f, std::min(0.0f, dx + s.stopamo)) : std::max(0.0f, std::min(1.0f, dx - s.stopamo));
  s.decalX = x;
  s.decalY = dy;
  float ty = touchY / H;
  bool inBounds = ty <= s.yMax && ty >= s.yMin && std::fabs(x) > 2 * s.stopamo;
  if (inBounds) {
    float side = x < 0 ? -1.0f : 1.0f;
    if (!s.isActive) { s.isActive = true; s.side = -side; }
    if (s.side != side) { s.side = side; startSlide(x); }
  } else if (s.isActive) {
    stopSlide();
    s.isActive = false;
  }
  updateSlide(s.decalX, s.decalY);
}


void Pres::keyFrame() {
  // Mode boutons : relâcher ←/→ incline la carte de ±0,4, appuyer dans le
  // même sens alors que ori y est déjà = relâchement validant, lori suit ori (dt×4).
  // Ajouts Vita : Croix valide l'inclinaison en cours, Rond la retire.
  Slide& s = slide;
  bool any = keyLeftUp || keyRightUp || keyLeftDown || keyRightDown || keyConfirm || keyCancel;
  if (!s.focus || s.suspended || realtime < s.waitUntil || game.state != GS_interaction) {
    keyLeftUp = keyRightUp = keyLeftDown = keyRightDown = keyConfirm = keyCancel = false;
    return;
  }
  if (s.down && !s.keyMode) { keyLeftUp = keyRightUp = keyLeftDown = keyRightDown = keyConfirm = keyCancel = false; return; }
  if (!s.down) {
    if (!(keyLeftUp || keyRightUp)) { keyLeftDown = keyRightDown = keyConfirm = keyCancel = false; return; }
    s.down = true;
    s.keyMode = true;
    s.tdown = realtime;
    s.isActive = false;
    s.lori = 0;
    s.kori = keyLeftUp ? 0.4f : -0.4f;
  } else {
    bool validate = (keyLeftDown && s.kori == 0.4f) || (keyRightDown && s.kori == -0.4f) || (keyConfirm && s.kori != 0);
    if (validate || keyCancel) {
      if (validate && s.isActive && realtime - s.tdown > 0.05f) validSlide();
      else stopSlide();
      s.down = false;
      s.keyMode = false;
      s.waitUntil = realtime + 0.4f;
      keyLeftUp = keyRightUp = keyLeftDown = keyRightDown = keyConfirm = keyCancel = false;
      return;
    }
    if (keyLeftUp) s.kori = 0.4f;
    if (keyRightUp) s.kori = -0.4f;
  }
  (void)any;
  keyLeftUp = keyRightUp = keyLeftDown = keyRightDown = keyConfirm = keyCancel = false;
  s.lori += (s.kori - s.lori) * clamp01(dt * 4);
  float dx = -s.lori;
  float x = dx < 0 ? std::max(-1.0f, std::min(0.0f, dx + s.stopamo)) : std::max(0.0f, std::min(1.0f, dx - s.stopamo));
  s.decalX = x;
  s.decalY = 0;
  if (std::fabs(x) > 2 * s.stopamo) {
    float side = x < 0 ? -1.0f : 1.0f;
    if (!s.isActive) { s.isActive = true; s.side = -side; }
    if (s.side != side) { s.side = side; startSlide(x); }
  } else if (s.isActive) {
    stopSlide();
    s.isActive = false;
  }
  updateSlide(s.decalX, s.decalY);
}


// ---------------------------------------------------------------- duel
void Pres::duelInit() {
  for (auto& c : ui.comps) {
    if (c->type != "DuelAct") continue;
    const Json& j = *c->data;
    duelv.panel = c->node;
    duelv.topUi = ui.node(j["topUi"].str());
    auto fighter = [&](const char* f, Fighter* core) {
      DuelVis::FV v;
      v.core = core;
      Component* fa = ui.compByKey[j[f].str()];
      if (fa) {
        v.node = fa->node;
        v.image = ui.comp<SvgImage>((*fa->data)["image"].str());
        if (v.image) v.baseColor = v.image->color;
        core->ypos = v.node->apY;  // ypos = anchoredPosition.y
      }
      duelv.fighters.push_back(v);
    };
    fighter("king", &game.duel->king);
    fighter("kingGhost", &game.duel->kingGhost);
    fighter("oppo", &game.duel->oppo);
    duelv.knifePrefab = (*ui.compByKey[j["king"].str()]->data)["knifeprefab"].str();
    duelv.pencilPrefab = (*ui.compByKey[j["king"].str()]->data)["pencilprefab"].str();
    if (duelv.panel) duelv.panel->activeSelf = false;
  }
}

void Pres::duelFrame() {
  if (!duelv.panel) return;
  bool on = game.cardType == CT_duel || game.duel->active;
  if (on && !duelv.shown) {
    // panneau actif, le haut de l'écran descend
    duelv.shown = true;
    duelv.panel->activeSelf = true;
    duelv.t = 0;
    duelv.from = 400; duelv.to = 225; duelv.topFrom = -50; duelv.topTo = 200;
  } else if (!on && duelv.shown && duelv.to == 225) {
    // retour du haut de l'écran, puis désactivation
    duelv.t = 0;
    duelv.from = 225; duelv.to = 400; duelv.topFrom = 200; duelv.topTo = -50;
  }
  if (duelv.shown) {
    duelv.t = std::min(1.0f, duelv.t + dt * 2);
    float k = duelv.t;
    duelv.panel->apY = duelv.from + (duelv.to - duelv.from) * k;
    if (duelv.topUi) duelv.topUi->apY = duelv.topFrom + (duelv.topTo - duelv.topFrom) * k;
    if (duelv.to == 400 && k >= 1) { duelv.shown = false; duelv.panel->activeSelf = false; }
  }
  if (!duelv.shown) return;
  game.update(dt);
  static const Color tints[4] = {{1, 1, 1, 1}, {1, 1, 1, 1}, {1, 0.5f, 0.5f, 1}, {0.2f, 0.2f, 0.2f, 1}};
  for (auto& v : duelv.fighters) {
    if (!v.node) continue;
    Fighter& f = *v.core;
    v.node->apX = f.x;
    v.node->apY = f.y;
    v.node->sx = f.scaleX;
    if (v.image) {
      v.image->enabled = f.enabled;
      if (!f.sprite.empty() && f.sprite != v.sprite) {
        v.sprite = f.sprite;
        if (const SvgAsset* a = ui.assets->resourceSvg(f.sprite)) {
          v.image->vg = a;
          // SetNativeSize : taille = bornes du mesh × 10
          if (a->mesh) {
            v.node->sdX = (a->mesh->maxX - a->mesh->minX) * 10.0f;
            v.node->sdY = (a->mesh->maxY - a->mesh->minY) * 10.0f;
          }
        }
      }
      v.image->color = f.color == Fighter::C_base ? v.baseColor : Color{1, 1, 1, 1};
      v.image->crColor = tints[f.tint];
    }
    // couteau et crayon (préfabriqués instanciés à côté du combattant)
    auto proj = [&](bool show, Node*& n, const std::string& prefab, float x, float y, float sc) {
      if (show && !n && !prefab.empty()) n = ui.instantiate(prefab, duelv.panel);
      if (n) {
        n->activeSelf = show;
        n->apX = x; n->apY = y; n->sx = sc * std::fabs(n->sx == 0 ? 1 : n->sx);
      }
    };
    proj(f.knife, v.knife, duelv.knifePrefab, f.knifeX, f.knifeY, f.knifeScale);
    proj(f.pencil, v.pencil, duelv.pencilPrefab, f.pencilX, f.pencilY, f.pencilScale);
  }
}


// 0,5 s, son 27, huit étoiles à 0,05 s d'intervalle, puis la case se remplit
// en 0,5 s
void Pres::modalCheckFrame() {
  if (!modal.check) return;
  if (modal.checkStep <= 8) {
    modal.checkWait -= dt;
    if (modal.checkWait > 0) return;
    if (modal.checkStep == 0) {
      if (playSound) playSound(27, -1);
    } else if (modal.starParent && !modal.starPrefab.empty()) {
      if (Node* star = ui.instantiate(modal.starPrefab, modal.starParent)) {
        star->setSiblingIndex(0);  // SetAsFirstSibling : derrière la fenêtre
        star->sx = star->sy = globalRandom().range(0.5f, 1.0f);
        star->setRotationZ(globalRandom().range(0.0f, 360.0f));
      }
    }
    if (++modal.checkStep <= 8) { modal.checkWait = 0.05f; return; }
  } else {
    modal.checkFill += dt * 2;
  }
  modal.check->fillAmount = std::min(1.0f, modal.checkFill);
  if (modal.checkFill >= 1) modal.check = nullptr;
}

// ---------------------------------------------------------------- fenêtres modales
void Pres::modalFrame() {
  if (!modal.cur && !modal.queue.empty()) {
    Modal m = modal.queue.front();
    modal.queue.erase(modal.queue.begin());
    Node* modalUI = nullptr;
    std::string modalPrefab;
    for (auto& c : ui.comps)
      if (c->type == "GameAct") {
        modalUI = ui.node((*c->data)["modalUI"].str());
        modalPrefab = (*c->data)["modalPrefab"].str();
      }
    if (!modalUI || modalPrefab.empty()) return;
    Node* root = ui.instantiate(modalPrefab, modalUI);
    if (!root) return;
    Component* ma = root->comp("ModalAct");
    const Json& j = *ma->data;
    // contenu selon le type
    const char* field = m.type == 2 ? "effectPrefab" : m.type == 3 ? "achievementPrefab" : m.type == 4 ? "highscorePrefab" : "objectivePrefab";
    std::string contentPrefab = j[field].str();
    if (m.type == 5)  // « nouvelles cartes » : autre préfabriqué
      for (auto& c : ui.comps)
        if (c->type == "ObjectiveAct") contentPrefab = (*c->data)["newcardsPrefab"].str();
    Node* contentBox = ui.node(j["contentBox"].str());
    Node* content = contentBox ? ui.instantiate(contentPrefab, contentBox) : nullptr;
    modal.check = nullptr;
    if (content) {
      if (Component* ob = content->comp("ObjectiveBox")) {
        // texte de l'objectif et surnom (« nick », bannière)
        std::string txt = m.s, title;
        for (auto& o : game.objectives)
          if (o.name == m.s) { txt = o.description.empty() ? o.title : o.description; title = o.title; }
        if (TextC* t = ui.comp<TextC>((*ob->data)["text"].str())) t->text = txt;
        if (TextC* t = ui.comp<TextC>((*ob->data)["nick"].str())) t->text = title;
        modal.nick = title;
        modal.nickId = m.s;
        // la case se coche pendant la descente de la fenêtre
        modal.check = ui.comp<ImageC>((*ob->data)["checkbox"].str());
        modal.starPrefab = (*ob->data)["starPrefab"].str();
        modal.starParent = content->parent && content->parent->parent ? content->parent->parent->parent : nullptr;
        modal.checkStep = 0;
        modal.checkWait = 0.5f;
        modal.checkFill = 0;
      } else if (Component* ab = content->comp("AchieveBox")) {
        if (TextC* t = ui.comp<TextC>((*ab->data)["titleTxt"].str())) t->text = m.s;
        if (TextC* t = ui.comp<TextC>((*ab->data)["descriptTxt"].str())) t->text = m.s2;
        if (playSound) playSound((*ab->data)["sfx"].i(), -1);
      } else if (Component* nb = content->comp("NewsetBox")) {
        // nom du lot de cartes
        if (TextC* t = ui.comp<TextC>((*nb->data)["setTxt"].str())) t->text = m.s;
        for (Node* n : content->children)
          if (n->name == "newcards")
            if (TextC* t = n->get<TextC>()) t->text = game.sceneText("newcards");
        // sfx_ui_new_cards après 0,2 s
        sched.start(this, fnco([this](FnCo& k, float) {
          if (k.state == 0) { k.state = 1; return yieldSec(k, 0.2f); }
          if (playSound) playSound(29, -1);
          return false;
        }), dt);
      }
    }
    if (m.type == 0 && playSound) playSound(30, -1);  // sfx_ui_objective_unlock_in_game
    modal.cur = root;
    modal.box = root;
    modal.t = 0;
    modal.closing = false;
    // son 13, prêt à passer après 1,2 s, descente de (0, 410)
    // vers (0, 0) (decalY) en 1 s, puis compte à rebours de skipdelay et Close
    if (playSound) playSound(13, -1);
    if (modal.box) { modal.box->apX = 0; modal.box->apY = 410; }
    modal.readyAt = realtime + 1.2f;
    modal.until = m.delay > 0 ? modal.readyAt + m.delay : 1e30f;
    modal.wasDown = touchDown;
    slide.suspended = true;
  }
  if (!modal.cur) return;
  modalCheckFrame();  // continue pendant la fermeture, s'arrête avec la destruction de la fenêtre
  if (modal.closing) {
    // de la position courante vers (0, -700) en 0,25 s, puis Destroy
    if (modal.t >= 1) {
      ui.destroy(modal.cur);
      modal.cur = nullptr;
      modal.box = nullptr;
      // fin de la fermeture : le roi prend le surnom
      if (!modal.nick.empty()) {
        game.setNick(modal.nick, modal.nickId);
        kingSign->text = game.fullKingName();
        modal.nick.clear();
      }
      return;
    }
    float k = 1.0f - std::sqrt(std::max(0.0f, 1.0f - modal.t * modal.t));
    if (modal.box) modal.box->apY = modal.closeFrom + (-700.0f - modal.closeFrom) * clamp01(k);
    modal.t += dt * 4;
    return;
  }
  if (modal.t < 1 && modal.box) {
    float u = modal.t - 1.0f;
    modal.box->apY = 410.0f * (1.0f - std::sqrt(std::max(0.0f, 1.0f - u * u)));
  } else if (modal.box) {
    modal.box->apY = 0;
  }
  modal.t += dt;
  bool tap = (!touchDown && modal.wasDown) || keyConfirm;
  modal.wasDown = touchDown;
  if (realtime >= modal.until || (tap && realtime >= modal.readyAt)) {
    modal.closing = true;
    modal.t = 0;
    modal.closeFrom = modal.box ? modal.box->apY : 0;
    if (modal.queue.empty()) slide.suspended = false;
    keyConfirm = false;
  }
}

// cartes du fantôme (tutoriel) -> jauges grisées, ambiance et mixage « ghost »
void Pres::tutoNewCard(int bearer) {
  if (bearer == B_ghost) {
    if (ghostly) return;
    showDataCol(false);
    if (playSoundFade) playSoundFade(36, true);
    if (snapshot) snapshot("ghost", 1.0f);
    ghostly = true;
  } else if (ghostly) {
    showDataCol(true);
    if (fadeStopSound) fadeStopSound(36);
    if (snapshot) snapshot("Default", 1.0f);
    ghostly = false;
  }
}

// couleurs normales ou (1, 1, 1, 0,2)
void Pres::showDataCol(bool yes) {
  for (auto& g : gauges) {
    Color jc = yes ? g->normCol : Color{1, 1, 1, 0.2f};
    Color mc = yes ? g->normMaskCol : Color{1, 1, 1, 0.2f};
    g->jaugeCol = jc;
    g->maskCol = mc;
    if (g->gaugeGra) { g->gaugeGra->enabled = yes; g->gaugeGra->crossFadeColor(jc, 0.6f, true); }
    if (g->mask) g->mask->crossFadeColor(mc, 0.6f, true);
  }
}


// ---------------------------------------------------------------- boutons et menus (Button.onClick sérialisés)
static void collectButtons(Node* n, std::vector<Component*>& out) {
  if (!n->activeSelf) return;
  for (Component* c : n->comps)
    if (c->type == "Button" && c->enabled) out.push_back(c);
  for (Node* ch : n->children) collectButtons(ch, out);
}

static Component* findComp(UiScene& ui, const char* type) {
  for (auto& c : ui.comps) if (c->type == type) return c.get();
  return nullptr;
}

bool Pres::tapButton(float x, float y) {
  // case « voix » des options (Toggle)
  for (auto& c : ui.comps)
    if (c->type == "Toggle" && c->node->name == "togglevo" && c->node->activeInHierarchy()) {
      float x0, y0, x1, y1;
      if (ui.screenRect(c->node, x0, y0, x1, y1) && x >= x0 && x <= x1 && y >= y0 && y <= y1) { toggleVo(); return true; }
    }
  if (Component* lo = findComp(ui, "LanguageOption"))
    if (Component* dd = ui.compByKey[(*lo->data)["dropLang"].str()])
      if (dd->node->activeInHierarchy()) {
        float x0, y0, x1, y1;
        if (ui.screenRect(dd->node, x0, y0, x1, y1) && x >= x0 && x <= x1 && y >= y0 && y <= y1) {
          langSetValue((langValue + 1) % 12);
          if (playSound) playSound(37, -1);
          return true;
        }
      }
  std::vector<Component*> bs;
  collectButtons(navRoot(), bs);
  // le bouton dessiné en dernier est au-dessus
  for (auto it = bs.rbegin(); it != bs.rend(); ++it) {
    float x0, y0, x1, y1;
    if (!ui.screenRect((*it)->node, x0, y0, x1, y1)) continue;
    if (x < x0 || x > x1 || y < y0 || y > y1) continue;
    return clickButton(*it);
  }
  return false;
}

bool Pres::clickButton(Component* b) {  // Button.onClick (appels persistants)
  const Json& calls = (*b->data)["m_OnClick"]["m_PersistentCalls"]["m_Calls"];
  for (size_t k = 0; k < calls.size(); k++) {
    Component* target = ui.compByKey[calls[k]["m_Target"].str()];
    invoke(target ? target->type : "", calls[k]["m_MethodName"].str(), target);
  }
  if (playSound) playSound(37, -1);  // sfx_ui_button_press
  return calls.size() > 0;
}

Component* Pres::buttonNamed(const char* name) {  // bouton actif portant ce nom (le dernier dessiné)
  std::vector<Component*> bs;
  collectButtons(navRoot(), bs);
  for (auto it = bs.rbegin(); it != bs.rend(); ++it)
    if ((*it)->node->name == name) return *it;
  return nullptr;
}

void Pres::menuKeys() {
  bool menu = keyMenu, prev = keyTabPrev, next = keyTabNext, cancel = keyCancel && menuOpen;
  if (menu || prev || next || keyLeftDown || keyRightDown || keyConfirm) keyNav = true;
  keyMenu = keyTabPrev = keyTabNext = false;
  if (menuOpen && !menu && !cancel) navKeys(keyConfirm);
  else navPrevHeld = navHeld & 15;
  if (menuOpen) keyLeftDown = keyLeftUp = keyRightDown = keyRightUp = keyConfirm = keyCancel = false;
  if (menuOpen && (menu || cancel)) {
    // fenêtre de confirmation : Rond et START annulent (son bouton « quit » est l'action)
    if (dialogOpen()) { if (Component* c = buttonNamed("cancel")) clickButton(c); return; }
    if (Component* q = buttonNamed("quit")) clickButton(q);
    else invoke("", "DisableMenuNav", nullptr);
    return;
  }
  if (!menuOpen && menu && gameUI && gameUI->activeInHierarchy() && chrono.phase == 0 && !modal.cur) {
    // même action que la barre des jauges
    for (auto& c : ui.comps)
      if (c->type == "Button" && c->enabled && c->node->name == "but" && c->node->activeInHierarchy() &&
          c->node->parent && c->node->parent->name == "top") { clickButton(c.get()); break; }
    return;
  }
  if (menuOpen && (prev || next)) {
    static const char* tabs[] = {"kingdomBut", "effectBut", "optionsBut"};
    static const char* blocs[] = {"kingdomBloc", "effectsBloc", "optionsBloc"};
    int cur = 0;
    for (auto& c : ui.comps)
      if (c->type == "KingdomAct")
        for (int i = 0; i < 3; i++)
          if (Node* n = ui.node((*c->data)[blocs[i]].str()))
            if (n->activeInHierarchy()) cur = i;
    int to = (cur + (next ? 1 : 2)) % 3;
    if (Component* b = buttonNamed(tabs[to])) clickButton(b);
  }
}

void Pres::setBloc(const char* field, bool on) {
  for (auto& c : ui.comps)
    if (c->type == "KingdomAct")
      if (Node* n = ui.node((*c->data)[field].str())) n->activeSelf = on;
}

void Pres::clearWindows() {
  for (const char* f : {"kingdomBloc", "effectsBloc", "optionsBloc", "bearersBloc", "deathsBloc", "objectivesBloc"})
    setBloc(f, false);
}

void Pres::updateStats() {
  Component* ka = nullptr;
  for (auto& c : ui.comps) if (c->type == "KingdomAct") ka = c.get();
  if (!ka) return;
  const Json& j = *ka->data;
  auto setAch = [&](int idx, int value, int total) {
    if (TextC* t = ui.comp<TextC>(j["achieveTxts"][idx].str())) t->text = intToString(value) + "/" + intToString(total);
  };
  int fulfilled = 0;
  for (auto& o : game.objectives) if (o.state <= OS_assigned) fulfilled++;
  setAch(0, fulfilled, (int)game.objectives.size());
  int ends = 0, seenEnds = 0;
  for (auto& c : game.hiddenCards) if (c->bearer == B_end) { ends++; if (c->wasSeen) seenEnds++; }
  setAch(1, seenEnds, ends);
  setAch(2, (int)game.seenBearers.size(), (int)game.defaultBearers.size() + 20);
  int seen = 0;
  for (auto& c : game.cards) if (c->wasSeen) seen++;
  setAch(3, seen, (int)game.cards.size());
  std::vector<Reign> rs = game.reigns;
  std::stable_sort(rs.begin(), rs.end(), [](const Reign& a, const Reign& b) { return a.end - a.start > b.end - b.start; });
  for (size_t i = 0; i < j["scoreKingTxts"].size() && i < rs.size(); i++) {
    if (TextC* t = ui.comp<TextC>(j["scoreKingTxts"][i].str())) t->text = rs[i].name + " " + rs[i].nick;
    int len = rs[i].end - rs[i].start;
    if (TextC* t = ui.comp<TextC>(j["scoreYearsTxts"][i].str())) t->text = intToString(len) + " " + game.sceneNum("year_in_power", len);
  }
}

void Pres::invoke(const std::string& type, const std::string& m, Component* target) {
  if (m == "OpenStats") { clearWindows(); updateStats(); setBloc("kingdomBloc", true); menuOpen = true; slide.suspended = true; }
  else if (m == "OpenEffects") { clearWindows(); setBloc("effectsBloc", true); fillEffects(); ui.layout(); scrollFrame(); menuOpen = true; slide.suspended = true; }
  else if (m == "OpenOptions") { clearWindows(); setBloc("optionsBloc", true); langInit(); syncToggleVo(0); menuOpen = true; slide.suspended = true; }
  else if (m == "ApplyLang") applyLang();
  else if (m == "OpenObjectives") openStatBloc("objectivesBloc");
  else if (m == "OpenBearers") openStatBloc("bearersBloc");
  else if (m == "OpenDeaths") openStatBloc("deathsBloc");
  else if (m == "CloseBlocs") {
    for (const char* f : {"bearersBloc", "deathsBloc", "objectivesBloc"}) setBloc(f, false);
    invoke("", "OpenStats", nullptr);
  }
  else if (m == "ActionDo") dialogClose(true);
  else if (m == "Cancel") dialogClose(false);
  else if (m == "Open" && type == "OpenLink") offerReset();  // ajout Vita : link1 devient « RÉINITIALISER »
  else if (m == "DisableMenuNav") { clearWindows(); menuOpen = false; selected = nullptr; if (modal.queue.empty() && !modal.cur) slide.suspended = false; }
  else if (m == "SwitchGauge") {
    // affichage chiffré (amount/add) au lieu du crâne et du point
    for (auto& g : gauges)
      if (target && g->gauge && target->node == g->gauge->parent) {
        bool numbers = g->amount && !g->amount->enabled;
        if (g->skull) g->skull->enabled = !numbers;
        if (g->arrow) g->arrow->enabled = !numbers;
        if (g->amount) g->amount->enabled = numbers;
      }
  }
  // services Android et options d'écran retirés
}

// texte de scène « nom de l'objet » (indice txtId) + suffixe éventuel
void Pres::autoTexts() {
  for (auto& c : ui.comps) {
    if (c->type != "AutoText") continue;
    const Json& j = *c->data;
    if (!j["retrieveText"].flag()) continue;
    TextC* t = c->node->get<TextC>();
    if (!t) continue;
    std::string v = game.sceneText(c->node->name, j["txtId"].i());
    if (!v.empty()) t->text = v;
  }
}


// ---------------------------------------------------------------- options
// volumes en dB = 20·log10(v), posés sur les groupes du mixeur ;
// voix coupées ou non. Valeurs conservées dans les préférences (PlayerPrefs -> sauvegarde).
static float linToDb(float v) { return v <= 0.0001f ? -80.0f : 20.0f * std::log10(v); }

void Pres::applyVolumes() {
  if (!setMixerParam) return;
  setMixerParam("Music", linToDb(optMusic));   // volMusic
  setMixerParam("External", linToDb(optSfx));  // externalVolume
  setMixerParam("VO", optVo ? NAN : -80.0f);
}

void Pres::loadOptions() {
  float v;
  auto it = game.prefs.find("volMusic");
  if (it != game.prefs.end() && tryParseFloat(it->second, v)) optMusic = v;
  it = game.prefs.find("volExternal");
  if (it != game.prefs.end() && tryParseFloat(it->second, v)) optSfx = v;
  it = game.prefs.find("volSpeech");
  if (it != game.prefs.end()) optVo = it->second != "0";
  applyVolumes();
}

void Pres::sliderSet(const std::string& m, float v) {
  float* val = m == "MusicVolumeAndSave" ? &optMusic : m == "SfxVolumeAndSave" ? &optSfx : nullptr;
  if (!val) return;
  *val = v < 0 ? 0 : (v > 1 ? 1 : v);
  game.prefs[m == "MusicVolumeAndSave" ? "volMusic" : "volExternal"] = floatToString(*val);
  applyVolumes();
}

void Pres::sliderStep(Component* c, float delta) {  // Slider.OnMove : value ± stepSize
  const Json& calls = (*c->data)["m_OnValueChanged"]["m_PersistentCalls"]["m_Calls"];
  if (!calls.size()) return;
  std::string m = calls[0]["m_MethodName"].str();
  float cur = m == "MusicVolumeAndSave" ? optMusic : m == "SfxVolumeAndSave" ? optSfx : 0;
  sliderSet(m, cur + delta);
}

void Pres::optionsFrame() {
  Node* opt = nullptr;
  for (auto& c : ui.comps)
    if (c->type == "KingdomAct") opt = ui.node((*c->data)["optionsBloc"].str());
  if (!opt || !opt->activeInHierarchy()) return;
  for (auto& c : ui.comps) {
    if (c->type == "Slider" && c->node->activeInHierarchy()) {
      const Json& j = *c->data;
      const Json& calls = j["m_OnValueChanged"]["m_PersistentCalls"]["m_Calls"];
      if (!calls.size()) continue;
      std::string m = calls[0]["m_MethodName"].str();
      float* val = m == "MusicVolumeAndSave" ? &optMusic : m == "SfxVolumeAndSave" ? &optSfx : nullptr;
      if (!val) continue;
      float x0, y0, x1, y1;
      if (touchDown && ui.screenRect(c->node, x0, y0, x1, y1) && touchY >= y0 - 10 && touchY <= y1 + 10 &&
          touchX >= x0 - 10 && touchX <= x1 + 10) {
        float v = (touchX - x0) / std::max(1.0f, x1 - x0);
        sliderSet(m, v);
      }
      // visuel : remplissage et poignée
      if (Node* fill = ui.node(j["m_FillRect"].str())) fill->amaxX = *val;
      if (Node* h = ui.node(j["m_HandleRect"].str())) { h->aminX = h->amaxX = *val; }
    }
  }
}

void Pres::toggleVo() {
  optVo = !optVo;
  game.prefs["volSpeech"] = optVo ? "1" : "0";
  applyVolumes();
  syncToggleVo(0.1f);
}

void Pres::syncToggleVo(float dur) {  // Toggle.PlayEffect : graphic.CrossFadeAlpha(isOn ? 1 : 0, 0,1 s)
  for (auto& c : ui.comps)
    if (c->type == "Toggle" && c->node->name == "togglevo")
      if (Graphic* g = ui.comp<Graphic>((*c->data)["graphic"].str())) g->crossFadeAlpha(optVo ? 1.0f : 0.0f, dur);
}


// ---------------------------------------------------------------- langue
// langs et langsDisplay
static const char* kLangs[] = {"en", "tu", "ko", "jp", "sc", "tc", "it", "fr", "es", "de", "ru", "bp"};
static const char* kLangsDisplay[] = {"English", "Türk", "Korean", "日本語", "简体中文",
                                      "繁体中文", "Italian", "Français", "Español", "Deutsch",
                                      "РУССКИЙ", "Português"};


void Pres::langSetValue(int v) {
  Component* lo = findComp(ui, "LanguageOption");
  if (!lo) return;
  langValue = v;
  if (Component* dd = ui.compByKey[(*lo->data)["dropLang"].str()])
    if (TextC* cap = ui.comp<TextC>((*dd->data)["m_CaptionText"].str())) cap->text = kLangsDisplay[v];
  // applyBut.SetActive(value != langid)
  if (Node* ab = ui.node((*lo->data)["applyBut"].str())) ab->activeSelf = langValue != langId;
}

void Pres::langInit() {
  langId = 0;
  for (int i = 0; i < 12; i++) if (game.lang == kLangs[i]) langId = i;
  langSetValue(langId);
}

void Pres::applyLang() {
  if (langValue == langId) return;
  game.prefs["language"] = kLangs[langValue];
  if (playSound) playSound(38, -1);
  saveGame();
  restartRequested = true;
}

void Pres::gameUpdate() {
  if (game.state == GS_interaction && cardSc) {
    cardLerpToPos(cardSc, cPoX, cPoY, dt * 10);
    cardSlerpToPos(cardSc, cPoX, cPoY);
  }
}

void Pres::applyGauges() {
  // affichage provisoire des jauges : hauteur du masque
}

// ---------------------------------------------------------------- écran entre deux règnes
// Interface de jeu masquée ; l'écran affiche
// les années du roi défunt ; un toucher masque le roi mort et ouvre la
// frise ; un glissement validé
// lance le règne suivant.
void Pres::enterInterreign() {
  slide.focus = false;
  gameUI->activeSelf = false;
  if (interUI) interUI->activeSelf = true;
  if (chrono.fondInter) chrono.fondInter->activeSelf = false;
  if (chrono.deadKingGroup) chrono.deadKingGroup->activeSelf = true;
  // Fin « final_ » (état gameover) : le règne terminé est le dernier, aucun nouveau roi n'a été créé.
  const bool over = game.state == GS_gameover;
  const size_t back = over ? 1 : 2, nr = game.reigns.size();
  const Reign* last = nr >= back ? &game.reigns[nr - back] : nullptr;
  if (chrono.dkYears && last) chrono.dkYears->text = intToString(last->start) + " - " + intToString(last->end);
  // texte de mort, ou de départ en fin de partie
  if (chrono.dkIsDead) chrono.dkIsDead->text = game.sceneText(over ? "isgone" : "isdead");
  if (chrono.gameOver) chrono.gameOver->activeSelf = false;
  if (chrono.dkHighscore) chrono.dkHighscore->text = "";
  chrono.phase = 1;
  chrono.wasDown = touchDown;
}

void Pres::buildChrono() {
  for (Node* r : chrono.reigns) ui.destroy(r);
  chrono.reigns.clear();
  chrono.cr.clear();
  chrono.focus = -1;
  if (!chrono.main || chrono.reignPrefab.empty()) return;
  chrono.start = game.reigns.empty() ? game.startyear : game.reigns.front().start;
  auto col = [](const Json& c) { return Color{c["r"].f(), c["g"].f(), c["b"].f(), c["a"].f(1)}; };
  for (size_t i = 0; i < game.reigns.size(); i++) {
    const Reign& r = game.reigns[i];
    bool last = i + 1 == game.reigns.size();
    Node* n = ui.instantiate(chrono.reignPrefab, chrono.main);
    if (!n) continue;
    chrono.reigns.push_back(n);
    Component* cc = n->comp("ChronoReign");
    if (!cc) continue;
    const Json& j = *cc->data;
    Chrono::CReign c;
    c.node = n;
    c.texts = ui.node(j["texts"].str());
    c.deathmask = ui.comp<Graphic>(j["deathmask"].str());
    c.bar = n->get<ImageC>();
    c.unactiveCol = col(j["unactiveCol"]);
    c.activeCol = col(j["activeCol"]);
    c.hiddenDeath = col(j["hiddenDeath"]);
    c.yStart = r.start;
    c.yEnd = r.end;
    c.start = (r.start - chrono.start) * 10 - 5;
    n->apX = (float)c.start;
    n->apY = 0;
    int years = r.end - r.start;
    std::string inPower = intToString(years) + " " + game.sceneNum("year_in_power", years);
    TextC* kn = ui.comp<TextC>(j["kingname"].str());
    TextC* de = ui.comp<TextC>(j["description"].str());
    if (game.asiaLayout) {
      if (de) de->text = game.sceneNum("year_in_power", years);
      if (kn) kn->text = r.isDead ? r.name + r.nick : r.name;
    } else {
      // kingname = nom ; description = surnom + années (règne fini) ou surnom (règne en cours)
      if (kn) kn->text = r.name;
      if (de) de->text = r.isDead ? (r.nick.empty() ? inPower : r.nick + "\n" + inPower) : (r.nick.empty() ? inPower : r.nick);
    }
    c.length = r.isDead ? years - 1 : years;
    if (c.deathmask) {
      if (!r.isDead) c.deathmask->enabled = false;
      c.deathmask->node->apX = (float)(c.length * 10 + 10);
      c.deathmask->node->apY = 0;
      c.deathmask->color = c.hiddenDeath;
    }
    n->sdX = last && r.isDead ? 10.0f : (float)(c.length * 10 + 10);
    n->sdY = 10;
    if (c.bar) c.bar->color = c.unactiveCol;
    if (c.texts) { c.texts->apX = 0; c.texts->apY = 50; }
    chrono.cr.push_back(c);
  }
  // curseur au début du règne qui vient de finir, barre de ce règne
  // repliée, frise centrée sur le curseur ; puis défilement jusqu'au nouveau règne.
  // Fin de partie : pas de nouveau roi, le curseur reste à la fin du dernier règne.
  const bool over = game.state == GS_gameover;
  size_t nr = chrono.cr.size();
  if (over && nr) {
    chronoMoveYearsDirect(chrono.cr.back().yEnd);
  } else if (nr >= 2) {
    chronoMoveYearsDirect(chrono.cr[nr - 2].yStart);
    if (chrono.focus >= 0) chronoUpdateSize(chrono.cr[chrono.focus], 0);
  } else if (nr == 1) {
    chronoMoveYearsDirect(chrono.cr[0].yEnd);
  }
  if (chrono.yearSign) chrono.main->apX = -chrono.yearSign->apX;
  if (chrono.year) {  // position d'origine
    Node* yn = chrono.year->node;
    if (!chrono.yearOriSet) { chrono.yearOriSet = true; chrono.yearOriX = yn->apX; chrono.yearOriY = yn->apY; }
    yn->apX = chrono.yearOriX;
    yn->apY = chrono.yearOriY;
    chrono.yearT = -1;
  }
  chrono.seq = nr >= 2 || over ? 1 : 3;
  chrono.seqT = 0;
  chrono.slideTx = nr ? (float)((chrono.cr.back().yEnd - chrono.start) * 10) : 0;
}

void Pres::chronoMoveYearsDirect(int year) {
  if (chrono.yearSign) { chrono.yearSign->apX = (float)((year - chrono.start) * 10); chrono.yearSign->apY = 206; }
  if (chrono.year) chrono.year->text = intToString(year);
  chronoCheckFocus(year);
}

void Pres::chronoCheckFocus(int year) {
  for (size_t i = 0; i < chrono.cr.size(); i++) {
    if ((int)i == chrono.focus) continue;
    const Chrono::CReign& r = chrono.cr[i];
    if (r.yStart <= year && r.yEnd >= year) {
      if (chrono.focus >= 0) chronoShow(chrono.cr[chrono.focus], false);
      chrono.focus = (int)i;
      chronoShow(chrono.cr[i], true);
      return;
    }
  }
}

void Pres::chronoUpdateSize(Chrono::CReign& r, float xpo) {
  float v = xpo + 5.0f - (float)r.start, mx = (float)(r.length * 10 + 10);
  if (v > mx) v = mx;
  if (v < 10) v = 10;
  r.node->sdX = v;
  r.node->sdY = 10;
}

void Pres::chronoShow(Chrono::CReign& r, bool show) {
  if (r.bar) r.bar->color = show ? r.activeCol : r.unactiveCol;
  if (r.deathmask) r.deathmask->color = show ? r.activeCol : r.hiddenDeath;
  if (r.texts) {
    // de la position actuelle vers (xTexts, yShown) ou (xTexts, yHidden)
    r.moving = true;
    r.checkLeft = false;
    r.moveT = 0;
    r.toX = 0;
    r.toY = show ? -50.0f : 50.0f;
  }
}

void Pres::chronoReignsFrame() {
  for (auto& r : chrono.cr) {
    if (!r.texts) continue;
    if (r.moving) {  // interpolation de facteur (t + 0,1), position finale quand t >= 1
      if (r.moveT >= 1) {
        r.texts->apX = r.toX;
        r.texts->apY = r.toY;
        r.moving = false;
        r.checkLeft = r.toY < 0;
      } else {
        float k = clamp01(r.moveT + 0.1f);
        r.texts->apX += (r.toX - r.texts->apX) * k;
        r.texts->apY += (r.toY - r.texts->apY) * k;
        r.moveT += dt;
      }
    } else if (r.checkLeft) {  // texte gardé dans l'écran côté gauche
      float x0, y0, x1, y1;
      if (ui.screenRect(r.texts, x0, y0, x1, y1)) {
        if (x0 < 5) r.texts->apX += dt * 80.0f;
        else if (x0 > 10) r.texts->apX += (r.toX - r.texts->apX) * clamp01(dt * 2);
      }
    }
  }
  if (chrono.year && chrono.yearT >= 0) {  // vers oriPos + moveAndBack (0, 120), vitesse 1
    Node* yn = chrono.year->node;
    float target = chrono.yearOriY + 120.0f;
    if (chrono.yearT >= 1) { yn->apY = target; chrono.yearT = -1; }
    else {
      yn->apY = chrono.yearFromY + (target - chrono.yearFromY) * clamp01(chrono.yearT + 0.1f);
      chrono.yearT += dt;
    }
  }
  if (chrono.seq == 1) {  // attente avant le glissement des années
    chrono.seqT += dt;
    if (chrono.seqT >= 0.8f) {
      chrono.seq = 2;
      if (playSound) playSound(14, -1);
      if (chrono.year) { chrono.yearT = 0; chrono.yearFromY = chrono.year->node->apY; }
    }
  } else if (chrono.seq == 2 && chrono.yearSign) {  // 400 unités/s vers le dernier règne
    float x = chrono.yearSign->apX, d = chrono.slideTx - x;
    if (std::fabs(d) <= 1) {
      chrono.yearSign->apX = chrono.slideTx;
      chrono.yearSign->apY = 206;
      chrono.seq = 3;
      // fin du défilement : le son 14 laisse la place au son 15
      if (stopSound) stopSound(14);
      if (playSound) playSound(15, -1);
    } else {
      float step = 400.0f * dt;
      x = std::fabs(d) <= step ? chrono.slideTx : x + (d > 0 ? step : -step);
      chrono.yearSign->apX = x;
      chrono.yearSign->apY = 206;
      int year = (int)std::lround(x / 10.0f + (float)chrono.start);
      if (chrono.focus >= 0) chronoUpdateSize(chrono.cr[chrono.focus], x);
      if (chrono.year) chrono.year->text = intToString(year);
      chronoCheckFocus(year);
      chrono.main->apX = -x;
    }
  }
}

void Pres::chronoStartGame() {
  for (Node* r : chrono.reigns) ui.destroy(r);
  chrono.reigns.clear();
  chrono.cr.clear();
  chrono.focus = -1;
  // on peut passer la frise avant la fin du défilement : couper le son
  if (chrono.seq == 2 && stopSound) stopSound(14);
  chrono.seq = 0;
  if (chrono.fondInter) chrono.fondInter->activeSelf = false;
  if (interUI) interUI->activeSelf = false;
  chrono.phase = 0;
  game.startReign(false);
  game.state = GS_start;
  startReignVisuals();
  sched.start(this, yieldStart(), dt);
}

void Pres::chronoFrame() {
  if (chrono.phase == 0) return;
  bool pressed = touchDown && !chrono.wasDown, released = !touchDown && chrono.wasDown;
  chrono.wasDown = touchDown;
  bool keyNext = keyConfirm || keyRightUp;
  if (chrono.phase == 2 && keyNext) { chronoStartGame(); return; }
  if (chrono.phase == 1 && keyNext) released = true;
  if (chrono.phase == 1) {
    if (released) {
      if (chrono.deadKingGroup) chrono.deadKingGroup->activeSelf = false;
      if (chrono.fondInter) chrono.fondInter->activeSelf = true;
      const bool over = game.state == GS_gameover;
      if (chrono.newkingTxt) chrono.newkingTxt->activeSelf = !over;
      if (chrono.restartTxt) chrono.restartTxt->activeSelf = false;
      buildChrono();
      chrono.phase = over ? 3 : 2;
      if (over && chrono.gameOver && chrono.yearSign) {  // générique à la fin de la frise
        chrono.gameOver->apX = chrono.yearSign->apX;
        chrono.gameOver->apY = 0;
        chrono.gameOver->activeSelf = true;
        chrono.creditsWait = chrono.creditsT = 0;
      }
    }
    return;
  }
  chronoReignsFrame();
  if (chrono.phase >= 3) {
    // Fin de partie : 0,4 s, puis défilement accéléré vers le passé sur 3000
    // unités (le générique) ; ensuite un toucher propose la réinitialisation.
    if (chrono.phase == 3 && chrono.seq == 3 && chrono.main && chrono.yearSign) {
      if (chrono.creditsWait < 0.4f) {
        chrono.creditsWait += dt;
        chrono.creditsFrom = chrono.main->apX;
      } else {
        float mx = std::min(0.0f, chrono.main->apX + chrono.creditsT * dt * 20.0f);  // slideMax = 0
        chrono.creditsT += dt * 0.2f;
        chrono.main->apX = mx;
        chrono.yearSign->apX = -mx;
        int year = (int)std::lround(-mx / 10.0f + (float)chrono.start);
        if (chrono.focus >= 0) chronoUpdateSize(chrono.cr[chrono.focus], -mx);
        if (chrono.year) chrono.year->text = intToString(year);
        chronoCheckFocus(year);
        // frise plus courte que 3000 unités : son début suffit
        if (mx - chrono.creditsFrom >= 3000.0f || mx >= 0.0f) chrono.phase = 4;
      }
    } else if (chrono.phase == 4 && (released || keyNext)) {
      offerReset();  // annulable ; un nouveau toucher la repropose
    }
    return;
  }
  if (pressed) chrono.downX = touchX;
  if (released && touchX - chrono.downX > (float)ui.gfx->screenH * 0.04f / 3.0f * 3.0f) chronoStartGame();
}

void Pres::frame(float d) {
  flushSave();  // sauvegarde demandée à l'image précédente (état inchangé depuis)
  dt = d;
  realtime += d;
  selectablesFrame();
  // toucher bref sans glissement = clic (EventSystem / GraphicRaycaster) ; prioritaire sur la carte
  if (touchDown && !tapWasDown) { tapX = touchX; tapY = touchY; tapDownT = realtime; }
  if (!touchDown && tapWasDown) {
    float dx = touchX - tapX, dy = touchY - tapY;
    if (dx * dx + dy * dy < 100 && !slide.isActive) {
      if (tapButton(tapX, tapY) || menuOpen) { tapWasDown = touchDown; slide.down = false; return; }
    }
  }
  tapWasDown = touchDown;
  menuKeys();
  if (menuOpen) { optionsFrame(); scrollFrame(); return; }
  for (const GameEvent& e : game.events)
    // fenêtres des objectifs, nouvelles cartes et coups de duel
    if (e.kind == GameEvent::Modal) pushModal(e.a, e.s, e.s2, 3.0f);
  if (onEvent) for (const GameEvent& e : game.events) onEvent(e);
  game.events.clear();
  modalFrame();
  chronoFrame();
  duelFrame();
  slideFrame();
  keyFrame();
  gameUpdate();
  specialsFrame();
  sched.frame(d);
}

}  // namespace reigns
