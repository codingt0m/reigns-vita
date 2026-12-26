#include "game/jukebox.h"

#include <algorithm>
#include <cmath>

#include "core/net.h"

namespace reigns {

JukeBox::JukeBox(UiScene& u, Audio& a) : ui(u), audio(a) {
  Component* jb = nullptr;
  for (auto& c : ui.comps) if (c->type == "JukeBox") { jb = c.get(); break; }
  if (!jb) return;
  const Json& d = *jb->data;
  // ---- mixeur (AudioMixerController) : groupes, paramètres, snapshots
  const Json& mix = ui.assets->info(d["MasterMix"].str());
  const Json& mc = mix["m_MixerConstant"];
  std::vector<std::string> names;
  {
    std::string cur;
    for (size_t k = 0; k < mc["groupNameBuffer"].size(); k++) {
      int ch = mc["groupNameBuffer"][k].i();
      if (ch == 0) { if (!cur.empty()) names.push_back(cur); cur.clear(); }
      else cur += (char)ch;
    }
  }
  for (size_t g = 0; g < mc["groups"].size(); g++) {
    Audio::Group gr;
    gr.name = g < names.size() ? names[g] : "";
    gr.parent = mc["groups"][g]["parentConstantIndex"].i();
    gr.volParam = mc["groups"][g]["volumeIndex"].i();
    audio.groups.push_back(gr);
    groupByName_[gr.name] = (int)g;
  }
  std::vector<std::string> snapNames;
  {
    std::string cur;
    for (size_t k = 0; k < mc["snapshotNameBuffer"].size(); k++) {
      int ch = mc["snapshotNameBuffer"][k].i();
      if (ch == 0) { if (!cur.empty()) snapNames.push_back(cur); cur.clear(); }
      else cur += (char)ch;
    }
  }
  for (size_t sn = 0; sn < mc["snapshots"].size(); sn++) {
    std::vector<float> v;
    for (size_t k = 0; k < mc["snapshots"][sn]["values"].size(); k++) v.push_back(mc["snapshots"][sn]["values"][k].f());
    audio.snapshots.push_back(v);
    if (sn < snapNames.size()) audio.snapshotIndex[snapNames[sn]] = (int)sn;
  }
  // effets Duck Volume (type -5) : gain de sortie (5e paramètre, MakeupGain) appliqué au groupe ; c'est le
  // paramètre exposé « duckMusic » que pilote duckMusic()
  for (size_t e = 0; e < mc["effects"].size(); e++) {
    const Json& ef = mc["effects"][e];
    int gi = ef["groupConstantIndex"].i();
    if (ef["type"].i() == -5 && ef["parameterIndices"].size() >= 5 && gi >= 0 && gi < (int)audio.groups.size())
      audio.groups[gi].gainParam = ef["parameterIndices"][4].i();
  }
  for (size_t k = 0; k < mc["exposedParameterNames"].size() && k < mc["exposedParameterIndices"].size(); k++)
    if (mc["exposedParameterNames"][k].i() == 300550208)  // CRC32("duckMusic")
      duckParam = mc["exposedParameterIndices"][k].i();
  if (!audio.snapshots.empty()) {
    audio.params = audio.snapshots[0];
    audio.paramTo = audio.paramFrom = audio.params;
  }
  // ---- sources (AudioSource de la scène)
  auto load = [&](const char* field, std::vector<int>& out) {
    for (size_t k = 0; k < d[field].size(); k++) {
      const Json& as = ui.json[d[field][k].str()];
      int id = audio.newSource(groupIndex(as["OutputAudioMixerGroup"].str()));
      AudioSourceState& s = audio.src(id);
      s.volume = as["m_Volume"].f(1);
      s.pan = as["Pan2D"].f();
      s.pitch = as["m_Pitch"].f(1);
      s.loop = as["Loop"].flag();
      sourceVolume[id] = s.volume;
      out.push_back(id);
    }
  };
  load("sfxSources", sfxSources);
  load("uiSources", uiSources);
  load("ambientSources", ambientSources);
  load("songSources", songSources);
  load("voSources", voSources);
  // ---- table des sons
  for (size_t k = 0; k < d["samples"].size(); k++) {
    const Json& sm = d["samples"][k];
    SFX s;
    s.type = sm["type"].i();
    s.source = sm["source"].i();
    s.loop = sm["loop"].flag();
    for (size_t c = 0; c < sm["clips"].size(); c++) s.clips.push_back(sm["clips"][c].isNull() ? "" : sm["clips"][c].str());
    samples.push_back(s);
  }
}

int JukeBox::groupIndex(const std::string& groupKey) {
  const std::string& n = ui.assets->info(groupKey)["m_Name"].str();
  auto it = groupByName_.find(n);
  return it == groupByName_.end() ? 0 : it->second;
}

std::vector<int>* JukeBox::sourcesFor(int s) {
  switch (s) {
    case 1: return &uiSources;
    case 2: return &ambientSources;
    case 4: return &songSources;
    case 3: return &voSources;
    default: return &sfxSources;
  }
}

int JukeBox::freeSource(std::vector<int>& l) {  // première libre, sinon la première
  for (int id : l) if (!audio.isPlaying(id)) return id;
  return l.empty() ? -1 : l[0];
}

void JukeBox::playSound(int type, int id, float volume, bool fadeIn, float fadeInLength) {
  SFX* s = nullptr;
  for (auto& x : samples) if (x.type == type) { s = &x; break; }
  if (!s || s->clips.empty()) return;
  std::vector<int>* l = sourcesFor(s->source);
  int src = freeSource(*l);
  if (src < 0) return;
  std::string clip;
  if (id >= 0 && id < (int)s->clips.size()) clip = s->clips[id];
  else {
    // tirage au hasard en évitant le dernier clip joué si plusieurs sont disponibles
    std::vector<std::string> cand = s->clips;
    if (cand.size() >= 2) {
      auto it = std::find(cand.begin(), cand.end(), s->lastclip);
      if (it != cand.end()) cand.erase(it);
    }
    clip = cand[globalRandom().range(0, (int)cand.size())];
  }
  s->lastclip = clip;
  s->lastsource = src;
  std::shared_ptr<AudioClip> c = audio.clip(clip);
  if (!c) return;
  audio.lock();
  AudioSourceState& st = audio.src(src);
  st.clip = c;  // sous audio.lock()
  st.loop = s->loop;
  float base = sourceVolume[src] * volume;
  st.volume = fadeIn ? 0.0f : base;
  audio.unlock();
  audio.play(src);
  if (fadeIn) fades_.push_back({src, 0.0f, base, 0, fadeInLength, false});
}

void JukeBox::playClip(const std::string& resourcePath, bool) {
  std::string key = ui.assets->resource(resourcePath, "AudioClip");
  std::shared_ptr<AudioClip> c = audio.clip(key);
  if (!c) return;
  int src = freeSource(sfxSources);
  if (src < 0) return;
  audio.lock();
  audio.setClip(src, c);
  audio.src(src).loop = false;
  audio.src(src).volume = sourceVolume[src];
  audio.unlock();
  audio.play(src);
}

void JukeBox::stopSound(int type) {
  for (auto& x : samples)
    if (x.type == type && x.lastsource >= 0) audio.stop(x.lastsource);
}

void JukeBox::duckMusic(bool duck, float len) {
  if (duckParam < 0) return;
  float cur = duckParam < (int)audio.exposed.size() && !std::isnan(audio.exposed[duckParam]) ? audio.exposed[duckParam]
                                                                                              : audio.params[duckParam];
  float target = duck ? -80.0f : 0.0f;
  if (len < 0.001f) { duckLerp_ = false; audio.setExposed(duckParam, target); return; }
  duckFrom_ = cur; duckTo_ = target; duckT_ = 0; duckLen_ = len; duckLerp_ = true;  // StartCoroutine
}

void JukeBox::stopSoundDuck(int type, bool duck, float duckLength) {
  if (duck) duckMusic(false, duckLength);
  stopSound(type);
}

void JukeBox::fadeStopSound(int type, float len, bool duck, float duckLength) {
  if (duck) duckMusic(false, duckLength);
  for (auto& x : samples)
    if (x.type == type && x.lastsource >= 0) fades_.push_back({x.lastsource, audio.src(x.lastsource).volume, 0.0f, 0, len, true});
}

void JukeBox::update(float dt) {
  audio.update(dt);
  if (duckLerp_) {  // t = temps / durée, smootherstep t³(t(6t-15)+10)
    duckT_ += dt;
    float t = duckT_ / duckLen_;
    float k = t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
    if (k >= 1.0f) { k = 1.0f; duckLerp_ = false; }
    if (k < 0.0f) k = 0.0f;
    audio.setExposed(duckParam, duckFrom_ + (duckTo_ - duckFrom_) * k);
  }
  musicUpdate();
  speakUpdate(dt);
  for (auto it = fades_.begin(); it != fades_.end();) {
    it->t += dt;
    float k = it->dur > 0 ? std::min(1.0f, it->t / it->dur) : 1.0f;
    audio.lock();
    audio.src(it->src).volume = it->from + (it->to - it->from) * k;
    audio.unlock();
    if (k >= 1) {
      if (it->stopAtEnd) audio.stop(it->src);
      it = fades_.erase(it);
    } else ++it;
  }
}

}  // namespace reigns

namespace reigns {
// ---------------------------------------------------------------- musique
void JukeBox::initMusic(Game& g) {
  game = &g;
  Component* jb = nullptr;
  for (auto& c : ui.comps) if (c->type == "JukeBox") { jb = c.get(); break; }
  if (!jb) return;
  const Json& d = *jb->data;
  // échantillons sérialisés par nom de musique
  std::map<std::string, const Json*> byName;
  for (size_t k = 0; k < d["musics"].size(); k++) byName[d["musics"][k]["name"].str()] = &d["musics"][k];
  // table texts/music (name;conditions;dynastyID;length;overlap)
  std::vector<std::string> rows = g.tableRows("music");
  for (size_t r = 1; r < rows.size(); r++) {
    std::vector<std::string> c = split(rows[r], ';');
    if (c.size() < 5 || c[0].empty()) continue;
    MusicP m;
    m.name = c[0];
    m.conditions = g.parseConditions(c[1]);
    tryParseInt(c[2], m.dynastyID);
    int len = 0;
    if (tryParseInt(c[3], len)) { m.maxphrase = len; m.smart = true; }
    float ov = 0;
    tryParseFloat(c[4], ov);
    m.overlap = ov;
    auto it = byName.find(m.name);
    if (it != byName.end()) {
      const Json& j = *it->second;
      const char* lists[4] = {"SSamples", "ASamples", "TSamples", "BSamples"};
      const char* fbs[4] = {"SFallback", "AFallback", "TFallback", "BFallback"};
      for (int v = 0; v < 4; v++) {
        for (size_t k = 0; k < j[lists[v]].size(); k++) m.samples[v].push_back(j[lists[v]][k].str());
        m.fallback[v] = j[fbs[v]].str();
      }
    }
    musics.push_back(m);
  }
  // voix liées aux jauges
  for (size_t k = 0; k < d["voces"].size(); k++) {
    const Json& v = d["voces"][k];
    Vox x;
    x.type = v["type"].i();
    x.var = v["dataRef"]["var"].i();
    for (size_t s = 0; s < v["speakers"].size(); s++) {
      const Json& as = ui.json[v["speakers"][s].str()];
      int id = audio.newSource(groupIndex(as["OutputAudioMixerGroup"].str()));
      audio.src(id).volume = as["m_Volume"].f(1);
      audio.src(id).pan = as["Pan2D"].f();
      x.speakers.push_back(id);
    }
    voces.push_back(x);
  }
}

JukeBox::MusicP* JukeBox::musicByName(const std::string& n) {
  for (auto& m : musics) if (m.name == n) return &m;
  return nullptr;
}

JukeBox::MusicP* JukeBox::getMusic() {
  auto ok = [&](MusicP& m) { return game->testCond(m.conditions) && (m.maxphrase == 0 || m.nbphrase < m.maxphrase); };
  std::vector<MusicP*> l;
  // musiques « d… » (malédictions) prioritaires
  for (auto& m : musics) if (m.name.compare(0, 1, "d") == 0 && ok(m)) l.push_back(&m);
  if (l.empty())  // musiques spéciales (effets en cours), différentes de la musique courante
    for (auto& m : musics) if (m.smart && ok(m) && (!curMusic || m.name != curMusic->name)) l.push_back(&m);
  if (l.empty())  // musique de la dynastie
    for (auto& m : musics) if (!m.smart && m.dynastyID != 0 && (defineDynId || m.dynastyID == curDynastyId) && game->testCond(m.conditions)) l.push_back(&m);
  if (l.empty()) return curMusic;
  return l[globalRandom().range(0, (int)l.size())];
}

void JukeBox::gameMusic(bool forceRestart) {
  defineDynId = true;
  if (!mixStarted || forceRestart) {
    mixStarted = true;
    nextStart = audio.dspTime() + 0.5;
  }
}

void JukeBox::fadeOutMusic(float len) {  // extinction des voix
  for (auto& v : voces)
    for (int s : v.speakers) fades_.push_back({s, audio.src(s).volume, 0.0f, 0, len, true});
  mixStarted = false;
}

void JukeBox::musicUpdate() {
  if (!mixStarted || !game) return;
  double now = audio.dspTime();
  // atténuation des voix selon la jauge liée
  vocalT += 1.0f / 60.0f;
  if (vocalT >= 2.0f) {
    vocalT = 0;
    for (auto& v : voces) {
      float val = game->getFloat(v.var);
      float p = 1.0f - val / attenCeilVal;
      if (p < 0) p = 0;
      float db = -((float)volCeiling + p * p * p * (float)(volFloor - volCeiling));
      v.gain = std::pow(10.0f, db / 20.0f);
    }
  }
  if (now < nextStart - 1.0) return;
  // choix de la musique, une phrase par voix (ou celle de la musique de repli)
  MusicP* m = getMusic();
  if (!m) return;
  if (defineDynId) { curDynastyId = m->dynastyID; defineDynId = false; }
  m->nbphrase++;
  curMusic = m;
  double phrase = 0;
  for (auto& v : voces) {
    int vi = v.type == 0 ? 0 : v.type == 1 ? 1 : v.type == 2 ? 3 : 2;
    MusicP* src = m;
    for (int guard = 0; guard < 4 && src && src->samples[vi].empty() && !src->fallback[vi].empty(); guard++)
      src = musicByName(src->fallback[vi]);
    if (!src || src->samples[vi].empty() || v.speakers.empty()) continue;
    const std::string& key = src->samples[vi][globalRandom().range(0, (int)src->samples[vi].size())];
    std::shared_ptr<AudioClip> c = audio.clip(key);
    if (!c) continue;
    int sp = v.speakers[v.alt % v.speakers.size()];
    v.alt++;
    audio.lock();
    audio.setClip(sp, c);
    audio.src(sp).loop = false;
    audio.src(sp).volume = v.gain;
    audio.unlock();
    audio.playScheduled(sp, nextStart);
    phrase = std::max(phrase, c->length());
  }
  if (phrase <= 0) phrase = 4;
  nextStart += phrase - m->overlap;
}

}  // namespace reigns

namespace reigns {
// ---------------------------------------------------------------- voix
// Durée visée = longueur du texte / 55 s ; des échantillons « VO/<type>/<nom> » tirés sans remise sont
// enchaînés (attente = durée du clip − voOverlap) en alternant les deux sources VO ; la hauteur passe par
// le paramètre « voPitch » du mixeur (ici : vitesse de lecture des sources VO).
static const char* kVoTypes[] = {"male1", "male2", "male3", "male4", "female1", "female2", "female3", "dragon",
                                 "bird", "ghost", "dog", "skeleton", "male6", "male5", "male7", "male8",
                                 "male9", "male10", "male11", "female4", "homunculus"};

void JukeBox::speak(const std::string& text, int type, float pitch, float overlap, float gain) {
  speakQueue_.clear();
  speakWait_ = 0.5f;  // WaitForSeconds(0.5) avant la première syllabe
  speakPitch_ = pitch;
  speakOverlap_ = overlap;
  speakGain_ = gain;
  if (type < 0 || type >= (int)(sizeof(kVoTypes) / sizeof(kVoTypes[0]))) return;
  Component* jb = nullptr;
  for (auto& c : ui.comps) if (c->type == "JukeBox") { jb = c.get(); break; }
  if (!jb) return;
  const Json& allvo = (*jb->data)["allvo"];
  const Json* vo = nullptr;
  for (size_t k = 0; k < allvo.size(); k++) if (allvo[k]["type"].i() == type) { vo = &allvo[k]; break; }
  if (!vo) return;
  std::vector<std::string> pool;
  for (size_t k = 0; k < (*vo)["samples"].size(); k++) pool.push_back((*vo)["samples"][k].str());
  float textLength = (float)netLength(text) / 55.0f, soundLength = 0;
  while (soundLength < textLength && !pool.empty()) {
    int i = globalRandom().range(0, (int)pool.size());
    std::string path = std::string("vo/") + kVoTypes[type] + "/" + pool[i];
    pool.erase(pool.begin() + i);
    std::shared_ptr<AudioClip> c = audio.clip(ui.assets->resource(path, "AudioClip"));
    if (!c) continue;
    speakQueue_.push_back(c);
    soundLength += (float)c->length() - overlap;
  }
}

void JukeBox::speakUpdate(float dt) {
  if (speakQueue_.empty()) return;
  speakWait_ -= dt;
  if (speakWait_ > 0) return;
  std::shared_ptr<AudioClip> c = speakQueue_.front();
  speakQueue_.erase(speakQueue_.begin());
  if (voSources.empty()) return;
  int src = voSources[speakAlt_ % voSources.size()];
  speakAlt_++;
  audio.lock();
  audio.setClip(src, c);
  audio.src(src).loop = false;
  audio.src(src).pitch = speakPitch_ > 0 ? speakPitch_ : 1.0f;
  audio.src(src).volume = sourceVolume[src] * speakGain_;
  audio.unlock();
  audio.play(src);
  speakWait_ = (float)c->length() / (speakPitch_ > 0 ? speakPitch_ : 1.0f) - speakOverlap_;
}
}  // namespace reigns
