// Mixeur audio : reproduit le sous-ensemble d'AudioSource / AudioMixer utilisé par le jeu.
// Sortie SDL 48 kHz stéréo ; clips OGG Vorbis lus dans data/audio.pak
// et décodés par stb_vorbis ; sources rééchantillonnées (interpolation linéaire), panoramique 2D, volume, boucle, départ
// programmé sur l'horloge audio (AudioSource.PlayScheduled / AudioSettings.dspTime), groupes du mixeur
// (volumes en dB hérités du parent), transitions de snapshots.
#pragma once
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <list>
#include <pthread.h>
#include <cstdint>
#include <cstdio>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace reigns {

// Le clip est décodé progressivement sur un fil dédié (Vita : un décodage complet et synchrone bloquait
// l'image plusieurs centaines de ms à chaque voix ou musique) ; sa longueur est connue dès l'ouverture.
struct AudioClip {
  std::string key, name;
  int channels = 1, rate = 44100;
  size_t total = 0;                    // images
  std::atomic<int16_t*> pcm{nullptr};  // entrelacé, alloué à la taille finale par le fil de décodage
  std::atomic<size_t> ready{0};        // images déjà décodées (0 tant que pcm est nul)
  ~AudioClip() { delete[] pcm.load(); }
  size_t bytes() const { return total * channels * sizeof(int16_t); }
  uint32_t pakOff = 0, pakSize = 0;    // emplacement dans data/audio.pak
  size_t frames() const { return total; }
  double length() const { return rate ? (double)total / rate : 0; }
};

struct AudioSourceState {
  std::shared_ptr<AudioClip> clip;
  double pos = 0;            // en images du clip
  bool playing = false, loop = false;
  float volume = 1, pan = 0, pitch = 1;
  int group = 0;
  int64_t startAt = -1;      // échantillon de sortie de départ (PlayScheduled), -1 = immédiat
  int64_t stopAt = -1;       // SetScheduledEndTime
};

class Audio {
 public:
  static const int kRate = 48000;
  bool init(const std::string& dataRoot);
  void shutdown();
  std::shared_ptr<AudioClip> clip(const std::string& key, const std::string& name = "");
  int newSource(int group);                  // AudioSource de la scène
  AudioSourceState& src(int id) { return sources_[id]; }
  void setClip(int id, std::shared_ptr<AudioClip> c);  // AudioSource.clip
  void play(int id);
  void playScheduled(int id, double dspTime);
  void stop(int id);
  bool isPlaying(int id);
  double dspTime();                          // AudioSettings.dspTime
  void lock();
  void unlock();
  // mixeur : groupes et paramètres (dB) ; snapshots = listes de valeurs de paramètres
  struct Group { std::string name; int parent = -1; int volParam = -1; int gainParam = -1; };  // gainParam : gain de sortie d'un effet du groupe (dB)
  std::vector<Group> groups;
  std::vector<float> params, paramFrom, paramTo;
  std::vector<std::vector<float>> snapshots;
  std::map<std::string, int> snapshotIndex;
  void transitionToSnapshot(const std::string& name, float t);
  // AudioMixer.SetFloat : un paramètre exposé fixé par script prime sur les snapshots (NaN = libre)
  std::vector<float> exposed;
  void setExposed(int index, float value) {
    lock();
    if (index >= 0) {
      if ((int)exposed.size() <= index) exposed.resize(index + 1, NAN);
      exposed[index] = value;
    }
    unlock();
  }
  void setParam(int index, float value) { lock(); if (index >= 0 && index < (int)params.size()) params[index] = paramTo[index] = value; unlock(); }
  float masterMusic = 1, masterSfx = 1, masterVo = 1;  // réglages joueur
  void update(float dt);                     // interpolation des snapshots (thread principal)
  void mix(float* out, int frames);          // appelé par SDL

 private:
  FILE* pak_ = nullptr;  // data/audio.pak, ouvert pendant toute la partie (lu par le fil de décodage)
  struct PakEntry { uint32_t off, size, frames, rate; uint8_t channels; };
  std::map<std::string, PakEntry> index_;  // clé -> entrée
  void openPak(const std::string& path);
  std::string readClip(const PakEntry& e);
  std::map<std::string, std::weak_ptr<AudioClip>> cache_;
  // clips décodés gardés en mémoire (les plus récents d'abord, plafond kKeepBytes)
  std::list<std::shared_ptr<AudioClip>> keep_;
  size_t keepBytes_ = 0;
  static const size_t kKeepBytes = 48u << 20;
  void touch(const std::shared_ptr<AudioClip>& c);
  // décodage en arrière-plan
  std::mutex decM_;
  std::condition_variable decCv_;
  std::list<std::shared_ptr<AudioClip>> decQueue_;
  pthread_t decTh_{};
  bool decStarted_ = false;
  static void* decodeEntry(void* self) { static_cast<Audio*>(self)->decodeLoop(); return nullptr; }
  bool decQuit_ = false;
  void decodeLoop();
  std::vector<float> gains_;
  std::vector<AudioSourceState> sources_;
  int64_t sampleClock_ = 0;
  unsigned dev_ = 0;
  float snapT_ = 0, snapDur_ = 0;
  float groupGain(int g) const;
};

}  // namespace reigns
