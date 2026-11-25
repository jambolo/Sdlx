#!/usr/bin/env bash
set -euo pipefail

# Build and test this checkout headless inside WSL.
# Outer mode (no arguments, from Git Bash): check prerequisites, then re-run this
# script inside WSL with --in-wsl <root>. Inner mode runs in Linux.

if [ "${1:-}" = "--in-wsl" ]; then
    root="${2:?check-linux: --in-wsl needs a root}"
    key="$(basename "$root")-$(printf '%s' "$root" | md5sum | cut -c1-8)"
    base="$HOME/sdlx-wsl"
    build="$base/build/$key"
    deps="$base/deps"
    mkdir -p "$base/build" "$build"

    cache_complete() {
        local d
        for d in sdl3-src sdl3_image-src googletest-src; do
            [ -f "$deps/$d/CMakeLists.txt" ] || return 1
        done
        return 0
    }

    rc=0
    if cache_complete; then
        SDLX_DEPS_DIR="$deps" bash "$root/tools/build-and-test.sh" "$build" || rc=$?
    else
        SDLX_DEPS_DIR= bash "$root/tools/build-and-test.sh" "$build" || rc=$?
        if [ -d "$build/_deps/sdl3-src" ] && [ -d "$build/_deps/sdl3_image-src" ] \
            && [ -d "$build/_deps/googletest-src" ] && ! cache_complete; then
            tmp="$(mktemp -d "$base/tmp.XXXXXX")"
            cp -a "$build/_deps/sdl3-src" "$build/_deps/sdl3_image-src" \
                "$build/_deps/googletest-src" "$tmp/" || true
            mv "$tmp" "$deps" 2>/dev/null || true
            rm -rf "$tmp"
        fi
    fi
    exit "$rc"
fi

distro="${SDLX_WSL_DISTRO:-Ubuntu}"

if ! command -v wsl.exe >/dev/null 2>&1; then
    echo "check-linux: missing prerequisite: WSL (wsl.exe not found)" >&2
    exit 2
fi

if ! MSYS_NO_PATHCONV=1 wsl.exe -d "$distro" -- true </dev/null >/dev/null 2>&1; then
    echo "check-linux: missing prerequisite: WSL distro $distro" >&2
    exit 2
fi

cmake_ok=0
ver="$(MSYS_NO_PATHCONV=1 wsl.exe -d "$distro" -- cmake --version </dev/null 2>/dev/null | tr -d '\0\r' | head -n 1 || true)"
if [[ "$ver" =~ cmake\ version\ ([0-9]+)\.([0-9]+) ]]; then
    major="${BASH_REMATCH[1]}"
    minor="${BASH_REMATCH[2]}"
    if [ "$major" -gt 3 ] || { [ "$major" -eq 3 ] && [ "$minor" -ge 25 ]; }; then
        cmake_ok=1
    fi
fi
if [ "$cmake_ok" -ne 1 ]; then
    echo "check-linux: missing prerequisite: CMake 3.25 or newer in WSL distro $distro" >&2
    exit 2
fi

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
winroot="$(cygpath -m "$root")"
drive="$(printf '%s' "${winroot:0:1}" | tr '[:upper:]' '[:lower:]')"
wslroot="/mnt/$drive${winroot:2}"

rc=0
MSYS_NO_PATHCONV=1 wsl.exe -d "$distro" -- bash "$wslroot/tools/check-linux.sh" --in-wsl "$wslroot" </dev/null || rc=$?
exit "$rc"
