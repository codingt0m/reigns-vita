// Présentation du jeu : cartes, jauges, fonds, duels, fenêtres, menus
// sur la mini-uGUI. La logique (core/game) reste la seule source des règles.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "core/duel.h"
#include "core/game.h"
#include "engine/ui.h"

namespace reigns {

// Coroutine décrite par une fonction et quelques variables locales.
struct FnCo : Coroutine {
  std::function<bool(FnCo&, float)> fn;
  float t = 0, a = 0, b = 0, c = 0;
  bool moveNext(float dt) override { return fn(*this, dt); }
};
inline CoPtr fnco(std::function<bool(FnCo&, float)> f) {
  std::shared_ptr<FnCo> c(new FnCo);
  c->fn = std::move(f);
  return c;
}
inline bool yieldNull(FnCo& c) { c.wait = Coroutine::NextFrame; return true; }
inline bool yieldSec(FnCo& c, float s) { c.wait = Coroutine::Seconds; c.waitLeft = s; return true; }
inline bool yieldCo(FnCo& c, CoPtr child) { c.wait = Coroutine::Child; c.child = child; return true; }

// Carte à l'écran
struct PCard {
  std::string kind;           // nom du script de la carte dans la scène
  Node* root = nullptr;       // objet portant le script
  Node* mytrans = nullptr;
  AnimatorC* anima = nullptr;
  SvgImage* sprite = nullptr;
  SvgImage* fond = nullptr;
  TextC* yesSign = nullptr;
  TextC* noSign = nullptr;
  Node* fondyesno = nullptr;
  int decision = 0;
  Color oriCol, clCol;
  float tposX = 0, tposY = -85, oposX = 0, oposY = 40;
  float timeSinceGrab = 0;
  const SvgAsset* defaultImage = nullptr;
  bool hasCustomImage = false;
  Node* cardGraphics = nullptr;
  // cartes de personnage
  int bearer = B_none;
  int voType = 0;
  float voPitch = 100, voCenterFrequ = 0, voFrequGain = 1, voOverlap = 0, voVolume = 1;
  bool voForceVO = false, hasEyes = false, keepEyes = false, hasEvil = true;
  const SvgAsset* blink = nullptr;
  Node* eyes = nullptr;
  SvgImage* eyesIm = nullptr;
  const SvgAsset* curEye = nullptr;
  float eyesUpMove = 1, eyesLatMove = 1, eposX = 0, eposY = 0, csizeX = 0, csizeY = 0;
  CoPtr moveFond, changeYes, changeNo, moveEyesCo, blinkCo;
};

// Jauge
struct PGauge {
  int var = 0;
  Node* gauge = nullptr;
  SvgImage* mask = nullptr;
  SvgImage* skull = nullptr;
  TextC* add = nullptr;
  Node* addTrans = nullptr;
  SvgImage* arrow = nullptr;
  TextC* amount = nullptr;
  SvgImage* lockIcon = nullptr;
  SvgImage* moveIcon = nullptr;
  Graphic* gaugeGra = nullptr;
  const SvgAsset* unknownArrow = nullptr;
  Color dangerCol, lockCol, normCol, normMaskCol;
  Color jaugeCol, maskCol;  // couleurs de repos
  int dataShown = 0, dataReal = 0;
  int hiddenAdd = 110, shownAdd = 48;
  bool visible = false;
  CoPtr moveAdd, reach;
};

class Pres {
 public:
  Pres(UiScene& ui, Game& g);
  UiScene& ui;
  Game& game;
  Scheduler sched;
  float dt = 1.0f / 60.0f;
  float realtime = 0;          // Time.realtimeSinceStartup

  // enchaînement des cartes
  Node* gameUI = nullptr;
  Node* interUI = nullptr;
  Node* optionKingdom = nullptr;
  Node* characterRepo = nullptr;
  TextC* question = nullptr;
  TextC* yearSign = nullptr;
  TextC* inpower = nullptr;
  TextC* kingSign = nullptr;
  TextC* ageSign = nullptr;
  TextC* character = nullptr;
  float questionY = 0;
  float centralX = 0, centralY = 90;
  float cPoX = 0, cPoY = 90;
  PCard* cardSc = nullptr;
  std::map<int, std::unique_ptr<PCard>> characterCards;  // par bearer (nom d'objet dans characterRepo)
  std::unique_ptr<PCard> intercaleSc, effectSc, endSc, objectiveSc;
  bool interactionStarted = false;

  std::vector<std::unique_ptr<PGauge>> gauges;  // uielements
  PGauge* pg(int var) { for (auto& g : gauges) if (g->var == var) return g.get(); return nullptr; }
  void gaugeSetData(PGauge* g, int v);
  void gaugeUpdateAmount(PGauge* g);
  void gaugeShowAdd(PGauge* g, bool show);
  void gaugesPreview();
  void gaugesResolve();
  CoPtr moveAddCo(PGauge* g, float y);
  CoPtr reachCo(PGauge* g);

  // écran entre deux règnes
  struct Chrono {
    Node* fondInter = nullptr;
    Node* deadKingGroup = nullptr;
    Node* main = nullptr;
    Node* yearSign = nullptr;
    TextC* year = nullptr;
    Node* newkingTxt = nullptr;
    Node* restartTxt = nullptr;
    std::string reignPrefab;
    TextC* dkYears = nullptr;
    TextC* dkIsDead = nullptr;
    TextC* dkHighscore = nullptr;
    std::vector<Node*> reigns;
    int phase = 0;      // 0 inactif, 1 roi mort (attente d'un toucher), 2 frise (attente d'un glissement),
                        // 3 générique de fin de partie, 4 générique fini (un toucher propose de réinitialiser)
    Node* gameOver = nullptr;  // mot de fin et générique, à gauche de la fin de la frise
    float creditsWait = 0, creditsT = 0, creditsFrom = 0;
    bool wasDown = false;
    float downX = 0;
    // un règne de la frise
    struct CReign {
      Node* node = nullptr;
      Node* texts = nullptr;
      Graphic* deathmask = nullptr;
      Graphic* bar = nullptr;          // Image du règne
      Color unactiveCol, activeCol, hiddenDeath;
      int start = 0, length = 0;       // position (unités) et durée affichée
      int yStart = 0, yEnd = 0;        // années du règne
      // texte qui descend ou remonte
      float moveT = 1, toX = 0, toY = 0;
      bool moving = false, checkLeft = false;
    };
    std::vector<CReign> cr;
    int focus = -1;
    int start = 0;
    int seq = 0;        // 0 rien, 1 attente avant le glissement, 2 défilement des années, 3 terminé
    float seqT = 0, slideTx = 0;
    // le numéro de l'année monte puis revient
    bool yearOriSet = false;
    float yearOriX = 0, yearOriY = 0, yearFromY = 0, yearT = -1;
  } chrono;
  void chronoMoveYearsDirect(int year);
  void chronoCheckFocus(int year);
  void chronoUpdateSize(Chrono::CReign& r, float xpo);
  void chronoShow(Chrono::CReign& r, bool show);
  void chronoReignsFrame();
  void enterInterreign();
  void chronoFrame();
  void buildChrono();
  void chronoStartGame();

  // boutons et menus
  bool menuOpen = false;
  float optMusic = 0.7f, optSfx = 0.7f;  // valeurs par défaut des curseurs de la scène
  bool optVo = true;
  std::function<void(const char*, float)> setMixerParam;  // groupe, dB (NaN = rendu au snapshot)
  void applyVolumes();
  void loadOptions();
  void optionsFrame();
  void sliderSet(const std::string& method, float v);
  void toggleVo();
  void syncToggleVo(float dur);
  // langue
  int langId = 0, langValue = 0;
  bool restartRequested = false;
  void langInit();
  void langSetValue(int v);
  void applyLang();
  void autoTexts();
  bool tapButton(float x, float y);
  void invoke(const std::string& type, const std::string& method, Component* target);
  void setBloc(const char* field, bool on);
  void clearWindows();
  void updateStats();
  // Listes des panneaux du royaume : personnages, morts, objectifs (remplissage à
  // l'ouverture du panneau). Les objets instanciés sont gardés et réinitialisés d'une ouverture à l'autre au
  // lieu d'être détruits : la mini-uGUI ne libère pas les objets détruits.
  struct StatItem {
    Node* node = nullptr;
    SvgImage* image = nullptr; const SvgAsset* defImage = nullptr;  // portrait
    TextC* text = nullptr; std::string defText;
    TextC* nick = nullptr; std::string defNick;
    ImageC* check = nullptr; float defFill = 0;
    SvgImage* star = nullptr; bool defStar = false;
    Color defTextCol, defNickCol;
  };
  struct StatList { Component* comp = nullptr; Node* content = nullptr; std::string prefab; std::vector<StatItem> items; };
  // Scripts sonores attachés à certaines cartes de personnage :
  // donjon, homoncule, chants du fou et du ménestrel, dés du fou : src/game/specials.cpp
  struct PSpecial {
    PCard* card = nullptr;
    bool dungeon = false, homunculus = false, singing = false, redDwarf = false;
    int songTyp = 0x11;
    bool isSinging = false, wasActive = false;
    bool isRolling = false;
    SvgImage *dice1 = nullptr, *dice2 = nullptr;
    std::vector<const SvgAsset*> dice;
    CoPtr stepCo;
  };
  std::vector<PSpecial> specials;
  void specialsInit();
  void specialsOnInit(PCard* c);
  void specialsOnDecision(PCard* c, int dec);
  void specialsOnCardSelect();
  void specialsFrame();
  void stopSong(PSpecial& s);
  void dungeonSpecial(PSpecial& s, int dec);
  void selectDice(PSpecial& s, bool even);
  StatList bearersList, deathsList, objectivesList, effectsList;
  Node* noEffect = nullptr;
  void statListsInit();
  void statListsPrewarm();  // éléments des listes créés pendant le chargement (220 ms sur Vita sinon)
  StatItem* statItem(StatList& l, size_t i);  // Instantiate(prefab) + SetParent(content), réutilisé
  void statListEnd(StatList& l, size_t used, float height);
  void fillBearers();
  void fillDeaths();
  void fillObjectives();
  void fillEffects();
  void openStatBloc(const char* field);
  // ScrollRect (vertical, mouvement élastique, inertie) et sa Scrollbar
  struct ScrollState { float velocity = 0, prevPos = 0; bool dragging = false, wasDown = false; float startTouch = 0, startPos = 0; };
  std::map<Component*, ScrollState> scrolls;
  void scrollFrame();
  bool scrollContentBounds(Component* sr, float& cMin, float& cMax, float& vMin, float& vMax);
  void scrollbarStep(Component* bar, float delta);  // Scrollbar.OnMove
  // réinitialisation de la progression
  Component* dialog = nullptr;
  float dialogTime = 0;
  bool dialogOpen() const;
  void offerReset();             // « reset_label », bouton « reset »
  void dialogClose(bool valid);  // valid : action confirmée, sinon annulée
  void resetGame();              // partie vierge, relance
  Node* navRoot();               // objets qui reçoivent toucher et navigation (fenêtre au premier plan)
  float tapX = 0, tapY = 0;
  bool tapWasDown = false;
  float tapDownT = 0;

  // fenêtres modales
  struct Modal { int type = 0; std::string s, s2; float delay = 0; };
  struct ModalState {
    std::vector<Modal> queue;
    Node* cur = nullptr;
    Node* box = nullptr;
    float until = 0, readyAt = 0;
    float t = 0, closeFrom = 0;
    bool wasDown = false, closing = false;
    std::string nick, nickId;  // surnom donné au roi à la fermeture (fenêtre d'objectif)
    // case à cocher et étoiles
    ImageC* check = nullptr;
    Node* starParent = nullptr;
    std::string starPrefab;
    int checkStep = 0;
    float checkWait = 0, checkFill = 0;
  } modal;
  void pushModal(int type, const std::string& s, const std::string& s2, float delay = 0) { modal.queue.push_back({type, s, s2, delay}); }
  void modalFrame();
  void modalCheckFrame();

  // duel
  struct DuelVis {
    Node* panel = nullptr;
    Node* topUi = nullptr;
    struct FV { Fighter* core = nullptr; Node* node = nullptr; SvgImage* image = nullptr; Color baseColor; std::string sprite;
                Node* knife = nullptr; Node* pencil = nullptr; };
    std::vector<FV> fighters;
    std::string knifePrefab, pencilPrefab;
    bool shown = false;
    float t = 0, from = 400, to = 225, topFrom = -50, topTo = 200;
  } duelv;
  void duelInit();
  void duelFrame();

  // fonds
  struct Back {
    Color mainColor, secondColor;
    TextC* question = nullptr;
    TextC* who = nullptr;
    Graphic* backUI = nullptr;
    Node *backBottom = nullptr, *backTop = nullptr, *backDuel = nullptr;
    std::vector<SvgImage*> backs;
    bool isTablet = true;  // console en paysage
    CoPtr fadeTexts, fadeBack, enlarge;
  } back;
  void fadeToLight();
  void fadeToBlack();
  CoPtr fadeTextsCo(Color c);
  CoPtr fadeBackgroundCo(Color c);
  CoPtr enlargeCo(float targ);

  // glissement
  struct Slide {
    bool focus = false, suspended = false, isActive = false, down = false;
    float side = 0, decalX = 0, decalY = 0, tdown = 0, oriX = 0, oriY = 0, waitUntil = 0;
    float yMin = 0, yMax = 1;
    float stopamo = 0.04f;
    bool keyMode = false;   // session ouverte au clavier / boutons
    float kori = 0, lori = 0;
  } slide;
  // boutons (fronts) fournis par la plate-forme : ← → (mode clavier du jeu), Croix, Rond
  bool keyLeftDown = false, keyLeftUp = false, keyRightDown = false, keyRightUp = false;
  bool keyConfirm = false, keyCancel = false;
  // ajout Vita : START ouvre/ferme le menu du royaume (comme un toucher sur la barre des jauges), L/R changent
  // d'onglet, Rond ferme le menu
  bool keyMenu = false, keyTabPrev = false, keyTabNext = false;
  void menuKeys();
  // src/game/nav.cpp : navigation des menus aux boutons, teintes des Selectable
  unsigned navHeld = 0;  // fourni par la plate-forme : directions maintenues (1 haut, 2 bas, 4 gauche, 8 droite)
  Component* selected = nullptr;  // EventSystem.currentSelectedGameObject
  bool keyNav = false;            // boutons plutôt que tactile
  void selectablesFrame();
  void navKeys(bool submit);
  void navMove(int dir);
  void navSubmit();
  void setSelected(Component* c);
  bool selUsable(Component* c);
  Component* selectableOn(Node* n);
  Component* findSelectable(Component* from, float dx, float dy);
  Component* findSelectableOn(Component* from, int dir);
  Component* defaultSelectable();
  void sliderStep(Component* slider, float delta);
  unsigned navPrevHeld = 0;
  float navRepeatT = 0;
  bool selTouchWas = false;
  Component* pressedSel = nullptr;
  std::vector<Component*> autoActive;
  std::map<Component*, int> selState;
  bool clickButton(Component* b);
  Component* buttonNamed(const char* name);
  void keyFrame();
  // état du pointeur fourni par la plate-forme (pixels, origine en bas à gauche)
  bool touchDown = false;
  float touchX = 0, touchY = 0;

  void start();                 // reprise de la sauvegarde ou nouvelle partie
  std::string savePath;         // ux0:data/Reigns/save.json sur Vita
  void saveGame();              // écrite au début de l'image suivante
  void flushSave();             // écrit la sauvegarde demandée, s'il y en a une
  bool savePending = false;
  void frame(float dt);         // une image
  // sons
  std::function<void(int sfx, int variant)> playSound;
  std::function<void(const GameEvent&)> onEvent;
  std::function<void()> onSave;  // à chaque écriture de sauvegarde (trophées)
  std::function<void(bool)> gameMusic;
  std::function<void(const std::string&, int, float, float, float)> speak;
  std::function<void(float)> fadeOutMusic;
  std::function<void(int, bool)> playSoundFade;
  std::function<void(int)> fadeStopSound;
  std::function<void(int)> stopSound;
  // type, fondu d'entrée, musique atténuée, durée de l'atténuation, volume
  std::function<void(int, bool, bool, float, float)> playSoundEx;
  std::function<void(int, bool, float)> stopSoundEx;
  std::function<void(int, float, bool, float)> fadeStopSoundEx;
  std::function<void(const std::string&, float)> snapshot;
  bool ghostly = false;
  void tutoNewCard(int bearer);
  void showDataCol(bool yes);  // événements de la logique (sons…)

 private:
  PCard* loadCard(Node* n, const std::string& kind);
  void cardInit(PCard* c, const std::string& yes, const std::string& no, const std::string& other, int dec);
  void cardUpdate(PCard* c, const std::string& yes, const std::string& no, const std::string& q);
  void cardShowDecision(PCard* c, int dec);
  void cardStopCorout(PCard* c);
  void cardCustomImage(PCard* c, const std::string& src);
  void cardDefaultImage(PCard* c);
  void cardHide(PCard* c);
  void cardGoToPos(PCard* c, float x, float y) { if (c && c->mytrans) { c->mytrans->apX = x; c->mytrans->apY = y; } }
  void cardLerpToPos(PCard* c, float x, float y, float k);
  void cardSlerpToPos(PCard* c, float xp, float yp);
  void cardDisappear(PCard* c, float vx, float vy);
  void cardRotateTo(PCard* c, float ang);
  void cardUnset(PCard* c) { if (c->cardGraphics) c->cardGraphics->activeSelf = false; }
  void charInit(PCard* c, const std::string& yes, const std::string& no, const std::string& q, int id, int dec);
  void normalEyes(PCard* c);
  void stopEyes(PCard* c);
  CoPtr moveEyes(PCard* c);
  CoPtr blinkCo(PCard* c);
  CoPtr colorCo(TextC* t, Color target);
  CoPtr moveFondCo(PCard* c, float x, float y);

  PCard* instantiateCard(int bearer, const std::string& overridesprite);
  void unsetCard(PCard* c);
  void displayCharacterVisuals();
  void changeQuestion(const std::string& q);
  CoPtr doChangeQuestion(std::string text);
  CoPtr questionCo;
  CoPtr hideCardCo(PCard* c);
  CoPtr doShowNextCard();
  CoPtr yieldStart();
  void startReignVisuals();
  void initNumbers();
  void setDataTexts();
  void startInteraction();
  // glissement
  void slideFrame();
  void updateSlide(float x, float y);
  void startSlide(float x);
  void stopSlide();
  void validSlide();
  void gameUpdate();
  void applyGauges();
  void* self() { return this; }
};

float quintEaseOut(float t, float b, float c, float d);

}  // namespace reigns
