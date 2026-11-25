# implementation-m1 — Brief

## Goal
Milestone 1 (Verification tooling) of the Sdlx implementation project: deliver one-line gate commands for every later milestone (`tools/build-and-test.sh`, `tools/check-linux.sh`), make a worker's build tree cheap and network-free in a git worktree, and deliver SDL coverage accounting (`tools/SdlCoverage.cmake` + `docs/sdl-exclusions.txt`). No library code.

## Context

### Repository
- product: Sdlx, a C++17 static library wrapping SDL3 (namespace `Sdlx`). Repo root (primary checkout): `C:/Users/John/Projects/Sdlx` (Git Bash: `/c/Users/John/Projects/Sdlx`; WSL: `/mnt/c/Users/John/Projects/Sdlx`).
- working branch: `milestone/1-verification-tooling`; integration branch `develop` (at plan time `develop` and the working branch are both at `83a73fdbeba6700f15fa50c531b4711b14b2957e`).
- layout: `include/Sdlx/*.h` public headers (24); `src/*.cpp` (24); `test/*.cpp` (each becomes executable `Sdlx_<filename>`); `cmake/`; `docs/claude-implementation-plan-for-reference.md` (design reference); `implementation-artifacts/` (pipeline artifacts); `CMakeLists.txt`; `CMakePresets.json`; `DEVELOPMENT.md`; `README.md`; `CLAUDE.md`.
- `tools/` does not exist yet. `.gitattributes` does not exist yet. `docs/sdl-exclusions.txt` does not exist yet.
- `.gitignore` already ignores `[Bb]uild/`, `[Bb]uild-*/`, `CMakeCache.txt`, `Testing/`.

### Host environment (Windows)
- Windows 11, shell Git Bash (MSYS2 bash; `uname -s` prints `MINGW64_NT-...`). `cygpath` is available. `nproc` is available.
- on PATH: `cmake` 4.4.4, `ctest`, `git`, `wsl.exe`, `doxygen` 1.18.0.
- git: `core.autocrlf=true`. Consequences: (a) a text file is checked out with CRLF unless `.gitattributes` says otherwise; (b) a `*.sh` with CRLF fails in bash (`$'\r': command not found`), in WSL and in Git Bash; (c) files git writes into the primary checkout (e.g. `build/_deps/sdl3-src/include/SDL3/*.h`, `docs/sdl-exclusions.txt`) have CRLF line endings.
- `build/CMakeCache.txt` and every CMake cache on Windows has CRLF line endings: never anchor a grep on a cache line with `$` unless CR is stripped first.
- `cmake -E echo <text>` writes `<text>\n` to stdout (LF). `message(STATUS ...)` writes to stdout with a `-- ` prefix; `message()`/`message(NOTICE ...)` write to stderr; `message(FATAL_ERROR ...)` writes to stderr and makes `cmake -P` exit 1.
- MSYS path conversion: Git Bash rewrites arguments that look like POSIX paths (`/c/...`) when calling native programs. Pass native tools mixed-style Windows paths from `cygpath -m <path>` (e.g. `C:/Users/John/sb/x`).
- Long paths: a dependency `git clone` under a long path fails on Windows ("Filename too long", SDL3_image). Worker worktrees live at `C:/Users/John/Projects/worktrees/<plan>-<id>`. Convention for a short build directory outside a worktree: `$HOME/sb/<name>` (Git Bash; `$HOME` is `/c/Users/John`, so `C:/Users/John/sb/<name>`).

### Primary build tree `build/` (current state)
- generator Visual Studio 17 2022 (multi-config); `Sdlx_BUILD_TESTS:BOOL=ON`; configured WITHOUT the presets: no `Sdlx_WARNINGS_AS_ERRORS` entry, no `CMAKE_VERIFY_INTERFACE_HEADER_SETS` entry.
- dependency sources (fetched, complete): `C:/Users/John/Projects/Sdlx/build/_deps/sdl3-src`, `.../build/_deps/sdl3_image-src`, `.../build/_deps/googletest-src`.
- SDL headers: `C:/Users/John/Projects/Sdlx/build/_deps/sdl3-src/include/SDL3/*.h` (CRLF line endings).
- `build/ci/` also exists (made by `cmake --workflow --preset ci`; its cache has `Sdlx_WARNINGS_AS_ERRORS:BOOL=ON` and `CMAKE_VERIFY_INTERFACE_HEADER_SETS:UNINITIALIZED=ON` — note the type `UNINITIALIZED`).
- test executables: `build/test/Release/Sdlx_<name>.exe`.

### CMake facts
- `CMakeLists.txt`: `cmake_minimum_required(VERSION 3.24...4.5)`. Fetches with FetchContent: `GoogleTest` (v1.18.0, only when tests are on), `SDL3` (`release-3.4.20`, shallow), `SDL3_image` (`release-3.4.8`, shallow, no submodules). SDL3 and SDL3_image use `FIND_PACKAGE_ARGS 3 CONFIG`, so an installed SDL3 config package is preferred if one exists.
- fetched sources land in `<build dir>/_deps/sdl3-src`, `<build dir>/_deps/sdl3_image-src`, `<build dir>/_deps/googletest-src`.
- reuse fetched sources without network: configure with `-DFETCHCONTENT_SOURCE_DIR_SDL3=<dir>/sdl3-src -DFETCHCONTENT_SOURCE_DIR_SDL3_IMAGE=<dir>/sdl3_image-src -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=<dir>/googletest-src`. With these set, FetchContent performs no download and no clone.
- `CMakePresets.json` (version 6, needs CMake 3.25+). Configure presets: hidden `base` (`binaryDir` `${sourceDir}/build/${presetName}`, `CMAKE_BUILD_TYPE=Release`), hidden `headless` (`SDL_UNIX_CONSOLE_BUILD=ON`, `SDL_X11=OFF`, `SDL_WAYLAND=OFF`), hidden `checks` (`Sdlx_BUILD_TESTS=ON`, `Sdlx_WARNINGS_AS_ERRORS=ON`, `CMAKE_VERIFY_INTERFACE_HEADER_SETS=ON`, `CMAKE_EXPORT_COMPILE_COMMANDS=ON`); `ci` = base+checks (Windows CI); `ci-linux` = base+checks+headless (Linux CI). No preset sets a generator. Build presets `ci`, `ci-verify` (target `Sdlx_verify_interface_header_sets`), `ci-linux`, `ci-linux-verify`; test presets `ci`, `ci-linux` (output on failure, no-tests=error). Workflow presets `ci`, `ci-linux`.
- commands that work today, from a checkout root in Git Bash:
  - whole CI configuration: `cmake --workflow --preset ci` (Windows) / `cmake --workflow --preset ci-linux` (Linux); builds in `build/ci` / `build/ci-linux`.
  - configure into another directory: `cmake --preset ci -B <dir>` (`-B` overrides the preset's `binaryDir`; must be run with the checkout root as current directory, since presets are read from `./CMakePresets.json`). Extra `-D` options may follow.
  - the build and test presets cannot be pointed at another directory, so build and test such a tree directly:
    - `cmake --build <dir> --config Release`
    - `cmake --build <dir> --config Release --target Sdlx_verify_interface_header_sets`
    - `ctest --test-dir <dir> -C Release --output-on-failure --no-tests=error`
- an existing cache keeps its generator when reconfigured with `--preset ci -B <dir>` (no preset names a generator). A fresh tree gets CMake's default generator: newest Visual Studio on Windows, Unix Makefiles on Linux (`ninja` is not installed in WSL).
- after configuring with a `ci*` preset the cache contains `Sdlx_WARNINGS_AS_ERRORS:BOOL=ON`, `Sdlx_BUILD_TESTS:BOOL=ON`, and `CMAKE_VERIFY_INTERFACE_HEADER_SETS:<TYPE>=ON` (type may be `UNINITIALIZED` or `BOOL`).
- baseline: the Windows CI configuration passed at the baseline (508 tests, no warnings, 24 headers verified). A gate failure is a real regression, not tool noise.
- a new build tree compiles SDL3 from source: several minutes.

### WSL environment
- distro `Ubuntu` (22.04.5); `/usr/bin/cmake` 4.5.0; `g++` 11.4.0; `make`; `git` 2.34.1; 16 cores; WSL home `/home/john`, on the WSL ext4 filesystem. Missing: `ninja`. `sudo` needs a password: never use it; install nothing.
- the Windows repo is visible at `/mnt/c/Users/John/Projects/Sdlx`; worktrees at `/mnt/c/Users/John/Projects/worktrees/<name>`. Windows path `C:/X/Y` maps to `/mnt/c/X/Y` (drive letter lower-cased).
- calling WSL from Git Bash: prefix `MSYS_NO_PATHCONV=1` and run a script file with arguments: `MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu -- bash <wsl path of script> <args...>`. Do NOT use an inline `bash -c '...$var...'` / `bash -lc`: variables are lost or expanded by the launching shell. Arguments passed positionally to a script file arrive intact. The exit status of the Linux command is returned by `wsl.exe`.
- `wsl.exe` prints its own messages (e.g. for an unknown distro) in UTF-16 with NUL bytes; `wsl.exe -d NoSuchDistro -- true` exits non-zero. Redirect `wsl.exe` probes to `/dev/null`.
- `MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu --cd '~' -- test -f <path relative to WSL home>` tests a WSL file from Git Bash (verified).
- git inside WSL cannot be relied on for a checkout under `/mnt/c`: a Windows worktree's `.git` file holds a Windows path (`gitdir: C:/...`), and WSL git may refuse the repo for "dubious ownership". Scripts running in WSL must not need git.
- a fetched SDL3 configures on Linux only with the headless flags (the `ci-linux` preset has them); otherwise it needs X11/Wayland development packages that are not installed.
- the Windows-fetched sources under `build/_deps` have CRLF line endings and live under `/mnt/c`: never use them from WSL.

### SDL coverage facts (SDL 3.4.20, the pinned version)
- a declaration is a line in `<SDL include dir>/*.h` containing `extern SDL_DECLSPEC`; every such line (all 1271) also contains `SDLCALL` followed by whitespace and the function name (identifier `[A-Za-z0-9_]+`) on the same line. No name is declared twice.
- 52 headers have at least one declaration; 1271 declarations in total. Headers with zero declarations include `SDL.h`, `SDL_bits.h`, `SDL_endian.h`, `SDL_intrin.h`, `SDL_keycode.h`, `SDL_scancode.h`, `SDL_egl.h`, `SDL_opengl*.h`, `SDL_test*.h`, `SDL_main_impl.h`, `SDL_oldnames.h`.
- "called by Sdlx" = the name followed by optional whitespace and `(` appears in any file under `src/` or `include/Sdlx/`. This rule yields exactly 365 declared names at the baseline (4 more names appear only without `(`, in comments: `SDL_GetClosestFullscreenDisplayMode`, `SDL_GetError`, `SDL_GetFullscreenDisplayModes`, `SDL_GetRenderDriver` — these must NOT count). A match need not check the preceding character (CMake regex has no `\b`); at the baseline that gives the same 365.
- per-header declared counts: SDL_assert.h 6, SDL_asyncio.h 11, SDL_atomic.h 16, SDL_audio.h 58, SDL_blendmode.h 1, SDL_camera.h 15, SDL_clipboard.h 11, SDL_cpuinfo.h 19, SDL_dialog.h 4, SDL_error.h 5, SDL_events.h 20, SDL_filesystem.h 11, SDL_gamepad.h 73, SDL_gpu.h 97, SDL_guid.h 2, SDL_haptic.h 31, SDL_hidapi.h 23, SDL_hints.h 8, SDL_init.h 10, SDL_iostream.h 48, SDL_joystick.h 58, SDL_keyboard.h 24, SDL_loadso.h 3, SDL_locale.h 1, SDL_log.h 18, SDL_main.h 6, SDL_messagebox.h 2, SDL_metal.h 3, SDL_misc.h 1, SDL_mouse.h 24, SDL_mutex.h 28, SDL_pen.h 1, SDL_pixels.h 11, SDL_platform.h 1, SDL_power.h 1, SDL_process.h 9, SDL_properties.h 21, SDL_rect.h 10, SDL_render.h 102, SDL_sensor.h 14, SDL_stdinc.h 166, SDL_storage.h 17, SDL_surface.h 65, SDL_system.h 33, SDL_thread.h 14, SDL_time.h 9, SDL_timer.h 10, SDL_touch.h 4, SDL_tray.h 23, SDL_version.h 2, SDL_video.h 114, SDL_vulkan.h 7.
- functions referenced by the exclusions seed:
  - `SDL_timer.h`: ticks/counters/delays `SDL_GetTicks`, `SDL_GetTicksNS`, `SDL_GetPerformanceCounter`, `SDL_GetPerformanceFrequency`, `SDL_Delay`, `SDL_DelayNS`, `SDL_DelayPrecise`; callback timers (tier 1 item 1.10, stay missing) `SDL_AddTimer`, `SDL_AddTimerNS`, `SDL_RemoveTimer`.
  - `SDL_filesystem.h`: file operations `SDL_CreateDirectory`, `SDL_EnumerateDirectory`, `SDL_RemovePath`, `SDL_RenamePath`, `SDL_CopyFile`, `SDL_GetPathInfo`, `SDL_GetCurrentDirectory`; paths (item 2.4) `SDL_GetBasePath`, `SDL_GetPrefPath`, `SDL_GetUserFolder`, `SDL_GlobDirectory`.
  - `SDL_stdinc.h` environment functions (item 3.1): `SDL_GetEnvironment`, `SDL_CreateEnvironment`, `SDL_GetEnvironmentVariable`, `SDL_GetEnvironmentVariables`, `SDL_SetEnvironmentVariable`, `SDL_UnsetEnvironmentVariable`, `SDL_DestroyEnvironment`. (`SDL_getenv`, `SDL_getenv_unsafe`, `SDL_setenv_unsafe`, `SDL_unsetenv_unsafe` are libc replacements and stay excluded.)
  - `SDL_video.h` EGL functions (item 3.7): `SDL_EGL_GetProcAddress`, `SDL_EGL_GetCurrentDisplay`, `SDL_EGL_GetCurrentConfig`, `SDL_EGL_GetWindowSurface`, `SDL_EGL_SetAttributeCallbacks` — matched by pattern `SDL_EGL_*`.
  - `SDL_gpu.h` GDK functions (item 3.8): `SDL_GDKSuspendGPU`, `SDL_GDKResumeGPU` — matched by pattern `SDL_GDK*` (which also matches `SDL_GDKSuspendComplete` in `SDL_main.h`, already deferred 3.8 by its header; harmless).
- design reference basis (`docs/claude-implementation-plan-for-reference.md`): §3 item 0.3 "A CMake script (`cmake -P`, so no new tool) that lists every function SDL declares and marks each one wrapped (Sdlx calls it), excluded (listed with a reason in `docs/sdl-exclusions.txt`) or missing"; §5 "Not wrapped" gives the exclusion reasons; §3 tier 2 (items 2.1–2.8) and tier 3 (3.1–3.9) give the deferred item numbers. Sdlx still calls some excluded functions internally (`SDL_free`, `SDL_SetError`, `SDL_Delay`).

## Constraints

### Global
- Files this milestone may create or change: `tools/build-and-test.sh`, `tools/check-linux.sh`, `tools/SdlCoverage.cmake`, `docs/sdl-exclusions.txt`, `.gitattributes`, `DEVELOPMENT.md`. Optional helper files under `tools/` only if a step requires one. Nothing else: no change to `CMakeLists.txt`, `CMakePresets.json`, `.github/`, `src/`, `include/`, `test/`, `cmake/`, `README.md`, `CLAUDE.md`, `.gitignore`.
- `CMakePresets.json` and `.github/workflows/*` are read-only: the tools use the presets, never copy their cache variables (`Sdlx_WARNINGS_AS_ERRORS`, `CMAKE_VERIFY_INTERFACE_HEADER_SETS`, `SDL_UNIX_CONSOLE_BUILD`, ...) onto a command line.
- Never write anything under the primary checkout's `build/` from a worker or test run (read-only use of `build/_deps/*-src` and the SDL headers is allowed). Never edit fetched dependency sources.
- No `sudo`, no package installation, no `git push`. Do not change `project(... VERSION ...)`.
- The scripts are bash (`#!/usr/bin/env bash`, `set -euo pipefail`), LF line endings, committed with executable mode (`git add --chmod=+x <file>`; `git ls-files -s` shows `100755`).
- Every script must work when invoked by path from any current directory; it finds the checkout root from its own location (`"$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"` for bash; `${CMAKE_CURRENT_LIST_DIR}/..` for CMake).

### `.gitattributes`
- Contains `*.sh text eol=lf` (so `git check-attr eol tools/build-and-test.sh` prints `tools/build-and-test.sh: eol: lf`). It must be committed to the working branch BEFORE any `*.sh` file: a `.sh` merged into the primary checkout while no `.gitattributes` exists is written with CRLF and stays CRLF.

### `tools/build-and-test.sh [<build-dir>]`
- Platform: Git Bash on Windows (`uname -s` matches `MINGW*|MSYS*|CYGWIN*`) → preset `ci`; Linux (`uname -s` = `Linux`) → preset `ci-linux`; anything else → print one line and exit 1.
- `<build-dir>`: optional; relative paths resolve against the current directory at invocation; default `<checkout root>/build`. On Windows every path given to `cmake`/`ctest` is converted with `cygpath -m`.
- Configured test: the tree counts as configured only if `<build-dir>/CMakeCache.txt` exists AND contains lines starting `Sdlx_WARNINGS_AS_ERRORS:BOOL=ON`, `Sdlx_BUILD_TESTS:BOOL=ON` and matching `^CMAKE_VERIFY_INTERFACE_HEADER_SETS:[A-Z]*=ON` (tolerate CRLF). Otherwise configure: from the checkout root, `cmake --preset <preset> -B <build-dir> [dependency options]`. This covers the primary `build/`, which must end up reconfigured with the `ci` preset (its generator is kept).
- Dependency sources (decided only when configuring):
  1. environment variable `SDLX_DEPS_DIR` set and non-empty → it must contain `sdl3-src`, `sdl3_image-src`, `googletest-src` (each with a `CMakeLists.txt`); pass the three `FETCHCONTENT_SOURCE_DIR_*` options pointing at them; if incomplete, print one line naming the missing directory and exit 1.
  2. `SDLX_DEPS_DIR` set to the empty string → pass nothing (normal FetchContent, may download).
  3. `SDLX_DEPS_DIR` unset → find the primary checkout root as the parent of `git -C <checkout root> rev-parse --path-format=absolute --git-common-dir` (tolerate git failure: treat as "no primary"). If `<primary>/build/_deps/{sdl3-src,sdl3_image-src,googletest-src}` all exist and `<build-dir>` is not `<primary>/build` itself (compare normalized absolute paths), pass the three `FETCHCONTENT_SOURCE_DIR_*` options pointing at them. If the checkout is a worktree (checkout root ≠ primary root) and they do not all exist, print one line naming the missing directory and exit 1 (a worktree build must never download or clone). Otherwise pass nothing.
- Then, stopping at the first failure with that command's non-zero exit status: `cmake --build <dir> --config Release --parallel <nproc>`; `cmake --build <dir> --config Release --parallel <nproc> --target Sdlx_verify_interface_header_sets`; `ctest --test-dir <dir> -C Release --output-on-failure --no-tests=error` (serial, as CI runs it).
- Exit 0 only if configure (when needed), build, header verification and every test pass.
- The script text must contain the literal strings `--preset` and `Sdlx_verify_interface_header_sets` (checked by grep in the DoD).

### `tools/check-linux.sh`
- Run from Git Bash on Windows (at any checkout or worktree root, or by path). Builds and tests the checkout containing the script, headless, inside WSL, by running that checkout's `tools/build-and-test.sh` under Linux (preset `ci-linux`) with source dir `/mnt/c/...` of the checkout.
- Distro: `Ubuntu`, overridable by environment variable `SDLX_WSL_DISTRO` (used for testing the prerequisite message).
- Prerequisites, checked in this order; on the first one missing, print exactly ONE line (to stderr) and exit 2, with no other output (silence `wsl.exe`'s own output):
  - `wsl.exe` not on PATH → `check-linux: missing prerequisite: WSL (wsl.exe not found)`
  - distro does not start (`wsl.exe -d <distro> -- true` fails) → `check-linux: missing prerequisite: WSL distro <distro>`
  - `cmake` missing in the distro or older than 3.25 → `check-linux: missing prerequisite: CMake 3.25 or newer in WSL distro <distro>`
- Invocation into WSL: `MSYS_NO_PATHCONV=1 wsl.exe -d <distro> -- bash <wsl path of a script file> <args...>` (see WSL environment); never an inline `bash -c` with variables.
- WSL filesystem layout (all on the WSL filesystem, never under `/mnt/`):
  - build tree: `$HOME/sdlx-wsl/build/<key>`, `<key>` = `<basename of checkout root>-<first 8 hex chars of md5sum of the checkout's WSL path>`.
  - shared dependency cache: `$HOME/sdlx-wsl/deps/{sdl3-src,sdl3_image-src,googletest-src}`.
  - if the cache is complete, run build-and-test with `SDLX_DEPS_DIR=$HOME/sdlx-wsl/deps` (no network). If not, run it with `SDLX_DEPS_DIR=` (empty: fetch normally into the build tree's `_deps`); afterwards, if `<build>/_deps/{sdl3-src,sdl3_image-src,googletest-src}` all exist, copy them into the cache (copy to a temporary directory under `$HOME/sdlx-wsl/`, then `mv` into place; ignore a lost race).
- Exit status: 0 only if build, header verification and tests pass in WSL; 2 for a missing prerequisite; otherwise non-zero (the inner status).

### `tools/SdlCoverage.cmake` (run with `cmake [-D...] -P tools/SdlCoverage.cmake`)
- Starts with `cmake_minimum_required(VERSION 3.24...4.5)`. Uses only CMake script commands; no new tool.
- Inputs:
  - `SDL_INCLUDE_DIR` (optional `-D`): directory holding `SDL_*.h`. Default resolution: `<checkout root>/build/_deps/sdl3-src/include/SDL3` if it exists; else `<primary root>/build/_deps/sdl3-src/include/SDL3`, primary root = parent of `git rev-parse --path-format=absolute --git-common-dir` run in the checkout root via `execute_process`; else `FATAL_ERROR` naming the paths tried.
  - `HEADERS` (optional `-D`): comma-separated header file names (e.g. `SDL_thread.h,SDL_tray.h`; surrounding spaces trimmed) or `all`. Defined but empty → `FATAL_ERROR`. A name that is not a file in the SDL include dir → `FATAL_ERROR` naming it.
  - exclusions file `<checkout root>/docs/sdl-exclusions.txt` (missing → `FATAL_ERROR`).
- All inputs may have CRLF line endings: strip `\r` before parsing.
- Declared: every `extern SDL_DECLSPEC` line of every `*.h` in the include dir; name = identifier after `SDLCALL`; header = the file name.
- Called: names matched by `SDL_[A-Za-z0-9_]+[ \t\r\n]*\(` in every file (recursive) under `<checkout root>/src` and `<checkout root>/include/Sdlx`. Use per-name flag variables or a single pass, not a nested scan per declaration.
- State of each declared function, first rule that applies: (1) called → `wrapped`; (2) an exact function entry in the exclusions file → its state; (3) a pattern function entry (`<prefix>*`) whose prefix starts the name → its state (if two patterns match, the longer prefix wins); (4) a header entry for its header → its state; (5) else `missing`.
- Exclusions file format (one entry per line; blank lines and lines whose first non-blank character is `#` are ignored; fields separated by runs of spaces/tabs):
  - `excluded <entry> <reason text>` — reason required (non-empty).
  - `deferred <entry> <item>` — `<item>` matches `^[23]\.[0-9]+$` (tier 2 or 3 item number); text after it is allowed and ignored.
  - `<entry>` ending in `.h` is a header entry (the file must exist in the SDL include dir; it may have zero declarations); otherwise a function entry: an exact declared name, or a pattern ending in `*` that matches at least one declared name.
  - malformed line, unknown header, function entry matching nothing, duplicate entry → `FATAL_ERROR` with the line number and text.
  - the file must not contain `;`, `[` or `]` (CMake list syntax).
- Output, all to STDOUT via `execute_process(COMMAND "${CMAKE_COMMAND}" -E echo "<line>")` (never `message()` for the table):
  - a heading line beginning `header`, then one row per header, sorted by header name (ASCII), then a row beginning `total`.
  - row fields, separated by one or more spaces (alignment padding allowed, no tabs, no leading or trailing spaces): `<header> <declared> <wrapped> <excluded> <deferred> <missing>`; the `total` row: `total <declared> <wrapped> <excluded> <deferred> <missing>`.
  - without `HEADERS`: rows for the 52 headers that have at least one declaration; exit 0 (only configuration errors fail).
  - with `HEADERS`: rows for the selected headers only (`all` = the same 52; a selected header with zero declarations gets a row of zeros), `total` over the selection, then one line `missing <header> <function>` (fields separated by exactly one space) per missing function of the selection, sorted by header then function name; if any is missing, end with `message(FATAL_ERROR "<n> SDL functions missing")` (exit 1); else exit 0.
- Expected numbers at the baseline (with the seed below): `total 1271 365 279 268 359`; rows `SDL_events.h 20 20 0 0 0`, `SDL_filesystem.h 11 0 7 4 0`, `SDL_gpu.h 97 91 0 2 4`, `SDL_stdinc.h 166 1 158 7 0`, `SDL_timer.h 10 1 6 0 3`, `SDL_video.h 114 84 0 5 25`; `-DHEADERS=SDL_timer.h` lists exactly `missing SDL_timer.h SDL_AddTimer`, `missing SDL_timer.h SDL_AddTimerNS`, `missing SDL_timer.h SDL_RemoveTimer`; `-DHEADERS=all` lists 359 missing.

### `docs/sdl-exclusions.txt` seed (exactly these entries; comment lines at the top describe the format; reasons may be worded freely but must be non-empty and match the meaning given)
- `excluded`, header entries:
  - `SDL_thread.h`, `SDL_mutex.h`, `SDL_atomic.h` — covered by `std::thread`, `std::mutex`, `std::condition_variable`, `std::atomic` and `thread_local`
  - `SDL_time.h` — covered by `std::chrono`
  - `SDL_stdinc.h` — libc replacements (its environment functions are deferred to 3.1)
  - `SDL_error.h` — the error string is read with `SDL_GetError` directly
  - `SDL_rect.h`, `SDL_blendmode.h`, `SDL_guid.h` — functions on plain structs, which Sdlx uses as is
  - `SDL_cpuinfo.h`, `SDL_power.h`, `SDL_platform.h`, `SDL_misc.h`, `SDL_version.h` — stateless queries with nothing to own
  - `SDL_bits.h`, `SDL_endian.h`, `SDL_intrin.h`, `SDL_keycode.h`, `SDL_scancode.h` — macros, inline functions and enums only
- `excluded`, function entries:
  - `SDL_GetTicks`, `SDL_GetTicksNS`, `SDL_GetPerformanceCounter`, `SDL_GetPerformanceFrequency`, `SDL_Delay`, `SDL_DelayNS`, `SDL_DelayPrecise` — covered by `std::chrono` and `std::this_thread`
  - `SDL_CreateDirectory`, `SDL_EnumerateDirectory`, `SDL_RemovePath`, `SDL_RenamePath`, `SDL_CopyFile`, `SDL_GetPathInfo`, `SDL_GetCurrentDirectory` — covered by `std::filesystem`
- `deferred`, header entries: `SDL_hints.h` 2.1, `SDL_log.h` 2.1, `SDL_clipboard.h` 2.2, `SDL_dialog.h` 2.3, `SDL_messagebox.h` 2.3, `SDL_filesystem.h` 2.4, `SDL_touch.h` 2.5, `SDL_pen.h` 2.5, `SDL_haptic.h` 2.6, `SDL_sensor.h` 2.7, `SDL_camera.h` 2.8, `SDL_process.h` 3.1, `SDL_storage.h` 3.2, `SDL_asyncio.h` 3.3, `SDL_tray.h` 3.4, `SDL_hidapi.h` 3.5, `SDL_loadso.h` 3.6, `SDL_vulkan.h` 3.7, `SDL_metal.h` 3.7, `SDL_egl.h` 3.7, `SDL_system.h` 3.8, `SDL_main.h` 3.8, `SDL_locale.h` 3.9, `SDL_assert.h` 3.9
- `deferred`, function entries: `SDL_GetEnvironment`, `SDL_CreateEnvironment`, `SDL_GetEnvironmentVariable`, `SDL_GetEnvironmentVariables`, `SDL_SetEnvironmentVariable`, `SDL_UnsetEnvironmentVariable`, `SDL_DestroyEnvironment` 3.1; `SDL_EGL_*` 3.7; `SDL_GDK*` 3.8
- No other entries: tier 1 headers (`SDL_init.h`, `SDL_properties.h`, `SDL_iostream.h`, `SDL_video.h`, `SDL_surface.h`, `SDL_pixels.h`, `SDL_render.h`, `SDL_gpu.h`, `SDL_events.h`, `SDL_keyboard.h`, `SDL_mouse.h`, `SDL_audio.h`, `SDL_joystick.h`, `SDL_gamepad.h`) and the callback-timer functions stay unlisted, so their unwrapped functions report `missing`. SDL_image, SDL_ttf and SDL_mixer are not SDL3 headers: mention them only in a comment, if at all.

### `DEVELOPMENT.md`
- Purpose: orientation for new developers (architecture, files, tools, procedures, environment). Never progress tracking or milestone status.
- Add: `tools/` and `docs/sdl-exclusions.txt` to the `## File structure` block; a section (e.g. `## Tools`, or subsections under `## Building`/`## Testing`) explaining how to run `bash tools/build-and-test.sh [<build-dir>]` (what it does, CI preset, default dir, short build dir for worktrees, `SDLX_DEPS_DIR`), `bash tools/check-linux.sh` (WSL `Ubuntu`, prerequisites, WSL directories `~/sdlx-wsl/...`, first run downloads), `cmake -P tools/SdlCoverage.cmake` and `cmake -DHEADERS=<list|all> -P tools/SdlCoverage.cmake` (states, exit status), and the `docs/sdl-exclusions.txt` format. Must contain the literal `tools/check-linux.sh`.
- Doxygen reads `DEVELOPMENT.md` and must stay warning-free: put every placeholder such as `<build-dir>` inside backticks or a fenced block (a bare `<word>` is parsed as an HTML tag). Wrap prose at 120 columns like the rest of the file.

### Formatting of artifacts
- Never run a formatter or auto-fixer on any file under `implementation-artifacts/`.

## Assumptions
- The primary checkout's `build/_deps/{sdl3-src,sdl3_image-src,googletest-src}` stay present and complete for the whole milestone.
- WSL `Ubuntu` has network access for the first `check-linux.sh` run (it downloads SDL3, SDL3_image, GoogleTest once into `~/sdlx-wsl`).
- WSL Ubuntu has no installed SDL3 CMake package (so `FIND_PACKAGE_ARGS` falls through to the fetched sources, as on CI).
- `develop` does not move during the milestone (the DoD diffs against it).

## Out of scope
- Any change to library code, tests, `CMakeLists.txt`, `CMakePresets.json`, `.github/workflows/`, `README.md`, `CLAUDE.md`.
- Making the gates run clang-format, clang-tidy or Doxygen.
- Wrapping any SDL function; fixing any `missing` function reported by the coverage script.
- Installing anything in WSL or on Windows; ninja support; macOS support.
- Milestones 2 and later of `implementation-artifacts/implementation-project-plan.md`.

## Definition of Done (project)
```dod
# Windows build and all tests
cmd: bash tools/build-and-test.sh
expect: exit 0
# Linux build and all tests in WSL
cmd: bash tools/check-linux.sh
expect: exit 0
# Coverage report runs
cmd: cmake -P tools/SdlCoverage.cmake
expect: exit 0
# Coverage passes for a fully wrapped header
cmd: cmake -DHEADERS=SDL_events.h -P tools/SdlCoverage.cmake
expect: exit 0
# Coverage fails for an unwrapped header
cmd: ! cmake -DHEADERS=SDL_audio.h -P tools/SdlCoverage.cmake
expect: exit 0
# Excluded and deferred headers pass
cmd: cmake -DHEADERS=SDL_thread.h,SDL_tray.h -P tools/SdlCoverage.cmake
expect: exit 0
# The gates use CI's presets and verify the public headers
cmd: grep -q -- '--preset' tools/build-and-test.sh && grep -q 'Sdlx_verify_interface_header_sets' tools/build-and-test.sh
expect: exit 0
# The primary build tree has CI's settings
cmd: grep -c '^Sdlx_WARNINGS_AS_ERRORS:BOOL=ON' build/CMakeCache.txt
expect: 1
# CI configuration is unchanged
cmd: git diff --quiet develop -- CMakePresets.json .github/workflows
expect: exit 0
# Shell scripts are LF
cmd: git check-attr eol tools/build-and-test.sh | sed 's/.*: //'
expect: lf
# The tools are documented
cmd: grep -c 'tools/check-linux.sh' DEVELOPMENT.md | sed 's/[1-9][0-9]*/found/'
expect: found
# No library, test or build-definition change
cmd: git diff --quiet develop -- CMakeLists.txt CMakePresets.json .github src include test cmake README.md CLAUDE.md .gitignore
expect: exit 0
# Shell scripts in the working tree have no CR
cmd: cat tools/build-and-test.sh tools/check-linux.sh | tr -cd '\r' | wc -c
expect: 0
# Shell scripts are executable in git
cmd: git ls-files -s tools/build-and-test.sh tools/check-linux.sh | cut -c1-6 | sort -u
expect: 100755
# A fresh worktree builds and tests from the primary checkout's dependency sources
cmd: git worktree add -q --detach ../m1-dod-wt HEAD && bash ../m1-dod-wt/tools/build-and-test.sh "$HOME/sb/m1-dod" >/dev/null 2>&1 && grep -cE '^FETCHCONTENT_SOURCE_DIR_(SDL3|SDL3_IMAGE|GOOGLETEST):[A-Z]+=.+' "$HOME/sb/m1-dod/CMakeCache.txt"; rc=$?; git worktree remove --force ../m1-dod-wt; rm -rf "$HOME/sb/m1-dod"; exit $rc
expect: 3
# The Linux check keeps its dependency sources on the WSL filesystem
cmd: MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu --cd '~' -- test -f sdlx-wsl/deps/sdl3-src/CMakeLists.txt </dev/null
expect: exit 0
# A missing WSL distro is one line and exit 2
cmd: out=$(SDLX_WSL_DISTRO=NoSuchDistro bash tools/check-linux.sh 2>&1); echo "$? $(printf '%s\n' "$out" | wc -l) $(printf '%s' "$out" | grep -c 'missing prerequisite: WSL distro NoSuchDistro')"
expect: 2 1 1
# Coverage totals at the baseline
cmd: cmake -P tools/SdlCoverage.cmake | grep '^total' | tr -s ' '
expect: total 1271 365 279 268 359
# Coverage rows for split headers
cmd: cmake -P tools/SdlCoverage.cmake | grep -E '^(SDL_events|SDL_filesystem|SDL_gpu|SDL_stdinc|SDL_timer|SDL_video)\.h ' | tr -s ' ' | tr '\n' '|'
expect: SDL_events.h 20 20 0 0 0|SDL_filesystem.h 11 0 7 4 0|SDL_gpu.h 97 91 0 2 4|SDL_stdinc.h 166 1 158 7 0|SDL_timer.h 10 1 6 0 3|SDL_video.h 114 84 0 5 25|
# Coverage report has one row per declaring header
cmd: cmake -P tools/SdlCoverage.cmake | grep -c '^SDL_'
expect: 52
# Missing functions are listed
cmd: cmake -DHEADERS=SDL_timer.h -P tools/SdlCoverage.cmake 2>/dev/null | grep '^missing ' | tr -s ' ' | tr '\n' '|'
expect: missing SDL_timer.h SDL_AddTimer|missing SDL_timer.h SDL_AddTimerNS|missing SDL_timer.h SDL_RemoveTimer|
# HEADERS=all fails and lists every missing function
cmd: cmake -DHEADERS=all -P tools/SdlCoverage.cmake 2>/dev/null | grep -c '^missing '; ! cmake -DHEADERS=all -P tools/SdlCoverage.cmake >/dev/null 2>&1
expect: 359
# An unknown header is an error that names it
cmd: out=$(cmake -DHEADERS=SDL_nosuch.h -P tools/SdlCoverage.cmake 2>&1); echo "$? $(printf '%s' "$out" | grep -q 'SDL_nosuch.h' && echo named)"
expect: 1 named
# Every audio function is listed as missing
cmd: cmake -DHEADERS=SDL_audio.h -P tools/SdlCoverage.cmake 2>/dev/null | grep -c '^missing SDL_audio.h SDL_'
expect: 58
# Coverage works from another directory
cmd: cd implementation-artifacts && cmake -P ../tools/SdlCoverage.cmake | grep '^total' | tr -s ' '
expect: total 1271 365 279 268 359
```
