#include "engine/audio.h"
#include "core/threads.h"

#include <SDL2/SDL.h>

#include <cmath>
#include <cstring>

#include "third_party/stb/stb_vorbis.h"

namespace reigns {

static void sdlCallback(void* ud, Uint8* stream, int len) {
  Audio* a = (Audio*)ud;
  a->mix((float*)stream, len / (int)(sizeof(float) * 2));
}

void Audio::openPak(const std::string& path) {
  pak_ = std::fopen(path.c_str(), "rb");
  if (!pak_) { std::fprintf(stderr, "archive audio absente : %s\n", path.c_str()); return; }
  char magic[4];
  uint32_t count = 0;
  if (std::fread(magic, 1, 4, pak_) != 4 || std::memcmp(magic, "RPK2", 4) || std::fread(&count, 4, 1, pak_) != 1) {
    std::fprintf(stderr, "archive audio d'un ancien format : relancer tools/pack_audio.py\n");
    return;
  }
  for (uint32_t i = 0; i < count; i++) {
    uint16_t len = 0;
    uint8_t rec[17];
    if (std::fread(&len, 2, 1, pak_) != 1) return;
    std::string name(len, '\0');
    if (std::fread(&name[0], 1, len, pak_) != len || std::fread(rec, 1, 17, pak_) != 17) return;
    PakEntry e;
    std::memcpy(&e.off, rec, 4);
    std::memcpy(&e.size, rec + 4, 4);
    std::memcpy(&e.frames, rec + 8, 4);
    e.channels = rec[12];
    std::memcpy(&e.rate, rec + 13, 4);
    index_[name] = e;
  }
}

std::string Audio::readClip(const PakEntry& e) {
  if (!pak_ || std::fseek(pak_, (long)e.off, SEEK_SET)) return "";
  std::string data(e.size, '\0');
  if (std::fread(&data[0], 1, data.size(), pak_) != data.size()) return "";
  return data;
}

bool Audio::init(const std::string& dataRoot) {
  openPak(dataRoot + "/audio.pak");
  {
    // pile explicite : stb_vorbis alloue ses tampons de travail sur la pile (alloca)
    pthread_attr_t at;
    pthread_attr_init(&at);
    pthread_attr_setstacksize(&at, 1024 * 1024);
    decStarted_ = pthread_create(&decTh_, &at, &Audio::decodeEntry, this) == 0;
    pthread_attr_destroy(&at);
  }
  SDL_AudioSpec want, have;
  SDL_zero(want);
  want.freq = kRate;
  want.format = AUDIO_F32SYS;
  want.channels = 2;
  want.samples = 1024;
  want.callback = sdlCallback;
  want.userdata = this;
  dev_ = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
  if (!dev_) return false;
  SDL_PauseAudioDevice(dev_, 0);
  return true;
}

void Audio::shutdown() {
  if (dev_) SDL_CloseAudioDevice(dev_);
  dev_ = 0;
  if (decStarted_) {
    { std::lock_guard<std::mutex> lk(decM_); decQuit_ = true; }
    decCv_.notify_all();
    pthread_join(decTh_, nullptr);
    decStarted_ = false;
  }
  keep_.clear();
  keepBytes_ = 0;
  if (pak_) std::fclose(pak_);
  pak_ = nullptr;
  index_.clear();
}

void Audio::lock() { if (dev_) SDL_LockAudioDevice(dev_); }
void Audio::unlock() { if (dev_) SDL_UnlockAudioDevice(dev_); }

void Audio::touch(const std::shared_ptr<AudioClip>& c) {
  for (auto it = keep_.begin(); it != keep_.end(); ++it)
    if (*it == c) { keep_.splice(keep_.begin(), keep_, it); return; }
  keep_.push_front(c);
  keepBytes_ += c->bytes();
  while (keepBytes_ > kKeepBytes && keep_.size() > 1) {
    keepBytes_ -= keep_.back()->bytes();
    keep_.pop_back();  // encore joué ? la source garde sa référence
  }
}

std::shared_ptr<AudioClip> Audio::clip(const std::string& key, const std::string& name) {
  if (key.empty()) return nullptr;
  auto it = cache_.find(key);
  if (it != cache_.end())
    if (auto c = it->second.lock()) { touch(c); return c; }
  std::string file = key;
  for (char& ch : file) if (ch == ':') ch = '_';
  auto pe = index_.find(file);
  if (pe == index_.end() || !pe->second.frames || !pe->second.channels) return nullptr;
  // longueur connue par l'index ; lecture et décodage sur le fil dédié
  auto c = std::make_shared<AudioClip>();
  c->key = key;
  c->name = name;
  c->channels = pe->second.channels;
  c->rate = (int)pe->second.rate;
  c->total = pe->second.frames;
  c->pakOff = pe->second.off;
  c->pakSize = pe->second.size;
  cache_[key] = c;
  touch(c);
  {
    std::lock_guard<std::mutex> lk(decM_);
    decQueue_.push_back(c);
  }
  decCv_.notify_one();
  return c;
}

void Audio::decodeLoop() {
  workerThreadSetup(1);
  // tour à tour, un morceau de chaque clip en attente : une voix courte n'attend pas la fin d'une musique
  struct Job { std::shared_ptr<AudioClip> c; stb_vorbis* v; std::string ogg; };
  std::list<Job> jobs;
  std::list<std::shared_ptr<AudioClip>> pending;
  for (;;) {
    {
      std::unique_lock<std::mutex> lk(decM_);
      decCv_.wait(lk, [&] { return decQuit_ || !decQueue_.empty() || !jobs.empty(); });
      if (decQuit_) break;
      pending.splice(pending.end(), decQueue_);
    }
    for (auto& c : pending) {
      Job j{c, nullptr, readClip(PakEntry{c->pakOff, c->pakSize, 0, 0, 0})};
      int err = 0;
      if (!j.ogg.empty()) j.v = stb_vorbis_open_memory((const unsigned char*)j.ogg.data(), (int)j.ogg.size(), &err, nullptr);
      if (j.v) {
        int16_t* buf = new int16_t[(size_t)c->total * c->channels]();
        c->pcm.store(buf);
        jobs.push_back(std::move(j));
      }
      else c->ready = c->total;
    }
    pending.clear();
    for (auto it = jobs.begin(); it != jobs.end();) {
      AudioClip& c = *it->c;
      size_t at = c.ready.load();
      size_t want = std::min<size_t>(at ? 4096 : 1024, c.total - at);
      int n = want ? stb_vorbis_get_samples_short_interleaved(it->v, c.channels, c.pcm.load() + at * c.channels,
                                                              (int)(want * c.channels)) : 0;
      if (n > 0) c.ready.store(at + (size_t)n);
      if (n <= 0 || c.ready.load() >= c.total || it->c.use_count() <= 1) {
        stb_vorbis_close(it->v);
        c.ready.store(c.total);
        it = jobs.erase(it);
      } else ++it;
    }
  }
  for (auto& j : jobs) stb_vorbis_close(j.v);
}

int Audio::newSource(int group) {
  lock();
  sources_.emplace_back();
  sources_.back().group = group;
  int id = (int)sources_.size() - 1;
  unlock();
  return id;
}

void Audio::setClip(int id, std::shared_ptr<AudioClip> c) {
  // sous le verrou du mixeur : le fil audio lit s.clip pendant le mélange
  lock();
  sources_[id].clip.swap(c);
  unlock();
}  // l'ancien clip (c) est libéré ici, hors du verrou

void Audio::play(int id) {
  lock();
  AudioSourceState& s = sources_[id];
  s.pos = 0;
  s.playing = s.clip != nullptr;
  s.startAt = -1;
  s.stopAt = -1;
  unlock();
}

void Audio::playScheduled(int id, double t) {
  lock();
  AudioSourceState& s = sources_[id];
  s.pos = 0;
  s.playing = s.clip != nullptr;
  s.startAt = (int64_t)(t * kRate);
  s.stopAt = -1;
  unlock();
}

void Audio::stop(int id) {
  lock();
  sources_[id].playing = false;
  unlock();
}

bool Audio::isPlaying(int id) {
  lock();
  bool p = sources_[id].playing;
  unlock();
  return p;
}

double Audio::dspTime() {
  lock();
  double t = (double)sampleClock_ / kRate;
  unlock();
  return t;
}

void Audio::transitionToSnapshot(const std::string& name, float t) {
  auto it = snapshotIndex.find(name);
  if (it == snapshotIndex.end()) return;
  lock();
  paramFrom = params;
  paramTo = snapshots[it->second];
  if (paramTo.size() < params.size()) paramTo.resize(params.size(), 0);
  snapT_ = 0;
  snapDur_ = t;
  if (t <= 0) params = paramTo;
  unlock();
}

void Audio::update(float dt) {
  if (snapDur_ <= 0) return;
  lock();
  snapT_ += dt;
  float k = snapT_ / snapDur_;
  if (k >= 1) { k = 1; snapDur_ = 0; }
  for (size_t i = 0; i < params.size() && i < paramTo.size(); i++)
    params[i] = paramFrom[i] + (paramTo[i] - paramFrom[i]) * k;
  unlock();
}

float Audio::groupGain(int g) const {
  float db = 0;
  for (int k = g; k >= 0 && k < (int)groups.size(); k = groups[k].parent)
    if (groups[k].volParam >= 0 && groups[k].volParam < (int)params.size()) {
      int vp = groups[k].volParam;
      db += vp < (int)exposed.size() && !std::isnan(exposed[vp]) ? exposed[vp] : params[vp];
    }
  for (int k = g; k >= 0 && k < (int)groups.size(); k = groups[k].parent)
    if (groups[k].gainParam >= 0 && groups[k].gainParam < (int)params.size()) {
      int gp = groups[k].gainParam;
      db += gp < (int)exposed.size() && !std::isnan(exposed[gp]) ? exposed[gp] : params[gp];
    }
  return std::pow(10.0f, db / 20.0f);
}

void Audio::mix(float* out, int frames) {
  std::memset(out, 0, sizeof(float) * 2 * frames);
  std::vector<float>& gains = gains_;
  gains.resize(groups.size());
  for (size_t g = 0; g < groups.size(); g++) gains[g] = groupGain((int)g);
  for (auto& s : sources_) {
    if (!s.playing || !s.clip) continue;
    const AudioClip& c = *s.clip;
    const size_t ready = c.ready.load();
    const int16_t* pcm = c.pcm.load();
    if (!pcm) continue;  // pas encore alloué, ou clip illisible (ready = total sans tampon)
    double step = (double)c.rate / kRate * s.pitch;
    float g = s.volume * (s.group >= 0 && s.group < (int)gains.size() ? gains[s.group] : 1.0f);
    // panoramique 2D Unity (loi à puissance constante approchée par loi linéaire pondérée)
    float pl = s.pan <= 0 ? 1.0f : 1.0f - s.pan, pr = s.pan >= 0 ? 1.0f : 1.0f + s.pan;
    size_t nf = c.frames();
    for (int i = 0; i < frames; i++) {
      int64_t t = sampleClock_ + i;
      if (s.startAt >= 0 && t < s.startAt) continue;
      if (s.stopAt >= 0 && t >= s.stopAt) { s.playing = false; break; }
      size_t i0 = (size_t)s.pos;
      if (i0 >= nf) {
        if (s.loop) { s.pos = std::fmod(s.pos, (double)nf); i0 = (size_t)s.pos; }
        else { s.playing = false; break; }
      }
      float f = (float)(s.pos - (double)i0);
      size_t i1 = i0 + 1 < nf ? i0 + 1 : (s.loop ? 0 : i0);
      if (i0 >= ready || i1 >= ready) {
        // pas encore décodé : départ retardé d'un son immédiat ; un départ programmé garde sa synchronisation
        if (s.startAt >= 0) s.pos += step;
        continue;
      }
      float l, r;
      if (c.channels == 1) {
        l = r = (pcm[i0] * (1 - f) + pcm[i1] * f) / 32768.0f;
      } else {
        l = (pcm[i0 * 2] * (1 - f) + pcm[i1 * 2] * f) / 32768.0f;
        r = (pcm[i0 * 2 + 1] * (1 - f) + pcm[i1 * 2 + 1] * f) / 32768.0f;
      }
      out[i * 2] += l * g * pl;
      out[i * 2 + 1] += r * g * pr;
      s.pos += step;
    }
  }
  sampleClock_ += frames;
  for (int i = 0; i < frames * 2; i++) {
    float v = out[i];
    out[i] = v > 1 ? 1 : (v < -1 ? -1 : v);
  }
}

}  // namespace reigns
