cmake_minimum_required(VERSION 3.16)

if(NOT DEFINED ENV{VITASDK})
  message(FATAL_ERROR "VitaSDK introuvable : définir la variable d'environnement VITASDK (https://vitasdk.org)")
endif()
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "chaîne de compilation")
endif()
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "type de construction")
endif()

project(reigns_vita VERSION 1.1.1 LANGUAGES C CXX)
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)

set(VITA_APP_NAME "Reigns")
set(VITA_TITLEID "RGNS00001")
set(VITA_VERSION "01.11")
set(VITA_MKSFOEX_FLAGS "${VITA_MKSFOEX_FLAGS} -d ATTRIBUTE2=12")  # paquet à trophées

add_executable(reigns
  src/main.cpp
  src/core/achievements.cpp
  src/core/duel.cpp
  src/core/game.cpp
  src/core/net.cpp
  src/core/parse.cpp
  src/core/save.cpp
  src/engine/assets.cpp
  src/engine/audio.cpp
  src/engine/gfx.cpp
  src/engine/json.cpp
  src/engine/text.cpp
  src/engine/ui.cpp
  src/game/install.cpp
  src/game/jukebox.cpp
  src/game/nav.cpp
  src/game/pres.cpp
  src/game/specials.cpp
  src/game/stats.cpp
  src/game/trophies.cpp
  src/import/artwork.cpp
  src/import/audio_bank.cpp
  src/import/picture.cpp
  src/import/prepare.cpp
  src/import/source.cpp
  src/import/unity.cpp
)
set_target_properties(reigns PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_include_directories(reigns PRIVATE src)
target_compile_definitions(reigns PRIVATE PLATFORM_VITA=1 REIGNS_VITA_VERSION="${PROJECT_VERSION}")
# aucun chemin de la machine de construction dans le programme
target_compile_options(reigns PRIVATE "-ffile-prefix-map=${CMAKE_SOURCE_DIR}=.")
target_link_libraries(reigns SDL2 vitaGL vitashark SceShaccCgExt mathneon taihen_stub
  SceShaccCg_stub SceKernelDmacMgr_stub SceAppMgr_stub SceAppUtil_stub SceAudio_stub SceAudioIn_stub
  SceCtrl_stub SceTouch_stub SceHid_stub SceMotion_stub SceCommonDialog_stub SceGxm_stub
  SceDisplay_stub SceSysmodule_stub ScePower_stub SceIme_stub SceNpTrophy_stub m
  # libpthread entière : libstdc++ n'appelle pthread_cond_* et pthread_once que par références faibles, qui ne
  # tirent pas leur objet de l'archive (sinon adresse 0 au premier condition_variable::notify/wait)
  -Wl,--whole-archive pthread -Wl,--no-whole-archive
  "-Wl,-T,${CMAKE_SOURCE_DIR}/vita/reserve.ld")

vita_create_self(eboot.bin reigns UNSAFE)
vita_create_vpk(Reigns-Vita.vpk ${VITA_TITLEID} eboot.bin
  VERSION ${VITA_VERSION}
  NAME ${VITA_APP_NAME}
  FILE vita/sce_sys/icon0.png sce_sys/icon0.png
  FILE vita/sce_sys/livearea/contents/bg.png sce_sys/livearea/contents/bg.png
  FILE vita/sce_sys/livearea/contents/startup.png sce_sys/livearea/contents/startup.png
  FILE vita/sce_sys/livearea/contents/template.xml sce_sys/livearea/contents/template.xml
  FILE vita/trophees/TROPHY.TRP sce_sys/trophy/RGNS00001_00/TROPHY.TRP
  FILE donnees/fond.png donnees/fond.png
  FILE donnees/police.ttf donnees/police.ttf
  FILE donnees/vorbis-setup.bin donnees/vorbis-setup.bin
  FILE donnees/OFL.txt donnees/OFL.txt
  FILE LICENCES.md donnees/LICENCES.md
  FILE licences/GPL-3.0.txt donnees/licences/GPL-3.0.txt
  FILE licences/LGPL-3.0.txt donnees/licences/LGPL-3.0.txt
  FILE licences/LGPL-2.1.txt donnees/licences/LGPL-2.1.txt
)
