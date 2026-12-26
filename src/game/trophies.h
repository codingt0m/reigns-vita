// Trophées natifs de la PS Vita (SceNpTrophy). Un homebrew a besoin du greffon NoTrpDrm (Rinnegatamante) :
// sans lui, ou sans le pack sce_sys/trophy, init échoue et le jeu continue sans trophées.
#pragma once
#include <cstdio>
#include <functional>
#include <vector>

namespace reigns {

// Installe le pack au premier lancement (boîte de dialogue système) et lit les trophées déjà obtenus.
// drawFrame dessine et échange une image : la boîte de dialogue en a besoin. log peut être nul.
bool trophiesInit(const std::function<void()>& drawFrame, FILE* log);

// Débloque en tâche de fond les trophées de la liste que la console n'a pas encore. Sans effet si
// trophiesInit a échoué ; ne fait rien hors de la console.
void trophiesSync(const std::vector<int>& earned);

}  // namespace reigns
