// Sauvegarde : cartes, variables, personnages, événements
// différés, roi, état, carte suivante, âges, tours, effets, coups de duel, objectifs, règnes, langue) et
// rechargement. Format JSON propre au portage.
#pragma once
#include <string>

#include "core/game.h"

namespace reigns {

std::string saveToString(Game& g);
bool loadFromString(Game& g, const std::string& text);  // la partie doit déjà avoir ses cartes lues
// Partie vierge : seules les préférences (PlayerPrefs) sont gardées. Le fichier n'a pas
// de « version » : loadFromString le refuse et la partie repart de zéro, loadPrefsFromString en relit les
// préférences.
std::string prefsOnlyToString(const Game& g);
void loadPrefsFromString(Game& g, const std::string& text);
// Écriture atomique : fichier temporaire puis renommage (une coupure ne laisse jamais de fichier tronqué).
bool writeFileAtomic(const std::string& path, const std::string& data);
// Même écriture sur un fil d'exécution dédié : la carte mémoire de la Vita met plusieurs dizaines de
// millisecondes à écrire, l'image ne doit pas attendre. Seule la dernière demande en attente est écrite.
void writeFileAtomicAsync(const std::string& path, std::string data);
void waitAsyncWrites();  // avant de quitter ou de relancer

}  // namespace reigns
