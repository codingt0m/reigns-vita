// Écrans et bulle de la console, composés sur place avec les dessins trouvés dans l'APK du joueur.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "import/picture.h"

namespace reigns {

// Dessin vectoriel en triangles : x, y par sommet (y vers le haut), couleur RGBA par sommet.
struct Drawing {
  std::vector<float> xy;
  std::vector<uint8_t> rgba;
  std::vector<uint16_t> idx;
};

struct Artwork {
  Drawing night, stag, back, logo;  // ciel de nuit, carte au cerf couronné, dos de carte, logo
  Picture icon;                     // icône Android du jeu ; vide si l'APK ne la contient pas

  Picture screen() const;   // 960x544 : préparation et chargement (à gauche, place libre sous le logo)
  Picture bubble() const;   // 840x500 : fond de la bulle, centre libre pour le bouton de lancement
  Picture gate() const;     // 280x158 : bouton de lancement
  Picture bubbleIcon() const;  // 128x128
};

std::string encodeIndexedPng(const Picture& p);  // 256 couleurs au plus, sans transparence : format exigé par la bulle

}  // namespace reigns
