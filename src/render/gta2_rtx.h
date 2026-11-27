/*
 * GTA 2 Recompiled, RTX REMIX (rtx_bridge.c): the optional gta2_rtx.dll renderer.
 * g_rtx is NULL unless it is running; every renderer entry point checks it first.
 */
#ifndef GTA2_RTX_H
#define GTA2_RTX_H

#include "wr.h"
#include "gta2_rtx_api.h"

extern const gta2rtx_api *g_rtx;

int  gta2_rtx_requested(void);   /* RTX REMIX is on in RECOMP OPTIONS (from this start on) */
int  gta2_rtx_start(void);       /* once the window exists; 1 = running */
void gta2_rtx_shutdown(void);
const char *gta2_rtx_status(void);

#endif
