# implementation — Project Plan

## Overview

- product: Sdlx, a C++17 static library (namespace `Sdlx`) that wraps the SDL3 C API in object-oriented RAII classes.
- repo root: `C:\Users\John\Projects\Sdlx`. Integration branch: `develop`.
- project goal: implement tiers 0 and 1 of the design reference (items 0.1–0.4 and 1.1–1.10):
  1. a lifetime kernel;
  2. a retrofit of every existing wrapper so that lifetimes are enforced by the library, not by documented rules;
  3. wrappers for SDL's core API: init, properties, I/O streams, video, keyboard, mouse, events, audio, joystick, gamepad, callback timers.
- why: the port is partial (SDL 3.4.20 declares 1271 functions, Sdlx calls 365) and no lifetime between two objects is enforced today.
- users: C++ developers building SDL3 applications. Sdlx is at version 0.0.1 and has never been tagged, so the public API may break.
- design reference: `docs/claude-implementation-plan-for-reference.md`. It is authoritative for design detail (class shapes, lifetime mechanisms, SDL source evidence). This file is authoritative for milestone boundaries, order and Definitions of Done.
- terms:
  - tier, item: units of the design reference. A tier is a priority group; an item is one numbered unit of work (`0.1`, `1.3`).
  - milestone: one section of this file; one pipeline run; one squash commit on `develop`.
  - phase, step: units the planner and decomposer create inside a milestone. Never used for a tier or an item.
- baseline (2026-11-24, `develop` at `4118ef0`): 24 public headers, 508 tests, SDL pinned at `release-3.4.20`, SDL3_image at `release-3.4.8`, GoogleTest `v1.18.0`. `4118ef0` added `CMakePresets.json`, the `Sdlx_WARNINGS_AS_ERRORS` option and public-header verification (no library or test changes).
- decisions fixed by the owner:
  - hybrid lifetime model (Techniques);
  - the existing API may break;
  - nothing the C++ standard library covers is wrapped;
  - tiers 2 and 3 are a later project plan;
  - every milestone is gated on a Windows build and test run and on a Linux build and test run in WSL;
  - CI is confirmed by a person once, at project end.

## Scope change (2026-12-02)

Sdlx covers rendering, user interface (including input and output devices) and audio; camera capture counts as
rendering. After this plan was carried out, the following were removed from the library as out of scope: GPU compute,
timers, logging, the OpenGL context, filesystem paths, storage and async I/O, with their tests and examples. The
milestones below record the work as it was done. Their deliverables and Definitions of Done for the removed features
no longer apply, and the design reference (section 1, Scope) governs new work.

## Architecture

### Repository layout

| Path | Contents |
|---|---|
| `include/Sdlx/` | public headers, one class per `<Class>.h`; consumers include `<Sdlx/X.h>`, sources include `"X.h"` |
| `src/` | one `<Class>.cpp` per header |
| `test/` | GoogleTest; every `*.cpp` is globbed into its own executable `Sdlx_<filename>` |
| `tools/` | created by Milestone 1: build, Linux-check and coverage scripts |
| `docs/` | the design reference, `sdl-exclusions.txt` |
| `implementation-artifacts/` | this plan, its ledger, pipeline artifacts (the `artifacts-dir`) |
| `CMakeLists.txt` | `PUBLIC_HEADERS` and `SOURCES` lists (a new header or source must be added); fetches SDL3, SDL3_image, GoogleTest |
| `CMakePresets.json` | the CI configurations (`ci`, `ci-linux`, `coverage-linux`, `docs-linux`); the workflows only run `cmake --workflow --preset <name>` |
| `CLAUDE.md`, `DEVELOPMENT.md`, `README.md` | conventions and non-obvious decisions; developer orientation; usage and Status list |
| `build/` | primary build tree (Visual Studio 17 2022 generator, tests on); dependency sources under `build/_deps/` |

### Existing classes (before this project)

- shared through SDL's reference count: `Surface` (+ `Surface::Lock`), `Palette`, `Texture` (+ `Texture::Lock`)
- move-only owners: `Window`, `Renderer`, `Cursor`, `GLContext`, `GPUDevice`, `GPUFence`, `GPURenderState`
- move-only owners that store a raw `SDL_GPUDevice *`: `GPUTexture`, `GPUBuffer`, `GPUTransferBuffer` (+ `Map`), `GPUSampler`, `GPUShader`, `GPUGraphicsPipeline`, `GPUComputePipeline`, `GPUCommandBuffer`
- passes that end rather than free: `GPURenderPass`, `GPUCopyPass`, `GPUComputePass`
- value type: `Event`
- helpers: `Sdlx.h` (`loadSurface`, `loadColorKeyedSurface`, `eventLoop`, deprecated `makeColor`, `makeRect`), `Sprite.h` (`Sprite`, `AnimatedSprite`, stub `SpriteFactory`)

### Handle forms (target)

| Form | Copyable | Destroys the SDL object | Classes after this project |
|---|---|---|---|
| Owner | no (move-only) | yes | `Window`, `Renderer`, `Cursor`, `GLContext`, `IOStream`, `AudioDevice`, `AudioStream`, `Joystick`, `Properties`, GPU resources, `GPUFence`, `GPUCommandBuffer`, `GPURenderState` |
| Owner sharing SDL's count | yes | when SDL's count reaches zero | `Surface`, `Texture`, `Palette`, `Gamepad` |
| Owner sharing an Sdlx count | yes | when the last copy goes | `GPUDevice`, `Subsystem` |
| Borrowed handle (`X::borrow(raw)`) | as its class | never | handles returned by getters; objects SDL owns |
| ID value | yes | not applicable | `Display` |
| Guard | no | ends the pairing | `Surface::Lock`, `Texture::Lock`, `GPUTransferBuffer::Map`, the three GPU passes, `Window::TextInput`, `AudioStream::Lock`, `Joystick::Lock`, `Properties::Lock`, `Session` |
| Registration | no (move-only) | unregisters | `Timer`, `EventWatch`, `VirtualJoystick` |
| Static-only | not applicable | not applicable | `Video`, `Keyboard`, `Mouse` |

Standard members of every owner: `explicit` adopting constructor from the raw handle, `get()`, `release()`, `reset()`, `swap()`, `explicit operator bool`, no implicit conversion to the raw handle. Added by this project: `static X borrow(raw)` with `owns()`, and `static X share(raw)` on classes that share SDL's count. Constructors take the parent's wrapper (`Texture(Renderer const &, ...)`), never its raw pointer.

### Lifetime kernel

Built by Milestone 2. `include/Sdlx/Lifetime.h` (public header, everything in `Sdlx::detail`) and `src/Lifetime.cpp`:

| Component | Purpose |
|---|---|
| session number | process-wide atomic that changes when `SDL_Quit` runs |
| object state block | one heap block per observed SDL object, reached through one pointer property on the object's own properties; holds the alive flag, the session number, attached callables and pre-destroy steps |
| subsystem hold | one shared block per subsystem flag that makes exactly one `SDL_InitSubSystem` call |
| Sdlx-share block | reference-counted block that owns an SDL object which has no SDL reference count |

## Techniques

### Hybrid lifetime model

Principle: mirror SDL's ownership tree.

- Where SDL destroys dependents with a parent, the parent is destroyed when its owner says so and every dependent wrapper reads as empty afterwards: `get()` returns `nullptr`, `operator bool` is false, the destructor does nothing.
- Where a dependent only needs its parent to exist and nobody can observe when the parent is destroyed, the dependent keeps the parent alive.
- Where SDL counts references, copies and dependents use that count.

| Mechanism | Used when | How |
|---|---|---|
| SDL share | SDL counts references | a copy adds a reference; a dependent that needs the object holds a copy |
| Sdlx share | a dependent needs its parent alive, SDL has no count, delay is invisible | parent is a copyable handle over an Sdlx-share block |
| Observe | SDL can destroy the object along with something else | the object state block's alive flag is cleared by a property-cleanup callback; wrappers that see it cleared are empty |
| Session check | `SDL_Quit` destroys or invalidates the object | wrapper records the session number; a different number means empty and no destroy call |
| Subsystem hold | the object needs a subsystem to stay up | wrapper shares the subsystem hold, so only `SDL_Quit` can take the subsystem down |
| Guard | paired calls | scoped object made only from an lvalue; holds a share of a counted subject, or is tracked by a move-only subject that ends it first |
| Attached state | an SDL object needs a callable or bookkeeping while it exists | stored in the object state block, not in the wrapper |
| Pre-destroy step | something must be undone while the object is intact | run by the wrapper before SDL's destroy call; runs only when destruction goes through Sdlx |

### Kernel rules (each derived from SDL 3.4.20 source; evidence in the design reference, Appendix)

1. One state block per SDL object, reached through one pointer property with a cleanup callback. Get-or-create runs inside `SDL_LockProperties`.
2. If the property cannot be installed, creation fails like any other failure and leaves an empty wrapper.
3. A cleanup callback does atomic writes and plain C++ only. It makes no SDL call, never writes to the properties being destroyed, and never drops the last share of another object. (Inside the final sweep of `SDL_Quit`, anything that creates a properties object, including `SDL_Log` and `SDL_SetHint`, never returns.)
4. Observation is installed only where something other than the owner can destroy the object.
5. Exactly one `SDL_InitSubSystem` call per subsystem flag (SDL's own count is a non-atomic `Uint8`). The matching quit call is skipped if the session changed.
6. A software renderer takes no video hold.
7. Kernel statics are never destroyed.
8. Every member function reaches SDL through `get()`. SDL calls that crash on `nullptr` get a guard.

### Other conventions

- errors: no exceptions. A failed constructor leaves an empty object; functions return SDL's `bool` or sentinel; the caller reads `SDL_GetError`.
- callbacks: `std::function` behind a `noexcept` trampoline; the Doxygen comment names the thread the callback runs on; a callable is never deleted while SDL may still call it.
- returned memory: `std::string` for strings, `std::vector` for short lists, `SdlPtr<T>` (a `std::unique_ptr` that calls `SDL_free`) for large buffers. Never a raw pointer the caller must free.
- naming: drop `SDL_` and the entity noun, camelCase (`SDL_SetWindowTitle` → `Window::setTitle`, `SDL_RenderFillRect` → `Renderer::fillRect`); functions on subsystem-wide state are static members of the most closely related class.
- plain SDL structs (`SDL_Rect`, `SDL_Color`, `SDL_AudioSpec`, create-info structs) are used as they are.
- residual rules that cannot be enforced are documented with `@warning` and nothing else is: raw pointers from `get()`/`release()`, memory SDL keeps by pointer, use from several threads, destruction that bypasses Sdlx.

### Headless testing

- driver hints set before init: video `dummy` (`offscreen` for OpenGL), audio `dummy` or `disk`, camera `dummy`.
- no hardware: joysticks and gamepads are virtual (`SDL_AttachVirtualJoystick`).
- never show UI. `GTEST_SKIP` when a capability is missing, as the GPU tests do.
- lifetime tests: destroy in the wrong order and assert the result (empty, or parent still alive); quit with the object alive where the session check applies. They live in GoogleTest suites named `<Class>Lifetime...`.

### Coverage accounting

Every function SDL declares (`extern SDL_DECLSPEC` in `build/_deps/sdl3-src/include/SDL3/*.h`) is in exactly one state: wrapped (called somewhere in `src/` or `include/Sdlx/`), excluded (never wrapped; reason recorded) or deferred (planned in tier 2 or 3). `tools/SdlCoverage.cmake` and `docs/sdl-exclusions.txt` (Milestone 1) implement this; milestones prove a header is done with it.

## Constraints

- language and toolchain: C++17, no extensions; CMake 3.24 or newer for `CMakeLists.txt` (`cmake_minimum_required(VERSION 3.24...4.5)`; a newer CMake feature needs a `CMAKE_VERSION` guard), 3.25 or newer for `CMakePresets.json`; MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic` must build with no warnings, because CI builds with `Sdlx_WARNINGS_AS_ERRORS=ON`.
- every public header compiles on its own (CI builds `Sdlx_verify_interface_header_sets`, which `CMAKE_VERIFY_INTERFACE_HEADER_SETS=ON` creates): a header includes everything it uses.
- SDL: pinned `release-3.4.20`; SDL 3.4 is the minimum. Never edit anything under `build/` (fetched dependencies included).
- public API: may break. Raw pointers remain only as adopting constructors and `get()`/`release()`.
- no wrapper stores a raw pointer to another wrapped object.
- style: Doxygen `//!` with `@param` for every parameter, zero Doxygen warnings; clang-format (Microsoft style, 120 columns, `.clang-format`); naming per `CLAUDE.md` § Style (PascalCase types, camelCase functions, `_` suffix on members, `g_`/`s_` prefixes, UPPER_SNAKE_CASE constants).
- tests: headless (Techniques); no existing test is weakened or deleted to make a change pass; a test whose subject's API changed is rewritten to the new API.
- documentation per milestone: `README.md` Status list; `CLAUDE.md` class list plus one "Things that aren't obvious" bullet, replacing any bullet the milestone reverses; `DEVELOPMENT.md` gets one line per new component and nothing about progress.
- version: `project(... VERSION ...)` in `CMakeLists.txt` is not changed (a change triggers a release tag).
- git: nothing is pushed. `sudo` is never used.
- formatting and lint are project rules but not milestone gates; CI enforces them at project end.

## Environment

- host: Windows 11, Git Bash (POSIX sh). `core.autocrlf=true`; no `.gitattributes` before Milestone 1.
- on `PATH`: `cmake` 4.4.4, `ctest`, `doxygen` 1.18.0, `git`, `wsl`. Not on `PATH`: `clang-format`, `clang-tidy` (both exist under `C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\Llvm\x64\bin`), `dot`.
- primary build tree `build/`: generator Visual Studio 17 2022 (multi-config), `Sdlx_BUILD_TESTS=ON`. Test executables: `build/test/Release/Sdlx_<name>.exe`. A machine-specific fact: GPU tests may run (Direct3D 12) or skip.
- Windows hazard: a dependency clone under a long path fails ("Filename too long", SDL3_image). Worker worktrees live outside the repo (`../worktrees/...`), so their build trees must use a short path and must not re-clone dependencies.
- WSL: distro `Ubuntu` (22.04.5), `g++` 11.4.0, `git` 2.34.1, `make`, `python3`, `pip3`, 16 cores; repo visible at `/mnt/c/Users/John/Projects/Sdlx`. Missing: `ninja`. `sudo` needs a password.
- WSL CMake: 4.5.0 is installed (checked 2026-11-24; apt offers only 3.22.1), which meets the 3.25 needed to use `CMakePresets.json`.
- calling WSL from Git Bash: prefix `MSYS_NO_PATHCONV=1` and run a script file (`wsl.exe -d Ubuntu -- bash <path>`); an inline `bash -lc '...$var...'` loses its variables to the launching shell.
- CI (GitHub Actions, not run by the pipeline): the workflow presets `ci-linux` on `ubuntu-latest` and `ci` on `windows-latest`. Each configures Release with tests, `Sdlx_WARNINGS_AS_ERRORS=ON`, `CMAKE_VERIFY_INTERFACE_HEADER_SETS=ON` and `CMAKE_EXPORT_COMPILE_COMMANDS=ON` (`ci-linux` adds `-DSDL_UNIX_CONSOLE_BUILD=ON -DSDL_X11=OFF -DSDL_WAYLAND=OFF`), builds, builds `Sdlx_verify_interface_header_sets`, and runs `ctest` with `--no-tests=error`. Each preset builds in `build/<preset>`. Clang-format and clang-tidy (`-p build/ci-linux`) run on pull requests; Doxygen (`docs-linux`) on `master`.

## Planner standard context

Every milestone's planner applies all of this.

- read first: `CLAUDE.md`; `DEVELOPMENT.md`; this file's sections Overview (terms), Architecture, Techniques, Constraints, Environment; the design reference `docs/claude-implementation-plan-for-reference.md` §2 (design rules), §4 (lifetime catalog), §6 (risks), Appendix (SDL source evidence; line numbers were read at SDL 3.4.20 and must be re-verified against `build/_deps/sdl3-src/src/`).
- do not plan beyond the milestone you were given. Other milestone sections of this file are not your scope.
- workers see only their step file: not `CLAUDE.md`, not this file, not the design reference. The brief must restate every convention, command and SDL fact a step needs.
- gates (Milestone 2 onward): `bash tools/build-and-test.sh` (Windows: configure if needed with CI's settings, build Release with warnings as errors, verify the public headers, run all tests) and `bash tools/check-linux.sh` (the same inside WSL Ubuntu, headless). Every phase Definition of Done includes the first; the last phase's includes both.
- worker build trees (Milestone 2 onward): a worktree has no build tree. Create one with `bash tools/build-and-test.sh <short absolute build dir outside the worktree>`.
- file convention: class `X` lives in `include/Sdlx/X.h`, `src/X.cpp`, `test/XTest.cpp`; the header goes in `PUBLIC_HEADERS` and the source in `SOURCES` in `CMakeLists.txt`. The header must compile on its own and the code must build with no warnings (Constraints); the gates check both, so a brief must say so.
- from Milestone 3 on, kernel and helper APIs are `include/Sdlx/Lifetime.h` and `include/Sdlx/Memory.h`; from Milestone 5 on, `DEVELOPMENT.md` § Wrapper design restates the design rules.
- an SDL behavior that contradicts the design reference is a finding, not something to work around: stop and return `needs-human` with the evidence.

## Out of scope

- tiers 2 and 3 of the design reference: hints, log, clipboard, dialogs, paths, touch, pen, haptic, sensor, camera, process, storage, async I/O, tray, HID, shared objects, Vulkan, Metal, EGL, platform functions, app callbacks, locale, assertions.
- anything the C++ standard library covers: `SDL_thread.h`, `SDL_mutex.h`, `SDL_atomic.h`, `SDL_time.h`, ticks and delays in `SDL_timer.h`, `SDL_stdinc.h`, file operations in `SDL_filesystem.h`.
- stateless SDL functions and functions on plain structs: `SDL_error.h`, `SDL_rect.h`, `SDL_blendmode.h`, `SDL_guid.h`, `SDL_cpuinfo.h`, `SDL_power.h`, `SDL_platform.h`, `SDL_misc.h`, `SDL_version.h`.
- SDL_image beyond its current use, SDL_ttf, SDL_mixer.
- `SpriteFactory` (stays a stub), version bumps, releases, pushing, changes to CI workflows or to `CMakePresets.json` (the tools may read the presets but not change them).
- clang-format, clang-tidy and Doxygen as automated milestone gates.

## Definition of Done (project)

```dod
# Windows build and all tests
cmd: bash tools/build-and-test.sh
expect: exit 0
# Linux build and all tests in WSL
cmd: bash tools/check-linux.sh
expect: exit 0
# Every SDL function is wrapped, excluded or deferred
cmd: cmake -DHEADERS=all -P tools/SdlCoverage.cmake
expect: exit 0
# Every tier 1 header is fully wrapped
cmd: cmake -DHEADERS=SDL_init.h,SDL_properties.h,SDL_iostream.h,SDL_video.h,SDL_surface.h,SDL_pixels.h,SDL_render.h,SDL_gpu.h,SDL_events.h,SDL_keyboard.h,SDL_mouse.h,SDL_audio.h,SDL_joystick.h,SDL_gamepad.h,SDL_timer.h -P tools/SdlCoverage.cmake
expect: exit 0
# The version is unchanged
cmd: grep -c 'VERSION 0.0.1' CMakeLists.txt
expect: 1
# CI is green
manual: Push develop and confirm the CI build-and-test job passes on ubuntu-latest and windows-latest for that commit; open a pull request and confirm the lint-and-format job passes.
```

## Milestone 1 — Verification tooling

- slug: verification-tooling
- reference-item: 0.3 (coverage script), plus the gate scripts every later milestone uses
- objective: make every later gate a one-line command, make a worker's build tree cheap and safe from the long-path failure, and deliver SDL coverage accounting.
- scope: new `tools/` directory, `docs/sdl-exclusions.txt`, `.gitattributes`, `DEVELOPMENT.md` (procedures). No library code.
- deliverables:
  1. `tools/build-and-test.sh [<build-dir>]`. Configures the tree if it is not configured, with the settings of CI's preset (`ci` on Windows, `ci-linux` on Linux), builds Release, builds `Sdlx_verify_interface_header_sets`, runs every test. Exit 0 only if all of it passes. Default build dir `build`. Works from the primary checkout and from a git worktree; in a worktree it reuses the dependency sources already fetched by the primary checkout and needs no network. Runs under Git Bash on Windows and under Linux.
  2. `tools/check-linux.sh`. Run from Git Bash at the root of any checkout or worktree; builds and tests that tree headless inside WSL distro `Ubuntu`, as `tools/build-and-test.sh` does on Linux. Exit 0 only if build, header verification and tests pass. When WSL, the distro or CMake 3.25 is missing, it exits non-zero and prints one line naming the missing prerequisite. Its build tree and dependency sources live on the WSL filesystem, not under `/mnt/c`.
  3. `tools/SdlCoverage.cmake`. `cmake -P tools/SdlCoverage.cmake` prints a per-header table (declared, wrapped, excluded, deferred, missing) and exits 0. `cmake -DHEADERS=<comma-separated header file names, or all> -P tools/SdlCoverage.cmake` exits non-zero if any function declared in those headers is missing, and lists the missing names.
  4. `docs/sdl-exclusions.txt`, seeded: every header or function of the design reference §5 as excluded with its reason; every tier 2 and tier 3 header, the `SDL_EGL_*` functions of `SDL_video.h` and the `SDL_GDK*` functions of `SDL_gpu.h` as deferred with their item number.
  5. `.gitattributes` that checks `*.sh` out with LF line endings.
  6. `DEVELOPMENT.md`: how to run the three tools.
- depends-on: nothing
- definition-of-done:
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
  ```
- planner-context: |
    Apply `## Planner standard context` of `implementation-artifacts/implementation-project-plan.md`, except its two tool bullets: the tools do not exist yet, and building them is this milestone.
    Commands that work today, from the repo root in Git Bash:
      whole CI configuration: `cmake --workflow --preset ci` (Windows) or `cmake --workflow --preset ci-linux` (Linux); builds in `build/ci` or `build/ci-linux`
      configure into another directory: `cmake --preset ci -B <dir>` (`-B` overrides the preset's `binaryDir`; the test presets can't be pointed elsewhere, so build and test such a tree directly)
      build: `cmake --build <dir> --config Release`, then `cmake --build <dir> --config Release --target Sdlx_verify_interface_header_sets`
      test: `ctest --test-dir <dir> -C Release --output-on-failure --no-tests=error`
      The CI settings are defined only in `CMakePresets.json` (`ci`, `ci-linux`, and the hidden `checks` and `headless` presets). Use the presets rather than copying their cache variables into the scripts.
    Facts:
      - `CMakeLists.txt` fetches SDL3, SDL3_image and GoogleTest with FetchContent; sources land in `<build dir>/_deps/*-src`. Each fetch is skipped when its target already exists and uses `FIND_PACKAGE_ARGS`, so an installed SDL is also accepted. To reuse fetched sources without network, pass `FETCHCONTENT_SOURCE_DIR_SDL3`, `FETCHCONTENT_SOURCE_DIR_SDL3_IMAGE` and `FETCHCONTENT_SOURCE_DIR_GOOGLETEST`.
      - The primary `build/` tree was configured without the presets (no warnings as errors, no header verification). The gate scripts must apply the CI settings to every tree they configure, including `build/` (reconfigure it with the preset and `-B build` if its cache lacks `Sdlx_WARNINGS_AS_ERRORS=ON`).
      - The Windows CI configuration passed at the baseline (508 tests, no warnings, 24 headers verified); a gate failure is therefore a real regression.
      - A new build tree compiles SDL3 from source, which takes minutes. Keep a worker's first build as fast as is practical, and free of any network access or clone.
      - Worker worktrees are created outside the repo (`../worktrees/<plan>-<id>`). A dependency clone under a long path fails on Windows; the script must give a worktree a short build path or accept one as its argument.
      - `core.autocrlf=true` and there is no `.gitattributes`: a `*.sh` checked out with CRLF fails in WSL bash.
      - WSL: see `## Environment`. CMake 4.5.0 is installed there; the script still checks for 3.25 or newer and installs nothing.
      - SDL's headers for the coverage script: `build/_deps/sdl3-src/include/SDL3/*.h`. A declaration is a line containing `extern SDL_DECLSPEC`; the function name follows `SDLCALL`. Expected totals at the baseline: 1271 declared, 365 called by Sdlx. `SDL_events.h` is 20 of 20.
      - Design reference §3 item 0.3 and §5 give the coverage script's purpose and the exclusion reasons; §1 Baseline maps every header to an item.
    Risks: the Linux check's first run downloads and builds SDL3 inside WSL; CTest in WSL needs the headless flags or SDL fails to configure.

## Milestone 2 — Lifetime kernel

- slug: lifetime-kernel
- reference-item: 0.1
- objective: build and prove the kernel that every wrapper's lifetime enforcement rests on.
- scope: `include/Sdlx/Lifetime.h`, `src/Lifetime.cpp`, `test/LifetimeTest.cpp`, `CMakeLists.txt`, documentation. No existing class changes.
- deliverables:
  1. the four kernel components of Architecture → Lifetime kernel, in `Sdlx::detail`;
  2. tests that assert the kernel's behavior and every SDL behavior the kernel relies on that can be tested headless (design reference, Appendix), so they fail loudly if a future SDL changes it;
  3. a recorded answer to the open point: whether the `dummy` video driver accepts a parent window at creation (`SDL_PROP_WINDOW_CREATE_PARENT_POINTER`). The answer is a passing test either way, and a sentence in `CLAUDE.md`.
- depends-on: 1
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # Kernel files exist and are listed
  cmd: test -f include/Sdlx/Lifetime.h && test -f src/Lifetime.cpp && test -f test/LifetimeTest.cpp && grep -q 'Lifetime\.h' CMakeLists.txt && grep -q 'Lifetime\.cpp' CMakeLists.txt
  expect: exit 0
  # Session tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^LifetimeSession' --no-tests=error
  expect: exit 0
  # Object state tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^LifetimeObjectState' --no-tests=error
  expect: exit 0
  # Subsystem hold tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^LifetimeSubsystemHold' --no-tests=error
  expect: exit 0
  # Sdlx-share tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^LifetimeShare' --no-tests=error
  expect: exit 0
  # SDL behavior tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^LifetimeSdlBehavior' --no-tests=error
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `implementation-artifacts/implementation-project-plan.md`.
    Design: design reference §2.3 (mechanisms and the eight kernel rules, restated in this file under Techniques), §3 item 0.1, Appendix.
    Required behavior:
      - session number: changes exactly when `SDL_Quit` runs, by any path. Installed lazily, once per session, as a cleanup callback on a pointer property of `SDL_GetGlobalProperties()`; SDL destroys the global properties as the last step of `SDL_Quit`.
      - object state block: get-or-create per SDL object from that object's `SDL_PropertiesID`, under `SDL_LockProperties`; all wrappers of one SDL object share one block; install failure is reported to the caller.
      - subsystem hold: one `SDL_InitSubSystem` per flag for all holders; `SDL_QuitSubSystem` when the last holder goes, skipped if the session changed.
      - Sdlx-share block: destroys its SDL object when the last holder goes; can be disowned (`release()` semantics); skips the destroy call if the session changed.
      - statics are never destroyed.
    Tests: `SDL_INIT_EVENTS` needs no driver; video tests use the `dummy` driver hint. One process must quit and re-initialize SDL and show that state from the old session reads as dead and does nothing.
    This is the highest-risk milestone: it relies on SDL behavior the headers do not promise. Nothing here has been compiled or run before.

## Milestone 3 — Memory and callback helpers

- slug: memory-callback-helpers
- reference-item: 0.2
- objective: give every later wrapper the same tools for SDL-allocated memory and for C++ callables behind SDL's C callbacks.
- scope: `include/Sdlx/Memory.h`, its source and test, `CMakeLists.txt`, documentation.
- deliverables:
  1. `SdlPtr<T>`: a `std::unique_ptr` whose deleter calls `SDL_free`;
  2. helpers that copy an SDL-allocated array or string into a `std::vector` or `std::string` and free the original;
  3. two callback records with `noexcept` trampolines: a registration record (lives until unregistered) and a one-shot record (deletes itself when SDL calls back).
- depends-on: 1
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # Helper files exist and are listed
  cmd: test -f include/Sdlx/Memory.h && test -f test/MemoryTest.cpp && grep -q 'Memory\.h' CMakeLists.txt
  expect: exit 0
  # Helper tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^Memory' --no-tests=error
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `implementation-artifacts/implementation-project-plan.md`.
    Design: design reference §2.4 and §3 item 0.2.
    Rules: a callable that throws terminates the program, since an exception cannot cross SDL's C frames; a callable is never deleted while SDL may still call it.
    Consumers to keep in mind: timers (the callback runs on SDL's timer thread and may fire before `SDL_AddTimer` returns), audio stream callbacks (device thread), event watches, one-shot `SDL_RunOnMainThread`.
    Tests need no SDL subsystem.

## Milestone 4 — Housekeeping and design documentation

- slug: housekeeping
- reference-item: 0.4
- objective: write the design rules where developers and later planners will read them, and fix four small inconsistencies.
- scope: `DEVELOPMENT.md`, `CLAUDE.md`, `.gitignore`, `CMakeLists.txt`, `cmake/SdlxConfig.cmake.in`.
- deliverables:
  1. `DEVELOPMENT.md` section `## Wrapper design`: the handle forms, the standard members, the lifetime mechanisms and the kernel rules, naming the real kernel and helper APIs from Milestones 2 and 3;
  2. `DEVELOPMENT.md` section `## Adding a wrapper`: the procedure, drawn from design reference §2.5 and §2.6;
  3. `.gitignore` ignores `docs/html/`;
  4. SDL 3.4 is required: `FIND_PACKAGE_ARGS` for SDL3 in `CMakeLists.txt` and `find_dependency(SDL3 ...)` in `cmake/SdlxConfig.cmake.in`;
  5. the statements in `DEVELOPMENT.md` and `CLAUDE.md` that Doxygen reads `README.md` and `DEVELOPMENT.md` are corrected to match `Doxyfile.in` (`INPUT` is `src` and `include/Sdlx`). `Doxyfile.in` is not changed.
- depends-on: 2, 3
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # Wrapper design section exists
  cmd: grep -c '^## Wrapper design' DEVELOPMENT.md
  expect: 1
  # Adding a wrapper section exists
  cmd: grep -c '^## Adding a wrapper' DEVELOPMENT.md
  expect: 1
  # Generated docs are ignored
  cmd: git check-ignore -q docs/html/index.html
  expect: exit 0
  # SDL 3.4 is required when finding an installed SDL
  cmd: grep -Eq 'FIND_PACKAGE_ARGS +3\.4' CMakeLists.txt && grep -Eq 'find_dependency\(SDL3 +3\.4' cmake/SdlxConfig.cmake.in
  expect: exit 0
  # The Doxygen input statements are corrected
  cmd: ! grep -q 'Doxygen reads .README.md.' DEVELOPMENT.md && ! grep -q 'It reads .README.md.' CLAUDE.md
  expect: exit 0
  # Doxyfile.in is unchanged
  cmd: git diff --quiet develop -- Doxyfile.in
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `implementation-artifacts/implementation-project-plan.md`.
    Design: design reference §2 (the source for both new sections) and §3 item 0.4.
    `DEVELOPMENT.md` orients a developer new to the project: architecture, file structure, tools, procedures, environment. It never records progress, what is implemented, or what is missing.
    Current text to correct: `DEVELOPMENT.md` says "Doxygen reads `README.md` (as the main page), `DEVELOPMENT.md`, `src/` and `include/Sdlx/`"; `CLAUDE.md` says "It reads `README.md`, `DEVELOPMENT.md`, `src/` and `include/Sdlx/`".
    Current SDL requirement: `FIND_PACKAGE_ARGS 3 CONFIG` and `find_dependency(SDL3 3 CONFIG)`. Sdlx already calls SDL 3.4 functions (`SDL_CreateAnimatedCursor`). Leave the SDL3_image requirement as it is. `FIND_PACKAGE_ARGS` must stay the last argument of `FetchContent_Declare`, after `${FETCH_SYSTEM}`, because it takes every argument after it.
    Read `include/Sdlx/Lifetime.h` and `include/Sdlx/Memory.h` for the real API names.

## Milestone 5 — Session and Subsystem

- slug: library-subsystem
- reference-item: 1.1
- objective: wrap SDL's init and quit, and make "SDL has quit" something every wrapper can observe.
- scope: `SDL_init.h` (10 functions); new classes `Session` and `Subsystem`.
- deliverables:
  1. `Subsystem(flags)`: copyable; copies share the kernel's hold on those subsystems;
  2. `Session(flags)`: constructor calls `SDL_Init`; destructor runs pending pre-destroy steps, then `SDL_Quit`; not copyable, not movable;
  3. static members of `Session`: app metadata, `isMainThread`, `runOnMainThread` taking a `std::function<void()>`;
  4. documentation of the consequence: video quits when the last video object goes, so applications keep a `Subsystem` or `Session` at application scope.
- depends-on: 2, 3
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # SDL_init.h is fully wrapped
  cmd: cmake -DHEADERS=SDL_init.h -P tools/SdlCoverage.cmake
  expect: exit 0
  # Session tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^Session' --no-tests=error
  expect: exit 0
  # Subsystem tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^Subsystem' --no-tests=error
  expect: exit 0
  # Headers are listed and documented
  cmd: grep -q 'Session\.h' CMakeLists.txt && grep -q 'Subsystem\.h' CMakeLists.txt && grep -q 'Subsystem' README.md && grep -q 'Subsystem' CLAUDE.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `implementation-artifacts/implementation-project-plan.md`.
    Design: design reference §3 item 1.1; §4 row "Anything → SDL_Quit".
    Tests use `SDL_INIT_EVENTS` only, which needs no driver: quit and re-initialize in one process and show that old holds and old wrappers do nothing.
    SDL facts: `SDL_Quit` forces every subsystem down whatever its count, then zeroes the counts; a stale hold must not call `SDL_QuitSubSystem` into a later session.

## Milestone 6 — Properties

- slug: properties
- reference-item: 1.2
- objective: wrap `SDL_PropertiesID` and stop passing raw property IDs through the public API.
- scope: `SDL_properties.h` (21 functions); new class `Properties`; every existing class that takes or returns an `SDL_PropertiesID`.
- deliverables:
  1. `Properties`: move-only owner of an ID; `Properties::borrow(id)` for sets that must not be destroyed; `Properties::global()`;
  2. typed set and get for pointer, string, number, float and boolean; has, type, clear, copy; property names as a `std::vector<std::string>`; a pointer property with a `std::function` cleanup; `Properties::Lock`;
  3. sweep: every existing `getProperties()` returns a borrowed `Properties`; every constructor or function that took an `SDL_PropertiesID` takes a `Properties const &`.
- depends-on: 3
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # SDL_properties.h is fully wrapped
  cmd: cmake -DHEADERS=SDL_properties.h -P tools/SdlCoverage.cmake
  expect: exit 0
  # Properties tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^Properties' --no-tests=error
  expect: exit 0
  # Existing classes return the wrapper
  cmd: grep -Eq 'Properties +getProperties\(' include/Sdlx/Window.h && grep -Eq 'Properties +getProperties\(' include/Sdlx/Renderer.h && grep -Eq 'Properties +getProperties\(' include/Sdlx/Surface.h && grep -Eq 'Properties +getProperties\(' include/Sdlx/Texture.h
  expect: exit 0
  # Header is listed and documented
  cmd: grep -q 'Properties\.h' CMakeLists.txt && grep -q 'Properties' README.md && grep -q 'Properties' CLAUDE.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `implementation-artifacts/implementation-project-plan.md`.
    Design: design reference §3 item 1.2; §2.2 (`borrow`).
    SDL facts: stale property IDs are looked up and rejected by SDL, so `Properties` needs no observation. Properties owned by another SDL object, and the global properties, must never be destroyed by the application. Cleanup callbacks follow kernel rule 3.
    Classes with property constructors or getters today: `Window`, `Renderer`, `Texture`, `Surface`, `GPUDevice`. Find the rest by searching `include/Sdlx/` for `SDL_PropertiesID`.
    Tests need no SDL subsystem.

## Milestone 7 — Retrofit Surface and Palette

- slug: retrofit-surface
- reference-item: 1.3 (part 1 of 5)
- objective: bring `Surface`, `Surface::Lock` and `Palette` into line with the handle forms and the lifetime model.
- scope: `Surface`, `Surface::Lock`, `Palette` and their tests.
- deliverables:
  1. `Surface::share(raw)`, `Surface::borrow(raw)`, `owns()`; a borrowed `Surface` observes the surface it refers to and never touches its reference count;
  2. `Surface::Lock` holds a share of its surface;
  3. `addAlternateImage` takes a `Surface const &`;
  4. a constructor that copies caller pixels into a surface SDL owns, as the owning alternative to wrapping caller memory;
  5. after `SDL_Quit`, `get()` returns `nullptr` and the destructor still frees the surface;
  6. `Palette` checked against the same rules and changed only where it falls short.
- depends-on: 2, 6
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # Surface lifetime tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^SurfaceLifetime' --no-tests=error
  expect: exit 0
  # Surface has share and borrow
  cmd: grep -Eq 'static +Surface +share\(' include/Sdlx/Surface.h && grep -Eq 'static +Surface +borrow\(' include/Sdlx/Surface.h
  expect: exit 0
  # Alternate images take the wrapper
  cmd: grep -Eq 'addAlternateImage\(Surface const &' include/Sdlx/Surface.h
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `implementation-artifacts/implementation-project-plan.md`.
    Design: design reference §3 item 1.3 (row `Surface`), §4 rows "Window → window surface" and "Surface::Lock → subject", §6 risk 3.
    SDL facts: surfaces are plain heap objects that survive `SDL_Quit`, but `surface->fmt` points into a cache that `SDL_Quit` frees, so use after quit is a use-after-free while destroy is believed safe. The destroy path was read except for RLE surfaces: confirm that `SDL_DestroySurface` after `SDL_Quit` is safe for an RLE surface before relying on it, and return `needs-human` if it is not.
    A window's surface must never be shared: `SDL_DestroySurface` returns before decrementing while the surface is flagged do-not-free, so a share leaks and its pixels dangle. That is why `borrow` exists; `Window::getSurface` adopts it in Milestone 8.
    `Surface` properties are destroyed when the reference count reaches zero and again in the final sweep of `SDL_Quit`.

## Milestone 8 — Retrofit Window and Event

- slug: retrofit-window
- reference-item: 1.3 (part 2 of 5)
- objective: make a `Window` impossible to dangle and stop returning raw window pointers.
- scope: `Window`, `Event::getWindow` and their tests.
- deliverables:
  1. `Window` observes its own window and holds the video subsystem: it is empty after its parent window is destroyed and after `SDL_Quit`;
  2. `Window::borrow(raw)`, `owns()`; every getter that returned a raw `SDL_Window *` returns a borrowed `Window` (`getParent`, `Event::getWindow`);
  3. pre-destroy steps registered on a window run before Sdlx destroys it, for the window and for its descendants;
  4. `getSurface()` returns a borrowed `Surface` that is empty once SDL replaces or frees the window surface.
- depends-on: 2, 6, 7
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # Window lifetime tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^WindowLifetime' --no-tests=error
  expect: exit 0
  # Window has borrow and returns wrappers
  cmd: grep -Eq 'static +Window +borrow\(' include/Sdlx/Window.h && grep -Eq 'Window +getParent\(' include/Sdlx/Window.h && grep -Eq 'Surface +getSurface\(' include/Sdlx/Window.h
  expect: exit 0
  # Event returns the wrapper
  cmd: grep -Eq 'Window +getWindow\(' include/Sdlx/Event.h
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `implementation-artifacts/implementation-project-plan.md`.
    Design: design reference §3 item 1.3 (rows `Window`, `Event`), §4 rows "Window → child windows", "Window → window surface", "GPU device → claimed window".
    SDL facts: `SDL_DestroyWindow` destroys child windows first, half-destroys the window's renderer (freeing all its textures), then destroys the window's properties before the driver destroys the native window. A property-cleanup callback is too late to undo anything that reads the window's properties, which is why pre-destroy steps exist. SDL replaces the window surface at the next `SDL_GetWindowSurface` after a resize.
    Whether the `dummy` driver accepts a parent window at creation was settled by Milestone 2: read its test and the sentence it added to `CLAUDE.md`. If parents are unsupported headless, the child-cascade test skips with that reason.
    `SDL_GetWindowICCProfile` crashes on `nullptr` and `SDL_CreatePopupWindow` initializes video before checking its parent; the existing guards stay.

## Milestone 9 — Retrofit Renderer and Texture

- slug: retrofit-renderer-texture
- reference-item: 1.3 (part 3 of 5)
- objective: make textures and renderers safe in any destruction order.
- scope: `Renderer`, `Texture`, `Texture::Lock` and their tests. Not `GPURenderState` and not the GPU renderer's device (Milestones 12 and 14).
- deliverables:
  1. `Texture` is constructed from a `Renderer const &` and observes its renderer: it is empty once the renderer, or the renderer's window, is destroyed;
  2. `Texture::share(raw)`, `Texture::getRenderer()`; `Texture::Lock` holds a share;
  3. `Renderer` observes itself; when its window is destroyed first it reads as empty and its destructor still frees SDL's leftover allocation;
  4. a software `Renderer` holds a share of its `Surface` and takes no video hold;
  5. `Renderer::borrow(raw)`; `getWindow` returns a borrowed `Window`; `getTarget` returns a `Texture`.
- depends-on: 7, 8
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # Renderer lifetime tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^RendererLifetime' --no-tests=error
  expect: exit 0
  # Texture lifetime tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^TextureLifetime' --no-tests=error
  expect: exit 0
  # Textures are created from the wrapper, not a raw renderer
  cmd: grep -Eq 'Texture\(Renderer const &' include/Sdlx/Texture.h && ! grep -Eq 'Texture\(SDL_Renderer \*' include/Sdlx/Texture.h
  expect: exit 0
  # The reversed rule is gone from CLAUDE.md
  cmd: ! grep -q 'must not outlive its renderer' CLAUDE.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `implementation-artifacts/implementation-project-plan.md`.
    Design: design reference §3 item 1.3 (rows `Renderer`, `Texture`), §4 rows "Window or renderer → textures", "Window → its renderer", "Software renderer → its surface".
    SDL facts: destroying a renderer frees all its textures whatever their reference counts, then destroys the renderer's properties. When the window is destroyed first, SDL runs the same teardown but leaves the `SDL_Renderer` allocated until `SDL_DestroyRenderer`; the cleanup callback fires in both cases and cannot tell them apart. A software renderer never has that leftover state, so a dead flag means "do not destroy". Video quit destroys every renderer, software ones included, before it destroys windows.
    The headless tests use a software renderer on an in-memory surface and must keep working with video uninitialized.
    `SDL_FlushRenderer` crashes on `nullptr`; the existing guard stays.

## Milestone 10 — Retrofit Cursor and GLContext

- slug: retrofit-cursor-glcontext
- reference-item: 1.3 (part 4 of 5)
- objective: make cursors and OpenGL contexts safe when video quits first.
- scope: `Cursor`, `GLContext` and their tests.
- deliverables:
  1. `Cursor` and `GLContext` hold the video subsystem and use the session check: both are empty after `SDL_Quit` and make no destroy call;
  2. `Cursor::borrow(raw)`; `Cursor::getCurrent` and `Cursor::getDefault` return borrowed `Cursor`s;
  3. `GLContext::getCurrentWindow` returns a borrowed `Window`.
- depends-on: 7, 8
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # Cursor lifetime tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^CursorLifetime' --no-tests=error
  expect: exit 0
  # GLContext lifetime tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^GLContextLifetime' --no-tests=error
  expect: exit 0
  # GLContext tests pass against real, hidden windows
  cmd: SDL_VIDEO_DRIVER=windows build/test/Release/Sdlx_GLContextTest.exe
  expect: exit 0
  # Getters return wrappers
  cmd: grep -Eq 'Cursor +getDefault\(' include/Sdlx/Cursor.h && grep -Eq 'Window +getCurrentWindow\(' include/Sdlx/GLContext.h
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `implementation-artifacts/implementation-project-plan.md`.
    Design: design reference §3 item 1.3 (row `Cursor`, `GLContext`), §4 row "Cursors, GL contexts → video".
    SDL facts: video quit frees every cursor; a GL context is not destroyed at quit but can no longer be destroyed afterwards. Neither type has properties, so observation is not available and the session check is the mechanism. `SDL_SetCursor(nullptr)` redraws the current cursor instead of clearing it; `SDL_GL_MakeCurrent` with a null context means "make none current". The existing guards stay.
    `GLContextTest.cpp` uses the `offscreen` driver through EGL and skips where no EGL library exists, which is usual on Windows. The environment variable `SDL_VIDEO_DRIVER=windows` overrides the tests' hint and runs them against hidden real windows; that run is a gate here, but committed tests must not use real windows.

## Milestone 11 — Retrofit helpers and sprites

- slug: retrofit-helpers-sprites
- reference-item: 1.3 (part 5 of 5)
- objective: remove raw surface pointers and unenforced ownership from Sdlx's own helper layer.
- scope: `Sdlx.h`, `Sprite.h`, their sources and tests.
- deliverables:
  1. `loadSurface` and `loadColorKeyedSurface` return a `Surface`;
  2. `Sprite` holds its sheet as a `Surface`;
  3. `AnimatedSprite` holds its `AnimationGroup` as a `std::shared_ptr<AnimationGroup const>`;
  4. the deprecated `makeColor` and `makeRect` are removed.
- depends-on: 7
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # Loaders return the wrapper
  cmd: grep -Eq 'Surface +loadSurface\(' include/Sdlx/Sdlx.h && grep -Eq 'Surface +loadColorKeyedSurface\(' include/Sdlx/Sdlx.h
  expect: exit 0
  # Deprecated helpers are gone
  cmd: ! grep -Eq 'makeColor|makeRect' include/Sdlx/Sdlx.h src/Sdlx.cpp
  expect: exit 0
  # Sprite lifetime tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^SpriteLifetime' --no-tests=error
  expect: exit 0
  # The reversed rule is gone from CLAUDE.md
  cmd: ! grep -q 'does not own its sheet surface' CLAUDE.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `implementation-artifacts/implementation-project-plan.md`.
    Design: design reference §3 item 1.3 (row Helpers).
    Behavior to preserve exactly (covered by existing tests): `loadColorKeyedSurface` converts a paletted image to RGBA32 before applying the key and never enables RLE; `advanceTime` timing in every mode, including the repeated end frame in ping-pong; an `AnimatedSprite` with no group, no animations or no frames draws nothing; `Sprite::draw` stays virtual.
    Out of this milestone: `SpriteFactory` (stays a stub) and `eventLoop` (Milestone 17).

## Milestone 12 — Retrofit GPUDevice and GPU resources

- slug: retrofit-gpu-device
- reference-item: 1.4 (part 1 of 3)
- objective: make it impossible to use or release a GPU resource after its device is gone.
- scope: `GPUDevice`, `GPUTexture`, `GPUBuffer`, `GPUTransferBuffer`, `GPUSampler`, `GPUShader`, `GPUGraphicsPipeline`, `GPUComputePipeline`, `GPUFence`, the GPU constructor of `Renderer`, and their tests.
- deliverables:
  1. `GPUDevice` is a copyable Sdlx share; it holds the video subsystem and makes no destroy call after `SDL_Quit`;
  2. the seven resources and `GPUFence` are constructed from a `GPUDevice const &`, hold a share of it, and `getDevice()` returns a `GPUDevice`;
  3. the fence functions of `GPUDevice` take `GPUFence`s;
  4. `claimWindow` takes a `Window`, refuses one that is not alive, and registers a pre-destroy step on the window that releases the claim;
  5. a GPU `Renderer` holds a share of its device, and `Renderer::getGPUDevice` returns a `GPUDevice`.
- depends-on: 8, 9
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # Device lifetime tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^GPUDeviceLifetime' --no-tests=error
  expect: exit 0
  # Resource lifetime tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^GPUResourceLifetime' --no-tests=error
  expect: exit 0
  # Resources are created from the wrapper and return it
  cmd: grep -Eq 'GPUTexture\(GPUDevice const &' include/Sdlx/GPUTexture.h && grep -Eq 'GPUDevice +getDevice\(' include/Sdlx/GPUTexture.h && grep -Eq 'GPUBuffer\(GPUDevice const &' include/Sdlx/GPUBuffer.h
  expect: exit 0
  # GPUDevice is copyable
  cmd: ! grep -Eq 'GPUDevice\(GPUDevice const &\) *= *delete' include/Sdlx/GPUDevice.h
  expect: exit 0
  # The reversed rule is gone from CLAUDE.md
  cmd: ! grep -q 'take a raw device pointer' CLAUDE.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `implementation-artifacts/implementation-project-plan.md`.
    Design: design reference §3 item 1.4 (rows `GPUDevice`, Resources), §4 rows "GPU resources, fences, command buffers → device", "GPU renderer → device", "GPU device → claimed window", §6 risk 4.
    SDL facts: keep-alive is required, not tidy. `SDL_DestroyGPUDevice` frees nothing the application did not release, and device arguments are only null-checked, so a release after the device is destroyed uses freed memory. SDL defers a released resource's destruction until the GPU is finished with it. Video quit unloads the Vulkan loader that Vulkan's device destroy calls through, so the device holds video and is leaked, not destroyed, after `SDL_Quit`. `SDL_ClaimWindowForGPUDevice` reads the window unvalidated. GPU backends find their window data through the window's properties, so a claim must be released by a pre-destroy step, not a cleanup callback.
    The header cycle that made resources take a raw device (`GPUDevice.h` includes the resource headers for its `create...` functions) is broken with forward declarations.
    Each resource keeps its copy of the create info with `props` zeroed, as now.
    GPU tests initialize the `dummy` video driver and skip when no GPU driver works. Test shaders are shared through `test/GPUTestShaders.h`. SDL validates create infos only on a debug-mode device, with a release assertion, so tests must not pass invalid descriptions.

## Milestone 13 — Retrofit GPU command buffer, passes and mapping

- slug: retrofit-gpu-commands
- reference-item: 1.4 (part 2 of 3)
- objective: enforce the ordering rules of GPU command recording in code.
- scope: `GPUCommandBuffer`, `GPURenderPass`, `GPUCopyPass`, `GPUComputePass`, `GPUTransferBuffer::Map`, `GPUTexture::generateMipmaps`, and their tests.
- deliverables:
  1. `GPUCommandBuffer` holds a share of its device and tracks its one open pass: beginning another pass, submitting or cancelling ends the open pass and leaves the stale pass object empty;
  2. the swapchain-texture functions return a borrowed `GPUTexture` that is empty once the buffer is submitted;
  3. passes are constructed from a `GPUCommandBuffer &`; binding functions accept wrappers as well as SDL structs;
  4. `GPUTransferBuffer::Map` is tracked by its buffer, and the wrapper overloads of upload and download refuse a mapped buffer.
- depends-on: 12
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # Command buffer lifetime tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^GPUCommandBufferLifetime' --no-tests=error
  expect: exit 0
  # Pass lifetime tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^GPUPassLifetime' --no-tests=error
  expect: exit 0
  # Mapping lifetime tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^GPUTransferBufferLifetime' --no-tests=error
  expect: exit 0
  # Passes are created from the wrapper
  cmd: grep -Eq 'GPURenderPass\(GPUCommandBuffer &' include/Sdlx/GPURenderPass.h && grep -Eq 'GPUCopyPass\(GPUCommandBuffer &' include/Sdlx/GPUCopyPass.h && grep -Eq 'GPUComputePass\(GPUCommandBuffer &' include/Sdlx/GPUComputePass.h
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `implementation-artifacts/implementation-project-plan.md`.
    Design: design reference §3 item 1.4 (rows `GPUCommandBuffer`, Passes, `GPUTransferBuffer::Map`), §4 row "Command buffer → open pass, swapchain texture".
    Behavior to preserve: an acquired command buffer is submitted or cancelled exactly once and is invalid afterwards even on failure; a buffer still pending when destroyed is cancelled, or submitted if it acquired a swapchain texture (SDL forbids cancelling then); a pass ends exactly once and never with `nullptr`; reads and writes within one compute pass are not synchronized.
    A swapchain texture belongs to SDL and is never released by Sdlx.
    Tests follow the GPU test pattern of Milestone 12.

## Milestone 14 — Retrofit GPURenderState

- slug: retrofit-gpu-render-state
- reference-item: 1.4 (part 3 of 3)
- objective: remove the "clear the state before destroying it" rule by doing it in the library.
- scope: `GPURenderState`, `Renderer::createGPURenderState`, `Renderer::setGPURenderState`, and their tests.
- deliverables:
  1. `GPURenderState` is constructed from a `Renderer const &`;
  2. the renderer tracks which state is current; a state destroyed while current is cleared from its renderer first;
  3. a renderer empties its render states before Sdlx destroys it.
- depends-on: 9, 12
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # Render state lifetime tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^GPURenderStateLifetime' --no-tests=error
  expect: exit 0
  # The state is created from the wrapper
  cmd: grep -Eq 'GPURenderState\(Renderer const &' include/Sdlx/GPURenderState.h
  expect: exit 0
  # The reversed rule is gone from CLAUDE.md
  cmd: ! grep -q 'callers must .setGPURenderState' CLAUDE.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `implementation-artifacts/implementation-project-plan.md`.
    Design: design reference §3 item 1.4 (row `GPURenderState`), §4 row "Renderer → GPU render state".
    SDL facts: `SDL_DestroyGPURenderState` does not clear the state from its renderer, which then draws with freed memory, and SDL cannot report a renderer's current state, so Sdlx tracks it. Destroying a state dereferences its renderer, so a state whose renderer is already gone is dropped, not destroyed. A bad custom shader fails silently: creation succeeds and draws are skipped.
    `GPURenderStateTest.cpp` needs a GPU renderer and a DXIL shader and skips on other devices.

## Milestone 15 — IOStream and stream overloads

- slug: iostream
- reference-item: 1.5
- objective: wrap `SDL_IOStream` and add the stream forms of the surface functions.
- scope: `SDL_iostream.h` (48 functions); new classes `IOStream`, `IOStreamInterface`; `Surface` stream overloads.
- deliverables:
  1. `IOStream`: move-only owner; factories for a file, borrowed memory, borrowed constant memory, an owned buffer and a dynamic memory stream; `IOStream::borrow(raw)`;
  2. `IOStreamInterface`: an abstract base class adapted to SDL's interface and deleted when SDL closes the stream;
  3. members for status, size, seek, tell, read, write, flush and the typed little- and big-endian reads and writes; statics to load a whole file (as an `SdlPtr` and size) and save one;
  4. every SDL function with a `closeio` flag gets two overloads: `IOStream &` leaves the stream open, `IOStream &&` hands it over;
  5. `Surface` stream overloads for load, load BMP, load PNG, save BMP and save PNG.
- depends-on: 3, 6, 7
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # SDL_iostream.h is fully wrapped
  cmd: cmake -DHEADERS=SDL_iostream.h -P tools/SdlCoverage.cmake
  expect: exit 0
  # IOStream tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^IOStream' --no-tests=error
  expect: exit 0
  # Surface has both stream forms
  cmd: grep -Eq 'loadBMP\(IOStream &[^&]' include/Sdlx/Surface.h && grep -Eq 'loadBMP\(IOStream &&' include/Sdlx/Surface.h
  expect: exit 0
  # Header is listed and documented
  cmd: grep -q 'IOStream\.h' CMakeLists.txt && grep -q 'IOStream' README.md && grep -q 'IOStream' CLAUDE.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `implementation-artifacts/implementation-project-plan.md`.
    Design: design reference §3 item 1.5; §2.3 residual rule on memory SDL keeps by pointer.
    SDL facts: nothing but its owner closes an I/O stream, and streams survive `SDL_Quit`, so an owning `IOStream` needs no observation; a borrowed one observes through the stream's properties. A function called with `closeio` true closes the stream even when it fails. SDL calls a custom interface's `close` before freeing the stream. Memory streams borrow caller memory; the owned-buffer factory is the safe alternative.
    Tests: dynamic memory streams, files in the temp directory, a custom interface, both `closeio` forms. No SDL subsystem is needed.

## Milestone 16 — Video completion

- slug: video-completion
- reference-item: 1.6
- objective: finish the video, surface, pixel, 2D rendering and GPU headers.
- scope: the unwrapped remainder of `SDL_video.h`, `SDL_pixels.h`, `SDL_surface.h`, `SDL_render.h`, `SDL_gpu.h`; new classes `Display`, `Video`, `PixelFormat`.
- deliverables:
  1. `Display`: ID value class with enumerators, lookup by point and rectangle, name, bounds, usable bounds, orientation, content scale, properties and display modes; `Window::getDisplay` returns one;
  2. `Window::getAll`, `Window::fromID`, `Window::getGrabbed`, returning borrowed `Window`s;
  3. `Video` (static only): driver enumeration, current driver, system theme, screensaver control;
  4. `PixelFormat`: value class over `SDL_PixelFormat` with name, masks, details and RGB mapping;
  5. `Surface` statics for pixel conversion and alpha premultiplication;
  6. `Renderer`: driver enumeration, lookup from a window, formatted debug text, the Metal and Vulkan pass-throughs;
  7. GPU texture-format helpers as statics on `GPUTexture`.
- depends-on: 6, 7, 8, 9, 12, 15
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # The five headers are fully wrapped
  cmd: cmake -DHEADERS=SDL_video.h,SDL_pixels.h,SDL_surface.h,SDL_render.h,SDL_gpu.h -P tools/SdlCoverage.cmake
  expect: exit 0
  # Display tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^Display' --no-tests=error
  expect: exit 0
  # Video tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^Video' --no-tests=error
  expect: exit 0
  # PixelFormat tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^PixelFormat' --no-tests=error
  expect: exit 0
  # Headers are listed and documented
  cmd: grep -q 'Display\.h' CMakeLists.txt && grep -q 'PixelFormat\.h' CMakeLists.txt && grep -q 'Display' README.md && grep -q 'Display' CLAUDE.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `implementation-artifacts/implementation-project-plan.md`.
    Design: design reference §3 item 1.6.
    Deferred and already recorded in `docs/sdl-exclusions.txt`: the `SDL_EGL_*` functions of `SDL_video.h` (item 3.7) and the `SDL_GDK*` functions of `SDL_gpu.h` (item 3.8). Do not wrap them here.
    SDL facts: display, window and properties IDs are looked up and rejected when stale, so `Display` needs no observation. `SDL_GetDisplays`, `SDL_GetFullscreenDisplayModes` and `SDL_GetWindows` return memory the caller frees; `SDL_GetPixelFormatDetails` returns memory SDL owns.
    The `dummy` video driver exposes one display.
    Run `cmake -P tools/SdlCoverage.cmake` first to list exactly which functions of the five headers are still missing.

## Milestone 17 — Input and events

- slug: input-events
- reference-item: 1.7
- objective: wrap keyboard and mouse input and give event callbacks RAII registrations.
- scope: `SDL_keyboard.h` (24 functions), the unwrapped remainder of `SDL_mouse.h`, event callback registration, `eventLoop`.
- deliverables:
  1. `Keyboard` (static only): devices, names, focus, state, modifiers, key and scancode conversion and names, screen keyboard queries;
  2. `Window::TextInput`: a guard for starting and stopping text input that observes its window; composition and input area on `Window`;
  3. `Mouse` (static only): devices, names, focus, the three state queries, global warp, capture, relative transform; relative mouse mode and warp on `Window`;
  4. `EventWatch`: a registration that owns a `std::function`; a scoped event filter;
  5. `eventLoop` takes `std::function`s. The raw watch and filter functions of `Event` remain as escape hatches.
- depends-on: 3, 8
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # The three headers are fully wrapped
  cmd: cmake -DHEADERS=SDL_keyboard.h,SDL_mouse.h,SDL_events.h -P tools/SdlCoverage.cmake
  expect: exit 0
  # Keyboard tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^Keyboard' --no-tests=error
  expect: exit 0
  # Mouse tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^Mouse' --no-tests=error
  expect: exit 0
  # EventWatch tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^EventWatch' --no-tests=error
  expect: exit 0
  # Text input lifetime tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^TextInputLifetime' --no-tests=error
  expect: exit 0
  # Headers are listed and documented
  cmd: grep -q 'Keyboard\.h' CMakeLists.txt && grep -q 'Mouse\.h' CMakeLists.txt && grep -q 'Keyboard' README.md && grep -q 'Keyboard' CLAUDE.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `implementation-artifacts/implementation-project-plan.md`.
    Design: design reference §3 item 1.7.
    SDL facts: SDL drops event watches and the event filter when events quit, so a stale `EventWatch` is harmless. `SDL_GetKeyboardState` returns memory valid for the whole application; `SDL_GetKeyboards` and `SDL_GetMice` return memory the caller frees. Text input is a per-window flag. Mouse capture and relative mode are reset when the mouse subsystem quits.
    Headless: text input start and stop work under the `dummy` driver; `SDL_CaptureMouse` is unsupported there, so its test expects failure.
    Behavior to preserve: `eventLoop` returns `false` only when no event was available and the events subsystem is not initialized; it must not return merely because `SDL_WaitEvent` returned false.

## Milestone 18 — AudioStream

- slug: audio-stream
- reference-item: 1.8 (part 1 of 2)
- objective: wrap audio streams as converters and queues, and the audio functions that need no device.
- scope: the stream, WAV, mixing and conversion functions of `SDL_audio.h`; new class `AudioStream`. No devices.
- deliverables:
  1. `AudioStream`: move-only owner, created from a source and a destination format; put, get, available, queued, flush, clear, formats, gain, frequency ratio, channel maps;
  2. get and put callbacks as attached callables, cleared before the stream is destroyed so that no call is in flight;
  3. `putNoCopy` with a completion callable; `AudioStream::Lock`;
  4. statics: load a WAV from a path or an `IOStream`, mix, convert samples.
- depends-on: 2, 3, 6, 15
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # AudioStream tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^AudioStream' --no-tests=error
  expect: exit 0
  # Header is listed and documented
  cmd: grep -q 'AudioStream\.h' CMakeLists.txt && grep -q 'AudioStream' README.md && grep -q 'AudioStream' CLAUDE.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `implementation-artifacts/implementation-project-plan.md`.
    Design: design reference §3 item 1.8, §4 rows on audio.
    Boundary with Milestone 19: this milestone wraps everything that works with no audio device. Devices, binding a stream to a device, the device-owning stream and audio-quit behavior are Milestone 19, which also proves `SDL_audio.h` complete.
    SDL facts: a converter-only stream needs no audio initialization. The get and put callbacks run on the device thread or the putting thread, under the stream lock. The no-copy completion callback fires exactly once, including on clear and destroy. `SDL_LoadWAV` returns memory the caller frees.
    Tests: converter-only streams with no SDL subsystem.

## Milestone 19 — AudioDevice

- slug: audio-device
- reference-item: 1.8 (part 2 of 2)
- objective: wrap audio devices and finish `SDL_audio.h`.
- scope: the device functions of `SDL_audio.h`; new class `AudioDevice`; the device-related members of `AudioStream`.
- deliverables:
  1. `AudioDevice`: move-only owner of a logical device ID that holds the audio subsystem; statics that enumerate physical devices and drivers; pause, resume, gain, format, channel map, postmix callback; binding and unbinding streams;
  2. `AudioStream::openDevice`: a stream that owns its device, with the device ID exposed read-only and pause and resume through the stream;
  3. `AudioStream` is observed: it is empty after audio quits.
- depends-on: 18
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # SDL_audio.h is fully wrapped
  cmd: cmake -DHEADERS=SDL_audio.h -P tools/SdlCoverage.cmake
  expect: exit 0
  # AudioDevice tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^AudioDevice' --no-tests=error
  expect: exit 0
  # AudioStream lifetime tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^AudioStreamLifetime' --no-tests=error
  expect: exit 0
  # Header is listed and documented
  cmd: grep -q 'AudioDevice\.h' CMakeLists.txt && grep -q 'AudioDevice' README.md && grep -q 'AudioDevice' CLAUDE.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `implementation-artifacts/implementation-project-plan.md`.
    Design: design reference §3 item 1.8, §4 rows on audio.
    SDL facts: opening a device returns a new logical device ID; any number can be open on one physical device. Stale device IDs fail lookup, so `AudioDevice` needs no observation. Closing a device unbinds its streams without destroying them; destroying a stream unbinds it. A stream made by `SDL_OpenAudioDeviceStream` closes its device when destroyed, and closing that device directly orphans the stream, so the stream owns both. Audio quit destroys every stream created while audio was initialized, then every device. The postmix callback is per logical device and has no cleanup, so it is cleared before its callable is deleted.
    Headless: `SDL_HINT_AUDIO_DRIVER` set to `dummy` for devices and callbacks, and to `disk` (with `SDL_HINT_AUDIO_DISK_OUTPUT_FILE`) for byte-exact output.

## Milestone 20 — Joystick and VirtualJoystick

- slug: joystick
- reference-item: 1.9 (part 1 of 2)
- objective: wrap joysticks, including virtual ones, which make the whole input-device layer testable.
- scope: `SDL_joystick.h` (58 functions); new classes `Joystick`, `VirtualJoystick`.
- deliverables:
  1. `Joystick`: move-only owner of one SDL open reference; observed; holds the joystick subsystem; `Joystick::borrow(raw)`; statics that enumerate and query by ID; members for axes, buttons, hats, balls, rumble, LED, effects, power, connection state, GUID and properties;
  2. `VirtualJoystick`: attach and detach as RAII, with callables freed in SDL's own cleanup callback; setters for the virtual inputs;
  3. `Joystick::Lock` for `SDL_LockJoysticks`.
- depends-on: 2, 3, 6
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # SDL_joystick.h is fully wrapped
  cmd: cmake -DHEADERS=SDL_joystick.h -P tools/SdlCoverage.cmake
  expect: exit 0
  # Joystick tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^Joystick' --no-tests=error
  expect: exit 0
  # VirtualJoystick tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^VirtualJoystick' --no-tests=error
  expect: exit 0
  # Joystick lifetime tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^JoystickLifetime' --no-tests=error
  expect: exit 0
  # Header is listed and documented
  cmd: grep -q 'Joystick\.h' CMakeLists.txt && grep -q 'Joystick' README.md && grep -q 'Joystick' CLAUDE.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `implementation-artifacts/implementation-project-plan.md`.
    Design: design reference §3 item 1.9, §4 rows "Joystick open count" and "Gamepad → its joystick".
    SDL facts: `SDL_OpenJoystick` returns the same pointer and counts the open when the ID is already open, but fails for an unplugged device before it checks the open list, so a `Joystick` cannot be copied by reopening and is move-only. Several owners of one ID are safe, since each holds one counted open. A disconnected joystick stays valid until closed. Joystick quit force-closes every joystick. Joystick properties are destroyed at the real close.
    Headless: virtual joysticks work on both platforms; skip if the joystick subsystem cannot initialize.

## Milestone 21 — Gamepad

- slug: gamepad
- reference-item: 1.9 (part 2 of 2)
- objective: wrap gamepads and their mappings.
- scope: `SDL_gamepad.h` (73 functions); new class `Gamepad`.
- deliverables:
  1. `Gamepad`: copyable, each copy holding its own SDL open reference; session check; holds the gamepad subsystem; `getJoystick` returns a borrowed `Joystick`;
  2. members for buttons, axes, sensors, touchpads, rumble, LED, type, player index, power and bindings;
  3. statics for enumeration and for mappings, returning `std::string`s and accepting an `IOStream`.
- depends-on: 15, 20
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # SDL_gamepad.h is fully wrapped
  cmd: cmake -DHEADERS=SDL_gamepad.h -P tools/SdlCoverage.cmake
  expect: exit 0
  # Gamepad tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^Gamepad' --no-tests=error
  expect: exit 0
  # Gamepad lifetime tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^GamepadLifetime' --no-tests=error
  expect: exit 0
  # Header is listed and documented
  cmd: grep -q 'Gamepad\.h' CMakeLists.txt && grep -q 'Gamepad' README.md && grep -q 'Gamepad' CLAUDE.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `implementation-artifacts/implementation-project-plan.md`.
    Design: design reference §3 item 1.9, §4 row "Gamepad → its joystick".
    SDL facts: `SDL_OpenGamepad` checks the open list first, so reopening a gamepad that is open always succeeds; that is what makes `Gamepad` copyable. A gamepad's properties are its joystick's properties, so observation cannot tell a gamepad's close from its joystick's, and the session check is used. The joystick from `SDL_GetGamepadJoystick` belongs to the gamepad and must not be closed. Mappings are global and cannot be removed. Mapping strings and binding lists are memory the caller frees.
    Headless: a virtual joystick of gamepad type; gamepad sensors are reachable through it.

## Milestone 22 — Timer

- slug: timer
- reference-item: 1.10
- objective: wrap SDL's callback timers.
- scope: `SDL_AddTimer`, `SDL_AddTimerNS`, `SDL_RemoveTimer`; new class `Timer`.
- deliverables:
  1. `Timer`: a move-only registration for a millisecond or nanosecond callback timer owning a `std::function`;
  2. the callable is registered before the timer is added and stays alive until a call in progress returns;
  3. removing a timer from inside its own callback works.
- depends-on: 3
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # SDL_timer.h is wrapped or excluded
  cmd: cmake -DHEADERS=SDL_timer.h -P tools/SdlCoverage.cmake
  expect: exit 0
  # Timer tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^Timer' --no-tests=error
  expect: exit 0
  # Header is listed and documented
  cmd: grep -q 'Timer\.h' CMakeLists.txt && grep -q 'Timer' README.md && grep -q 'Timer' CLAUDE.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `implementation-artifacts/implementation-project-plan.md`.
    Design: design reference §3 item 1.10, §4 row "Timer callback still running at remove".
    SDL facts: the callback runs on SDL's timer thread and can fire before `SDL_AddTimer` returns. `SDL_RemoveTimer` only flags the timer, so its callback may still be running when remove returns. Stale timer IDs are looked up and rejected. `SDL_Quit` joins the timer thread and frees all timers.
    The ticks, counter and delay functions of `SDL_timer.h` are excluded (the C++ standard library covers them) and already recorded in `docs/sdl-exclusions.txt`.
    Tests: a real timer thread, synchronized with condition variables and timeouts; destroy the `Timer` while its callback runs.
