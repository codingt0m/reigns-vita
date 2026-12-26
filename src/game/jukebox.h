// Sons, musique et voix du jeu, sur le mixeur de engine/audio.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "core/game.h"
#include "engine/audio.h"
#include "engine/ui.h"

namespace reigns {

class Game;

class JukeBox {
 public:
  JukeBox(UiScene& ui, Audio& audio);
  UiScene& ui;
  Audio& audio;
  // 0 sfx, 1 ui, 2 ambient, 3 vo, 4 songs
  std::vector<int> sfxSources, uiSources, ambientSources, songSources, voSources;
  struct SFX { int type = 0, source = 0; std::vector<std::string> clips; bool loop = false; std::string lastclip; int lastsource = -1; };
  std::vector<SFX> samples;
  std::map<int, float> sourceVolume;  // volume de l'AudioSource dans la scène
  bool randomizeClip = false;
  void playSound(int type, int id = -1, float volume = 1.0f, bool fadeIn = false, float fadeInLength = 1.5f);
  void playClip(const std::string& resourcePath, bool duckMusic);
  void stopSound(int type);
  void fadeStopSound(int type, float len = 1.0f, bool duck = false, float duckLength = 2.5f);
  void stopSoundDuck(int type, bool duck, float duckLength);
  // paramètre exposé « duckMusic » = gain de sortie (MakeupGain) de l'effet
  // Duck Volume du groupe Vocals, -80 dB ou 0 dB, avec un fondu
  void duckMusic(bool duck, float len);
  int duckParam = -1;
  float duckFrom_ = 0, duckTo_ = 0, duckT_ = 0, duckLen_ = 0;
  bool duckLerp_ = false;
  void update(float dt);
  void defaultSnapshot(float t) { audio.transitionToSnapshot("Default", t); }

  // musique à quatre voix
  struct MusicP {
    std::string name;
    std::vector<Condition> conditions;
    int dynastyID = 0, maxphrase = 0, nbphrase = 0;
    bool smart = false;
    float overlap = 0;
    std::vector<std::string> samples[4];  // S, A, T, B
    std::string fallback[4];
  };
  struct Vox { int type = 0, var = 0, alt = 0; std::vector<int> speakers; float gain = 1; };
  std::vector<MusicP> musics;
  std::vector<Vox> voces;
  MusicP* curMusic = nullptr;
  int curDynastyId = 0;
  bool defineDynId = false, mixStarted = false;
  double nextStart = 0;
  float vocalT = 0;
  int volCeiling = 6, volFloor = 18;     // valeurs sérialisées
  float attenCeilVal = 100;
  Game* game = nullptr;
  void initMusic(Game& g);
  void gameMusic(bool forceRestart);
  void fadeOutMusic(float len);
  void musicUpdate();
  MusicP* getMusic();
  MusicP* musicByName(const std::string& n);
  // voix des personnages
  void speak(const std::string& text, int type, float pitch, float overlap, float gain);
  void speakUpdate(float dt);

 private:
  int groupIndex(const std::string& groupKey);
  std::vector<int>* sourcesFor(int s);
  int freeSource(std::vector<int>& l);
  struct Fade { int src; float from, to, t, dur; bool stopAtEnd; };
  std::vector<Fade> fades_;
  std::map<std::string, int> groupByName_;
  std::vector<std::shared_ptr<AudioClip>> speakQueue_;
  float speakWait_ = 0, speakPitch_ = 1, speakOverlap_ = 0, speakGain_ = 1;
  int speakAlt_ = 0;
};

}  // namespace reigns
