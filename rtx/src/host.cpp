#include "host.h"

#include "game_access.h"

namespace game {

uint8_t* g_guestBase = nullptr;

bool Valid(uint32_t va, uint32_t size) {
    const gta2rtx_host* host = gta2dx9::Host();
    return host && host->mem_valid && host->mem_valid(va, size);
}

uint32_t CallGuest(uint32_t va, uint32_t self, int n, const uint32_t* args) {
    const gta2rtx_host* host = gta2dx9::Host();
    return host && host->call_guest ? host->call_guest(va, self, n, args) : 0;
}

HWND MainWindow() {
    const gta2rtx_host* host = gta2dx9::Host();
    return host ? static_cast<HWND>(host->hwnd) : nullptr;
}

}  // namespace game

namespace gta2dx9 {
namespace {

gta2rtx_host g_host = {};
bool g_haveHost = false;

std::string Join(const char* dir, const char* leaf) {
    std::string path = dir ? dir : ".";
    for (char& c : path) {
        if (c == '/') c = '\\';
    }
    if (!path.empty() && path.back() != '\\') path += '\\';
    return path + leaf;
}

}  // namespace

const gta2rtx_host* Host() { return g_haveHost ? &g_host : nullptr; }

void SetHost(const gta2rtx_host* host) {
    g_host = *host;
    g_haveHost = true;
    game::g_guestBase = host->guest_base;
}

std::string RtxPath(const char* leaf) { return Join(g_host.rtx_dir, leaf); }
std::string LogPath(const char* leaf) { return Join(g_host.log_dir, leaf); }
std::string GameDataDir() { return Join(g_host.root_dir, "game\\data"); }

}  // namespace gta2dx9
