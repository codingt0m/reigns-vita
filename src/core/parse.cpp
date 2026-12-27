// Lecture des tables du jeu : cartes, conditions, conséquences, effets, objectifs, textes.
#include <stdexcept>

#include "core/french.h"
#include "core/game.h"

namespace reigns {

const std::vector<std::string>& variableNames() {
  static const std::vector<std::string> v = {"custom", "spiritual", "military", "treasure", "demography", "age",
                                             "overall", "year", "chain", "add", "remove", "end", "destroy", "dynasty"};
  return v;
}

const std::vector<std::string>& bearerNames() {
  static const std::vector<std::string> v = {
      "none", "end", "anyone", "priest", "diplomat", "spy", "prince", "queen", "nobleman", "farmer", "bird", "doctor",
      "duke", "general", "merchant", "soldier", "jester", "monk", "witch", "foreign_princess", "lady", "courtesan",
      "viking", "dog", "black_bird", "dragon", "ghost", "dungeon", "nun", "executioner", "explorator", "prophet",
      "parker", "werewolf", "homunculus", "minstrel", "painter", "rival", "skeleton", "fortune_teller", "lover",
      "barbare", "cat", "alien", "forest", "animator"};
  return v;
}

std::string bearerName(int b) {
  const auto& n = bearerNames();
  return (b >= 0 && b < (int)n.size()) ? n[b] : intToString(b);
}

const std::vector<std::string>& specialNames() {
  static const std::vector<std::string> v = {"lover", "deaf", "drunk", "stone", "devilvisit", "devilcurse",
                                             "nochurch", "dungeon", "crusade", "colonies", "clarity"};
  return v;
}

std::vector<std::string> Game::tableLines(const std::string& name) {
  std::string table = load_(name);
  if (lang == "fr")
    for (const FrenchTableFix& f : kFrenchTables)
      if (name == f.table) table = replaceAll(table, f.from, f.to);
  return split(table, '\n');
}

std::string Game::treatCardText(const std::string& s) const {
  std::string r = replaceAll(s, "<*", "<color=#e2081e>");
  r = replaceAll(r, "*>", "</color>");
  if (asiaLayout) r = replaceAll(r, "+", "\n");
  return r;
}

int Game::extractBearer(const std::string& prefix, const std::string& s) {
  if (!contains(s, prefix)) return B_none;
  int b;
  try {
    if (enumParse(bearerNames(), substr(s, netLength(prefix)), b)) return b;
  } catch (const std::out_of_range&) {
  }
  return B_none;
}

Condition Game::parseCondition(const std::string& s, bool orl) {
  Condition c;
  c.orlimit = orl;
  c.bearer = extractBearer("has_", s);
  if (c.bearer != B_none) { c.condition = C_equal; return c; }
  c.bearer = extractBearer("!has_", s);
  if (c.bearer != B_none) { c.condition = C_notequal; return c; }
  if (startsWith(s, ">")) {
    c.condition = C_equal; c.value = 1.0f; c.variable = V_chain; c.custom_name = substr(s, 1);
    return c;
  }
  std::vector<std::string> parts;
  float offset = 0;
  char sep = 0;
  if (contains(s, "<")) { sep = '<'; c.condition = C_below; offset = -1; }
  else if (contains(s, ">")) { sep = '>'; c.condition = C_above; offset = 1; }
  else if (contains(s, "%")) { sep = '%'; c.condition = C_round; offset = 0; }
  else if (contains(s, "=")) { sep = '='; c.condition = C_equal; offset = 0; }
  if (sep) {
    parts = split(s, sep);
  } else if (contains(s, "!")) {
    c.condition = C_equal;
    bool nb = substr(s, 1, 3) == "nb_";
    parts = {substr(s, 1), nb ? "0" : "-1"};
    offset = 0;
  } else {
    bool nb = substr(s, 1, 3) == "nb_";  // index 1, comme dans le jeu mobile
    if (nb) { c.condition = C_above; parts = {substr(s, 1), "0"}; offset = 1; }
    else { c.condition = C_equal; parts = {s, "1"}; offset = 0; }
  }
  if (parts.size() == 2) tryParseFloat(parts[1], c.value);
  c.value = offset + c.value;
  c.bearer = extractBearer("no_", parts[0]);
  if (c.bearer != B_none) {
    c.value = -c.value;
    if (c.condition == C_below) c.condition = C_above;
    else if (c.condition == C_above) c.condition = C_below;
    return c;
  }
  c.bearer = extractBearer("yes_", parts[0]);
  if (c.bearer != B_none) return c;
  int v;
  if (enumParse(variableNames(), parts[0], v)) {
    c.variable = v;
    addKnownVariable(v);
  } else {
    c.variable = V_custom;
    c.custom_name = parts[0];
    addCustomVariable(c.custom_name);
  }
  return c;
}

std::vector<Condition> Game::treatCondition(const std::string& s) {
  std::vector<Condition> out;
  auto groups = splitRemoveEmpty(s, " or ");
  bool orl = groups.size() != 1;
  for (const auto& g : groups) {
    for (const auto& part : splitRemoveEmpty(g, " and ")) {
      out.push_back(parseCondition(part, orl));
      orl = false;
    }
    orl = true;
  }
  return out;
}

Outcome Game::outcomeVarVal(const std::string& var, const std::string& val) {
  Outcome o;
  int v;
  if (enumParse(variableNames(), var, v)) {
    o.variable = v;
    addKnownVariable(v);
  } else {
    o.variable = V_custom;
    o.custom_name = var;
    addCustomVariable(var);
  }
  if (tryParseFloat(val, o.value)) return o;
  if (val == "lock") { o.display = D_locked; o.value = 1.0f; return o; }
  if (contains(val, "?")) {
    // String.Split(string[] {"?"}, RemoveEmptyEntries) : "5?" -> ["5"]
    auto parts = splitRemoveEmpty(val, "?");
    float fa = 0, fb = 0;
    if (parts.empty()) parts.push_back("");  // "?" seul
    tryParseFloat(parts[0], fa);
    int a = floatToInt(fa);
    int b = a;
    int r;
    if (parts.size() >= 2) {
      tryParseFloat(parts[1], fb);
      b = floatToInt(fb);
      r = a > b ? globalRandom().range(b, a) : globalRandom().range(a, b);
    } else {
      r = a;
    }
    o.value = (float)r;
    o.display = D_hidden;
    return o;
  }
  float f = 0;
  tryParseFloat(split(val, '*')[0], f);
  o.value = f;
  o.display = D_moving;
  return o;
}

// Conséquence écrite dans une colonne « custom ».
Outcome Game::outcomeCustom(const std::string& spec, bool orl) {
  Outcome o;
  o.orlimit = orl;
  std::string s = spec;
  std::string valStr;
  if (substr(s, 0, 1) == ">") {
    int count = -1;
    while (contains(s, ">")) {
      s = substr(s, 1, netLength(s) - 1);
      count++;
    }
    o.value = (float)count;
    o.custom_name = s;
    if (s.empty()) o.custom_name = readerNextname;  // « > » seul : carte suivante du fichier
    o.variable = V_chain;
    return o;
  }
  auto trailing = [&](const std::string& ch, int sign) {
    // boucle do-while sur les caractères de fin
    int len = netLength(s);
    if (len - 4 < 2) return;  // valStr reste "", nom inchangé
    int k = 0;
    while (true) {
      if (substr(s, len - 1 - k, 1) != ch) {
        valStr = intToString(sign * k);
        s = substr(s, 0, len - k);
        return;
      }
      int prev = k++;
      if (!(prev + 2 < len - 4)) return;  // aucun autre caractère trouvé : valStr "", nom inchangé
    }
  };
  if (contains(s, "+")) {
    trailing("+", 1);
  } else if (contains(s, "-")) {
    trailing("-", -1);
  } else if (substr(s, 0, 1) == "!") {
    valStr = substr(s, 1, 3) == "nb_" ? "0" : "-1";
    s = substr(s, 1);
  } else if (netLength(s) >= 4 && substr(s, 0, 4) == "add_") {
    int b;
    if (enumParse(bearerNames(), substr(s, 4), b)) { o.variable = V_add; o.bearer = b; }
    return o;
  } else if (netLength(s) >= 4 && substr(s, 0, 4) == "del_") {
    int b = 0;
    enumParse(bearerNames(), substr(s, 4), b);
    o.variable = V_remove; o.bearer = b;
    return o;
  } else if (s == "destroy") {
    o.variable = V_destroy;
    return o;
  } else {
    valStr = "1";
  }
  int v;
  if (enumParse(variableNames(), s, v)) {
    o.variable = v;
    addKnownVariable(v);
  } else {
    o.variable = V_custom;
    o.custom_name = s;
    addCustomVariable(s);
  }
  tryParseFloat(valStr, o.value);
  return o;
}

std::vector<Outcome> Game::treatOutcome(const std::string& s) {
  std::vector<Outcome> out;
  bool orl = false;
  for (const auto& g : splitRemoveEmpty(s, " or ")) {
    for (const auto& part : splitRemoveEmpty(g, " and ")) {
      out.push_back(outcomeCustom(part, orl));
      orl = false;
    }
    orl = true;
  }
  return out;
}

// Correctifs des défauts de cards_i18n (présents dans le jeu mobile).
// Indices des textes : 0 question, 1 override_yes, 2 override_no, 3 answer_yes, 4 answer_no.
static void fixCardTranslations(const std::string& lang, std::map<std::string, std::vector<std::string>>& dict) {
  auto set = [&](int id, int k, const std::string& text) {
    auto it = dict.find(intToString(id));
    if (it != dict.end()) it->second[k] = text;
  };
  auto no = [&](int id) {
    auto it = dict.find(intToString(id));
    return it != dict.end() ? it->second[2] : std::string();
  };
  // override_no : de 888 à 1077, chaque ligne porte la traduction de la carte suivante.
  // 889 vide signe le défaut : une table corrigée n'est pas redécalée.
  if (no(889).empty() && !no(888).empty()) {
    std::string no888 = no(914);  // celle de 888 est perdue ; 915 a la même réponse
    for (int id = 1077; id >= 889; id--) set(id, 2, no(id - 1));
    set(888, 2, no888);
  }
  if (lang == "fr") {
    set(180, 1, "Oui, je le peux");
    set(180, 2, "Non, je ne peux pas");
    set(492, 2, "Non, relâchez-le");
    set(576, 1, "Peut-être ?");
    set(576, 3, "");  // réaction absente de l'anglais
    set(637, 1, "<i>Boire</i>");
    set(759, 2, "Je ne sens rien");
    // 155 : la question proposait un choix auquel « Oui » ne répond pas ; seule la première phrase est gardée
    auto dice = dict.find("155");
    if (dice != dict.end()) {
      std::string& q = dice->second[0];
      size_t end = q.find('!');
      if (end != std::string::npos) q = q.substr(0, end + 1) + " Ce lancer vous convient ?";
    }
    set(370, 2, "Peu m'importe");
    set(571, 1, "Une silhouette encapuchonnée ?");
    set(627, 0, "<i>Une porte se dessine peut-être sur votre droite.</i>");
    set(807, 1, "<i>Rire</i>");
    for (const FrenchCardFix& f : kFrenchCards) {
      auto it = dict.find(intToString(f.card));
      if (it != dict.end()) it->second[f.text] = replaceAll(it->second[f.text], f.from, f.to);
    }
  }
}

std::map<std::string, std::vector<std::string>> Game::cardLanguageStrings() {
  std::map<std::string, std::vector<std::string>> dict;
  if (lang == "en") return dict;
  auto lines = tableLines("cards_i18n");
  auto head = split(lines[0], ';');
  for (size_t i = 1; i < lines.size(); i++) {
    auto row = split(lines[i], ';');
    std::vector<std::string> t(5);
    std::string id;
    for (size_t k = 0; k < head.size() && k < row.size(); k++) {
      const std::string& h = head[k];
      if (h == "id") id = row[k];
      else if (h == lang + "_question") t[0] = row[k];
      else if (h == lang + "_override_yes") t[1] = row[k];
      else if (h == lang + "_override_no") t[2] = row[k];
      else if (h == lang + "_answer_yes") t[3] = row[k];
      else if (h == lang + "_answer_no") t[4] = row[k];
    }
    dict[id] = t;
  }
  fixCardTranslations(lang, dict);
  return dict;
}

Card Game::parseCard(const std::vector<std::string>& row, const std::vector<std::string>& cols,
                     const std::map<std::string, std::vector<std::string>>& i18n) {
  Card c;
  const std::vector<std::string>* trans = nullptr;
  for (size_t j = 0; j < cols.size(); j++) {
    std::string col = cols[j];
    std::string val = row.at(j);
    bool isYes = false;
    if (netLength(col) >= 4) {
      if (substr(col, 0, 4) == "yes_") { col = substr(col, 4); isYes = true; }
      else if (substr(col, 0, 3) == "no_") { col = substr(col, 3); }
    }
    auto tr = [&](int k) { return trans ? (*trans)[k] : val; };
    if (col == "override_no") c.override_no = treatCardText(tr(2));
    else if (col == "weight") {
      if (val == "max") c.weight = -1.0f;
      else tryParseFloat(val, c.weight);
    } else if (col == "lockturn") {
      if (val == "del") c.lockturn = -1;
      else if (val == "reign") c.lockturn = -10;
      else tryParseInt(val, c.lockturn);
      c.nextturn = 0;
    } else if (col == "answer_yes") c.answer_yes = treatCardText(tr(3));
    else if (col == "bearer") {
      std::string b = val;
      if (contains(b, ">")) {
        auto p = split(b, '>');
        b = p[0];
        c.bearerVariation = p.size() > 1 ? p[1] : "";
      }
      int bv = 0;
      if (!enumParse(bearerNames(), b, bv)) throw std::runtime_error("Enum.Parse(Bearers) " + b);
      c.bearer = bv;
      if (bv == B_end) addEndCard(c.bearerVariation);
    } else if (col == "custom") {
      auto list = treatOutcome(val);
      auto& dst = isYes ? c.yes_outcomes : c.no_outcomes;
      dst.insert(dst.end(), list.begin(), list.end());
    } else if (col == "override_yes") c.override_yes = treatCardText(tr(1));
    else if (col == "id") {
      if (!i18n.empty()) {
        auto it = i18n.find(val);
        if (it != i18n.end()) trans = &it->second;
      }
      tryParseInt(val, c.id);
    } else if (col == "question") c.question = treatCardText(tr(0));
    else if (col == "conditions") c.conditions = treatCondition(val);
    else if (col == "thematic") {
    } else if (col == "card") {
      std::string n = val;
      if (n == "_") n = "_" + intToString(c.id);
      if (n.empty()) n = intToString(c.id);
      c.name = n;
    } else if (col == "answer_no") c.answer_no = treatCardText(tr(4));
    else if (!val.empty() && !col.empty() && !contains(col, "vide")) {
      (isYes ? c.yes_outcomes : c.no_outcomes).push_back(outcomeVarVal(col, val));
    }
  }
  return c;
}

CardList Game::readCards(bool hidden) {
  auto i18n = cardLanguageStrings();
  CardList out;
  auto lines = tableLines("cards");
  auto cols = split(lines[0], ';');
  auto cur = split(lines[1], ';');
  int len = (int)lines.size();
  for (int i = 2; i <= len; i++) {
    bool isHidden = netLength(cur[1]) >= 1 && substr(cur[1], 0, 1) == "_";
    std::vector<std::string> nxt;
    std::string nextname;
    if (i - 1 < len - 1) {
      nxt = split(lines[i], ';');
      // le nom calculé est réécrit dans la ligne suivante avant sa lecture : « _ » -> « _<id> »
      if (nxt[1].empty()) nxt[1] = nxt[2];
      else if (nxt[1] == "_") nxt[1] = "_" + nxt[2];
      nextname = nxt[1];
    }
    readerNextname = nextname;
    if (isHidden == hidden) out.push_back(std::make_shared<Card>(parseCard(cur, cols, i18n)));
    if (!nxt.empty()) cur = nxt;
  }
  readerNextname = "";
  return out;
}

std::vector<Effect> Game::readEffects() {
  std::vector<Effect> out;
  auto lines = tableLines("effects");
  auto cols = split(lines[0], ';');
  for (size_t i = 1; i < lines.size(); i++) {
    auto row = split(lines[i], ';');
    Effect e;
    for (size_t k = 0; k < row.size() && k < cols.size(); k++) {
      const std::string& col = cols[k];
      const std::string& val = row[k];
      if (col == "tag") e.tag = val;
      else if (col == "length") { tryParseInt(val, e.length); if (e.length <= 0) e.length = 1000; }
      else if (col == "title" || col == "description") {
      } else if (col == "custom") {
        if (!val.empty()) { auto l = treatOutcome(val); e.outcomes.insert(e.outcomes.end(), l.begin(), l.end()); }
      } else if (!col.empty() && !val.empty()) {
        e.outcomes.push_back(outcomeVarVal(col, val));
      }
    }
    out.push_back(e);
  }
  return out;
}

std::vector<Objective> Game::readObjectives(bool nostatechange) {
  std::vector<Objective> objs;
  std::map<std::string, std::vector<std::string>> i18n;
  if (lang != "en") {
    auto il = tableLines("objectives_i18n");
    auto ih = split(il[0], ';');
    for (size_t i = 1; i < il.size(); i++) {
      auto r = split(il[i], ';');
      std::vector<std::string> t(3);
      for (size_t k = 0; k < ih.size() && k < r.size(); k++) {
        if (startsWith(ih[k], lang + "_title")) t[0] = r[k];
        else if (startsWith(ih[k], lang + "_description")) t[1] = r[k];
        else if (startsWith(ih[k], lang + "_achievement")) t[2] = r[k];
      }
      if (!r.empty()) i18n[r[0]] = t;
    }
  }
  auto lines = tableLines("objectives");
  auto cols = splitRemoveEmpty(lines[0], ";");
  for (size_t i = 1; i < lines.size(); i++) {
    auto row = split(lines[i], ';');
    Objective o;
    o.id = (int)i;
    o.state = OS_hidden;
    const std::vector<std::string>* trans = nullptr;
    for (size_t k = 0; k < cols.size(); k++) {
      const std::string& col = cols[k];
      const std::string& val = row.at(k);
      if (col == "name") {
        o.name = val;
        auto it = i18n.find(val);
        if (!i18n.empty() && it != i18n.end()) trans = &it->second;
      } else if (col == "title") o.title = trans ? (*trans)[0] : val;
      else if (col == "description") o.description = trans ? (*trans)[1] : val;
      else if (col == "achievement") o.achievement = trans ? (*trans)[2] : val;
      else if (col == "parent") {
        if (val.empty()) o.pid = o.id - 1;
        else {
          for (auto& p : objs) if (p.name == val) { o.pid = p.id; break; }
        }
      } else if (col == "conditions") o.conditions = treatCondition(val);
    }
    if (o.id == 1) o.state = OS_active;
    else {
      o.state = OS_hidden;
      if (!nostatechange) unlockCards(o.conditions, true);
    }
    objs.push_back(o);
  }
  return objs;
}

void Game::parseOtherTexts() {
  otherTexts.clear();
  auto lines = tableLines("all_i18n");
  auto head = split(lines[0], ';');
  int col = 1;
  for (size_t k = 0; k < head.size(); k++) if (contains(head[k], lang)) col = (int)k;
  std::string key;
  std::vector<std::string> list;
  for (size_t i = 1; i < lines.size(); i++) {
    auto row = split(lines[i], ';');
    if (!row[0].empty()) {
      if (!key.empty()) otherTexts.emplace(key, list);
      key = row[0];
      list.clear();
    }
    int c = col;
    if ((int)row.size() > c && row[c].empty() && lang != "en") c = 1;
    const std::string& cell = row.at(c);
    auto parts = split(cell, '|');
    if (parts.size() >= 2) for (auto& p : parts) list.push_back(p);
    else list.push_back(cell);
  }
  // la dernière entrée n'est jamais ajoutée (comme dans le jeu mobile)
}

}  // namespace reigns
