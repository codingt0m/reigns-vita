// Registre des assets exportés (data/ui) : meshes SVG, sprites, textures, polices, sons, clips d'animation.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "engine/gfx.h"
#include "engine/json.h"

namespace reigns {

struct MeshData {
  std::vector<float> xy;        // 2 par sommet
  std::vector<uint8_t> rgba;    // 4 par sommet
  std::vector<uint16_t> idx;
  float minX = 0, minY = 0, maxX = 0, maxY = 0;  // bounds (Mesh.bounds)
};

struct SvgAsset {
  std::string key, name;
  const MeshData* mesh = nullptr;
  float pivotX = 0.5f, pivotY = 0.5f;
};

struct SpriteAsset {
  std::string key, name;
  Texture tex;
  float w = 0, h = 0;          // rect (pixels)
  float ppu = 100;
  float pivotX = 0.5f, pivotY = 0.5f;
  float border[4] = {0, 0, 0, 0};  // x=gauche, y=bas, z=droite, w=haut
};

class Assets {
 public:
  std::string root;  // dossier data/
  Gfx* gfx = nullptr;
  bool load(const std::string& dataRoot, Gfx* g);
  const Json& info(const std::string& key) const { return assets_[key]; }
  const SvgAsset* svg(const std::string& key);
  const SpriteAsset* sprite(const std::string& key);
  const Texture* texture(const std::string& key);
  const MeshData* mesh(const std::string& key);
  // Resources.Load(chemin) : première entrée du conteneur dont le type correspond
  std::string resource(const std::string& path, const std::string& type) const;
  const SvgAsset* resourceSvg(const std::string& path) { auto k = resource(path, "SVGAsset"); return k.empty() ? nullptr : svg(k); }
  std::string readFile(const std::string& rel) const;

 private:
  Json assets_, resources_;
  std::vector<uint8_t> meshBlob_;
  std::map<std::string, std::unique_ptr<MeshData>> meshes_;
  std::map<std::string, std::unique_ptr<SvgAsset>> svgs_;
  std::map<std::string, std::unique_ptr<SpriteAsset>> sprites_;
  std::map<std::string, Texture> textures_;
};

std::string readWholeFile(const std::string& path);

}  // namespace reigns
