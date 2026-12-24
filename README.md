# Reborn Kit

The shared parts of my Amiga ports: start menu, menu of the running game, import of the original disks, window,
picture looks and settings. A port brings its theme, its texts and the game itself.

Used by [enemy-reborn](https://github.com/Baulehrer/enemy-reborn),
[hillsea-lido-reborn](https://github.com/Baulehrer/hillsea-lido-reborn),
[pinkie-reborn](https://github.com/Baulehrer/pinkie-reborn),
[slamtilt-reborn](https://github.com/Baulehrer/slamtilt-reborn) and
[universal-warrior-reborn](https://github.com/Baulehrer/universal-warrior-reborn).

## What it does

- **Start menu** with the games of a port, its title picture, the state of the imported disks and all options.
- **Menu of the running game** on Esc or the Start button of a gamepad.
- **Import** by file dialog or by dropping files on the window. The port recognises them.
- **Five looks**: Original, Retro, Retro Plus (a television with a curved tube), Enhanced and Enhanced Plus
  (edges redrawn at the resolution of the screen), with an adjustable glow.
- **Picture formats**: as large as possible, whole pixels only, and 16:9 for ports that show more of the game.
- Keyboard, mouse and gamepad everywhere, English and German, sharp text at every resolution.

It needs C++20, CMake 3.20, SDL 3.4 and OpenGL 3.3 (or OpenGL ES 3.0, or WebGL 2 in the browser).

## Using it

```cmake
add_subdirectory(reborn-kit)
target_link_libraries(my-port PRIVATE reborn::kit)
reborn_embed(my-port my_port_menu "logo|resources/logo.png")   # files inside the program
```

A port derives from `reborn::Port` (`include/reborn/shell.hpp`), creates a `reborn::Shell` with its
`reborn::Theme` and shows its pictures with `Shell::show()`. `tests/gallery.cpp` is a small complete example.

```sh
cmake -B build && cmake --build build
ctest --test-dir build
build/reborn_gallery
```

## Packages

`cmake/port.cmake` is the part that is the same in all ports. Each has a copy of it as `cmake/reborn-kit.cmake`, which finds
the kit in the folder beside the port or downloads it, and builds SDL into the program with `-DREBORN_STATIC=ON`.
`reborn_package()` then adds the target `package-files`:

| System | Files in `BUILD/packages` |
|---|---|
| Linux | `NAME-linux-x86_64.AppImage` and `.tar.xz`, or `arm64` |
| Windows | `NAME-windows-x86_64-setup.exe` and `-portable.zip` |
| macOS | `NAME-macos-preview.zip`, for Apple and Intel processors |
| Browser | `NAME-web.html`, everything in one file |

`packaging/build.sh linux|windows|macos|web` does all of it on a fresh system, for example in a container:

```sh
docker run --rm -v "$PWD/..:/src" -w /src/my-port ubuntu:22.04 sh ../reborn-kit/packaging/build.sh linux
```

It needs `ubuntu:22.04` for Linux, `debian:bookworm` for Windows, and `emscripten/emsdk:4.0.20` for the browser. The macOS
package can only be made on a Mac.

On GitHub a port calls [port.yml](.github/workflows/port.yml), which builds all of them, installs and removes the Windows
package on a real Windows, and prepares a release as a draft for a tag like `v1.2.0`:

```yaml
jobs:
  packages:
    uses: Baulehrer/reborn-kit/.github/workflows/port.yml@v1.0.0
    permissions:
      contents: write
    with:
      name: My-Port
      tests: ^unit$   # those that work without the original game
```

## Browser version

A port with `WEB_STORE` in its `reborn_package()` can also be built with Emscripten. The file contains the program and its
data, keeps imported disks and settings in the store of the browser, and shows the same menus. It needs WebAssembly with
JSPI: Firefox, or Chrome and Edge from version 137 on. `tests/web_check.cjs` plays through it in both.

## Test scripts

With `REBORN_SCRIPT=file` a program plays the commands of a file instead of waiting for a player, and time no longer
depends on the computer. `REBORN_SIZE=1920x1080` sets the size of the window.

| Command | Effect |
|---|---|
| `wait N` | Lets N pictures pass |
| `key NAME`, `hold NAME N` | Presses a key, or holds it for N pictures; `_` stands for a space in the name |
| `press N` | Presses a gamepad button by its SDL number |
| `click X Y`, `move X Y` | Uses the mouse |
| `import FILE` | Imports a file |
| `size W H` | Changes the size of the window |
| `shot FILE` | Saves the window as a PNG file |
| `quit` | Ends the program |

## Licence

MIT, see [LICENSE](LICENSE). Shaders, font and image reader have their own free licences, see
[LICENSES.txt](LICENSES.txt).
