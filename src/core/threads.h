// Répartition des fils sur les cœurs de la Vita : le jeu (logique + rendu) seul sur le cœur 0, le décodage
// audio sur le cœur 1, l'écriture de la sauvegarde sur le cœur 2, en priorité plus basse que le jeu.
#pragma once
#ifdef __vita__
#include <psp2/kernel/threadmgr.h>
#endif

namespace reigns {

inline void mainThreadSetup() {
#ifdef __vita__
  sceKernelChangeThreadCpuAffinityMask(sceKernelGetThreadId(), SCE_KERNEL_CPU_MASK_USER_0);
#endif
}

inline void workerThreadSetup(int core) {
#ifdef __vita__
  SceUID self = sceKernelGetThreadId();
  sceKernelChangeThreadCpuAffinityMask(self, core == 1 ? SCE_KERNEL_CPU_MASK_USER_1 : SCE_KERNEL_CPU_MASK_USER_2);
  sceKernelChangeThreadPriority(self, 0xB0);  // 176 : en dessous du fil principal (160 par défaut)
#else
  (void)core;
#endif
}

}  // namespace reigns
