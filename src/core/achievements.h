// Trophées : succès du jeu mobile et « Faits du Roi ».
// Les conditions sont évaluées sur l'état sauvegardé : une partie déjà avancée débloque ce qu'elle a atteint.
// Les numéros sont ceux du pack de trophées (vita/trophees/TROPHY.TRP).
#pragma once
#include <vector>

#include "core/game.h"

namespace reigns {

enum TrophyId {
  TR_platinum = 0,  // débloqué par la console quand tous les autres le sont
  TR_allcards,
  TR_allcharacters,
  TR_alldeaths,
  TR_below3y,
  TR_millenium,
  TR_over5skeletonkill,
  TR_over50y,
  TR_over100y,
  TR_over100deaths,
  TR_truepacifist,
  TR_final_loop,
  TR_final_hell,
  TR_final_free,
  TR_objectives = TR_final_free,  // Fait du Roi n (Objective.id, à partir de 1) : TR_objectives + n
};
constexpr int kObjectiveCount = 49;
constexpr int kTrophyCount = TR_objectives + kObjectiveCount + 1;

// Préférence posée par le duel : le compteur du duel est remis à zéro au moment du succès,
// l'état ne permet donc pas de le retrouver autrement.
inline constexpr const char* kPrefSkeletonAchieve = "ach_over5skeletonkill";

// Numéros des trophées dont la condition est remplie (jamais le platine), dans l'ordre croissant.
std::vector<int> earnedTrophies(const Game& game);

}  // namespace reigns
