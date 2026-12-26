#include "import/audio_bank.h"

#include <cstring>

#include "import/source.h"

namespace reigns {

namespace {

[[noreturn]] void bad(const char* what) { throw ImportError(ImportError::Damaged, what); }

uint32_t u32(const std::string& d, size_t p) {
  if (p + 4 > d.size()) bad("banque de sons");
  uint32_t v;
  std::memcpy(&v, &d[p], 4);
  return v;
}

void put(std::string& s, uint64_t v, int n) { for (int i = 0; i < n; i++) s += (char)(v >> (8 * i)); }

// Somme de contrôle des pages Ogg (polynôme 0x04C11DB7, bits de poids fort d'abord)
uint32_t oggCrc(const std::string& s, size_t from) {
  static uint32_t t[256];
  if (!t[1])
    for (uint32_t i = 0; i < 256; i++) {
      uint32_t c = i << 24;
      for (int k = 0; k < 8; k++) c = c & 0x80000000u ? c << 1 ^ 0x04C11DB7u : c << 1;
      t[i] = c;
    }
  uint32_t c = 0;
  for (size_t i = from; i < s.size(); i++) c = c << 8 ^ t[(c >> 24 ^ (uint8_t)s[i]) & 255];
  return c;
}

struct OggWriter {
  std::string out, lacing, body;
  uint32_t page = 0;
  uint64_t granule = 0;
  void flush(bool last) {
    if (lacing.empty()) return;
    size_t at = out.size();
    out += "OggS";
    out += '\0';
    out += (char)((page == 0 ? 2 : 0) | (last ? 4 : 0));
    put(out, granule, 8);
    put(out, 1, 4);
    put(out, page++, 4);
    put(out, 0, 4);
    out += (char)lacing.size();
    out += lacing;
    out += body;
    uint32_t c = oggCrc(out, at);
    std::memcpy(&out[at + 22], &c, 4);
    lacing.clear();
    body.clear();
  }
  void packet(const char* p, size_t n, uint64_t endGranule) {
    size_t segs = n / 255 + 1;
    if (segs > 255) bad("paquet audio");
    if (lacing.size() + segs > 255 || body.size() > 8192) flush(false);
    lacing.append(segs - 1, (char)255);
    lacing += (char)(n % 255);
    body.append(p, n);
    granule = endGranule;
  }
};

}  // namespace

std::string VorbisSetups::find(uint32_t crc) const {
  for (size_t p = 0; p + 8 <= d_.size();) {
    uint32_t id = u32(d_, p), n = u32(d_, p + 4);
    if (id == crc && p + 8 + n <= d_.size()) return d_.substr(p + 8, n);
    p += 8 + n;
  }
  return "";
}

OggClip fsbToOgg(const std::string& b, const VorbisSetups& setups) {
  if (b.compare(0, 4, "FSB5") || u32(b, 4) != 1 || u32(b, 8) != 1 || u32(b, 24) != 15) bad("banque de sons");
  static const uint32_t rates[] = {4000, 8000, 11000, 11025, 16000, 22050, 24000, 32000, 44100, 48000, 96000};
  const uint32_t headers = u32(b, 12), names = u32(b, 16), size = u32(b, 20);
  uint64_t mode = u32(b, 60) | (uint64_t)u32(b, 64) << 32;
  OggClip clip;
  bool chunk = mode & 1;
  unsigned rate = (unsigned)(mode >> 1 & 15);
  if (rate > 10) bad("fréquence d'un son");
  clip.rate = rates[rate];
  clip.channels = (uint8_t)((mode >> 5 & 3) + 1);
  if (clip.channels > 2) bad("canaux d'un son");
  clip.frames = (uint32_t)(mode >> 34);
  uint32_t crc = 0;
  for (size_t p = 68; chunk;) {
    uint32_t h = u32(b, p);
    chunk = h & 1;
    uint32_t n = h >> 1 & 0xFFFFFF, type = h >> 25;
    p += 4;
    if (type == 1) clip.channels = (uint8_t)b.at(p);
    if (type == 2) clip.rate = u32(b, p);
    if (type == 11) crc = u32(b, p);
    p += n;
  }
  std::string setup = setups.find(crc);
  if (setup.empty()) bad("format d'un son inconnu");

  OggWriter w;
  std::string id("\1vorbis", 7);
  put(id, 0, 4);
  id += (char)clip.channels;
  put(id, clip.rate, 4);
  put(id, 0, 12);
  id += (char)0xB8;  // blocs de 256 et 2048 échantillons
  id += '\1';
  w.packet(id.data(), id.size(), 0);
  w.flush(false);
  std::string comment("\3vorbis", 7);
  put(comment, 0, 8);
  comment += '\1';
  w.packet(comment.data(), comment.size(), 0);
  w.packet(setup.data(), setup.size(), 0);
  w.flush(false);

  size_t p = 60 + (size_t)headers + names, end = p + size;
  if (end > b.size()) bad("banque de sons");
  uint64_t pos = 0;
  uint32_t prev = 0;
  while (p + 2 <= end) {
    size_t n = (uint8_t)b[p] | (size_t)(uint8_t)b[p + 1] << 8;
    if (n == 0 || n == 0xFFFF) break;
    p += 2;
    if (p + n > end) bad("banque de sons");
    uint32_t block = b[p] & 2 ? 2048 : 256;  // bit de mode : bloc court ou long
    if (prev) pos += (prev + block) / 4;
    prev = block;
    w.packet(&b[p], n, pos < clip.frames ? pos : clip.frames);
    p += n;
  }
  w.granule = clip.frames;
  w.flush(true);
  clip.ogg = std::move(w.out);
  return clip;
}

}  // namespace reigns
