// Logique du jeu : cartes, jauges, effets, objectifs, dynastie.
#include "core/game.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "engine/json.h"

namespace reigns {

// ---------------------------------------------------------------- jauges
void Gauge::setAdd(int value, int display) {
  if (!active) return;
  int s = dataReal + value;
  int add = value;
  if ((unsigned)s > 99u) add = 100 - dataReal;
  if (s < 1) add = -dataReal;
  previewDisplay = display;
  if (add == 0 || isLock) {
    addReal = 0;
    previewVisible = false;
    previewAdd = 0;
    return;
  }
  previewVisible = true;
  previewAdd = add;
  if (display == D_moving || display == D_none || display == D_hidden) addReal = add;
  // D_locked : addReal n'est pas modifié (comme dans le jeu mobile)
}

int Gauge::resolveAddition() {
  if (addReal != 0 && !isLock) dataReal += addReal;
  return dataReal;
}

// ---------------------------------------------------------------- construction
Game::Game(TextLoader loader) : load_(std::move(loader)) {
  duel.reset(new Duel(*this));
  for (int v : {V_spiritual, V_treasure, V_military, V_demography}) {
    Gauge g;
    g.var = v;
    gauges.push_back(g);
  }
}

static std::vector<int> intList(const Json& j) {
  std::vector<int> v;
  for (size_t i = 0; i < j.size(); i++) v.push_back(j[i].i());
  return v;
}

void Game::configure(const Json& settings, const Json& duelSettings) {
  defaultBearers = intList(settings["defaultBearers"]);
  family = intList(settings["family"]);
  pets = intList(settings["pets"]);
  susceptible = intList(settings["susceptible"]);
  startage = settings["startage"].i();
  duel->referenceFight.clear();
  duel->bearersMoves.clear();
  const Json& moves = duelSettings["referenceFight"];
  for (size_t i = 0; i < moves.size(); i++)
    duel->referenceFight.push_back({moves[i]["chain"].i(), moves[i]["category"].i(), intList(moves[i]["moves"])});
  const Json& known = duelSettings["bearersMoves"];
  for (size_t i = 0; i < known.size(); i++)
    duel->bearersMoves.push_back({known[i]["bearer"].i(), intList(known[i]["chains"])});
}

Gauge* Game::gauge(int var) {
  for (auto& g : gauges) if (g.var == var) return &g;
  return nullptr;
}

void Game::setLang(const std::string& l) {
  lang = l;
  asiaLayout = (l == "jp" || l == "ko" || l == "sc" || l == "tc");
  parseOtherTexts();
}

// ---------------------------------------------------------------- textes de la scène
std::string Game::sceneText(const std::string& name, int id) const {
  auto it = otherTexts.find(name);
  if (it == otherTexts.end() || id < 0 || id >= (int)it->second.size()) return "";
  std::string s = it->second[id];
  if (asiaLayout) s = replaceAll(s, "+", "\n");
  return s;
}

std::string Game::sceneNum(const std::string& name, int num) const {
  auto it = otherTexts.find(name);
  if (it == otherTexts.end()) return "";
  const auto& l = it->second;
  int idx;
  if (lang == "ru" && l.size() == 3) {
    int last = num % 10, last2 = num % 100;
    if (last == 1 && last2 != 11) idx = 0;
    else if (last >= 2 && last <= 4 && (last2 < 12 || last2 > 14)) idx = 1;
    else idx = 2;
  } else if (num == 1) idx = 0;
  else idx = l.size() == 2 ? 1 : 0;
  return idx < (int)l.size() ? l[idx] : "";
}

std::string Game::enumeral(int nb) const {
  std::string n = intToString(nb);
  if (lang == "jp" || lang == "sc" || lang == "tc") return sceneText("num", 0) + n + sceneText("num", 1);
  if (lang == "fr") return n + sceneText("num", nb == 1 ? 0 : 1);
  if (lang == "en") {
    std::string last = n.substr(n.size() - 1), last2 = n.size() > 1 ? n.substr(n.size() - 2) : "00";
    int i = 3;
    if (last == "1" && last2 != "11") i = 0;
    else if (last == "2" && last2 != "12") i = 1;
    else if (last == "3") i = last2 != "13" ? 2 : 3;
    return n + sceneText("num", i);
  }
  if (lang == "es") {
    std::string last = n.substr(n.size() - 1);
    int i = (last == "1" || last == "3") ? (nb == 11 ? 1 : 0) : 1;
    return n + sceneText("num", i);
  }
  return n + sceneText("num", 0);
}

std::string Game::findAndReplace(const std::string& s, const std::string& key) {
  const auto& l = otherTexts.at(key);
  lastnam_ = l[globalRandom().range(0, (int)l.size())];
  return replaceAll(s, "<" + key + ">", lastnam_);
}

std::string Game::bearerDisplayName(int b) {
  const auto& l = otherTexts.at(bearerName(b));
  std::string s = l[0];
  if (contains(s, "<...>")) s = replaceAll(s, "<...>", l[globalRandom().range(1, (int)l.size())]);
  s = findAndReplace(s, "male_names");
  if (b == B_prince) prefs["princename"] = lastnam_;
  s = findAndReplace(s, "female_names");
  s = findAndReplace(s, "king_names");
  s = findAndReplace(s, "exotic_male_names");
  s = findAndReplace(s, "last_names");
  s = findAndReplace(s, "places");
  return s;
}

std::string Game::kingName(const std::string& last) {
  auto it = prefs.find("princename");
  if (it != prefs.end()) {
    std::string n = it->second;
    prefs.erase(it);
    return n;
  }
  std::vector<std::string> l = otherTexts.at("king_names");
  if (!last.empty()) {
    auto f = std::find(l.begin(), l.end(), last);
    if (f != l.end()) l.erase(f);
  }
  return l[globalRandom().range(0, (int)l.size())];
}

// ---------------------------------------------------------------- variables
float Game::defaultVariable(int var) const {
  if (var == V_dynasty) return 1.0f;
  if (var == V_year) return (float)startyear;
  if (var == V_age) return (float)startage;
  return 50.0f;
}

float Game::getFloat(int var) {
  for (auto& d : dataVar) if (d.first == var) return d.second;
  float v = defaultVariable(var);
  dataVar.push_back({var, v});
  return v;
}

float Game::getFloat(const std::string& name) {
  for (auto& d : dataCustom) if (d.first == name) return d.second;
  return 0;
}

void Game::setFloat(int var, float v) {
  for (auto& d : dataVar) if (d.first == var) { d.second = v; return; }
  dataVar.push_back({var, v});
}

void Game::setFloat(const std::string& name, float v) {
  for (auto& d : dataCustom) if (d.first == name) { d.second = v; return; }
  dataCustom.push_back({name, v});
}

void Game::addFloat(int var, float v) {
  for (auto& d : dataVar) if (d.first == var) { d.second += v; return; }
  throw std::runtime_error("AddFloat: variable absente");
}

void Game::addFloat(const std::string& name, float v) {
  for (auto& d : dataCustom)
    if (d.first == name) { float r = d.second + v; d.second = r < 0 ? 0.0f : r; return; }
  throw std::runtime_error("AddFloat: variable absente " + name);
}

bool Game::has(const std::string& name) {
  for (auto& d : dataCustom) if (d.first == name) return d.second > 0;
  return false;
}

float Game::getVal(int var, const std::string& custom) {
  if (var != V_custom) {
    for (auto& d : dataVar) if (d.first == var) return d.second;
  } else {
    for (auto& d : dataCustom) if (d.first == custom) return d.second;
  }
  throw std::runtime_error("GetVal: variable absente");
}

void Game::addKnownVariable(int var) {
  for (auto& d : dataVar) if (d.first == var) return;
  dataVar.push_back({var, defaultVariable(var)});
}

void Game::addCustomVariable(const std::string& name) {
  for (auto& d : dataCustom) if (d.first == name) return;
  if (netLength(name) >= 4 && substr(name, 0, 4) == "inc_") incrCustom.push_back(name);
  float def = (netLength(name) >= 3 && substr(name, 0, 3) == "nb_") ? 0.0f : -1.0f;
  dataCustom.push_back({name, def});
}

void Game::addEndCard(const std::string& s) {
  if (s.empty()) return;
  if (std::find(endCards.begin(), endCards.end(), s) == endCards.end()) endCards.push_back(s);
}

void Game::equalize() {
  for (int v : {V_military, V_spiritual, V_demography, V_treasure, V_overall}) setFloat(v, 50.0f);
}

// ---------------------------------------------------------------- conditions
bool Game::testCond(const std::vector<Condition>& conds) {
  bool r = true;
  for (const Condition& c : conds) {
    if (c.orlimit) r = true;
    bool ok = true;
    if (c.bearer != B_none && c.condition != C_round) {
      int bi = findBearer(c.bearer);
      switch (c.condition) {
        case C_equal: ok = bi >= 0; break;
        case C_notequal: ok = bi < 0; break;
        case C_below: ok = bi >= 0 && bearers[bi].vote <= c.value; break;
        case C_above: ok = bi >= 0 && bearers[bi].vote >= c.value; break;
      }
    } else {
      switch (c.condition) {
        case C_equal:
          ok = c.variable == V_chain ? (card && card->name == c.custom_name) : getVal(c.variable, c.custom_name) == c.value;
          break;
        case C_notequal:
          ok = c.variable == V_chain ? !(card && card->name == c.custom_name) : getVal(c.variable, c.custom_name) != c.value;
          break;
        case C_below: ok = getVal(c.variable, c.custom_name) <= c.value; break;
        case C_above: ok = getVal(c.variable, c.custom_name) >= c.value; break;
        case C_round: ok = std::fmod(getVal(c.variable, c.custom_name), c.value) == 0.0f; break;
      }
    }
    if (!ok) r = false;
    if (r && c.orlimit) return true;
  }
  return r;
}

// ---------------------------------------------------------------- personnages
int Game::findBearer(int b) const {
  for (size_t i = 0; i < bearers.size(); i++) if (bearers[i].bearer == b) return (int)i;
  return -1;
}

int Game::addBearer(int b) {
  if (findBearer(b) >= 0 || b == B_end || b == B_anyone) return -1;
  BearerState s;
  s.bearer = b;
  s.name = bearerDisplayName(b);
  s.hasVote = std::find(susceptible.begin(), susceptible.end(), b) != susceptible.end();
  if (std::find(pets.begin(), pets.end(), b) == pets.end()) humans.push_back(b);
  bearers.push_back(s);
  return (int)bearers.size() - 1;
}

void Game::removeBearer(int b) {
  int i = findBearer(b);
  if (i < 0) return;
  if (std::find(defaultBearers.begin(), defaultBearers.end(), b) != defaultBearers.end()) {
    PostponeEvent e;
    e.year = getFloat(V_year) + 20.0f;  // délai de retour
    e.bear = b;
    postponeEvents.push_back(e);
  }
  bool wasLover = curLover == i;
  bool wasCur = curBearer == i;
  bearers.erase(bearers.begin() + i);
  if (curBearer > i) curBearer--; else if (wasCur) curBearer = -1;
  if (curLover > i) curLover--;
  if (wasLover) { curLover = -1; setFloat("isLover", -1.0f); }
  auto h = std::find(humans.begin(), humans.end(), b);
  if (h != humans.end()) humans.erase(h);
}

bool Game::removeCurrentBearer(const std::string& msg) {
  if (!card || !card->override_yes.empty() || card->bearer == B_end || curBearer < 0) return false;
  int b = bearers[curBearer].bearer;
  if (b == B_ghost || b == B_dungeon || b == B_skeleton || b == B_animator) return false;
  if (lastType != CT_character) return false;
  intercale = treatText(msg);
  cardType = CT_intercale;
  removeBearer(b);
  nextCard = "";
  return true;
}

// ---------------------------------------------------------------- texte
std::string Game::treatText(const std::string& input) {
  std::string s = input;
  for (auto& b : bearers) s = replaceAll(s, "<" + bearerName(b.bearer) + ">", b.name);
  if (curBearer >= 0) {
    s = replaceAll(s, "<anyone>", bearers[curBearer].name);
    if (curLover >= 0) s = replaceAll(s, "<lover>", bearers[curLover].name);
  }
  for (auto& d : dataVar) {
    std::string key = "<" + variableNames()[d.first] + ">";
    if (contains(s, key)) s = replaceAll(s, key, floatToString(std::fabs(d.second)));
  }
  return s;
}

// ---------------------------------------------------------------- tirage
bool Game::testCard(const Card& c, bool smallbatch) {
  if (c.isLocked) return false;
  if (c.weight == 0 && !smallbatch) return false;
  if (c.bearer != B_anyone && c.bearer == lastBearer && c.bearer != B_lover && !smallbatch) return false;
  if (findBearer(c.bearer) < 0 && !(c.bearer == B_end || c.bearer == B_anyone || c.bearer == B_lover)) return false;
  if (c.bearer == B_lover && curLover < 0) return false;
  if (c.nextturn > turns) return false;
  return testCond(c.conditions);
}

std::shared_ptr<Card> Game::cardToReturn(std::shared_ptr<Card> c) {
  if (!c) for (auto& x : cards) if (x->id == 788) { c = x; break; }
  if (!c->wasSeen) {
    c->wasSeen = true;
    achieves.push_back({c->name, AT_card});
  }
  if (findBearer(c->bearer) < 0) addBearer(c->bearer);
  return c;
}

std::shared_ptr<Card> Game::selectCard(const std::string& next, int forcebearer) {
  std::vector<float> weights = {0.0f};
  CardList cand;
  bool isNamed = next != "";
  CardList* pool = &cards;
  CardList found;
  if (isNamed) {
    CardList& list = substr(next, 0, 1) == "_" ? hiddenCards : cards;
    for (auto& c : list) {
      bool ok = (forcebearer | 2) == 2 ? c->name == next
                                       : (c->name == next && (c->bearer == B_anyone || c->bearer == forcebearer));
      if (ok) found.push_back(c);
    }
    if (found.size() == 1) {
      if (forcenext || testCond(found[0]->conditions)) {
        forcenext = false;
        return cardToReturn(found[0]);
      }
      nextCard = "";
    } else if (found.empty()) {
      nextCard = "";
    } else {
      pool = &found;
    }
  }
  for (auto& c : *pool) {
    if (testCard(*c, isNamed)) {
      weights.push_back(weights.back() + c->weight);
      cand.push_back(c);
      if (c->weight == -1.0f) return cardToReturn(c);
    }
  }
  if (cand.size() == 1) return cardToReturn(cand[0]);
  if (cand.empty()) {
    for (auto& c : cards)
      if (c->nextturn >= 1) c->nextturn = std::max(std::min(c->nextturn, 1000500), 500) - 500;
    if (!pool->empty()) return cardToReturn((*pool)[0]);
    return cardToReturn(nullptr);
  }
  float r = globalRandom().range(0.1f, weights.back());
  for (size_t k = 0; k < weights.size(); k++)
    if (weights[k] > r) return cardToReturn(cand[k - 1]);
  return nullptr;
}

// ---------------------------------------------------------------- affichage
void Game::displayCharacterCard(int cd) {
  int resumeB = B_none;
  std::shared_ptr<Card> resumed;
  if (resumeCard >= 0) {  // reprise : même carte qu'à la sauvegarde
    for (CardList* l : {&cards, &hiddenCards})
      for (auto& c : *l) if (c->id == resumeCard) resumed = c;
    resumeB = resumeBearer;
    resumeCard = resumeBearer = -1;
  }
  cardSelectArg = nextCard;
  if (resumed) { forcenext = false; card = cardToReturn(resumed); }
  else card = selectCard(nextCard, B_none);
  if (card->bearer == B_end) {
    emit(GameEvent::Sound, 28, -1);
    std::string var = card->bearerVariation, folder = "end_sfx", name = var;
    if (var == "dead_king_duel") name = "dead_king_army";
    else if (var == "dead_king_burned_burn") name = "dead_king_fire";
    else if (var == "dead_king_rat") { folder = "effects_sfx"; name = "plague"; }
    else if (var == "final_free") name = "dead_king_grand";
    else if (var == "final_hell") { folder = "effects_sfx"; name = "devil_visit"; }
    emit(GameEvent::EndSound, 0, -1, folder + "/" + name);
    if (contains(var, "final_")) isOver = true;
    cardType = CT_end;
    // sans effet (wasSeen déjà vrai), conservé pour mémoire
    characterName = "";
    questionText = treatText(card->question);
    yesText = noText = "";
    cardImage = var.empty() ? "" : "end/" + var;
    curBearer = -1;
    emit(GameEvent::CardShown, CT_end);
    return;
  }
  cardType = CT_character;
  if (card->bearer == B_lover) curBearer = curLover;
  else if (card->bearer == B_anyone) {
    std::vector<int> nonPets;
    for (size_t i = 0; i < bearers.size(); i++)
      if (std::find(pets.begin(), pets.end(), bearers[i].bearer) == pets.end()) nonPets.push_back((int)i);
    curBearer = nonPets[globalRandom().range(0, (int)nonPets.size())];
    if (resumed && findBearer(resumeB) >= 0) curBearer = findBearer(resumeB);
  } else curBearer = findBearer(card->bearer);
  // effets spéciaux
  int b = bearers[curBearer].bearer;
  for (auto& sp : specials) {
    if (sp.second == SE_lover) onlyYes = (b == B_lover || b == effLover);
    if (sp.second == SE_nochurch) onlyYes = (b == B_priest || b == B_monk || b == B_nun);
    if (sp.second == SE_dungeon && card->bearerVariation == "trap") emit(GameEvent::Sound, 48, -1);
  }
  yesText = card->override_yes != "" ? treatText(card->override_yes) : sceneText("yes");
  noText = card->override_no != "" ? treatText(card->override_no) : sceneText("no");
  characterName = bearers[curBearer].name;
  if (card->bearerVariation != "") {
    cardImage = bearerName(b) + "/" + card->bearerVariation;
    if (card->bearerVariation == "dark") characterName = "? ? ?";
  } else if (bearers[curBearer].overridesprite != "") {
    cardImage = bearerName(b) + "/" + bearers[curBearer].overridesprite;
  } else {
    cardImage = "";
  }
  questionText = treatText(card->question);
  if (specials.size()) {
    for (auto& sp : specials) if (sp.second == SE_deaf) questionText = scrambleQuestion(questionText);
  }
  prevLastBearer = lastBearer;
  lastBearer = b;
  if (!bearers[curBearer].wasSeen) {
    bearers[curBearer].wasSeen = true;
    if (std::find(seenBearers.begin(), seenBearers.end(), b) == seenBearers.end()) seenBearers.push_back(b);
    achieves.push_back({bearerName(lastBearer), AT_character});
  }
  (void)cd;
  emit(GameEvent::CardShown, CT_character);
}

// ---------------------------------------------------------------- décision
const std::vector<Outcome>& Game::outcomeList(int dec) {
  if (dec == -1) return card->no_outcomes;
  if (dec == 1) return card->yes_outcomes;
  return null_outcomes;
}

void Game::showOutcome(const std::vector<Outcome>* list, bool withdef) {
  for (auto& g : gauges) {
    const Outcome* o = nullptr;
    for (auto& x : *list) if (x.variable == g.var) { o = &x; break; }
    const Outcome* d = nullptr;
    for (auto& x : default_outcomes) if (x.variable == g.var) { d = &x; break; }
    if (o) {
      int add = floatToInt(o->value);
      if (curBearer >= 0 && add < 0 && bearers[curBearer].vote < 0) {
        float v4 = bearers[curBearer].vote * 4.0f;
        add += std::isinf(v4) ? INT32_MIN : (int)v4;
      }
      if (d && withdef) g.setAdd(floatToInt(d->value) + add, o->display);
      else g.setAdd(add, o->display);
    } else {
      if (d && withdef) g.setAdd(floatToInt(d->value), D_none);
      else g.setAdd(0, D_none);
    }
  }
}

void Game::updateDecision(int dec) {
  decision = dec;
  if (!card) return;
  if (dec != 0) showOutcome(&outcomeList(dec), newyear);
  else showOutcome(&null_outcomes, false);
}

void Game::showDec(int dec, int sfx) {
  if (decision == dec) return;
  updateDecision(dec);
  // selon l'abonné, le texte de la réponse reste masqué
  decisionTextShown = choiceSubs.empty() ? true : onChoice(dec);
  emit(GameEvent::Sound, sfx, -1);
}

void Game::hideDecision() {
  if (decision == 0) return;
  decisionTextShown = true;
  updateDecision(0);
  if (!choiceSubs.empty()) onChoice(0);
  decision = 0;
}

bool Game::onChoice(int dec) {  // la valeur du dernier abonné est renvoyée
  std::vector<int> subs = choiceSubs;
  bool r = true;
  for (int sub : subs) {
    switch (sub) {
      case SUB_preCurse: effCurdec = dec; r = true; break;
      case SUB_preVisit: r = false; break;
      case SUB_preMove: r = duel->preMove(dec); break;
      default: break;
    }
  }
  return r;
}

void Game::onUpdate() {
  std::vector<int> subs = updateSubs;
  for (int sub : subs) {
    switch (sub) {
      case SUB_checkEffects: checkEffects(); break;
      case SUB_checkObjectives: checkObjectives(); break;
      case SUB_doCurse: doCurse(); break;
      case SUB_duelMove: duel->doMove(); break;
      default: break;
    }
  }
}

void Game::unsubscribe(std::vector<int>& l, int s) {  // dernière occurrence
  for (int k = (int)l.size() - 1; k >= 0; k--)
    if (l[k] == s) { l.erase(l.begin() + k); return; }
}

void Game::subscribeDuel(bool on) {
  if (on) { subscribe(choiceSubs, SUB_preMove); subscribe(updateSubs, SUB_duelMove); }
  else { unsubscribe(choiceSubs, SUB_preMove); unsubscribe(updateSubs, SUB_duelMove); }
}

void Game::displayCustomCard(const std::string& name, const std::string& yes, const std::string& no,
                             int bearer) {
  std::shared_ptr<Card> c = selectCard(name, bearer);
  questionText = treatText(c->question);
  for (auto& sp : specials) if (sp.second == SE_deaf) questionText = scrambleQuestion(questionText);
  yesText = yes.empty() ? c->override_yes : yes;
  noText = no.empty() ? c->override_no : no;
}

bool Game::transitionReady() const { return cardType != CT_duel || duel->checkReady(); }

void Game::update(float dt) {
  if (!duel) return;
  duel->dt = dt;
  duel->frame();
}

void Game::setNextCard(const std::string& name) {
  nextCard = name;
  if (cardType != CT_duel && contains(name, "duel_")) {
    cardType = CT_duel;
    duel->startDuel(card->bearer);
  }
}

void Game::newYearStep() {
  if (cardType != CT_intercale && nextCard == "" && cardType != CT_end) {
    addFloat(V_year, 1.0f);
    addFloat(V_age, 1.0f);
    newyear = true;
    emit(GameEvent::NewYear);
  } else {
    newyear = false;
  }
}

void Game::addOutcomes() {
  if (decision == 0 || !card || card->name.empty()) { emit(GameEvent::Sound, 10, 0); return; }
  if (cardType == CT_duel) return;
  nextCard = "";
  if (decision == -1 && card->answer_no != "") { intercale = treatText(card->answer_no); cardType = CT_intercale; }
  else if (decision == 1 && card->answer_yes != "") { intercale = treatText(card->answer_yes); cardType = CT_intercale; }
  if (curBearer >= 0 && bearers[curBearer].hasVote) {
    float v = bearers[curBearer].vote * 0.5f + (float)(decision * 2);
    bearers[curBearer].vote = v > 5 ? 5 : (v < -5 ? -5 : v);
  }
  std::vector<Outcome> list = outcomeList(decision);
  int sum = 0;
  bool skip = false;
  for (int i = (int)list.size() - 1; i >= 0; i--) {
    const Outcome& o = list[i];
    bool applied;
    if (o.orlimit) applied = !(globalRandom().range(0.0f, 1.0f) <= 0.5f || skip);
    else applied = !skip;
    if (applied) {
      switch (o.variable) {
        case V_spiritual: case V_military: case V_treasure: case V_demography:
          sum += floatToInt(o.value);
          break;
        case V_custom:
          if (substr(o.custom_name, 0, 3) == "nb_") {
            if (o.value != 0) addFloat(o.custom_name, o.value);
            else setFloat(o.custom_name, 0.0f);
          } else setFloat(o.custom_name, o.value);
          break;
        case V_chain:
          if (o.value <= 0) setNextCard(o.custom_name);
          else postponeEvents.push_back(PostponeEvent{getFloat(V_year) + o.value, o.custom_name, B_none});
          break;
        case V_add: addBearer(o.bearer); break;
        case V_remove:
          if (o.bearer == B_prince) prefs.erase("princename");
          bearertoremove = o.bearer;
          break;
        case V_destroy: cardtoberemoved = -2; break;  // index calculé ci-dessous
        default: break;
      }
      if (o.variable == V_destroy) {
        auto it = std::find(cards.begin(), cards.end(), card);
        cardtoberemoved = it == cards.end() ? -1 : (int)(it - cards.begin());
      }
    }
    skip = o.orlimit && applied;
  }
  for (auto& g : gauges) {
    setFloat(g.var, (float)g.resolveAddition());
    emit(GameEvent::GaugeChanged, g.var);
  }
  int variant = sum <= -11 ? 1 : sum < 0 ? 2 : sum == 0 ? 3 : sum <= 9 ? 4 : 5;
  emit(GameEvent::Sound, 10, variant);
  if (card->lockturn == -10) card->nextturn = turns + 1000;
  else if (card->lockturn == -1) {
    auto it = std::find(cards.begin(), cards.end(), card);
    cardtoberemoved = it == cards.end() ? -1 : (int)(it - cards.begin());
  } else card->nextturn = turns + card->lockturn;
  float overall = (getFloat(V_spiritual) + getFloat(V_demography) + getFloat(V_military) + getFloat(V_treasure)) * 0.25f;
  setFloat(V_overall, overall);
  newYearStep();
  turns++;
  if (nextCard == "") {
    float year = getFloat(V_year);
    for (size_t k = 0; k < postponeEvents.size(); k++) {
      if (postponeEvents[k].year <= year) {
        PostponeEvent e = postponeEvents[k];
        if (e.bear != B_none) addBearer(e.bear);
        else setNextCard(e.card);
        postponeEvents.erase(postponeEvents.begin() + k);
        break;
      }
    }
  }
  for (auto& n : incrCustom)
    if (getFloat(n) > 0) addFloat(n, 1.0f);
}

void Game::validateDecision() {
  if (cardType == CT_end) {
    events.push_back(GameEvent{GameEvent::ReignEnded});
  }
  addOutcomes();
  oldstate = state;
  state = GS_transition;
  transitionBegin();
  onlyYes = onlyNo = false;
  decision = -10;
}

void Game::doDestroy() {
  if (cardtoberemoved >= 0) {
    cards.erase(cards.begin() + cardtoberemoved);
    cardtoberemoved = -1;
  }
  if (bearertoremove != B_none) {
    removeBearer(bearertoremove);
    bearertoremove = B_none;
  }
}

void Game::transitionBegin() {
  curdec = decision;
  characterName = "";
  if (lastType == CT_intercale) newYearStep();
  onUpdate();
}

void Game::transitionDisplay() {
  doDestroy();
  lastType = cardType;
  if (cardType == CT_character) displayCharacterCard(curdec);
  else if (cardType == CT_effect) {
    card = nullptr;
    cardType = CT_character;
    emit(GameEvent::CardShown, CT_effect);
  } else if (cardType == CT_intercale) {
    card = nullptr;
    questionText = "";
    characterName = "";
    cardType = CT_character;
    emit(GameEvent::CardShown, CT_intercale);
  } else if (cardType == CT_duel) {
    // l'appelant attend que les combattants soient prêts (transitionReady)
    if (duel->checkDead()) displayCharacterCard(curdec);
    else emit(GameEvent::CardShown, CT_duel);
  }
}

void Game::transitionEnd() {
  oldstate = state;
  state = GS_interaction;
}

// ---------------------------------------------------------------- règnes
void Game::kingdomStartReign(const std::string& name, const std::string& nick, int start) {
  Reign r;
  r.name = name; r.nick = nick; r.start = r.end = start; r.isDead = false;
  reigns.push_back(r);
  prefs.erase("princename");
}

void Game::kingdomFinishReign(int end, const std::string& endcard) {
  if (reigns.empty()) return;
  Reign& r = reigns.back();
  r.end = end; r.isDead = true; r.endCard = endcard;
  achieves.clear();
}

bool Game::checkHighScore(int age) {
  if (reigns.size() == 1) return false;
  for (auto& r : reigns) if (r.end - r.start >= age && &r != &reigns.back()) return false;
  return true;
}

std::string Game::fullKingName() {
  if (title == "") title = kingName(title);
  if (nickname == "") return title;
  return lang == "tu" ? nickname + " " + title : title + " " + nickname;
}

void Game::setNick(const std::string& nick, const std::string& nickId) {
  nickname = nick;
  if (reigns.empty()) return;
  reigns.back().nick = nickname;
  if (!nickId.empty()) reigns.back().nickId = nickId;
}

void Game::configureStart() {
  decision = 0;
  cards = readCards(false);
  hiddenCards = readCards(true);
  title = kingName(title);
  kingdomStartReign(title, enumeral(1) + " " + sceneText("king"), startyear);
  effects = readEffects();
  subscribe(updateSubs, SUB_checkEffects);
  objectives = readObjectives(false);
  updateActives();
  subscribe(updateSubs, SUB_checkObjectives);
  startReign();
}

void Game::startReign(bool beginTransition) {
  questionText = "";
  isLive = true;
  hideDecision();
  setNick(nickname, "");
  for (auto& g : gauges) g.setData(floatToInt(getFloat(g.var)));
  cardType = CT_character;
  decision = 0;
  alreadyHigh = false;
  emit(GameEvent::ReignStarted);
  if (!beginTransition) return;
  oldstate = state;
  state = GS_transition;
  transitionBegin();
}

void Game::newGame() {
  cards = readCards(false);
  hiddenCards = readCards(true);
  for (int b : defaultBearers) addBearer(b);
  oldstate = state;
  state = GS_start;
  configureStart();
}

void Game::endReignApply() {
  isLive = false;
  lastage = getAge();
  startyear = getYear();
  setFloat(V_age, (float)startage);
  kingdomFinishReign(getYear(), card ? card->bearerVariation : "");
  updateObjectives();
  card = nullptr;
  nextCard = "";
  if (!isOver) {
    addFloat(V_dynasty, 1.0f);
    addFloat(V_year, 1.0f);
    setFloat(V_age, (float)startage);
    title = kingName(title);
    nickname.clear();
    kingdomStartReign(title, enumeral((int)reigns.size() + 1) + (lang == "ko" ? "" : " " + sceneText("king")), getYear());
  }
  equalize();
  for (int b : family) removeBearer(b);
  for (auto& d : dataCustom)
    if (!contains(d.first, "_keep")) d.second = (netLength(d.first) >= 3 && substr(d.first, 0, 3) == "nb_") ? 0.0f : -1.0f;
  std::vector<PostponeEvent> keep;
  for (auto& e : postponeEvents)
    if (e.card.empty() || contains(e.card, "_keep")) keep.push_back(e);
  postponeEvents = keep;
  for (auto& c : cards) if (c->lockturn == -10) c->nextturn = turns + 1;
  for (auto& c : hiddenCards) if (c->lockturn == -10) c->nextturn = turns + 1;
  checkEffects();
  for (auto& sp : specials) if (sp.second == SE_devilcurse) effCurdec = 0;
  oldstate = state;
  state = isOver ? GS_gameover : GS_interreign;
}

// ---------------------------------------------------------------- effets
void Game::setEffect(const std::vector<Outcome>& list) {
  for (auto& o : list) {
    Gauge* g = gauge(o.variable);
    if (o.display == D_hidden) { if (g) g->stayHidden = true; }
    else if (o.display == D_moving) { if (g) g->isMoving = true; }
    else if (o.display == D_locked) { if (g) g->isLock = true; }
    else {
      bool found = false;
      for (auto& d : default_outcomes)
        if (d.variable == o.variable && d.custom_name == o.custom_name) { d.value += o.value; found = true; break; }
      if (!found) default_outcomes.push_back(o);
    }
  }
}

void Game::removeEffect(const std::vector<Outcome>& list) {
  for (auto& o : list) {
    Gauge* g = gauge(o.variable);
    if (o.display == D_hidden) { if (g) g->stayHidden = false; }
    else if (o.display == D_moving) { if (g) g->isMoving = false; }
    else if (o.display == D_locked) { if (g) g->isLock = false; }
    else {
      for (auto& d : default_outcomes)
        if (d.variable == o.variable && d.custom_name == o.custom_name) { d.value -= o.value; break; }
    }
  }
}

void Game::openSpecial(const std::vector<Outcome>& outcomes, const std::string& tag) {
  const Outcome* sp = nullptr;
  for (auto& o : outcomes) if (!o.custom_name.empty() && substr(o.custom_name, 0, 8 <= netLength(o.custom_name) ? 8 : netLength(o.custom_name)) == "special_") { sp = &o; break; }
  if (!sp) return;
  int type;
  if (!enumParse(specialNames(), substr(sp->custom_name, 8), type)) return;
  if (type == SE_lover) {
    // amant = dernier personnage
    curLover = findBearer(lastBearer);
    effLover = lastBearer;
  } else if (type == SE_stone) {
    randomizeClip = true;
    for (auto& b : bearers) if (std::find(pets.begin(), pets.end(), b.bearer) == pets.end()) b.overridesprite = "champi";
  }
  if (type == SE_devilcurse) { subscribe(choiceSubs, SUB_preCurse); subscribe(updateSubs, SUB_doCurse); }
  if (type == SE_devilvisit) subscribe(choiceSubs, SUB_preVisit);
  specials[tag] = type;
  emit(GameEvent::SpecialOpened, type, -1, tag);
}

void Game::closeSpecial(const std::string& tag) {
  auto it = specials.find(tag);
  if (it == specials.end()) return;
  int type = it->second;
  if (type == SE_lover) { curLover = -1; }
  else if (type == SE_stone) {
    randomizeClip = false;
    for (auto& b : bearers) b.overridesprite = "";
  } else if (type == SE_nochurch || type == SE_lover) onlyYes = false;
  if (type == SE_devilcurse) { unsubscribe(choiceSubs, SUB_preCurse); unsubscribe(updateSubs, SUB_doCurse); }
  if (type == SE_devilvisit) unsubscribe(choiceSubs, SUB_preVisit);
  emit(GameEvent::SpecialClosed, type, -1, tag);
  specials.erase(it);
}

void Game::openEffect(int idx) {
  Effect& e = effects[idx];
  e.active = true;
  if (e.lastyear < getYear()) e.lastyear = getYear() + e.length;
  cureffects.push_back(idx);
  nbEffect++;
  curEffect = idx;
  cardType = CT_effect;
  setEffect(e.outcomes);
  openSpecial(e.outcomes, e.tag);
  emit(GameEvent::EffectOpened, idx, -1, e.tag);
}

void Game::closeEffect(int idx) {
  Effect& e = effects[idx];
  setFloat(e.tag, -1.0f);
  e.active = false;
  auto it = std::find(cureffects.begin(), cureffects.end(), idx);
  if (it != cureffects.end()) cureffects.erase(it);
  removeEffect(e.outcomes);
  nbEffect--;
  closeSpecial(e.tag);
  emit(GameEvent::EffectClosed, idx, -1, e.tag);
}

void Game::checkEffects() {
  std::vector<int> toOpen, toClose;
  int year = getYear();
  for (size_t i = 0; i < effects.size(); i++) {
    Effect& e = effects[i];
    if (e.active) {
      if (!has(e.tag) || e.lastyear < year) toClose.push_back((int)i);
    } else if (has(e.tag)) toOpen.push_back((int)i);
  }
  std::vector<int> cur = cureffects;
  while ((int)toOpen.size() - (int)toClose.size() + nbEffect >= 5 && !cur.empty()) {
    toClose.push_back(cur[0]);
    cur.erase(cur.begin());
  }
  for (int i : toClose) if (effects[i].active) closeEffect(i);
  for (int i : toOpen) openEffect(i);
}

static std::u16string toU16(const std::string& s) {
  std::u16string o;
  for (size_t i = 0; i < s.size();) {
    unsigned char c = (unsigned char)s[i];
    uint32_t cp; int n;
    if (c < 0x80) { cp = c; n = 1; }
    else if ((c >> 5) == 6) { cp = c & 0x1F; n = 2; }
    else if ((c >> 4) == 14) { cp = c & 0x0F; n = 3; }
    else { cp = c & 0x07; n = 4; }
    for (int k = 1; k < n && i + k < s.size(); k++) cp = (cp << 6) | ((unsigned char)s[i + k] & 0x3F);
    i += n;
    if (cp >= 0x10000) { cp -= 0x10000; o += (char16_t)(0xD800 + (cp >> 10)); o += (char16_t)(0xDC00 + (cp & 0x3FF)); }
    else o += (char16_t)cp;
  }
  return o;
}

static std::string toU8(const std::u16string& s) {
  std::string o;
  for (size_t i = 0; i < s.size(); i++) {
    uint32_t cp = s[i];
    if (cp >= 0xD800 && cp < 0xDC00 && i + 1 < s.size()) { cp = 0x10000 + ((cp - 0xD800) << 10) + (s[i + 1] - 0xDC00); i++; }
    if (cp < 0x80) o += (char)cp;
    else if (cp < 0x800) { o += (char)(0xC0 | (cp >> 6)); o += (char)(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) { o += (char)(0xE0 | (cp >> 12)); o += (char)(0x80 | ((cp >> 6) & 0x3F)); o += (char)(0x80 | (cp & 0x3F)); }
    else { o += (char)(0xF0 | (cp >> 18)); o += (char)(0x80 | ((cp >> 12) & 0x3F)); o += (char)(0x80 | ((cp >> 6) & 0x3F)); o += (char)(0x80 | (cp & 0x3F)); }
  }
  return o;
}

std::string Game::scrambleQuestion(const std::string& q8) {
  // lettres échangées quand le roi est sourd
  static const std::u16string latin1 = u"auepmnhzk", latin2 = u"uiojjppxh";
  static const std::u16string japan1 = u"ラム了王ロンのシ大ドギし中立っべ士こ";
  static const std::u16string japan2 = u"ベロトェラレクブシて央い下れイり手わ";
  static const std::u16string russian1 = u"иокзлшгдт", russian2 = u"аунняжжьц";
  std::u16string q = toU16(q8);
  int len = (int)q.size();
  if (len >= 8 && (q.substr(0, 3) == u"<i>" || q.substr(len - 4, 4) == u"</i>")) return q8;
  const std::u16string& c1 = lang == "jp" ? japan1 : lang == "ru" ? russian1 : latin1;
  const std::u16string& c2 = lang == "jp" ? japan2 : lang == "ru" ? russian2 : latin2;
  for (size_t i = 0; i < c1.size(); i++) {
    if (globalRandom().range(0.0f, 1.0f) > 0.5f) continue;
    for (auto& ch : q) if (ch == c1[i]) ch = c2[i];
  }
  if (asiaLayout || lang == "ko") {
    const std::u16string keep = u"<i>/+";
    for (int t = 0; t < 7; t++) {
      int n = (int)q.size();
      if (n < 7) continue;
      int k = globalRandom().range(0, n - 1);
      if (keep.find(q[k]) == std::u16string::npos) q.erase(k, 1);
    }
  }
  return toU8(q);
}

void Game::doCurse() {
  if (effCurdec != 1) return;
  if (removeCurrentBearer(sceneText("devilcurse"))) {
    for (auto& sp : specials)
      if (sp.second == SE_devilcurse) {
        for (size_t i = 0; i < effects.size(); i++)
          if (effects[i].tag == sp.first) { closeEffect((int)i); break; }
        break;
      }
    emit(GameEvent::Sound, 43, -1);
  }
}

// ---------------------------------------------------------------- objectifs
void Game::updateActives() {
  objectivesActive.clear();
  for (size_t i = 0; i < objectives.size(); i++) {
    int s = objectives[i].state;
    if (s >= OS_active && s <= OS_hidden) objectivesActive.push_back((int)i);
  }
}

void Game::checkObjectives() {
  bool changed = false;
  for (int idx : objectivesActive) {
    Objective& o = objectives[idx];
    if (!testCond(o.conditions)) continue;
    for (auto& c : objectives) {
      if (c.pid != o.id) continue;
      if (o.state == OS_active || o.state == OS_waiting) { if (c.state == OS_hidden) c.state = OS_waiting; }
      else c.pid = o.pid;
    }
    if (o.state == OS_active) o.state = OS_assigned;
    else {
      o.state = OS_archived;
      o.pid = -1;
      unlockCards(o.conditions, false);
    }
    emit(GameEvent::Modal, 0, -1, o.name);
    if (!o.achievement.empty()) emit(GameEvent::Modal, 5, -1, o.achievement);
    achieves.push_back({o.name, AT_objective});
    changed = true;
  }
  if (changed) updateActives();
}

void Game::updateObjectives() {
  bool changed = false;
  for (auto& o : objectives)
    if (o.state == OS_waiting) { o.state = OS_active; unlockCards(o.conditions, false); changed = true; }
  for (auto& o : objectives)
    if (o.state == OS_assigned) o.state = OS_archived;
  if (changed) updateActives();
}

void Game::unlockCards(const std::vector<Condition>& conds, bool locked) {
  for (const Condition& c : conds) {
    if (((c.value == 1.0f && c.bearer == B_none) || (c.value == 0.0f && c.bearer != B_none)) && c.condition == C_equal)
      lockCards(c, locked);
    if ((c.value == -1.0f && c.condition == C_equal) || (c.value == 0.0f && c.bearer != B_none && c.condition == C_notequal))
      lockCardsOutcome(c, locked);
  }
}

void Game::lockCards(const Condition& cond, bool locked) {
  for (int pass = 0; pass < 2; pass++) {
    CardList& list = pass == 0 ? hiddenCards : cards;
    for (auto& c : list) {
      bool hit = false;
      if (cond.bearer != B_none) {
        for (auto& x : c->conditions)
          if (x.condition == C_notequal && x.value == 0.0f && x.bearer == cond.bearer) { hit = true; break; }
      } else if (cond.variable == V_chain) {
        hit = c->name == cond.custom_name;
      } else {
        for (auto& x : c->conditions)
          if (x.condition == C_equal && x.value == -1.0f && x.custom_name == cond.custom_name) { hit = true; break; }
      }
      if (hit) c->isLocked = locked;
    }
  }
}

void Game::lockCardsOutcome(const Condition& cond, bool locked) {
  for (int pass = 0; pass < 2; pass++) {
    CardList& list = pass == 0 ? hiddenCards : cards;
    for (auto& c : list) {
      bool hit = false;
      auto scan = [&](const std::vector<Outcome>& l) {
        for (auto& o : l) {
          if (cond.bearer != B_none) { if (o.variable == V_remove && o.bearer == cond.bearer) return true; }
          else if (o.value == -1.0f && o.custom_name == cond.custom_name) return true;
        }
        return false;
      };
      hit = scan(c->yes_outcomes) || scan(c->no_outcomes);
      if (hit) c->isLocked = locked;
    }
  }
}

}  // namespace reigns
