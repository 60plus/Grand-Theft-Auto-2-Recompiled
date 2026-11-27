// gta2_rtx.dll: the RTX Remix renderer for GTA 2 Recompiled.
//
// A 64-bit port of gebdag/gta2-rtx-remix's gta2dx9.dll (dllmain.cpp there):
// the same world view, lights, sprites and F4 panel, driven by the port's
// gbh_* / Vid_* implementation through src/render/gta2_rtx_api.h instead of by
// gta2.exe loading it as d3ddll.dll. Every address the port passes is a guest
// address; game::Host turns it into a pointer into the guest memory block.
//
// What the original needed and this does not: the topmost present window and
// the renamed d3d9 bridge (the port has no DirectDraw device fighting over the
// window, and a 64-bit process uses Remix's x64 runtime directly), the frame
// limiter (the port paces the game), the code patches (the port's own hooks
// call in instead), the intro movie handling (the port decodes Bink itself and
// hands the frames over), and the DirectX 6 stand-in for plugins.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../engine/renderer.h"

#include "frame_limiter.h"
#include "game_access.h"
#include "gibs.h"
#include "host.h"
#include "hud_pass.h"
#include "live_geometry.h"
#include "log.h"
#include "plugin_draw.h"
#include "remix_api.h"
#include "remix_lights.h"
#include "settings.h"
#include "synthetic_lights.h"
#include "texture_store.h"
#include "time_of_day.h"
#include "world_view.h"

using gta2dx9::Log;

namespace {

gta2dx9::WorldView g_world;
bool g_up = false;            // init succeeded
bool g_worldTried = false;    // the world view has been asked to come up
char g_status[256] = "not started";

bool FileExists(const std::string& path) {
    const DWORD attributes = GetFileAttributesA(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

// Remix's newer GUI input method (Remix Plus 1.5) puts a topmost window of its
// own, RemixGuiInputSink, over the game and gives it the keyboard focus: in the
// 32-bit original the runtime ran in the bridge's own process, but here it is
// in the game's, and the game then gets no keys at all. The option cannot be
// changed at runtime, so it has to be in rtx.conf before the device exists;
// written there if a replaced rtx.conf has lost it (user.conf still wins).
void EnsureOldGuiInputMethod() {
    const std::string path = gta2dx9::RtxPath("rtx.conf");
    if (FILE* in = fopen(path.c_str(), "rb")) {
        std::string text;
        char buffer[4096];
        size_t got;
        while ((got = fread(buffer, 1, sizeof(buffer), in)) > 0) text.append(buffer, got);
        fclose(in);
        if (text.find("useNewGuiInputMethod") != std::string::npos) return;
    }
    if (FILE* out = fopen(path.c_str(), "ab")) {
        fputs("\n# GTA 2 Recompiled: keep the keyboard with the game (see rtx/package/rtx.conf)\n"
              "rtx.useNewGuiInputMethod = False\n",
              out);
        fclose(out);
        Log("rtx.conf: added rtx.useNewGuiInputMethod = False (the game gets no keys without it)");
    }
}

// gta2dx9.ini, as the original read it, less what does not apply here.
void LoadConfig() {
    const std::string iniPath = gta2dx9::RtxPath("gta2dx9.ini");
    const char* ini = iniPath.c_str();

    const int pitch = GetPrivateProfileIntA("camera", "pitch_tenths", -900, ini);
    const int fov = GetPrivateProfileIntA("camera", "fov_tenths", 400, ini);
    const bool gameTiles = GetPrivateProfileIntA("renderer", "use_game_tiles", 1, ini) != 0;
    // Always the game's window: nothing else owns it in the recomp.
    g_world.Configure(pitch / 10.0f, fov / 10.0f, gameTiles, gta2dx9::PresentWindow::GameWindow);
    // 0 x 0: the window's client area.
    g_world.SetRenderSize(GetPrivateProfileIntA("renderer", "render_width", 0, ini),
                          GetPrivateProfileIntA("renderer", "render_height", 0, ini));

    const int lift = GetPrivateProfileIntA(
        "renderer", "sprite_lift_thousandths",
        static_cast<int>(gta2dx9::kDefaultSpriteLift * 1000.0f + 0.5f), ini);
    gta2dx9::SetSpriteLift(lift / 1000.0f);
    gta2dx9::SetSpriteConform(GetPrivateProfileIntA("renderer", "sprite_conform", 1, ini) != 0);
    const int height = GetPrivateProfileIntA(
        "renderer", "sprite_height_thousandths",
        static_cast<int>(gta2dx9::kDefaultSpriteHeight * 1000.0f + 0.5f), ini);
    gta2dx9::SetSpriteHeight(height / 1000.0f);
    gta2dx9::SetSpriteRoll(
        GetPrivateProfileIntA("renderer", "sprite_roll_thousandths",
                              static_cast<int>(gta2dx9::kDefaultSpriteRoll * 1000.0f + 0.5f), ini) /
        1000.0f);
    // The port widens the game's view rectangle to its own ASPECT RATIO.
    gta2dx9::SetSpawnOffscreen(false);
    gta2dx9::SetBlood(GetPrivateProfileIntA("renderer", "blood", gta2dx9::kDefaultBlood ? 1 : 0, ini) != 0);
    gta2dx9::SetGibs(GetPrivateProfileIntA("renderer", "gibs", gta2dx9::kDefaultGibs ? 1 : 0, ini) != 0);
    gta2dx9::SetGibsCar(
        GetPrivateProfileIntA("renderer", "gibs_car", gta2dx9::kDefaultGibsCar ? 1 : 0, ini) != 0);
    gta2dx9::SetOwnCarLamps(GetPrivateProfileIntA("renderer", "own_car_lamps",
                                                  gta2dx9::kDefaultOwnCarLamps ? 1 : 0, ini) != 0);
    gta2dx9::SetTextureDumping(GetPrivateProfileIntA("renderer", "dump_textures", 0, ini) != 0);
    // The port keeps the game at its 30 ticks; no cap of ours on top.
    gta2dx9::FrameLimitSet(0.0f);

    gta2dx9::TimeOfDaySettings& tod = gta2dx9::TimeOfDay();
    tod.enabled = GetPrivateProfileIntA("timeofday", "enabled", 1, ini) != 0;
    const int start = GetPrivateProfileIntA("timeofday", "start_hhmm", 200, ini);
    tod.startHour = static_cast<float>(start / 100) + static_cast<float>(start % 100) / 60.0f;
    tod.paused = GetPrivateProfileIntA("timeofday", "paused", 0, ini) != 0;
    tod.minutesPerSecond =
        GetPrivateProfileIntA("timeofday", "game_minutes_per_second_tenths", 10, ini) / 10.0f;
    tod.latitudeDeg = GetPrivateProfileIntA("timeofday", "latitude_tenths", 400, ini) / 10.0f;
    tod.declinationDeg = GetPrivateProfileIntA("timeofday", "declination_tenths", 0, ini) / 10.0f;
    const int lightsOff = GetPrivateProfileIntA("timeofday", "lights_off_hhmm", 600, ini);
    const int lightsOn = GetPrivateProfileIntA("timeofday", "lights_on_hhmm", 1800, ini);
    tod.lightsOffHour = static_cast<float>(lightsOff / 100) + static_cast<float>(lightsOff % 100) / 60.0f;
    tod.lightsOnHour = static_cast<float>(lightsOn / 100) + static_cast<float>(lightsOn % 100) / 60.0f;
}

// RECOMP OPTIONS > RTX REMIX (src/gta2_options.c): the few switches the game's own
// menu carries. They win over gta2dx9.ini and the F4 panel's saved file, and are
// applied again whenever the player changes one there.
const float kClockSpeeds[] = {0.0f, 0.5f, 1.0f, 2.0f, 5.0f, 10.0f};

void ApplyPortSettings(bool resetClock) {
    const gta2rtx_host* host = gta2dx9::Host();
    if (!host || !host->setting_get_int) return;
    gta2dx9::TimeOfDaySettings& tod = gta2dx9::TimeOfDay();
    const float oldStart = tod.startHour;
    tod.enabled = host->setting_get_int("rtx_time_of_day", tod.enabled ? 1 : 0) != 0;
    int hour = host->setting_get_int("rtx_start_hour", static_cast<int>(tod.startHour));
    if (hour < 0 || hour > 23) hour = 2;
    tod.startHour = static_cast<float>(hour);
    int speed = host->setting_get_int("rtx_clock_speed", 2);
    if (speed < 0 || speed >= static_cast<int>(sizeof(kClockSpeeds) / sizeof(kClockSpeeds[0]))) speed = 2;
    tod.paused = speed == 0;
    if (speed > 0) tod.minutesPerSecond = kClockSpeeds[speed];
    gta2dx9::LightsSettings().enabled = host->setting_get_int("rtx_map_lights", 1) != 0;
    gta2dx9::SyntheticLightsSettings().enabled = host->setting_get_int("rtx_effect_lights", 1) != 0;
    gta2dx9::SetGibs(host->setting_get_int("rtx_gibs", gta2dx9::Gibs() ? 1 : 0) != 0);
    // A new start hour is seen at once rather than at the next level.
    if (resetClock || tod.startHour != oldStart) gta2dx9::TimeOfDaySetHour(tod.startHour);
    Log("port settings: time of day %s from %02d:00 at %.1f game min/s%s, map lights %s, "
        "effect lights %s, gibs %s",
        tod.enabled ? "on" : "off", hour, tod.minutesPerSecond, tod.paused ? " (stopped)" : "",
        gta2dx9::LightsSettings().enabled ? "on" : "off",
        gta2dx9::SyntheticLightsSettings().enabled ? "on" : "off", gta2dx9::Gibs() ? "on" : "off");
}

// The device on the port's window, once. Not fatal if it is not up yet: the
// world view retries from the frame loop.
void EnsureWorld() {
    if (g_worldTried) return;
    const gta2rtx_host* host = gta2dx9::Host();
    HWND window = host ? static_cast<HWND>(host->hwnd) : nullptr;
    if (!window) return;
    g_worldTried = true;
    RECT client = {};
    GetClientRect(window, &client);
    const int width = client.right > 0 ? client.right : 640;
    const int height = client.bottom > 0 ? client.bottom : 480;
    std::string error;
    if (!g_world.Initialize(window, width, height, &error)) {
        Log("world view init deferred: %s", error.c_str());
    }
}

// The port's colours have red in the low byte; D3D's have it in bits 16..23.
uint32_t RgbaToArgb(uint32_t c) {
    return (c & 0xFF00FF00u) | ((c >> 16) & 0xFFu) | ((c & 0xFFu) << 16);
}

// ---- the API -------------------------------------------------------------

int Init(const gta2rtx_host* host) {
    if (!host || host->version != GTA2RTX_API_VERSION || !host->guest_base) return 0;
    gta2dx9::SetHost(host);
    gta2dx9::OpenLog();
    Log("gta2_rtx.dll for GTA 2 Recompiled; guest memory at %p, window %p", host->guest_base,
        host->hwnd);
    Log("folders: rtx %s, logs %s, game data %s", host->rtx_dir, host->log_dir,
        gta2dx9::GameDataDir().c_str());

    // The Remix runtime: <root>\rtx\d3d9.dll and everything beside it. Without
    // it the system Direct3D 9 draws the same scene, rasterised.
    const std::string runtime = gta2dx9::RtxPath("d3d9.dll");
    if (FileExists(runtime)) {
        gta2::SetD3D9Module(runtime.c_str());
        Log("Remix runtime: %s", runtime.c_str());
        // Remix reads rtx.conf / user.conf and its rtx-remix\ folder (mods, logs,
        // captures) relative to the working directory, not to its own DLL. The
        // port's paths are all absolute, so the process can work in <root>\rtx.
        const std::string dir = gta2dx9::RtxPath("");
        EnsureOldGuiInputMethod();
        if (SetCurrentDirectoryA(dir.c_str())) {
            Log("working directory: %s (Remix's rtx.conf and rtx-remix\\)", dir.c_str());
        } else {
            Log("could not change the working directory to %s (error %lu): Remix will not find "
                "rtx.conf or its mods", dir.c_str(), GetLastError());
        }
    } else {
        Log("no Remix runtime at %s, drawing with the system Direct3D 9", runtime.c_str());
    }

    LoadConfig();
    gta2dx9::HudPassInstall();
    gta2dx9::GibsInstall();
    gta2dx9::LightsInit(gta2dx9::RtxPath("gta2dx9_lights.ini").c_str());
    gta2dx9::SyntheticLightsLoad(gta2dx9::RtxPath("gta2dx9_effects.ini").c_str());
    // Last of the files: the F4 panel's own saved tuning wins over the ini.
    gta2dx9::SettingsInit(gta2dx9::RtxPath("gta2dx9_settings.ini").c_str());
    gta2dx9::SettingsLoadAll();
    gta2dx9::TimeOfDayReset();
    ApplyPortSettings(true);
    EnsureWorld();
    g_up = true;
    snprintf(g_status, sizeof(g_status), "%s", FileExists(runtime) ? "Remix runtime found" : "no Remix runtime");
    return 1;
}

void Shutdown() {
    if (!g_up) return;
    g_world.Shutdown();
    gta2dx9::FrameLimitShutdown();
    Log("shut down");
    gta2dx9::CloseLog();
    g_up = false;
}

void WindowResized(int w, int h) { Log("window now %dx%d (the device keeps its size)", w, h); }

void GbhInit() { EnsureWorld(); }

void BeginScene() {
    EnsureWorld();
    g_world.BeginFrame();
}

void EndScene() {
    // Between this frame's particle update and the next, which is when a limb
    // about to land has to be caught.
    gta2dx9::GibsUpdate();
    g_world.RenderFrame();
}

void BeginLevel() {
    g_world.InvalidateWorld();
    gta2dx9::GibsReset();
    gta2dx9::TimeOfDayReset();
}

void EndLevel() {
    g_world.InvalidateWorld();
    gta2dx9::GibsReset();
}

void SetCamera(float minX, float minY, float maxX, float maxY) {
    g_world.SetVisibleTileBounds(minX, minY, maxX, maxY);
}

void SetWindow(float l, float t, float r, float b) { g_world.GetOverlay().NoteWindow(l, t, r, b); }

// Sprites (cars, pedestrians, power-ups) and the 2D UI share this entry point,
// so they are told apart by which call site reached it: the object draw
// (FUN_004be060) is the only producer of world sprites.
void DrawQuad(uint32_t flags, uint32_t tex, uint32_t verts, uint32_t shade, uint32_t ret) {
    const float* vertices = reinterpret_cast<const float*>(game::Host(verts));
    const void* texture = game::Host(tex);
    if (!vertices) return;
    if (game::IsObjectDraw(ret)) {
        const bool lamps = ret == game::kObjectDrawLampsReturn;
        if (lamps && gta2dx9::SyntheticCarLampsReplaceQuads()) return;
        g_world.Live().AddSprite(flags, texture, vertices, 4, lamps);
        return;
    }
    g_world.GetOverlay().Quad(flags, texture, vertices, static_cast<uint8_t>(shade));
}

// World geometry, built by the static mesh; the game's draw is only a check.
void DrawTile(uint32_t flags, uint32_t tex, uint32_t verts, uint32_t shade) {
    g_world.CheckDrawnShape(4);
    g_world.CheckDrawnTile(game::Host(tex));
}

void DrawTriangle(uint32_t flags, uint32_t tex, uint32_t verts, uint32_t shade) {
    g_world.CheckDrawnShape(3);
}

void DrawFlatRect(uint32_t verts, uint32_t argb) {
    const float* vertices = reinterpret_cast<const float*>(game::Host(verts));
    if (vertices) g_world.GetOverlay().FlatRect(vertices, argb);
}

void DrawLine(int x1, int y1, int x2, int y2, uint32_t colour) {
    g_world.GetOverlay().Line(x1, y1, x2, y2, colour);
}

void RegisterPalette(int index, uint32_t pal) {
    gta2dx9::StorePalette(index, reinterpret_cast<const uint32_t*>(game::Host(pal)));
}

void FreePalette(int index) { gta2dx9::ForgetPalette(index); }

void FreeTexture(uint32_t tex) { gta2dx9::ForgetDeviceTexture(game::Host(tex)); }

// The game edits a texture's pixels between lock and unlock, so an unlock is
// the signal that any cached copy of it is stale.
void UnlockTexture(uint32_t tex) {
    auto* record = reinterpret_cast<gta2dx9::TextureRecord*>(game::Host(tex));
    if (record) ++record->revision;
}

void ResetLights() { gta2dx9::LightsBeginCollect(); }
void AddLight(uint32_t light) {
    if (const void* descriptor = game::Host(light)) gta2dx9::LightsAddRaw(descriptor);
}
void SetAmbient(float ambient) { gta2dx9::LightsSetAmbient(ambient); }

void InitImageTable(int count) { g_world.GetOverlay().InitImageTable(count); }
void FreeImageTable() { g_world.GetOverlay().FreeImageTable(); }
int LoadImage(uint32_t tga) { return g_world.GetOverlay().LoadImage(game::Host(tga)); }
int BlitImage(int image, int sx1, int sy1, int sx2, int sy2, int dx, int dy) {
    return g_world.GetOverlay().BlitImage(image, sx1, sy1, sx2, sy2, dx, dy);
}

void SetMode(int w, int h) { Log("game screen %dx%d", w, h); }
void ScreenClear() { g_world.NoteScreenClear(); }
void Flip() {}
void MovieFrame(const void* bgrx, int w, int h, int pitch) {
    EnsureWorld();
    g_world.ShowMovieFrame(bgrx, w, h, pitch);
}

void ObjectDraw(uint32_t sprite) { gta2dx9::GibsNoteObjectDraw(game::Host(sprite)); }
void HudDraw(int begin) { gta2dx9::HudPassNote(begin != 0); }
void PedDeath(uint32_t ped) { gta2dx9::GibsOnPedDeath(game::Host(ped)); }

// The port's own 2D (its menus, the minimap, the translated text) through the
// overlay's plugin primitives, which take game-screen pixels and 0..1 UVs.
void PortQuad(float x, float y, float w, float h, float u0, float v0, float u1, float v1,
              uint32_t rgba, int image, bool additive, bool linear) {
    const uint32_t c = RgbaToArgb(rgba);
    const gta2dx9::PluginVertex fan[4] = {
        {x, y, c, u0, v0}, {x + w, y, c, u1, v0}, {x + w, y + h, c, u1, v1}, {x, y + h, c, u0, v1}};
    g_world.GetOverlay().PluginPrimitives(gta2dx9::PluginPrimitive::TriangleFan, fan, 4, image,
                                          additive, linear);
}

void PortRect(float x, float y, float w, float h, uint32_t rgba) {
    PortQuad(x, y, w, h, 0, 0, 1, 1, rgba, -1, false, false);
}

void* PortAtlasCreate(const uint32_t* rgba, uint32_t w, uint32_t h) {
    if (!rgba || !w || !h) return nullptr;
    std::vector<uint32_t> argb(static_cast<size_t>(w) * h);
    for (size_t i = 0; i < argb.size(); ++i) argb[i] = RgbaToArgb(rgba[i]);
    const int id = g_world.GetOverlay().CreatePluginImage(static_cast<int>(w), static_cast<int>(h),
                                                          argb.data());
    // Handles are id + 1, so a valid one is never null.
    return id >= 0 ? reinterpret_cast<void*>(static_cast<intptr_t>(id) + 1) : nullptr;
}

void PortAtlasQuad(void* atlas, float x, float y, float w, float h, float u0, float v0, float u1,
                   float v1, uint32_t rgba, int additive) {
    if (!atlas) return;
    const int id = static_cast<int>(reinterpret_cast<intptr_t>(atlas)) - 1;
    PortQuad(x, y, w, h, u0, v0, u1, v1, rgba, id, additive != 0, true);
}

void PortImage(const uint32_t* rgba, uint32_t iw, uint32_t ih, float x, float y, float w, float h) {
    static const uint32_t* source = nullptr;
    static int id = -1;
    if (!rgba) return;
    if (source != rgba || id < 0) {
        std::vector<uint32_t> argb(static_cast<size_t>(iw) * ih);
        for (size_t i = 0; i < argb.size(); ++i) argb[i] = RgbaToArgb(rgba[i]) | 0xFF000000u;
        if (id >= 0) {
            g_world.GetOverlay().UpdatePluginImage(id, static_cast<int>(iw), static_cast<int>(ih), argb.data());
        } else {
            id = g_world.GetOverlay().CreatePluginImage(static_cast<int>(iw), static_cast<int>(ih), argb.data());
        }
        source = rgba;
    }
    if (id >= 0) PortQuad(x, y, w, h, 0, 0, 1, 1, 0xFFFFFFFFu, id, false, false);
}

void ApplySettings() { ApplyPortSettings(false); }

const char* Status() {
    snprintf(g_status, sizeof(g_status), "%s", gta2dx9::RemixApiStatusText());
    return g_status;
}

const gta2rtx_api kApi = {
    GTA2RTX_API_VERSION,
    Init, Shutdown, WindowResized,
    GbhInit, BeginScene, EndScene, BeginLevel, EndLevel, SetCamera, SetWindow,
    DrawQuad, DrawTile, DrawTriangle, DrawFlatRect, DrawLine,
    RegisterPalette, FreePalette, FreeTexture, UnlockTexture,
    ResetLights, AddLight, SetAmbient,
    InitImageTable, FreeImageTable, LoadImage, BlitImage,
    SetMode, ScreenClear, Flip, MovieFrame,
    ObjectDraw, HudDraw, PedDeath,
    PortRect, PortAtlasCreate, PortAtlasQuad, PortImage,
    ApplySettings, Status,
};

}  // namespace

// plugin_draw.h, which the overlay's plugin path was written against. No
// plugins load into the recomp; the port's own 2D uses the same path above.
namespace gta2dx9 {
int PluginImageCreate(int width, int height, const uint32_t* argb) {
    return g_world.GetOverlay().CreatePluginImage(width, height, argb);
}
void PluginImageUpdate(int id, int width, int height, const uint32_t* argb) {
    g_world.GetOverlay().UpdatePluginImage(id, width, height, argb);
}
void PluginImageRelease(int id) { g_world.GetOverlay().ReleasePluginImage(id); }
void PluginDraw(PluginPrimitive type, const PluginVertex* vertices, int count, int image,
                bool additive, bool linear) {
    g_world.GetOverlay().PluginPrimitives(type, vertices, count, image, additive, linear);
}
void PluginD3D6Init(void*) {}
void PluginD3D6Install() {}
}  // namespace gta2dx9

extern "C" __declspec(dllexport) const gta2rtx_api* gta2rtx_get_api(uint32_t version) {
    return version == GTA2RTX_API_VERSION ? &kApi : nullptr;
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(module);
    return TRUE;
}
