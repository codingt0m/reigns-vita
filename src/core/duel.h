// Duels
// Le combat est piloté par des coroutines Unity (déplacements interpolés, attentes) : l'issue
// d'un échange dépend de l'état des deux combattants à des instants précis. On reproduit donc les
// machines à états des coroutines avec un ordonnanceur image par image.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace reigns {

class Game;

enum Chain { CH_none = 0, CH_defense, CH_attack, CH_plunge, CH_feint, CH_riposte, CH_knife, CH_taunt, CH_thrust,
             CH_tempo, CH_secur, CH_large, CH_longattack, CH_botte1, CH_botte2, CH_pray, CH_botte3, CH_retreat,
             CH_flowers, CH_pencil };
const std::vector<std::string>& chainNames();
enum MoveCategory { MC_none = 0, MC_defense, MC_attack, MC_special, MC_super };
const std::vector<std::string>& moveCategoryNames();
enum Move { MV_forward = 0, MV_doubleforward, MV_backward, MV_guard, MV_knife, MV_taunt, MV_idle, MV_largeattack,
            MV_tripleforward, MV_pray, MV_love, MV_pencil };
enum FighterState { FS_none = 0, FS_ready, FS_guard, FS_idle, FS_attack, FS_hurt, FS_praying, FS_dead, FS_clash,
                    FS_won, FS_prepaknife, FS_knife, FS_taunt, FS_pray, FS_large, FS_prepalarge, FS_love,
                    FS_prepapencil, FS_pencil };
const std::vector<std::string>& fighterStateNames();

struct FightMove {
  int chain = CH_none;
  int category = MC_none;
  std::vector<int> moves;
};

// ---------------------------------------------------------------- ordonnanceur de coroutines
struct Coroutine {
  enum Wait { None, NextFrame, Seconds, Child };
  int state = 0;
  bool done = false, stopped = false;
  Wait wait = None;
  float waitLeft = 0;
  std::shared_ptr<Coroutine> child;
  void* owner = nullptr;
  virtual ~Coroutine() = default;
  virtual bool moveNext(float dt) = 0;  // false = terminée
};
using CoPtr = std::shared_ptr<Coroutine>;

class Scheduler {
 public:
  CoPtr start(void* owner, CoPtr c, float dt);  // exécute jusqu'au premier yield (StartCoroutine)
  void stopAll(void* owner);                     // MonoBehaviour.StopAllCoroutines
  void stop(const CoPtr& c);                     // StopCoroutine
  void frame(float dt);                          // une image
  void clear() { list_.clear(); }
 private:
  std::vector<CoPtr> list_;
};

// ---------------------------------------------------------------- combattant
struct Fighter {
  bool isSuper = false;
  int state = FS_none, oldstate = FS_none;
  int forcestate = CH_none;
  float ypos = 0;
  int decal = 0, nbsteps = 0, pos = 2, nextpos = 0, realpos = 0;
  bool faceRight = true, isKing = false;
  float stepAmo = 0;
  std::string key;
  Fighter* opponent = nullptr;
  bool isDead = false, hasBlocked = false;
  int fallAmount = 3;
  bool isGhost = false, hasExca = false;
  // présentation
  enum Color { C_base, C_ok, C_hurt, C_ghost };
  int color = C_base;     // couleur de base
  int tint = C_base;      // couleur affichée (CrossFadeColor)
  bool enabled = true;    // image.enabled
  std::string sprite;     // "duel/<clé>/<état>[_active]"
  float x = 0, y = 0;     // anchoredPosition
  float scaleX = 4;       // localScale.x (±4)
  bool knife = false, pencil = false;
  float knifeX = 0, knifeY = 0, pencilX = 0, pencilY = 0;
  float knifeScale = 1, pencilScale = 1;
  CoPtr move, movesequ;

  class Duel* du = nullptr;

  void setState(int v);                  // set_state
  void setStatePair(int s, int old);     // les deux états d'un coup, sans transition
  void configureState();
  void init(const std::string& nkey, float amo, int dec, int nbst, Fighter* oppo, int bearer);
  void moveTo(int p);
  void hide();
  void show() { enabled = true; }
  void inactiveCol() { tint = C_ghost; }
  void activeCol() { tint = C_ok; }
  void breakSequ();
  void activate();
  int reactTo(int s);
  bool isInFront() const;
  void resetMove(Fighter& other);
  void switchSide();
  void setMove(float ox, float oy, float nx, float ny);
  void setPos(int p, float& ox, float& oy);
  void getPos(int p, float& ox, float& oy) const;
  void destroyKnife() { knife = false; }
  void destroyPencil() { pencil = false; }
  void moveSequ(const std::vector<int>& moves, bool isDefense);
  void createKnife();
  void returnKnife();
  void createPencil();
  void returnPencil();
};

// ---------------------------------------------------------------- duel
class Duel {
 public:
  explicit Duel(Game& g);
  Game& game;
  Scheduler sched;
  float dt = 1.0f / 60.0f;  // Time.deltaTime de l'image courante

  std::vector<FightMove> referenceFight;
  struct CharacterChains { int bearer; std::vector<int> chains; };
  std::vector<CharacterChains> bearersMoves;
  int nbSteps = 0;
  std::vector<float> xSteps;
  Fighter king, kingGhost, oppo;
  int decision = 0;
  const FightMove* yesMove = nullptr;
  const FightMove* noMove = nullptr;
  const FightMove* oppoMove = nullptr;
  const FightMove* curMove = nullptr;
  std::vector<int>& kingMoves;
  int oppoBearer = 0;
  int learntMove = CH_none;
  bool alt = false;
  std::vector<const FightMove*> defmove, attmove, spemove, oppspemove, oppmove;
  std::vector<int> forceKingState, forceOppoState;
  bool active = false;  // gameObject actif

  // événements de présentation
  struct ShakeEvent { bool isKing, withFigure; };
  std::vector<ShakeEvent> shakes;

  void startDuel(int cardBearer);
  void initMoves();
  bool checkReady() const;
  void learnMove(float p);
  bool checkDead();
  void stopDuel();
  void doMove();             // OnUpdate
  void defineNextMoves();
  bool preMove(int dec);     // OnChoice
  void frame() { sched.frame(dt); }
  void sound(int sfx);

 private:
  int steps_ = 8;
};

}  // namespace reigns
