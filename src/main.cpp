// Point d'entrée sur PS Vita : préparation des données au premier lancement, puis boucle du jeu à 60 images/s.
#include <SDL2/SDL.h>
#include <psp2/appmgr.h>
#include <psp2/apputil.h>
#include <psp2/ctrl.h>
#include <psp2/io/devctl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/power.h>
#include <psp2/system_param.h>
#include <psp2/touch.h>
#include <vitaGL.h>

#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>

#include "core/achievements.h"
#include "core/game.h"
#include "core/save.h"
#include "core/threads.h"
#include "engine/assets.h"
#include "engine/audio.h"
#include "engine/gfx.h"
#include "engine/json.h"
#include "engine/text.h"
#include "engine/ui.h"
#include "game/install.h"
#include "game/jukebox.h"
#include "game/pres.h"
#include "game/trophies.h"
#include "import/prepare.h"

// Application non sécurisée : 256 Mo disponibles, on en réserve 192 pour le tas.
unsigned int _newlib_heap_size_user = 192 * 1024 * 1024;

namespace {

const int kScreenW = 960, kScreenH = 544;
const std::string kUserDir = "ux0:data/Reigns";          // APK, sauvegarde, journal
const std::string kDataDir = kUserDir + "/jeu";          // données préparées à partir de l'APK
const std::string kAppDir = "app0:/donnees";              // fichiers livrés avec le programme
const std::string kSavePath = kUserDir + "/save.json";

FILE* g_log = nullptr;

void note(const std::string& s) {
  if (!g_log) return;
  std::fprintf(g_log, "%6u ms  %s\n", SDL_GetTicks(), s.c_str());
  std::fflush(g_log);
}

// Langue de la console -> code de langue du jeu
std::string systemLanguage() {
  SceAppUtilInitParam init;
  SceAppUtilBootParam boot;
  std::memset(&init, 0, sizeof init);
  std::memset(&boot, 0, sizeof boot);
  sceAppUtilInit(&init, &boot);
  int id = 1;
  sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_LANG, &id);
  static const char* codes[] = {"jp", "en", "fr", "es", "de", "it", "en", "bp", "ru", "ko",
                                "tc", "sc", "en", "en", "en", "en", "en", "bp", "en", "tu"};
  return id >= 0 && id < 20 ? codes[id] : "en";
}

// Langue choisie dans les options du jeu, gardée dans la sauvegarde
std::string savedLanguage() {
  std::string s = reigns::readWholeFile(kSavePath);
  if (s.empty()) s = reigns::readWholeFile(kSavePath + ".tmp");
  return s.empty() ? "" : reigns::Json::parse(s)["prefs"]["language"].str();
}

int64_t freeSpace() {
  SceIoDevInfo info;
  std::memset(&info, 0, sizeof info);
  if (sceIoDevctl("ux0:", 0x3001, nullptr, 0, &info, sizeof info) < 0) return -1;
  return (int64_t)info.free_size;
}

unsigned readButtons() {  // stick gauche assimilé à la croix directionnelle
  SceCtrlData pad;
  sceCtrlPeekBufferPositive(0, &pad, 1);
  unsigned b = pad.buttons;
  if (pad.lx < 40) b |= SCE_CTRL_LEFT;
  if (pad.lx > 215) b |= SCE_CTRL_RIGHT;
  if (pad.ly < 40) b |= SCE_CTRL_UP;
  if (pad.ly > 215) b |= SCE_CTRL_DOWN;
  return b;
}

// Écran tactile avant (1920x1088 -> 960x544). On suit toujours le même doigt : un second doigt posé ou levé ne
// fait pas sauter la position ; si le doigt suivi se lève, le toucher est fini jusqu'à ce que tous soient levés.
void readTouch(reigns::Pres& pres) {
  static int tracked = -1;
  static bool waitAllUp = false;
  SceTouchData td;
  int n = sceTouchPeek(SCE_TOUCH_PORT_FRONT, &td, 1) >= 0 ? (int)td.reportNum : 0;
  const SceTouchReport* finger = nullptr;
  if (n <= 0) {
    tracked = -1;
    waitAllUp = false;
  } else if (!waitAllUp) {
    if (tracked < 0) tracked = td.report[0].id;
    for (int k = 0; k < n; k++) if (td.report[k].id == tracked) finger = &td.report[k];
    if (!finger) waitAllUp = true;
  }
  pres.touchDown = finger != nullptr;
  if (finger) {
    pres.touchX = finger->x * 0.5f;
    pres.touchY = kScreenH - finger->y * 0.5f;
  }
}

void readPad(reigns::Pres& pres) {
  static unsigned previous = 0;
  unsigned b = readButtons(), down = b & ~previous, up = previous & ~b;
  previous = b;
  pres.navHeld = ((b & SCE_CTRL_UP) ? 1u : 0u) | ((b & SCE_CTRL_DOWN) ? 2u : 0u) | ((b & SCE_CTRL_LEFT) ? 4u : 0u) |
                 ((b & SCE_CTRL_RIGHT) ? 8u : 0u);
  if (down & SCE_CTRL_LEFT) pres.keyLeftDown = true;
  if (up & SCE_CTRL_LEFT) pres.keyLeftUp = true;
  if (down & SCE_CTRL_RIGHT) pres.keyRightDown = true;
  if (up & SCE_CTRL_RIGHT) pres.keyRightUp = true;
  if (down & SCE_CTRL_CROSS) pres.keyConfirm = true;
  if (down & SCE_CTRL_CIRCLE) pres.keyCancel = true;
  if (down & SCE_CTRL_START) pres.keyMenu = true;
  if (down & SCE_CTRL_LTRIGGER) pres.keyTabPrev = true;
  if (down & SCE_CTRL_RTRIGGER) pres.keyTabNext = true;
}

void initVideo() {
  // vitaGL affiche par défaut son propre écran de démarrage jusqu'à la première image : remplacé par du noir.
  auto nothing = [](const vglSplashDetails*) -> GLboolean { return GL_TRUE; };
  vglSetupCustomSplashscreen(nothing, nothing, nothing, GL_TRUE);
  vglSetCustomSplashscreenHashColor(0, 0, 0, 0);
  vglInitExtended(0, kScreenW, kScreenH, 64 * 1024 * 1024, SCE_GXM_MULTISAMPLE_4X);
}

void connectSound(reigns::Pres& pres, reigns::JukeBox& box, reigns::Audio& audio) {
  pres.playSound = [&](int sfx, int variant) { box.playSound(sfx, variant); };
  pres.gameMusic = [&](bool restart) { box.gameMusic(restart); };
  pres.fadeOutMusic = [&](float len) { box.fadeOutMusic(len); };
  pres.playSoundFade = [&](int t, bool fade) { box.playSound(t, -1, 1.0f, fade); };
  pres.fadeStopSound = [&](int t) { box.fadeStopSound(t); };
  pres.stopSound = [&](int t) { box.stopSound(t); };
  pres.playSoundEx = [&](int t, bool fadeIn, bool duck, float duckLen, float vol) {
    box.playSound(t, -1, vol, fadeIn);
    if (duck) box.duckMusic(true, duckLen);
  };
  pres.stopSoundEx = [&](int t, bool duck, float duckLen) { box.stopSoundDuck(t, duck, duckLen); };
  pres.fadeStopSoundEx = [&](int t, float len, bool duck, float duckLen) { box.fadeStopSound(t, len, duck, duckLen); };
  pres.snapshot = [&](const std::string& n, float t) { audio.transitionToSnapshot(n, t); };
  pres.setMixerParam = [&](const char* g, float v) {
    for (auto& gr : audio.groups) if (gr.name == g) audio.setExposed(gr.volParam, v);
  };
  pres.speak = [&](const std::string& t, int ty, float p, float o, float g) { box.speak(t, ty, p, o, g); };
  pres.onEvent = [&](const reigns::GameEvent& e) {
    if (e.kind == reigns::GameEvent::Sound) box.playSound(e.a, e.b);
    else if (e.kind == reigns::GameEvent::EndSound) box.playClip(e.s, true);
  };
}

// Icône, fond et bouton de la bulle : ceux composés avec les dessins du jeu remplacent les dessins du paquet, dans
// la copie que lit l'écran d'accueil et dans le dossier de l'application (relu si la base de données est refaite).
void dressBubble() {
  int done = 0;
  for (const char* root : {"ur0:appmeta/RGNS00001/", "ux0:app/RGNS00001/sce_sys/"})
    for (const char* name : {"icon0.png", "bg.png", "startup.png"}) {
      const std::string image = reigns::readWholeFile(kDataDir + reigns::Prepare::kBubble + "/" + name);
      const std::string to = std::string(root) + (std::strcmp(name, "icon0.png") ? "livearea/contents/" : "") + name;
      FILE* f = image.empty() ? nullptr : std::fopen(to.c_str(), "r+b");  // seulement s'il existe déjà
      if (f) std::fclose(f);
      if (!f || !(f = std::fopen(to.c_str(), "wb"))) continue;
      if (std::fwrite(image.data(), 1, image.size(), f) == image.size()) done++;
      std::fclose(f);
    }
  note("bulle : " + std::to_string(done) + " images sur 6");
}

// Une partie, jusqu'au changement de langue ou à la réinitialisation, qui relancent le programme.
void play(reigns::Gfx& gfx, reigns::InstallScreen& screen, const std::string& systemLang) {
  auto step = [&](float progress, const char* what) {
    note(what);
    screen.loading(progress);
    vglSwapBuffers(GL_FALSE);
  };
  std::string lang = savedLanguage();
  if (lang.empty()) lang = systemLang;
  step(0.02f, "démarrage");
  reigns::Assets assets;
  auto unusable = [](const char* what) {
    note(what);
    reigns::Prepare::forget(kDataDir);  // refaites au prochain lancement
  };
  if (!assets.load(kDataDir, &gfx)) return unusable("données illisibles");
  step(0.15f, "dessins");
  reigns::TextEngine text;
  text.gfx = &gfx;
  text.assets = &assets;
  reigns::UiScene scene;
  scene.gfx = &gfx;
  scene.assets = &assets;
  scene.text = &text;
  const bool asia = lang == "jp" || lang == "ko" || lang == "sc" || lang == "tc";
  if (!scene.load(asia ? "ui/scene_reigns_mo_jp.json" : "ui/scene_reigns_mo.json"))
    return unusable("scène illisible");
  step(0.45f, "scène");
  scene.preloadPrefabs();
  step(0.55f, "préfabriqués");

  reigns::setCurrentCulture(reigns::NumberFormat::forLanguage(systemLang));  // séparateur décimal des tables du jeu
  reigns::globalRandom().initState((uint32_t)std::time(nullptr));
  reigns::Game game([](const std::string& name) { return reigns::readWholeFile(kDataDir + "/texts/" + name + ".txt"); });
  game.setLang(lang);
  step(0.75f, "textes");
  reigns::Audio audio;
  if (!audio.init(kDataDir)) note(std::string("audio indisponible : ") + SDL_GetError());
  reigns::JukeBox box(scene, audio);
  reigns::Pres pres(scene, game);
  pres.savePath = kSavePath;
  connectSound(pres, box, audio);
  box.initMusic(game);
  step(0.85f, "audio");
  pres.start();
  pres.loadOptions();
  step(1.0f, "partie");
  // la boîte de dialogue des trophées a besoin d'images échangées avec vglSwapBuffers(GL_TRUE)
  reigns::trophiesInit([&] { screen.loading(1.0f); vglSwapBuffers(GL_TRUE); }, g_log);
  // à chaque sauvegarde, et tout de suite pour ce que la partie reprise a déjà atteint
  pres.onSave = [&] { reigns::trophiesSync(reigns::earnedTrophies(game)); };
  pres.onSave();
  note("jeu lancé");

  const reigns::Color back{0.13725490868091583f, 0.0784313753247261f, 0.011764707043766975f, 1};  // fond de la caméra
  Uint32 last = SDL_GetTicks();
  while (!pres.restartRequested) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {}
    readTouch(pres);
    readPad(pres);
    Uint32 now = SDL_GetTicks();
    float dt = (now - last) / 1000.0f;
    if (dt > 0.1f) dt = 0.1f;
    last = now;
    pres.frame(dt);
    box.update(dt);
    scene.update(dt);
    gfx.beginFrame(back);
    scene.render();
    gfx.endFrame();
    vglSwapBuffers(GL_FALSE);
  }
  pres.flushSave();
  reigns::waitAsyncWrites();
  audio.shutdown();
  SDL_Quit();
  sceAppMgrLoadExec("app0:eboot.bin", nullptr, nullptr);
}

}  // namespace

int main() {
  reigns::mainThreadSetup();
  const std::string systemLang = systemLanguage();
  // fréquences maximales autorisées aux applications (333 MHz par défaut pour le processeur)
  scePowerSetArmClockFrequency(444);
  scePowerSetBusClockFrequency(222);
  scePowerSetGpuClockFrequency(222);
  scePowerSetGpuXbarClockFrequency(166);
  initVideo();
  if (SDL_Init(SDL_INIT_AUDIO | SDL_INIT_EVENTS) != 0) return 1;
  sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
  sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
  sceIoMkdir(kUserDir.c_str(), 0777);
  sceIoMkdir(kDataDir.c_str(), 0777);
  g_log = std::fopen((kUserDir + "/journal.txt").c_str(), "w");  // à joindre à un signalement
  note("Reigns Vita " REIGNS_VITA_VERSION ", langue " + systemLang);

  reigns::Gfx gfx;
  gfx.init(kScreenW, kScreenH);
  reigns::InstallScreen screen(gfx);
  screen.appDir = kAppDir;
  screen.userDir = kUserDir;
  screen.dataDir = kDataDir;
  screen.french = systemLang == "fr";
  screen.freeSpace = freeSpace;
  screen.log = note;
  screen.swap = [] { vglSwapBuffers(GL_FALSE); };
  screen.stayAwake = [] { sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT); };
  unsigned previous = ~0u;
  screen.waitButton = [&previous] {
    unsigned b = readButtons(), down = b & ~previous;
    previous = b;
    return down & SCE_CTRL_CROSS ? reigns::InstallScreen::Retry
         : down & SCE_CTRL_CIRCLE ? reigns::InstallScreen::Quit : reigns::InstallScreen::None;
  };
  if (screen.run()) {
    if (screen.prepared) dressBubble();
    play(gfx, screen, systemLang);
  }
  sceKernelExitProcess(0);
  return 0;
}
