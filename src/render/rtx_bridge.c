/*
 * GTA 2 Recompiled, RTX REMIX: loads the optional renderer gta2_rtx.dll (rtx/, a 64-bit port of
 * gebdag/gta2-rtx-remix) and hands it the game's renderer calls; see gta2_rtx_api.h.
 *
 * RECOMP OPTIONS > RTX REMIX > RTX REMIX ON (saves/settings.ini rtx_remix=1) takes effect at the next
 * start: the DLL and the Remix runtime live in <root>/rtx. Without the DLL, or if it refuses, the game
 * starts on the Vulkan renderer as always and the log says why.
 */
#include "gta2_rtx.h"
#include "gta2_render.h"

#include "platform/wr_platform.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#endif

const gta2rtx_api *g_rtx;
static int g_tried;
static char g_rtx_dir[1100], g_root_dir[1100], g_log_dir[1100];

int gta2_rtx_requested(void) { return wr_settings_get_int("rtx_remix", 0) != 0; }

/* ---- what the DLL may ask of the port ---- */

static void host_log(const char *line) { wr_log("rtx: %s", line); }

/* The DLL walks the game's lists and follows what it finds (the gta2dx9 original leant on SEH for a
 * bad one). wr_mem_valid answers for whole fixed ranges, and the heap arena is one of them though it
 * is committed only as it grows: a stray value such as 0x0F000000 passed it and faulted (the light
 * structure probe, 2026-11-27). So the host pages themselves are asked too: committed and readable.
 * Only below the VirtualAlloc area: there wr_mem_valid knows every page's state already, and it is
 * the only place pages are ever given back. The fixed ranges only grow, so the last good region
 * found in them can be kept. */
static int host_mem_valid(uint32_t va, uint32_t size)
{
    if (!wr_mem_valid(va, size))
        return 0;
    if (va >= WR_VMEM_LO)
        return 1;
#ifdef _WIN32
    static const uint8_t *ok_lo, *ok_hi;
    const uint8_t *p = (const uint8_t *)wr_ptr(va), *end = p + (size ? size : 1);
    if (p >= ok_lo && end <= ok_hi)
        return 1;
    while (p < end) {
        MEMORY_BASIC_INFORMATION mbi;
        if (!VirtualQuery(p, &mbi, sizeof mbi) || mbi.State != MEM_COMMIT ||
            (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) || !mbi.Protect)
            return 0;
        ok_lo = (const uint8_t *)mbi.BaseAddress;
        ok_hi = ok_lo + mbi.RegionSize;
        p = ok_hi;
    }
#endif
    return 1;
}

/* A call into the game from inside a hook (the gibs' blood spray, a sprite change): the game's
 * registers are kept, as the original's pushad / popad thunk kept them. */
static uint32_t host_call_guest(uint32_t va, uint32_t this_ptr, int n, const uint32_t *args)
{
    X86Ctx *ctx = g_wr_main_ctx;
    if (!ctx)
        return 0;
    uint32_t r[7] = { ctx->r_eax, ctx->r_ecx, ctx->r_edx, ctx->r_ebx, ctx->r_esi, ctx->r_edi, ctx->r_ebp };
    if (this_ptr)
        ctx->r_ecx = this_ptr;
    uint32_t ret = wr_call_guest(ctx, va, n, args);
    ctx->r_eax = r[0]; ctx->r_ecx = r[1]; ctx->r_edx = r[2]; ctx->r_ebx = r[3];
    ctx->r_esi = r[4]; ctx->r_edi = r[5]; ctx->r_ebp = r[6];
    return ret;
}

static void host_set_input_captured(int on) { g_wr_input_captured = on; }
static int host_setting_get_int(const char *key, int def) { return wr_settings_get_int(key, def); }
static void host_setting_set_int(const char *key, int value) { wr_settings_set_int(key, value); }

static void *window_hwnd(void)
{
    SDL_Window *win = wr_main_window();
    if (!win)
        return NULL;
    return SDL_GetPointerProperty(SDL_GetWindowProperties(win), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
}

int gta2_rtx_start(void)
{
#ifndef _WIN32
    return 0;
#else
    if (g_rtx || g_tried)
        return g_rtx != NULL;
    if (!gta2_rtx_requested())
        return 0;
    g_tried = 1;
    void *hwnd = window_hwnd();
    if (!hwnd) {
        wr_log("rtx: no window yet, RTX REMIX not started (Vulkan renderer)");
        return 0;
    }
    snprintf(g_root_dir, sizeof g_root_dir, "%s", g_wr_paths.root);
    snprintf(g_rtx_dir, sizeof g_rtx_dir, "%s/rtx", g_wr_paths.root);
    snprintf(g_log_dir, sizeof g_log_dir, "%s", g_wr_paths.data);
    /* <root>/rtx/gta2_rtx.dll, its folder searched for what it needs */
    char path[1200];
    snprintf(path, sizeof path, "%s/gta2_rtx.dll", g_rtx_dir);
    for (char *p = path; *p; p++)
        if (*p == '/')
            *p = '\\';
    HMODULE dll = LoadLibraryExA(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!dll) {
        wr_log("rtx: cannot load %s (error %lu), Vulkan renderer", path, (unsigned long)GetLastError());
        return 0;
    }
    gta2rtx_get_api_fn get = (gta2rtx_get_api_fn)(void *)GetProcAddress(dll, GTA2RTX_GET_API);
    const gta2rtx_api *api = get ? get(GTA2RTX_API_VERSION) : NULL;
    if (!api) {
        wr_log("rtx: %s is not the version this port speaks (%d), Vulkan renderer", path, GTA2RTX_API_VERSION);
        return 0;
    }
    static gta2rtx_host host;
    host.version = GTA2RTX_API_VERSION;
    host.guest_base = (uint8_t *)wr_ptr(0);
    host.hwnd = hwnd;
    host.root_dir = g_root_dir;
    host.rtx_dir = g_rtx_dir;
    host.log_dir = g_log_dir;
    host.log = host_log;
    host.mem_valid = host_mem_valid;
    host.call_guest = host_call_guest;
    host.set_input_captured = host_set_input_captured;
    host.setting_get_int = host_setting_get_int;
    host.setting_set_int = host_setting_set_int;
    if (!api->init(&host)) {
        wr_log("rtx: gta2_rtx.dll refused to start, Vulkan renderer");
        return 0;
    }
    g_rtx = api;
    wr_log("rtx: RTX REMIX renderer up (%s); the Vulkan renderer stays off", path);
    return 1;
#endif
}

void gta2_rtx_shutdown(void)
{
    if (g_rtx) {
        g_rtx->shutdown();
        g_rtx = NULL;
    }
}

const char *gta2_rtx_status(void)
{
    if (g_rtx)
        return g_rtx->status();
    if (gta2_rtx_requested())
        return g_tried ? "NOT STARTED: SEE DATA/GTA2.LOG" : "STARTS WITH THE GAME";
    return "OFF";
}
