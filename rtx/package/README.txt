RTX REMIX for GTA 2 Recompiled
==============================

An optional path traced renderer (RTX Remix) in place of the game's Vulkan
one, for Windows and a GPU that runs RTX Remix (NVIDIA RTX recommended). It is
a 64-bit port of gta2-rtx-remix by gebdag (MIT, see LICENSE.gta2-rtx-remix):
the city as real 3D geometry, the game's street lamps,
neon and headlights as real lights, lights for fire, explosions and gunfire, a
day / night cycle, emissive textures and animated water.

The game works without any of this: RTX REMIX is off until you turn it on.


1. Add the RTX Remix runtime (once)
-----------------------------------

The runtime is not in this download. Get Remix Plus 1.5.1 for x64 games:

    https://github.com/RemixProjGroup/dxvk-remix/releases/tag/remix-plus-1.5.1
    file: Remix_Plus_v1.5.1_x64_games_release.zip

Unpack everything in that zip into this folder (rtx\), so that d3d9.dll sits
beside gta2_rtx.dll. Take the "x64 games" package: the game is 64-bit here.
NVIDIA's own RTX Remix for x64 games also renders, but without the Remix API
lights and the day / night cycle.


2. Turn it on
-------------

Start the game with gta2_launcher.exe as always. In the options:
RECOMP OPTIONS > RTX REMIX > RTX REMIX: ON, then RESTART NOW.

The same page has the day / night cycle, the start time, the clock speed, the
city lights, the effect lights and gibs. Set RECOMP OPTIONS > RENDERING >
ASPECT RATIO to your screen's shape: the world is drawn at the window's shape.

In the game, F4 opens the full RTX panel and Alt+X opens Remix's own menu.
The first start compiles Remix's shaders, which takes a moment.


Files here
----------

    gta2_rtx.dll            the renderer the game loads with RTX REMIX on
    gta2dx9.ini             its settings
    gta2dx9_settings.ini    the F4 panel's tuning, written by its Save button
    gta2dx9_effects.ini     lights for the game's particle effects
    rtx.conf                Remix settings for GTA 2 (keep this one: it also
                            keeps the keyboard with the game)
    rtx-remix\mods\         Remix mods: emissive maps and the animated water
                            (delete rtx-remix\mods\gta2water for the original)

Logs: data\gta2.log (lines starting with "rtx:"), data\gta2_rtx.log, and
rtx\rtx-remix\logs\ for Remix itself. If RTX REMIX does not start, the game
uses the Vulkan renderer and gta2.log says why.
