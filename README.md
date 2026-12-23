# Reborn Kit

The shared parts of my Amiga ports: start menu, menu of the running game, import of the original disks, window,
picture looks and settings. A port brings its theme, its texts and the game itself.

Used by [enemy-reborn](https://github.com/Baulehrer/enemy-reborn),
[hillsea-lido-reborn](https://github.com/Baulehrer/hillsea-lido-reborn),
[pinkie-reborn](https://github.com/Baulehrer/pinkie-reborn),
[slamtilt-reborn](https://github.com/Baulehrer/slamtilt-reborn) and universal-warrior-reborn.

## What it does

- **Start menu** with the games of a port, its title picture, the state of the imported disks and all options.
- **Menu of the running game** on Esc or the Start button of a gamepad.
- **Import** by file dialog or by dropping files on the window. The port recognises them.
- **Five looks**: Original, Retro, Retro Plus (a television with a curved tube), Enhanced and Enhanced Plus
  (edges redrawn at the resolution of the screen), with an adjustable glow.
- **Picture formats**: as large as possible, whole pixels only, and 16:9 for ports that show more of the game.
- Keyboard, mouse and gamepad everywhere, English and German, sharp text at every resolution.

It needs C++20, CMake 3.20, SDL 3.4 and OpenGL 3.3 (or OpenGL ES 3.0).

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
