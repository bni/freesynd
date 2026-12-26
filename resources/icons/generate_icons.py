#!/usr/bin/env python3
"""Generate the Revolt platform icon set from the master SVG.

The master file is ``sword.svg`` (the single source of truth).  This script
rasterises it and packs the bitmaps into the formats used by the supported
platforms:

  * macOS  ...... sword.icns   (16 -> 1024 px, via ``iconutil`` on macOS)
  * Windows 11 . sword.ico     (16 -> 256 px, PNG compressed, ICO v1)
  * Linux ...... linux/<size>/sword.png  (hicolor theme layout)
  * generic .... sword.png     (1024 px fallback / store fronts)

Rasterisation needs one SVG renderer on ``$PATH``:
``resvg``, ``rsvg-convert``, ``inkscape`` or ``cairosvg``.

Usage:
    python3 resources/icons/generate_icons.py
"""

from __future__ import annotations

import os
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
MASTER = HERE / "sword.svg"

ICO_SIZES = [16, 24, 32, 48, 64, 128, 256]
ICNS_SIZES = [16, 32, 64, 128, 256, 512, 1024]
# Desktop environments scale as needed, so the hicolor theme only needs a
# small ladder of sizes rather than every possible icon size.
LINUX_SIZES = [48, 128, 256, 512]


def find_renderer() -> str:
    for name in ("resvg", "rsvg-convert", "inkscape", "cairosvg"):
        if shutil.which(name):
            return name
    sys.exit(
        "No SVG renderer found. Install one of: resvg, rsvg-convert, "
        "inkscape, cairosvg."
    )


def render(renderer: str, svg: Path, png: Path, size: int) -> None:
    png.parent.mkdir(parents=True, exist_ok=True)
    if renderer == "resvg":
        subprocess.run(["resvg", "-w", str(size), "-h", str(size), str(svg), str(png)], check=True)
    elif renderer == "rsvg-convert":
        subprocess.run(["rsvg-convert", "-w", str(size), "-h", str(size), "-o", str(png), str(svg)], check=True)
    elif renderer == "inkscape":
        subprocess.run(
            ["inkscape", str(svg), "--export-type=png", "--export-filename=" + str(png),
             "-w", str(size), "-h", str(size)],
            check=True,
        )
    else:  # cairosvg
        subprocess.run(
            [sys.executable, "-m", "cairosvg", "-o", str(png), "-W", str(size), "-H", str(size), str(svg)],
            check=True,
        )


def write_ico(pngs: dict[int, Path], out: Path) -> None:
    """Write an ICO container whose entries are PNG encoded (Vista+)."""
    entries = sorted(pngs)
    blobs = [(s, pngs[s].read_bytes()) for s in entries]
    header = struct.pack("<HHH", 0, 1, len(blobs))
    offset = len(header) + 16 * len(blobs)
    dir_entries = bytearray()
    data = bytearray()
    for size, blob in blobs:
        w = 0 if size >= 256 else size
        h = 0 if size >= 256 else size
        dir_entries += struct.pack("<BBBBHHII", w, h, 0, 0, 1, 32, len(blob), offset)
        data += blob
        offset += len(blob)
    out.write_bytes(header + bytes(dir_entries) + bytes(data))


def write_icns(pngs: dict[int, Path], out: Path) -> None:
    """Use macOS ``iconutil`` to build the .icns from a generated .iconset."""
    if not shutil.which("iconutil"):
        print("  ! iconutil not found (macOS only) - skipping sword.icns", file=sys.stderr)
        return
    # iconutil expects these exact names / scales.
    iconset_map = {
        16: ["icon_16x16.png"],
        32: ["icon_16x16@2x.png", "icon_32x32.png"],
        64: ["icon_32x32@2x.png"],
        128: ["icon_128x128.png"],
        256: ["icon_128x128@2x.png", "icon_256x256.png"],
        512: ["icon_256x256@2x.png", "icon_512x512.png"],
        1024: ["icon_512x512@2x.png"],
    }
    with tempfile.TemporaryDirectory() as tmp:
        iconset = Path(tmp) / "sword.iconset"
        iconset.mkdir()
        for size, names in iconset_map.items():
            for name in names:
                shutil.copyfile(pngs[size], iconset / name)
        subprocess.run(["iconutil", "-c", "icns", str(iconset), "-o", str(out)], check=True)


def main() -> None:
    renderer = find_renderer()
    print(f"Rasteriser: {renderer}")

    all_sizes = sorted(set(ICO_SIZES + ICNS_SIZES + LINUX_SIZES + [1024]))
    tmp = Path(tempfile.mkdtemp())
    pngs: dict[int, Path] = {}
    for size in all_sizes:
        dst = tmp / f"sword_{size}.png"
        render(renderer, MASTER, dst, size)
        pngs[size] = dst
        print(f"  rendered {size:>4}px")

    # generic / Linux fallback
    shutil.copyfile(pngs[1024], HERE / "sword.png")
    print("Wrote sword.png (1024)")

    # Linux hicolor tree
    for size in LINUX_SIZES:
        dst = HERE / "linux" / f"{size}x{size}" / "sword.png"
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(pngs[size], dst)
    print(f"Wrote linux/ hicolor icons ({', '.join(map(str, LINUX_SIZES))})")

    write_ico({s: pngs[s] for s in ICO_SIZES}, HERE / "sword.ico")
    print(f"Wrote sword.ico ({', '.join(map(str, ICO_SIZES))})")

    write_icns({s: pngs[s] for s in ICNS_SIZES}, HERE / "sword.icns")
    print("Wrote sword.icns")

    shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    main()
