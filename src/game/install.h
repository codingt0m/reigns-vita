// Écran d'installation : au premier lancement, prépare les données du jeu à partir de l'APK du joueur, affiche
// l'avancement et explique ce qui manque. Dessine aussi l'écran de chargement des lancements suivants.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "engine/gfx.h"

namespace reigns {

class InstallScreen {
 public:
  enum Button { None, Retry, Quit };

  Gfx& gfx;
  std::string appDir;    // fichiers livrés avec le programme (police, fond, en-têtes Vorbis)
  std::string userDir;   // dossier du joueur : APK
  std::string dataDir;   // données préparées
  bool french = false;   // sinon anglais
  std::function<void()> swap;              // affiche l'image dessinée
  std::function<void()> stayAwake;         // repousse la mise en veille pendant la préparation
  std::function<Button()> waitButton;      // une image d'attente ; bouton appuyé depuis la précédente
  std::function<int64_t()> freeSpace;      // octets libres, -1 si inconnu
  std::function<void(const std::string&)> log;

  explicit InstallScreen(Gfx& g) : gfx(g) {}

  bool prepared = false;  // données préparées pendant ce lancement

  bool run();                     // vrai : données prêtes ; faux : le joueur quitte
  void loading(float progress);   // écran de chargement du jeu, sans l'afficher (voir swap)

 private:
  struct Line { std::string text; float size; uint32_t color; float gap; };
  std::string font_;
  Texture page_, art_;
  bool gameArt_ = false;
  void theme();
  void compose(const std::vector<Line>& lines);
  void draw(float progress, bool text);
  void quad(unsigned tex, float x0, float y0, float x1, float y1, uint32_t color);
};

}  // namespace reigns
