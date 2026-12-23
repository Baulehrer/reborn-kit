#!/usr/bin/env python3
"""make_icons.py PICTURE FOLDER: icon.png, icon.ico (Windows) and icon.icns (macOS) from one square picture.

Needs ImageMagick. The results belong into the repository of the port."""
from pathlib import Path
import struct
import subprocess
import sys


def png(source, size):
    return subprocess.run(["magick", "-background", "none", str(source), "-resize", f"{size}x{size}", "-gravity", "center",
                           "-extent", f"{size}x{size}", "-strip", "-define", "png:color-type=6", "png:-"], check=True, capture_output=True).stdout


def main():
    source, folder = Path(sys.argv[1]), Path(sys.argv[2])
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "icon.png").write_bytes(png(source, 512))
    sizes = ["16", "24", "32", "48", "64", "256"]
    frames = []
    for size in sizes:
        frames += ["(", "-background", "none", str(source), "-resize", f"{size}x{size}", "-gravity", "center", "-extent", f"{size}x{size}", ")"]
    subprocess.run(["magick", *frames, "-strip", str(folder / "icon.ico")], check=True)
    parts = b""
    for kind, size in [(b"icp4", 16), (b"icp5", 32), (b"ic07", 128), (b"ic08", 256), (b"ic09", 512)]:
        data = png(source, size)
        parts += kind + struct.pack(">I", len(data) + 8) + data
    (folder / "icon.icns").write_bytes(b"icns" + struct.pack(">I", len(parts) + 8) + parts)


main()
