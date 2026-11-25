# implementation-m2 — Brief

## Goal
Milestone 2 (Lifetime kernel, design reference item 0.1) of the Sdlx implementation project: build and prove the kernel every later wrapper's lifetime enforcement rests on — session number, object state block, subsystem hold, Sdlx-share block — in `include/Sdlx/Lifetime.h` + `src/Lifetime.cpp` (namespace `Sdlx::detail`), with `test/LifetimeTest.cpp` asserting both the kernel's behavior and the SDL 3.4.20 behavior it relies on (a tripwire for future SDL versions), and record whether SDL's `dummy` video driver accepts a parent window at creation.

## Context

### Repository
- product: Sdlx, a C++17 static library wrapping SDL3 (namespace `Sdlx`). Primary checkout: `C:/Users/John/Projects/Sdlx` (Git Bash `/c/Users/John/Projects/Sdlx`; WSL `/mnt/c/Users/John/Projects/Sdlx`).
- working branch: `milestone/2-lifetime-kernel`, starting commit `d9b8c14b28a12c16d51039cb79bb7e6d1aa693f4`. Integration branch `develop`; remote default `master`. Nothing is pushed.
- layout: `include/Sdlx/*.h` public headers (24 at start); `src/*.cpp` (24); `test/*.cpp` (24; each becomes executable `Sdlx_<filename>`); `test/GPUTestShaders.h`; `cmake/SdlxConfig.cmake.in`; `tools/` (`build-and-test.sh`, `check-linux.sh`, `SdlCoverage.cmake`); `docs/` (design reference, `sdl-exclusions.txt`); `implementation-artifacts/` (pipeline artifacts); `CMakeLists.txt`; `CMakePresets.json`; `CLAUDE.md`; `DEVELOPMENT.md`; `README.md`.
- at the start: `include/Sdlx/Lifetime.h`, `src/Lifetime.cpp`, `test/LifetimeTest.cpp` do not exist. `ctest --test-dir build -C Release -N` reports `Total Tests: 508`; none match `^Lifetime`.
- existing classes (NOT changed by this milestone): `Surface`, `Palette`, `Texture`, `Window`, `Renderer`, `Cursor`, `GLContext`, `GPUDevice`, `GPUFence`, `GPURenderState`, GPU resources, GPU passes, `GPUCommandBuffer`, `Event`, helpers in `Sdlx.h`, `Sprite.h`.

### CMake facts
- `CMakeLists.txt` lists every public header in `set(PUBLIC_HEADERS ...)` (lines ~143-167 at the starting commit, one `    include/Sdlx/X.h` per line, roughly alphabetical) and every source in `set(SOURCES ...)` (lines ~170-195, one `    src/X.cpp` per line). A new header must be added to `PUBLIC_HEADERS` (it is the installed header file set and the set `Sdlx_verify_interface_header_sets` compiles alone); a new source to `SOURCES`. Line numbers shift with edits: locate the lists by their `set(` lines.
- `test/CMakeLists.txt` collects `test/*.cpp` with `file(GLOB SOURCES "*.cpp")` WITHOUT `CONFIGURE_DEPENDS`: a new test file is seen only when CMake re-runs. A fresh build tree sees it; an already-configured tree (primary `build/`, the WSL tree) needs a re-run, which `touch test/CMakeLists.txt` triggers at the next build.
- tests are registered with `gtest_discover_tests`: each GoogleTest test is a separate CTest test named `<Suite>.<Test>`, run in its own process. Discovery runs the test executable (`--gtest_list_tests`) right after it is built, so the test file must make NO SDL call during static initialization (namespace-scope initializers, static constructors).
- test executables link `Sdlx::Sdlx`, `GTest::gtest`, `GTest::gtest_main` (no `main` in test files); C++17, no extensions; `COMPILE_WARNING_AS_ERROR` follows `Sdlx_WARNINGS_AS_ERRORS`.
- SDL3 is built static (`SDL_STATIC=ON`, `BUILD_SHARED_LIBS=OFF`); no DLLs.
- warnings: MSVC `/W4` (library), GCC `-Wall -Wextra -Wpedantic`; the gate trees build with warnings as errors (library and tests). Frequent GCC-only failures: unused parameters (omit the parameter name), signed/unsigned comparison (including `EXPECT_EQ(unsignedValue, 0)` — write `0u`), missing field initializers, extra `;` after a function body or namespace (`-Wpedantic`), unused variables in release builds.
- every public header must compile on its own (`Sdlx_verify_interface_header_sets`): `Lifetime.h` includes everything it uses (`<SDL3/SDL.h>`, `<atomic>`, `<cstdint>`, `<functional>`, `<memory>`, ...).

### Commands (Git Bash, from a checkout or worktree root)
- full gate, primary checkout: `MSBUILDDISABLENODEREUSE=1 bash tools/build-and-test.sh` — configures `build/` with preset `ci` if its cache lacks the CI settings (it has them), builds Release, builds `Sdlx_verify_interface_header_sets`, runs every test with `ctest --output-on-failure --no-tests=error`. Exit 0 only if all pass.
- Linux gate: `bash tools/check-linux.sh` — builds and tests the checkout containing the script inside WSL distro `Ubuntu` (preset `ci-linux`, headless, g++ 11.4, build tree `~/sdlx-wsl/build/<checkout name>-<hash>`, dependency cache `~/sdlx-wsl/deps`, no network once cached). Exit 0 only if build, header verification and tests pass.
- worker build tree (a worktree has no build tree): full form `MSBUILDDISABLENODEREUSE=1 bash tools/build-and-test.sh C:/Users/John/sb/m2-<step id>` (reuses the primary checkout's `build/_deps` sources, no network; builds SDL3 from source — minutes — plus all 25 test executables, then runs every test). Targeted form, cheaper in time and memory, run from the worktree root:
  ```sh
  B=C:/Users/John/sb/m2-<step id>
  D=C:/Users/John/Projects/Sdlx/build/_deps
  cmake --preset ci -B "$B" -DFETCHCONTENT_SOURCE_DIR_SDL3=$D/sdl3-src -DFETCHCONTENT_SOURCE_DIR_SDL3_IMAGE=$D/sdl3_image-src -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=$D/googletest-src
  MSBUILDDISABLENODEREUSE=1 cmake --build "$B" --config Release --parallel 8 --target Sdlx_LifetimeTest
  MSBUILDDISABLENODEREUSE=1 cmake --build "$B" --config Release --parallel 8 --target Sdlx_verify_interface_header_sets
  ctest --test-dir "$B" -C Release -R '^Lifetime' --output-on-failure --no-tests=error
  "$B/test/Release/Sdlx_LifetimeTest.exe" --gtest_brief=1
  ```
  An existing tree is reused by re-running only the build/test lines. `cmake --preset` must run with the worktree root as current directory.
- one test: `ctest --test-dir <tree> -C Release -R '^Suite\.Name$'`, or `<tree>/test/Release/Sdlx_LifetimeTest.exe --gtest_filter=Suite.Name`.
- whole executable as ONE process (all tests share one process, so SDL is quit and re-initialized between tests): `<tree>/test/Release/Sdlx_LifetimeTest.exe --gtest_brief=1`.
- clang-format (Microsoft style, 120 columns, `.clang-format`) is not on PATH; optional for C++ files only: `"/c/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/x64/bin/clang-format.exe" -i <file>`. Never run it on Markdown.
- Doxygen 1.18.0 is on PATH but is not a gate in this milestone.

### Host environment
- Windows 11, Git Bash; 16 cores, 15.7 GB RAM (often ~5 GB free); WSL2 `Ubuntu` 22.04 with ~7 GB. `core.autocrlf=true`; `.gitattributes` forces LF only for `*.sh`.
- memory hazard (observed in milestone 1): a full rebuild plus the WSL build at the same time exhausted memory and the harness killed the run. Never run two compile-heavy processes at once (two worker builds, a worker build and a gate, Windows and WSL builds overlapping). `MSBUILDDISABLENODEREUSE=1` makes MSBuild worker nodes exit after each build instead of lingering.
- worker worktrees: `C:/Users/John/Projects/worktrees/implementation-m2-<step id>`; worker build trees: `C:/Users/John/sb/m2-<step id>` (short path, outside the worktree; a long path breaks the SDL3_image clone). Never write under the primary checkout's `build/` from a worker.

### Conventions (from CLAUDE.md, restated: workers do not see it)
- files: class `X` lives in `include/Sdlx/X.h`, `src/X.cpp`, `test/XTest.cpp`. Sources include headers by bare name (`#include "Lifetime.h"`, private include path `include/Sdlx`); tests and consumers use `#include <Sdlx/Lifetime.h>`.
- layout: `#pragma once`; Microsoft brace style (braces on their own lines), 4-space indent, access specifiers indented 2 (`  public:`), 120 columns. Copy the look of `include/Sdlx/Palette.h` and `src/Palette.cpp`.
- naming: types PascalCase; functions and member functions camelCase; member variables camelCase with `_` suffix (`alive_`), never `m_`; file-scope variables `g_` prefix (`g_session`); function- and class-scope statics `s_` prefix; `constexpr` constants, macros and enum values UPPER_SNAKE_CASE (`STATE_PROPERTY`).
- Doxygen: every declaration in a public header gets a `//!` comment; every parameter gets `@param` (existing style: `//! @param<TAB>name<TAB>description`); Doxygen must produce zero warnings (CI checks at project end), so document every member of every documented class.
- errors: no exceptions cross the API. A failed creation leaves an empty object; functions return SDL's `bool` or a sentinel (`nullptr`, `0`) and the reason is in `SDL_GetError()`. Kernel functions are `noexcept`; allocation failure is reported (`SDL_OutOfMemory()` + sentinel), never thrown.
- SDL3 only; never `SDL_QUIT`, `SDL_FreeSurface` or other SDL 1.2/2 names.

### Headless test rules
- no real windows, no UI. Video tests set `SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy")` before `SDL_InitSubSystem(SDL_INIT_VIDEO)` and `GTEST_SKIP()` with `SDL_GetError()` if init fails (pattern: `WindowWithVideoTest` fixture in `test/WindowTest.cpp`). `SDL_INIT_EVENTS` needs no driver. A renderer without video: `SDL_CreateSoftwareRenderer(surface)` on `SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32)`. A window renderer under dummy: `SDL_CreateRenderer(window, "software")` (name the driver; do not rely on the default list). Windows are created `SDL_WINDOW_HIDDEN`.
- verified: the dummy video driver initializes and creates windows on both Windows and the WSL `ci-linux` build (`WindowWithVideoTest.CreatesAWindow` passes in both).
- every test leaves SDL fully quit: it ends with `SDL_Quit()` (in a fixture `TearDown` where `ASSERT_*`/`GTEST_SKIP` can exit early), so the executable also passes as one process. `SDL_Quit` also resets hints.
- no GoogleTest assertion inside an SDL callback: callbacks record into test-scope variables (counters, `std::vector` of event names, `std::thread::id`), the test asserts afterwards. A test's own property-cleanup callbacks may call SDL, except during `SDL_Quit` (see SDL facts: creating properties there never returns).
- destroy-observing technique (no kernel needed): `SDL_SetPointerPropertyWithCleanup(props, "test.name", &marker, cleanup, &record)`; the cleanup running proves SDL destroyed those properties. Object properties: `SDL_GetWindowProperties`, `SDL_GetRendererProperties`, `SDL_GetTextureProperties` (each creates the object's properties on first call).
- GoogleTest suite names: kernel tests in suites starting `LifetimeSession`, `LifetimeObjectState`, `LifetimeSubsystemHold`, `LifetimeShare`; SDL behavior tests in suites starting `LifetimeSdlBehavior` (e.g. `LifetimeSdlBehaviorProperties`, `LifetimeSdlBehaviorQuit`, `LifetimeSdlBehaviorSubsystem`, `LifetimeSdlBehaviorRender`, `LifetimeSdlBehaviorWindow`). No other suite in the file may start with one of these five prefixes by accident; `TEST` and `TEST_F` cannot share a suite name.

### SDL facts (read in SDL `release-3.4.20` at `C:/Users/John/Projects/Sdlx/build/_deps/sdl3-src/src/`; line numbers are of that pinned source and must be re-verified there, not trusted)
Properties (`SDL_properties.c`):
- P1 `SDL_SetPointerPropertyWithCleanup` (line 355) calls `cleanup(userdata, value)` synchronously when it FAILS for any reason (props 0, unknown/destroyed props ID, empty name, out of memory) and returns `false`. With `value == nullptr` it calls `cleanup(userdata, nullptr)` and clears the property instead.
- P2 setting a property that already exists REPLACES it and runs the OLD value's cleanup (`SDL_PrivateSetProperty`, line 319: remove, then insert; removal runs the hash table's destroy callback). `SDL_ClearProperty` also runs the cleanup. So a second unguarded set of the kernel's property would fire the first block's cleanup.
- P3 `SDL_DestroyProperties` (line 812) runs every pointer property's cleanup, on the calling thread, without holding the properties' lock, while the ID is still registered; then unregisters the ID.
- P4 `SDL_LockProperties` (line 286) locks the properties' `SDL_Mutex`, which is recursive: `SDL_GetPointerProperty`/`SDL_SetPointerPropertyWithCleanup` on the same thread while locked do not deadlock; another thread's get/set of the same properties blocks until `SDL_UnlockProperties`. It fails (returns `false`, error set) for ID 0 or an unknown ID.
- P5 properties IDs come from a process-wide counter that only increases (`SDL_last_properties_id`, lines 182-188) and is never reset, not even by `SDL_Quit`: a destroyed ID is never handed out again (short of 2^32 creations), so SDL rejects stale IDs.
- P6 properties are initialized lazily by the first `SDL_CreateProperties`/`SDL_GetGlobalProperties`, with or without `SDL_Init`. `SDL_GetGlobalProperties` (line 142) creates the global properties on first use and returns the same ID until `SDL_Quit`; after `SDL_Quit` it creates new ones with a new ID.
- P7 `SDL_QuitProperties` (line 111), called only from `SDL_Quit`, destroys the global properties FIRST (running their cleanups), then frees every remaining properties object (running their cleanups). It runs only if properties were initialized.
- P8 during that final sweep, anything that creates properties (`SDL_CreateProperties`, `SDL_GetGlobalProperties`, and indirectly `SDL_Log`, `SDL_SetHint`) spins forever in `SDL_ShouldInit` (`thread/SDL_thread.c` line 556). NOT testable (it hangs); it is why kernel cleanup callbacks make no SDL call.
Quit and subsystems (`SDL.c`):
- Q1 `SDL_Quit` (lines 705-746) in order: `SDL_QuitSubSystem(~0U)` with `SDL_bInMainQuit` set (every subsystem is shut down whatever its count), trays, timers, async I/O, object invalidation, `SDL_zeroa(SDL_SubsystemRefCount)` (all counts zeroed), log, hints (all hints reset), `SDL_QuitProperties` (P7), main thread. So objects destroyed by subsystem quit (windows, renderers) run their property cleanups BEFORE the global properties' cleanup.
- Q2 the subsystem count is `static Uint8 SDL_SubsystemRefCount[32]` (line 198), non-atomic, one per flag. `SDL_InitSubSystem(flag)` increments it (initializing the subsystem at 0 → 1); `SDL_QuitSubSystem(flag)` shuts the subsystem down when the count is 1 and decrements; at 0 it does nothing. `SDL_WasInit(flag)` is nonzero iff the count is > 0. Wrap at 255 is NOT tested (it asserts on a debug SDL and corrupts state).
- Q3 implied subsystems: `SDL_INIT_VIDEO`, `SDL_INIT_AUDIO`, `SDL_INIT_JOYSTICK`, `SDL_INIT_SENSOR`, `SDL_INIT_CAMERA` each also count `SDL_INIT_EVENTS` (and `SDL_INIT_GAMEPAD` counts `SDL_INIT_JOYSTICK`); their quit releases that count. A failed `SDL_InitSubSystem` undoes whatever that call initialized (`quit_and_error`, ~line 573), e.g. `SDL_InitSubSystem(SDL_INIT_VIDEO)` with `SDL_HINT_VIDEO_DRIVER` = `"nonexistent"` returns `false` and leaves `SDL_WasInit(0) == 0`.
- Q4 the eight subsystem flags (`SDL_init.h` lines 80-87): `SDL_INIT_AUDIO 0x10`, `SDL_INIT_VIDEO 0x20`, `SDL_INIT_JOYSTICK 0x200`, `SDL_INIT_HAPTIC 0x1000`, `SDL_INIT_GAMEPAD 0x2000`, `SDL_INIT_EVENTS 0x4000`, `SDL_INIT_SENSOR 0x8000`, `SDL_INIT_CAMERA 0x10000`. Video must be initialized on the main thread.
Render and video:
- R1 `SDL_DestroyTexture` (`render/SDL_render.c` line 5605) decrements `texture->refcount` and destroys only at 0; destruction (`SDL_DestroyTextureInternal`, line 5549) destroys the texture's properties first.
- R2 destroying a renderer (`SDL_DestroyRendererWithoutFreeing`, line 5639) destroys ALL its textures whatever their refcounts (texture properties cleanups run), then the renderer's properties. `SDL_DestroyRenderer` (line 5704) then frees the `SDL_Renderer`.
- W1 `SDL_DestroyWindow` (`video/SDL_video.c` line 4518): destroys child windows first (each child's properties cleanup runs before the parent's), then half-destroys the window's renderer (`SDL_DestroyRendererWithoutFreeing`: textures and renderer properties destroyed; the `SDL_Renderer` stays allocated, every call on it except `SDL_DestroyRenderer` fails with "Renderer's window has been destroyed, can't use further"), then destroys the window's properties, and only afterwards calls the driver's `DestroyWindow` and unlinks the window (inside the window's properties cleanup, `SDL_GetWindowFromID(id)` still returns the window). After `SDL_DestroyWindow`, `SDL_DestroyRenderer(renderer)` frees the leftover renderer.
- W2 video quit (`SDL.c` ~lines 653-663) runs only when the video count reaches its last holder: `SDL_QuitRender` (`render/SDL_render.c` line 158: destroys EVERY renderer, software-on-surface renderers included), then `SDL_VideoQuit` (destroys every window). So renderer properties cleanups run before window properties cleanups.
- W3 open point (`video/SDL_video.c` `SDL_CreateWindowWithProperties` line 2390): the parent pointer from `SDL_PROP_WINDOW_CREATE_PARENT_POINTER` is linked (`SDL_UpdateWindowHierarchy`, ~line 2581) with no driver check unless the window is modal/tooltip/popup; the dummy driver (`video/dummy/SDL_nullvideo.c`) has no `CreateSDLWindow` and no `SetWindowParent` hook. Prediction: under dummy, creating a plain hidden window with a parent succeeds, `SDL_GetWindowParent(child) == parent`, and destroying the parent destroys the child; `SDL_SetWindowParent` fails (`SDL_Unsupported`, line 3841). The project docs currently say the dummy driver "doesn't support icons, parents, popups or system cursors" (`CLAUDE.md` Tests bullet; `DEVELOPMENT.md` § Testing). Whatever the test observes is the answer.
Design-reference appendix rows NOT tested in this milestone (they belong to the class milestones that rely on them): GPU backends and window properties, `SDL_DestroyGPUDevice`, Vulkan loader, joystick/gamepad open lists, audio quit, haptic, camera, `SDL_RemoveTimer`, surface format cache, dummy audio/camera/joystick/clipboard drivers.

### Lifetime model (design reference §2.3; the kernel implements the mechanisms marked *)
- principle: mirror SDL's ownership tree. Where SDL destroys dependents with a parent, dependents read as empty afterwards (`get()` returns `nullptr`, `operator bool` false, destructor does nothing). Where a dependent only needs its parent alive and nobody can observe the parent's destruction, the dependent keeps the parent alive. Where SDL counts references, use SDL's count.
- mechanisms: SDL share; *Sdlx share (copyable handle over an Sdlx-counted block that destroys the object when the last holder goes); *Observe (a flag in the object's state block, cleared by a property-cleanup callback when SDL destroys the object by any path); *Session check (a recorded session number; a different number means empty and no destroy call); *Subsystem hold (the wrapper shares Sdlx's single hold on a subsystem, so only `SDL_Quit` takes it down); Guard; *Attached state (callables/bookkeeping live in the object's state block, not in the wrapper, so moving or releasing the wrapper doesn't strand them); *Pre-destroy step (run by the wrapper before SDL's destroy call, only when destruction goes through Sdlx).
- kernel rules: (1) one state block per SDL object, reached through one pointer property with a cleanup callback; get-or-create runs inside `SDL_LockProperties` (P2). (2) If the property cannot be installed, creation fails like any other failure and leaves an empty wrapper. (3) A cleanup callback does atomic writes and plain C++ only: no SDL call (P8), never writes to the properties being destroyed, never drops the last share of another object. (4) Observation is installed only where something other than the owner can destroy the object. (5) Exactly one `SDL_InitSubSystem` call per subsystem flag (Q2); the matching quit is skipped if the session changed. (6) A software renderer takes no video hold. (7) Kernel statics are never destroyed (wrappers with static storage duration can still use them at exit). (8) Every member function reaches SDL through `get()`; SDL calls that crash on `nullptr` get a guard. Rules 4, 6, 8 bind later wrapper milestones, not this kernel.

### Required kernel contract (`include/Sdlx/Lifetime.h`, all inside `namespace Sdlx::detail` written exactly so, C++17 nested-namespace form, at the start of a line; non-template definitions in `src/Lifetime.cpp`)
Names below are fixed (later milestones and the gates use them). Private helpers and extra members are allowed.
- constants: `inline constexpr char SESSION_PROPERTY[] = "Sdlx.lifetime.session";` (the session tracker's pointer property on `SDL_GetGlobalProperties()`); `inline constexpr char STATE_PROPERTY[] = "Sdlx.lifetime.state";` (the state block's pointer property on an object's properties).
- session number:
  - `std::uint64_t currentSession() noexcept;` — calls `runDeferredReleases()`, then makes sure the session tracker is installed for this session: under `SDL_LockProperties(SDL_GetGlobalProperties())`, if `SDL_GetPointerProperty(global, SESSION_PROPERTY, nullptr)` is null, sets it with `SDL_SetPointerPropertyWithCleanup` (non-null value, e.g. the address of a kernel static), then unlocks. Returns the current session number (nonzero), or 0 with `SDL_GetError()` set if the global properties or the tracker cannot be obtained/installed. Installs at most once per session, also under concurrent first calls from several threads. Works whether or not `SDL_Init` was called (P6).
  - `bool isCurrentSession(std::uint64_t session) noexcept;` — `session != 0 && session == <current number>`; makes no SDL call, installs nothing (an atomic load).
  - the number is a never-destroyed `std::atomic<std::uint64_t>` starting at 1; the tracker's cleanup callback increments it (atomic write only). It therefore changes exactly when `SDL_Quit` destroys the global properties (P7), by any path, and never otherwise in normal use. Whether a failed install advances it is unspecified (SDL runs the cleanup on failure, P1); no number of the current session has been handed out then.
- deferred releases:
  - `void runDeferredReleases() noexcept;` — releases every reference kernel cleanup callbacks handed over since the last run, outside any kernel lock (swap the list out under its lock, then release), safe to re-enter from a destructor it triggers. Called at the start of `currentSession()` and `getObjectState()`; callable directly (tests use it).
  - the list is a never-destroyed static (e.g. `static auto &s_list = *new ...;` or a lock-free stack of atomics). Its lock (if any) is never held while calling SDL or running a destructor.
- object state block:
  - `class ObjectState` — not copyable, not movable; made only by `getObjectState`; owned through `std::shared_ptr<ObjectState>` by the property (one reference) and by every caller holding one.
  - `std::shared_ptr<ObjectState> getObjectState(SDL_PropertiesID props) noexcept;` — calls `runDeferredReleases()` and `currentSession()` (0 → return `nullptr`) BEFORE taking any lock; then `SDL_LockProperties(props)` (failure → `nullptr`, SDL's error kept); reads `STATE_PROPERTY`; if present, returns that block; if absent, creates a block (alive, session = the number just read) and installs a heap holder of one `std::shared_ptr<ObjectState>` with `SDL_SetPointerPropertyWithCleanup(props, STATE_PROPERTY, holder, <state cleanup>, ...)`; on failure returns `nullptr` (SDL has already run the cleanup on the holder, P1, so the holder must not be touched again); `SDL_UnlockProperties(props)`. All callers for one SDL object get the same block (pointer-equal), also concurrently and after every caller dropped its reference (the property keeps one).
  - state cleanup callback (rule 3): `alive_` store false; hand the holder (the property's reference) to the deferred-release list. It never deletes the block, an attached value or a step itself, makes no SDL call, takes no lock the kernel holds while calling SDL.
  - `bool alive() const noexcept;` — `alive_ && isCurrentSession(session_)`: false once SDL destroyed the object's properties by any path, and false after `SDL_Quit`.
  - `std::uint64_t session() const noexcept;` — the session the block was created in.
  - attached state, keyed by an address (`void const *`, e.g. of a wrapper's static tag), guarded by the block's own `std::mutex`: `std::shared_ptr<void> attach(void const *key, std::shared_ptr<void> value);` (stores, returns the value it replaced or `nullptr`); `std::shared_ptr<void> attached(void const *key) const;` (`nullptr` if none); `std::shared_ptr<void> detach(void const *key);` (removes and returns it). Replaced/removed values are returned so they are destroyed outside the block's lock.
  - pre-destroy steps: `std::uint64_t addPreDestroyStep(std::function<void()> step);` (returns a nonzero ID, unique within the block; 0 on failure or empty `step`); `bool removePreDestroyStep(std::uint64_t id);` (removes without running; `false` if no such step); `void runPreDestroySteps();` (takes all steps out under the lock, then, only if `alive()`, runs each once, most recently added first, outside the lock; afterwards the block has no steps; a dead block's steps are discarded unrun).
- subsystem hold:
  - `class SubsystemHold` — copyable, movable, `noexcept` copy/move/swap; default-constructed = empty.
  - `explicit SubsystemHold(SDL_InitFlags flags) noexcept;` — `flags == 0` → empty, no SDL call, no error. A bit outside the eight flags of Q4 → empty, `SDL_InvalidParamError("flags")`. Otherwise obtains `currentSession()` (0 → empty) and, for each flag bit, shares the kernel's per-flag block of the current session, creating it (one `SDL_InitSubSystem(flag)`) only if no live block of the current session exists for that flag. If any flag fails, the hold is empty and every per-flag share this call took is let go (so flags this call initialized are quit); the reason stays in `SDL_GetError()`.
  - per-flag block: records the session; its destructor calls `SDL_QuitSubSystem(flag)` only if `isCurrentSession(session)`. A block of an older session is never shared by a new hold (a new hold after `SDL_Quit` makes a fresh `SDL_InitSubSystem`). The kernel's table of per-flag blocks is a never-destroyed static holding non-owning references (e.g. `std::weak_ptr`).
  - every `SDL_InitSubSystem`/`SDL_QuitSubSystem` the kernel makes is made while holding one kernel mutex (SDL's count is non-atomic, Q2); never call `currentSession()`/`getObjectState()` while holding that mutex.
  - members: `SDL_InitFlags flags() const noexcept;` (flags held; 0 if empty or stale); `explicit operator bool() const noexcept;` (true iff it holds something in the current session); `void reset() noexcept;`; `void swap(SubsystemHold &other) noexcept;`.
- Sdlx-share block:
  - `template <typename T> class Shared` (header-only) — copyable, movable, `noexcept` copy/move/swap; default = empty.
  - `using Destroy = void(SDLCALL *)(T *);`
  - `Shared(T *object, Destroy destroy) noexcept;` — `object == nullptr` → empty, `destroy` not called. Otherwise records `currentSession()` and owns `object`; if that returns 0 or the block cannot be allocated, calls `destroy(object)` and is empty (as `std::shared_ptr` does).
  - when the last copy lets go: calls `destroy(object)` exactly once, unless the object was released or the recorded session is no longer current (then no call).
  - `T *get() const noexcept;` — the object; `nullptr` if empty or the session changed. `explicit operator bool() const noexcept;` — `get() != nullptr`.
  - `T *release() noexcept;` — disowns the object for EVERY copy (no copy will destroy it), empties this handle, returns the object; other copies keep returning it from `get()`. Returns `nullptr` (and only empties this handle) if empty or the session changed.
  - `void reset() noexcept;` (lets go of this copy); `void swap(Shared &other) noexcept;`; `long useCount() const noexcept;` (copies sharing the block; 0 if empty).
- thread safety: every operation above is safe to call from several threads; "check alive, then use" is not atomic (documented residual rule, `@warning` in Doxygen only for that).

### Required tests (`test/LifetimeTest.cpp`; minimum content; more is welcome)
SDL behavior (`LifetimeSdlBehavior*` suites; pure SDL, no kernel; each assertion is a tripwire, so it asserts the SDL fact as stated above):
- properties: cleanup runs exactly once on destroy (P3), clear and replace (P2), and synchronously on a failed set to props 0 and to a destroyed ID with `false` returned (P1); cleanup runs on the destroying thread (destroy from a `std::thread`, compare `std::this_thread::get_id()`); `SDL_LockProperties` is recursive with get/set on the locking thread, and another thread's `SDL_SetPointerProperty` on the same props has not returned after ≥100 ms while locked and returns after unlock (P4); a destroyed ID is rejected by `SDL_LockProperties` and the next `SDL_CreateProperties` ID is greater than it, also after `SDL_Quit` (P5); global properties: same ID within a session, a different ID after `SDL_Quit`, and a pointer property set before `SDL_Quit` is absent afterwards (P6).
- quit: `SDL_Quit` runs a global-properties cleanup and an app-properties cleanup, global first (P7), also when `SDL_Init` was never called; `SDL_QuitSubSystem(SDL_INIT_EVENTS)` runs neither; after `SDL_InitSubSystem(SDL_INIT_EVENTS)` three times, `SDL_Quit` leaves `SDL_WasInit(0) == 0` and a following init/quit pair leaves it 0 again (counts zeroed, Q1).
- subsystem: two inits need two quits (Q2); quit at count 0 changes nothing; `SDL_INIT_VIDEO` (dummy) implies `SDL_INIT_EVENTS` (Q3); a failed video init with driver hint `"nonexistent"` leaves `SDL_WasInit(0) == 0` (Q3).
- render (software renderer on a surface): `SDL_DestroyTexture` runs the texture's cleanup only on its last reference (R1, `++texture->refcount` to add one); `SDL_DestroyRenderer` runs the cleanup of a texture with refcount 2, before the renderer's cleanup (R2).
- window (dummy video): `SDL_DestroyWindow` runs the window's cleanup, and inside it `SDL_GetWindowFromID(id)` still returns the window (W1); with a `"software"` window renderer and a texture, `SDL_DestroyWindow` runs the texture's and the renderer's cleanups, `SDL_GetRendererName(renderer)` then returns `nullptr`, and `SDL_DestroyRenderer(renderer)` afterwards returns normally (W1); with video initialized twice, the first `SDL_QuitSubSystem(SDL_INIT_VIDEO)` runs no window/renderer cleanup and the second runs the renderer's before the window's (W2); in `SDL_Quit`, a window's cleanup runs before the global properties' cleanup (Q1).
- open point: a test named exactly `DummyDriverParentAtCreation` in a `LifetimeSdlBehavior*` suite creates a hidden dummy-driver window with `SDL_PROP_WINDOW_CREATE_PARENT_POINTER` set to another window. It asserts the observed outcome: if creation succeeds (predicted, W3): `SDL_GetWindowParent(child) == parent`, destroying the parent runs the child's cleanup before the parent's and `SDL_GetWindowFromID(childId)` is then `nullptr`; also assert `SDL_SetWindowParent(other, parent)` returns `false` under dummy if that is what happens. If creation fails, assert that it fails. A comment above the test states the answer in one line.
Kernel (`LifetimeSession*`, `LifetimeObjectState*`, `LifetimeSubsystemHold*`, `LifetimeShare*` suites):
- session: nonzero, stable within a session, installs `SESSION_PROPERTY` on the global properties; `isCurrentSession(0)` false; after `SDL_Quit` the old number is not current and `currentSession()` returns a different, current number; `SDL_QuitSubSystem` and `SDL_DestroyProperties` of other properties do not change it; works with and without `SDL_Init`; ≥3 quit/re-init cycles give distinct numbers; 8 threads calling `currentSession()` first time concurrently all get the same number and it is still current afterwards (no double install).
- object state: `getObjectState(0)` and a destroyed ID → `nullptr` with a non-empty `SDL_GetError()`; same block for repeated calls, for concurrent calls from several threads, and after all references were dropped (attached value still there); `alive()` true until `SDL_DestroyProperties`, false after; real objects: destroying a software renderer kills its textures' blocks and its own; destroying a dummy window kills its block; video quit kills window blocks; `SDL_Quit` kills every block and `runPreDestroySteps` on an old-session block runs nothing; attach/attached/detach incl. replace returning the old value; deferred release: after the props are destroyed with no outside reference, an attached value's destructor has NOT run (nor during `SDL_Quit`), and has run after `runDeferredReleases()`; pre-destroy steps run once each, newest first, removed steps don't run, a second run runs nothing, a dead block's steps don't run.
- subsystem hold: default and `SubsystemHold(0)` empty with no SDL call; unknown bit → empty with error; an `SDL_INIT_EVENTS` hold makes `SDL_WasInit(SDL_INIT_EVENTS)` nonzero; two independent holds plus copies make ONE init (one application `SDL_QuitSubSystem(SDL_INIT_EVENTS)` takes the count to 0); the subsystem stays up until the last holder goes, then `SDL_WasInit` is 0; stale hold: hold, `SDL_Quit`, application `SDL_InitSubSystem(SDL_INIT_EVENTS)`, drop the stale hold → still initialized, stale hold reads empty (`false`, `flags() == 0`); hold A, `SDL_Quit`, hold B → initialized; drop A → still; drop B → 0; `SDL_INIT_VIDEO | SDL_INIT_EVENTS` with dummy holds both and releases both; with video driver hint `"nonexistent"`, `SubsystemHold(SDL_INIT_VIDEO | SDL_INIT_EVENTS)` is empty and `SDL_WasInit(0) == 0`; rule 7: a namespace-scope `SubsystemHold` assigned in a test (and made stale by the test's closing `SDL_Quit`) is destroyed at process exit without crashing (the executable exits 0).
- share: default and `Shared<T>(nullptr, destroy)` empty, no destroy call; a test type (e.g. `struct Thing { int id; };` with `static void SDLCALL destroyThing(Thing *)` counting calls and deleting) is destroyed exactly once when the last of several copies goes and not before; `useCount`; move empties the source; swap; `release()` returns the object, empties that handle, others still `get()` it, never destroyed; after `SDL_Quit` every copy's `get()` is `nullptr`, `operator bool` false, and dropping them calls no destroy; adoption works with SDL not initialized.
- every test ends with `SDL_Quit()`; tests make no assumption about absolute session numbers, only about changes.

### Documentation requirements
- `CLAUDE.md` (single-line bullets, no wrapping):
  - Tests bullet (line 23 at the starting commit, begins `- Tests: each`): replace the clause `that driver doesn't support icons, parents, popups or system cursors` with an exact statement of what the dummy driver does with a parent, naming `SDL_PROP_WINDOW_CREATE_PARENT_POINTER` and `SDL_SetWindowParent`, as asserted by `DummyDriverParentAtCreation`, keeping icons, popups and system cursors as unsupported. The substring `parents, popups` must not remain.
  - one new bullet under `## Things that aren't obvious from one file` on the kernel: `Lifetime.h` (`Sdlx::detail`) — session number advanced by a cleanup on `SESSION_PROPERTY` of SDL's global properties, which `SDL_Quit` destroys last; one `ObjectState` per SDL object through `STATE_PROPERTY`, get-or-create under `SDL_LockProperties` because a second set fires the first cleanup; kernel cleanups only store atomics and hand references to the deferred-release list (`runDeferredReleases`), because creating properties during `SDL_Quit`'s final sweep never returns; `SubsystemHold` makes one `SDL_InitSubSystem` per flag and skips the quit after a session change; `Shared<T>` skips the destroy after a session change and `release` disowns for every copy; kernel statics are never destroyed; the `LifetimeSdlBehavior*` tests in `test/LifetimeTest.cpp` assert the SDL behavior this relies on — re-run them whenever the SDL pin moves.
  - the opening class list (`... are the only RAII wrappers so far`) is NOT changed: the kernel is not a wrapper.
- `DEVELOPMENT.md` (wrap at 120 columns, add-only except the corrected sentence):
  - § Architecture: one bullet `- **Lifetime kernel** (\`Lifetime.h\`): ...` — internal `Sdlx::detail` building blocks for wrapper lifetimes (session number, object state block, subsystem hold, Sdlx-share block); not for application use.
  - § Testing: correct the sentence `It doesn't support icons, parents, popups or system cursors, so those can't be tested this way.` (spans two lines at the starting commit, ~line 155-157) to match the `CLAUDE.md` statement; the substring `parents, popups` must not remain. Add one sentence: `LifetimeTest.cpp` asserts the SDL behavior the lifetime kernel relies on, so run it after moving the SDL pin.
  - nothing about milestones or progress.
- `README.md`: unchanged (the kernel is internal API, not a user-facing feature).

## Constraints
- files this milestone may create or change: `include/Sdlx/Lifetime.h`, `src/Lifetime.cpp`, `test/LifetimeTest.cpp` (all new), `CMakeLists.txt` (only the two list entries), `CLAUDE.md`, `DEVELOPMENT.md`, plus pipeline artifacts under `implementation-artifacts/`. Nothing else: no existing header, source or test file, no `test/CMakeLists.txt` content change, no `tools/`, `CMakePresets.json`, `.github/`, `cmake/`, `README.md`, `Doxyfile.in`, `.gitignore`, `docs/`.
- `CMakeLists.txt`: add `include/Sdlx/Lifetime.h` to `PUBLIC_HEADERS` and `src/Lifetime.cpp` to `SOURCES`; nothing else. `project(... VERSION 0.1.0 ...)` unchanged.
- C++17, no extensions, no exceptions across the API; MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic` clean (warnings are errors in the gates); `Lifetime.h` compiles on its own.
- kernel cleanup callbacks (session tracker, state block): atomic writes and plain C++ only; no SDL call; no write to the properties being destroyed; no destructor of an attached value, step or other share runs inside them.
- kernel statics: never destroyed (trivially destructible atomics, or leaked `new` objects reached through a function-local reference).
- tests: headless; never weaken, delete or change an existing test; every test ends with SDL quit; no SDL call during static initialization of the test file.
- an SDL behavior that contradicts a fact above (P1-P8, Q1-Q4, R1-R2, W1-W2) is a finding, not something to work around: do not change the assertion to match; report `status: fail` with the observed output (the supervisor escalates `needs-human`). The single exception is W3 (`DummyDriverParentAtCreation`), whose observed outcome is the answer either way.
- memory: at most one compile-heavy process at a time on the machine; use `MSBUILDDISABLENODEREUSE=1` for Windows builds; a worker build tree is `C:/Users/John/sb/m2-<step id>`.
- git: commit only on the working branch (via the pipeline); no push; no `sudo`; never edit anything under `build/` or fetched dependency sources.

## Assumptions
- Milestone 1 is merged on this branch: `tools/build-and-test.sh`, `tools/check-linux.sh`, `tools/SdlCoverage.cmake` work as documented in `DEVELOPMENT.md` § Tools; primary `build/` is configured with preset `ci` (warnings as errors, header verification) and holds complete `_deps` sources; the WSL tree for the primary checkout exists (`~/sdlx-wsl/build/Sdlx-b7bddcd4`) and the WSL dependency cache is complete.
- The baseline is green: 508 tests pass on Windows and in WSL at the starting commit; a gate failure is a regression.
- The kernel's public names in "Required kernel contract" are this milestone's decision (the design reference fixes only the components and rules); Milestone 3 onward reads them from `include/Sdlx/Lifetime.h`.
- "Every SDL behavior the kernel relies on that can be tested headless" = the properties, quit, subsystem-count, renderer/texture and window behaviors listed in SDL facts (design reference appendix rows 1-7); the other appendix rows are tested by the class milestones that rely on them.

## Out of scope
- any change to an existing class, wrapper retrofit, `borrow`/`share` members (Milestones 7-14); `Library`, `Subsystem` public classes (Milestone 5); `Memory.h`, `SdlPtr`, callback records (Milestone 3); `DEVELOPMENT.md` § Wrapper design (Milestone 4).
- appendix rows 8-18 of the design reference (GPU, joystick, gamepad, audio, haptic, camera, timer, surface format cache, other dummy drivers).
- testing the final-sweep hang (P8) or the `Uint8` wrap (Q2): both would hang or corrupt the process.
- `README.md`, `tools/`, `CMakePresets.json`, CI workflows, version, releases, pushing; clang-format, clang-tidy and Doxygen as gates.

## Definition of Done (project)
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
# The dummy-driver parent question has its test
cmd: ctest --test-dir build -C Release -R '^LifetimeSdlBehavior.*DummyDriverParentAtCreation$' --no-tests=error
expect: exit 0
# The lifetime tests pass as one process
cmd: build/test/Release/Sdlx_LifetimeTest.exe --gtest_brief=1 > /dev/null
expect: exit 0
# Kernel API is declared in Sdlx::detail
cmd: grep -q '^namespace Sdlx::detail' include/Sdlx/Lifetime.h && for n in 'currentSession(' 'isCurrentSession(' 'runDeferredReleases(' 'getObjectState(' 'class ObjectState' 'class SubsystemHold' 'class Shared' 'SESSION_PROPERTY' 'STATE_PROPERTY'; do grep -qF "$n" include/Sdlx/Lifetime.h || exit 1; done
expect: exit 0
# No existing library, test or tool file changed
cmd: git diff --name-only d9b8c14b28a12c16d51039cb79bb7e6d1aa693f4 HEAD -- src include test cmake tools CMakePresets.json .github README.md | grep -v -x -e 'include/Sdlx/Lifetime.h' -e 'src/Lifetime.cpp' -e 'test/LifetimeTest.cpp' | wc -l
expect: 0
# CLAUDE.md records the dummy-driver parent answer
cmd: grep -c 'SDL_PROP_WINDOW_CREATE_PARENT_POINTER' CLAUDE.md | sed 's/[1-9][0-9]*/found/'
expect: found
# The old blanket claim about parents is gone
cmd: ! grep -q 'parents, popups' CLAUDE.md DEVELOPMENT.md
expect: exit 0
# CLAUDE.md and DEVELOPMENT.md describe the kernel
cmd: grep -l 'Lifetime\.h' CLAUDE.md DEVELOPMENT.md | wc -l
expect: 2
# The version is unchanged
cmd: grep -c 'VERSION 0.1.0' CMakeLists.txt
expect: 1
```
