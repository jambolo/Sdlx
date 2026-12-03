# expansion — Project Plan

## Overview

- product: Sdlx, a C++17 static library (namespace `Sdlx`) that wraps the SDL3 C API in object-oriented RAII classes.
- repo root: `C:\Users\John\Projects\Sdlx`. Integration branch: `develop`. artifacts-dir: `docs`.
- project goal: add the first batch of classes beyond SDL's tier 1 core, in five groups:
  1. texture-based `Sprite`, `AnimatedSprite`, `TextureAtlas` and a `loadTexture` helper, which replace the Surface-based sprites, plus scope guards for `Renderer` and `Surface` state;
  2. `ScopedHint`, `HintCallback`, `LogOutput` and `ErrorSaver`, with the rest of `SDL_hints.h` and `SDL_log.h`;
  3. static `Filesystem` (the paths) and `Clipboard`; `MessageDialog` and `FileDialog`;
  4. GPU helpers: loading shaders from disk or memory, a graphics pipeline builder, an uploader for buffers and textures;
  5. new owners for `SDL_storage.h`, `SDL_asyncio.h`, `SDL_sensor.h`, `SDL_haptic.h` and `SDL_camera.h`;
  6. an `Application` base class over SDL's main callbacks (`SDL_main.h`), the non-blocking alternative to `eventLoop`.
- why: today's sprites blit Surfaces, while SDL3 programs draw with a `Renderer`; the other groups replace the boilerplate SDL3 programs repeat most (render-state save and restore, hint and log setup, keeping `SDL_GetError` intact during cleanup, path and clipboard memory that must be freed, dialog arrays that must stay alive, GPU shader, pipeline and staging code) and the remaining SDL headers with objects that need owners.
- users: C++ developers building SDL3 applications. Sdlx is at version 0.0.1 and has never been tagged, so the public API may break.
- design reference: `docs/claude-implementation-plan-for-reference.md`. For the tier 2 and tier 3 items it covers (2.1 hints and log, 2.2 clipboard, 2.3 dialogs, 2.4 paths, 2.6 haptic, 2.7 sensor, 2.8 camera, 3.2 storage, 3.3 async I/O, and the app-callback part of 3.8) it is authoritative for design (class shapes, lifetime mechanisms, SDL source evidence). This file is authoritative for milestone boundaries, order, Definitions of Done, and everything the reference doesn't cover (sprites, guards, `ErrorSaver`, GPU helpers).
- predecessor: `docs/implementation-project-plan.md` (project `implementation`, 22 milestones, all done) built the lifetime kernel and tier 1. Its Architecture, Techniques and Constraints still hold, as amended by the wrap-up commit `8cbc71b` (below); the parts every milestone needs are restated below.
- terms:
  - milestone: one section of this file; one pipeline run; one squash commit on `develop`.
  - phase, step: units the planner and decomposer create inside a milestone.
  - item: a numbered unit of the design reference (`2.1`, `3.3`).
- baseline (2026-11-28, `develop` at `8cbc71b`, "Initial implementation pass wrap-up and cleanup", which replaced the earlier `eef2780` when history was rewritten): 42 public headers and 5 internal headers, 1409 tests, SDL pinned at `release-3.4.20`, SDL3_image at `release-3.4.8`, GoogleTest `v1.18.0`. Every tier 1 header is fully wrapped; the headers of this project are `deferred` in `docs/sdl-exclusions.txt`.
- changes made by `8cbc71b` that every milestone must follow (they postdate the predecessor plan):
  - `Library` was renamed `Session` (`include/Sdlx/Session.h`, `src/Session.cpp`, `test/SessionTest.cpp`, suite `SessionTest`); its destructor runs `detail::runPendingPreDestroySteps()`, then `SDL_Quit()`, then `detail::runDeferredReleases()`;
  - the headers are split into public and private. The internal headers `Lifetime.h` (the kernel), `Callbacks.h` (`CallbackRegistration`, `OneShotCallback`, the callback registry), `Take.h` (`takeString`, `takeArray`, `takeStrings`), `GPUCommandBufferState.h` and `GPURenderStateRegistry.h` live in `src/`, are listed in `PRIVATE_HEADERS` in `CMakeLists.txt`, are not installed, and are never included by a public header. `Memory.h` is public and holds only `SdlPtr<T>` and `SdlDeleter`. See Techniques § Internal headers;
  - the version is `0.0.1` (was `0.1.0`); `CLAUDE.md` became `AGENTS.md`.
- decisions fixed by the owner:
  - the existing `Sprite`, `AnimatedSprite` and `SpriteFactory` (Surface-based, in `Sprite.h`) carry no value: they and their tests are deleted, and the new texture-based classes take the names `Sprite` and `AnimatedSprite` with an API designed from scratch (no compatibility, no behavior carried over);
  - `TextureAtlas` regions are defined in code only: no file format, no new dependency;
  - haptic, sensor and camera are checked headless only: automated tests cover failure paths, empty handles, lifetime rules and whatever the dummy drivers expose; no manual hardware check;
  - `Application` is implemented (the owner asked for it once it was confirmed that Sdlx's lifetime model supports SDL's main callbacks); it replaces `Session` for apps that use it;
  - the shader loader takes a directory and a base name, picks `<name>.spv`, `<name>.dxil` or `<name>.msl` from `SDL_GetGPUShaderFormats` with the matching entry point, and has an overload that takes in-memory blobs per format;
  - the existing API may break; no exceptions; nothing the C++ standard library covers is wrapped;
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
| `include/Sdlx/` | public headers (installed), one class per `<Class>.h`; consumers include `<Sdlx/X.h>`, sources include `"X.h"` |
| `src/` | one `<Class>.cpp` per header, plus the internal headers (`Lifetime.h`, `Callbacks.h`, `Take.h`, `GPUCommandBufferState.h`, `GPURenderStateRegistry.h`; not installed), which sources include by bare name |
| `test/` | GoogleTest; every `*.cpp` is globbed into its own executable `Sdlx_<filename>`, with `src/` on its include path so tests can check internals; tests are registered with `gtest_discover_tests`, so a ctest name is `<Suite>.<Test>` |
| `tools/` | `build-and-test.sh`, `check-linux.sh`, `SdlCoverage.cmake` (the gates) |
| `docs/` | the design reference, `sdl-exclusions.txt`, this plan, its ledger, pipeline artifacts (the `artifacts-dir`), the predecessor plan and ledger |
| `CMakeLists.txt` | `PUBLIC_HEADERS` (installed file set, verified by `Sdlx_verify_interface_header_sets`), `PRIVATE_HEADERS` (internal, in `src/`) and `SOURCES` lists (a new header or source must be added to the right one); fetches SDL3, SDL3_image, GoogleTest |
| `CMakePresets.json` | the CI configurations; the workflows only run `cmake --workflow --preset <name>` |
| `AGENTS.md`, `DEVELOPMENT.md`, `README.md` | conventions and non-obvious decisions (there is no `CLAUDE.md`); developer orientation; usage and Status list |
| `build/` | primary build tree (Visual Studio 17 2022 generator, CI settings, tests on); dependency sources under `build/_deps/` |

### Existing classes this project builds on

- `Renderer` (move-only, observed through its `ObjectState`), `Texture` (shares SDL's count, observes its renderer), `Surface` (shares SDL's count, or borrowed), `Window`, `IOStream` (+ `IOStreamInterface`), `Joystick`, `Gamepad`, `Properties`, `Subsystem`, `Session`.
- GPU: `GPUDevice` (copyable Sdlx share), `GPUShader`, `GPUGraphicsPipeline`, `GPUComputePipeline`, `GPUBuffer`, `GPUTexture`, `GPUTransferBuffer` (+ `Map`), `GPUCommandBuffer`, `GPUCopyPass`, `GPUFence`. Test shaders live in `test/GPUTestShaders.h` as embedded blobs.
- helpers: `Sdlx.h` (`loadSurface`, `loadColorKeyedSurface`, `eventLoop`); `Sprite.h` and `src/Sprite.cpp` (to be replaced); tests `test/AnimatedSpriteTest.cpp` and the `Sprite::draw` section of `test/SdlxTest.cpp` (to be replaced).
- kernel (internal `src/Lifetime.h`, `Sdlx::detail`): session number, `ObjectState` per SDL object (alive flag, attached state, pre-destroy steps), `SubsystemHold` (state `SubsystemHoldState`, tested with `heldFlags`), `Shared<T>` (state `SharedBlock<T>`, read with `sharedGet`), `runPendingPreDestroySteps`, `runDeferredReleases`. Helpers: public `Memory.h` (`SdlPtr<T>`, `SdlDeleter`); internal `src/Take.h` (`takeString`, `takeArray`, `takeStrings`) and `src/Callbacks.h` (`CallbackRegistration<R(Args...)>`, held through a `registerCallbackToken` token, and `OneShotCallback`).

### New components (target)

| Component | Form | Header |
|---|---|---|
| `ScopedHint`, `HintCallback`, `Hints` statics | guard; registration; static-only | `Hints.h` |
| `LogOutput`, `Log` statics | guard; static-only | `Log.h` |
| `ErrorSaver` | guard | planner's choice (e.g. `Error.h`) |
| `Renderer` state guards, `Surface` clip guard | guards | `Renderer.h`, `Surface.h` (or a new header) |
| `loadTexture` | free function returning `Texture` | `Sdlx.h` |
| `TextureAtlas` | value class (regions by name) | `TextureAtlas.h` |
| `Sprite`, `AnimatedSprite` | value classes drawing with a `Renderer` | `Sprite.h` (rewritten) |
| `Filesystem` | static-only | `Filesystem.h` |
| `Clipboard` | static-only | `Clipboard.h` |
| `MessageDialog`, `FileDialog` | builder or statics; one-shot records | planner's choice |
| shader loading, `GPUGraphicsPipelineBuilder`, `GPUUploader` | statics; builder; batch | GPU headers |
| `Storage` (+ `StorageInterface`) | move-only owner | `Storage.h` |
| `AsyncIO`, `AsyncIOQueue` | move-only owner; copyable Sdlx share | `AsyncIO.h` |
| `Sensor` | move-only owner, observed, session check | `Sensor.h` |
| `Haptic`, `HapticEffect` | move-only owner with session check; owner tracked by its `Haptic` | `Haptic.h` |
| `Camera`, `Camera::Frame` | copyable Sdlx share with session check; guard | `Camera.h` |
| `Application` | base class driven by SDL's main callbacks; owns the SDL session like `Session` | `Application.h` (+ a header for the `SDL_MAIN_USE_CALLBACKS` entry point) |

## Techniques

### Hybrid lifetime model (unchanged from the predecessor project)

Principle: mirror SDL's ownership tree.

- Where SDL destroys dependents with a parent, every dependent wrapper reads as empty afterwards: `get()` returns `nullptr` (or 0), `operator bool` is false, the destructor makes no SDL call.
- Where a dependent only needs its parent to exist and nobody can observe the parent's destruction, the dependent keeps the parent alive (SDL share or Sdlx share).
- Where SDL counts references, copies and dependents use that count.

| Mechanism | Used when | How |
|---|---|---|
| SDL share | SDL counts references | a copy adds a reference; a dependent holds a copy |
| Sdlx share | a dependent needs its parent alive, SDL has no count | parent is a copyable handle over `detail::Shared<T>`, stored as `std::shared_ptr<detail::SharedBlock<T>>` |
| Observe | SDL can destroy the object along with something else | `ObjectState` alive flag, cleared by a property cleanup |
| Session check | `SDL_Quit` destroys or invalidates the object | record `currentSession()`; a different session means empty and no destroy call |
| Subsystem hold | the object needs a subsystem to stay up | `SubsystemHold`, taken before the SDL create call |
| Guard | paired calls, saved and restored state | scoped object made only from an lvalue; holds a share of a counted subject, or observes a move-only subject and restores only while it is alive |
| Attached state | an SDL object needs a callable or bookkeeping | stored in the `ObjectState`, not in the wrapper; a bookkeeping type public code must not see goes in an internal header (as `GPURenderStateRegistry.h`) |
| Registration | SDL calls back into C++ | `CallbackRegistration` key as userdata, stored as a `std::shared_ptr<void>` token, or `OneShotCallback` for exactly-once callbacks |

### Kernel rules (each derived from SDL 3.4.20 source; evidence in the design reference, Appendix)

1. One state block per SDL object, reached through one pointer property with a cleanup callback; get-or-create inside `SDL_LockProperties`.
2. A cleanup callback does atomic writes and plain C++ only: no SDL call, no write to the properties being destroyed, never drops the last share of another object.
3. Observation only where something other than the owner can destroy the object.
4. Exactly one `SDL_InitSubSystem` per subsystem flag, through `SubsystemHold`.
5. Every member function reaches SDL through `get()`. SDL calls that crash on `nullptr`, or check a parameter only with `CHECK_PARAM` (compiled out under `SDL_DISABLE_INVALID_PARAMS`), get an Sdlx check first, with SDL's error message.

### Internal headers (from `8cbc71b`; `AGENTS.md` and `DEVELOPMENT.md` § Internal headers)

- The kernel and the helpers are internal: `src/Lifetime.h`, `src/Callbacks.h`, `src/Take.h` (and the GPU bookkeeping headers) are in `PRIVATE_HEADERS`, are not installed, and no public header includes them, directly or through another header. Only `Memory.h` (`SdlPtr`) is public.
- A public header names an internal type only through a forward declaration in its own `namespace detail { ... }` block, and stores it behind a pointer whose type needs no definition: `std::shared_ptr<detail::ObjectState>`; `std::shared_ptr<detail::SubsystemHoldState>` for a hold; `std::shared_ptr<detail::SharedBlock<T>>` for a `Shared<T>`; a bare `std::shared_ptr<void>` token for a `CallbackRegistration` (`get()` is its userdata, `reset()` unregisters).
- A source builds a `SubsystemHold`, `Shared<T>` or `CallbackRegistration` as usual and moves it into the member (an rvalue converts to the stored pointer; an explicit constructor turns it back). The stored pointer's `operator bool` doesn't see staleness: test a stored hold with `detail::heldFlags(hold_)` and read a stored share with `detail::sharedGet(shared_)`.
- Any member function that needs a complete internal type (a `get()` that calls `ObjectState::alive` or `isCurrentSession`, an `owns()` that tests the hold, a guard's constructor and destructor that check an `ObjectState`) is defined in the source file, not inline. A template in a public header (such as `Application`'s `run<T>`) therefore cannot touch the kernel or the helpers: it forwards to a non-template function defined in a source file.
- A new internal type shared by several sources goes in a new header in `src/`, added to `PRIVATE_HEADERS`. `Sdlx_verify_interface_header_sets` (built by the gate's CI settings) compiles each public header with only the interface include path (`include/`), so a public header that includes an internal one fails the gate; the library and test builds alone would not catch it, since sources and tests see `src/`. The project DoD also greps for it.

### Other conventions

- errors: no exceptions. A failed constructor leaves an empty object; functions return SDL's `bool` or a sentinel; the caller reads `SDL_GetError`. Never overwrite `SDL_GetError` in a cleanup path (no `Destroy(nullptr)` calls).
- callbacks: `std::function` behind a `noexcept` trampoline; the Doxygen comment names the thread the callback runs on; a callable is never deleted while SDL may still call it.
- returned memory: `std::string` for strings, `std::vector` for short lists, `SdlPtr<T>` for large buffers. Never a raw pointer the caller must free.
- naming: drop `SDL_` and the entity noun, camelCase (`SDL_GetClipboardText` → `Clipboard::getText`); functions on subsystem-wide state are static members of the most closely related class.
- plain SDL structs (`SDL_Rect`, `SDL_FRect`, `SDL_Color`, create-info structs) are used as they are.
- residual rules that cannot be enforced are documented with `@warning` only.

### Headless testing

- driver hints set before init: video `dummy` (`offscreen` for OpenGL), audio `dummy`, camera `dummy`; joysticks are virtual.
- never show UI: no test may display a message box or a file dialog or open real hardware deliberately. `GTEST_SKIP` when a capability is missing, as the GPU tests do. Real controllers or cameras may be attached, so tests never assert device counts.
- lifetime tests destroy in the wrong order and quit with the object alive, and assert the result; suites named `<Class>Lifetime...`.
- `LifetimeSdlBehavior...`-style tests assert any SDL behavior a new class relies on, so a later SDL pin move re-checks it.

### Coverage accounting

Every function SDL declares is wrapped (called somewhere in `src/` or `include/Sdlx/`), excluded (reason recorded) or deferred, per `docs/sdl-exclusions.txt`. `cmake -DHEADERS=<list> -P tools/SdlCoverage.cmake` exits non-zero if a function of those headers is in none of the three states. A deferred function passes that check, so a milestone that takes over a header deletes its `deferred` line and then must wrap or exclude (with a reason) every function the header declares.

## Constraints

- language and toolchain: C++17, no extensions; `cmake_minimum_required(VERSION 3.24...4.5)` (a newer CMake feature needs a `CMAKE_VERSION` guard); MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic` with no warnings (CI builds with `Sdlx_WARNINGS_AS_ERRORS=ON`).
- every public header compiles on its own (`Sdlx_verify_interface_header_sets`): a header includes everything it uses.
- public and private headers stay separate (Techniques § Internal headers): no file in `include/Sdlx/` includes `Lifetime.h`, `Callbacks.h`, `Take.h`, `GPUCommandBufferState.h`, `GPURenderStateRegistry.h` or any other header in `src/`; internal types appear in public headers only as forward declarations behind `std::shared_ptr`.
- SDL: pinned `release-3.4.20`, minimum 3.4. Never edit anything under `build/` or `out/`. SDL3_image stays a private dependency: public headers must not include `<SDL3_image/...>`.
- public API: may break. Raw pointers remain only as adopting constructors and `get()`/`release()`. No wrapper stores a raw pointer to another wrapped object.
- style: Doxygen `//!` with `@param` for every parameter, zero Doxygen warnings; clang-format (`.clang-format`, Microsoft style, 120 columns); naming per `AGENTS.md` § Style (PascalCase types, camelCase functions, `_` suffix on members, `g_`/`s_` prefixes, UPPER_SNAKE_CASE constants).
- tests: headless (Techniques); no existing test is weakened or deleted to make a change pass, except the Surface-based sprite tests that Milestone 3 deletes with their classes; a test whose subject's API changed is rewritten to the new API. Existing tests are not converted to the new helpers (`ScopedHint` and the like) unless a milestone says so.
- documentation per milestone: `README.md` Status list (and usage examples a milestone replaces); `AGENTS.md` class list in its first paragraph plus one "Things that aren't obvious" bullet per new class or group, replacing any bullet the milestone makes wrong; `DEVELOPMENT.md` gets one line per new component and nothing about progress.
- `docs/sdl-exclusions.txt`: a milestone that wraps a header deletes its `deferred` line; every function it does not wrap gets an `excluded` line with a reason.
- version: `project(... VERSION ...)` in `CMakeLists.txt` is not changed (a change triggers a release tag).
- git: nothing is pushed. `sudo` is never used.
- formatting and lint are project rules but not milestone gates; CI enforces them at project end.

## Environment

- host: Windows 11, Git Bash (POSIX sh). `core.autocrlf=true`; `.gitattributes` checks `*.sh` out with LF.
- on `PATH`: `cmake` 4.4.4, `ctest`, `doxygen` 1.18.0, `git`, `wsl`. Not on `PATH`: `clang-format`, `clang-tidy` (under `C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\Llvm\x64\bin`), `dot`.
- primary build tree `build/`: Visual Studio 17 2022 (multi-config), CI settings, tests on. Test executables: `build/test/Release/Sdlx_<name>.exe`. GPU tests run on Direct3D 12 with the dummy video driver on this machine.
- Windows hazard: a dependency clone under a long path fails ("Filename too long", SDL3_image). Worker worktrees live outside the repo (`../worktrees/...`); their build trees use a short path and reuse the primary checkout's fetched sources (the gate scripts handle this).
- WSL: distro `Ubuntu` (22.04.5), `g++` 11.4.0, CMake 4.5.0, 16 cores; repo at `/mnt/c/Users/John/Projects/Sdlx`. No GPU driver works with the dummy video driver there, so GPU tests skip; they run on Vulkan (lavapipe) with `SDL_VIDEO_DRIVER=offscreen`, except those that need DXBC, DXIL or MSL shaders.
- calling WSL from Git Bash: prefix `MSYS_NO_PATHCONV=1` and run a script file (`wsl.exe -d Ubuntu -- bash <path>`).
- memory: the host has run out of memory when several builds ran at once; run one build at a time. A test with a wait loop must have a timeout (an earlier milestone left never-ending poll loops).

## Planner standard context

Every milestone's planner applies all of this.

- read first: `AGENTS.md`; `DEVELOPMENT.md` (§ Wrapper design, § Testing, § Tools, § Adding a wrapper); this file's sections Overview, Architecture, Techniques, Constraints, Environment; for a milestone that names design-reference items, those items in `docs/claude-implementation-plan-for-reference.md` §3, their rows in §4, and the matching Appendix rows (line numbers were read at SDL 3.4.20; re-verify against `build/_deps/sdl3-src/src/`).
- read the existing class closest to what you build and follow its shape: `Joystick` for an observed owner with a subsystem hold, `Cursor` or `Gamepad` for the session check, `GPUDevice` for an Sdlx share, `Surface::Lock` and `Properties::Lock` for guards, `EventFilter` for a guard that restores a replaced callback, `Timer` and `VirtualJoystick` for callables SDL calls on another thread (and for a `CallbackRegistration` stored as a token), `GPURenderState` and `src/GPURenderStateRegistry.h` for attached bookkeeping in an internal header, `IOStream` and `IOStreamInterface` for an adaptor interface, `Keyboard` for a static-only class.
- do not plan beyond the milestone you were given.
- workers see only their step file: not `AGENTS.md`, not this file, not the design reference. The brief must restate every convention, command and SDL fact a step needs.
- gates: `bash tools/build-and-test.sh` (Windows: configure with CI's settings if needed, build Release with warnings as errors, verify the public headers, run all tests) and `bash tools/check-linux.sh` (the same inside WSL Ubuntu, headless). Every phase Definition of Done includes the first; the last phase's includes both.
- worker build trees: a worktree has no build tree. Create one with `bash tools/build-and-test.sh <short absolute build dir outside the worktree>`.
- file convention: class `X` lives in `include/Sdlx/X.h`, `src/X.cpp`, `test/XTest.cpp`; the header goes in `PUBLIC_HEADERS` and the source in `SOURCES` in `CMakeLists.txt`; an internal header goes in `src/` and in `PRIVATE_HEADERS`. Internal headers are included only by sources and tests (Techniques § Internal headers); every brief restates that rule and the forward-declaration pattern for any step that touches a public header.
- an SDL behavior that contradicts the design reference or this plan is a finding, not something to work around silently: stop and return `needs-human` with the evidence.

## Out of scope

- items of the design reference not named in a milestone and still in scope: 2.5 touch and pen; 3.4 tray; 3.5 HID; 3.8 platform functions (`SDL_system.h`; the app-callback part of 3.8 is Milestone 13); 3.9 locales.
- other ideas from the brainstorm that produced this plan: `BitmapFont`, `Framebuffer`, `ResourceCache`, a GPU frame helper (acquire, swapchain, clear, submit), `FrameClock`, `EventDispatcher`, typed user events, `InputState` and action maps, `GamepadManager`, `Sound`/`Mixer`, `System` and `DateTime` statics, rect helpers.
- an atlas file format; loading sprite or animation data from files.
- anything the C++ standard library covers, including the file operations of `SDL_filesystem.h` (already excluded).
- SDL_image beyond its current private use, SDL_ttf, SDL_mixer.
- converting existing tests to the new helpers; version bumps, releases, pushing, changes to CI workflows or `CMakePresets.json`.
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
# No header this project took over is still deferred
cmd: ! grep -Eq '^deferred[[:space:]]+SDL_(hints|log|clipboard|dialog|messagebox|filesystem|storage|asyncio|sensor|haptic|camera|main)\.h' docs/sdl-exclusions.txt
expect: exit 0
# Every header this project took over is wrapped or excluded
cmd: cmake -DHEADERS=SDL_hints.h,SDL_log.h,SDL_clipboard.h,SDL_dialog.h,SDL_messagebox.h,SDL_filesystem.h,SDL_storage.h,SDL_asyncio.h,SDL_sensor.h,SDL_haptic.h,SDL_camera.h,SDL_main.h -P tools/SdlCoverage.cmake
expect: exit 0
# The Surface-based sprites are gone
cmd: ! grep -rqE 'SpriteFactory|draw\(Surface' include/Sdlx src test
expect: exit 0
# No public header includes an internal header
cmd: ! grep -rqE '#include[[:space:]]*[<"](Sdlx/)?(Lifetime|Callbacks|Take|GPUCommandBufferState|GPURenderStateRegistry)\.h' include/Sdlx
expect: exit 0
# The version is unchanged
cmd: grep -c 'VERSION 0.0.1' CMakeLists.txt
expect: 1
# CI is green
manual: Push develop and confirm the CI build-and-test job passes on ubuntu-latest and windows-latest for that commit; open a pull request and confirm the lint-and-format job passes.
```

## Milestone 1 — Hints, log and error saver

- slug: hints-log-error
- reference-item: 2.1, plus `ErrorSaver` (not in the reference)
- objective: wrap `SDL_hints.h` and `SDL_log.h` with scoped and registered forms, and give cleanup paths a way to keep `SDL_GetError` intact.
- scope: `SDL_hints.h`, `SDL_log.h`; `SDL_GetError`/`SDL_SetError` (already called; `SDL_error.h` stays excluded); new headers `Hints.h`, `Log.h` and the `ErrorSaver` header; `docs/sdl-exclusions.txt`; documentation.
- deliverables:
  1. `Hints` statics: set (with and without priority), get as `std::string` (a copy, since SDL's pointer is valid only until the hint changes) with a way to tell "unset" from "empty", get boolean, reset one, reset all.
  2. `ScopedHint`: sets a hint (optionally with priority) and restores the previous value, or resets the hint if it had none, when it ends; move-only; nests in LIFO order.
  3. `HintCallback`: a move-only registration owning a `std::function` for one hint name; SDL calls it once during add; removal uses the exact (name, function, userdata) triple SDL requires.
  4. `Log` statics: message at each priority taking an already-formatted string (no printf-style variadics in the public API), priority get/set per category, set all, reset, priority prefixes.
  5. `LogOutput`: a guard that installs a `std::function` as SDL's log output function and restores the function it replaced, in the manner of `EventFilter`; the callable runs on whichever thread logs.
  6. `ErrorSaver`: a guard that copies `SDL_GetError()` when made and restores it with `SDL_SetError("%s", ...)` when it ends; move-only.
  7. Test suites whose names start with `Hints`, `ScopedHint`, `HintCallback`, `Log`, `LogOutput` and `ErrorSaver`, including what happens to each across `SDL_Quit`.
  8. `docs/sdl-exclusions.txt`: the `deferred` lines for `SDL_hints.h` and `SDL_log.h` deleted; every function not wrapped (for example the printf-style variadic loggers) has an `excluded` line with a reason.
- depends-on: nothing
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # Hints and log headers are no longer deferred
  cmd: ! grep -Eq '^deferred[[:space:]]+SDL_(hints|log)\.h' docs/sdl-exclusions.txt
  expect: exit 0
  # Hints and log headers are wrapped or excluded
  cmd: cmake -DHEADERS=SDL_hints.h,SDL_log.h -P tools/SdlCoverage.cmake
  expect: exit 0
  # New tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^(Hints|ScopedHint|HintCallback|Log|LogOutput|ErrorSaver)' --no-tests=error
  expect: exit 0
  # Headers are listed and documented
  cmd: grep -q 'Hints\.h' CMakeLists.txt && grep -q 'Log\.h' CMakeLists.txt && grep -q 'ScopedHint' README.md && grep -q 'LogOutput' AGENTS.md && grep -q 'ErrorSaver' AGENTS.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `docs/expansion-project-plan.md`.
    Design: design reference §3 item 2.1 and §4 row "Event watches, hint callbacks, clipboard data". `ErrorSaver` is not in the reference: it exists because Sdlx repeatedly has to avoid overwriting `SDL_GetError` in cleanup paths (`AGENTS.md`: Window, Texture, Renderer never call their destroy function with nullptr for this reason). `SDL_error.h` stays `excluded`; calling `SDL_GetError`/`SDL_SetError` is fine (a called function counts as wrapped).
    SDL facts to verify in `build/_deps/sdl3-src/src/SDL_hints.c` and `SDL_log.c` before designing: SDL calls a hint callback once inside `SDL_AddHintCallback`; `SDL_RemoveHintCallback` matches name, callback and userdata; what `SDL_Quit` does to hints, hint callbacks, log priorities and the log output function (the reference says SDL does not reset the output function at quit, so the `LogOutput` guard is what keeps the callable valid); `SDL_GetHint` returns a pointer valid only until the hint changes; which thread a hint callback runs on (the thread that changes the hint).
    `SDL_GetError` is thread-local, so `ErrorSaver` restores on the thread that made it; document that it must end on that thread.
    Internal headers: `HintCallback` and `LogOutput` keep their callable through `CallbackRegistration` (internal `src/Callbacks.h`), stored in the public header as a bare `std::shared_ptr<void>` token (`get()` is the userdata, `reset()` unregisters), as `Timer`, `EventWatch` and `EventFilter` do since `8cbc71b`. `Hints.h`, `Log.h` and the `ErrorSaver` header include no internal header; any internal type they name is forward-declared in a `namespace detail { ... }` block and its users are defined in the source file. `takeString` and friends are in internal `src/Take.h`.
    Tests: the tests of other classes set hints directly; do not convert them. Use a log category and hint names that other tests don't depend on, and restore global state at the end of each test.

## Milestone 2 — Renderer and Surface state guards

- slug: render-state-guards
- reference-item: none (new)
- objective: replace the save-set-restore boilerplate for renderer and surface state with scope guards.
- scope: `Renderer` and `Surface` (new nested guard types, or a new header); no new SDL functions; documentation.
- deliverables:
  1. Renderer guards that save state when made, set the new value, and restore the saved value when they end: render target, draw color, draw blend mode, viewport, clip rect (including "clipping off"), render scale, color scale. One guard per kind, or one guard that can save a chosen set of kinds; the planner decides.
  2. A guard ends without any SDL call when its renderer is gone (destroyed, moved-from wrapper's object destroyed, or `SDL_Quit`), and never stores a raw pointer to the `Renderer` wrapper (it is move-only and may move while the guard lives).
  3. The target guard keeps the previous target alive (a shared `Texture`, as `Renderer::getTarget` returns), and restores "no target" when there was none.
  4. A `Surface` clip-rect guard that holds a share of its surface, as `Surface::Lock` does.
  5. Guards are move-only, made only from lvalues, and nest; restoring out of LIFO order is documented with `@warning`.
  6. Test suites whose names start with `RendererGuard` and `SurfaceClipGuard` (lifetime suites `RendererGuardLifetime...`), on a software renderer.
- depends-on: nothing
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # Guard tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^(RendererGuard|SurfaceClipGuard)' --no-tests=error
  expect: exit 0
  # Guards are documented
  cmd: grep -qi 'guard' README.md && grep -q 'RendererGuard\|Renderer::.*Guard' AGENTS.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `docs/expansion-project-plan.md`.
    Not in the design reference; follow its Guard mechanism. Read `AGENTS.md` bullets "`Renderer` observes its renderer" and "`Texture` observes its renderer", and `Surface::Lock`.
    `Renderer` is move-only and holds its renderer's `ObjectState` (internal `src/Lifetime.h`, stored in `Renderer.h` as a forward-declared `std::shared_ptr<detail::ObjectState>`); a guard can hold the raw `SDL_Renderer *` plus a share of that `ObjectState` and restore only while the state is alive. The guard's header must not include `Lifetime.h`: declare the member the same way and define every guard function that calls `ObjectState::alive` (constructor, destructor, any `restore`) in `src/Renderer.cpp`, not inline. A renderer for a window can lose its state when the window is destroyed; a software renderer when video quits or at `SDL_Quit`.
    The SDL getters needed already exist on `Renderer` (`getTarget`, `getDrawColor`, `getViewport`, `getClipRect`, `isClipEnabled`, `getScale`, `getColorScale`, blend mode getter); check names in `include/Sdlx/Renderer.h`. `SDL_SetRenderViewport(r, nullptr)` and `SDL_SetRenderClipRect(r, nullptr)` mean "whole target" and "clipping off"; restore those states exactly. Changing the target resets the viewport and clip rect in SDL; document the interaction and test it.
    Tests: `SDL_CreateSoftwareRenderer` on an in-memory `Surface`, as `test/TextureTest.cpp` does; read pixels back to prove restoration where it matters.

## Milestone 3 — Texture sprites and atlas

- slug: texture-sprites
- reference-item: none (new; replaces the Surface-based sprites)
- objective: replace the Surface-blitting sprites with sprites, animations and an atlas drawn through a `Renderer`.
- scope: delete the old `Sprite`, `AnimatedSprite`, `SpriteFactory` and their tests; rewrite `Sprite.h` and `src/Sprite.cpp`; new `TextureAtlas.h`/`src/TextureAtlas.cpp`; `loadTexture` in `Sdlx.h`; `README.md`, `AGENTS.md`, `DEVELOPMENT.md`.
- deliverables:
  1. The old classes removed: `Sprite`, `AnimatedSprite`, `AnimationGroup`, `SpriteFactory`, their `Frame`/`Animation` structs, `test/AnimatedSpriteTest.cpp` and every old-sprite suite in `test/SdlxTest.cpp` (today `SpriteDrawTest`, `SpriteTest`, `SpriteLifetime`; suite names may be reused by the new tests), and the `AGENTS.md` bullets that describe them ("Helpers return and hold wrappers" keeps only its `loadSurface`/`loadColorKeyedSurface` content; "`advanceTime`" and "An `AnimatedSprite` may have no image" are replaced). `loadSurface` and `loadColorKeyedSurface` stay.
  2. `loadTexture(Renderer const &, path)`: loads an image (through the existing private SDL_image use) and returns a `Texture`, empty on failure with `SDL_GetError` set; optionally a color-keyed variant reusing `loadColorKeyedSurface`.
  3. `TextureAtlas`: one `Texture` plus named regions (`SDL_FRect`, with optional per-region origin/pivot) added in code; lookup by name and by index; regions can be generated from a uniform grid. It keeps its texture alive (a share).
  4. `Sprite`: draws one atlas region (or a whole texture) with a `Renderer &`: position, origin/pivot, scale, rotation, flip, color and alpha modulation; `draw` returns `false` and draws nothing when its texture or renderer is gone.
  5. `AnimatedSprite`: frames referencing atlas regions with per-frame durations; modes loop, once, ping-pong (in ping-pong each frame plays once per pass, the end frames are not doubled); play, pause, restart, seek by time or frame, `isFinished`; advancing by elapsed seconds handles large steps in constant time and zero-length animations without looping forever. Animation definitions are shared immutably between sprites.
  6. Sprites keep what they draw from alive (atlas or texture share); no raw pointers to wrappers.
  7. Test suites whose names start with `LoadTexture`, `TextureAtlas`, `Sprite` and `AnimatedSprite` (lifetime suites `SpriteLifetime...`), on a software renderer, checking drawn pixels.
  8. `README.md` sprite usage example rewritten for the new API.
- depends-on: 2
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # The Surface-based sprites are gone
  cmd: ! grep -rqE 'SpriteFactory|AnimationGroup|draw\(Surface' include/Sdlx src test
  expect: exit 0
  # Sprites draw with a Renderer
  cmd: grep -q 'Renderer' include/Sdlx/Sprite.h
  expect: exit 0
  # New tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^(LoadTexture|TextureAtlas|Sprite|AnimatedSprite)' --no-tests=error
  expect: exit 0
  # Atlas header is listed and everything is documented
  cmd: grep -q 'TextureAtlas\.h' CMakeLists.txt && grep -q 'TextureAtlas' README.md && grep -q 'TextureAtlas' AGENTS.md && grep -q 'TextureAtlas' DEVELOPMENT.md
  expect: exit 0
  # Old AGENTS.md sprite rules are gone
  cmd: ! grep -q 'plays the end frame twice' AGENTS.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `docs/expansion-project-plan.md`.
    Owner decision: the existing Surface-based `Sprite`, `AnimatedSprite`, `AnimationGroup` and `SpriteFactory` carry no value. Do not keep, adapt or imitate their API, behavior or quirks (for example the doubled end frame in ping-pong or `MODE_ONCE` freezing at the start of the last frame); design the new classes from scratch. Delete their tests; that deletion is allowed by Constraints.
    Atlas regions are defined in code only: no file format, no parser, no new dependency.
    `Texture` shares SDL's count and observes its renderer (`AGENTS.md`); it reads as empty after its renderer dies, so a sprite holding a `Texture` share learns that by checking it. `Renderer` is move-only, so `draw` takes it by reference at each call rather than storing it. Milestone 2's renderer guards are available if a draw must change and restore renderer state (for example color mod belongs to the texture, which other sprites share: set and restore it, or document why not).
    `loadSurface` uses SDL_image privately (`IMG_Load`); `Texture(Renderer const &, Surface const &)` already exists. SDL_image must stay private: no SDL_image include in a public header.
    Draw with `SDL_RenderTextureRotated`/`Renderer::drawTextureRotated` (flip and rotation) and the texture's color and alpha mod.
    Tests: software renderer on an in-memory surface, a small generated atlas texture (no image files needed except where `loadTexture` is tested; write a BMP to a temp dir with `Surface::saveBMP` to test it).
    Coding style examples in `AGENTS.md` § Style name `AnimatedSprite`, `frameTime_`, `rect_`, `MODE_LOOP` and the plain structs `Frame`, `Animation`, `AnimationGroup`; update those examples to names that exist after this milestone.

## Milestone 4 — Filesystem paths and clipboard

- slug: filesystem-clipboard
- reference-item: 2.4, 2.2
- objective: wrap the platform paths of `SDL_filesystem.h` and the whole of `SDL_clipboard.h` as static classes that return owned C++ values.
- scope: `SDL_filesystem.h` (the four non-std functions), `SDL_clipboard.h`; new headers `Filesystem.h`, `Clipboard.h`; `docs/sdl-exclusions.txt`; documentation.
- deliverables:
  1. `Filesystem` statics: `getBasePath`, `getPrefPath(org, app)`, `getUserFolder(folder)` returning `std::string` (empty on failure), `globDirectory(path, pattern, flags)` returning `std::vector<std::string>`. The other seven functions stay excluded.
  2. `Clipboard` statics: text and primary-selection text set/get/has (`std::string`), `setData` with a provider callable and MIME types (the callable freed in SDL's cleanup callback), `clear`, `getData(mimeType)` returning `SdlPtr` plus size, `hasData`, `getMimeTypes` as a vector.
  3. Sdlx checks before SDL calls that dereference null arguments or check them only with `CHECK_PARAM`.
  4. Test suites whose names start with `Filesystem` and `Clipboard` (lifetime suite `ClipboardLifetime...` for the provider callable across video quit and `SDL_Quit`), using the dummy video driver; `getPrefPath` tests create nothing outside a temp dir or delete what they create.
  5. `docs/sdl-exclusions.txt`: `deferred` lines for `SDL_filesystem.h` and `SDL_clipboard.h` deleted.
- depends-on: nothing
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # Headers are no longer deferred
  cmd: ! grep -Eq '^deferred[[:space:]]+SDL_(filesystem|clipboard)\.h' docs/sdl-exclusions.txt
  expect: exit 0
  # Headers are wrapped or excluded
  cmd: cmake -DHEADERS=SDL_filesystem.h,SDL_clipboard.h -P tools/SdlCoverage.cmake
  expect: exit 0
  # New tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^(Filesystem|Clipboard)' --no-tests=error
  expect: exit 0
  # Headers are listed and documented
  cmd: grep -q 'Filesystem\.h' CMakeLists.txt && grep -q 'Clipboard\.h' CMakeLists.txt && grep -q 'Clipboard' README.md && grep -q 'Filesystem' AGENTS.md && grep -q 'Clipboard' AGENTS.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `docs/expansion-project-plan.md`.
    Design: design reference §3 items 2.2 and 2.4, §4 row "Event watches, hint callbacks, clipboard data", Appendix row on dummy-video clipboard (`video/SDL_clipboard.c`).
    SDL facts to verify: `SDL_GetBasePath` and `SDL_GetUserFolder` return memory SDL keeps (cached; check whether `SDL_Quit` frees it), `SDL_GetPrefPath`, `SDL_GetClipboardText`, `SDL_GetPrimarySelectionText`, `SDL_GetClipboardData` and `SDL_GetClipboardMimeTypes` return memory the caller frees (internal `src/Take.h` `takeString`, `takeStrings`; public `Memory.h` `SdlPtr`); `SDL_GetPrefPath` creates the directory; the clipboard functions need video initialized; when SDL calls the clipboard cleanup callback (replace, clear, video quit) and on which thread the data callback runs.
    The clipboard provider callable is kept with the internal helpers in `src/Callbacks.h` (or attached state); `Clipboard.h` and `Filesystem.h` include no internal header.
    The file operations of `SDL_filesystem.h` are already `excluded` (std::filesystem); keep them so.
    Tests: dummy video driver (`SDL_HINT_VIDEO_DRIVER`), which round-trips clipboard text and data through SDL's internal store. Never touch the real user clipboard contents beyond what the dummy driver keeps.

## Milestone 5 — Message and file dialogs

- slug: dialogs
- reference-item: 2.3
- objective: wrap `SDL_messagebox.h` and `SDL_dialog.h` so callers don't manage button arrays, filter arrays or callback lifetimes.
- scope: `SDL_messagebox.h`, `SDL_dialog.h`; new header(s) for `MessageDialog` and `FileDialog`; `docs/sdl-exclusions.txt`; documentation.
- deliverables:
  1. `MessageDialog` (named to avoid Windows' `MessageBox` macro): a builder that owns its title, message, buttons (text, ID, default-return and default-escape flags) and optional color scheme, with an optional parent `Window`; `show()` returns the chosen button ID or failure; a static for the simple message box.
  2. `FileDialog` statics for open file, save file and open folder, plus the properties form: filters given as C++ values and copied into a one-shot record that also owns the callable and lives until SDL calls back (SDL requires the filters to stay valid until then); the callable receives the chosen paths as `std::vector<std::string>`, the filter index, and a way to tell cancel from error; optional parent `Window`, default location, allow-many.
  3. Sdlx refuses invalid arguments itself, before any UI can appear.
  4. Test suites whose names start with `MessageDialog` and `FileDialog` that cover only paths which fail before SDL shows anything; no test may display a dialog or block.
  5. `docs/sdl-exclusions.txt`: `deferred` lines for `SDL_dialog.h` and `SDL_messagebox.h` deleted.
- depends-on: nothing
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # Headers are no longer deferred
  cmd: ! grep -Eq '^deferred[[:space:]]+SDL_(dialog|messagebox)\.h' docs/sdl-exclusions.txt
  expect: exit 0
  # Headers are wrapped or excluded
  cmd: cmake -DHEADERS=SDL_dialog.h,SDL_messagebox.h -P tools/SdlCoverage.cmake
  expect: exit 0
  # New tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^(MessageDialog|FileDialog)' --no-tests=error
  expect: exit 0
  # Classes are documented
  cmd: grep -q 'MessageDialog' README.md && grep -q 'FileDialog' README.md && grep -q 'MessageDialog' AGENTS.md && grep -q 'FileDialog' AGENTS.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `docs/expansion-project-plan.md`.
    Design: design reference §3 item 2.3, §6 item 6 (platform dialog backends were not read; "the callback runs exactly once" is confirmed only for error paths). Use `OneShotCallback` (internal `src/Callbacks.h`, used only in the source file; the dialog headers include no internal header); if SDL can accept a request and never call back, the record leaks rather than risk a call into freed memory, as `runOnMainThread` does (document it).
    UI hazard: on Windows, SDL's message box and file dialogs are native and do not depend on the video driver, so a test that reaches `SDL_ShowMessageBox` or `SDL_ShowOpenFileDialog` with valid arguments would show a window and block, even with the dummy driver. Tests must reach only failures Sdlx detects itself or failures SDL reports before showing UI (verify in `build/_deps/sdl3-src/src/dialog/` and `src/video/SDL_video.c` which those are). The callback of a file dialog may run on another thread; document it.
    Check `SDL_MessageBoxData`/`SDL_MessageBoxButtonData` field lifetimes (pointers must stay valid during the call only) and what `buttonid` holds when the user closes the box without a button.

## Milestone 6 — GPU shader loading and pipeline builder

- slug: gpu-shaders-pipelines
- reference-item: none (new)
- objective: remove the per-program `LoadShader` and pipeline-description boilerplate of SDL_GPU programs.
- scope: `GPUShader`, `GPUComputePipeline`, a new `GPUGraphicsPipelineBuilder`; no new SDL functions; documentation.
- deliverables:
  1. Shader loading from disk: given a `GPUDevice`, a directory, a base name, a stage and the resource counts (samplers, storage textures, storage buffers, uniform buffers), pick the first format the device supports (`SDL_GetGPUShaderFormats`) among `<name>.spv` (SPIR-V, entry `main`), `<name>.dxil` (DXIL, entry `main`) and `<name>.msl` (MSL, entry `main0`), read it, and return a `GPUShader`, empty with `SDL_GetError` set on failure (missing file, no supported format).
  2. The same from memory: an overload that takes a blob per format (any subset of SPIR-V, DXIL, MSL, optionally DXBC) and picks as above.
  3. Compute pipelines loaded the same two ways, with the compute-pipeline counts and thread counts.
  4. `GPUGraphicsPipelineBuilder`: fluent setters for shaders (taking `GPUShader`s), primitive type, vertex buffer descriptions and attributes, rasterizer, multisample and depth-stencil state, color targets (format plus blend state), depth-stencil format; it owns every array `SDL_GPUGraphicsPipelineCreateInfo` points to, so nothing dangles; `build(GPUDevice const &)` returns a `GPUGraphicsPipeline`. Sensible defaults (triangle list, fill, no cull, one color target only if set).
  5. Test suites whose names start with `GPUShaderLoad`, `GPUComputePipelineLoad` and `GPUGraphicsPipelineBuilder`; GPU tests skip when no device can be made, as the existing GPU tests do; the disk tests write the embedded test shaders of `test/GPUTestShaders.h` to a temp dir and load them back.
- depends-on: nothing
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # New tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^(GPUShaderLoad|GPUComputePipelineLoad|GPUGraphicsPipelineBuilder)' --no-tests=error
  expect: exit 0
  # Builder is documented
  cmd: grep -q 'GPUGraphicsPipelineBuilder' README.md && grep -q 'GPUGraphicsPipelineBuilder' AGENTS.md && grep -q 'GPUGraphicsPipelineBuilder' DEVELOPMENT.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `docs/expansion-project-plan.md`.
    Not in the design reference. Owner decision on the loader: directory + base name, format chosen from `SDL_GetGPUShaderFormats`, plus an in-memory overload per format.
    Read `AGENTS.md` bullets on `GPUDevice` and "GPU resources hold a share of their device": `GPUShader`, `GPUGraphicsPipeline` and `GPUComputePipeline` keep a copy of their create info with pointers cleared, because those arrays usually don't outlive creation; the builder makes them outlive it until `build` returns. SDL validates GPU create infos only on a debug-mode device, with `SDL_assert_release`, so tests must not pass invalid descriptions.
    Read files with `IOStream::loadFile` (returns `SdlPtr`) rather than iostreams, so errors land in `SDL_GetError`. Use `std::string` paths joined with `/`.
    GPU tests run on Direct3D 12 with the dummy video driver on Windows; in WSL they skip with the dummy driver and run on Vulkan (lavapipe) with `SDL_VIDEO_DRIVER=offscreen`, except those needing DXBC, DXIL or MSL. Shaders used by tests go in `test/GPUTestShaders.h` (add any new ones there).

## Milestone 7 — GPU uploads

- slug: gpu-uploads
- reference-item: none (new)
- objective: replace the create-transfer-buffer, map, copy, unmap, copy-pass, submit sequence with one helper.
- scope: new `GPUUploader` (header of the planner's choice), creation helpers on `GPUBuffer` and `GPUTexture`; no new SDL functions; documentation.
- deliverables:
  1. `GPUUploader`: queue any number of buffer uploads (bytes plus destination `GPUBuffer` and offset) and texture uploads (pixels plus destination `GPUTexture` region, layer and mip level), packed into one or more transfer buffers it owns with the alignment SDL requires; `record(GPUCommandBuffer &)` records them in one copy pass; `submit()` acquires its own command buffer, records and submits, optionally returning a `GPUFence` or waiting for completion. The uploader keeps its transfer buffers until the upload is known finished (fence or wait), or documents when they may be released.
  2. Convenience creation: a `GPUBuffer` created and filled from data, and a `GPUTexture` created from a `Surface` (2D, one mip unless mipmaps are requested and generated), converting the surface to a pixel format the device supports for the chosen texture format.
  3. Data passed by the caller is copied into the transfer buffer at queue time, so the caller's memory need not outlive the call.
  4. Test suites whose names start with `GPUUploader` and `GPUCreateWithData`: upload, download through the existing `GPUCopyPass` download path, compare bytes; skip when no device can be made.
- depends-on: 6
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # New tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^(GPUUploader|GPUCreateWithData)' --no-tests=error
  expect: exit 0
  # Uploader is documented
  cmd: grep -q 'GPUUploader' README.md && grep -q 'GPUUploader' AGENTS.md && grep -q 'GPUUploader' DEVELOPMENT.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `docs/expansion-project-plan.md`.
    Not in the design reference. Read `AGENTS.md` bullets on `GPUTransferBuffer::Map` (made only by `map(cycle)`, tracked; the wrapper upload overloads refuse a mapped buffer), `GPURenderPass`/`GPUCopyPass`/`GPUComputePass` (a command buffer ends its open pass before another begins and before submit), and `GPUCommandBuffer` (cancels by default if not submitted; `submitAndAcquireFence` returns a `GPUFence`).
    Use the existing wrappers (`GPUTransferBuffer`, `GPUCopyPass` upload overloads that take wrappers, `GPUTexture::generateMipmaps`), not raw SDL calls, so their tracking stays correct.
    Texture formats: `GPUTexture` has statics for texel block size and format size, and `SDL_GetGPUTextureFormatFromPixelFormat`/`SDL_GetPixelFormatFromGPUTextureFormat` are already wrapped; `Surface` converts formats. Respect the row pitch and alignment rules SDL documents for texture transfers (verify in `SDL_gpu.h`).
    GPU test environment as in Milestone 6.

## Milestone 8 — Storage

- slug: storage
- reference-item: 3.2
- objective: wrap `SDL_storage.h` as an owner with an adaptor interface for custom backends.
- scope: `SDL_storage.h`; new header `Storage.h`; `docs/sdl-exclusions.txt`; documentation.
- deliverables:
  1. `Storage`: move-only owner made by `openTitle`, `openUser(org, app)`, `openFile(path)` and `open(StorageInterface)`; `isReady` and a ready-wait with a timeout (polling, since SDL offers no event); read a file into `std::vector<Uint8>` (size query then read) or a caller buffer; write; create directory; enumerate (callback) and glob (vector); remove; rename; copy; path info; space remaining.
  2. `StorageInterface`: an abstract base for custom storage, adapted to `SDL_StorageInterface` in the manner of `IOStreamInterface`, closed and deleted exactly once.
  3. Lifetime per what SDL does at `SDL_Quit` (verify): a session check if quit invalidates storages, otherwise none.
  4. Sdlx checks for arguments SDL checks only with `CHECK_PARAM` or dereferences.
  5. Test suites whose names start with `Storage` (lifetime suite `StorageLifetime...`) using `openFile` on a temp dir and a test `StorageInterface`; no test writes to the real user storage (`openUser`); `openTitle` only reads.
  6. `docs/sdl-exclusions.txt`: `deferred SDL_storage.h` deleted.
- depends-on: nothing
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # Header is no longer deferred
  cmd: ! grep -Eq '^deferred[[:space:]]+SDL_storage\.h' docs/sdl-exclusions.txt
  expect: exit 0
  # Header is wrapped or excluded
  cmd: cmake -DHEADERS=SDL_storage.h -P tools/SdlCoverage.cmake
  expect: exit 0
  # New tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^Storage' --no-tests=error
  expect: exit 0
  # Header is listed and documented
  cmd: grep -q 'Storage\.h' CMakeLists.txt && grep -q 'Storage' README.md && grep -q 'StorageInterface' AGENTS.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `docs/expansion-project-plan.md`.
    Design: design reference §3 item 3.2 ("Move-only owner with `openTitle`, `openUser`, `openFile` and a `StorageInterface` adaptor"). Model the adaptor on `IOStreamInterface` (`include/Sdlx/IOStream.h`): SDL calls `close` once, then Sdlx deletes the object.
    SDL facts to verify in `build/_deps/sdl3-src/src/storage/`: whether `SDL_Quit` closes or invalidates storages (the reference's `SDL_Quit` row lists trays, timers and async I/O, not storage); whether the generic backends need `SDL_Init`; what `SDL_CloseStorage` returns and whether a failed close still frees; `SDL_GlobStorageDirectory` returns memory the caller frees; `SDL_ReadStorageFile` needs the exact size.
    Tests write only under a temp directory they create and remove.

## Milestone 9 — Async I/O

- slug: async-io
- reference-item: 3.3
- objective: wrap `SDL_asyncio.h` so buffers and handles live until SDL is done with them.
- scope: `SDL_asyncio.h`; new header `AsyncIO.h`; `docs/sdl-exclusions.txt`; documentation.
- deliverables:
  1. `AsyncIOQueue`: a copyable Sdlx share; get result (non-blocking) and wait for a result with a timeout; signal.
  2. `AsyncIO`: move-only, opened from a file and bound to one queue; read and write tasks; its destructor requests SDL's asynchronous close on that queue, as the reference specifies.
  3. Buffer ownership: task overloads that take a `std::vector<Uint8>` keep it alive until the task's result is taken from the queue and hand it back in the result; overloads that take a caller buffer document that it must live until then. Per-task userdata goes through a registry key, not a raw pointer to a C++ object SDL might outlive.
  4. `loadFileAsync(path, queue)` whose result owns SDL's buffer as `SdlPtr`.
  5. Results as a C++ value (task type, result, bytes requested and transferred, buffer, user value).
  6. Lifetime: SDL quits async I/O in `SDL_Quit`, so handles and queues use the session check and make no SDL call afterwards; what happens to undelivered results and their buffers at quit is tested and documented.
  7. Test suites whose names start with `AsyncIO` (lifetime suite `AsyncIOLifetime...`) on temp files, every wait with a timeout.
  8. `docs/sdl-exclusions.txt`: `deferred SDL_asyncio.h` deleted.
- depends-on: nothing
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # Header is no longer deferred
  cmd: ! grep -Eq '^deferred[[:space:]]+SDL_asyncio\.h' docs/sdl-exclusions.txt
  expect: exit 0
  # Header is wrapped or excluded
  cmd: cmake -DHEADERS=SDL_asyncio.h -P tools/SdlCoverage.cmake
  expect: exit 0
  # New tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^AsyncIO' --no-tests=error
  expect: exit 0
  # Header is listed and documented
  cmd: grep -q 'AsyncIO\.h' CMakeLists.txt && grep -q 'AsyncIO' README.md && grep -q 'AsyncIOQueue' AGENTS.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `docs/expansion-project-plan.md`.
    Design: design reference §3 item 3.3, §4 row "Async I/O handle → queue", §6 item 6 (the io_uring and Windows IoRing backends were not read), Appendix row on `SDL_Quit` order (async I/O quits after subsystems and before the final properties sweep).
    SDL facts to verify in `build/_deps/sdl3-src/src/io/` (`SDL_asyncio.c` and the generic backend): `SDL_CloseAsyncIO` is itself a task reported on a queue and the handle is invalid afterwards; destroying a queue with pending tasks (`SDL_DestroyAsyncIOQueue` blocks until they finish?); what `SDL_Quit` does to open handles, queues and pending results; that the buffer of a `SDL_LoadFileAsync` result is freed by the caller.
    Use `Shared<T>` (internal `src/Lifetime.h`) for the queue share and the session check as `Timer` and `GPUDevice` do; `AsyncIO.h` stores the share as a forward-declared `std::shared_ptr<detail::SharedBlock<SDL_AsyncIOQueue>>` (read with `detail::sharedGet` in the source), as `GPUDevice.h` does, and includes no internal header. Every cross-thread wait in tests has a timeout.

## Milestone 10 — Sensor

- slug: sensor
- reference-item: 2.7
- objective: wrap `SDL_sensor.h`.
- scope: `SDL_sensor.h`; new header `Sensor.h`; `docs/sdl-exclusions.txt`; documentation.
- deliverables:
  1. `Sensor`: move-only owner, observed and with the session check per the reference, holding the sensor subsystem (`SDL_INIT_SENSOR`, taken before opening); static `open(id)`; `borrow`, `fromID`; name, type, non-portable type, ID, properties; `getData` into a caller array or a `std::vector<float>`.
  2. Statics: enumerate sensors (vector of IDs), query name/type/non-portable type by ID, `update`.
  3. Sdlx checks with SDL's messages where SDL checks only with `CHECK_PARAM` (empty handle, negative count, null data).
  4. Test suites whose names start with `Sensor` (lifetime suite `SensorLifetime...`): subsystem init and holds, enumeration without asserting a count, every failure path on an invalid ID and an empty handle; open and read a sensor only if one exists (skip otherwise).
  5. `docs/sdl-exclusions.txt`: `deferred SDL_sensor.h` deleted.
- depends-on: nothing
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # Header is no longer deferred
  cmd: ! grep -Eq '^deferred[[:space:]]+SDL_sensor\.h' docs/sdl-exclusions.txt
  expect: exit 0
  # Header is wrapped or excluded
  cmd: cmake -DHEADERS=SDL_sensor.h -P tools/SdlCoverage.cmake
  expect: exit 0
  # New tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^Sensor' --no-tests=error
  expect: exit 0
  # Header is listed and documented
  cmd: grep -q 'Sensor\.h' CMakeLists.txt && grep -q 'Sensor' README.md && grep -q 'Sensor' AGENTS.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `docs/expansion-project-plan.md`.
    Design: design reference §3 item 2.7 ("Move-only, observed, session check. Gamepad sensors are exercised in 1.9"). Follow `Joystick` closely (`include/Sdlx/Joystick.h`, `AGENTS.md` bullet on `Joystick`): observation through the object's properties, `SubsystemHold` taken before opening, borrowed handles hold nothing.
    SDL facts to verify in `build/_deps/sdl3-src/src/sensor/`: whether reopening an open sensor reuses it with a reference count; when SDL destroys a sensor's properties (last close, sensor quit); what sensor quit and `SDL_Quit` do to open sensors; which checks use `CHECK_PARAM`.
    Owner decision: headless only. The dummy sensor driver reports no sensors on most hosts; real sensors may exist (laptops), so never assert a count.

## Milestone 11 — Haptic

- slug: haptic
- reference-item: 2.6
- objective: wrap `SDL_haptic.h` with effects that cannot address a reused slot.
- scope: `SDL_haptic.h`; new header `Haptic.h`; `docs/sdl-exclusions.txt`; documentation.
- deliverables:
  1. `Haptic`: move-only owner with the session check, holding the haptic subsystem; opened by ID, from the mouse, or from a `Joystick` (taking its own SDL reference on that joystick, because SDL takes none and the backend borrows the joystick's device); `borrow`, `fromID`; name, ID, features, effect capacity, playing capacity, axes, `isEffectSupported`, gain, autocenter, pause, resume, stop all; rumble init, support check, play, stop.
  2. `HapticEffect`: move-only owner of an effect slot, tracked by its `Haptic` so that it reads as empty once the `Haptic` closes or destroys it (SDL reuses slot numbers at once); create from `SDL_HapticEffect`, update, run (iterations), stop, status.
  3. Statics: enumerate haptics (vector of IDs), name by ID, `isMouseHaptic`, `isJoystickHaptic(Joystick const &)`.
  4. Sdlx checks with SDL's messages where SDL checks only with `CHECK_PARAM`.
  5. Test suites whose names start with `Haptic` (lifetime suite `HapticLifetime...`): subsystem holds, enumeration without asserting a count, failure paths (invalid ID, empty handle, a virtual joystick, which is not haptic), effect tracking tested through whatever path is possible headless; no test runs an effect on a real device.
  6. `docs/sdl-exclusions.txt`: `deferred SDL_haptic.h` deleted.
- depends-on: nothing
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # Header is no longer deferred
  cmd: ! grep -Eq '^deferred[[:space:]]+SDL_haptic\.h' docs/sdl-exclusions.txt
  expect: exit 0
  # Header is wrapped or excluded
  cmd: cmake -DHEADERS=SDL_haptic.h -P tools/SdlCoverage.cmake
  expect: exit 0
  # New tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^Haptic' --no-tests=error
  expect: exit 0
  # Header is listed and documented
  cmd: grep -q 'Haptic\.h' CMakeLists.txt && grep -q 'Haptic' README.md && grep -q 'HapticEffect' AGENTS.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `docs/expansion-project-plan.md`.
    Design: design reference §3 item 2.6, §4 rows "Haptic → joystick it was opened from" and "Haptic → effects", Appendix row (`haptic/SDL_haptic.c:549-574`, `haptic/windows/SDL_dinputhaptic.c:486-487`).
    Read `Joystick` and `Gamepad` (`AGENTS.md` bullets) for the subsystem hold and session-check patterns; `Joystick::open(id)` gives the extra joystick reference.
    SDL facts to verify: whether `SDL_OpenHaptic` on an open device reuses it with a count; what haptic quit and `SDL_Quit` do to open haptics and effects; whether closing a joystick a haptic was opened from invalidates the haptic; which functions crash on a null haptic or check only with `CHECK_PARAM`; `SDL_INIT_HAPTIC` needs no other subsystem.
    Owner decision: headless only. No headless haptic device exists; real controllers may be attached, so never assert counts and never run effects on them.

## Milestone 12 — Camera

- slug: camera
- reference-item: 2.8
- objective: wrap `SDL_camera.h` with a frame guard that returns every acquired frame.
- scope: `SDL_camera.h`; new header `Camera.h`; `docs/sdl-exclusions.txt`; documentation.
- deliverables:
  1. `Camera`: a copyable Sdlx share with the session check, holding the camera subsystem; opened by ID with an optional `SDL_CameraSpec`; ID, format, properties, permission state; statics for drivers, current driver, enumerate cameras (vector of IDs), supported formats by ID (vector), name and position by ID.
  2. `Camera::Frame`: a guard made by `acquireFrame()` that holds a camera share, exposes the frame as a borrowed `Surface` and its timestamp, offers `copy()` returning an owning `Surface`, and calls `SDL_ReleaseCameraFrame` exactly once when it ends (no call when the camera's session is gone).
  3. No observation of camera properties (design reference §6 item 5: the properties ID goes stale after a reopen).
  4. Test suites whose names start with `Camera` (lifetime suite `CameraLifetime...`) using the dummy camera driver: init, enumeration, failure paths, and opening, acquiring and releasing frames if the dummy driver offers a device (skip otherwise); never open a real camera on purpose.
  5. `docs/sdl-exclusions.txt`: `deferred SDL_camera.h` deleted.
- depends-on: nothing
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # Header is no longer deferred
  cmd: ! grep -Eq '^deferred[[:space:]]+SDL_camera\.h' docs/sdl-exclusions.txt
  expect: exit 0
  # Header is wrapped or excluded
  cmd: cmake -DHEADERS=SDL_camera.h -P tools/SdlCoverage.cmake
  expect: exit 0
  # New tests exist and pass
  cmd: ctest --test-dir build -C Release -R '^Camera' --no-tests=error
  expect: exit 0
  # Header is listed and documented
  cmd: grep -q 'Camera\.h' CMakeLists.txt && grep -q 'Camera' README.md && grep -q 'Camera::Frame' AGENTS.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `docs/expansion-project-plan.md`.
    Design: design reference §3 item 2.8, §4 row "Camera → acquired frames", §6 item 5, Appendix rows (`camera/SDL_camera.c:252-277, 1380-1397`; `camera/dummy/`).
    Use `Shared<T>` (internal `src/Lifetime.h`) as `GPUDevice` does: `Camera.h` stores it as a forward-declared `std::shared_ptr<detail::SharedBlock<SDL_Camera>>` and any hold as `std::shared_ptr<detail::SubsystemHoldState>`, includes no internal header, and defines `get()` and the other members that need the kernel in `src/Camera.cpp`. Set `SDL_HINT_CAMERA_DRIVER` to `dummy` before each camera initialization in tests, so no test opens real hardware.
    SDL facts to verify: closing a camera destroys its frame surfaces (so a `Frame` must keep the camera open); camera quit and `SDL_Quit` close every camera without validating pointers; whether the dummy driver reports any device; the permission flow (`SDL_GetCameraPermissionState`, approval and denial events) and what it means headless; whether `SDL_AcquireCameraFrame` returns null without an error when no frame is ready.
    The frame `Surface` belongs to SDL: never destroy it or add a reference to it; expose it with `Surface::borrow` and make it read as empty once the frame is released.
    Owner decision: headless only.

## Milestone 13 — Application

- slug: application
- reference-item: 3.8 (the app-callback adaptor only; `SDL_system.h` stays deferred)
- objective: give Sdlx programs a base class driven by SDL's main callbacks, the non-blocking alternative to `eventLoop` that Emscripten, iOS and Android need, with wrapper lifetimes ending correctly before SDL's own `SDL_Quit`.
- scope: `SDL_main.h`; new header `Application.h` (+ `src/Application.cpp`) and a separate public header for the `SDL_MAIN_USE_CALLBACKS` entry point; `test/CMakeLists.txt` for a test program that has its own `main`; `docs/sdl-exclusions.txt`; documentation.
- deliverables:
  1. `Application`: an abstract base class with virtual `init(args)` (command-line arguments as `std::vector<std::string>`), `iterate()`, `event(Event const &)` and `quit(result)`; the first three return an Sdlx result type that maps to `SDL_AppResult` (continue, success, failure); not copyable or movable.
  2. Entry from the program's own `main`: a static, templated `run<T>(argc, argv)` (or equivalent) that calls `SDL_EnterAppMainCallbacks` with `noexcept` trampolines, constructs `T` inside SDL's init callback, passes it as `appstate`, and returns the exit code. The template only supplies a factory for `T` to a non-template function defined in `src/Application.cpp`, which holds the trampolines and every use of the kernel (a public template cannot include `src/Lifetime.h`).
  3. Entry where SDL must own `main` (iOS, Emscripten and others): a macro in its own public header (for example `SDLX_APPLICATION_MAIN(T)`) used in exactly one translation unit; it defines `SDL_MAIN_USE_CALLBACKS`, includes `<SDL3/SDL_main.h>` and defines `SDL_AppInit`, `SDL_AppIterate`, `SDL_AppEvent` and `SDL_AppQuit` by forwarding to functions declared in `Application.h` and defined in `src/Application.cpp` (the same trampolines); the macro expands to nothing that needs an internal header.
  4. Shutdown order in the quit callback, before SDL's `SDL_Quit`: call the app's `quit`, destroy the app object (so its wrappers make their destroy calls while the session is current), then run `detail::runPendingPreDestroySteps()`, as `Session`'s destructor does. `Session` also calls `detail::runDeferredReleases()` after `SDL_Quit`; the `run<T>` route does the same after `SDL_EnterAppMainCallbacks` returns, and the macro route, which gets no control after SDL's `SDL_Quit`, documents that the deferred references are released by the next session's first `currentSession()` call or at process exit (verify, and test it on the `run<T>` route). An early exit (init returning failure) still reaches `quit` and the destruction exactly once.
  5. Rules documented with `@warning`: an `Application` replaces `Session` (an app that also holds a `Session` would call `SDL_Quit` twice); events reach `event` on the main thread, and SDL dispatches the mobile lifecycle events (terminating, low memory, background, foreground) from inside its event watch at once; SDL initializes the events subsystem itself after `init` (outside Sdlx's `SubsystemHold`), which `SDL_Quit` clears; the iteration rate is the hint `SDL_HINT_MAIN_CALLBACK_RATE` (expose a setter, using Milestone 1's `Hints`).
  6. Test suites whose names start with `Application` (lifetime suite `ApplicationLifetime...`) using the `run<T>` route with the dummy video driver: call order; the app ends after N iterations with success or failure and the exit code matches; `init` failure skips `iterate` and still calls `quit`; a pushed user event reaches `event`; a `Window` member is destroyed while the session is current (before `SDL_Quit`); a second `run` in the same process works (a new session).
  7. A test program for the macro route, whose `main` comes from SDL (so not linked with `gtest_main`), that runs a few iterations headless and exits 0, registered with `add_test` under a name starting with `ApplicationMain`.
  8. `docs/sdl-exclusions.txt`: `deferred SDL_main.h` deleted; every `SDL_main.h` function not called (for example `SDL_RunApp`, `SDL_RegisterApp`, `SDL_UnregisterApp`) wrapped or excluded with a reason; `SDL_GDKSuspendComplete` stays deferred through the existing `SDL_GDK*` entry.
- depends-on: 1
- definition-of-done:
  ```dod
  # Windows build and all tests
  cmd: bash tools/build-and-test.sh
  expect: exit 0
  # Linux build and all tests in WSL
  cmd: bash tools/check-linux.sh
  expect: exit 0
  # SDL_main.h is no longer deferred
  cmd: ! grep -Eq '^deferred[[:space:]]+SDL_main\.h' docs/sdl-exclusions.txt
  expect: exit 0
  # SDL_main.h is wrapped, excluded or deferred function by function
  cmd: cmake -DHEADERS=SDL_main.h -P tools/SdlCoverage.cmake
  expect: exit 0
  # New tests and the macro-route program exist and pass
  cmd: ctest --test-dir build -C Release -R '^Application' --no-tests=error && ctest --test-dir build -C Release -R '^ApplicationMain' --no-tests=error
  expect: exit 0
  # Header is listed and documented
  cmd: grep -q 'Application\.h' CMakeLists.txt && grep -q 'Application' README.md && grep -q 'Application' AGENTS.md && grep -q 'Application' DEVELOPMENT.md
  expect: exit 0
  ```
- planner-context: |
    Apply `## Planner standard context` of `docs/expansion-project-plan.md`.
    Design: design reference §3 item 3.8 ("an optional App base class for SDL's main callbacks. SDL calls `SDL_Quit` after the app's quit callback, so the session check matters there"); the owner names the class `Application`.
    SDL facts read in `build/_deps/sdl3-src/src/main/SDL_main_callbacks.c` (SDL 3.4.20; re-verify): `SDL_InitMainCallbacks` calls the init callback, then, if it returned continue, calls `SDL_InitSubSystem(SDL_INIT_EVENTS)` itself and adds an event watch; `SDL_IterateMainCallbacks` pumps events, dispatches queued events to the event callback (16 at a time with `SDL_PeepEvents`) and then calls the iterate callback; terminating, low-memory and the four background/foreground events are dispatched from inside the event watch at once; once a result other than continue is set, no more events reach the app; `SDL_QuitMainCallbacks` removes the watch, calls the quit callback, then calls `SDL_Quit`. The generic desktop loop is `src/main/generic/SDL_sysmain_callbacks.c` (rate hint `SDL_HINT_MAIN_CALLBACK_RATE`); read it and the Windows and Emscripten variants to learn whether `SDL_EnterAppMainCallbacks` returns before the app ends on some platforms (Emscripten), and document it.
    Sdlx facts: `Session` (`include/Sdlx/Session.h`, `src/Session.cpp`; it was named `Library` before `8cbc71b`) runs `detail::runPendingPreDestroySteps()`, then `SDL_Quit`, then `detail::runDeferredReleases()`; these kernel functions are in the internal `src/Lifetime.h`, so only `src/Application.cpp` may call them, never `Application.h` or the macro header; every wrapper is safe after `SDL_Quit` through the session check (some leak, such as `GPUDevice`), so destroying the app object before SDL's `SDL_Quit` is what lets its wrappers free their objects. `Event` has an `explicit Event(SDL_Event const &)` constructor. `eventLoop` (`Sdlx.h`) stays as it is.
    Verify what a second `SDL_Quit` does (an app that wrongly holds a `Session`) and record it in the `@warning`.
    Header-set verification: CI compiles every public header on its own (`Sdlx_verify_interface_header_sets`). Including `<SDL3/SDL_main.h>` with `SDL_MAIN_USE_CALLBACKS` defined pulls in `SDL_main_impl.h`, which defines `main` (and `WinMain` on Windows). Design the macro header so that compiling it alone defines nothing that breaks the verification build, and check it on Windows and Linux; if that is impossible, return `needs-human` rather than taking the header out of the header set. The verification compiles with only `include/` on the include path, so neither header may include an internal header.
    Tests: every test executable links `gtest_main`, which defines `main`; the macro-route program needs its own target in `test/CMakeLists.txt` without it, registered with `add_test`. Set `SDL_HINT_VIDEO_DRIVER` to `dummy` and keep the apps headless (no shown windows). Bound every run with an iteration count so no test can loop forever.
