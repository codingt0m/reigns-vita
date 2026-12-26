// Lecture à accès direct d'un fichier, d'une portion de fichier ou d'un bloc de mémoire, et archive ZIP (APK).
#pragma once
#include <cstdint>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace reigns {

// Erreur de préparation, avec sa cause (le texte affiché au joueur est choisi par l'écran d'installation).
struct ImportError : std::runtime_error {
  enum Kind { NoApk, NotReigns, WrongVersion, Damaged, NoSpace, WriteFailed };
  Kind kind;
  std::string detail;
  ImportError(Kind k, const std::string& d = "") : std::runtime_error(d.empty() ? "import" : d), kind(k), detail(d) {}
};

uint32_t crc32Update(uint32_t crc, const void* data, size_t n);  // CRC-32 (ZIP), départ à 0

class Source {
 public:
  virtual ~Source() = default;
  virtual uint64_t size() const = 0;
  virtual void read(uint64_t off, void* dst, size_t n) = 0;  // lève Damaged si la zone dépasse
  std::string bytes(uint64_t off, size_t n);
};
using SourcePtr = std::shared_ptr<Source>;

SourcePtr memorySource(std::string data);

class Zip {
 public:
  struct Entry { std::string name; uint32_t crc, packed, size, header; uint16_t method; };
  static std::shared_ptr<Zip> open(const std::string& path);  // nul si ce n'est pas une archive lisible
  const Entry* find(const std::string& name) const;
  // Entrée stockée : lue sur place dans l'archive ; entrée compressée : décompressée en mémoire.
  SourcePtr source(const Entry& e);

 private:
  std::shared_ptr<FILE> file_;
  uint64_t fileSize_ = 0;
  std::vector<Entry> entries_;
};

}  // namespace reigns
