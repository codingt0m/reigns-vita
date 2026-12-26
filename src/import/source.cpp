#include "import/source.h"

#include <cstdlib>
#include <cstring>

#include "third_party/stb/stb_image.h"

namespace reigns {

uint32_t crc32Update(uint32_t crc, const void* data, size_t n) {
  static uint32_t table[4][256];
  static bool ready = false;
  if (!ready) {
    for (uint32_t i = 0; i < 256; i++) {
      uint32_t c = i;
      for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
      table[0][i] = c;
    }
    for (int t = 1; t < 4; t++)
      for (int i = 0; i < 256; i++) table[t][i] = (table[t - 1][i] >> 8) ^ table[0][table[t - 1][i] & 255];
    ready = true;
  }
  const uint8_t* p = (const uint8_t*)data;
  crc = ~crc;
  for (; n >= 4; n -= 4, p += 4) {
    crc ^= (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
    crc = table[3][crc & 255] ^ table[2][(crc >> 8) & 255] ^ table[1][(crc >> 16) & 255] ^ table[0][crc >> 24];
  }
  while (n--) crc = table[0][(crc ^ *p++) & 255] ^ (crc >> 8);
  return ~crc;
}

std::string Source::bytes(uint64_t off, size_t n) {
  if (off > size() || n > size() - off) throw ImportError(ImportError::Damaged, "lecture hors limites");
  std::string s(n, '\0');
  if (n) read(off, &s[0], n);
  return s;
}

namespace {

class MemorySource : public Source {
 public:
  explicit MemorySource(std::string d) : d_(std::move(d)) {}
  uint64_t size() const override { return d_.size(); }
  void read(uint64_t off, void* dst, size_t n) override {
    if (off > d_.size() || n > d_.size() - off) throw ImportError(ImportError::Damaged, "lecture hors limites");
    std::memcpy(dst, d_.data() + off, n);
  }
 private:
  std::string d_;
};

class FileSource : public Source {
 public:
  FileSource(std::shared_ptr<FILE> f, uint64_t base, uint64_t size) : f_(std::move(f)), base_(base), size_(size) {}
  uint64_t size() const override { return size_; }
  void read(uint64_t off, void* dst, size_t n) override {
    if (off > size_ || n > size_ - off || std::fseek(f_.get(), (long)(base_ + off), SEEK_SET) ||
        std::fread(dst, 1, n, f_.get()) != n)
      throw ImportError(ImportError::Damaged, "lecture de l'APK impossible");
  }
 private:
  std::shared_ptr<FILE> f_;
  uint64_t base_, size_;
};

uint32_t le(const char* p, int n) {
  uint32_t v = 0;
  for (int i = 0; i < n; i++) v |= (uint32_t)(uint8_t)p[i] << (8 * i);
  return v;
}

}  // namespace

SourcePtr memorySource(std::string data) { return std::make_shared<MemorySource>(std::move(data)); }

std::shared_ptr<Zip> Zip::open(const std::string& path) {
  FILE* f = std::fopen(path.c_str(), "rb");
  if (!f) return nullptr;
  auto z = std::make_shared<Zip>();
  z->file_.reset(f, std::fclose);
  std::fseek(f, 0, SEEK_END);
  z->fileSize_ = (uint64_t)std::ftell(f);
  try {
    FileSource s(z->file_, 0, z->fileSize_);
    // fin du répertoire central : dans les 64 derniers Ko (commentaire possible)
    size_t tailSize = (size_t)std::min<uint64_t>(z->fileSize_, 65557);
    std::string tail = s.bytes(z->fileSize_ - tailSize, tailSize);
    size_t at = tail.rfind("PK\5\6");
    if (at == std::string::npos || tail.size() - at < 22) return nullptr;
    uint32_t count = le(&tail[at + 10], 2), dirSize = le(&tail[at + 12], 4), dirOff = le(&tail[at + 16], 4);
    std::string dir = s.bytes(dirOff, dirSize);
    size_t p = 0;
    for (uint32_t i = 0; i < count; i++) {
      if (p + 46 > dir.size() || std::memcmp(&dir[p], "PK\1\2", 4)) return nullptr;
      Entry e;
      e.method = (uint16_t)le(&dir[p + 10], 2);
      e.crc = le(&dir[p + 16], 4);
      e.packed = le(&dir[p + 20], 4);
      e.size = le(&dir[p + 24], 4);
      uint32_t nameLen = le(&dir[p + 28], 2), extra = le(&dir[p + 30], 2), comment = le(&dir[p + 32], 2);
      e.header = le(&dir[p + 42], 4);
      if (p + 46 + nameLen > dir.size()) return nullptr;
      e.name = dir.substr(p + 46, nameLen);
      z->entries_.push_back(e);
      p += 46 + nameLen + extra + comment;
    }
  } catch (const ImportError&) {
    return nullptr;  // copie incomplète ou autre format
  }
  return z;
}

const Zip::Entry* Zip::find(const std::string& name) const {
  for (auto& e : entries_) if (e.name == name) return &e;
  return nullptr;
}

SourcePtr Zip::source(const Entry& e) {
  FileSource whole(file_, 0, fileSize_);
  std::string h = whole.bytes(e.header, 30);
  if (std::memcmp(h.data(), "PK\3\4", 4)) throw ImportError(ImportError::Damaged, e.name);
  uint64_t data = (uint64_t)e.header + 30 + le(&h[26], 2) + le(&h[28], 2);
  if (e.method == 0) {
    if (data + e.size > fileSize_) throw ImportError(ImportError::Damaged, e.name);
    return std::make_shared<FileSource>(file_, data, e.size);
  }
  if (e.method != 8) throw ImportError(ImportError::Damaged, e.name);
  std::string packed = whole.bytes(data, e.packed);
  packed.append(16, '\0');  // stb_image lit un peu au delà de la fin du flux
  std::string out(e.size, '\0');
  int n = stbi_zlib_decode_noheader_buffer(&out[0], (int)out.size(), packed.data(), (int)packed.size());
  if (n != (int)e.size || crc32Update(0, out.data(), out.size()) != e.crc) throw ImportError(ImportError::Damaged, e.name);
  return memorySource(std::move(out));
}

}  // namespace reigns
