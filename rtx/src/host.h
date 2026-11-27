// GTA 2 Recompiled: what gta2_rtx.dll knows of the port that loaded it.
//
// The original gta2dx9.dll sat in gta2.exe's folder and found everything beside
// itself. Here the port hands over its folders, its window and a way into the
// game's memory and code (src/render/gta2_rtx_api.h); this is where they are
// kept for the rest of the renderer.
#pragma once

#include <string>

#include "../../src/render/gta2_rtx_api.h"

namespace gta2dx9 {

const gta2rtx_host* Host();
void SetHost(const gta2rtx_host* host);

// <root>\rtx: gta2dx9.ini and the files the F4 menu saves, rtx.conf, the
// Remix runtime and its rtx-remix\ folder.
std::string RtxPath(const char* leaf);
// <root>\data: the log, the texture report, the light benchmark.
std::string LogPath(const char* leaf);
// <root>\game\data: the game's own .gmp / .sty files.
std::string GameDataDir();

}  // namespace gta2dx9
