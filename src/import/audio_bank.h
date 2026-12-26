// Sons : banques FSB5 (Vorbis) de l'APK remises telles quelles dans des fichiers Ogg, sans réencodage.
#pragma once
#include <cstdint>
#include <string>

namespace reigns {

// En-têtes « setup » Vorbis, absents des banques FSB5 qui n'en donnent que l'empreinte (donnees/vorbis-setup.bin :
// répétition de u32 empreinte, u32 taille, données).
class VorbisSetups {
 public:
  explicit VorbisSetups(std::string file) : d_(std::move(file)) {}
  std::string find(uint32_t crc) const;  // vide si inconnue
 private:
  std::string d_;
};

struct OggClip { std::string ogg; uint32_t frames = 0, rate = 0; uint8_t channels = 0; };

OggClip fsbToOgg(const std::string& bank, const VorbisSetups& setups);

}  // namespace reigns
