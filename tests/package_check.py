#!/usr/bin/env python3
"""package.py must refuse files of the original games and programs that need foreign libraries."""
from pathlib import Path
import sys
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "packaging"))
sys.dont_write_bytecode = True
import package


def refuses(action):
    try:
        action()
    except SystemExit:
        return True
    return False


def fill(name):
    def run(*command, **_):
        stage = Path(command[command.index("--prefix") + 1])
        (stage / "bin").mkdir(parents=True)
        (stage / "bin" / name).write_text("x")
    return run


with tempfile.TemporaryDirectory() as folder:
    args = SimpleNamespace(cmake="cmake", build=folder, config="", id="some-reborn")
    for name, bad in [("some-reborn", False), ("Disk.ADF", True), ("music.mod", True), ("table.dat", True), ("read.me", False)]:
        with patch.object(package, "run", fill(name)):
            assert refuses(lambda: package.install(args, Path(folder) / "stage")) == bad, name
    args.id = "enemy-reborn"
    with patch.object(package, "run", fill("Disk.ADF")):
        assert not refuses(lambda: package.install(args, Path(folder) / "stage"))
program = Path("some-reborn")
assert not refuses(lambda: package.check(program, ["libc.so.6", "libm.so.6", "ld-linux-x86-64.so.2"], package.LINUX.fullmatch))
assert refuses(lambda: package.check(program, ["libc.so.6", "libSDL3.so.0"], package.LINUX.fullmatch))
