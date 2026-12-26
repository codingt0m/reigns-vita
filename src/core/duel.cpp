// Duels, voir duel.h
#include "core/duel.h"

#include <algorithm>
#include <cstdlib>

#include "core/achievements.h"
#include "core/game.h"

namespace reigns {

const std::vector<std::string>& chainNames() {
  static const std::vector<std::string> n = {"none", "defense", "attack", "plunge", "feint", "riposte", "knife",
                                             "taunt", "thrust", "tempo", "secur", "large", "longattack", "botte1",
                                             "botte2", "pray", "botte3", "retreat", "flowers", "pencil"};
  return n;
}
const std::vector<std::string>& moveCategoryNames() {
  static const std::vector<std::string> n = {"none", "defense", "attack", "special", "super"};
  return n;
}
const std::vector<std::string>& fighterStateNames() {
  static const std::vector<std::string> n = {"none", "ready", "guard", "idle", "attack", "hurt", "praying",
                                             "dead", "clash", "won", "prepaknife", "knife", "taunt", "pray",
                                             "large", "prepalarge", "love", "prepapencil", "pencil"};
  return n;
}

// ---------------------------------------------------------------- ordonnanceur
// Modèle des coroutines Unity : StartCoroutine exécute jusqu'au premier yield ; « yield null » reprend à
// l'image suivante ; WaitForSeconds(t) reprend quand t secondes se sont écoulées ; « yield coroutine »
// reprend quand la coroutine enfant est terminée. StopAllCoroutines marque toutes les coroutines du
// composant, y compris celle en cours d'exécution (qui finit son pas puis n'est plus reprise).
static std::vector<Coroutine*> g_running;

CoPtr Scheduler::start(void* owner, CoPtr c, float dt) {
  c->owner = owner;
  g_running.push_back(c.get());
  bool more = c->moveNext(dt);
  g_running.pop_back();
  if (!more) c->done = true;
  if (!c->done && !c->stopped) list_.push_back(c);
  return c;
}

void Scheduler::stopAll(void* owner) {
  for (auto& c : list_) if (c->owner == owner) c->stopped = true;
  for (Coroutine* c : g_running) if (c->owner == owner) c->stopped = true;
}

void Scheduler::stop(const CoPtr& c) {
  if (c) c->stopped = true;
}

void Scheduler::frame(float dt) {
  std::vector<CoPtr> snap = list_;
  for (auto& c : snap) {
    if (c->done || c->stopped) continue;
    bool resume = false;
    switch (c->wait) {
      case Coroutine::None:
      case Coroutine::NextFrame: resume = true; break;
      case Coroutine::Seconds:
        c->waitLeft -= dt;
        resume = c->waitLeft <= 1e-6f;
        break;
      case Coroutine::Child: resume = !c->child || c->child->done || c->child->stopped; break;
    }
    if (!resume) continue;
    c->wait = Coroutine::None;
    c->child.reset();
    g_running.push_back(c.get());
    bool more = c->moveNext(dt);
    g_running.pop_back();
    if (!more) c->done = true;
  }
  list_.erase(std::remove_if(list_.begin(), list_.end(), [](const CoPtr& c) { return c->done || c->stopped; }),
              list_.end());
}

// ---------------------------------------------------------------- séquences des combattants
namespace {

struct DoMoveCo : Coroutine {
  float* px; float* py;
  float ox, oy, nx, ny, t = 0;
  DoMoveCo(float* x, float* y, float a, float b, float c, float d) : px(x), py(y), ox(a), oy(b), nx(c), ny(d) {}
  bool moveNext(float dt) override {
    if (state == 0) { t = 0; state = 1; }
    else if (t >= 1.0f) { *px = nx; *py = ny; return false; }
    float k = t > 1.0f ? 1.0f : (t < 0 ? 0.0f : t);
    *px = ox + (nx - ox) * k;
    *py = oy + (ny - oy) * k;
    t += dt * 4.0f;
    wait = NextFrame;
    return true;
  }
};

CoPtr yieldChild(Coroutine* self, CoPtr c) {
  self->wait = Coroutine::Child;
  self->child = c;
  return c;
}

void waitSeconds(Coroutine* self, float s) {
  self->wait = Coroutine::Seconds;
  self->waitLeft = s;
}

}  // namespace

struct DoFallCo : Coroutine {
  Fighter* f; float nx = 0, ny = 0;
  explicit DoFallCo(Fighter* a) : f(a) {}
  bool moveNext(float) override;
};
struct DoResolveCo : Coroutine {
  Fighter* f;
  explicit DoResolveCo(Fighter* a) : f(a) {}
  bool moveNext(float) override;
};
struct DoMoveSequCo : Coroutine {
  Fighter* f; std::vector<int> seq; int i = 0; float nx = 0, ny = 0;
  DoMoveSequCo(Fighter* a, std::vector<int> s) : f(a), seq(std::move(s)) {}
  bool moveNext(float) override;
  bool loop();
};
struct DoReturnCo : Coroutine {
  Fighter* f; bool isPencil;
  DoReturnCo(Fighter* a, bool p) : f(a), isPencil(p) {}
  bool moveNext(float) override;
};

static int clampStep(int p, int nb) { return p < 0 ? 0 : (p < nb ? p : nb); }

bool DoFallCo::moveNext(float) {
  Duel& d = *f->du;
  switch (state) {
    case 0:
      d.sound(f->isKing ? 49 : 50);
      nx = f->faceRight ? (float)f->decal - f->stepAmo : f->stepAmo * (float)(f->nbsteps + 1) + (float)f->decal;
      ny = f->ypos;
      state = 1; wait = NextFrame; return true;
    case 1:
      f->setMove(f->x, f->y, nx, ny);
      yieldChild(this, f->move); state = 2; return true;
    case 2:
      waitSeconds(this, 0.4f); state = 3; return true;
    case 3:
      f->setMove(f->x, f->y, f->x, f->y - 1000.0f);  // Vector2.down * 1000
      yieldChild(this, f->move); state = 4; return true;
    case 4:
      waitSeconds(this, 0.8f); state = 5; return true;
    case 5:
      f->setState(FS_ready);
      f->enabled = false;
      return false;
  }
  return false;
}

bool DoResolveCo::moveNext(float) {
  Duel& d = *f->du;
  switch (state) {
    case 0:
      if (f->opponent) {
        if (f->state == FS_love) { f->setStatePair(FS_ready, FS_love); return false; }
        if (f->opponent->state == FS_love) {
          f->setState(FS_dead);
          yieldChild(this, d.sched.start(f, std::make_shared<DoFallCo>(f), d.dt));
          state = 1; return true;
        }
      }
      if (f->state == FS_hurt) {
        d.sound(7);
        if (f->pos < f->fallAmount) {
          f->setState(FS_dead);
          d.shakes.push_back({f->isKing, false});
          yieldChild(this, d.sched.start(f, std::make_shared<DoFallCo>(f), d.dt));
          state = 2; return true;
        }
        d.shakes.push_back({f->isKing, true});
        int np = clampStep(f->pos - f->fallAmount, f->nbsteps);
        f->nextpos = np;
        f->realpos = f->faceRight ? np : f->nbsteps - np;
        f->setMove(f->x, f->y, f->stepAmo * (float)f->realpos + (float)f->decal, f->ypos);
        yieldChild(this, f->move);
        state = 3; return true;
      }
      f->setState(FS_ready);
      return false;
    case 3:
      f->pos = f->nextpos;
      f->setState(FS_ready);
      return false;
    default:
      return false;
  }
}

bool DoMoveSequCo::loop() {
  if (i >= (int)seq.size()) { f->breakSequ(); return false; }
  int m = seq[i];
  nx = f->x; ny = f->y;
  auto attack = [&]() {
    if (!f->isGhost) f->du->sound(8);
    f->setState(FS_attack);
  };
  switch (m) {
    case MV_forward:
      if (!f->isInFront()) f->setPos(f->pos + 1, nx, ny);
      attack(); break;
    case MV_doubleforward: f->setPos(f->pos + 2, nx, ny); attack(); break;
    case MV_tripleforward: f->setPos(f->pos + 3, nx, ny); attack(); break;
    case MV_backward: f->setPos(f->pos - 1, nx, ny); f->setState(FS_idle); break;
    case MV_guard: f->setState(FS_guard); break;
    case MV_knife:
      if (f->state == FS_prepaknife) f->setStatePair(FS_knife, FS_prepaknife);
      else { f->setStatePair(FS_prepaknife, f->state); f->createKnife(); }
      break;
    case MV_taunt: f->setState(FS_taunt); break;
    case MV_idle: f->setState(FS_idle); break;
    case MV_largeattack:
      if (f->state == FS_prepalarge) {
        if (f->isGhost) f->setStatePair(FS_large, FS_prepalarge);
        else { f->du->sound(8); f->setState(FS_large); }
      } else {
        f->setPos(f->pos + 1, nx, ny);
        f->setState(FS_prepalarge);
      }
      break;
    case MV_pray: f->setState(FS_pray); break;
    case MV_love: f->setState(FS_love); break;
    case MV_pencil:
      if (f->state != FS_prepapencil) { f->setStatePair(FS_prepapencil, f->state); f->createPencil(); }
      else f->setStatePair(FS_pencil, FS_prepapencil);
      break;
    default: break;
  }
  state = 1; wait = NextFrame;
  return true;
}

bool DoMoveSequCo::moveNext(float) {
  Duel& d = *f->du;
  switch (state) {
    case 0: {
      int first = seq.at(0);
      if (first == MV_pray) { if (f->opponent && f->opponent->forcestate == CH_none) f->opponent->forcestate = CH_pray; }
      else if (first == MV_taunt) { if (f->opponent && f->opponent->forcestate == CH_none) f->opponent->forcestate = CH_retreat; }
      i = 0;
      return loop();
    }
    case 1: {
      Fighter* o = f->opponent;
      if (o && f->realpos == o->realpos && f->pos >= o->pos) {
        int np = clampStep(f->nextpos - 1, f->nbsteps);
        f->nextpos = np;
        f->realpos = f->faceRight ? np : f->nbsteps - np;
        nx = f->stepAmo * (float)f->realpos + (float)f->decal;
        ny = f->ypos;
      }
      f->setMove(f->x, f->y, nx, ny);
      yieldChild(this, f->move);
      state = 2; return true;
    }
    case 2: {
      Fighter* o = f->opponent;
      if (o) {
        int r = o->reactTo(f->state);
        int s = f->state;
        bool hit = (s > 11) ? ((s & 0x7ffffffe) == FS_large) : (s == FS_attack);
        if (hit) {
          if (r == FS_hurt) { f->activate(); f->breakSequ(); }
          else if (r == FS_clash) { d.sound(6); f->setState(FS_clash); }
        } else if (s == FS_knife) {
          if (r == FS_hurt || r == FS_dead) { d.sound(7); f->destroyKnife(); }
          else if (r == FS_pray) f->destroyKnife();
          else { d.sound(8); f->returnKnife(); }
        } else if (s == FS_pencil) {
          if (r == FS_hurt || r == FS_dead) { d.sound(7); f->destroyPencil(); }
          else if (r == FS_pray) f->destroyPencil();
          else { d.sound(8); f->returnPencil(); }
        }
        if (!f->isKing) {
          if (f->faceRight ? f->realpos > o->realpos : f->realpos < o->realpos) {
            f->switchSide();
            o->switchSide();
          }
        }
      }
      f->pos = f->nextpos;
      if (f->state == FS_attack) f->setStatePair(FS_idle, FS_attack);
      waitSeconds(this, 0.1f);
      state = 3; return true;
    }
    case 3:
      i++;
      return loop();
  }
  return false;
}

bool DoReturnCo::moveNext(float) {
  Duel& d = *f->du;
  if (state == 0) {
    float& sc = isPencil ? f->pencilScale : f->knifeScale;
    sc = -sc;  // l'objet repart vers son lanceur
    float tx, ty;
    f->getPos(f->pos, tx, ty);
    float* px = isPencil ? &f->pencilX : &f->knifeX;
    float* py = isPencil ? &f->pencilY : &f->knifeY;
    yieldChild(this, d.sched.start(f, std::make_shared<DoMoveCo>(px, py, *px, *py, tx, ty), d.dt));
    state = 1; return true;
  }
  if (isPencil) f->destroyPencil(); else f->destroyKnife();
  f->setState(FS_hurt);
  return false;
}

// ---------------------------------------------------------------- combattant
void Fighter::setState(int v) {
  int old = state;
  state = v;
  oldstate = old;
  if (old != v) configureState();
}

void Fighter::setStatePair(int s, int old) {
  state = s;
  oldstate = old;
  configureState();
}

void Fighter::configureState() {
  if (isDead) return;
  if (oldstate == FS_hurt) tint = color;  // CrossFadeColor(color, 0.3)
  if (state != FS_ready) sprite = "duel/" + key + "/" + fighterStateNames()[state];
  tint = color;  // set_color
  switch (state) {
    case FS_dead: isDead = true; break;
    case FS_hurt: breakSequ(); tint = C_hurt; break;
    case FS_won: breakSequ(); break;
    case FS_clash: hasBlocked = true; break;
    default: break;
  }
}

void Fighter::init(const std::string& nkey, float amo, int dec, int nbst, Fighter* oppo, int) {
  enabled = true;
  isDead = false;
  decal = dec;
  nbsteps = nbst;
  stepAmo = amo;
  key = nkey;
  moveTo(2);
  if (!oppo) { color = C_base; opponent = nullptr; }
  else { opponent = oppo; color = C_ok; }
  if (state == FS_idle) setStatePair(FS_ready, FS_idle);
  else {
    int prev = state;
    state = FS_idle; oldstate = prev;
    configureState();
    setState(FS_ready);
  }
  if (isKing) {
    hasExca = du->game.getFloat(std::string("excalibur_keep")) == 1.0f;
    if (hasExca) fallAmount = 2;
  } else if (hasExca) fallAmount = 2;
  if (!oppo) { isGhost = true; hide(); }
}

void Fighter::moveTo(int p) {
  nextpos = clampStep(p, nbsteps);
  realpos = faceRight ? nextpos : nbsteps - nextpos;
  x = stepAmo * (float)realpos + (float)decal;
  y = ypos;
  pos = nextpos;
}

void Fighter::hide() {
  breakSequ();
  enabled = false;
}

void Fighter::breakSequ() {
  pos = nextpos;
  du->sched.stopAll(this);
  destroyKnife();
  destroyPencil();
  du->sched.start(this, std::make_shared<DoResolveCo>(this), du->dt);
}

void Fighter::activate() {
  sprite = "duel/" + key + "/" + fighterStateNames()[state] + "_active";
}

int Fighter::reactTo(int s) {
  auto blockOrHurt = [&]() -> int {
    if (state == FS_guard) { activate(); hasBlocked = true; return state; }
    setState(FS_hurt);
    return state;
  };
  if (s > FS_dead) {
    if (s == FS_knife || s == FS_pencil) return blockOrHurt();
    if ((s & 0x7ffffffe) == FS_large) {
      if (!isInFront()) return 0;
      setState(FS_hurt);
      return state;
    }
    return 0;
  }
  if (s == FS_attack) {
    if (!isInFront()) return 0;
    if (state == FS_attack) { setStatePair(FS_clash, FS_attack); return 0; }
    return blockOrHurt();
  }
  if (s == FS_dead) { setState(FS_won); return 0; }
  return 0;
}

bool Fighter::isInFront() const {
  if (!opponent) return false;
  if (realpos == opponent->realpos + 1 && !faceRight) return true;
  if (realpos == opponent->realpos - 1 && faceRight) return true;
  return false;
}

void Fighter::resetMove(Fighter& other) {
  show();
  if (other.faceRight != faceRight) switchSide();
  moveTo(other.pos);
}

void Fighter::switchSide() {
  faceRight = !faceRight;
  scaleX = faceRight ? 4.0f : -4.0f;
  pos = nbsteps - pos;
  nextpos = nbsteps - nextpos;
}

void Fighter::setMove(float ox, float oy, float nx, float ny) {
  if (move) du->sched.stop(move);
  move = std::make_shared<DoMoveCo>(&x, &y, ox, oy, nx, ny);
  // La coroutine est créée ici et démarrée par l'appelant (StartCoroutine(move)).
  move = du->sched.start(this, move, du->dt);
}

void Fighter::setPos(int p, float& ox, float& oy) {
  nextpos = clampStep(p, nbsteps);
  realpos = faceRight ? nextpos : nbsteps - nextpos;
  ox = stepAmo * (float)realpos + (float)decal;
  oy = ypos;
}

void Fighter::getPos(int p, float& ox, float& oy) const {
  int np = clampStep(p, nbsteps);
  int rp = faceRight ? np : nbsteps - np;
  ox = stepAmo * (float)rp + (float)decal;
  oy = ypos;
}

void Fighter::moveSequ(const std::vector<int>& moves, bool isDefense) {
  isSuper = isDefense;
  hasBlocked = false;
  if (movesequ) du->sched.stop(movesequ);
  movesequ = du->sched.start(this, std::make_shared<DoMoveSequCo>(this, moves), du->dt);
}

void Fighter::createKnife() {
  if (!opponent) return;
  knife = true;
  knifeScale = faceRight ? 1.0f : -1.0f;
  knifeX = x; knifeY = y;
  float tx, ty;
  opponent->getPos(opponent->pos, tx, ty);
  du->sched.start(this, std::make_shared<DoMoveCo>(&knifeX, &knifeY, knifeX, knifeY, tx, ty), du->dt);
}

void Fighter::returnKnife() {  // StartCoroutine
  du->sched.start(this, std::make_shared<DoReturnCo>(this, false), du->dt);
}

void Fighter::createPencil() {
  if (!opponent) return;
  pencil = true;
  pencilScale = faceRight ? 1.0f : -1.0f;
  pencilX = x; pencilY = y;
  float tx, ty;
  opponent->getPos(opponent->pos, tx, ty);
  du->sched.start(this, std::make_shared<DoMoveCo>(&pencilX, &pencilY, pencilX, pencilY, tx, ty), du->dt);
}

void Fighter::returnPencil() {
  du->sched.start(this, std::make_shared<DoReturnCo>(this, true), du->dt);
}

// ---------------------------------------------------------------- duel
Duel::Duel(Game& g) : game(g), kingMoves(g.kingMoves) {
  king.isKing = true; king.faceRight = true;
  kingGhost.isKing = true; kingGhost.faceRight = true;
  oppo.isKing = false; oppo.faceRight = false;
  king.du = kingGhost.du = oppo.du = this;
}

void Duel::sound(int sfx) { game.events.push_back(GameEvent{GameEvent::Sound, sfx, -1}); }

void Duel::startDuel(int cardBearer) {
  active = true;
  nbSteps = steps_ - 1;
  int amo = 260 / nbSteps;
  xSteps.clear();
  for (int k = 0; k < steps_; k++) xSteps.push_back((float)amo * (float)k + -130.0f);
  oppoBearer = cardBearer;
  king.init("king", (float)amo, -130, nbSteps, &oppo, B_none);
  kingGhost.init("king", (float)amo, -130, nbSteps, nullptr, B_none);
  std::string key = oppoBearer == B_animator ? "oppo_anim" : oppoBearer == B_skeleton ? "oppo_skel" : "oppo";
  oppo.init(key, (float)amo, -130, nbSteps, &king, oppoBearer);
  game.subscribeDuel(true);
  game.setFloat(std::string("duel_won"), 0.0f);
  initMoves();
}

static const FightMove* findChain(const std::vector<FightMove>& l, int chain) {
  for (auto& m : l) if (m.chain == chain) return &m;
  return nullptr;
}

void Duel::initMoves() {
  forceKingState.clear();
  forceOppoState.clear();
  auto has = [](const std::vector<int>& v, int x) { return std::find(v.begin(), v.end(), x) != v.end(); };
  defmove.clear(); attmove.clear(); spemove.clear(); oppmove.clear(); oppspemove.clear();
  for (auto& m : referenceFight) if (m.category == MC_defense) defmove.push_back(&m);
  for (auto& m : referenceFight) if (m.category == MC_attack) attmove.push_back(&m);
  for (auto& m : referenceFight)
    if ((m.category == MC_special || m.category == MC_super) && has(kingMoves, m.chain)) spemove.push_back(&m);
  if (spemove.empty()) {
    kingMoves.push_back(CH_longattack);
    spemove.push_back(findChain(referenceFight, CH_longattack));
  }
  for (auto& m : referenceFight)
    if (!(m.category == MC_special || m.category == MC_super)) oppmove.push_back(&m);
  std::vector<int> bearchains;
  for (auto& c : bearersMoves) if (c.bearer == oppoBearer) { bearchains = c.chains; break; }
  for (auto& m : referenceFight) if (has(bearchains, m.chain)) oppspemove.push_back(&m);
  std::vector<const FightMove*> unknown;
  for (auto* m : oppspemove) if (!has(kingMoves, m->chain)) unknown.push_back(m);
  if (!unknown.empty()) learntMove = unknown[globalRandom().range(0, (int)unknown.size())]->chain;
}

bool Duel::checkReady() const {
  return kingGhost.state == FS_ready && king.state == FS_ready && oppo.state == FS_ready;
}

void Duel::learnMove(float p) {
  if (p >= 0.3f && learntMove != CH_none &&
      std::find(kingMoves.begin(), kingMoves.end(), learntMove) == kingMoves.end()) {
    game.events.push_back(GameEvent{GameEvent::Modal, 3, -1, game.sceneText("duel_stats"),
                                    game.sceneText(chainNames()[learntMove])});
    kingMoves.push_back(learntMove);
  }
  learntMove = CH_none;
}

bool Duel::checkDead() {
  if (king.isDead) {
    game.setFloat(std::string("duel_won"), -1.0f);
    stopDuel();
    if (oppoBearer == B_skeleton) game.prefs.erase("skeleton");
    learnMove(globalRandom().range(0.0f, 1.0f));
    return true;
  }
  if (oppo.isDead) {
    learnMove(1.0f);
    game.setFloat(std::string("duel_won"), 1.0f);
    stopDuel();
    if (oppoBearer == B_skeleton) {
      auto it = game.prefs.find("skeleton");
      int n = it != game.prefs.end() ? std::atoi(it->second.c_str()) + 1 : 1;
      // n > 5 : succès « over5skeletonkill » (trophée) puis remise à zéro
      if (n > 5) game.prefs[kPrefSkeletonAchieve] = "1";
      game.prefs["skeleton"] = std::to_string(n > 5 ? 0 : n);
    }
    return true;
  }
  return false;
}

void Duel::stopDuel() {
  sched.stopAll(this);
  game.subscribeDuel(false);
  curMove = nullptr;
  active = false;
}

void Duel::doMove() {
  if (curMove) {
    kingGhost.hide();
    king.activeCol();
    oppo.activeCol();
    int kc = curMove->category, oc = oppoMove->category;
    if (alt) {
      king.moveSequ(curMove->moves, kc == MC_defense);
      oppo.moveSequ(oppoMove->moves, oc == MC_defense);
    } else {
      oppo.moveSequ(oppoMove->moves, oc == MC_defense);
      king.moveSequ(curMove->moves, kc == MC_defense);
    }
    decision = -10;
    alt = !alt;
  }
  defineNextMoves();
}

void Duel::defineNextMoves() {
  auto has = [](const std::vector<int>& v, int x) { return std::find(v.begin(), v.end(), x) != v.end(); };
  auto eraseMove = [](std::vector<const FightMove*>& v, const FightMove* m) {
    auto it = std::find(v.begin(), v.end(), m);
    if (it != v.end()) v.erase(it);
  };
  if (oppoMove && !has(kingMoves, oppoMove->chain) &&
      (oppoMove->category == MC_special || oppoMove->category == MC_super))
    learntMove = oppoMove->chain;
  if (king.forcestate != CH_none && !has(forceKingState, king.forcestate)) {
    forceKingState.push_back(king.forcestate);
    const FightMove* m = findChain(referenceFight, king.forcestate);
    yesMove = noMove = m;
    king.forcestate = CH_none;
    oppo.forcestate = CH_none;
  } else {
    const FightMove* n = defmove[globalRandom().range(0, (int)defmove.size())];
    std::vector<const FightMove*>* l =
        (!spemove.empty() && (king.isSuper || king.hasExca)) ? &spemove : &attmove;
    const FightMove* y = (*l)[globalRandom().range(0, (int)l->size())];
    yesMove = y; noMove = n;
    if (y->category == MC_special) eraseMove(spemove, y);
  }
  if (oppo.forcestate != CH_none && !has(forceOppoState, oppo.forcestate)) {
    forceOppoState.push_back(oppo.forcestate);
    oppoMove = findChain(referenceFight, oppo.forcestate);
    oppo.forcestate = CH_none;
    king.forcestate = CH_none;
  } else {
    std::vector<const FightMove*>* l = &oppmove;
    if (!oppspemove.empty()) {
      float r = globalRandom().range(0.0f, (float)oppspemove.size() * 0.1f + 1.0f);
      if (r > 0.5f && oppo.isSuper) l = &oppspemove;
    }
    oppoMove = (*l)[globalRandom().range(0, (int)l->size())];
    if (oppoMove->category == MC_special) eraseMove(oppspemove, oppoMove);
  }
  std::string q = "_duelmove_" + moveCategoryNames()[oppoMove->category];
  auto label = [&](const FightMove* m) {
    return (m->category == MC_special || m->category == MC_super)
               ? "<i>" + game.sceneText(chainNames()[m->chain]) + "</i>" : std::string();
  };
  game.displayCustomCard(q, label(yesMove), label(noMove), oppoBearer);
}

bool Duel::preMove(int dec) {
  int old = decision;
  if (old == dec) return false;
  if (dec == 0) {
    kingGhost.hide();
    king.activeCol();
    oppo.activeCol();
  } else {
    if (dec == 1) curMove = yesMove;
    else if (dec == -1) curMove = noMove;
    king.inactiveCol();
    oppo.inactiveCol();
    kingGhost.resetMove(king);
    kingGhost.moveSequ(curMove->moves, false);
  }
  decision = dec;
  return old != dec;
}

}  // namespace reigns
