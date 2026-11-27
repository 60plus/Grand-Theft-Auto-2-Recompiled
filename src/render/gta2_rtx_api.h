/*
 * GTA 2 Recompiled: the interface between the port and gta2_rtx.dll, the optional RTX Remix renderer
 * (rtx/, a 64-bit port of gebdag/gta2-rtx-remix's gta2dx9.dll).
 *
 * The port stays the renderer the game talks to (src/render/gbh.c, vid.c): with RTX REMIX on it hands every
 * gbh_* call to the DLL as well, with the game's own arguments (guest addresses, which the DLL reads through
 * guest_base) and draws nothing itself. The DLL owns a Direct3D 9 device on the game's window and draws
 * through the RTX Remix runtime (its x64 d3d9.dll, loaded by full path).
 *
 * Plain C, no allocation crosses the boundary. Bump GTA2RTX_API_VERSION on any change.
 */
#ifndef GTA2_RTX_API_H
#define GTA2_RTX_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define GTA2RTX_API_VERSION 1

typedef struct gta2rtx_host {
    uint32_t version;              /* GTA2RTX_API_VERSION */
    uint8_t *guest_base;           /* host address of guest address 0 */
    void *hwnd;                    /* the game's (SDL) window */
    const char *root_dir;          /* the game folder root (WR_ROOT): saves/, data/, game/, rtx/ */
    const char *rtx_dir;           /* <root>/rtx: gta2dx9*.ini, Remix runtime (d3d9.dll), rtx.conf, rtx-remix/ */
    const char *log_dir;           /* <root>/data: gta2_rtx.log */
    void (*log)(const char *line);                 /* into data/gta2.log */
    int (*mem_valid)(uint32_t va, uint32_t size);  /* inside mapped, committed guest memory */
    /* a thiscall (ecx = this, n stack arguments) or stdcall/cdecl (this = 0) into the game; registers kept */
    uint32_t (*call_guest)(uint32_t va, uint32_t this_ptr, int n, const uint32_t *args);
    void (*set_input_captured)(int on);           /* 1: the game gets no keys (the F4 panel is open) */
    int (*setting_get_int)(const char *key, int def);   /* saves/settings.ini (rtx_* keys) */
    void (*setting_set_int)(const char *key, int value);
} gta2rtx_host;

typedef struct gta2rtx_api {
    uint32_t version;
    int  (*init)(const gta2rtx_host *host);        /* 1 = ready to take the game's calls */
    void (*shutdown)(void);
    void (*window_resized)(int w, int h);

    /* the game's renderer interface (gbh_*), guest addresses as the game passes them; ret = the guest
     * return address of the call (the object draw tells world sprites from 2D by it) */
    void (*gbh_init)(void);
    void (*begin_scene)(void);
    void (*end_scene)(void);                      /* draws and presents the frame */
    void (*begin_level)(void);
    void (*end_level)(void);
    void (*set_camera)(float min_x, float min_y, float max_x, float max_y);
    void (*set_window)(float l, float t, float r, float b);
    void (*draw_quad)(uint32_t flags, uint32_t tex, uint32_t verts, uint32_t shade, uint32_t ret);
    void (*draw_tile)(uint32_t flags, uint32_t tex, uint32_t verts, uint32_t shade);
    void (*draw_triangle)(uint32_t flags, uint32_t tex, uint32_t verts, uint32_t shade);
    void (*draw_flat_rect)(uint32_t verts, uint32_t argb);
    void (*draw_line)(int x1, int y1, int x2, int y2, uint32_t colour);
    void (*register_palette)(int index, uint32_t pal);
    void (*free_palette)(int index);
    void (*free_texture)(uint32_t tex);           /* before the port frees the record */
    void (*unlock_texture)(uint32_t tex);
    void (*reset_lights)(void);
    void (*add_light)(uint32_t light);
    void (*set_ambient)(float ambient);
    void (*init_image_table)(int count);
    void (*free_image_table)(void);
    int  (*load_image)(uint32_t tga);             /* index, as gbh_LoadImage returns it */
    int  (*blit_image)(int image, int sx1, int sy1, int sx2, int sy2, int dx, int dy);

    /* the video side (Vid_*) */
    void (*set_mode)(int w, int h);               /* the game's screen size (its own pixels) */
    void (*screen_clear)(void);                   /* Vid_ClearScreen: the 2D layer may be repainted */
    void (*flip)(void);                           /* Vid_FlipBuffers */
    void (*movie_frame)(const void *bgrx, int w, int h, int pitch);   /* a Bink frame, shown at once */

    /* hooks in the game's own code (src/gta2_manual.c) */
    void (*object_draw)(uint32_t sprite_object);  /* sub_004BE060 entered (0 = left) */
    void (*hud_draw)(int begin);                  /* sub_004CA440: 1 before, 0 after */
    void (*ped_death)(uint32_t ped);              /* sub_004411B0 entered */

    /* the port's own 2D (menus, minimap, text), in the game's screen pixels; rgba: R in the low byte */
    void  (*port_rect)(float x, float y, float w, float h, uint32_t rgba);
    void *(*port_atlas_create)(const uint32_t *rgba, uint32_t w, uint32_t h);
    void  (*port_atlas_quad)(void *atlas, float x, float y, float w, float h, float u0, float v0, float u1,
                             float v1, uint32_t rgba, int additive);
    void  (*port_image)(const uint32_t *rgba, uint32_t iw, uint32_t ih, float x, float y, float w, float h);

    /* RECOMP OPTIONS > RTX REMIX: a setting changed (rtx_* keys, see gta2_options.c) */
    void (*apply_settings)(void);
    /* a line for the RTX page's status (Remix runtime, API, lights) */
    const char *(*status)(void);
} gta2rtx_api;

/* gta2_rtx.dll exports this (C linkage): the table, or NULL if the versions differ */
typedef const gta2rtx_api *(*gta2rtx_get_api_fn)(uint32_t version);
#define GTA2RTX_GET_API "gta2rtx_get_api"

#ifdef __cplusplus
}
#endif

#endif
