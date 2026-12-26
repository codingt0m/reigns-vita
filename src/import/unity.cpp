#include "import/unity.h"

#include <algorithm>
#include <cstring>

#include "import/layouts.h"

namespace reigns {

namespace {

[[noreturn]] void bad(const char* what) { throw ImportError(ImportError::Damaged, what); }

struct Cursor {
  const std::string& d;
  size_t p = 0;
  bool big = false;
  void need(size_t n) const { if (n > d.size() - p) bad("structure inattendue"); }
  template <class T> T num() {
    need(sizeof(T));
    uint8_t b[sizeof(T)];
    std::memcpy(b, &d[p], sizeof(T));
    if (big) std::reverse(b, b + sizeof(T));
    p += sizeof(T);
    T v;
    std::memcpy(&v, b, sizeof(T));
    return v;
  }
  std::string cstr() {
    size_t e = d.find('\0', p);
    if (e == std::string::npos) bad("chaîne sans fin");
    std::string s = d.substr(p, e - p);
    p = e + 1;
    return s;
  }
  void skip(size_t n) { need(n); p += n; }
  void align(size_t a = 4) { p = (p + a - 1) / a * a; if (p > d.size()) p = d.size(); }
};

std::string lz4Block(const std::string& in, size_t size) {
  std::string out;
  out.resize(size);
  const uint8_t *s = (const uint8_t*)in.data(), *se = s + in.size();
  uint8_t *o = (uint8_t*)&out[0], *ob = o, *oe = o + size;
  while (s < se) {
    unsigned token = *s++;
    size_t lit = token >> 4;
    if (lit == 15) { uint8_t b; do { if (s >= se) bad("LZ4"); b = *s++; lit += b; } while (b == 255); }
    if (lit > (size_t)(se - s) || lit > (size_t)(oe - o)) bad("LZ4");
    std::memcpy(o, s, lit);
    o += lit;
    s += lit;
    if (s >= se) break;
    if (se - s < 2) bad("LZ4");
    size_t dist = s[0] | s[1] << 8;
    s += 2;
    size_t len = token & 15;
    if (len == 15) { uint8_t b; do { if (s >= se) bad("LZ4"); b = *s++; len += b; } while (b == 255); }
    len += 4;
    if (!dist || dist > (size_t)(o - ob) || len > (size_t)(oe - o)) bad("LZ4");
    if (dist >= len) { std::memcpy(o, o - dist, len); o += len; }
    else for (const uint8_t* m = o - dist; len--;) *o++ = *m++;
  }
  if (o != oe) bad("LZ4");
  return out;
}

std::string unpack(const std::string& in, size_t size, int method) {
  if (method == 0) return in;
  if (method == 2 || method == 3) return lz4Block(in, size);
  bad("compression non prise en charge");
}

class BundleFile : public Source {
 public:
  BundleFile(std::shared_ptr<Bundle> b, uint64_t off, uint64_t size) : b_(std::move(b)), off_(off), size_(size) {}
  uint64_t size() const override { return size_; }
  void read(uint64_t off, void* dst, size_t n) override {
    if (off > size_ || n > size_ - off) bad("lecture hors limites");
    b_->read(off_ + off, dst, n);
  }
 private:
  std::shared_ptr<Bundle> b_;
  uint64_t off_, size_;
};

}  // namespace

// ---------------------------------------------------------------- UnityFS
std::shared_ptr<Bundle> Bundle::open(SourcePtr src) {
  std::string head = src->bytes(0, (size_t)std::min<uint64_t>(src->size(), 256));
  Cursor c{head};
  c.big = true;
  if (c.cstr() != "UnityFS") bad("paquet UnityFS attendu");
  uint32_t version = c.num<uint32_t>();
  c.cstr();
  c.cstr();
  c.num<uint64_t>();
  uint32_t packed = c.num<uint32_t>(), size = c.num<uint32_t>(), flags = c.num<uint32_t>();
  if (version >= 7) c.align(16);
  if (flags & 0x80) bad("table des blocs en fin de fichier");
  uint64_t at = c.p;
  std::string info = unpack(src->bytes(at, packed), size, flags & 0x3f);
  at += packed;
  if (flags & 0x200) at = (at + 15) / 16 * 16;
  auto b = std::make_shared<Bundle>();
  b->src_ = src;
  Cursor i{info};
  i.big = true;
  i.skip(16);
  int32_t blocks = i.num<int32_t>();
  uint64_t dst = 0;
  for (int32_t k = 0; k < blocks; k++) {
    Block bl;
    bl.size = i.num<uint32_t>();
    bl.packed = i.num<uint32_t>();
    bl.flags = i.num<uint16_t>();
    bl.src = at;
    bl.dst = dst;
    at += bl.packed;
    dst += bl.size;
    b->blocks_.push_back(bl);
  }
  b->total_ = dst;
  int32_t files = i.num<int32_t>();
  for (int32_t k = 0; k < files; k++) {
    File f;
    f.off = i.num<uint64_t>();
    f.size = i.num<uint64_t>();
    i.num<uint32_t>();
    f.name = i.cstr();
    b->files_.push_back(f);
  }
  return b;
}

SourcePtr Bundle::file(const std::string& name) {
  for (auto& f : files_) if (f.name == name) return std::make_shared<BundleFile>(shared_from_this(), f.off, f.size);
  return nullptr;
}

const std::string& Bundle::block(size_t i) {
  auto it = cache_.find(i);
  if (it != cache_.end()) return it->second;
  if (recent_.size() >= 32) { cache_.erase(recent_.front()); recent_.erase(recent_.begin()); }
  recent_.push_back(i);
  const Block& b = blocks_[i];
  return cache_[i] = unpack(src_->bytes(b.src, b.packed), b.size, b.flags & 0x3f);
}

void Bundle::read(uint64_t off, void* dst, size_t n) {
  if (off > total_ || n > total_ - off) bad("lecture hors limites");
  auto it = std::upper_bound(blocks_.begin(), blocks_.end(), off, [](uint64_t v, const Block& b) { return v < b.dst; });
  size_t i = (size_t)(it - blocks_.begin()) - 1;
  uint8_t* o = (uint8_t*)dst;
  while (n) {
    const std::string& d = block(i);
    size_t in = (size_t)(off - blocks_[i].dst), k = std::min(n, d.size() - in);
    std::memcpy(o, &d[in], k);
    o += k; off += k; n -= k; i++;
  }
}

// ---------------------------------------------------------------- fichier d'objets
std::string ObjectFile::tagOf(const std::string& path) {
  std::string n = path.substr(path.find_last_of('/') + 1);
  if (n == "unity default resources") return "default";
  if (n == "unity_builtin_extra") return "builtin";
  return n;
}

std::shared_ptr<ObjectFile> ObjectFile::open(SourcePtr src, const std::string& tag) {
  std::string h = src->bytes(0, 48);
  Cursor c{h};
  c.big = true;
  c.skip(8);
  if (c.num<uint32_t>() != 22) bad("version de fichier Unity");
  c.skip(4);
  if (c.num<uint8_t>() != 0) bad("ordre des octets");
  c.skip(3);
  uint32_t metaSize = c.num<uint32_t>();
  c.skip(8);
  uint64_t dataOff = c.num<uint64_t>();
  std::string meta = src->bytes(48, metaSize);
  auto f = std::make_shared<ObjectFile>();
  f->src_ = src;
  f->tag = tag;
  Cursor m{meta};
  m.cstr();
  m.skip(4);
  if (m.num<uint8_t>()) bad("descriptions intégrées");
  std::vector<int> types((size_t)m.num<int32_t>());
  for (int& t : types) {
    t = m.num<int32_t>();
    m.skip(3);
    if (t == 114) m.skip(16);
    m.skip(16);
  }
  int32_t count = m.num<int32_t>();
  for (int32_t k = 0; k < count; k++) {
    m.align();
    Object o;
    o.id = m.num<int64_t>();
    o.off = dataOff + m.num<uint64_t>();
    o.size = m.num<uint32_t>();
    uint32_t t = m.num<uint32_t>();
    if (t >= types.size()) bad("type d'objet");
    o.classId = types[t];
    f->objects.push_back(o);
  }
  int32_t scripts = m.num<int32_t>();
  for (int32_t k = 0; k < scripts; k++) { m.skip(4); m.align(); m.skip(8); }
  int32_t ext = m.num<int32_t>();
  for (int32_t k = 0; k < ext; k++) { m.cstr(); m.skip(20); f->externals_.push_back(tagOf(m.cstr())); }
  return f;
}

std::string ObjectFile::keyOf(int fileId, int64_t pathId) const {
  if (!pathId) return "";
  if (fileId < 0 || fileId > (int)externals_.size()) bad("référence externe");
  return (fileId ? externals_[fileId - 1] : tag) + ":" + std::to_string(pathId);
}

// ---------------------------------------------------------------- objets décrits
namespace {

struct Field {
  std::string name;
  char type = 0;      // voir layouts.h
  size_t skip = 0;
  std::vector<Field> sub;
};

struct LayoutParser {
  const char* p;
  std::vector<Field> fields(char end) {
    std::vector<Field> out;
    for (;;) {
      while (*p == ' ') p++;
      if (*p == end) { if (end) p++; return out; }
      if (!*p) bad("description de format");
      Field f;
      if (*p == '_' && p[1] >= '0' && p[1] <= '9') {
        f.type = '_';
        p++;
        while (*p >= '0' && *p <= '9') f.skip = f.skip * 10 + (size_t)(*p++ - '0');
      } else if (*p == '~') {
        f.type = '~';
        p++;
      } else {
        while (*p && *p != ':') f.name += *p++;
        if (*p) p++;
        f.type = *p ? *p++ : 0;
        if (f.type == '{') f.sub = fields('}');
        else if (f.type == '[') f.sub = fields(']');
      }
      out.push_back(std::move(f));
    }
  }
};

const std::vector<Field>& layout(const char* name) {
  static std::map<std::string, std::vector<Field>> cache;
  auto it = cache.find(name);
  if (it != cache.end()) return it->second;
  const char* text = layoutText(name);
  if (!text) bad("classe non décrite");
  LayoutParser ps{text};
  return cache[name] = ps.fields(0);
}

struct ObjectReader {
  const ObjectFile& f;
  Cursor c;

  static Json number(double v) { Json j; j.type = Json::Number; j.n = v; return j; }

  // keep : conserver le texte lu (un champ sans nom est seulement sauté)
  Json value(const Field& x, bool keep) {
    Json j;
    switch (x.type) {
      case 'b': return number(c.num<int8_t>());
      case 'B': return number(c.num<uint8_t>());
      case 'h': return number(c.num<int16_t>());
      case 'H': return number(c.num<uint16_t>());
      case 'i': return number(c.num<int32_t>());
      case 'I': return number(c.num<uint32_t>());
      case 'q': return number((double)c.num<int64_t>());
      case 'Q': return number((double)c.num<uint64_t>());
      case 'f': return number(c.num<float>());
      case 'd': return number(c.num<double>());
      case '?': j.type = Json::Bool; j.b = c.num<uint8_t>() != 0; return j;
      case 's':
      case 'D': {
        uint32_t n = c.num<uint32_t>();
        c.need(n);
        j.type = Json::String;
        if (keep) j.s.assign(&c.d[c.p], n);
        c.p += n;
        return j;
      }
      case 'P': {
        int32_t file = c.num<int32_t>();
        j.s = f.keyOf(file, c.num<int64_t>());
        if (!j.s.empty()) j.type = Json::String;
        return j;
      }
      case '{': j.type = Json::Object; members(x.sub, j); return j;
      case '[': {
        uint32_t n = c.num<uint32_t>();
        j.type = Json::Array;
        if (x.sub.size() == 1 && x.sub[0].type == '_') {
          if (n > (c.d.size() - c.p) / x.sub[0].skip) bad("tableau");
          c.p += n * x.sub[0].skip;
          return j;
        }
        if (n > c.d.size() - c.p) bad("tableau");
        // un seul champ sans nom : liste de valeurs ; sinon, liste d'éléments à lire champ par champ
        bool plain = false;
        for (auto& s : x.sub) if (s.type != '_' && s.type != '~') { plain = s.name == "" || s.name == "data"; break; }
        for (uint32_t k = 0; k < n; k++) {
          Json e;
          for (auto& s : x.sub) {
            if (s.type == '_') c.skip(s.skip);
            else if (s.type == '~') c.align();
            else if (plain) e = value(s, keep);
            else value(s, false);
          }
          if (keep) j.a.push_back(std::move(e));
        }
        return j;
      }
    }
    bad("description de format");
  }

  void members(const std::vector<Field>& fs, Json& out) {
    for (auto& x : fs) {
      if (x.type == '_') c.skip(x.skip);
      else if (x.type == '~') c.align();
      else {
        Json v = value(x, !x.name.empty());
        if (!x.name.empty()) out.o[x.name] = std::move(v);
      }
    }
  }
};

}  // namespace

const char* layoutText(const std::string& name) {
  for (auto& l : kLayouts) if (name == l.name) return l.text;
  return nullptr;
}

Json ObjectFile::read(const Object& o, const char* name) {
  std::string d = src_->bytes(o.off, o.size);
  ObjectReader r{*this, Cursor{d}};
  Json j;
  j.type = Json::Object;
  r.members(layout(name), j);
  return j;
}

std::string ObjectFile::name(const Object& o) {
  uint32_t n = 0;
  if (o.size < 4) return "";
  src_->read(o.off, &n, 4);
  return n <= 256 && n <= o.size - 4 ? src_->bytes(o.off + 4, n) : "";
}

}  // namespace reigns
