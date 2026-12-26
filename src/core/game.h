// Logique pure du jeu (aucun rendu, aucun son) : cartes, jauges, effets, objectifs, dynastie, textes.
// Les effets visibles ou sonores sont émis comme événements que la
// couche de présentation consomme.
#pragma once
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <memory>

#include "core/duel.h"
#include "core/model.h"
#include "core/net.h"

namespace reigns {

// Accès aux tables de données (texte décodé de texts/<nom>), fourni par la plate-forme.
using TextLoader = std::function<std::string(const std::string& name)>;

struct GameEvent {
  enum Kind {
    Sound,
    EndSound,       // s = "dossier/nom" de Resources (son de mort)
    Modal,          // a = type de fenêtre ; s = texte/identifiant ; s2 = texte 2
    EffectOpened,   // s = tag
    EffectClosed,   // s = tag
    SpecialOpened,  // a = SpecialEffect, s = tag
    SpecialClosed,  // a = SpecialEffect, s = tag
    GaugeChanged,   // a = Variables
    ReignStarted,
    ReignEnded,
    NewYear,
    CardShown,
  } kind;
  int a = 0, b = -1;
  std::string s, s2;
};

// Une jauge
struct Gauge {
  int var = V_custom;
  int dataReal = 0;
  int addReal = 0;
  bool isLock = false;
  bool stayHidden = false;
  bool isMoving = false;
  bool active = true;      // gameObject.activeSelf
  // dernier aperçu (pour la présentation)
  int previewAdd = 0;
  int previewDisplay = D_none;
  bool previewVisible = false;
  void setData(int v) { dataReal = v; }
  void setAdd(int value, int display);
  int resolveAddition();
};

class Game {
 public:
  explicit Game(TextLoader loader);
  Game(const Game&) = delete;
  Game& operator=(const Game&) = delete;

  // ---- configuration de scène ----
  // Personnages de départ, famille, animaux, coups de duel : lus dans la scène du jeu.
  void configure(const class Json& settings, const class Json& duelSettings);
  std::vector<int> defaultBearers, family, pets, susceptible;
  int startage = 0, startyear = 603;

  // ---- langue ----
  std::string lang = "en";
  bool asiaLayout = false;
  void setLang(const std::string& l);
  std::string sceneText(const std::string& name, int id = 0) const;
  std::string sceneNum(const std::string& name, int num) const;
  std::string enumeral(int nb) const;
  std::string bearerDisplayName(int bearer);                         // GetName
  std::string kingName(const std::string& last);
  std::map<std::string, std::vector<std::string>> otherTexts;        // OtherTexts (all_i18n)
  std::map<std::string, std::string> prefs;                          // PlayerPrefs (chaînes)

  // ---- état de la partie ----
  CardList cards, hiddenCards;
  std::shared_ptr<Card> card;
  int cardType = CT_character, lastType = CT_none;
  std::vector<BearerState> bearers;
  std::vector<int> humans, seenBearers;
  std::vector<std::string> seenEnds, endCards, incrCustom;
  std::vector<std::pair<int, float>> dataVar;               // Variables -> valeur
  std::vector<std::pair<std::string, float>> dataCustom;    // nom -> valeur
  std::vector<PostponeEvent> postponeEvents;
  std::vector<Outcome> default_outcomes, null_outcomes;
  std::vector<Gauge> gauges;  // uielements : spiritual, treasure, military, demography
  int curBearer = -1, curLover = -1;   // indices dans bearers (−1 = null)
  int lastBearer = B_none;
  int prevLastBearer = B_none;  // lastBearer avant la carte affichée
  std::string cardSelectArg;    // carte demandée au moment de l'affichage
  int decision = -10, curdec = 0;
  int turns = 0;
  int lastage = 0, maxage = 0;
  int cardtoberemoved = -1, bearertoremove = B_none;
  bool newyear = false, forcenext = false, onlyYes = false, onlyNo = false;
  bool isLive = false, isOver = false, alreadyHigh = false;
  std::string nextCard, intercale, title, nickname;
  int state = GS_none, oldstate = GS_none;
  std::string readerNextname;
  int curEffect = -1;          // index dans effects
  // Reprise (adaptation console) : carte personnage affichée au moment de la sauvegarde, réaffichée au
  // relancement au lieu d'un nouveau tirage (identifiant de carte, personnage qui la portait).
  int resumeCard = -1, resumeBearer = -1;

  // ---- effets ----
  std::vector<Effect> effects;
  std::vector<int> cureffects;  // indices
  int nbEffect = 0;
  std::map<std::string, int> specials;
  int effLover = B_none, effCurdec = 0;
  bool randomizeClip = false;

  // ---- objectifs ----
  std::vector<Objective> objectives;
  std::vector<int> objectivesActive;

  // ---- dynastie ----
  std::vector<Reign> reigns;
  struct Achievement { std::string name; int type; };
  std::vector<Achievement> achieves;

  // ---- duel ----
  std::vector<int> kingMoves;            // coups appris
  std::unique_ptr<Duel> duel;
  void subscribeDuel(bool on);
  void displayCustomCard(const std::string& name, const std::string& yes, const std::string& no, int bearer);
  bool transitionReady() const;
  void update(float dt);                 // une image (coroutines du duel)

  // ---- abonnés au choix et à la fin d'un tour (dans l'ordre d'abonnement) ----
  enum Sub { SUB_checkEffects, SUB_checkObjectives, SUB_doCurse, SUB_preCurse, SUB_preVisit, SUB_duelMove,
             SUB_preMove };
  std::vector<int> choiceSubs, updateSubs;
  bool onChoice(int dec);
  void onUpdate();
  void subscribe(std::vector<int>& l, int s) { l.push_back(s); }
  void unsubscribe(std::vector<int>& l, int s);
  bool decisionTextShown = true;

  std::vector<GameEvent> events;

  // ---- déroulement ----
  // Démarrage d'une nouvelle partie.
  void newGame();
  // Glissement et décision
  void updateDecision(int dec);
  void showDec(int dec, int sfx);
  void hideDecision();
  void validateDecision();
  // Enchaînement en deux temps, la présentation gère les attentes.
  void transitionBegin();
  void transitionDisplay();             // retrait des cartes usées, puis affichage de la carte suivante
  void transitionEnd();                 // état interaction
  // Fin de règne
  void endReignApply();
  void startReign(bool beginTransition = true);  // la présentation lance la transition elle-même

  // ---- variables ----
  float getFloat(int var);
  float getFloat(const std::string& name);
  void setFloat(int var, float v);
  void setFloat(const std::string& name, float v);
  void addFloat(int var, float v);
  void addFloat(const std::string& name, float v);
  bool has(const std::string& name);
  int getAge() { return floatToInt(getFloat(V_age)); }
  int getYear() { return floatToInt(getFloat(V_year)); }
  float getVal(int var, const std::string& custom);
  float defaultVariable(int var) const;
  void addKnownVariable(int var);
  void addCustomVariable(const std::string& name);
  void addEndCard(const std::string& s);

  // ---- cartes ----
  CardList readCards(bool hidden);
  std::shared_ptr<Card> selectCard(const std::string& next, int forcebearer);
  bool testCard(const Card& c, bool smallbatch);
  bool testCond(const std::vector<Condition>& conds);
  std::shared_ptr<Card> cardToReturn(std::shared_ptr<Card> c);
  void displayCharacterCard(int curdec);
  std::string treatText(const std::string& s);

  // ---- personnages ----
  int findBearer(int b) const;
  int addBearer(int b);
  void removeBearer(int b);
  bool removeCurrentBearer(const std::string& msg);

  // ---- effets ----
  std::vector<Effect> readEffects();
  void checkEffects();
  void closeEffect(int idx);
  void openEffect(int idx);
  void setEffect(const std::vector<Outcome>& outcomes);
  void removeEffect(const std::vector<Outcome>& outcomes);
  void openSpecial(const std::vector<Outcome>& outcomes, const std::string& tag);
  void closeSpecial(const std::string& tag);
  std::string scrambleQuestion(const std::string& q);   // si l'effet sourd est actif
  void doCurse();

  // ---- objectifs ----
  std::vector<Objective> readObjectives(bool nostatechange);
  void updateActives();
  void checkObjectives();
  void updateObjectives();
  void unlockCards(const std::vector<Condition>& conds, bool locked);
  void lockCards(const Condition& c, bool locked);
  void lockCardsOutcome(const Condition& c, bool locked);

  // ---- dynastie ----
  void kingdomStartReign(const std::string& name, const std::string& nick, int start);
  void kingdomFinishReign(int end, const std::string& endcard);
  bool checkHighScore(int age);
  std::string fullKingName();
  void setNick(const std::string& nick, const std::string& nickId);

  // textes d'un effet (table effects_i18n, colonnes de la langue)
  std::string effectText(const std::string& tag, bool description) {
    auto lines = tableLines("effects_i18n");
    if (lines.empty()) return "";
    auto cols = split(lines[0], ';');
    int col = -1;
    std::string want = lang + (description ? "_description" : "_title");
    for (size_t k = 0; k < cols.size(); k++) if (startsWith(cols[k], want)) { col = (int)k; break; }
    if (col < 0) return "";
    for (size_t i = 1; i < lines.size(); i++) {
      auto row = split(lines[i], ';');
      if (!row.empty() && row[0] == tag && col < (int)row.size()) return row[col];
    }
    return "";
  }
  // conditions d'une table
  std::vector<Condition> parseConditions(const std::string& s) { return treatCondition(s); }
  std::vector<std::string> tableRows(const std::string& name) { return tableLines(name); }

  // utilitaires de présentation
  const std::shared_ptr<Card>& currentCard() const { return card; }
  Gauge* gauge(int var);
  std::string questionText;   // texte affiché
  std::string yesText, noText, characterName;
  std::string cardImage;      // "bearer/variation" ou "end/variation" ; vide = image par défaut

 private:
  TextLoader load_;
  std::vector<std::string> tableLines(const std::string& name);
  Card parseCard(const std::vector<std::string>& row, const std::vector<std::string>& cols,
                 const std::map<std::string, std::vector<std::string>>& i18n);
  std::map<std::string, std::vector<std::string>> cardLanguageStrings();
  std::vector<Condition> treatCondition(const std::string& s);
  Condition parseCondition(const std::string& s, bool orl);
  int extractBearer(const std::string& prefix, const std::string& s);
  Outcome outcomeVarVal(const std::string& var, const std::string& val);
  Outcome outcomeCustom(const std::string& s, bool orl);
  std::vector<Outcome> treatOutcome(const std::string& s);
  void parseOtherTexts();
  std::string treatCardText(const std::string& s) const;
  std::string findAndReplace(const std::string& s, const std::string& key);
  std::string lastnam_;
  void addOutcomes();
  void newYearStep();
  void setNextCard(const std::string& name);
  void showOutcome(const std::vector<Outcome>* list, bool withdef);
  const std::vector<Outcome>& outcomeList(int dec);
  void equalize();
  void doDestroy();
  void configureStart();
  void emit(GameEvent::Kind k, int a = 0, int b = -1, const std::string& s = "", const std::string& s2 = "") {
    events.push_back(GameEvent{k, a, b, s, s2});
  }
};

}  // namespace reigns
