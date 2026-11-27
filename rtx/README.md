# RTX REMIX for GTA 2 Recompiled

`gta2_rtx.dll`: the RTX Remix renderer of [gebdag/gta2-rtx-remix](https://github.com/gebdag/gta2-rtx-remix)
(MIT, `LICENSE.gta2-rtx-remix`), ported from a 32-bit `d3ddll.dll` stand-in to an optional 64-bit DLL the port
loads. Windows x64 only.

## Using it

1. Build (below), then assemble `<root>\rtx` with `deploy.py`; `<root>` is the folder holding `game\`,
   `saves\`, `data\`:

       python -I rtx\deploy.py --root <root> --dll build\rtx\gta2_rtx.dll --remix <Remix x64 runtime>
              [--mods <gta2-rtx-remix release>\rtx-remix]

   The runtime is **Remix Plus 1.5.1 for x64 games** (`Remix_Plus_v1.5.1_x64_games_release.zip`, unpacked).
   NVIDIA's own runtime also renders, without the Remix API lights and the day / night cycle. The mods folder
   of a gta2-rtx-remix release carries the water's normal map, which this repository's copy lacks.
2. In the game: **RECOMP OPTIONS > RTX REMIX > RTX REMIX: ON**, then RESTART NOW. The same page has the day /
   night cycle, start time, clock speed, city and effect lights and gibs. **F4** in game opens the full panel of
   the original mod; **Alt+X** is Remix's own menu.
3. Set **RENDERING > ASPECT RATIO** to the screen's shape: the world is drawn at the window's shape, and the
   game only populates what its own view rectangle covers.

Logs: `data\gta2.log` (lines `rtx:`), `data\gta2_rtx.log` (the renderer), `rtx\rtx-remix\logs\` (Remix).

## How it fits

- `src/render/gta2_rtx_api.h`: the C interface. `src/render/rtx_bridge.c` loads the DLL when the window
  exists; `gbh.c` / `vid.c` hand it every renderer call with the game's own (guest) addresses, before doing
  their own side effects; the Vulkan renderer never starts in that mode.
- The original patched `gta2.exe` in memory (HUD call, object draw, ped death handler, view rectangle, intro).
  In the recomp those are the port's replacement functions in `src/gta2_manual.c` (`sub_004CA440`,
  `sub_004BE060`, `sub_004411B0`) calling into the DLL; the view rectangle is the port's own ASPECT RATIO; the
  port plays the movies and hands the frames over.
- Game memory: `rtx/src/game_access.h`: host pointer = guest base + guest address; pointers stored in game
  memory are 32-bit guest addresses (`PtrAt`), never host pointer types. `_ReturnAddress()` is the guest return
  address the port reads off the guest stack.
- Remix is the runtime's x64 `d3d9.dll`, loaded by full path from `<root>\rtx`; no bridge, no topmost window,
  no renamed d3d9. The process works in `<root>\rtx` so Remix finds `rtx.conf` and `rtx-remix\`.

## Not (yet) the same as the Vulkan renderer

FRAME RATE is 30 (Remix's frame generation instead), no slang shaders, no FPS overlay, MORE BLOOD's drying
pools are not tinted, and a DISPLAY MODE change in play keeps the old frame size until the next start.

## Building

With the port (`GTA2_RTX=ON`, the default on Windows) or alone:

    cmake -S rtx -B build_rtx -G Ninja -DCMAKE_CXX_COMPILER=clang++ && ninja -C build_rtx

llvm-mingw's clang++; libc++ is linked statically, so the DLL needs nothing beside it but the Remix runtime.
