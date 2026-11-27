"""deploy.py: assemble <root>/rtx for RTX REMIX (GTA 2 Recompiled)

    python -I rtx/deploy.py --root <game root> --dll <gta2_rtx.dll> --remix <Remix x64 runtime folder>
                            [--mods <a gta2-rtx-remix release's rtx-remix folder>]

<root> is the folder with game/, saves/, data/ (WR_ROOT; the release's install folder). The Remix
runtime is the *x64 games* package of Remix Plus 1.5 or newer (Remix_Plus_v1.5.1_x64_games_release.zip
unpacked: d3d9.dll and the DLLs beside it); NVIDIA's own runtime works too, without the day / night
cycle and the Remix API lights. The Remix mods (emissive maps, animated water) come from
rtx/package/rtx-remix, or a gta2-rtx-remix release's rtx-remix folder (it carries the water's
normal map, which is too big for that repository). Existing files the F4 panel saved
(gta2dx9_settings.ini, gta2dx9_lights.ini, gta2dx9_effects.ini) are kept.
"""
import argparse
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def copy_tree(src, dst):
    n = 0
    for root, _, files in os.walk(src):
        rel = os.path.relpath(root, src)
        out = os.path.join(dst, rel) if rel != "." else dst
        os.makedirs(out, exist_ok=True)
        for f in files:
            shutil.copy2(os.path.join(root, f), os.path.join(out, f))
            n += 1
    return n


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", required=True)
    ap.add_argument("--dll", required=True)
    ap.add_argument("--remix", required=True)
    ap.add_argument("--mods")
    a = ap.parse_args()
    if not os.path.isfile(os.path.join(a.remix, "d3d9.dll")):
        sys.exit("no d3d9.dll in %s (the Remix runtime for x64 games)" % a.remix)
    rtx = os.path.join(a.root, "rtx")
    os.makedirs(rtx, exist_ok=True)
    print("Remix runtime: %d files" % copy_tree(a.remix, rtx))
    shutil.copy2(a.dll, os.path.join(rtx, "gta2_rtx.dll"))
    pkg = os.path.join(HERE, "package")
    for f in ("gta2dx9.ini", "rtx.conf"):
        shutil.copy2(os.path.join(pkg, f), os.path.join(rtx, f))
    for f in ("gta2dx9_effects.ini", "gta2dx9_settings.ini"):   # tuned defaults, never over the player's
        if not os.path.exists(os.path.join(rtx, f)):
            shutil.copy2(os.path.join(pkg, f), os.path.join(rtx, f))
    mods = a.mods or os.path.join(pkg, "rtx-remix")
    print("Remix mods: %d files from %s" % (copy_tree(mods, os.path.join(rtx, "rtx-remix")), mods))
    for f in ("LICENSE.gta2-rtx-remix", "THIRD_PARTY_NOTICES.md"):
        shutil.copy2(os.path.join(HERE, f), os.path.join(rtx, f))
    print("done:", rtx)


if __name__ == "__main__":
    main()
