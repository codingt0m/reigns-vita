#include "engine/assets.h"

#include <cstdio>
#include <cstring>

namespace reigns {

std::string readWholeFile(const std::string& path) {
  FILE* f = std::fopen(path.c_str(), "rb");
  if (!f) return "";
  std::string s;
  std::fseek(f, 0, SEEK_END);
  long n = std::ftell(f);
  std::fseek(f, 0, SEEK_SET);
  if (n > 0) {
    s.resize((size_t)n);
    size_t r = std::fread(&s[0], 1, (size_t)n, f);
    s.resize(r);
  }
  std::fclose(f);
  return s;
}

std::string Assets::readFile(const std::string& rel) const { return readWholeFile(root + "/" + rel); }

bool Assets::load(const std::string& dataRoot, Gfx* g) {
  root = dataRoot;
  gfx = g;
  std::string a = readFile("ui/assets.json");
  if (a.empty()) return false;
  assets_ = Json::parse(a);
  resources_ = Json::parse(readFile("ui/resources.json"));
  std::string m = readFile("ui/meshes.bin");
  meshBlob_.assign(m.begin(), m.end());
  return true;
}

const MeshData* Assets::mesh(const std::string& key) {
  auto it = meshes_.find(key);
  if (it != meshes_.end()) return it->second.get();
  const Json& j = assets_[key];
  if (j["type"].str() != "Mesh") return nullptr;
  size_t off = (size_t)j["offset"].n;
  uint32_t nv, ni;
  std::memcpy(&nv, &meshBlob_[off], 4);
  std::memcpy(&ni, &meshBlob_[off + 4], 4);
  std::unique_ptr<MeshData> md(new MeshData);
  md->xy.resize(nv * 2);
  md->rgba.resize(nv * 4);
  md->idx.resize(ni);
  size_t p = off + 8;
  std::memcpy(md->xy.data(), &meshBlob_[p], nv * 8);
  p += nv * 8;
  std::memcpy(md->rgba.data(), &meshBlob_[p], nv * 4);
  p += nv * 4;
  std::memcpy(md->idx.data(), &meshBlob_[p], ni * 2);
  if (nv) {
    md->minX = md->maxX = md->xy[0];
    md->minY = md->maxY = md->xy[1];
    for (uint32_t k = 0; k < nv; k++) {
      float x = md->xy[k * 2], y = md->xy[k * 2 + 1];
      if (x < md->minX) md->minX = x;
      if (x > md->maxX) md->maxX = x;
      if (y < md->minY) md->minY = y;
      if (y > md->maxY) md->maxY = y;
    }
  }
  const MeshData* r = md.get();
  meshes_[key] = std::move(md);
  return r;
}

const SvgAsset* Assets::svg(const std::string& key) {
  if (key.empty()) return nullptr;
  auto it = svgs_.find(key);
  if (it != svgs_.end()) return it->second.get();
  const Json& j = assets_[key];
  if (j["type"].str() != "SVGAsset") return nullptr;
  std::unique_ptr<SvgAsset> s(new SvgAsset);
  s->key = key;
  s->name = j["name"].str();
  s->mesh = mesh(j["mesh"].str());
  s->pivotX = j["pivot"]["x"].f(0.5f);
  s->pivotY = j["pivot"]["y"].f(0.5f);
  const SvgAsset* r = s.get();
  svgs_[key] = std::move(s);
  return r;
}

const Texture* Assets::texture(const std::string& key) {
  if (key.empty()) return nullptr;
  auto it = textures_.find(key);
  if (it != textures_.end()) return &it->second;
  const Json& j = assets_[key];
  if (j["type"].str() != "Texture2D") return nullptr;
  textures_[key] = gfx->loadPng(root + "/ui/" + j["file"].str());
  return &textures_[key];
}

const SpriteAsset* Assets::sprite(const std::string& key) {
  if (key.empty()) return nullptr;
  auto it = sprites_.find(key);
  if (it != sprites_.end()) return it->second.get();
  const Json& j = assets_[key];
  if (j["type"].str() != "Sprite") return nullptr;
  std::unique_ptr<SpriteAsset> s(new SpriteAsset);
  s->key = key;
  s->name = j["name"].str();
  s->tex = gfx->loadPng(root + "/ui/" + j["file"].str());
  s->w = j["rect"]["width"].f();
  s->h = j["rect"]["height"].f();
  s->ppu = j["ppu"].f(100);
  s->pivotX = j["pivot"]["x"].f(0.5f);
  s->pivotY = j["pivot"]["y"].f(0.5f);
  s->border[0] = j["border"]["x"].f();
  s->border[1] = j["border"]["y"].f();
  s->border[2] = j["border"]["z"].f();
  s->border[3] = j["border"]["w"].f();
  const SpriteAsset* r = s.get();
  sprites_[key] = std::move(s);
  return r;
}

std::string Assets::resource(const std::string& path0, const std::string& type) const {
  std::string path = path0;
  for (char& c : path) if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
  const Json& l = resources_[path];
  for (size_t k = 0; k < l.size(); k++) {
    const std::string& key = l[k].str();
    if (type.empty() || assets_[key]["type"].str() == type) return key;
  }
  return "";
}

}  // namespace reigns
