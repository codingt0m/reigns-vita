#include "core/achievements.h"

#include <algorithm>
#include <set>
#include <string>

namespace reigns {

std::vector<int> earnedTrophies(const Game& g) {
  std::vector<int> out;
  auto add = [&](int id, bool ok) { if (ok) out.push_back(id); };

  int total = 0, seen = 0;
  bool pacifist = false;
  std::set<std::string> deaths;  // illustrations de mort déjà vécues
  for (const CardList* l : {&g.cards, &g.hiddenCards})
    for (auto& c : *l) {
      total++;
      if (!c->wasSeen) continue;
      seen++;
      if (c->bearer == B_end) deaths.insert(c->bearerVariation);
      if (c->name == "_truepacifist") pacifist = true;
    }

  int dead = 0, shortest = 1 << 30, longest = -1, lastYear = 0;
  std::set<std::string> endings;
  for (const Reign& r : g.reigns) {
    lastYear = std::max(lastYear, r.end);
    if (!r.isDead) continue;
    dead++;
    shortest = std::min(shortest, r.end - r.start);
    longest = std::max(longest, r.end - r.start);
    endings.insert(r.endCard);
    deaths.insert(r.endCard);
  }
  for (auto& d : g.dataVar)
    if (d.first == V_year) lastYear = std::max(lastYear, floatToInt(d.second));

  add(TR_allcards, total > 20 && seen > total - 20);
  // « Galerie des portraits » complète, au sens du menu.
  // Le jeu mobile compte aussi des personnages que ce menu n'annonce pas.
  add(TR_allcharacters, (int)g.seenBearers.size() >= (int)g.defaultBearers.size() + 20);
  // Toutes les morts différentes (le jeu mobile n'attribue jamais ce succès).
  add(TR_alldeaths, !g.endCards.empty() && std::all_of(g.endCards.begin(), g.endCards.end(),
                                                       [&](const std::string& s) { return deaths.count(s) > 0; }));
  add(TR_below3y, dead > 0 && shortest <= 2);  // âge ≤ 2
  add(TR_millenium, lastYear >= 2000);         // année 2000
  auto sk = g.prefs.find(kPrefSkeletonAchieve);
  add(TR_over5skeletonkill, sk != g.prefs.end() && sk->second == "1");
  add(TR_over50y, longest >= 51);
  add(TR_over100y, longest >= 101);
  add(TR_over100deaths, dead >= 100);  // 100 règnes
  add(TR_truepacifist, pacifist);
  add(TR_final_loop, endings.count("final_loop") > 0);
  add(TR_final_hell, endings.count("final_hell") > 0);
  add(TR_final_free, endings.count("final_free") > 0);
  for (const Objective& o : g.objectives)  // rempli : assigned (ce règne) ou archived
    if (o.id >= 1 && o.id <= kObjectiveCount) add(TR_objectives + o.id, o.state <= OS_assigned);
  return out;
}

}  // namespace reigns
