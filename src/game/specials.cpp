// Scripts attachés à certaines cartes de personnage : chacun suit les choix et la fin de tour de sa carte.
// bruits de pas, clé, torche, coffre, poison… selon la carte et le choix ;
// son à l'ouverture du bocal (une seule fois par chargement de la scène) ;
// chant et hymnes, musique du jeu atténuée pendant le chant ;
// jeu de dés du nain rouge (son des dés, faces tirées selon le gain en trésor).
#include <cstring>

#include "core/net.h"
#include "game/pres.h"

namespace reigns {

namespace {
// UnityEngine.Random.Range
float randF(float a, float b) { return globalRandom().range(a, b); }
int randI(int a, int b) { return globalRandom().range(a, b); }
}  // namespace

void Pres::specialsInit() {
  for (auto& kv : characterCards) {
    PCard* c = kv.second.get();
    if (!c || !c->root) continue;
    PSpecial s;
    s.card = c;
    s.dungeon = c->root->comp("DungeonAct") != nullptr;
    s.homunculus = c->root->comp("HomonculusAct") != nullptr;
    s.singing = c->root->comp("SingingAct") != nullptr;
    if (Component* rd = c->root->comp("RedDwarfAct")) {
      const Json& j = *rd->data;
      s.redDwarf = true;
      s.dice1 = ui.comp<SvgImage>(j["dice1"].str());
      s.dice2 = ui.comp<SvgImage>(j["dice2"].str());
      for (size_t k = 0; k < j["dice"].size(); k++) s.dice.push_back(ui.assets->svg(j["dice"][k].str()));
    }
    if (s.dungeon || s.homunculus || s.singing || s.redDwarf) specials.push_back(s);
  }
}

// ---------------------------------------------------------------- mise en place
void Pres::specialsOnInit(PCard* c) {
  for (PSpecial& s : specials) {
    if (s.card != c) continue;
    // sur le fou : les dés, puis le chant
    if (s.redDwarf) {
      if (s.dice1) s.dice1->vg = nullptr;
      if (s.dice2) s.dice2->vg = nullptr;
      if (game.card && contains(game.card->name, "reddwarf_fall")) {
        s.isRolling = true;
        if (playSoundEx) playSoundEx(0x1f, true, false, 2.5f, 1.0f);
      } else if (s.isRolling) {
        if (stopSoundEx) stopSoundEx(0x1f, false, 2.5f);
        s.isRolling = false;
        // valeur de l'effet « oui » sur le trésor
        float v = 0;
        if (game.card)
          for (auto& o : game.card->yes_outcomes)
            if (o.variable == V_treasure) { v = o.value; break; }
        selectDice(s, v > 0.0f);
      }
    }
    if (s.singing && !s.isSinging && game.card) {
      const std::string& n = game.card->name;
      int typ = -1;
      if (contains(n, "_song")) typ = 0x11;
      else if (n == "_hymn_spiritual") typ = 0x23;
      else if (n == "_hymn_military") typ = 0x22;
      else if (n == "_hymn_demography") typ = 0x11;
      else if (n == "_hymn_opus") typ = 0x21;
      if (typ >= 0) {
        s.songTyp = typ;
        if (playSoundEx) playSoundEx(typ, false, true, 2.5f, 1.0f);
        s.isSinging = true;
      }
    }
    // on arrive au donjon en fuyant le squelette
    if (s.dungeon && game.prevLastBearer == B_skeleton && playSound) playSound(0x34, -1);
  }
}

// ---------------------------------------------------------------- choix du joueur
void Pres::specialsOnDecision(PCard* c, int dec) {
  for (PSpecial& s : specials) {
    if (s.card != c) continue;
    if (s.redDwarf && s.isRolling) {
      if (stopSoundEx) { stopSoundEx(0x1f, false, 2.5f); stopSoundEx(0x20, false, 2.5f); }
      if (game.cardType == CT_intercale && playSound) playSound(0x20, -1);
    }
    if (s.homunculus && game.card && game.card->name == "_openhomunculus") {
      s.homunculus = false;
      if (playSound) playSound(0x2e, -1);
    }
    if (s.dungeon) dungeonSpecial(s, dec);
  }
}

void Pres::dungeonSpecial(PSpecial& s, int dec) {
  if (!game.card) return;
  const std::string& v = game.card->bearerVariation;
  int snd = -1;
  bool step = false;
  if (dec == -1) {
    if (v == "arsenic_secret") snd = 0x17;
    else step = v != "trap";
  } else if (dec == 1) {
    if (v == "key") snd = 0x15;
    else if (v == "torch") snd = 0x16;
    else if (v == "excalibur") snd = 0x14;
    else if (v == "treasure_chest") snd = 0x1a;
    else if (v == "close_exit") snd = 0x19;
    else if (v == "poison") snd = 0x2f;
    else if (v == "secret_wall" || v == "secret_gold") snd = 0x17;
    else step = v != "trap";
  }
  if (snd >= 0) { if (playSound) playSound(snd, -1); return; }
  if (!step) return;
  // StopCoroutine ; StartCoroutine
  sched.stop(s.stepCo);
  s.stepCo = sched.start(s.card, fnco([this](FnCo& k, float) {
    auto inDungeon = [this] { return !game.card || game.card->bearer == B_dungeon; };
    switch (k.state) {
      case 0: k.state = 1; return yieldSec(k, randF(0.15f, 0.25f));
      case 1:
        if (!inDungeon()) return false;
        if (playSoundEx) playSoundEx(0x2c, false, false, 2.5f, randF(0.5f, 1.0f));
        k.state = 2;
        return yieldSec(k, randF(0.35f, 0.45f));
      default:
        if (inDungeon() && playSoundEx) playSoundEx(0x2c, false, false, 2.5f, randF(0.25f, 0.75f));
        return false;
    }
  }), dt);
}

void Pres::selectDice(PSpecial& s, bool even) {
  int a = randI(1, 7), b = randI(2, 7);
  // la somme des deux dés a la parité voulue : paire si le choix rapporte de l'argent
  if (((a + b) % 2 == 0) != even) b -= 1;
  if (s.dice1 && a - 1 < (int)s.dice.size()) s.dice1->vg = s.dice[a - 1];
  if (s.dice2 && b - 1 < (int)s.dice.size()) s.dice2->vg = s.dice[b - 1];
}

// ---------------------------------------------------------------- changement de carte
void Pres::stopSong(PSpecial& s) {
  if (fadeStopSoundEx) fadeStopSoundEx(s.songTyp, 2.0f, true, 2.5f);
  s.isSinging = false;
}

void Pres::specialsOnCardSelect() {
  for (PSpecial& s : specials)  // le chant s'arrête quand la carte change
    if (s.singing && s.isSinging && !contains(game.cardSelectArg, "_song")) stopSong(s);
}

void Pres::specialsFrame() {
  for (PSpecial& s : specials) {
    if (!s.singing) continue;
    bool active = s.card->root->activeInHierarchy();
    if (s.wasActive && !active) {
      s.isSinging = false;
      if (fadeStopSoundEx) fadeStopSoundEx(s.songTyp, 2.0f, true, 2.5f);
    }
    s.wasActive = active;
  }
}

}  // namespace reigns
