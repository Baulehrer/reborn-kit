#!/usr/bin/env python3
"""Makes the packages of a Reborn port from its build folder. Called by the target "package-files" (cmake/package.cmake)."""
import argparse
import base64
import gzip
import hashlib
import html
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
import urllib.request
import zipfile

# Tools for AppImages, with their checksums.
APPIMAGE = {
    "x86_64": {
        "tool": ("https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage",
                 "ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0"),
        "runtime": ("https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64",
                    "2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d"),
    },
    "arm64": {
        "tool": ("https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-aarch64.AppImage",
                 "f0837e7448a0c1e4e650a93bb3e85802546e60654ef287576f46c71c126a9158"),
        "runtime": ("https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-aarch64",
                    "00cbdfcf917cc6c0ff6d3347d59e0ca1f7f45a6df1a428a0d6d8a78664d87444"),
    },
}
# What every system has. Anything else must be inside of the program.
LINUX = re.compile(r"(libc|libm|libdl|libpthread|librt|libresolv)\.so\.\d+|ld-linux.*")
WINDOWS = {"advapi32.dll", "bcrypt.dll", "cfgmgr32.dll", "comdlg32.dll", "dwmapi.dll", "gdi32.dll", "hid.dll", "imm32.dll", "kernel32.dll", "msvcrt.dll",
           "ole32.dll", "oleaut32.dll", "opengl32.dll", "rpcrt4.dll", "setupapi.dll", "shell32.dll", "shlwapi.dll", "ucrtbase.dll", "user32.dll",
           "uxtheme.dll", "version.dll", "winmm.dll", "ws2_32.dll"}
# Files of the original games must never get into a package. Enemy comes with the permission of its author.
ORIGINAL = {".adf", ".adz", ".dms", ".ipf", ".hdf", ".rom", ".lha", ".iso", ".mdf", ".dat", ".mod", ".raw", ".bin", ".zip", ".7z"}
WITH_PERMISSION = {"enemy-reborn"}


def run(*command, **options):
    return subprocess.run([str(part) for part in command], check=True, **options)


def fetch(what, folder):
    url, expected = what
    path = folder / url.rsplit("/", 1)[1]
    if not path.exists() or hashlib.sha256(path.read_bytes()).hexdigest() != expected:
        with urllib.request.urlopen(url, timeout=120) as answer:
            data = answer.read()
        if hashlib.sha256(data).hexdigest() != expected:
            raise SystemExit(f"{url} is not the expected file")
        folder.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    path.chmod(0o755)
    return path


def files(folder):
    return sorted(path for path in folder.rglob("*") if path.is_file())


def install(args, stage):
    """Fills a new folder with everything the program needs."""
    if stage.exists():
        shutil.rmtree(stage)
    run(args.cmake, "--install", args.build, "--config", args.config or "Release", "--component", "Game", "--prefix", stage, stdout=subprocess.DEVNULL)
    if args.id not in WITH_PERMISSION:
        for path in files(stage):
            if path.suffix.lower() in ORIGINAL:
                raise SystemExit(f"{path.name} looks like a file of the original game")


def check(program, needed, known):
    foreign = [name for name in needed if not known(name)]
    if foreign:
        raise SystemExit(f"{program.name} needs {', '.join(foreign)}; build it with -DREBORN_STATIC=ON")


def tar(folder, target):
    def nobody(entry):
        entry.uid = entry.gid = 0
        entry.uname = entry.gname = ""
        return entry

    with tarfile.open(target, "w:xz") as archive:
        archive.add(folder, arcname=folder.name, filter=nobody)


def linux(args, work, output, base):
    machine = {"x86_64": "x86_64", "AMD64": "x86_64", "aarch64": "arm64", "arm64": "arm64"}[args.processor]
    folder = work / base
    install(args, folder / "usr")
    for program in files(folder / "usr/bin"):
        run(args.strip or "strip", program)
        check(program, re.findall(r"\(NEEDED\).*\[(.+?)\]", run("readelf", "-d", program, capture_output=True, text=True).stdout), LINUX.fullmatch)
    os.symlink(f"usr/bin/{args.id}", folder / args.id)
    tar(folder, output / f"{base}-linux-{machine}.tar.xz")

    os.symlink(f"usr/bin/{args.id}", folder / "AppRun")
    shutil.copy2(folder / f"usr/share/applications/{args.id}.desktop", folder)
    shutil.copy2(args.icons / "icon.png", folder / f"{args.id}.png")
    os.symlink(f"{args.id}.png", folder / ".DirIcon")
    # The tool has to run here, the runtime where the package will run.
    host = {"x86_64": "x86_64", "aarch64": "arm64"}[os.uname().machine]
    tools = work / "tools"
    tool = fetch(APPIMAGE[host]["tool"], tools)
    runtime = fetch(APPIMAGE[machine]["runtime"], tools)
    target = output / f"{base}-linux-{machine}.AppImage"
    run(tool, "--no-appstream", "--runtime-file", runtime, folder, target, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
        env={**os.environ, "APPIMAGE_EXTRACT_AND_RUN": "1", "ARCH": {"x86_64": "x86_64", "arm64": "aarch64"}[machine]})


def windows(args, work, output, base):
    folder = work / base
    install(args, folder)
    for program in folder.glob("*.exe"):
        run(args.strip or "strip", program)
        check(program, re.findall(r"DLL Name:\s*(\S+)", run(args.objdump or "objdump", "-p", program, capture_output=True, text=True).stdout),
              lambda name: name.lower() in WINDOWS or name.lower().startswith(("api-ms-win-", "ext-ms-")))
    with zipfile.ZipFile(output / f"{base}-windows-x86_64-portable.zip", "w", zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for path in files(folder):
            archive.write(path, Path(base) / path.relative_to(folder))

    def name(path):
        return str(path.relative_to(folder)).replace("/", "\\").replace("$", "$$")

    folders = sorted((path for path in folder.rglob("*") if path.is_dir()), key=lambda path: -len(path.parts))
    lines = [f'Delete "$INSTDIR\\{name(path)}"' for path in files(folder)] + [f'RMDir "$INSTDIR\\{name(path)}"' for path in folders]
    remove = work / "uninstall.nsh"
    remove.write_text("\n".join([*lines, 'Delete "$INSTDIR\\Uninstall.exe"', 'RMDir "$INSTDIR"']) + "\n", encoding="utf-8")
    values = {"NAME": args.name, "ID": args.id, "KEY": args.name.replace(" ", ""), "VERSION": args.version, "ICON": args.icons / "icon.ico",
              "STAGE": folder, "FILES": remove, "OUTPUT": output / f"{base}-windows-x86_64-setup.exe"}
    run("makensis", "-V2", "-INPUTCHARSET", "UTF8", *[f"-D{key}={value}" for key, value in values.items()], Path(__file__).with_name("installer.nsi"))


def macos(args, work, output, base):
    folder = work / base
    install(args, folder)
    bundle = folder / f"{args.name}.app"
    program = bundle / "Contents/MacOS" / args.name
    run("strip", "-x", program)
    check(program, re.findall(r"^\s+(/\S+|@\S+) \(", run("otool", "-L", program, capture_output=True, text=True).stdout, re.M),
          lambda name: name.startswith(("/usr/lib/", "/System/")))
    run("codesign", "--force", "--sign", "-", bundle)
    run("ditto", "-c", "-k", "--keepParent", bundle, output / f"{base}-macos-preview.zip")


def small_icon(path):
    """The PNG file with 128 x 128 pixels inside of the icon for macOS."""
    data = path.read_bytes()
    start = data.index(b"ic07")
    return data[start + 8:start + int.from_bytes(data[start + 4:start + 8], "big")]


def web(args, _, output, base):
    """One HTML file that works without a server and without a network."""
    page = Path(__file__).with_name("web.html").read_text(encoding="utf-8")

    def packed(path):
        return base64.b64encode(gzip.compress(path.read_bytes(), 9, mtime=0)).decode()

    licences = "\n\n".join(f"{'=' * 78}\n{Path(name).name}\n\n{Path(name).read_text(encoding='utf-8', errors='replace')}" for name in args.licence if name)
    values = {"NAME": args.name, "ICON": "data:image/png;base64," + base64.b64encode(small_icon(args.icons / "icon.icns")).decode(),
              "LICENCES": html.escape(licences), "ENV": json.dumps(dict(pair.split("=", 1) for pair in args.env)), "STORE": args.store,
              "PROGRAM": packed(args.program.with_suffix(".wasm")), "CODE": packed(args.program)}
    (output / f"{base}-web.html").write_text(re.sub(r"@([A-Z]+)@", lambda match: values[match[1]], page), encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("build", "icons"):
        parser.add_argument(f"--{name}", type=lambda text: Path(text).resolve(), required=True)
    for name in ("config", "cmake", "id", "name", "version", "system", "processor", "strip", "objdump"):
        parser.add_argument(f"--{name}", default="")
    # For the browser
    parser.add_argument("--program", type=lambda text: Path(text).resolve())
    parser.add_argument("--store", default="/store")
    for name in ("env", "licence"):
        parser.add_argument(f"--{name}", action="append", default=[])
    args = parser.parse_args()
    work = args.build / "package-work"
    output = args.build / "packages"
    if output.exists():
        shutil.rmtree(output)
    output.mkdir(parents=True)
    work.mkdir(exist_ok=True)
    {"Linux": linux, "Windows": windows, "Darwin": macos, "Emscripten": web}[args.system](args, work, output, args.name.replace(" ", "-"))
    for path in files(output):
        print(f"{path.name}  {path.stat().st_size / 1e6:.1f} MB")


if __name__ == "__main__":
    main()
