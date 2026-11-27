"""zip_release.py: the Windows release zip (tools/windows/release_windows.ps1)

    python -I zip_release.py <out.zip> <gta2_launcher.exe> <recomplauncher.json> [<rtx folder>]

On top: the launcher and RecompLauncher's manifest. With a staged rtx folder (RTX REMIX: gta2_rtx.dll, its
settings and the Remix mods), that folder goes in as rtx/, so unpacking the zip puts it where the game looks
for it (<root>/rtx). The Remix runtime is never in it: the player adds it (rtx/README.txt).
"""
import os
import sys
import zipfile


def main(argv):
    out, launcher, manifest = argv[1:4]
    rtx = argv[4] if len(argv) > 4 else None
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        z.write(launcher, "gta2_launcher.exe")
        z.write(manifest, "recomplauncher.json")
        n = 0
        if rtx:
            for root, dirs, files in os.walk(rtx):
                dirs.sort()
                for f in sorted(files):
                    p = os.path.join(root, f)
                    z.write(p, "rtx/" + os.path.relpath(p, rtx).replace(os.sep, "/"))
                    n += 1
    print("  zip: launcher, manifest%s" % (", rtx/ (%d files)" % n if rtx else ""))


if __name__ == "__main__":
    main(sys.argv)
