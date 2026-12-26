#include "import/prepare.h"

#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <vector>

#include "import/artwork.h"
#include "import/audio_bank.h"
#include "import/picture.h"
#include "import/unity.h"

namespace reigns {

namespace {

// À augmenter quand le format des données préparées change : elles sont alors refaites.
const int kFormat = 2;
const char* kData = "assets/bin/Data/";

[[noreturn]] void bad(const std::string& what) { throw ImportError(ImportError::Damaged, what); }

Json jstr(const std::string& s) { Json j; j.type = Json::String; j.s = s; return j; }
Json jnum(double v) { Json j; j.type = Json::Number; j.n = v; return j; }
Json jarr() { Json j; j.type = Json::Array; return j; }
Json jobj() { Json j; j.type = Json::Object; return j; }

// ---------------------------------------------------------------- fichiers écrits
class OutFile {
 public:
  explicit OutFile(const std::string& path) : f_(std::fopen(path.c_str(), "wb")) { if (!f_) fail(); }
  ~OutFile() { if (f_) std::fclose(f_); }
  void write(const void* p, size_t n) { if (n && std::fwrite(p, 1, n, f_) != n) fail(); }
  void write(const std::string& s) { write(s.data(), s.size()); }
  void seek(long p) { if (std::fseek(f_, p, SEEK_SET)) fail(); }
  void close() { FILE* f = f_; f_ = nullptr; if (std::fclose(f)) fail(); }
 private:
  [[noreturn]] static void fail() { throw ImportError(ImportError::WriteFailed); }
  FILE* f_;
};

void writeFile(const std::string& path, const std::string& data) {
  OutFile f(path);
  f.write(data);
  f.close();
}

// ---------------------------------------------------------------- APK
// Attribut du premier élément du manifeste Android (XML binaire) : « versionName », « package »
std::string manifestValue(const std::string& d, const char* wanted) {
  auto u16 = [&](size_t p) { return p + 2 <= d.size() ? (uint32_t)(uint8_t)d[p] | (uint32_t)(uint8_t)d[p + 1] << 8 : 0u; };
  auto u32 = [&](size_t p) { return u16(p) | u16(p + 2) << 16; };
  std::vector<std::string> strings;
  for (size_t p = 8; p + 8 <= d.size();) {
    uint32_t type = u16(p), size = u32(p + 4);
    if (size < 8) break;
    if (type == 1) {
      uint32_t n = u32(p + 8), flags = u32(p + 16), base = u32(p + 20);
      for (uint32_t i = 0; i < n && i < 100000; i++) {
        size_t s = p + base + u32(p + 28 + 4 * i);
        std::string t;
        if (flags & 0x100) {  // UTF-8
          s += u16(s) & 0x80 ? 2 : 1;
          uint32_t len = u16(s) & 0xFF;
          s++;
          if (len & 0x80) { len = (len & 0x7F) << 8 | (u16(s) & 0xFF); s++; }
          if (s + len <= d.size()) t = d.substr(s, len);
        } else {
          uint32_t len = u16(s);
          s += 2;
          for (uint32_t k = 0; k < len && s + 2 * k + 2 <= d.size(); k++) t += (char)u16(s + 2 * k);
        }
        strings.push_back(t);
      }
    } else if (type == 0x102) {
      size_t a = p + 16 + u16(p + 24);
      uint32_t step = u16(p + 26), n = u16(p + 28);
      for (uint32_t i = 0; i < n; i++, a += step) {
        uint32_t name = u32(a + 4), raw = u32(a + 8), kind = u16(a + 14) >> 8, value = u32(a + 16);
        if (name >= strings.size() || strings[name] != wanted) continue;
        if (raw < strings.size()) return strings[raw];
        if (kind == 3 && value < strings.size()) return strings[value];
      }
      return "";
    }
    p += size;
  }
  return "";
}

struct Apks {
  std::vector<std::shared_ptr<Zip>> zips;
  SourcePtr open(const std::string& name) {
    for (auto& z : zips) if (const Zip::Entry* e = z->find(name)) return z->source(*e);
    bad(name + " absent");
  }
  const Zip::Entry* entry(const std::string& name) const {
    for (auto& z : zips) if (const Zip::Entry* e = z->find(name)) return e;
    return nullptr;
  }
};

// Toutes les archives du dossier : une copie tirée d'un téléphone peut être en plusieurs .apk.
Apks findApks(const std::string& dir, const std::function<void(const std::string&)>& log) {
  Apks a;
  std::vector<std::string> names;
  if (DIR* d = opendir(dir.c_str())) {
    while (dirent* e = readdir(d)) {
      std::string n = e->d_name, low = n;
      for (char& c : low) c = (char)std::tolower((unsigned char)c);
      if (n[0] != '.' && low.size() > 4 && low.substr(low.size() - 4) == ".apk") names.push_back(n);
    }
    closedir(d);
  }
  if (names.empty()) throw ImportError(ImportError::NoApk);
  std::sort(names.begin(), names.end());
  std::string otherVersion, otherGame;
  int unreadable = 0;
  for (auto& n : names) {
    auto z = Zip::open(dir + "/" + n);
    if (!z) { log(n + " : archive illisible ou copie incomplète"); unreadable++; continue; }
    std::string version, package;
    if (const Zip::Entry* m = z->find("AndroidManifest.xml")) {
      SourcePtr s = z->source(*m);
      std::string manifest = s->bytes(0, (size_t)s->size());
      version = manifestValue(manifest, "versionName");
      package = manifestValue(manifest, "package");
    }
    log(n + " : version " + (version.empty() ? "non indiquée" : version) + " " + package);
    if (!package.empty() && package.find("reigns") == std::string::npos) { otherGame = package; continue; }
    if (!version.empty() && version != Prepare::kVersion) { otherVersion = version; continue; }
    a.zips.push_back(z);
  }
  for (const char* f : {"data.unity3d", "sharedassets0.resource", "resources.resource", "Resources/unity default resources"})
    if (!a.entry(std::string(kData) + f)) {
      log(std::string(f) + " introuvable");
      if (!otherVersion.empty()) throw ImportError(ImportError::WrongVersion, otherVersion);
      if (unreadable) bad("archive illisible");
      throw ImportError(ImportError::NotReigns, otherGame);
    }
  return a;
}

// ---------------------------------------------------------------- maillages
struct Mesh { std::vector<float> xy; std::vector<uint8_t> rgba; std::vector<uint16_t> idx; };

std::vector<uint32_t> unpackBits(const Json& v) {
  const std::string& d = v["m_Data"].str();
  size_t n = (size_t)v["m_NumItems"].n;
  int bits = v["m_BitSize"].i();
  if (bits > 32 || (n * (size_t)bits + 7) / 8 > d.size()) bad("maillage");
  std::vector<uint32_t> out(n);
  size_t at = 0;
  for (size_t i = 0; i < n; i++) {
    uint32_t x = 0;
    for (int b = 0; b < bits; b++, at++) x |= (uint32_t)((uint8_t)d[at >> 3] >> (at & 7) & 1) << b;
    out[i] = x;
  }
  return out;
}

std::vector<double> unpackReals(const Json& v) {
  std::vector<uint32_t> q = unpackBits(v);
  int bits = v["m_BitSize"].i();
  double scale = bits ? v["m_Range"].n / (double)((1ull << bits) - 1) : 0, start = v["m_Start"].n;
  std::vector<double> out;
  for (uint32_t x : q) out.push_back(x * scale + start);
  return out;
}

Mesh readMesh(const Json& j) {
  Mesh m;
  std::vector<uint32_t> index;
  if (j["m_MeshCompression"].i()) {
    const Json& c = j["m_CompressedMesh"];
    std::vector<double> v = unpackReals(c["m_Vertices"]), col = unpackReals(c["m_FloatColors"]);
    for (size_t k = 0; k + 2 < v.size(); k += 3) { m.xy.push_back((float)v[k]); m.xy.push_back((float)v[k + 1]); }
    double k255 = 255;  // couleurs en réels (0 à 1), ou déjà en octets
    for (double x : col) if (x > 1.0001) k255 = 1;
    for (double x : col) m.rgba.push_back((uint8_t)std::max(0.0, std::min(255.0, std::nearbyint(x * k255))));
    index = unpackBits(c["m_Triangles"]);
  } else {
    const Json& vd = j["m_VertexData"];
    const Json& ch = vd["m_Channels"];
    const std::string& d = vd["m_DataSize"].str();
    size_t n = (size_t)vd["m_VertexCount"].n, stride = 0;
    static const int width[] = {4, 2, 1, 1, 2, 2, 1, 1, 2, 2, 4, 4};
    for (size_t k = 0; k < ch.size(); k++) {
      int dim = ch[k]["dimension"].i() & 15, fmt = ch[k]["format"].i();
      if (!dim) continue;
      if (ch[k]["stream"].i() || fmt > 11) bad("maillage");
      stride = std::max(stride, (size_t)(ch[k]["offset"].i() + width[fmt] * dim));
    }
    stride = (stride + 3) / 4 * 4;
    if (n * stride > d.size() || (n && (ch[0]["format"].i() != 0 || (ch[0]["dimension"].i() & 15) < 2))) bad("maillage");
    const bool colors = (ch[3]["dimension"].i() & 15) == 4 && ch[3]["format"].i() == 2;
    for (size_t k = 0; k < n; k++) {
      float p[2];
      std::memcpy(p, &d[k * stride + (size_t)ch[0]["offset"].i()], 8);
      m.xy.push_back(p[0]);
      m.xy.push_back(p[1]);
      if (colors)
        for (int q = 0; q < 4; q++) m.rgba.push_back((uint8_t)d[k * stride + (size_t)ch[3]["offset"].i() + (size_t)q]);
    }
    const std::string& ib = j["m_IndexBuffer"].str();
    if (j["m_IndexFormat"].i()) bad("maillage");
    for (size_t k = 0; k + 1 < ib.size(); k += 2) index.push_back((uint8_t)ib[k] | (uint32_t)(uint8_t)ib[k + 1] << 8);
  }
  m.rgba.resize(m.xy.size() / 2 * 4, 255);
  const Json& sub = j["m_SubMeshes"];
  for (size_t k = 0; k < sub.size(); k++) {
    if (sub[k]["topology"].i()) bad("maillage");
    size_t first = (size_t)sub[k]["firstByte"].n / 2, count = (size_t)sub[k]["indexCount"].n;
    if (first + count > index.size()) bad("maillage");
    for (size_t i = first; i < first + count; i++) {
      if (index[i] >= m.xy.size() / 2) bad("maillage");
      m.idx.push_back((uint16_t)index[i]);
    }
  }
  return m;
}

// ---------------------------------------------------------------- animations
// Les liaisons des clips désignent une propriété par le CRC-32 de son nom.
std::string propertyName(uint32_t hash) {
  static std::map<uint32_t, std::string> names;
  if (names.empty()) {
    auto add = [](const std::string& n) { names[crc32Update(0, n.data(), n.size())] = n; };
    for (const char* b : {"m_AnchoredPosition", "m_SizeDelta", "m_AnchorMin", "m_AnchorMax", "m_Pivot", "m_LocalPosition",
                          "m_LocalScale", "localEulerAnglesRaw", "m_LocalEulerAnglesHint"})
      for (const char* c : {".x", ".y", ".z"}) add(std::string(b) + c);
    for (const char* b : {"m_Color", "material._Color", "m_TextureColor"})
      for (const char* c : {".r", ".g", ".b", ".a"}) add(std::string(b) + c);
    for (const char* n : {"m_IsActive", "m_Enabled", "m_FontData.m_FontSize", "m_FillAmount", "frameIndex", "m_Alpha",
                          "m_UVRect.x", "m_UVRect.y", "m_UVRect.width", "m_UVRect.height", "m_Sprite", "m_Text"})
      add(n);
  }
  auto it = names.find(hash);
  return it == names.end() ? "" : it->second;
}

Json readClip(const Json& d) {
  const Json& mc = d["m_MuscleClip"];
  const Json& cl = mc["m_Clip"]["data"];
  Json out = jobj(), curves = jarr(), binds = jarr(), events = jarr();
  // segments cubiques : liste de (instant, nombre, puis pour chaque courbe son numéro et quatre coefficients)
  const Json& words = cl["m_StreamedClip"]["data"];
  std::vector<Json> streamed((size_t)cl["m_StreamedClip"]["curveCount"].n, jarr());
  auto real = [&](size_t k) { uint32_t u = (uint32_t)words[k].n; float f; std::memcpy(&f, &u, 4); return jnum(f); };
  for (size_t p = 0; p + 2 <= words.size();) {
    size_t n = (size_t)words[p + 1].n, t = p;
    p += 2;
    for (size_t k = 0; k < n && p + 5 <= words.size(); k++, p += 5) {
      size_t c = (size_t)words[p].n;
      if (c >= streamed.size()) continue;
      Json key = jarr();
      Json time = real(t);
      if (!std::isfinite(time.n)) time.n = time.n < 0 ? -1e30 : 1e30;
      key.a.push_back(time);
      for (size_t q = 1; q <= 4; q++) key.a.push_back(real(p + q));
      streamed[c].a.push_back(key);
    }
  }
  for (auto& keys : streamed) { Json c = jobj(); c.o["kind"] = jstr("streamed"); c.o["keys"] = keys; curves.a.push_back(c); }
  const Json& dense = cl["m_DenseClip"];
  size_t frames = (size_t)dense["m_FrameCount"].n, nd = (size_t)dense["m_CurveCount"].n;
  for (size_t i = 0; i < nd; i++) {
    Json c = jobj(), s = jarr();
    for (size_t f = 0; f < frames; f++) s.a.push_back(dense["m_SampleArray"][f * nd + i]);
    c.o["kind"] = jstr("dense");
    c.o["rate"] = dense["m_SampleRate"];
    c.o["begin"] = dense["m_BeginTime"];
    c.o["samples"] = s;
    curves.a.push_back(c);
  }
  for (auto& v : cl["m_ConstantClip"]["data"].a) { Json c = jobj(); c.o["kind"] = jstr("const"); c.o["value"] = v; curves.a.push_back(c); }
  int next = 0;
  for (auto& b : d["m_ClipBindingConstant"]["genericBindings"].a) {
    uint32_t attribute = (uint32_t)b["attribute"].n;
    int count = 1;
    std::string prop;
    if (b["typeID"].i() == 4) {  // Transform
      static const char* names[] = {"", "position", "rotation", "scale", "euler"};
      if (attribute <= 4) prop = names[attribute];
      count = attribute == 2 ? 4 : attribute >= 1 && attribute <= 4 ? 3 : 1;
    } else prop = propertyName(attribute);
    Json o = jobj(), list = jarr();
    for (int k = 0; k < count; k++) list.a.push_back(jnum(next++));
    o.o["typeID"] = b["typeID"];
    o.o["prop"] = jstr(prop);
    o.o["curves"] = list;
    binds.a.push_back(o);
  }
  for (auto& e : d["m_Events"].a) { Json o = jobj(); o.o["time"] = e["time"]; o.o["fn"] = e["functionName"]; events.a.push_back(o); }
  out.o["start"] = mc["m_StartTime"];
  out.o["stop"] = mc["m_StopTime"];
  out.o["loop"] = mc["m_LoopTime"];
  out.o["curves"] = curves;
  out.o["bindings"] = binds;
  out.o["events"] = events;
  return out;
}

Json readController(const Json& d) {
  std::map<double, std::string> names;
  for (auto& p : d["m_TOS"].a) names[p["first"].n] = p["second"].str();
  const Json& sm = d["m_Controller"]["m_StateMachineArray"][0]["data"];
  Json out = jobj(), states = jarr();
  for (auto& h : sm["m_StateConstantArray"].a) {
    const Json& s = h["data"];
    Json o = jobj(), tr = jarr();
    size_t clip = (size_t)s["m_BlendTreeConstantArray"][0]["data"]["m_NodeArray"][0]["data"]["m_ClipID"].n;
    o.o["name"] = jstr(names[s["m_NameID"].n]);
    o.o["clip"] = d["m_AnimationClips"][clip];
    o.o["speed"] = s["m_Speed"];
    o.o["loop"] = s["m_Loop"];
    for (auto& th : s["m_TransitionConstantArray"].a) {
      const Json& t = th["data"];
      Json q = jobj();
      q.o["dest"] = t["m_DestinationState"];
      q.o["exitTime"] = t["m_ExitTime"];
      q.o["hasExit"] = t["m_HasExitTime"];
      q.o["conditions"] = jnum((double)t["m_ConditionConstantArray"].size());
      tr.a.push_back(q);
    }
    o.o["transitions"] = tr;
    states.a.push_back(o);
  }
  out.o["default"] = sm["m_DefaultState"];
  out.o["states"] = states;
  return out;
}

std::string decodeBase64(const std::string& s) {
  std::string out;
  uint32_t v = 0;
  int bits = 0;
  for (char c : s) {
    int d = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52
          : c == '+' ? 62 : c == '/' ? 63 : -1;
    if (d < 0) continue;
    v = v << 6 | (uint32_t)d;
    if ((bits += 6) >= 8) { bits -= 8; out += (char)(v >> bits); }
  }
  return out;
}

// ---------------------------------------------------------------- conversion
enum ClassId { GameObject = 1, Transform = 4, Camera = 20, Texture2D = 28, MeshId = 43, TextAsset = 49, AnimationClip = 74,
               AudioSource = 82, AudioClip = 83, AnimatorController = 91, Animator = 95, MonoBehaviour = 114, MonoScript = 115,
               FontId = 128, ResourceManager = 147, SpriteRenderer = 212, SpriteId = 213, CanvasId = 223, RectTransform = 224,
               MixerController = 241, MixerGroup = 243, VideoPlayer = 328 };

struct Converter {
  const Prepare& p;
  Apks& apks;
  Converter(const Prepare& prepare, Apks& a) : p(prepare), apks(a) {}
  std::shared_ptr<Bundle> bundle;
  std::map<std::string, std::shared_ptr<ObjectFile>> files;          // par nom court
  std::map<std::string, const ObjectFile::Object*> index;            // clé -> objet
  std::map<std::string, std::string> scripts;                        // clé du script -> nom de classe
  Json assets = jobj();
  std::set<std::string> sprites, textures, fonts;

  void step(float v) { if (p.progress) p.progress(v); }

  ObjectFile& load(const std::string& name, SourcePtr src) {
    if (!src) bad(name + " absent");
    std::string tag = ObjectFile::tagOf(name);
    auto f = ObjectFile::open(src, tag);
    files[tag] = f;
    for (auto& o : f->objects) index[f->key(o)] = &o;
    return *f;
  }

  const ObjectFile::Object* object(const std::string& key, ObjectFile*& f) {
    auto it = index.find(key);
    if (it == index.end()) return nullptr;
    f = files[key.substr(0, key.find_last_of(':'))].get();
    return it->second;
  }
  Json read(const std::string& key, int classId, const char* layout) {
    ObjectFile* f = nullptr;
    const ObjectFile::Object* o = object(key, f);
    if (!o || o->classId != classId) bad("objet " + key);
    return f->read(*o, layout);
  }

  // Objets d'une scène ou des préfabriqués, avec le nom de leur classe
  void sceneObjects(ObjectFile& f, OutFile& out, bool& first, bool prefabs) {
    static const std::map<int, const char*> native = {
        {GameObject, "GameObject"}, {Transform, "Transform"}, {RectTransform, "RectTransform"}, {CanvasId, "Canvas"},
        {Animator, "Animator"}, {AudioSource, "AudioSource"}, {Camera, "Camera"}, {SpriteRenderer, "SpriteRenderer"},
        {VideoPlayer, "VideoPlayer"}};
    for (auto& o : f.objects) {
      Json d;
      std::string type;
      auto n = native.find(o.classId);
      if (n != native.end()) {
        type = n->second;
        d = f.read(o, n->second);
      } else if (o.classId == MonoBehaviour) {
        d = f.read(o, "MonoBehaviour");
        type = scripts[d["m_Script"].str()];
        if (prefabs && (type == "SVGAsset" || type == "SVGDocumentAsset")) continue;
        if (type.empty()) type = "MonoBehaviour";
        if (layoutText(type)) d = f.read(o, type.c_str());
        else d.o.erase("m_Script");
        if (type == "Image") note(sprites, d["m_Sprite"]);
        else if (type == "RawImage") note(textures, d["m_Texture"]);
        else if (type == "Text") note(fonts, d["m_FontData"]["m_Font"]);
      } else continue;
      d.o["type"] = jstr(type);
      out.write((first ? "" : ",") + jstr(f.key(o)).dump() + ":" + d.dump());
      first = false;
    }
  }
  static void note(std::set<std::string>& s, const Json& ref) { if (!ref.isNull()) s.insert(ref.str()); }

  Picture texture(const std::string& key) {
    if (lastTexture_ == key) return picture_;
    Json t = read(key, Texture2D, "Texture2D");
    const Json& st = t["m_StreamData"];
    std::string data;
    if (!st["path"].str().empty()) {
      std::string n = st["path"].str();
      SourcePtr s = bundle->file(n.substr(n.find_last_of('/') + 1));
      if (!s) bad(n);
      data = s->bytes((uint64_t)st["offset"].n, (size_t)st["size"].n);
    } else data = t["image data"].str();
    picture_ = decodeTexture(data, t["m_Width"].i(), t["m_Height"].i(), t["m_TextureFormat"].i());
    lastTexture_ = key;
    return picture_;
  }
  std::string lastTexture_;
  Picture picture_;

  static std::string fileName(const std::string& key) {
    std::string s = key;
    std::replace(s.begin(), s.end(), ':', '_');
    return s;
  }

  // Écran de préparation, écran de chargement et bulle : faits en premier, pour être affichés aussitôt
  void artwork() {
    Artwork art;
    struct { const char* name; Drawing* to; } wanted[] = {
        {"bg_pc2", &art.night}, {"final_loop", &art.stag}, {"svg_classic_back", &art.back}, {"ui_reigns_logo", &art.logo}};
    for (auto& kv : files)
      for (auto& o : kv.second->objects) {
        if (o.classId == FontId) {
          Json f = kv.second->read(o, "Font");
          if (f["m_Name"].str() == "OCRAStd") writeFile(p.outDir + Prepare::kTitleFont, f["m_FontData"].str());
        }
        if (o.classId != MonoBehaviour || scripts[scriptOf(*kv.second, o)] != "SVGAsset") continue;
        Json s = kv.second->read(o, "SVGAsset");
        for (auto& w : wanted) {
          if (s["m_Name"].str() != w.name || !w.to->xy.empty() || s["_sharedMesh"].isNull()) continue;
          Mesh m = readMesh(read(s["_sharedMesh"].str(), MeshId, "Mesh"));
          w.to->xy = m.xy;
          w.to->rgba = m.rgba;
          w.to->idx = m.idx;
        }
      }
    for (const char* n : {"res/mipmap-xxxhdpi/app_icon.png", "res/mipmap-xxhdpi/app_icon.png"})
      if (!art.icon.w && apks.entry(n)) {
        SourcePtr s = apks.open(n);
        art.icon = decodePng(s->bytes(0, (size_t)s->size()));
      }
    writeFile(p.outDir + Prepare::kScreen, encodePng(art.screen()));
    if (p.artReady) p.artReady();
    const std::string bubble = p.outDir + Prepare::kBubble;
    writeFile(bubble + "/icon0.png", encodeIndexedPng(art.bubbleIcon()));
    writeFile(bubble + "/bg.png", encodeIndexedPng(art.bubble()));
    writeFile(bubble + "/startup.png", encodeIndexedPng(art.gate()));
  }

  void drawings() {
    OutFile blob(p.outDir + "/ui/meshes.bin");
    size_t off = 0;
    for (auto& kv : files)
      for (auto& o : kv.second->objects) {
        if (o.classId != MonoBehaviour) continue;
        if (scripts[scriptOf(*kv.second, o)] != "SVGAsset") continue;
        Json s = kv.second->read(o, "SVGAsset");
        Json a = jobj();
        a.o["type"] = jstr("SVGAsset");
        a.o["name"] = s["m_Name"];
        a.o["mesh"] = s["_sharedMesh"];
        a.o["pivot"] = s["_pivotPoint"];
        assets.o[kv.second->key(o)] = a;
        const std::string mk = s["_sharedMesh"].str();
        if (mk.empty() || assets.o.count(mk)) continue;
        Mesh m = readMesh(read(mk, MeshId, "Mesh"));
        uint32_t n[2] = {(uint32_t)(m.xy.size() / 2), (uint32_t)m.idx.size()};
        std::string b((const char*)n, 8);
        b.append((const char*)m.xy.data(), m.xy.size() * 4);
        b.append((const char*)m.rgba.data(), m.rgba.size());
        b.append((const char*)m.idx.data(), m.idx.size() * 2);
        b.resize((b.size() + 3) / 4 * 4);
        blob.write(b);
        Json e = jobj();
        e.o["type"] = jstr("Mesh");
        e.o["offset"] = jnum((double)off);
        assets.o[mk] = e;
        off += b.size();
      }
    blob.close();
  }
  std::string scriptOf(ObjectFile& f, const ObjectFile::Object& o) { return f.read(o, "MonoBehaviour")["m_Script"].str(); }

  void images() {
    for (auto& k : textures) {
      std::string file = "textures/" + fileName(k) + ".png";
      writeFile(p.outDir + "/ui/" + file, encodePng(texture(k)));
      Json a = jobj();
      a.o["type"] = jstr("Texture2D");
      a.o["file"] = jstr(file);
      assets.o[k] = a;
    }
    for (auto& k : sprites) {
      Json s = read(k, SpriteId, "Sprite");
      const Json& r = s["m_RD"]["textureRect"];
      Picture t = texture(s["m_RD"]["texture"].str());
      int h = (int)std::nearbyint(r["height"].n);
      Picture c = crop(t, (int)std::nearbyint(r["x"].n), (int)std::nearbyint(t.h - r["y"].n - r["height"].n),
                       (int)std::nearbyint(r["width"].n), h);
      std::string file = "sprites/" + fileName(k) + ".png";
      writeFile(p.outDir + "/ui/" + file, encodePng(c));
      Json a = jobj();
      a.o["type"] = jstr("Sprite");
      a.o["name"] = s["m_Name"];
      a.o["file"] = jstr(file);
      a.o["rect"] = s["m_Rect"];
      a.o["pivot"] = s["m_Pivot"];
      a.o["border"] = s["m_Border"];
      a.o["ppu"] = s["m_PixelsToUnits"];
      assets.o[k] = a;
    }
    picture_ = Picture();
    lastTexture_.clear();
  }

  // Polices utilisées par les textes, et leurs polices de secours
  void fontFiles() {
    std::vector<std::string> todo(fonts.begin(), fonts.end());
    for (size_t i = 0; i < todo.size(); i++) {
      const std::string k = todo[i];
      Json f = read(k, FontId, "Font");
      const std::string& d = f["m_FontData"].str();
      Json a = jobj();
      a.o["type"] = jstr("Font");
      a.o["name"] = f["m_Name"];
      if (!d.empty()) {
        std::string file = "fonts/" + fileName(k) + (d.compare(0, 4, "OTTO") ? ".ttf" : ".otf");
        writeFile(p.outDir + "/ui/" + file, d);
        a.o["file"] = jstr(file);
      }
      a.o["fallbacks"] = f["m_FallbackFonts"];
      a.o["fontSize"] = f["m_FontSize"];
      a.o["lineSpacing"] = f["m_LineSpacing"];
      a.o["ascent"] = f["m_Ascent"];
      for (auto& other : f["m_FallbackFonts"].a)
        if (!other.isNull() && fonts.insert(other.str()).second) todo.push_back(other.str());
      assets.o[k] = a;
    }
  }

  void mixerAndAnimations() {
    Json clips = jobj(), controllers = jobj();
    for (auto& kv : files)
      for (auto& o : kv.second->objects) {
        ObjectFile& f = *kv.second;
        if (o.classId == MixerController) {
          Json m = f.read(o, "AudioMixerController");
          m.o["type"] = jstr("AudioMixerController");
          assets.o[f.key(o)] = m;
        } else if (o.classId == MixerGroup) {
          Json m = f.read(o, "AudioMixerGroupController");
          m.o["type"] = jstr("AudioMixerGroupController");
          assets.o[f.key(o)] = m;
        } else if (o.classId == AnimationClip) clips.o[f.key(o)] = readClip(f.read(o, "AnimationClip"));
        else if (o.classId == AnimatorController) controllers.o[f.key(o)] = readController(f.read(o, "AnimatorController"));
      }
    Json all = jobj();
    all.o["clips"] = clips;
    all.o["controllers"] = controllers;
    writeFile(p.outDir + "/ui/anims.json", all.dump());
  }

  // Tables de jeu : texte en base64, écrit décodé et sans autre changement
  void tables() {
    std::set<std::string> wanted = {"cards", "cards_i18n", "effects", "effects_i18n", "objectives", "objectives_i18n",
                                    "all_i18n", "achieve_i18n", "music", "source"};
    ObjectFile& f = *files["resources.assets"];
    for (auto& o : f.objects) {
      if (o.classId != TextAsset) continue;
      Json t = f.read(o, "TextAsset");
      if (!wanted.erase(t["m_Name"].str())) continue;
      writeFile(p.outDir + "/texts/" + t["m_Name"].str() + ".txt", decodeBase64(t["m_Script"].str()));
    }
    if (!wanted.empty()) bad("table " + *wanted.begin());
  }

  // Sons : entête « RPK2 », nombre ; par son : longueur du nom, nom, position, taille, images, canaux, fréquence ; puis
  // les fichiers Ogg. Les durées sont dans l'index pour que le jeu les connaisse sans lire les sons.
  long sounds(float from, float to) {
    std::string setup;
    if (FILE* f = std::fopen(p.setupFile.c_str(), "rb")) {
      char b[4096];
      for (size_t n; (n = std::fread(b, 1, sizeof b, f)) > 0;) setup.append(b, n);
      std::fclose(f);
    }
    VorbisSetups setups(setup);
    std::vector<std::pair<std::string, const ObjectFile::Object*>> clips;
    for (auto& kv : files)
      for (auto& o : kv.second->objects) if (o.classId == AudioClip) clips.push_back({kv.second->key(o), &o});
    std::map<std::string, SourcePtr> banks;
    OutFile pak(p.outDir + "/audio.pak");
    uint32_t count = (uint32_t)clips.size(), off = 8;
    for (auto& c : clips) off += (uint32_t)(2 + c.first.size() + 17);
    std::string head = "RPK2";
    head.append((const char*)&count, 4);
    pak.seek(0);
    pak.write(std::string(off, '\0'));
    size_t done = 0;
    for (auto& c : clips) {
      ObjectFile* f = nullptr;
      const ObjectFile::Object* o = object(c.first, f);
      Json a = f->read(*o, "AudioClip");
      const Json& r = a["m_Resource"];
      std::string src = r["m_Source"].str();
      src = src.substr(src.find_last_of('/') + 1);
      SourcePtr& bank = banks[src];
      if (!bank) bank = apks.open(kData + src);
      OggClip clip = fsbToOgg(bank->bytes((uint64_t)r["m_Offset"].n, (size_t)r["m_Size"].n), setups);
      pak.write(clip.ogg);
      std::string name = fileName(c.first);
      uint16_t len = (uint16_t)name.size();
      uint32_t size = (uint32_t)clip.ogg.size();
      head.append((const char*)&len, 2);
      head += name;
      head.append((const char*)&off, 4);
      head.append((const char*)&size, 4);
      head.append((const char*)&clip.frames, 4);
      head += (char)clip.channels;
      head.append((const char*)&clip.rate, 4);
      off += size;
      Json e = jobj();
      e.o["type"] = jstr("AudioClip");
      e.o["name"] = a["m_Name"];
      assets.o[c.first] = e;
      if (++done % 8 == 0) step(from + (to - from) * (float)done / (float)clips.size());
    }
    pak.seek(0);
    pak.write(head);
    pak.close();
    return (long)off;
  }

  void resources() {  // chemin -> clés des objets repris
    Json out = jobj();
    ObjectFile& f = *files["globalgamemanagers"];
    for (auto& o : f.objects) {
      if (o.classId != ResourceManager) continue;
      Json m = f.read(o, "ResourceManager");
      for (auto& e : m["m_Container"].a) {
        if (!assets.o.count(e["second"].str())) continue;
        Json& l = out.o[e["first"].str()];
        l.type = Json::Array;
        l.a.push_back(e["second"]);
      }
    }
    writeFile(p.outDir + "/ui/resources.json", out.dump());
  }

  long run() {
    bundle = Bundle::open(apks.open(std::string(kData) + "data.unity3d"));
    for (const char* n : {"globalgamemanagers", "Resources/unity_builtin_extra", "globalgamemanagers.assets",
                          "sharedassets0.assets", "sharedassets1.assets", "sharedassets2.assets", "level2",
                          "sharedassets3.assets", "level3", "resources.assets"})
      load(n, bundle->file(n));
    load("unity default resources", apks.open(std::string(kData) + "Resources/unity default resources"));
    step(0.04f);
    ObjectFile& gg = *files["globalgamemanagers.assets"];
    for (auto& o : gg.objects) if (o.classId == MonoScript) scripts[gg.key(o)] = gg.read(o, "MonoScript")["m_ClassName"].str();
    artwork();
    struct Part { const char* out; std::vector<const char*> from; bool prefabs; };
    const Part parts[] = {{"scene_reigns_mo", {"level2"}, false}, {"scene_reigns_mo_jp", {"level3"}, false},
                          {"prefabs", {"sharedassets1.assets", "sharedassets2.assets", "sharedassets0.assets"}, true}};
    float v = 0.04f;
    for (auto& part : parts) {
      OutFile out(p.outDir + "/ui/" + part.out + ".json");
      out.write("{");
      bool first = true;
      for (const char* n : part.from) sceneObjects(*files[n], out, first, part.prefabs);
      out.write("}");
      out.close();
      step(v += 0.04f);
    }
    drawings();
    step(0.24f);
    images();
    step(0.28f);
    fontFiles();
    step(0.36f);
    mixerAndAnimations();
    tables();
    step(0.40f);
    long pak = sounds(0.40f, 0.98f);
    resources();
    writeFile(p.outDir + "/ui/assets.json", assets.dump());
    return pak;
  }
};

long fileSize(const std::string& path) {
  FILE* f = std::fopen(path.c_str(), "rb");
  if (!f) return -1;
  std::fseek(f, 0, SEEK_END);
  long n = std::ftell(f);
  std::fclose(f);
  return n;
}

}  // namespace

bool Prepare::ready(const std::string& outDir) {
  FILE* f = std::fopen((outDir + "/pret.txt").c_str(), "r");
  if (!f) return false;
  int format = 0;
  long pak = 0;
  int n = std::fscanf(f, "format %d sons %ld", &format, &pak);
  std::fclose(f);
  return n == 2 && format == kFormat && fileSize(outDir + "/audio.pak") == pak;
}

void Prepare::forget(const std::string& outDir) { std::remove((outDir + "/pret.txt").c_str()); }

void Prepare::run() {
  if (progress) progress(0);
  auto say = [&](const std::string& s) { if (log) log(s); };
  forget(outDir);
  Apks apks = findApks(apkDir, say);
  const int64_t space = freeSpace ? freeSpace() : -1;
  if (space >= 0 && space < kNeeded - std::max(0l, fileSize(outDir + "/audio.pak")))
    throw ImportError(ImportError::NoSpace, std::to_string((kNeeded + 1048575) / 1048576));
  for (const char* d : {"", "/bulle", "/ui", "/ui/textures", "/ui/sprites", "/ui/fonts", "/texts"}) mkdir((outDir + d).c_str(), 0777);
  Converter c(*this, apks);
  long pak = c.run();
  writeFile(outDir + "/pret.txt", "format " + std::to_string(kFormat) + " sons " + std::to_string(pak) + "\n");
  if (progress) progress(1);
}

}  // namespace reigns
