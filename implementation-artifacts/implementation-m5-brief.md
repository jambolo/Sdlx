# implementation-m5 — Brief

## Goal
Milestone 5 (Library and Subsystem, design reference item 1.1) of the Sdlx implementation project: wrap SDL's init and quit (`SDL_init.h`, 10 functions) as two new classes, `Subsystem` (a copyable share of the lifetime kernel's subsystem hold) and `Library` (a guard that calls `SDL_Init`, and in its destructor runs every pending pre-destroy step and then `SDL_Quit`), with `Library` statics for app metadata, `isMainThread` and `runOnMainThread(std::function<void()>, bool)`; add the one kernel function `Library` needs (`runPendingPreDestroySteps`); document that a subsystem quits with its last hold, so applications keep a `Library` or `Subsystem` at application scope. Why: "SDL has quit" must be something every wrapper can observe, and `SDL_init.h` must be fully wrapped.

## Context

### Repository
- product: Sdlx, a C++17 static library wrapping SDL3 (namespace `Sdlx`). Primary checkout: `C:/Users/John/Projects/Sdlx` (Git Bash `/c/Users/John/Projects/Sdlx`; WSL `/mnt/c/Users/John/Projects/Sdlx`).
- working branch: `milestone/5-library-subsystem`, starting commit `150e6a42b6e4cf69edfb777a7dd6190121f2383c` (equal to `develop` at seeding). Integration branch `develop`; remote default `master`. Nothing is pushed.
- layout: `include/Sdlx/*.h` public headers (26 at the start, incl. `Lifetime.h`, `Memory.h`); `src/*.cpp` (one per header); `test/*.cpp` (each file becomes its own executable `Sdlx_<filename>`; `test/CMakeLists.txt` globs `*.cpp` and is NOT edited); `tools/` (`build-and-test.sh`, `check-linux.sh`, `SdlCoverage.cmake`); `docs/` (design reference, `sdl-exclusions.txt`); `implementation-artifacts/` (pipeline artifacts); `CMakeLists.txt`; `CMakePresets.json`; `CLAUDE.md`; `DEVELOPMENT.md`; `README.md`.
- at the start: `ctest --test-dir build -C Release -N` reports `Total Tests: 613`; none match `^Library` or `^Subsystem`. Primary `build/` is configured with preset `ci` (Visual Studio 17 2022, `Sdlx_WARNINGS_AS_ERRORS=ON`, header verification on). `include/Sdlx/Library.h`, `include/Sdlx/Subsystem.h`, their sources and tests do not exist.
- coverage at the start: `cmake -DHEADERS=SDL_init.h -P tools/SdlCoverage.cmake` → `SDL_init.h 10 5 0 0 5`, missing `SDL_GetAppMetadataProperty SDL_Init SDL_IsMainThread SDL_SetAppMetadata SDL_SetAppMetadataProperty`. The script counts any `SDL_Name(` text under `src/` and `include/Sdlx/`, comments included (`SDL_Quit(` and `SDL_RunOnMainThread(` are "wrapped" today only through comments). This milestone calls all of `SDL_Init`, `SDL_Quit`, `SDL_WasInit`, `SDL_IsMainThread`, `SDL_RunOnMainThread`, `SDL_SetAppMetadata`, `SDL_SetAppMetadataProperty`, `SDL_GetAppMetadataProperty` in real (non-comment) code of the new files; `SDL_InitSubSystem` and `SDL_QuitSubSystem` stay called by the kernel (`src/Lifetime.cpp`). `docs/sdl-exclusions.txt` is NOT changed.
- `CMakeLists.txt`: `set(PUBLIC_HEADERS ...)` (lines 144-171 at the starting commit, one `    include/Sdlx/X.h` per line, alphabetical) and `set(SOURCES ...)` (lines 173-200, one `    src/X.cpp` per line). Add `    include/Sdlx/Library.h` directly before `    include/Sdlx/Lifetime.h`; `    include/Sdlx/Subsystem.h` directly after `    include/Sdlx/Sprite.h`; `    src/Library.cpp` directly before `    src/Lifetime.cpp`; `    src/Subsystem.cpp` directly after `    src/Sprite.cpp`. Line numbers shift with edits: locate by the `set(` lines and the neighbor entries. `PUBLIC_HEADERS` is the installed header set and the set `Sdlx_verify_interface_header_sets` compiles one header at a time. Change nothing else in `CMakeLists.txt` (never `project(... VERSION 0.1.0 ...)`).
- `test/CMakeLists.txt` uses `file(GLOB SOURCES "*.cpp")` without `CONFIGURE_DEPENDS`: a new `test/*.cpp` is seen only when CMake re-runs. Editing `CMakeLists.txt` (the header/source entries) makes the next build re-run CMake, which picks it up. If a new `Sdlx_<Name>Test` target is unknown to a tree, re-run `cmake <tree>` once. Tests are registered by `gtest_discover_tests`: CTest names are `<Suite>.<Test>`, so `ctest -R '^Library'` selects every suite whose name starts with `Library`.
- private include path `include/Sdlx` (library sources: `#include "Library.h"`); public include path `include` (tests and consumers: `#include <Sdlx/Library.h>`). Public headers include sibling headers by bare name (`#include "Lifetime.h"`, as `Surface.h` does `#include "Palette.h"`).

### Commands (Git Bash, from a checkout or worktree root)
- Windows gate: `MSBUILDDISABLENODEREUSE=1 bash tools/build-and-test.sh [<build-dir>]` — configures the tree with preset `ci` only if its cache lacks the CI settings, builds Release (warnings as errors), builds `Sdlx_verify_interface_header_sets` (every public header compiles on its own), runs every test with `ctest --output-on-failure --no-tests=error`. Exit 0 only if all pass. Default build dir: the checkout's `build/`.
- Linux gate: `bash tools/check-linux.sh` — builds and tests the checkout containing the script inside WSL distro `Ubuntu` (preset `ci-linux`, headless, g++ 11.4 with `-Wall -Wextra -Wpedantic` as errors; build tree `~/sdlx-wsl/build/<checkout name>-<hash>`, dependency cache `~/sdlx-wsl/deps`, offline once cached). Exit 0 only if build, header verification and tests pass.
- GATE RULE (supervisor and workers): every run of `tools/build-and-test.sh` or `tools/check-linux.sh` runs in the FOREGROUND — never `run_in_background` — and the two never run at the same time (finish one, then start the other). Claude Code kills idle background shells under host memory pressure, which has killed gate runs in milestones 1 and 3.
- worker build tree (a worktree has no build tree). Full form: `MSBUILDDISABLENODEREUSE=1 bash tools/build-and-test.sh C:/Users/John/sb/m5-<step id>` (reuses the primary checkout's `build/_deps` sources, no network; compiles SDL3 from source — minutes — then all tests). Targeted form, cheaper, run from the worktree root:
  ```sh
  B=C:/Users/John/sb/m5-<step id>
  D=C:/Users/John/Projects/Sdlx/build/_deps
  cmake --preset ci -B "$B" -DFETCHCONTENT_SOURCE_DIR_SDL3=$D/sdl3-src -DFETCHCONTENT_SOURCE_DIR_SDL3_IMAGE=$D/sdl3_image-src -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=$D/googletest-src
  MSBUILDDISABLENODEREUSE=1 cmake --build "$B" --config Release --parallel 8 --target <Sdlx_LifetimeTest | Sdlx_SubsystemTest | Sdlx_LibraryTest>
  MSBUILDDISABLENODEREUSE=1 cmake --build "$B" --config Release --parallel 8 --target Sdlx_verify_interface_header_sets
  ctest --test-dir "$B" -C Release -R '<^Lifetime | ^Subsystem | ^Library>' --output-on-failure --no-tests=error
  "$B/test/Release/Sdlx_<Name>Test.exe" --gtest_brief=1
  ```
  `cmake --preset` must run with the worktree root as current directory. An existing tree is reused by re-running only the build/test lines. Finish with the full form (all 613+ tests) before reporting `pass`, because the kernel change touches every later wrapper.
- one test: `ctest --test-dir <tree> -C Release -R '^Suite\.Name$'`, or `<tree>/test/Release/Sdlx_<Name>Test.exe --gtest_filter=Suite.Name`.
- whole executable as ONE process (all its tests share one process; this must also pass): `<tree>/test/Release/Sdlx_<Name>Test.exe --gtest_brief=1`.
- coverage: `cmake -DHEADERS=SDL_init.h -P tools/SdlCoverage.cmake` (exit 0 = nothing missing).
- clang-format (Microsoft style, 120 columns, `.clang-format`) is not on PATH; optional, C++ files only: `"/c/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/x64/bin/clang-format.exe" -i <file>`. Never run it (or any formatter) on Markdown or CMake files.
- Doxygen 1.18.0 is on PATH; not a gate, but the new headers must document everything (zero warnings is a project rule CI checks at project end).

### Host environment
- Windows 11, Git Bash; 16 cores, 15.7 GB RAM (often ~5 GB free); WSL2 `Ubuntu` 22.04 with ~7 GB. `core.autocrlf=true` (working-tree text files may be CRLF; git normalizes on commit); `.gitattributes` forces LF only for `*.sh`.
- memory hazard: two compile-heavy processes at once (two builds, a build and a gate, the Windows and WSL gates overlapping) exhausted memory in milestones 1 and 3, and Claude Code killed the run including background shells. At most one compile-heavy process on the machine at a time; `MSBUILDDISABLENODEREUSE=1` for every Windows build.
- worker worktrees: `C:/Users/John/Projects/worktrees/implementation-m5-<step id>`; worker build trees: `C:/Users/John/sb/m5-<step id>` (short path outside the worktree; a long path breaks the SDL3_image clone). Never write under the primary checkout's `build/` from a worker.

### Conventions (from CLAUDE.md and the project plan, restated: workers do not see them)
- file convention: class `X` lives in `include/Sdlx/X.h`, `src/X.cpp`, `test/XTest.cpp`; header in `PUBLIC_HEADERS`, source in `SOURCES`.
- every public header compiles on its own (`Sdlx_verify_interface_header_sets`): it includes everything it uses (`Library.h`: `<SDL3/SDL.h>`, `<cstdint>`, `<functional>`, `<string>`; `Subsystem.h`: `"Lifetime.h"`, `<SDL3/SDL.h>`).
- warnings: MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic` with warnings as errors on both gates (unused parameters/variables, sign compares, shadowing, missing field initializers all fail the build). C++17, no extensions.
- layout: `#pragma once`; Microsoft brace style (braces on their own lines), 4-space indent, access specifiers indented 2 (`  public:`), 120 columns. Copy the look of `include/Sdlx/Lifetime.h` / `src/Lifetime.cpp` and `test/LifetimeTest.cpp`.
- naming: types PascalCase; functions and member functions camelCase; member variables camelCase with `_` suffix (`session_`, `hold_`), never `m_`; file-scope variables `g_` prefix; function- and class-scope statics `s_` prefix; `constexpr` constants, macros and enum values UPPER_SNAKE_CASE; a runtime `const` follows the variable rules.
- Doxygen: every declaration in a public header gets a `//!` comment; every parameter `@param` (style `//! @param<TAB>name<TAB>description`), return values `@return`; private members documented with `//!<`. Class comments name the thread any callback runs on and carry `@warning` only for rules that cannot be enforced.
- errors: no exceptions cross the API. A failed constructor leaves an empty object; functions return SDL's `bool` or a sentinel; the reason is in `SDL_GetError()`. Allocation failure (`std::bad_alloc` caught inside) → `SDL_OutOfMemory()` + sentinel.
- callbacks: `std::function` behind a `noexcept` trampoline; a callable that throws terminates the program; a callable is never deleted while SDL may still call it.
- returned memory: strings as `std::string`, short lists `std::vector`, large buffers `SdlPtr<T>`; never a raw pointer the caller frees.
- naming of wrapped functions: drop `SDL_` and the entity noun, camelCase; functions on subsystem-wide state are static members of the most closely related class.
- no wrapper stores a raw pointer to another wrapped object. Every member function reaches SDL through the wrapper's own state; an SDL call that crashes on `nullptr` gets a guard (kernel rule 8).
- SDL3 only; never SDL 1.2/2 names (`SDL_QUIT` etc.).
- tests: headless, no window, no hardware; `GTEST_SKIP` when a capability is missing. Every test leaves SDL fully quit (fixture `TearDown` calls `SDL_Quit()`), so each executable also passes as one process. Lifetime tests live in suites named `<Class>Lifetime...`. No existing test is weakened or deleted.

### Lifetime kernel today (`include/Sdlx/Lifetime.h`, `src/Lifetime.cpp`, namespace `Sdlx::detail`; read the files for exact code)
- `SESSION_PROPERTY`, `STATE_PROPERTY` (property names); `std::uint64_t currentSession() noexcept` (installs the session marker on `SDL_GetGlobalProperties()` under `SDL_LockProperties`; 0 on failure; works without `SDL_Init`); `bool isCurrentSession(std::uint64_t) noexcept` (no SDL call; false for 0); `void runDeferredReleases() noexcept` (deletes state holders that properties cleanups handed over; plain C++).
- session: `g_session` starts at 1 and is incremented by the cleanup of `SESSION_PROPERTY` when `SDL_Quit` destroys the global properties (its last step). The marker is installed lazily, once per session, by the first `currentSession()` call of that session; a session in which nobody called `currentSession()` does not advance the number when it quits.
- `class ObjectState` (non-copyable, non-movable; constructed only in `getObjectState` as `std::shared_ptr<ObjectState>(new ObjectState(session))`): `alive()` (alive flag && `isCurrentSession(session_)`), `session()`, `attach/attached/detach`, `addPreDestroyStep(std::function<void()>) → id` (0 for an empty step), `removePreDestroyStep(id) → bool`, `runPreDestroySteps()` (moves all steps out under `mutex_`; if `alive()`, runs them newest first outside the lock, swallowing exceptions; if not alive, discards them unrun). Members: `std::atomic<bool> alive_`, `std::uint64_t session_`, `mutable std::mutex mutex_`, `attached_`, `steps_` (vector of `(id, step)`, oldest first), `nextStepId_`.
- `std::shared_ptr<ObjectState> getObjectState(SDL_PropertiesID props) noexcept` — one block per properties ID, created under `SDL_LockProperties`, stored as a `StateHolder` pointer property with cleanup `ObjectState::releaseHolder` (clears `alive_`, pushes the holder onto `g_deferred`; no SDL call). Works on any properties ID, including one from `SDL_CreateProperties()` with no subsystem initialized.
- `class SubsystemHold` — default (empty, no SDL call); `explicit SubsystemHold(SDL_InitFlags flags) noexcept` (0 → empty, no error; any bit other than AUDIO, VIDEO, JOYSTICK, HAPTIC, GAMEPAD, EVENTS, SENSOR, CAMERA → empty + `SDL_InvalidParamError("flags")`; else one `SDL_InitSubSystem(flag)` per flag per session, shared by every hold through a never-destroyed table of `FlagBlock`s; on failure the hold is empty, what this call initialized is quit again and the error is kept); copy/move/assign defaulted; `flags()` (0 if empty or stale); `explicit operator bool`; `reset()`; `swap()`. The last share of a flag calls `SDL_QuitSubSystem(flag)` only if its session is still current. Every init/quit holds a never-destroyed `std::recursive_mutex`.
- `template <typename T> class Shared` (Sdlx share; not used by this milestone).
- kernel rules (each from SDL source): (1) one state block per SDL object through one pointer property, get-or-create under `SDL_LockProperties`; (2) if the property cannot be installed, creation fails and leaves an empty wrapper; (3) a properties cleanup does atomic writes and plain C++ only: no SDL call (inside `SDL_Quit`'s final sweep anything that creates properties, incl. `SDL_Log`/`SDL_SetHint`, never returns), never writes the properties being destroyed, never drops the last share of another object; (4) observation only where something other than the owner can destroy the object; (5) exactly one `SDL_InitSubSystem` per subsystem flag from the kernel (SDL's count is a non-atomic `Uint8`), the matching quit skipped if the session changed; (6) a software renderer takes no video hold; (7) kernel statics are never destroyed (`static auto &s_x = *new T;`), so objects with static storage duration can still use them at exit; (8) every member function reaches SDL through `get()`/own state; an SDL call that crashes on `nullptr` gets a guard.

### Helpers used (`include/Sdlx/Memory.h`, namespace `Sdlx::detail`)
- `template <typename R, typename... Args> class OneShotCallback<R(Args...)>` — `explicit OneShotCallback(std::function<R(Args...)>) noexcept` (empty function → empty record + `SDL_InvalidParamError("function")`; `bad_alloc` → empty + `SDL_OutOfMemory()`); move-only; `void *userdata() const noexcept` (record address, nullptr if empty/released); `explicit operator bool`; `void *release() noexcept` (gives the record up untouched); destructor deletes an unreleased record uncalled; `static R SDLCALL trampoline(void *userdata, Args...) noexcept` takes ownership, calls once, deletes the record on the calling thread. `SDL_MainThreadCallback` is `void (SDLCALL *)(void *userdata)`, so `OneShotCallback<void()>::trampoline` fits it. Protocol: construct; `if (!callback) return false;` call SDL with `trampoline` and `callback.userdata()`; if SDL returned `true`, `callback.release()`; if `false`, let it go (deleted uncalled).

### SDL facts (SDL `release-3.4.20`, sources under `C:/Users/John/Projects/Sdlx/build/_deps/sdl3-src/`; line numbers are of that pinned source read at seeding — re-verify there, do not trust them)
- S1 `SDL_Init(flags)` is exactly `SDL_InitSubSystem(flags)` (`src/SDL.c` 584-587). `SDL_InitSubSystem` (329) first calls `SDL_InitMainThread()` (292: records the main thread ID if unset, TLS, environment, ticks, filesystem; logs app metadata once per process), then per flag increments `SDL_SubsystemRefCount[i]` (198: `static Uint8[32]`, non-atomic) and initializes on 0→1; video/audio/joystick/... also init-or-increment events. On any failure it quits what that call initialized (`quit_and_error`, ~575) and returns `false` with the error set. `SDL_Init(0)` succeeds and initializes no subsystem. With hint `SDL_HINT_VIDEO_DRIVER` = `"nonexistent"`, `SDL_Init(SDL_INIT_VIDEO)` fails and leaves `SDL_WasInit(0) == 0` (asserted by `LifetimeSdlBehaviorSubsystem.FailedVideoInitLeavesNothingInitialized`).
- S2 `SDL_Quit()` (705-746): sets `SDL_bInMainQuit`, calls `SDL_QuitSubSystem(SDL_ALL_SUBSYSTEM_FLAGS)` which forces every subsystem down whatever its count, then trays, timers, async I/O, `SDL_SetObjectsInvalid`, pixel-format cache, then zeroes every count (`SDL_zeroa(SDL_SubsystemRefCount)`), then `SDL_QuitLog`, `SDL_QuitHints` (740: hints reset), `SDL_QuitProperties` (741: destroys every properties object, the global properties first — this fires `SESSION_PROPERTY`'s cleanup and advances the session), then `SDL_QuitMainThread`. Consequence: a stale `SDL_QuitSubSystem` or `SDL_Quit` made after a re-init would take down the LATER session; Sdlx skips both when the recorded session is not current (`LifetimeSdlBehaviorQuit.QuitZeroesAllSubsystemCounts` asserts the zeroing). After `SDL_Quit`, SDL can be initialized again in the same process (a new session).
- S3 `SDL_WasInit(flags)` (675): returns the subset of `flags` whose count is > 0; `flags == 0` means all subsystems. No init needed.
- S4 `SDL_IsMainThread()` (272): true if the calling thread is the one that initialized video, else the one that initialized events, else the recorded main thread; if none of those IDs is set it returns `true` on EVERY thread. `SDL_QuitSubSystem` resets the events/video thread IDs; the main thread ID set by `SDL_InitMainThread` is never reset. Tests of `isMainThread` therefore initialize events on the test thread first (then a `std::thread` sees `false`).
- S5 `SDL_RunOnMainThread(callback, userdata, wait_complete)` (`src/events/SDL_events.c` 1405-1450): if `SDL_IsMainThread()` or events are NOT initialized, it calls `callback(userdata)` synchronously on the calling thread and returns `true`. Otherwise it allocates a queue entry (allocation failure → `false`, not called), appends it, wakes a waiting video thread if any (`SDL_SendWakeupEvent` 1129: no-op without video), and: with `wait_complete == false` returns `true` at once; with `true` blocks on a semaphore until the main thread runs it (→ `true`) or events quit cancels it (→ `false`, error "Callback canceled", callback NOT called). Queued callbacks run on the main thread inside `SDL_PumpEvents` (`SDL_PumpEventsInternal` → `SDL_RunMainThreadCallbacks`, 1376/1509) and inside polling/waiting for events. `SDL_QuitMainThreadCallbacks` (1346, from `SDL_QuitEvents` 2045) discards every pending entry uncalled: a non-waiting entry is freed silently, a waiting one is signalled as canceled. The third result, "Callback timed out" (`false`, the callback may still run later), is unreachable because the semaphore wait has no timeout; treat `false` as "not called".
- S6 App metadata (`src/SDL.c` 123-190): `SDL_SetAppMetadata(name, version, identifier)` sets the three `SDL_PROP_APP_METADATA_{NAME,VERSION,IDENTIFIER}_STRING` properties on `SDL_GetGlobalProperties()` and always returns `true`; a NULL value deletes the property. `SDL_SetAppMetadataProperty(name, value)` accepts only the 7 names `SDL_PROP_APP_METADATA_NAME_STRING` (`"SDL.app.metadata.name"`), `..._VERSION_STRING`, `..._IDENTIFIER_STRING`, `..._CREATOR_STRING`, `..._COPYRIGHT_STRING`, `..._URL_STRING`, `..._TYPE_STRING`; any other (or NULL/empty) name → `false` + invalid-parameter error. `SDL_GetAppMetadataProperty(name)` returns `const char *` that SDL keeps (copy it at once): for NAME it checks hint `SDL_HINT_APP_NAME` first, for IDENTIFIER hint `SDL_HINT_APP_ID` first, then the property, then defaults — NAME → the executable name or `"SDL Application"`, TYPE → `"application"`, others → NULL; an invalid name → NULL + error. The name checks use `CHECK_PARAM`, which an SDL built with `SDL_DISABLE_INVALID_PARAMS` compiles out, so a NULL name would then reach `SDL_strcmp` and crash. Metadata needs no init, and `SDL_Quit` destroys the global properties, so metadata set before a quit is gone after it. SDL's docs ask for metadata to be set before `SDL_Init`.
- S7 Properties work without `SDL_Init`: `SDL_CreateProperties()`, `SDL_GetGlobalProperties()`, `currentSession()`, `getObjectState()` all succeed with no subsystem initialized; `SDL_Quit` destroys every properties object (so every `ObjectState` of the session reads not alive afterwards).
- S8 `SDL_INIT_EVENTS` needs no driver and works headless on both hosts. Hints set with `SDL_SetHint` persist until `SDL_Quit`.

### Design (design reference §3 item 1.1, §4 row "Anything → SDL_Quit"; project plan Techniques)
- handle forms: `Subsystem` is an "owner sharing an Sdlx count" (copyable; the subsystem quits when the last copy goes). `Library` is a "guard" (not copyable, not movable; ends the init/quit pairing). Neither owns a raw SDL handle, so neither has an adopting constructor, `get()`, `release()`, `borrow` or `share`: `Subsystem::flags()` stands in for `get()`.
- "Anything → SDL_Quit": SDL forces every subsystem down and sweeps all properties; mechanism: session check. After a `Library` ends (or any `SDL_Quit`), every `Subsystem`/`SubsystemHold`/`ObjectState`/`Shared<T>` of the old session reads as empty and makes no SDL quit or destroy call.
- pre-destroy steps: a step registered on an object (e.g., later, a GPU device's swapchain claim on a window) must run while the object is intact. `SDL_Quit` destroys objects without going through Sdlx, so `Library`'s destructor first runs every pending pre-destroy step of the session (kernel `runPendingPreDestroySteps`), then calls `SDL_Quit`. A raw `SDL_Quit` skips them (a documented residual rule).
- `Library` calls `SDL_Init(flags)` itself — one SDL count per flag outside the kernel's single hold (rule 5 governs the kernel's own calls; `SDL_Quit` clears the Library's counts). While a `Library(SDL_INIT_VIDEO)` is alive, video stays up even when the last kernel hold on video goes.
- consequence to document (deliverable 4): wrappers that need a subsystem hold it (the video wrappers start doing so in later milestones), so a subsystem quits when its last hold goes; applications keep a `Library` or `Subsystem` at application scope so that, e.g., video is not shut down and re-initialized each time a lone window is destroyed and recreated.

### Required kernel change (`include/Sdlx/Lifetime.h`, `src/Lifetime.cpp`; names fixed — `Library` and later milestones use them)
- `class ObjectState` gains the public base `std::enable_shared_from_this<ObjectState>` (C++17 `weak_from_this()`); nothing else in its public interface changes, and every existing kernel test keeps passing unchanged.
- new free function, declared in `Lifetime.h` after `getObjectState` with full Doxygen: `void runPendingPreDestroySteps() noexcept;` — for every state block that has pending pre-destroy steps when it is called, calls that block's `runPreDestroySteps()` exactly once (so the steps of a live block of the current session run newest first, and those of a dead or stale block are discarded unrun). Blocks are processed newest-registered first, where a block registers when `addPreDestroyStep` adds a step to it while it has no pending steps (registration ends when its steps are taken by `runPreDestroySteps` or `runPendingPreDestroySteps`). Steps added while the call is running (by a step or another thread) may stay pending; it does a single pass.
- registry contract: a process-wide registry of `std::weak_ptr<ObjectState>` (never destroyed, kernel rule 7: `static auto &s_registry = *new ...` behind a function, with its own never-destroyed `std::mutex`); it never keeps a block alive (a block whose last `shared_ptr` is gone expires normally); expired entries are pruned when a block registers, so it does not grow without bound; it is never touched from a properties cleanup (rule 3); lock order: never call into an `ObjectState` while holding the registry mutex (copy the entries out, unlock, then call `runPreDestroySteps`), and never hold `mutex_` while locking the registry (decide under `mutex_`, register after releasing it). Suggested implementation (not binding): a `bool registered_` member guarded by `mutex_`, set when a step is added to an empty `steps_` (then push `weak_from_this()` after unlocking), cleared when `runPreDestroySteps` takes the steps; `runPendingPreDestroySteps` swaps the registry vector out under its mutex and walks it from the back, locking each `weak_ptr`; a block found twice just finds no steps the second time.
- `runPendingPreDestroySteps` makes no SDL call of its own (beyond what the steps do and `alive()`'s atomic reads) and works with no subsystem initialized.
- tests: add to `test/LifetimeTest.cpp` a fixture suite `LifetimePendingPreDestroy` (`TearDown` calls `SDL_Quit()`) — see § Required tests.

### Required API contract (names, signatures and behavior fixed; private helpers and extra members allowed)

`include/Sdlx/Subsystem.h` / `src/Subsystem.cpp`, namespace `Sdlx`:
```cpp
class Subsystem
{
  public:
    Subsystem() noexcept = default;                          // empty; no SDL call
    explicit Subsystem(SDL_InitFlags flags) noexcept;         // hold_ = detail::SubsystemHold(flags)
    Subsystem(Subsystem const &other) noexcept = default;     // copies share the hold
    Subsystem(Subsystem &&other) noexcept = default;          // source left empty
    Subsystem &operator=(Subsystem const &other) noexcept = default;
    Subsystem &operator=(Subsystem &&other) noexcept = default;
    ~Subsystem() = default;
    SDL_InitFlags flags() const noexcept;                     // hold_.flags(): 0 if empty or stale
    explicit operator bool() const noexcept;                  // flags() != 0
    void reset() noexcept;                                    // lets go; empty afterwards
    void swap(Subsystem &other) noexcept;
    static SDL_InitFlags wasInit(SDL_InitFlags flags) noexcept; // SDL_WasInit(flags)
  private:
    detail::SubsystemHold hold_; //!< The share of the kernel's hold.
};
```
- behavior is exactly `SubsystemHold`'s (see Lifetime kernel today): one kernel `SDL_InitSubSystem` per flag per session shared by every `Subsystem` and kernel hold; failure → empty, error kept, nothing left initialized by that call; invalid bits → empty + invalid-parameter error; a `Subsystem` made before `SDL_Quit` is stale: `flags() == 0`, `false`, and letting it go quits nothing, so it never quits a later session.
- `wasInit` is defined in `src/Subsystem.cpp` and calls `SDL_WasInit` (real code, for coverage).
- class Doxygen states: copies share the hold; the subsystems stay up until the last copy (or any other kernel hold) goes or until `SDL_Quit`; a hold from an earlier session is empty and quits nothing; keep a `Subsystem` or `Library` at application scope, since wrappers that need a subsystem hold it and a subsystem quits with its last hold (e.g., video with the last window); `SDL_INIT_VIDEO` etc. also bring up the subsystems SDL makes them depend on (events). `@warning` (residual rule): an unbalanced `SDL_QuitSubSystem` in application code can take a subsystem down under a live `Subsystem`.

`include/Sdlx/Library.h` / `src/Library.cpp`, namespace `Sdlx`:
```cpp
class Library
{
  public:
    explicit Library(SDL_InitFlags flags = 0) noexcept;
    Library(Library const &) = delete;
    Library &operator=(Library const &) = delete;
    Library(Library &&) = delete;
    Library &operator=(Library &&) = delete;
    ~Library();
    explicit operator bool() const noexcept;
    static bool setAppMetadata(char const *name, char const *version, char const *identifier) noexcept;
    static bool setAppMetadataProperty(char const *name, char const *value) noexcept;
    static std::string getAppMetadataProperty(char const *name) noexcept;
    static bool isMainThread() noexcept;
    static bool runOnMainThread(std::function<void()> callback, bool waitComplete) noexcept;
  private:
    std::uint64_t session_ = 0; //!< The session SDL_Init was called in; 0 if the Library is empty.
};
```
- constructor: `std::uint64_t session = detail::currentSession();` — if 0, return (empty, error kept; no `SDL_Init` call). Then `if (!SDL_Init(flags)) return;` (empty, error kept). Then `session_ = session`. (Taking the session first means a failure never needs an `SDL_Quit`; `SDL_Init` does not change the session.)
- `operator bool`: `detail::isCurrentSession(session_)` — false if construction failed or if SDL has quit since (a raw `SDL_Quit`, or another `Library` ended).
- destructor: if `!detail::isCurrentSession(session_)` do nothing (empty or stale: never quit a later session). Else `detail::runPendingPreDestroySteps();` then `SDL_Quit();` then `detail::runDeferredReleases();` (frees the state holders the quit sweep handed over; plain C++).
- `setAppMetadata`: calls `SDL_SetAppMetadata(name, version, identifier)` and returns its result (NULL arguments allowed: they clear the value).
- `setAppMetadataProperty`: `name == nullptr` → `SDL_InvalidParamError("name")`, return `false` without calling SDL (fact S6). Else return `SDL_SetAppMetadataProperty(name, value)` (`value` may be NULL: clears).
- `getAppMetadataProperty`: `name == nullptr` → `SDL_InvalidParamError("name")`, return `""`. Else copy `SDL_GetAppMetadataProperty(name)` into a `std::string` (NULL → `""`); catch `std::bad_alloc` → `SDL_OutOfMemory()`, `""`.
- `isMainThread`: `SDL_IsMainThread()`.
- `runOnMainThread`: `detail::OneShotCallback<void()> record(std::move(callback)); if (!record) return false;` (empty callback → `false` + `SDL_InvalidParamError("function")` from the record). `bool ok = SDL_RunOnMainThread(detail::OneShotCallback<void()>::trampoline, record.userdata(), waitComplete); if (ok) record.release(); return ok;` (on `false` the record's destructor destroys the callable uncalled — correct for every reachable `false`, fact S5).
- Doxygen (all in `Library.h`): class comment: a scope over SDL's initialization; construct it on the main thread, early in `main`, and keep it for the whole application; the destructor runs every pending pre-destroy step and then `SDL_Quit`, after which every wrapper of that session reads as empty (`Subsystem`s quit nothing); ending any `Library` quits SDL for everything, including other `Library` objects, which then read as empty; holding it at application scope keeps the subsystems it initialized up, which matters because wrappers that need a subsystem hold it and a subsystem otherwise quits with its last hold (video with the last window). `@warning` residual rules: a raw `SDL_Quit` skips pending pre-destroy steps; use from several threads. `runOnMainThread` comment names the thread: the callable runs on the main thread (the thread that initialized video or events), or immediately on the calling thread when called from the main thread or when events are not initialized; with `waitComplete` it returns after the call, or `false` if events quit first (callable destroyed uncalled); without, a callable still queued when events quit is discarded uncalled and leaks; a callable that throws terminates the program; with `waitComplete` from another thread it blocks until the main thread pumps events. Metadata comments: stored in SDL's global properties, erased by `SDL_Quit`, best set before the `Library` is constructed; names are the `SDL_PROP_APP_METADATA_*_STRING` constants.

### Required tests (minimum; more welcome). GoogleTest suite names below are fixed (the DoD selects by prefix); `TEST` and `TEST_F` cannot share a suite name; every fixture's `TearDown` calls `SDL_Quit()`; tests use `SDL_INIT_EVENTS` only (no driver), except failure tests that set `SDL_HINT_VIDEO_DRIVER` to `"nonexistent"` and expect `SDL_Init(SDL_INIT_VIDEO)`/`Subsystem(SDL_INIT_VIDEO)` to fail (no driver is loaded).

`test/LifetimeTest.cpp` — suite `LifetimePendingPreDestroy` (use the file's existing `kernel` alias and helpers):
- runs the pending steps of two live blocks (two `SDL_CreateProperties()` IDs), the block registered later first, each block's steps newest first (record order in a `std::vector<int>`); a second call runs nothing.
- a step removed with `removePreDestroyStep` does not run; a block whose properties were destroyed (`SDL_DestroyProperties`) before the call has its steps discarded unrun; a block from before an `SDL_Quit` (stale session) has its steps discarded unrun.
- a block whose steps were already taken by `runPreDestroySteps()` runs nothing again; a step added to it afterwards runs in the next `runPendingPreDestroySteps()`.
- the registry holds no strong reference: add a step, keep a `std::weak_ptr` to the block, `SDL_DestroyProperties`, drop every `shared_ptr`, `kernel::runDeferredReleases()`, then `EXPECT_TRUE(weak.expired())`, and a following `runPendingPreDestroySteps()` does not crash.
- works with no subsystem initialized; a step that calls `addPreDestroyStep` on another block during the run does not deadlock.

`test/SubsystemTest.cpp` — suites `SubsystemTest` (fixture) and `SubsystemLifetime` (fixture):
- `SubsystemTest`: default `Subsystem` is empty (`false`, `flags() == 0`, `SDL_WasInit(0) == 0`); `Subsystem(0)` empty, no init; `Subsystem s(SDL_INIT_EVENTS)` → `true`, `flags() == SDL_INIT_EVENTS`, `SDL_WasInit(SDL_INIT_EVENTS) != 0`, and after it goes `SDL_WasInit(0) == 0`; copies share (copy, reset the original, still initialized; reset the copy → `SDL_WasInit(0) == 0`); copy assignment shares; move construction and move assignment leave the source empty and keep events up; `swap`; an invalid bit (e.g. `SDL_INIT_EVENTS | 0x40000000u`) → empty with a non-empty `SDL_GetError()` and nothing initialized; failure with the `"nonexistent"` video driver hint → `Subsystem(SDL_INIT_VIDEO)` empty, error non-empty, `SDL_WasInit(0) == 0`; `Subsystem::wasInit(SDL_INIT_EVENTS)` equals `SDL_WasInit(SDL_INIT_EVENTS)` before and after a hold; `static_assert(std::is_copy_constructible_v<Sdlx::Subsystem> && std::is_nothrow_move_constructible_v<Sdlx::Subsystem>)`.
- `SubsystemLifetime`: quit and re-initialize in one process — `Subsystem old(SDL_INIT_EVENTS); SDL_Quit();` → `old` is `false`, `flags() == 0`; a copy of `old` is also empty; `Subsystem fresh(SDL_INIT_EVENTS)` → `true`; `old.reset()` (and destroying the copy) leaves `SDL_WasInit(SDL_INIT_EVENTS) != 0`; `fresh.reset()` → `SDL_WasInit(0) == 0`. (The case "a hold alive when a `Library` ends" belongs to `LibraryLifetime`, since `Library` is built after `Subsystem`; `SubsystemTest.cpp` does not include `<Sdlx/Library.h>`.) A namespace-scope `Sdlx::Subsystem` assigned in a test and left stale is destroyed at process exit without crashing (as `LifetimeSubsystemHoldExit.StaticHoldSurvivesExit` does for `SubsystemHold`).

`test/LibraryTest.cpp` — suites `LibraryTest`, `LibraryLifetime`, `LibraryMetadata`, `LibraryMainThread` (fixtures):
- `LibraryTest`: `Library lib(SDL_INIT_EVENTS)` → `true`, `SDL_WasInit(SDL_INIT_EVENTS) != 0`; after it goes `SDL_WasInit(0) == 0`; default `Library lib;` → `true`, nothing initialized; failure (`"nonexistent"` video driver hint, `Library lib(SDL_INIT_VIDEO)` with nothing else initialized) → `false`, error non-empty, `SDL_WasInit(0) == 0`; a failed `Library` quits nothing when it goes (separate test: `Subsystem events(SDL_INIT_EVENTS)` first, then the hint and a failing `Library(SDL_INIT_VIDEO)` in an inner scope; after the scope `events` is still `true` and `SDL_WasInit(SDL_INIT_EVENTS) != 0`); `static_assert` that `Library` is not copy- or move-constructible nor copy- or move-assignable; a `Library(SDL_INIT_EVENTS)` keeps events up after a `Subsystem(SDL_INIT_EVENTS)` made under it is reset.
- `LibraryLifetime`: ending a `Library` quits SDL: a `Subsystem(SDL_INIT_EVENTS)` alive at the time is empty afterwards and `SDL_WasInit(0) == 0`; the session recorded inside is no longer current (`Sdlx::detail::isCurrentSession`); SDL initializes again afterwards (a new `Library`/`Subsystem` works). A stale `Library` quits nothing: `std::optional<Library> lib; lib.emplace(SDL_INIT_EVENTS); SDL_Quit();` → `*lib` is `false`; `Subsystem fresh(SDL_INIT_EVENTS); lib.reset();` → `SDL_WasInit(SDL_INIT_EVENTS) != 0`. Nested `Library` objects: ending the inner one makes the outer one `false` and the outer's end quits nothing in a later session. Pending pre-destroy steps run before `SDL_Quit`: with a `Library(SDL_INIT_EVENTS)` alive, `getObjectState(SDL_CreateProperties())` + `addPreDestroyStep` recording that it ran and `SDL_WasInit(SDL_INIT_EVENTS) != 0` at that moment; after the `Library` goes, it ran once, SDL was still initialized during it, and the block is not `alive()`. A step on a block whose properties were destroyed before the `Library` ends does not run. A step removed before the end does not run.
- `LibraryMetadata` (no `Library` needed): `setAppMetadata("Sdlx Test", "1.2.3", "org.sdlx.test")` → `true`, and `getAppMetadataProperty` of NAME, VERSION, IDENTIFIER return them (NAME and IDENTIFIER can be overridden by the environment variables `SDL_APP_NAME`/`SDL_APP_ID`; assume they are unset); `setAppMetadataProperty(SDL_PROP_APP_METADATA_CREATOR_STRING, "Creator")` → `true` and read back; `setAppMetadataProperty(..., nullptr)` clears it (`""`); `getAppMetadataProperty(SDL_PROP_APP_METADATA_TYPE_STRING)` with nothing set → `"application"`; unknown name `"Sdlx.bogus"` → set `false`, get `""`, error non-empty; `nullptr` name → set `false`, get `""`, error non-empty, no crash; after `SDL_Quit()` a VERSION set before reads `""`.
- `LibraryMainThread`: with `Library lib(SDL_INIT_EVENTS)` on the test thread, `Library::isMainThread()` is `true` there and `false` from a `std::thread`. `runOnMainThread` on the main thread runs the callable before returning (`true`), for `waitComplete` `false` and `true`; empty `std::function` → `false`, error non-empty. From a `std::thread` with `waitComplete == false`: returns `true`, the callable has not run when the thread is joined, then one `SDL_PumpEvents()` on the test thread runs it on the test thread (record `std::this_thread::get_id()`). From a `std::thread` with `waitComplete == true`: the test thread loops `SDL_PumpEvents(); SDL_Delay(1);` until the call returned (deadline 5 s, then fail), the result is `true` and the callable ran on the test thread. With no subsystem initialized (no `Library`), a call from a `std::thread` runs synchronously on that thread and returns `true` (fact S5). A callable's captured `std::shared_ptr` token expires after the call (record deleted).
- every test leaves SDL fully quit; no test depends on another's order; the executables pass both under `ctest` (one process per test) and as one process.

### Required documentation (verbatim; apply exactly, change nothing else in these files)
Each block is fenced with four backticks; fence lines are not part of the text; single backticks inside are literal Markdown code-span backticks; every space and blank line inside a block is significant. Locate edits by their quoted anchor text, not by line number. Never run a formatter on these files.

DOC-R1 — `README.md` § Status: insert block R1 as the FIRST bullet of the list, i.e. directly after the line `Sdlx is early in its SDL3 port. What exists today:` and its following blank line, before the line starting `- Image loading, with optional color keying`.
````text
- SDL initialization and shutdown: `Library`, a scope that calls `SDL_Init` and then `SDL_Quit`, with static functions
  for app metadata and the main thread, and `Subsystem`, a copyable hold that keeps SDL subsystems up until its last
  copy goes.
````

DOC-R2 — `README.md` § Status: insert block R2, then one blank line, directly before the line `## Requirements` (so it follows the paragraph ending ``Sdlx::Surface image(Sdlx::loadSurface("image.png"));`.`` and its blank line).
````text
Keep a `Library` or a `Subsystem` alive for as long as the application uses SDL. A subsystem quits when the last hold
on it goes, so once wrappers hold the subsystems they need (video for a `Window`), a subsystem such as video would
otherwise quit with its last object and initialize again with the next. Holds made before a `Library` ends, or before
any `SDL_Quit`, read as empty afterwards and quit nothing.
````

DOC-C1 — `CLAUDE.md` line 5 (the paragraph starting `Sdlx is a C++17 library wrapping SDL3`): replace the exact text `` `GPURenderState` and `GLContext` are the only RAII wrappers so far`` with `` `GPURenderState`, `GLContext`, `Library` and `Subsystem` are the only RAII wrappers so far``. Nothing else on the line changes.

DOC-C2 — `CLAUDE.md` § Things that aren't obvious: insert block C2 as ONE new line directly after the line starting `- **Lifetime kernel (`Lifetime.h`, `Sdlx::detail`):**` and before the line starting `- **Memory and callback helpers (`Memory.h`):**`. Every `CLAUDE.md` bullet is one unwrapped line; the file goes from 57 to 58 lines.
````text
- **`Library` and `Subsystem` (`SDL_init.h`):** `Subsystem(flags)` is a copyable `SubsystemHold`: copies share the kernel's single `SDL_InitSubSystem` per flag, the subsystem quits when the last hold goes, and `Subsystem::wasInit` wraps `SDL_WasInit`. `Library(flags)` calls `SDL_Init` itself (one count per flag outside the kernel, cleared by `SDL_Quit`) and is neither copyable nor movable; its destructor calls `runPendingPreDestroySteps` (the kernel's weak registry of state blocks with pending steps, newest-registered first), then `SDL_Quit`. A `Library` or `Subsystem` from an earlier session reads as empty and quits nothing, so it never takes down a later session, and ending any `Library` quits SDL under every other one. A subsystem quits with its last hold, so once a wrapper holds the subsystem it needs (video for a window), applications keep a `Library` or `Subsystem` at application scope, or video quits with the last window. App metadata lives in SDL's global properties, so `SDL_Quit` erases it; the metadata property functions reject a null name themselves, because an SDL built with `SDL_DISABLE_INVALID_PARAMS` would dereference it. `runOnMainThread` passes a `OneShotCallback`: SDL runs it at once on the main thread or when events are not initialized; a callable queued without waiting that events quit discards leaks deliberately, and one queued with `waitComplete` is destroyed uncalled when SDL cancels it (it returns `false`). `isMainThread` is true on every thread until something records a main thread, so its tests initialize events first.
````

DOC-D1 — `DEVELOPMENT.md` § Architecture: insert block D1 directly before the line starting `- **Lifetime kernel** (`Lifetime.h`):` (after the last line of the `**Window**` bullet).
````text
- **Library** (`Library.h`): a scope over SDL's initialization, neither copyable nor movable. The constructor calls
  `SDL_Init`; the destructor runs every pending pre-destroy step, then `SDL_Quit`, after which every `Subsystem` and
  kernel object of that session reads as empty. Static functions wrap the app metadata, `SDL_IsMainThread` and
  `SDL_RunOnMainThread`.
- **Subsystem** (`Subsystem.h`): a copyable share of the lifetime kernel's hold on SDL subsystems. A subsystem quits
  when the last hold on it goes, so an application keeps a `Library` or a `Subsystem` at application scope, which
  keeps video, for example, from quitting with its last window.
````

DOC-D2 — `DEVELOPMENT.md` § Wrapper design → `### Lifetime kernel`: insert block D2 directly after the line `  `getObjectState` call it.` (the last line of the `runDeferredReleases()` bullet) and before the blank line that precedes `### Kernel rules`.
````text
- `runPendingPreDestroySteps()` runs the pre-destroy steps still pending on every live object of the current
  session, the most recently registered object first, and discards those of dead objects. `Library` calls it before
  `SDL_Quit`, so the steps run while SDL is intact.
````

## Constraints
- files this milestone may change (outside `implementation-artifacts/`): `include/Sdlx/Lifetime.h`, `src/Lifetime.cpp`, `test/LifetimeTest.cpp`, `include/Sdlx/Subsystem.h`, `src/Subsystem.cpp`, `test/SubsystemTest.cpp`, `include/Sdlx/Library.h`, `src/Library.cpp`, `test/LibraryTest.cpp`, `CMakeLists.txt` (only the four list entries), `README.md`, `CLAUDE.md`, `DEVELOPMENT.md` (only the DOC blocks). Nothing else: not `docs/`, `tools/`, `test/CMakeLists.txt`, `CMakePresets.json`, `.github/`, `Doxyfile.in`, `cmake/`, any other header/source/test.
- API names, signatures and behavior are exactly as in § Required API contract and § Required kernel change; private helpers and extra members are allowed. A contract item found to be wrong or unsatisfiable (e.g., SDL behaves differently from a fact above) is a brief defect: report it (`status: fail` with the evidence), never work around it. An SDL behavior that contradicts the design reference is a finding: stop and report it.
- the existing kernel API and every existing test keep working unchanged (no existing test edited to pass, weakened or deleted).
- both gates pass at the end of the milestone; the Windows gate passes at the end of every phase. Warnings are errors on MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic`; every public header compiles on its own.
- GATE RULE: `bash tools/build-and-test.sh` and `bash tools/check-linux.sh` always run in the FOREGROUND (never `run_in_background`), never concurrently with each other or with any other build. Steps that compile must not run concurrently with each other (chain them with `depends_on`); only steps that build nothing (documentation) may run beside a compiling step.
- `MSBUILDDISABLENODEREUSE=1` for every Windows build.
- `project(Sdlx VERSION 0.1.0 ...)` unchanged; `cmake_minimum_required(VERSION 3.24...4.5)` unchanged.
- `DEVELOPMENT.md` never records progress, milestones, plans, or what is implemented or missing; its lines stay within 120 columns (exactly one pre-existing longer line remains). `CLAUDE.md` bullets stay single lines.
- never run a formatter or auto-fixer on Markdown or CMake files; clang-format on the C++ files only, optional.
- git: commits only on the working branch through the pipeline; no push; no `sudo`; never edit anything under `build/` or fetched dependency sources.

## Assumptions
- Milestones 1-4 are merged on this branch: the tools work as documented; the kernel and helper APIs are as described in § Context; the baseline is green (613 tests pass on Windows and in WSL at the starting commit), so a gate failure is a regression from this milestone's changes.
- The environment variables `SDL_APP_NAME`, `SDL_APP_ID` and `SDL_VIDEO_DRIVER` are unset on both hosts (they would override the metadata and video-driver tests).
- gtest runs each test body on the process's main thread, which is the thread the test initializes events on.
- No wrapper registers pre-destroy steps yet (windows and GPU claims do from Milestones 8 and 12); `runPendingPreDestroySteps` is proven with plain `SDL_CreateProperties()` blocks.
- The README/CLAUDE.md wording "once wrappers hold the subsystems they need" describes the design that Milestones 8, 10 and 12 complete; no existing wrapper takes a subsystem hold today.

## Out of scope
- retrofitting any existing wrapper (taking subsystem holds in `Window`, `Cursor`, `GLContext`, `GPUDevice`, session checks in `Surface`, etc.): later milestones.
- `Properties` (Milestone 6), hints, logging, `eventLoop` changes, `SDL_SetMainReady`/`SDL_main` handling, app callbacks (`SDL_AppInit` etc.).
- changing `docs/sdl-exclusions.txt`, the tools, `CMakePresets.json`, CI workflows, `Doxyfile.in`, the version; releases; pushing.
- clang-format, clang-tidy and Doxygen as gates.

## Definition of Done (project)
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
# Library tests exist and pass
cmd: ctest --test-dir build -C Release -R '^Library' --no-tests=error
expect: exit 0
# Subsystem tests exist and pass
cmd: ctest --test-dir build -C Release -R '^Subsystem' --no-tests=error
expect: exit 0
# Pending pre-destroy step tests exist and pass
cmd: ctest --test-dir build -C Release -R '^LifetimePendingPreDestroy' --no-tests=error
expect: exit 0
# Every Library suite exists
cmd: for s in LibraryTest LibraryLifetime LibraryMetadata LibraryMainThread; do ctest --test-dir build -C Release -N -R "^$s\." | grep -q 'Total Tests: [1-9]' || { echo "missing $s"; exit 1; }; done
expect: exit 0
# Every Subsystem suite exists
cmd: for s in SubsystemTest SubsystemLifetime; do ctest --test-dir build -C Release -N -R "^$s\." | grep -q 'Total Tests: [1-9]' || { echo "missing $s"; exit 1; }; done
expect: exit 0
# Headers are listed and documented
cmd: grep -q 'Library\.h' CMakeLists.txt && grep -q 'Subsystem\.h' CMakeLists.txt && grep -q 'Subsystem' README.md && grep -q 'Subsystem' CLAUDE.md
expect: exit 0
# Sources are listed
cmd: grep -q 'src/Library\.cpp' CMakeLists.txt && grep -q 'src/Subsystem\.cpp' CMakeLists.txt
expect: exit 0
# The SDL_init.h functions are called in real code of the new classes
cmd: cat include/Sdlx/Library.h include/Sdlx/Subsystem.h src/Library.cpp src/Subsystem.cpp | grep -v '^[[:space:]]*//' | grep -oE 'SDL_(Init|Quit|WasInit|IsMainThread|RunOnMainThread|SetAppMetadata|SetAppMetadataProperty|GetAppMetadataProperty)\(' | sort -u | wc -l
expect: 8
# Library is neither copyable nor movable
cmd: grep -Eq 'Library\(Library const &\) *= *delete' include/Sdlx/Library.h && grep -Eq 'Library\(Library &&\) *= *delete' include/Sdlx/Library.h
expect: exit 0
# Subsystem is copyable
cmd: ! grep -Eq 'Subsystem\(Subsystem const &[a-z ]*\) *= *delete' include/Sdlx/Subsystem.h
expect: exit 0
# runOnMainThread takes a std::function
cmd: grep -Eq 'static +bool +runOnMainThread\(std::function<void\(\)>' include/Sdlx/Library.h
expect: exit 0
# The kernel declares runPendingPreDestroySteps
cmd: grep -Eq 'void +runPendingPreDestroySteps\(\) +noexcept' include/Sdlx/Lifetime.h
expect: exit 0
# README documents both classes and the application-scope rule
cmd: grep -q '`Library`, a scope that calls `SDL_Init`' README.md && grep -q 'Keep a `Library` or a `Subsystem` alive' README.md
expect: exit 0
# CLAUDE.md lists the classes and has the new bullet
cmd: grep -q '`GLContext`, `Library` and `Subsystem` are the only RAII wrappers' CLAUDE.md && grep -c '^- \*\*`Library` and `Subsystem` (`SDL_init.h`):\*\*' CLAUDE.md
expect: 1
# CLAUDE.md gained exactly one line
cmd: tr -d '\r' < CLAUDE.md | wc -l
expect: 58
# DEVELOPMENT.md has the component lines and the kernel function
cmd: grep -q '^- \*\*Library\*\* (`Library.h`)' DEVELOPMENT.md && grep -q '^- \*\*Subsystem\*\* (`Subsystem.h`)' DEVELOPMENT.md && grep -q '^- `runPendingPreDestroySteps()`' DEVELOPMENT.md
expect: exit 0
# DEVELOPMENT.md lines fit in 120 columns, except the one long line already there
cmd: tr -d '\r' < DEVELOPMENT.md | awk 'length > 120' | wc -l
expect: 1
# DEVELOPMENT.md records no progress in the new text
cmd: sed -n '/^- \*\*Library\*\* /,/^- \*\*Lifetime kernel\*\* /p;/^- `runPendingPreDestroySteps()`/,/^### Kernel rules/p' DEVELOPMENT.md | grep -iE 'milestone|not yet|so far|today|planned|retrofit|will be' | wc -l
expect: 0
# Only the scoped files changed outside the artifacts
cmd: git diff --name-only 150e6a42b6e4cf69edfb777a7dd6190121f2383c HEAD -- . ':(exclude)implementation-artifacts' | LC_ALL=C sort | paste -sd, -
expect: CLAUDE.md,CMakeLists.txt,DEVELOPMENT.md,README.md,include/Sdlx/Library.h,include/Sdlx/Lifetime.h,include/Sdlx/Subsystem.h,src/Library.cpp,src/Lifetime.cpp,src/Subsystem.cpp,test/LibraryTest.cpp,test/LifetimeTest.cpp,test/SubsystemTest.cpp
# The exclusions file is unchanged
cmd: git diff --quiet 150e6a42b6e4cf69edfb777a7dd6190121f2383c HEAD -- docs/sdl-exclusions.txt
expect: exit 0
# The working tree matches what is committed
cmd: git diff --quiet HEAD -- include src test CMakeLists.txt README.md CLAUDE.md DEVELOPMENT.md
expect: exit 0
# The version is unchanged
cmd: grep -c 'VERSION 0.1.0' CMakeLists.txt
expect: 1
```
