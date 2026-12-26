#include "game/trophies.h"

#include <set>

#if defined(PLATFORM_VITA)
#include <psp2/common_dialog.h>
#include <psp2/io/stat.h>
#include <psp2/sysmodule.h>
#include <pthread.h>

#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <deque>
#include <mutex>

#include "core/threads.h"

// SceNpTrophy : pas d'en-tête dans le VitaSDK (liaison par SceNpTrophy_stub).
extern "C" {
typedef struct {
  int sdkVersion;
  SceCommonDialogParam commonParam;
  int context;
  int options;
  uint8_t reserved[128];
} SceNpTrophySetupDialogParam;
typedef struct { uint32_t bits[4]; } SceNpTrophyFlagArray;
int sceNpTrophyInit(void* opt);
int sceNpTrophyCreateContext(int* context, const char* commId, const void* commSign, uint64_t options);
int sceNpTrophySetupDialogInit(SceNpTrophySetupDialogParam* param);
SceCommonDialogStatus sceNpTrophySetupDialogGetStatus(void);
int sceNpTrophySetupDialogTerm(void);
int sceNpTrophyCreateHandle(int* handle);
int sceNpTrophyUnlockTrophy(int context, int handle, int id, int* platinumId);
int sceNpTrophyGetTrophyUnlockState(int context, int handle, SceNpTrophyFlagArray* flags, uint32_t* count);
}
#endif

namespace reigns {

#if defined(PLATFORM_VITA)
namespace {

// Identifiant du pack (RGNS00001_00), sans le suffixe, complété par des zéros.
const char kCommId[12] = "RGNS00001";
// NoTrpDrm ne vérifie pas la signature ; octets repris des portages de Rinnegatamante.
const uint8_t kCommSign[160] = {0xb9, 0xdd, 0xe1, 0x3b, 0x01, 0x00};
const int kAlreadyUnlocked = (int)0x8055160F;

struct Unlocker {
  int context = -1, handle = -1;
  std::mutex m;
  std::condition_variable cv;
  std::deque<int> queue;
  std::set<int> known;  // obtenus ou en file
  FILE* log = nullptr;

  // Fil à part : un déblocage prend du temps (écriture système), le jeu ne doit pas l'attendre.
  static void* entry(void* self) { workerThreadSetup(2); static_cast<Unlocker*>(self)->run(); return nullptr; }
  void run() {
    std::unique_lock<std::mutex> lk(m);
    for (;;) {
      cv.wait(lk, [&] { return !queue.empty(); });
      int id = queue.front();
      queue.pop_front();
      lk.unlock();
      int platinum = -1;
      int res = sceNpTrophyUnlockTrophy(context, handle, id, &platinum);
      lk.lock();
      if (res < 0 && res != kAlreadyUnlocked) known.erase(id);  // nouvel essai à la prochaine sauvegarde
      if (log) { std::fprintf(log, "trophée %d : 0x%08X\n", id, (unsigned)res); std::fflush(log); }
    }
  }
};
Unlocker* g_unlocker = nullptr;  // jamais détruit : le fil vit jusqu'à la fin du processus

}  // namespace

bool trophiesInit(const std::function<void()>& drawFrame, FILE* boot) {
  auto fail = [&](const char* what, int res) {
    if (boot) std::fprintf(boot, "trophées désactivés : %s 0x%08X\n", what, (unsigned)res);
    return false;
  };
  SceIoStat st;
  int res = sceIoGetstat("app0:sce_sys/trophy/RGNS00001_00/TROPHY.TRP", &st);
  if (res < 0) return fail("pack absent du VPK", res);
  sceSysmoduleLoadModule(SCE_SYSMODULE_NP_TROPHY);
  res = sceNpTrophyInit(nullptr);
  if (res < 0) return fail("sceNpTrophyInit", res);
  int context = -1;
  res = sceNpTrophyCreateContext(&context, kCommId, kCommSign, 0);
  if (res < 0) return fail("sceNpTrophyCreateContext (greffon NoTrpDrm ?)", res);

  SceCommonDialogConfigParam config;
  sceCommonDialogConfigParamInit(&config);
  sceCommonDialogSetConfigParam(&config);  // échoue sans conséquence si déjà fait
  SceNpTrophySetupDialogParam setup;
  std::memset(&setup, 0, sizeof setup);
  _sceCommonDialogSetMagicNumber(&setup.commonParam);
  setup.sdkVersion = PSP2_SDK_VERSION;
  setup.context = context;
  res = sceNpTrophySetupDialogInit(&setup);
  if (res < 0) return fail("sceNpTrophySetupDialogInit", res);
  while (sceNpTrophySetupDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_RUNNING) drawFrame();
  sceNpTrophySetupDialogTerm();

  int handle = -1;
  res = sceNpTrophyCreateHandle(&handle);
  if (res < 0) return fail("sceNpTrophyCreateHandle", res);
  SceNpTrophyFlagArray flags;
  std::memset(&flags, 0, sizeof flags);
  uint32_t count = 0;
  res = sceNpTrophyGetTrophyUnlockState(context, handle, &flags, &count);
  if (res < 0) return fail("sceNpTrophyGetTrophyUnlockState (NoTrpDrm ?)", res);

  Unlocker* u = new Unlocker;
  u->context = context;
  u->handle = handle;
  for (uint32_t i = 0; i < count && i < 128; i++)
    if (flags.bits[i >> 5] & (1u << (i & 31))) u->known.insert((int)i);
  if (boot) std::fprintf(boot, "trophées : %u, dont %u obtenus\n", (unsigned)count, (unsigned)u->known.size());
  u->log = boot;  // reste ouvert pendant toute la partie
  pthread_t th;
  pthread_attr_t at;
  pthread_attr_init(&at);
  pthread_attr_setstacksize(&at, 256 * 1024);
  pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
  int err = pthread_create(&th, &at, &Unlocker::entry, u);
  pthread_attr_destroy(&at);
  if (err) return fail("pthread_create", err);
  g_unlocker = u;
  return true;
}

void trophiesSync(const std::vector<int>& earned) {
  Unlocker* u = g_unlocker;
  if (!u) return;
  std::lock_guard<std::mutex> lk(u->m);
  for (int id : earned)
    if (u->known.insert(id).second) u->queue.push_back(id);
  if (!u->queue.empty()) u->cv.notify_one();
}

#else

bool trophiesInit(const std::function<void()>&, FILE*) { return false; }

void trophiesSync(const std::vector<int>&) {}

#endif

}  // namespace reigns
