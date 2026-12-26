// Lecture des fichiers de données Unity : paquet UnityFS (blocs LZ4), fichiers d'objets sérialisés, et objets
// décrits par src/import/layouts.h, rendus sous forme de Json.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "engine/json.h"
#include "import/source.h"

namespace reigns {

// Contenu d'un paquet UnityFS. Seuls quelques blocs décompressés restent en mémoire.
class Bundle : public std::enable_shared_from_this<Bundle> {
 public:
  struct File { std::string name; uint64_t off, size; };
  static std::shared_ptr<Bundle> open(SourcePtr src);
  SourcePtr file(const std::string& name);  // nul si absent
  void read(uint64_t off, void* dst, size_t n);
  uint64_t size() const { return total_; }

 private:
  struct Block { uint64_t src, dst; uint32_t packed, size; uint16_t flags; };
  const std::string& block(size_t i);
  SourcePtr src_;
  std::vector<Block> blocks_;
  std::vector<File> files_;
  uint64_t total_ = 0;
  std::map<size_t, std::string> cache_;
  std::vector<size_t> recent_;
};

class ObjectFile {
 public:
  struct Object { int64_t id; uint64_t off; uint32_t size; int classId; };
  // tag : nom du fichier dans les clés « fichier:identifiant »
  static std::shared_ptr<ObjectFile> open(SourcePtr src, const std::string& tag);
  static std::string tagOf(const std::string& path);
  std::string tag;
  std::vector<Object> objects;
  std::string key(const Object& o) const { return tag + ":" + std::to_string(o.id); }
  std::string keyOf(int fileId, int64_t pathId) const;  // vide pour une référence nulle
  // Lit un objet selon la description nommée ; lève Damaged si les données ne correspondent pas.
  Json read(const Object& o, const char* layout);
  std::string name(const Object& o);  // nom seul, pour les objets qui commencent par lui

 private:
  SourcePtr src_;
  std::vector<std::string> externals_;
};

const char* layoutText(const std::string& name);  // nul si la classe n'est pas décrite

}  // namespace reigns
