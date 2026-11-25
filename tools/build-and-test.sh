#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

case "$(uname -s)" in
  MINGW*|MSYS*|CYGWIN*) PRESET=ci; WIN=1 ;;
  Linux) PRESET=ci-linux; WIN=0 ;;
  *) echo "build-and-test.sh: unsupported platform" >&2; exit 1 ;;
esac

# Path as given to cmake/ctest.
np() { if [ "$WIN" = 1 ]; then cygpath -m "$1"; else printf '%s\n' "$1"; fi; }

BUILD="${1:-$ROOT/build}"
case "$BUILD" in
  /*|[A-Za-z]:*) ;;
  *) BUILD="$PWD/$BUILD" ;;
esac
BUILD="$(np "$BUILD")"

NAMES=(sdl3-src sdl3_image-src googletest-src)

configured() {
  local cache="$BUILD/CMakeCache.txt" c
  [ -f "$cache" ] || return 1
  c="$(tr -d '\r' < "$cache")"
  grep -q '^Sdlx_WARNINGS_AS_ERRORS:BOOL=ON' <<<"$c" &&
    grep -q '^Sdlx_BUILD_TESTS:BOOL=ON' <<<"$c" &&
    grep -q '^CMAKE_VERIFY_INTERFACE_HEADER_SETS:[A-Z]*=ON' <<<"$c"
}

require_deps() {
  local n
  for n in "${NAMES[@]}"; do
    if [ ! -f "$1/$n/CMakeLists.txt" ]; then
      echo "build-and-test.sh: missing dependency directory $1/$n" >&2
      exit 1
    fi
  done
}

DEPS=""
decide_deps() {
  if [ -n "${SDLX_DEPS_DIR:-}" ]; then
    DEPS="$(np "$SDLX_DEPS_DIR")"
    require_deps "$DEPS"
  elif [ -n "${SDLX_DEPS_DIR+x}" ]; then
    return 0
  else
    local common primary here n all=1 b p
    common="$(git -C "$ROOT" rev-parse --path-format=absolute --git-common-dir 2>/dev/null)" || return 0
    primary="$(dirname "$common")"
    here="$(np "$ROOT")"
    primary="$(np "$primary")"
    for n in "${NAMES[@]}"; do
      [ -d "$primary/build/_deps/$n" ] || all=0
    done
    b="$BUILD"; p="$primary/build"
    if [ "$WIN" = 1 ]; then b="${b,,}"; p="${p,,}"; fi
    if [ "$all" = 1 ]; then
      [ "$b" = "$p" ] || DEPS="$primary/build/_deps"
    elif [ "$here" != "$primary" ]; then
      for n in "${NAMES[@]}"; do
        if [ ! -d "$primary/build/_deps/$n" ]; then
          echo "build-and-test.sh: missing dependency directory $primary/build/_deps/$n" >&2
          exit 1
        fi
      done
    fi
  fi
}

if ! configured; then
  decide_deps
  OPTS=()
  if [ -n "$DEPS" ]; then
    OPTS=("-DFETCHCONTENT_SOURCE_DIR_SDL3=$DEPS/sdl3-src"
          "-DFETCHCONTENT_SOURCE_DIR_SDL3_IMAGE=$DEPS/sdl3_image-src"
          "-DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=$DEPS/googletest-src")
  fi
  (cd "$ROOT" && cmake --preset "$PRESET" -B "$BUILD" "${OPTS[@]}")
fi

JOBS="$(nproc)"
cmake --build "$BUILD" --config Release --parallel "$JOBS"
cmake --build "$BUILD" --config Release --parallel "$JOBS" --target Sdlx_verify_interface_header_sets
ctest --test-dir "$BUILD" -C Release --output-on-failure --no-tests=error
