#include "core/save.h"
#include "core/threads.h"

#include <algorithm>
#include <condition_variable>
#include <mutex>
#include <pthread.h>
#include <cmath>
#include <cstdio>
#include <sstream>

#include "engine/json.h"

namespace reigns {

static std::string esc(const std::string& s) {
  std::string o = "\"";
  for (char c : s) {
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if (c == '\n') o += "\\n";
    else if (c == '\r') o += "\\r";
    else if (c == '\t') o += "\\t";
    else if ((unsigned char)c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); o += b; }
    else o += c;
  }
  return o + "\"";
}

// nombre au format « %.9g » (les entiers écrits directement, même texte), sans chaîne intermédiaire
struct Num { double v; };

static void appendInt(std::string& s, long long v) {
  char b[24];
  int n = 0;
  unsigned long long u = v < 0 ? 0ULL - (unsigned long long)v : (unsigned long long)v;
  do { b[n++] = (char)('0' + u % 10); u /= 10; } while (u);
  if (v < 0) s += '-';
  while (n) s += b[--n];
}

// Écriture directe dans une chaîne (ostringstream est lent sur Vita : sauvegarde à chaque carte)
struct Out {
  std::string s;
  Out& operator<<(Num n) {
    double v = n.v;
    if (v > -1e9 && v < 1e9 && v == (double)(long long)v && !(v == 0 && std::signbit(v))) appendInt(s, (long long)v);
    else { char b[32]; std::snprintf(b, sizeof b, "%.9g", v); s += b; }
    return *this;
  }
  Out& operator<<(const char* t) { s += t; return *this; }
  Out& operator<<(const std::string& t) { s += t; return *this; }
  Out& operator<<(char c) { s += c; return *this; }
  Out& operator<<(int v) { appendInt(s, v); return *this; }
  Out& operator<<(unsigned v) { s += std::to_string(v); return *this; }
  Out& operator<<(long v) { appendInt(s, v); return *this; }
  Out& operator<<(unsigned long v) { s += std::to_string(v); return *this; }
  Out& operator<<(long long v) { appendInt(s, v); return *this; }
  Out& operator<<(unsigned long long v) { s += std::to_string(v); return *this; }
  Out& operator<<(double v) { char b[32]; std::snprintf(b, sizeof b, "%g", v); s += b; return *this; }  // défaut d'ostream
  std::string str() { return std::move(s); }
};

std::string saveToString(Game& g) {
  Out o;
  o.s.reserve(48 * 1024);
  o << "{\"version\":1,";
  // cartes : tableau indexé par identifiant ; une carte absente (détruite) garde les
  // valeurs par défaut {nextturn 0, weight 0, isLocked faux, wasSeen faux}
  o << "\"cards\":[";
  int maxId = -1;
  for (CardList* l : {&g.cards, &g.hiddenCards})
    for (auto& c : *l) maxId = std::max(maxId, c->id);
  std::vector<const Card*> byId(maxId + 1, nullptr);
  for (CardList* l : {&g.cards, &g.hiddenCards})
    for (auto& c : *l) if (c->id >= 0) byId[c->id] = c.get();
  for (int id = 0; id <= maxId; id++) {
    const Card* c = byId[id];
    if (id) o << ",";
    if (c) o << "[" << c->nextturn << "," << Num{(double)(c->weight)} << "," << (c->isLocked ? 1 : 0) << "," << (c->wasSeen ? 1 : 0) << "]";
    else o << "[0,0,0,0]";
  }
  o << "],\"dataVar\":[";
  for (size_t i = 0; i < g.dataVar.size(); i++)
    o << (i ? "," : "") << "[" << g.dataVar[i].first << "," << Num{(double)(g.dataVar[i].second)} << "]";
  o << "],\"dataCustom\":[";
  for (size_t i = 0; i < g.dataCustom.size(); i++)
    o << (i ? "," : "") << "[" << esc(g.dataCustom[i].first) << "," << Num{(double)(g.dataCustom[i].second)} << "]";
  o << "],\"bearers\":[";
  for (size_t i = 0; i < g.bearers.size(); i++) {
    const BearerState& b = g.bearers[i];
    o << (i ? "," : "") << "[" << b.bearer << "," << Num{(double)(b.vote)} << "," << esc(b.name) << "," << (b.wasSeen ? 1 : 0)
      << "," << esc(b.overridesprite) << "]";
  }
  o << "],\"postpone\":[";
  for (size_t i = 0; i < g.postponeEvents.size(); i++) {
    const PostponeEvent& e = g.postponeEvents[i];
    o << (i ? "," : "") << "[" << Num{(double)(e.year)} << "," << esc(e.card) << "," << e.bear << "]";
  }
  o << "],\"title\":" << esc(g.title) << ",\"nickname\":" << esc(g.nickname) << ",\"nextCard\":" << esc(g.nextCard)
    << ",\"lastage\":" << g.lastage << ",\"turns\":" << g.turns << ",\"maxage\":" << g.maxage;
  // au relancement après une fin « final_ », la partie reprend
  // carte personnage à l'écran (reprise au même endroit)
  if (g.lastType == CT_character && g.cardType == CT_character && g.card && g.card->bearer != B_end && g.curBearer >= 0 &&
      g.curBearer < (int)g.bearers.size())
    o << ",\"curCard\":" << g.card->id << ",\"curBearer\":" << g.bearers[g.curBearer].bearer;
  o << ",\"startyear\":" << g.startyear << ",\"lang\":" << esc(g.lang);
  o << ",\"effects\":[";
  for (size_t i = 0; i < g.effects.size(); i++)
    o << (i ? "," : "") << "[" << esc(g.effects[i].tag) << "," << (g.effects[i].active ? 1 : 0) << ","
      << g.effects[i].lastyear << "]";
  o << "],\"kingmoves\":[";
  for (size_t i = 0; i < g.kingMoves.size(); i++) o << (i ? "," : "") << g.kingMoves[i];
  o << "],\"objectives\":[";
  for (size_t i = 0; i < g.objectives.size(); i++)
    o << (i ? "," : "") << "[" << g.objectives[i].id << "," << g.objectives[i].state << "," << g.objectives[i].pid << "]";
  o << "],\"reigns\":[";
  for (size_t i = 0; i < g.reigns.size(); i++) {
    const Reign& r = g.reigns[i];
    o << (i ? "," : "") << "[" << esc(r.name) << "," << esc(r.nick) << "," << esc(r.nickId) << "," << esc(r.endCard)
      << "," << (r.isDead ? 1 : 0) << "," << r.start << "," << r.end << "]";
  }
  o << "],\"seenBearers\":[";
  for (size_t i = 0; i < g.seenBearers.size(); i++) o << (i ? "," : "") << g.seenBearers[i];
  o << "],\"seenEnds\":[";
  for (size_t i = 0; i < g.seenEnds.size(); i++) o << (i ? "," : "") << esc(g.seenEnds[i]);
  o << "],\"prefs\":{";
  bool first = true;
  for (auto& kv : g.prefs) {
    o << (first ? "" : ",") << esc(kv.first) << ":" << esc(kv.second);
    first = false;
  }
  o << "}}";
  return o.str();
}

bool loadFromString(Game& g, const std::string& text) {
  Json j;
  try { j = Json::parse(text); } catch (...) { return false; }
  if (j["version"].i() != 1) return false;
  // chaque carte reprend saves[id] si id < longueur
  const Json& cs = j["cards"];
  for (CardList* l : {&g.cards, &g.hiddenCards})
    for (auto& c : *l) {
      if (c->id < 0 || c->id >= (int)cs.size()) continue;
      const Json& s = cs[(size_t)c->id];
      c->nextturn = s[0].i();
      c->weight = s[1].f();
      c->isLocked = s[2].flag();
      c->wasSeen = s[3].flag();
    }
  g.dataVar.clear();
  for (size_t k = 0; k < j["dataVar"].size(); k++) g.dataVar.push_back({j["dataVar"][k][0].i(), j["dataVar"][k][1].f()});
  g.dataCustom.clear();
  g.incrCustom.clear();
  for (size_t k = 0; k < j["dataCustom"].size(); k++) {
    const std::string& n = j["dataCustom"][k][0].str();
    g.dataCustom.push_back({n, j["dataCustom"][k][1].f()});
    if (netLength(n) >= 4 && substr(n, 0, 4) == "inc_") g.incrCustom.push_back(n);
  }
  g.bearers.clear();
  g.humans.clear();
  for (size_t k = 0; k < j["bearers"].size(); k++) {
    const Json& b = j["bearers"][k];
    BearerState s;
    s.bearer = b[0].i();
    s.vote = b[1].f();
    s.name = b[2].str();
    s.wasSeen = b[3].flag();
    s.overridesprite = b[4].str();
    s.hasVote = std::find(g.susceptible.begin(), g.susceptible.end(), s.bearer) != g.susceptible.end();
    if (std::find(g.pets.begin(), g.pets.end(), s.bearer) == g.pets.end()) g.humans.push_back(s.bearer);
    g.bearers.push_back(s);
  }
  g.postponeEvents.clear();
  for (size_t k = 0; k < j["postpone"].size(); k++) {
    const Json& e = j["postpone"][k];
    g.postponeEvents.push_back(PostponeEvent{e[0].f(), e[1].str(), e[2].i()});
  }
  g.title = j["title"].str();
  g.nickname = j["nickname"].str();
  g.nextCard = j["nextCard"].str();
  g.forcenext = !g.nextCard.empty();  // carte suivante forcée
  g.resumeCard = j.has("curCard") ? j["curCard"].i() : -1;
  g.resumeBearer = j.has("curBearer") ? j["curBearer"].i() : -1;
  g.lastage = j["lastage"].i();
  g.turns = j["turns"].i();
  g.maxage = j["maxage"].i();
  g.startyear = j["startyear"].i(g.startyear);
  for (size_t k = 0; k < j["effects"].size(); k++) {
    const Json& e = j["effects"][k];
    for (auto& ef : g.effects)
      if (ef.tag == e[0].str()) { ef.active = false; ef.lastyear = e[2].i(); }
  }
  g.kingMoves.clear();
  for (size_t k = 0; k < j["kingmoves"].size(); k++) g.kingMoves.push_back(j["kingmoves"][k].i());
  for (size_t k = 0; k < j["objectives"].size(); k++) {
    const Json& o = j["objectives"][k];
    for (auto& ob : g.objectives)
      if (ob.id == o[0].i()) { ob.state = o[1].i(); ob.pid = o[2].i(); }
  }
  g.updateActives();
  g.reigns.clear();
  for (size_t k = 0; k < j["reigns"].size(); k++) {
    const Json& r = j["reigns"][k];
    Reign x;
    x.name = r[0].str(); x.nick = r[1].str(); x.nickId = r[2].str(); x.endCard = r[3].str();
    x.isDead = r[4].flag(); x.start = r[5].i(); x.end = r[6].i();
    g.reigns.push_back(x);
  }
  g.seenBearers.clear();
  for (size_t k = 0; k < j["seenBearers"].size(); k++) g.seenBearers.push_back(j["seenBearers"][k].i());
  g.seenEnds.clear();
  for (size_t k = 0; k < j["seenEnds"].size(); k++) g.seenEnds.push_back(j["seenEnds"][k].str());
  g.prefs.clear();
  for (auto& kv : j["prefs"].o) g.prefs[kv.first] = kv.second.str();
  // les effets actifs sont rouverts au premier tour (variables restaurées)
  return true;
}

std::string prefsOnlyToString(const Game& g) {
  std::string o = "{\"prefs\":{";
  bool first = true;
  for (auto& kv : g.prefs) {
    o += (first ? "" : ",") + esc(kv.first) + ":" + esc(kv.second);
    first = false;
  }
  return o + "}}";
}

void loadPrefsFromString(Game& g, const std::string& text) {
  Json j;
  try { j = Json::parse(text); } catch (...) { return; }
  g.prefs.clear();
  for (auto& kv : j["prefs"].o) g.prefs[kv.first] = kv.second.str();
}

bool writeFileAtomic(const std::string& path, const std::string& data) {
  std::string tmp = path + ".tmp";
  FILE* f = std::fopen(tmp.c_str(), "wb");
  if (!f) return false;
  bool ok = std::fwrite(data.data(), 1, data.size(), f) == data.size();
  ok = (std::fflush(f) == 0) && ok;
  std::fclose(f);
  if (!ok) { std::remove(tmp.c_str()); return false; }
  std::remove(path.c_str());  // rename n'écrase pas toujours (newlib Vita)
  return std::rename(tmp.c_str(), path.c_str()) == 0;
}

namespace {
struct AsyncWriter {
  std::mutex m;
  std::condition_variable cv;
  std::string path, data;
  bool pending = false, busy = false;
  pthread_t th{};
  bool started = false;
  static void* entry(void* self) { workerThreadSetup(2); static_cast<AsyncWriter*>(self)->run(); return nullptr; }
  void run() {
    std::unique_lock<std::mutex> lk(m);
    for (;;) {
      cv.wait(lk, [&] { return pending; });
      std::string p = std::move(path), d = std::move(data);
      pending = false;
      busy = true;
      lk.unlock();
      writeFileAtomic(p, d);
      lk.lock();
      busy = false;
      cv.notify_all();
    }
  }
};
AsyncWriter& writer() {
  static AsyncWriter* w = new AsyncWriter;  // jamais détruit : le fil vit jusqu'à la fin du processus
  return *w;
}
}  // namespace

void writeFileAtomicAsync(const std::string& path, std::string data) {
  AsyncWriter& w = writer();
  std::lock_guard<std::mutex> lk(w.m);
  if (!w.started) {
    // pthread et pile explicite
    pthread_attr_t at;
    pthread_attr_init(&at);
    pthread_attr_setstacksize(&at, 256 * 1024);
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    w.started = pthread_create(&w.th, &at, &AsyncWriter::entry, &w) == 0;
    pthread_attr_destroy(&at);
    if (!w.started) { writeFileAtomic(path, data); return; }  // pas de fil : écriture directe
  }
  w.path = path;
  w.data = std::move(data);
  w.pending = true;
  w.cv.notify_all();
}

void waitAsyncWrites() {
  AsyncWriter& w = writer();
  std::unique_lock<std::mutex> lk(w.m);
  w.cv.wait(lk, [&] { return !w.pending && !w.busy; });
}

}  // namespace reigns
