// Modèle de données du jeu.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reigns {

// Variables
enum Var { V_custom = 0, V_spiritual, V_military, V_treasure, V_demography, V_age, V_overall, V_year, V_chain,
           V_add, V_remove, V_end, V_destroy, V_dynasty };
const std::vector<std::string>& variableNames();

// Personnages
enum Bearer : int {
  B_none = 0, B_end, B_anyone, B_priest, B_diplomat, B_spy, B_prince, B_queen, B_nobleman, B_farmer, B_bird,
  B_doctor, B_duke, B_general, B_merchant, B_soldier, B_jester, B_monk, B_witch, B_foreign_princess, B_lady,
  B_courtesan, B_viking, B_dog, B_black_bird, B_dragon, B_ghost, B_dungeon, B_nun, B_executioner, B_explorator,
  B_prophet, B_parker, B_werewolf, B_homunculus, B_minstrel, B_painter, B_rival, B_skeleton, B_fortune_teller,
  B_lover, B_barbare, B_cat, B_alien, B_forest, B_animator
};
const std::vector<std::string>& bearerNames();
std::string bearerName(int b);  // Enum.ToString

enum CondKind { C_above = 0, C_below, C_equal, C_round, C_notequal };
enum Display { D_none = 0, D_hidden, D_moving, D_locked };
enum CardType { CT_none = 0, CT_character, CT_objective, CT_effect, CT_end, CT_intercale, CT_custom, CT_duel };
enum GameState { GS_start = 0, GS_restart, GS_interreign, GS_interaction, GS_transition, GS_gameover, GS_none };
enum ObjState { OS_archived = 0, OS_assigned = 1, OS_active = 2, OS_waiting = 3, OS_hidden = 4 };
enum SpecialEffect { SE_lover = 0, SE_deaf, SE_drunk, SE_stone, SE_devilvisit, SE_devilcurse, SE_nochurch,
                     SE_dungeon, SE_crusade, SE_colonies, SE_clarity };
const std::vector<std::string>& specialNames();
enum AchieveType { AT_endcard = 0, AT_card, AT_character, AT_objective, AT_highscore, AT_none };

struct Condition {
  int variable = V_custom;
  std::string custom_name;
  int condition = C_above;
  float value = 0;
  int bearer = B_none;
  bool orlimit = false;
};

struct Outcome {
  int variable = V_custom;
  std::string custom_name;
  float value = 0;
  bool orlimit = false;
  int display = D_none;
  int bearer = B_none;
};

struct Card {
  std::string name;
  int id = 0;
  std::string question, override_yes, override_no, answer_yes, answer_no;
  int bearer = B_none;
  std::string bearerVariation;
  std::vector<Condition> conditions;
  float weight = 0;
  int lockturn = 0;
  int nextturn = 0;
  bool isLocked = false;
  bool wasSeen = false;
  std::vector<Outcome> yes_outcomes, no_outcomes;
};
using CardList = std::vector<std::shared_ptr<Card>>;

struct Effect {
  std::string tag;
  int length = 0;
  int lastyear = 0;
  bool active = false;
  std::vector<Outcome> outcomes;
};

struct Objective {
  std::string name;
  int id = 0;
  int pid = 0;
  std::string title, description, achievement;
  std::vector<Condition> conditions;
  int state = OS_hidden;
};

struct Music {
  std::string name;
  std::vector<std::string> S, A, T, B;  // échantillons (chemins Resources)
  std::string SFallback, AFallback, TFallback, BFallback;
  std::vector<Condition> conditions;
  int dynastyID = 0;
  bool smart = false;
  double overlap = 0;
  int maxphrase = 0;
  int nbphrase = 0;
  bool updated = false;
};

struct BearerState {
  std::string name;
  std::string overridesprite;
  bool wasSeen = false;
  int bearer = B_none;
  bool hasVote = false;
  float vote = 0;
};

struct PostponeEvent {
  float year = 0;
  std::string card;
  int bear = B_none;
};

struct Reign {
  std::string name, nick, nickId, endCard;
  bool isDead = false;
  int start = 0, end = 0;
};

}  // namespace reigns
