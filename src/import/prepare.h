// Préparation du jeu : lit l'APK du joueur et écrit les données dans le format du moteur.
#pragma once
#include <cstdint>
#include <functional>
#include <string>

namespace reigns {

struct Prepare {
  std::string apkDir;     // dossier où chercher les .apk
  std::string outDir;     // dossier des données préparées
  std::string setupFile;  // donnees/vorbis-setup.bin
  std::function<void(float)> progress;           // avancement de 0 à 1
  std::function<void()> artReady;                // les images d'écran tirées du jeu sont prêtes (voir kScreen)
  std::function<int64_t()> freeSpace;            // octets libres sur la carte, -1 si inconnu
  std::function<void(const std::string&)> log;

  static constexpr const char* kVersion = "2.0.88";
  // images composées avec les dessins du jeu, dans le dossier des données préparées
  static constexpr const char* kScreen = "/ui/ecran.png";
  static constexpr const char* kTitleFont = "/ui/titre.ttf";
  static constexpr const char* kBubble = "/bulle";  // icon0.png, bg.png, startup.png
  static constexpr int64_t kNeeded = 80ll * 1024 * 1024;  // place demandée avant de commencer

  static bool ready(const std::string& outDir);  // données complètes, écrites par cette version du convertisseur
  static void forget(const std::string& outDir);  // les données seront refaites au prochain lancement
  void run();                                    // lève ImportError
};

}  // namespace reigns
