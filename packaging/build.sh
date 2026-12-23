#!/bin/sh
# build.sh linux|windows|macos|web [CMAKE OPTIONS]: makes the packages of the port in the current folder, in build/SYSTEM/packages.
#
# For fresh systems, as in .github/workflows/port.yml: linux in the container ubuntu:22.04, windows in debian:bookworm
# (built with MinGW), web in emscripten/emsdk:4.0.20, macos on a Mac. TESTS is a pattern for the tests to run, TARGETS
# what has to be built for them.
set -eu
kit=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
system=$1
shift
export DEBIAN_FRONTEND=noninteractive
packages() {
    apt-get update -q >/dev/null
    apt-get install -qy --no-install-recommends "$@" >/dev/null
}
jobs=$(getconf _NPROCESSORS_ONLN)
build="build/$system"
case $system in
linux)
    packages ca-certificates cmake curl file g++ git ninja-build patch pkg-config python3 xz-utils \
        libasound2-dev libdbus-1-dev libdecor-0-dev libdrm-dev libegl1-mesa-dev libgbm-dev libgl1-mesa-dev libgles2-mesa-dev \
        libibus-1.0-dev libpipewire-0.3-dev libpulse-dev libudev-dev libusb-1.0-0-dev libwayland-dev libx11-dev libxcursor-dev \
        libxext-dev libxfixes-dev libxi-dev libxkbcommon-dev libxrandr-dev libxss-dev libxtst-dev wayland-protocols
    set -- -G Ninja "$@"
    ;;
windows)
    packages ca-certificates cmake g++-mingw-w64-x86-64-posix git ninja-build nsis patch python3 xz-utils
    set -- -G Ninja "-DCMAKE_TOOLCHAIN_FILE=$kit/packaging/mingw.cmake" "$@"
    ;;
macos)
    set -- "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 "$@"
    ;;
web)
    set -- "-DCMAKE_TOOLCHAIN_FILE=$EMSDK/upstream/emscripten/cmake/Modules/Platform/Emscripten.cmake" "$@"
    ;;
*)
    sed -n '2,6s/^# *//p' "$0"
    exit 2
    ;;
esac
case $system in windows | web) TESTS= ;; esac
testing=OFF
[ -n "${TESTS:-}" ] && testing=ON
cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=Release -DREBORN_STATIC=ON "-DREBORN_KIT_DIR=$kit" "-DBUILD_TESTING=$testing" "$@"
if [ -n "${TESTS:-}" ]; then
    cmake --build "$build" -j "$jobs" ${TARGETS:+--target $TARGETS}
    ctest --test-dir "$build" -R "$TESTS" --output-on-failure --no-tests=error
fi
cmake --build "$build" -j "$jobs" --target package-files
