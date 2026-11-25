# implementation-m3 — Brief

## Goal
Milestone 3 (Memory and callback helpers, design reference item 0.2) of the Sdlx implementation project: give every later wrapper one set of tools for SDL-allocated memory and for C++ callables behind SDL's C callbacks — `SdlPtr<T>` (a `std::unique_ptr` that frees with `SDL_free`), helpers that copy an SDL-allocated string or array into `std::string`/`std::vector` and free the original, and two callback records with `noexcept` trampolines (a registration that lives until unregistered; a one-shot that deletes itself when SDL calls back) — in `include/Sdlx/Memory.h` + `src/Memory.cpp`, tested by `test/MemoryTest.cpp` without initializing any SDL subsystem.

## Context

### Repository
- product: Sdlx, a C++17 static library wrapping SDL3 (namespace `Sdlx`). Primary checkout: `C:/Users/John/Projects/Sdlx` (Git Bash `/c/Users/John/Projects/Sdlx`; WSL `/mnt/c/Users/John/Projects/Sdlx`).
- working branch: `milestone/3-memory-callback-helpers`, starting commit `033ed12c501b855eb8d2dba76c58e5fd3bddb4fa`. Integration branch `develop`; remote default `master`. Nothing is pushed.
- layout: `include/Sdlx/*.h` public headers (25 at start, incl. `Lifetime.h`); `src/*.cpp` (25); `test/*.cpp` (25; each becomes executable `Sdlx_<filename>`); `test/GPUTestShaders.h`; `cmake/SdlxConfig.cmake.in`; `tools/` (`build-and-test.sh`, `check-linux.sh`, `SdlCoverage.cmake`); `docs/` (design reference, `sdl-exclusions.txt`); `implementation-artifacts/` (pipeline artifacts); `CMakeLists.txt`; `CMakePresets.json`; `CLAUDE.md`; `DEVELOPMENT.md`; `README.md`.
- at the start: `include/Sdlx/Memory.h`, `src/Memory.cpp`, `test/MemoryTest.cpp` do not exist. `ctest --test-dir build -C Release -N` reports `Total Tests: 571`; none match `^Memory`.
- Milestone 2 delivered the lifetime kernel `include/Sdlx/Lifetime.h` / `src/Lifetime.cpp` (`Sdlx::detail`: `currentSession`, `ObjectState`, `SubsystemHold`, `Shared<T>`). This milestone does NOT use or change it; copy its look (layout, Doxygen style, `noexcept` + `SDL_OutOfMemory()` error handling, never-destroyed statics).
- existing classes (NOT changed by this milestone): `Surface`, `Palette`, `Texture`, `Window`, `Renderer`, `Cursor`, `GLContext`, `GPUDevice`, `GPUFence`, `GPURenderState`, GPU resources, GPU passes, `GPUCommandBuffer`, `Event`, helpers in `Sdlx.h`, `Sprite.h`, the kernel in `Lifetime.h`.

### CMake facts
- `CMakeLists.txt` lists every public header in `set(PUBLIC_HEADERS ...)` (lines ~143-169 at the starting commit, one `    include/Sdlx/X.h` per line, alphabetical around `Lifetime.h`) and every source in `set(SOURCES ...)` (lines ~171-197, one `    src/X.cpp` per line). Add `    include/Sdlx/Memory.h` directly after `    include/Sdlx/Lifetime.h`, and `    src/Memory.cpp` directly after `    src/Lifetime.cpp`. Line numbers shift with edits: locate the lists by their `set(` lines. `PUBLIC_HEADERS` is the installed header file set and the set `Sdlx_verify_interface_header_sets` compiles one header at a time.
- private include path `include/Sdlx` (library sources only); public include path `include` (consumers and tests use `<Sdlx/Memory.h>`).
- `test/CMakeLists.txt` collects `test/*.cpp` with `file(GLOB SOURCES "*.cpp")` WITHOUT `CONFIGURE_DEPENDS`: a new test file is seen only when CMake re-runs. A fresh build tree sees it; an existing tree re-runs CMake by itself at the next build because `CMakeLists.txt` changed (the two list entries).
- tests are registered with `gtest_discover_tests`: each GoogleTest test is a separate CTest test named `<Suite>.<Test>`, run in its own process. Discovery runs the test executable (`--gtest_list_tests`) right after it is built, so the test file must make NO SDL call during static initialization (namespace-scope initializers, static constructors).
- test executables link `Sdlx::Sdlx`, `GTest::gtest`, `GTest::gtest_main` (no `main` in test files); C++17, no extensions; GoogleTest `v1.18.0` (death tests and `GTEST_FLAG_SET` available). SDL3 is built static (`SDL_STATIC=ON`); no DLLs.
- warnings: MSVC `/W4`, GCC `-Wall -Wextra -Wpedantic`; the gate trees build library AND tests with warnings as errors. Frequent GCC-only failures: unused parameters (omit the name), signed/unsigned comparison (`EXPECT_EQ(v.size(), 3u)`, not `3`), missing field initializers, extra `;` after a function body or namespace (`-Wpedantic`), unused variables/functions, `-Wterminate` on a `throw` written directly inside a `noexcept` function (throw only from a lambda/function that is not `noexcept`).
- every public header must compile on its own (`Sdlx_verify_interface_header_sets`): `Memory.h` includes everything it uses (`<SDL3/SDL.h>`, `<cstddef>`, `<cstdint>`, `<functional>`, `<memory>`, `<new>`, `<string>`, `<type_traits>`, `<utility>`, `<vector>`, ...).
- name hazard: on Windows (case-insensitive filesystem) `include/Sdlx/Memory.h` would satisfy an `#include <memory.h>` made while compiling Sdlx's own sources (private include path `include/Sdlx`). Checked at the starting commit: no header Sdlx's sources reach includes `<memory.h>` (only the Windows SDK's `um/RpcProxy.h` and MSVC's `__msvc_all_public_headers.hpp` do, neither used). Never write `#include <memory.h>`; use `<memory>`/`<cstring>`. `<memory>` (no `.h`) is a different file and is safe.

### Commands (Git Bash, from a checkout or worktree root)
- full gate, primary checkout: `MSBUILDDISABLENODEREUSE=1 bash tools/build-and-test.sh` — configures `build/` with preset `ci` if its cache lacks the CI settings (it has them), builds Release, builds `Sdlx_verify_interface_header_sets`, runs every test with `ctest --output-on-failure --no-tests=error`. Exit 0 only if all pass.
- Linux gate: `bash tools/check-linux.sh` — builds and tests the checkout containing the script inside WSL distro `Ubuntu` (preset `ci-linux`, headless, g++ 11.4, build tree `~/sdlx-wsl/build/<checkout name>-<hash>`, dependency cache `~/sdlx-wsl/deps`, no network once cached). Exit 0 only if build, header verification and tests pass.
- worker build tree (a worktree has no build tree): full form `MSBUILDDISABLENODEREUSE=1 bash tools/build-and-test.sh C:/Users/John/sb/m3-<step id>` (reuses the primary checkout's `build/_deps` sources, no network; builds SDL3 from source — minutes — plus all test executables, then runs every test). Targeted form, cheaper in time and memory, run from the worktree root:
  ```sh
  B=C:/Users/John/sb/m3-<step id>
  D=C:/Users/John/Projects/Sdlx/build/_deps
  cmake --preset ci -B "$B" -DFETCHCONTENT_SOURCE_DIR_SDL3=$D/sdl3-src -DFETCHCONTENT_SOURCE_DIR_SDL3_IMAGE=$D/sdl3_image-src -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=$D/googletest-src
  MSBUILDDISABLENODEREUSE=1 cmake --build "$B" --config Release --parallel 8 --target Sdlx_MemoryTest
  MSBUILDDISABLENODEREUSE=1 cmake --build "$B" --config Release --parallel 8 --target Sdlx_verify_interface_header_sets
  ctest --test-dir "$B" -C Release -R '^Memory' --output-on-failure --no-tests=error
  "$B/test/Release/Sdlx_MemoryTest.exe" --gtest_brief=1
  ```
  An existing tree is reused by re-running only the build/test lines. `cmake --preset` must run with the worktree root as current directory.
- one test: `ctest --test-dir <tree> -C Release -R '^Suite\.Name$'`, or `<tree>/test/Release/Sdlx_MemoryTest.exe --gtest_filter=Suite.Name`.
- whole executable as ONE process (all tests share one process): `<tree>/test/Release/Sdlx_MemoryTest.exe --gtest_brief=1`.
- clang-format (Microsoft style, 120 columns, `.clang-format`) is not on PATH; optional for C++ files only: `"/c/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/x64/bin/clang-format.exe" -i <file>`. Never run it on Markdown.
- Doxygen 1.18.0 is on PATH but is not a gate in this milestone.

### Host environment
- Windows 11, Git Bash; 16 cores, 15.7 GB RAM (often ~5 GB free); WSL2 `Ubuntu` 22.04 with ~7 GB. `core.autocrlf=true` (working-tree text files may be CRLF); `.gitattributes` forces LF only for `*.sh`.
- memory hazard (observed in milestone 1): a full rebuild plus the WSL build at the same time exhausted memory and the harness killed the run. Never run two compile-heavy processes at once (two worker builds, a worker build and a gate, Windows and WSL builds overlapping). `MSBUILDDISABLENODEREUSE=1` makes MSBuild worker nodes exit after each build.
- worker worktrees: `C:/Users/John/Projects/worktrees/implementation-m3-<step id>`; worker build trees: `C:/Users/John/sb/m3-<step id>` (short path, outside the worktree; a long path breaks the SDL3_image clone). Never write under the primary checkout's `build/` from a worker.

### Conventions (from CLAUDE.md, restated: workers do not see it)
- files: `include/Sdlx/Memory.h`, `src/Memory.cpp`, `test/MemoryTest.cpp`. The source includes the header by bare name (`#include "Memory.h"`); tests use `#include <Sdlx/Memory.h>`.
- layout: `#pragma once`; Microsoft brace style (braces on their own lines), 4-space indent, access specifiers indented 2 (`  public:`), 120 columns. Copy the look of `include/Sdlx/Lifetime.h` and `src/Lifetime.cpp`.
- naming: types PascalCase; functions and member functions camelCase; member variables camelCase with `_` suffix (`key_`), never `m_`; file-scope variables `g_` prefix; function- and class-scope statics `s_` prefix; `constexpr` constants, macros and enum values UPPER_SNAKE_CASE.
- Doxygen: every declaration in a public header gets a `//!` comment; every parameter gets `@param` (style `//! @param<TAB>name<TAB>description`), every template parameter `@tparam`, return values `@return`. Document every member of every documented class (private members too, as `Lifetime.h` does with `//!<`). Doxygen must have zero warnings (checked by CI at project end).
- errors: no exceptions cross the API. Functions return a sentinel (`nullptr`, empty object, empty container) and the reason is in `SDL_GetError()`. Every function in this milestone is `noexcept`; allocation failure (`std::bad_alloc` caught inside) is reported with `SDL_OutOfMemory()` and a sentinel, never thrown.
- callbacks (project rule): `std::function` behind a `noexcept` trampoline; a callable that throws terminates the program (an exception cannot cross SDL's C frames; `noexcept` makes the runtime call `std::terminate`); a callable is never deleted while SDL may still call it. Wrapper Doxygen names the thread each callback runs on (the records here run on whatever thread SDL calls from).
- returned memory (project rule): never a raw pointer the caller must free; strings as `std::string`, short lists as `std::vector`, large buffers as `SdlPtr<T>`.
- SDL3 only; never SDL 1.2/2 names.

### SDL facts (SDL `release-3.4.20`, sources under `C:/Users/John/Projects/Sdlx/build/_deps/sdl3-src/`; line numbers are of that pinned source and must be re-verified there, not trusted)
- M1 SDL returns memory the caller must free as a NON-const pointer and memory it keeps as a const pointer: of the 48 declarations whose docs say to free with `SDL_free`, none returns a const pointer (checked in `include/SDL3/*.h`). Shapes among them: `char *` string (`SDL_GetClipboardText`, `SDL_GetPrefPath`, `SDL_GetGamepadMapping`); `T *` + `int *count` (`SDL_GetDisplays`, `SDL_GetJoysticks`, `SDL_GetAudioPlaybackDevices`, `SDL_GetAudioDeviceChannelMap`, `SDL_GetWindows` → `SDL_Window **`, `SDL_GetSurfaceImages` → `SDL_Surface **`); `T **` + `int *count` where the pointers point into the same single allocation (`SDL_GetFullscreenDisplayModes` → `SDL_DisplayMode **`, `SDL_GetGamepadBindings`, `SDL_GetCameraSupportedFormats`, `SDL_GetTouchFingers`, `SDL_GetPreferredLocales` → `SDL_Locale **` whose `char const *` fields also point into that allocation); `char **` + count (`SDL_GetGamepadMappings(int *)`, `SDL_GlobDirectory(..., int *)`, `SDL_GetClipboardMimeTypes(size_t *)`); `char **` NULL-terminated, no count (`SDL_GetEnvironmentVariables`); `void *` + `size_t *` (`SDL_LoadFile`, `SDL_GetClipboardData`, `SDL_GetWindowICCProfile`). One `SDL_free` frees each.
- M2 allocation counting is compiled out: `SDL_GetNumAllocations()` returns -1 (`src/stdlib/SDL_malloc.c` ~line 6442; `SDL_TRACK_ALLOCATION_COUNT` is not defined). To observe `SDL_free` in tests, save the current functions with `SDL_GetMemoryFunctions(&m, &c, &r, &f)` and install `SDL_SetMemoryFunctions(m, c, r, recordingFree)`, where `void SDLCALL recordingFree(void *mem)` records `mem` (a mutex-guarded `std::vector<void *>`; `std::vector` allocates with `operator new`, not SDL) and then calls the saved `f(mem)`. This is safe at any time, although SDL's docs warn against changing allocators after allocations, because every allocation was made by `m`/`c`/`r` and is still freed by `f`. Restore the saved four functions afterwards. `SDL_SetMemoryFunctions`/`SDL_GetMemoryFunctions` need no `SDL_Init`. `SDL_malloc` works without `SDL_Init`.
- M3 callback typedefs (`include/SDL3/`), userdata first in each: `SDL_TimerCallback` = `Uint32 (SDLCALL *)(void *userdata, SDL_TimerID timerID, Uint32 interval)`; `SDL_NSTimerCallback` = `Uint64 (SDLCALL *)(void *, SDL_TimerID, Uint64)`; `SDL_EventFilter` = `bool (SDLCALL *)(void *userdata, SDL_Event *event)`; `SDL_AudioStreamCallback` = `void (SDLCALL *)(void *userdata, SDL_AudioStream *stream, int additional_amount, int total_amount)`; `SDL_MainThreadCallback` = `void (SDLCALL *)(void *userdata)`. Exception: `SDL_HitTest` = `SDL_HitTestResult (SDLCALL *)(SDL_Window *win, const SDL_Point *area, void *data)` takes userdata LAST (a later wrapper writes its own small trampoline that calls the record's `invoke`). C++17: a pointer to a `noexcept` function converts implicitly to the matching non-`noexcept` pointer type, so `&Record::trampoline` can be passed where SDL wants its typedef.
- M4 timers (`src/timer/SDL_timer.c`): `SDL_AddTimer` works without `SDL_Init` (it starts SDL's timer thread lazily, `SDL_CreateTimer` → `SDL_InitTimers`, ~line 309); the callback runs on SDL's timer thread and can run before `SDL_AddTimer` returns; returning 0 ends the timer. `SDL_RemoveTimer` (~line 371) only sets the timer's `canceled` flag; the timer thread checks the flag (~line 162) and then calls the callback without a lock, so a call can be in progress, or can START, after `SDL_RemoveTimer` has returned. `SDL_Quit` stops timers (`SDL_QuitTimers`, `SDL.c` ~line 724).
- M5 `SDL_RunOnMainThread(callback, userdata, wait_complete)` (`src/events/SDL_events.c` ~line 1405): if called on the main thread OR the events subsystem is not initialized, it calls `callback(userdata)` synchronously and returns `true`. Otherwise it queues the callback; on queue failure it returns `false` without calling; queued callbacks still pending at events quit are discarded uncalled (`SDL_QuitMainThreadCallbacks` ~line 1346; with `wait_complete` the waiter gets `false`, "Callback canceled"). So a one-shot SDL accepted may never be called: the record then leaks, which is the accepted cost of never deleting a callable SDL may still call.
- M6 event watches and filters, audio stream callbacks: SDL compares `(callback, userdata)` pairs when removing a watch, so a unique userdata per registration keeps removal exact. Audio stream get/put callbacks run on the audio device thread. These consumers are LATER milestones (17, 18, 22); this milestone only makes the records they will use.

### Design (design reference §2.4, §3 item 0.2)
- returned memory: strings as `std::string`, short lists as `std::vector`, large buffers as `SdlPtr<T>`.
- callbacks: `std::function`s behind `noexcept` trampolines; a callable that throws terminates the program; a callable is never deleted while SDL may still call it: registrations unregister first, one-shot records delete themselves when SDL calls back.
- registration design: SDL is given a registry KEY as userdata, not a pointer to the callable. A trampoline looks the key up under the registry lock and copies a `std::shared_ptr` to the callable, releases the lock, then calls. Unregistering removes the key and never waits; a call in progress keeps the callable alive through its own copy; a call that starts after unregistering finds no key and does nothing. This covers `SDL_RemoveTimer`'s race (M4) and self-unregistration from inside the callback (no deadlock, no waiting), and keys are never reused, so a stale key can never reach another callable.

### Required API contract (`include/Sdlx/Memory.h`; names below are fixed — Milestones 4+ and the gates use them; private helpers and extra members are allowed)
Header layout: `#pragma once`, includes, then a block `namespace Sdlx` (lines `namespace Sdlx` / `{` ... `} // namespace Sdlx`) holding `SdlDeleter` and `SdlPtr`, then a block `namespace Sdlx::detail` (C++17 nested form, at the start of a line) holding everything else. Non-template definitions go in `src/Memory.cpp`.

`namespace Sdlx` (public API):
- `struct SdlDeleter { void operator()(void *pointer) const noexcept; };` — calls `SDL_free(pointer)` (may be defined inline in the header). It takes `void *`, not `void const *`, so a const pointer (memory SDL keeps, M1) cannot be freed through it: `std::is_invocable_v<SdlDeleter, int const *>` is `false`, `std::is_invocable_v<SdlDeleter, int *>` is `true`.
- `template <typename T> using SdlPtr = std::unique_ptr<T, SdlDeleter>;` — works for an object type (`SdlPtr<int>`), an array type (`SdlPtr<int[]>`, `SdlPtr<char[]>`), and `SdlPtr<void>` (for `SDL_LoadFile`-style `void *` buffers); `sizeof(SdlPtr<int>) == sizeof(int *)` (empty deleter).

`namespace Sdlx::detail` — copy helpers (each copies, then frees the original with exactly one `SDL_free`, also when the copy fails or yields nothing; on `std::bad_alloc` it returns an empty result after `SDL_OutOfMemory()`):
- `std::string takeString(char *text) noexcept;` — `nullptr` → `""`, no SDL call. Parameter is `char *` (not `char const *`): `std::is_invocable_v<decltype(&takeString), char const *>` is `false`.
- `template <typename T, typename Count> std::vector<T> takeArray(T *items, Count const &count) noexcept;` — copies `items[0..count)`. `Count` is any integral type (`int` for `int *count` APIs, `std::size_t` for `size_t *` APIs). `items == nullptr` or `count <= 0` → empty vector (a non-null `items` is still freed). `T` must not be const, enforced SFINAE-friendly (e.g. `typename = std::enable_if_t<!std::is_const_v<T> && std::is_integral_v<Count>>`), so a const pointer does not match. COUNT IS TAKEN BY REFERENCE ON PURPOSE: in `takeArray(SDL_GetDisplays(&count), count)` the argument evaluation order is unspecified (MSVC evaluates right to left), so a by-value `count` could be read before SDL writes it; a reference is read inside the body, after every argument has been evaluated. Doxygen states this.
- `template <typename T, typename Count, typename Convert> auto takeArray(T *items, Count const &count, Convert convert) noexcept -> std::vector<std::decay_t<std::invoke_result_t<Convert &, T &>>>;` — same rules; element `i` of the result is `convert(items[i])`. Used for pointer arrays into one allocation (`SDL_DisplayMode **` with `[](SDL_DisplayMode *mode) { return *mode; }`) and for structs whose pointers must be deep-copied before the free. `convert` must not throw anything but `std::bad_alloc` (anything else terminates, since the function is `noexcept`). Doxygen notes that a plain copy is shallow: a struct whose pointers point into the freed allocation (`SDL_Locale`) needs a converter that copies what they point to.
- `template <typename Count> std::vector<std::string> takeStrings(char **items, Count const &count) noexcept;` — copies `count` strings; a null entry becomes `""`; same `count` rules and reasoning as `takeArray`.
- `std::vector<std::string> takeStrings(char **items) noexcept;` — NULL-terminated form (`SDL_GetEnvironmentVariables`): copies entries up to the first null; `nullptr` → empty, no SDL call.

`namespace Sdlx::detail` — callback registry (non-template, defined in `src/Memory.cpp`):
- `void *registerCallback(std::shared_ptr<void> callable) noexcept;` — stores `callable` under a new key and returns the key: non-null, unique, never reused in the process (from a counter starting at 1, e.g. `reinterpret_cast<void *>(static_cast<std::uintptr_t>(n))`). `callable == nullptr` → returns `nullptr`, `SDL_InvalidParamError("callable")`. Allocation failure → `nullptr`, `SDL_OutOfMemory()`.
- `std::shared_ptr<void> findCallback(void *key) noexcept;` — a copy of the stored callable, or `nullptr` if `key` is not registered (incl. `nullptr`, unregistered or never-issued keys). Makes no SDL call and sets no error.
- `bool unregisterCallback(void *key) noexcept;` — removes `key`; `false` if it was not registered. The removed `std::shared_ptr` is moved out of the map under the lock and dropped AFTER the lock is released (erasing it in place could run the callable's destructor under the lock, and that destructor may itself unregister → deadlock).
- the registry is a never-destroyed static (e.g. `static auto &s_registry = *new Registry;` holding a `std::mutex` and a `std::unordered_map<void *, std::shared_ptr<void>>`), so registrations with static storage duration can still unregister during process exit. It uses `std::mutex`, never an SDL mutex: the registry makes no SDL call except the error setters above, and works with SDL not initialized. The lock is never held while a callable runs or is destroyed.

`namespace Sdlx::detail` — `template <typename Signature> class CallbackRegistration;` (primary template declared, not defined) and the partial specialization `template <typename R, typename... Args> class CallbackRegistration<R(Args...)>` (header-only):
- `using Function = std::function<R(Args...)>;`
- `CallbackRegistration() noexcept;` — empty: `userdata() == nullptr`, `operator bool` false.
- `explicit CallbackRegistration(Function function) noexcept;` — empty `function` → empty record, `SDL_InvalidParamError("function")`. Otherwise stores it in a `std::shared_ptr<Function>` (catch `std::bad_alloc` → empty, `SDL_OutOfMemory()`) and calls `registerCallback` (failure → empty, error kept).
- move-only: deleted copy constructor/assignment; `noexcept` move constructor (source left empty, same `userdata()` moves over) and move assignment (unregisters the target's own registration first; self-move safe).
- `~CallbackRegistration();` — `unregister()`.
- `void *userdata() const noexcept;` — the key to pass to SDL as userdata; `nullptr` if empty or unregistered.
- `explicit operator bool() const noexcept;` — `userdata() != nullptr`.
- `void unregister() noexcept;` — `unregisterCallback` of the key, then empty. Never waits for a call in progress: that call keeps the callable alive with its own reference and the callable is destroyed when it returns (so on SDL's thread). Calls that start afterwards do nothing. Safe to call from inside the callable itself (also by destroying the record there).
- `static R SDLCALL trampoline(void *userdata, Args... args) noexcept;` — the function to give SDL; returns `invoke(userdata, args...)`.
- `static R invoke(void *userdata, Args... args) noexcept;` — `findCallback(userdata)`; if found, calls the callable with `args...` and returns its result; if not found (`nullptr`, unregistered), returns `R{}` (value-initialized: `0`, `false`, `nullptr`; nothing for `void`, via `if constexpr (std::is_void_v<R>)`). For a timer `R{}` = 0 ends the timer. A wrapper that needs another fallback, or whose SDL callback takes userdata elsewhere (`SDL_HitTest`), writes its own trampoline over `invoke`/`findCallback`.
- a throwing callable terminates the program (both statics are `noexcept`; no `try`/`catch` around the call).

`namespace Sdlx::detail` — `template <typename Signature> class OneShotCallback;` (primary declared, not defined) and `template <typename R, typename... Args> class OneShotCallback<R(Args...)>` (header-only):
- `using Function = std::function<R(Args...)>;`
- `OneShotCallback() noexcept;` — empty.
- `explicit OneShotCallback(Function function) noexcept;` — empty `function` → empty, `SDL_InvalidParamError("function")`. Otherwise allocates one heap record holding the callable (`new Function(std::move(function))` in `try`/`catch (std::bad_alloc &)` → empty, `SDL_OutOfMemory()`).
- move-only: deleted copy; `noexcept` move constructor/assignment (move assignment deletes the target's unreleased record first; self-move safe).
- `~OneShotCallback();` — deletes the record if it was not released (the callable is destroyed uncalled).
- `void *userdata() const noexcept;` — the record's address, to pass to SDL; `nullptr` if empty or released.
- `explicit operator bool() const noexcept;` — `userdata() != nullptr`.
- `void *release() noexcept;` — hands the record over: returns `userdata()` and leaves this object empty WITHOUT touching the record (SDL may already have called, and deleted, it).
- `static R SDLCALL trampoline(void *userdata, Args... args) noexcept;` — returns `invoke(userdata, args...)`.
- `static R invoke(void *userdata, Args... args) noexcept;` — `nullptr` → returns `R{}` without calling. Otherwise calls the callable once with `args...`, then deletes the record (callable destroyed on the calling thread) and returns the result (e.g. hold it in a `std::unique_ptr<Function>` for the duration of the call). Must be called at most once per record.
- usage protocol (documented in the class's Doxygen with this snippet):
  ```cpp
  OneShotCallback<void()> callback(std::move(function));
  if (!SDL_RunOnMainThread(OneShotCallback<void()>::trampoline, callback.userdata(), false))
  {
      return false; // SDL refused and will not call: callback's destructor deletes the record
  }
  callback.release(); // SDL called it already, or will call it once; the trampoline deletes the record
  ```
  For an SDL function that always calls back exactly once (even on failure), `release()` it before or right after the call. A record SDL accepted but never calls (M5) leaks; that is deliberate.

Thread safety: every function above may be called from several threads at once; `CallbackRegistration::invoke` runs concurrently with `unregister` safely; a single `CallbackRegistration`/`OneShotCallback` object is not itself synchronized (like `std::unique_ptr`).

### Required tests (`test/MemoryTest.cpp`; minimum content; more is welcome)
GoogleTest suite names (every one starts with `Memory`; `TEST` and `TEST_F` cannot share a suite name; a fixture suite and its tests use the fixture's name):
- `MemorySdlPtr` — `SdlPtr<int>`, `SdlPtr<int[]>`/`SdlPtr<char[]>`, `SdlPtr<void>` over `SDL_malloc`ed memory free it with `SDL_free` when reset or destroyed (observed with the recording free of fact M2); `release()` frees nothing; `static_assert(sizeof(Sdlx::SdlPtr<int>) == sizeof(int *))`; `static_assert(!std::is_invocable_v<Sdlx::SdlDeleter, int const *>)` and `static_assert(std::is_invocable_v<Sdlx::SdlDeleter, int *>)`.
- `MemoryTake` (fixture installing the recording free in `SetUp`, restoring it in `TearDown`) — `takeString` copies and frees exactly that pointer once; `takeString(nullptr)` → `""`; `takeArray` copies `count` elements and frees once; the order test `int count = 0; auto v = takeArray(makeInts(&count), count);` (where `makeInts` `SDL_malloc`s 3 ints and writes 3 to `*count`) gives 3 elements on MSVC and GCC; `std::size_t` count; `count == 0` and negative count → empty, items still freed; `items == nullptr` → empty, no crash; the converter overload over a single block laid out as SDL does (an array of N pointers followed by N structs in ONE `SDL_malloc`, pointers into that block) yields the N values and frees the block once; `takeStrings` with count incl. a null entry → `""`; the NULL-terminated `takeStrings(items)`; static checks: `static_assert(!std::is_invocable_v<decltype(&Sdlx::detail::takeString), char const *>)` and, with a detection trait, that `takeArray` rejects `int const *`:
  ```cpp
  template <typename P, typename = void> struct CanTakeArray : std::false_type {};
  template <typename P>
  struct CanTakeArray<P, std::void_t<decltype(Sdlx::detail::takeArray(std::declval<P>(), std::declval<int const &>()))>>
      : std::true_type {};
  static_assert(CanTakeArray<int *>::value && !CanTakeArray<int const *>::value);
  ```
- `MemoryCallbackRegistry` — `registerCallback` keys non-null and distinct; `findCallback` returns the stored object (pointer-equal) and `nullptr` for `nullptr`, an unregistered key and a never-issued key; `unregisterCallback` returns `true` once then `false`; a key is not reused after unregistering (register again → different key); `registerCallback(nullptr)` → `nullptr` with non-empty `SDL_GetError()`.
- `MemoryCallbackRegistration` — default and empty-`Function` records are empty (`userdata() == nullptr`, `false`); `trampoline(nullptr, ...)` returns `R{}` (`0` for `Uint32`, `false` for `bool`) without calling; a registered record's `trampoline` calls the callable with the given arguments and returns its result; after `unregister()` (and after destruction) `trampoline` with the old key returns `R{}` and does not call; move constructor and move assignment transfer `userdata()` and leave the source empty; move assignment unregisters the target's old key; compile-time fit: `SDL_TimerCallback t = Sdlx::detail::CallbackRegistration<Uint32(SDL_TimerID, Uint32)>::trampoline;`, likewise `SDL_NSTimerCallback`, `SDL_EventFilter` (`bool(SDL_Event *)`), `SDL_AudioStreamCallback` (`void(SDL_AudioStream *, int, int)`), `SDL_MainThreadCallback` (`void()`), and `static_assert(noexcept(...trampoline(nullptr, ...)))`; in-flight call (std::thread, no SDL): the callable captures a `std::shared_ptr<int>` token (test keeps a `std::weak_ptr`), signals "entered", then blocks on a `std::promise`/`std::future`; while it is blocked the test calls `unregister()`, asserts the token is NOT expired and that a new `trampoline` call with the old key returns `R{}` without calling; then releases the call, joins, and asserts the token IS expired; self-unregistration: the callable destroys its own record (held in a `std::unique_ptr` or `std::optional` the lambda references) and returns normally, no deadlock, token expired afterwards; stress smoke: 4 threads call `trampoline` in a loop while the main thread unregisters, no crash, every thread joins; rule-7 analogue: a namespace-scope `CallbackRegistration<void()>` assigned in a test and left registered is destroyed at process exit without crashing (the executable exits 0).
- `MemoryOneShotCallback` — default and empty-`Function` records are empty; `trampoline(nullptr, ...)` returns `R{}`; after `release()`, `trampoline(userdata, args...)` calls the callable once with the arguments, returns its result, and the token is expired afterwards (record deleted); destroying an unreleased record destroys the callable uncalled (token expired, call count 0); `release()` empties the object and returns the record's address; moves transfer the record; a call from a `std::thread` runs the callable on that thread (record the `std::this_thread::get_id()`); compile-time fit with `SDL_MainThreadCallback` and `static_assert(noexcept(...))`.
- `MemoryCallbackSdl` (fixture whose `TearDown` calls `SDL_Quit()`; no `SDL_Init`, no subsystem) — `SDL_RunOnMainThread(OneShotCallback<void()>::trampoline, cb.userdata(), false)` with events not initialized calls synchronously (M5): returns `true`, called once, then `cb.release()`, token expired; `SDL_AddTimer(1, CallbackRegistration<Uint32(SDL_TimerID, Uint32)>::trampoline, reg.userdata())` with a callable returning its interval: wait (poll with a 5 s deadline) until it has been called at least 3 times, record that it ran on a thread other than the test's; then `SDL_RemoveTimer(id)` and `reg.unregister()`; assert the token expires (poll with the same deadline, since a call may still be in flight, M4).
- `MemoryCallbackDeathTest` (GoogleTest names a death-test suite `*DeathTest`) — start each test with `GTEST_FLAG_SET(death_test_style, "threadsafe");`; `EXPECT_DEATH(... CallbackRegistration<void()>::trampoline(reg.userdata()) ..., "")` where the callable throws (`[] { throw std::runtime_error("x"); }`), and the same for `OneShotCallback` (`trampoline(cb.release())`). The throw is inside a lambda, never directly inside a `noexcept` function (GCC `-Wterminate`).
- every test that calls SDL beyond the memory functions ends with `SDL_Quit()` (fixture `TearDown`), so the executable also passes as one process (`--gtest_brief=1`); the recording free is restored before `SDL_Quit()`. No GoogleTest assertion inside a callback that SDL calls on another thread: record into test variables (atomics, mutex-guarded vectors) and assert afterwards.

### Documentation requirements
- `CLAUDE.md` (single-line bullets, no wrapping; 56 lines at the starting commit):
  - insert ONE new line (a bullet) directly after the line that starts with the literal text in block A (line 50 at the starting commit). The new line is exactly the single line in block B (the fences are not part of it; every backtick in it is a literal Markdown code-span backtick):
    block A:
    ```text
    - **Lifetime kernel (`Lifetime.h`, `Sdlx::detail`):**
    ```
    block B:
    ```text
    - **Memory and callback helpers (`Memory.h`):** `SdlPtr<T>` (in `Sdlx`) is a `std::unique_ptr` whose `SdlDeleter` calls `SDL_free`; wrappers return it for large buffers, `std::string` for strings and `std::vector` for short lists. In `Sdlx::detail`, `takeString`, `takeArray` and `takeStrings` copy SDL-allocated memory and always free the original. They and `SdlDeleter` accept only non-const pointers, because SDL returns memory the caller frees as non-const and memory it keeps as const, and `takeArray` takes its count by reference, so `takeArray(SDL_GetDisplays(&count), count)` reads the count after SDL writes it whatever the argument evaluation order. `CallbackRegistration<R(Args...)>` gives SDL a registry key, not a pointer, as userdata: `unregister` removes the key without waiting, a call in progress keeps the callable alive with its own reference, and a call that finds no key returns `R{}`, because `SDL_RemoveTimer` only flags the timer and a call can still start after it returns. `OneShotCallback` deletes its record after SDL calls it: `release()` it once SDL has accepted it, or let it go if SDL refused; a one-shot SDL accepts but never calls (a queued `SDL_RunOnMainThread` callback discarded at quit) leaks rather than risk a call into freed memory. The trampolines are `noexcept`, so a callable that throws terminates the program. The registry is never destroyed and uses no SDL lock.
    ```
  - the opening class list (`... are the only RAII wrappers so far`) is NOT changed: the helpers are not wrappers. No other line changes.
- `DEVELOPMENT.md` (add-only):
  - § Architecture: the bullet that starts with the literal text in block C spans lines 53-56 at the starting commit and is followed by the line that starts with block D. Insert the five lines of block E between them (after line 56, before the block D line). Block E is already wrapped at 120 columns with the 2-space continuation indent of its neighbours; the fences are not part of it; backticks are literal:
    block C:
    ```text
    - **Lifetime kernel** (`Lifetime.h`):
    ```
    block D:
    ```text
    - **Helpers** (`Sdlx.h`):
    ```
    block E:
    ```text
    - **Memory and callback helpers** (`Memory.h`): `SdlPtr<T>`, a `std::unique_ptr` that frees with `SDL_free`, and
      internal `Sdlx::detail` helpers for wrappers: functions that copy SDL-allocated strings and arrays into `std::string`
      and `std::vector` and free the original, and records that keep a C++ callable behind an SDL C callback
      (`CallbackRegistration`, which lives until unregistered, and `OneShotCallback`, which deletes itself when SDL calls
      it).
    ```
  - nothing about milestones or progress; no other line changes.
- `README.md`: unchanged (no public function returns `SdlPtr` yet; the helpers serve wrappers).

## Constraints
- files this milestone may create or change: `include/Sdlx/Memory.h`, `src/Memory.cpp`, `test/MemoryTest.cpp` (all new), `CMakeLists.txt` (only the two list entries), `CLAUDE.md`, `DEVELOPMENT.md`, plus pipeline artifacts under `implementation-artifacts/`. Nothing else: no existing header, source or test file (`Lifetime.h`/`Lifetime.cpp`/`LifetimeTest.cpp` included), no `test/CMakeLists.txt`, `tools/`, `CMakePresets.json`, `.github/`, `cmake/`, `README.md`, `Doxyfile.in`, `.gitignore`, `docs/`.
- `CMakeLists.txt`: add `include/Sdlx/Memory.h` to `PUBLIC_HEADERS` and `src/Memory.cpp` to `SOURCES`; nothing else. `project(... VERSION 0.1.0 ...)` unchanged.
- C++17, no extensions, no exceptions across the API, every function `noexcept`; MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic` clean (warnings are errors in the gates); `Memory.h` compiles on its own. Never `#include <memory.h>`.
- the names in "Required API contract" are fixed; extra private helpers and members are allowed.
- a callable is never deleted while SDL may still call it; a callable that throws terminates (no `catch` around callable invocations).
- registry statics are never destroyed; the registry lock is never held while a callable runs or is destroyed.
- tests: headless; no `SDL_Init`, no subsystem initialized; no SDL call during static initialization of the test file; never weaken, delete or change an existing test.
- an SDL behavior that contradicts a fact above (M1-M6) is a finding, not something to work around: do not change the assertion to match; report `status: fail` with the observed output (the supervisor escalates `needs-human`).
- memory: at most one compile-heavy process at a time on the machine; `MSBUILDDISABLENODEREUSE=1` for Windows builds; a worker build tree is `C:/Users/John/sb/m3-<step id>`.
- git: commit only on the working branch (via the pipeline); no push; no `sudo`; never edit anything under `build/` or fetched dependency sources.

## Assumptions
- Milestones 1 and 2 are merged on this branch: the tools work as documented in `DEVELOPMENT.md` § Tools; primary `build/` is configured with preset `ci` (warnings as errors, header verification) and holds complete `_deps` sources; the WSL tree for the primary checkout and the WSL dependency cache exist.
- The baseline is green: 571 tests pass on Windows and in WSL at the starting commit; a gate failure is a regression.
- The API names in "Required API contract" are this milestone's decision (the design reference fixes only the components); Milestone 4 (`DEVELOPMENT.md` § Wrapper design) and later wrappers read them from `include/Sdlx/Memory.h`.
- `SdlPtr`/`SdlDeleter` are public (`Sdlx`) because later wrappers return `SdlPtr` to applications; the copy helpers, registry and records are internal (`Sdlx::detail`).
- GoogleTest death tests work on both gates (on Windows GoogleTest suppresses the abort dialog; `threadsafe` style re-executes the test binary).

## Out of scope
- any wrapper that uses the helpers: `Timer` (Milestone 22), `EventWatch` (17), `AudioStream` callbacks (18), `Library::runOnMainThread` (5), `Properties::setPointer` cleanup (6), `IOStream::loadFile` (15); changing any existing class to use `SdlPtr` or the helpers (retrofit milestones 7-14).
- attaching callables to SDL objects through the kernel's `ObjectState` (later wrappers combine the two).
- reclaiming one-shot records SDL accepted but never called (they leak, by design).
- `DEVELOPMENT.md` § Wrapper design (Milestone 4); `README.md`; `tools/`; `CMakePresets.json`; CI workflows; version; releases; pushing; clang-format, clang-tidy and Doxygen as gates.

## Definition of Done (project)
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
# Helper source exists and is listed
cmd: test -f src/Memory.cpp && grep -q 'src/Memory\.cpp' CMakeLists.txt
expect: exit 0
# Helper tests exist and pass
cmd: ctest --test-dir build -C Release -R '^Memory' --no-tests=error
expect: exit 0
# SdlPtr tests exist and pass
cmd: ctest --test-dir build -C Release -R '^MemorySdlPtr\.' --no-tests=error
expect: exit 0
# Copy helper tests exist and pass
cmd: ctest --test-dir build -C Release -R '^MemoryTake\.' --no-tests=error
expect: exit 0
# Registry tests exist and pass
cmd: ctest --test-dir build -C Release -R '^MemoryCallbackRegistry\.' --no-tests=error
expect: exit 0
# Registration record tests exist and pass
cmd: ctest --test-dir build -C Release -R '^MemoryCallbackRegistration\.' --no-tests=error
expect: exit 0
# One-shot record tests exist and pass
cmd: ctest --test-dir build -C Release -R '^MemoryOneShotCallback\.' --no-tests=error
expect: exit 0
# Records work through real SDL callbacks
cmd: ctest --test-dir build -C Release -R '^MemoryCallbackSdl\.' --no-tests=error
expect: exit 0
# A throwing callable terminates the program
cmd: ctest --test-dir build -C Release -R '^MemoryCallbackDeathTest\.' --no-tests=error
expect: exit 0
# The memory tests pass as one process
cmd: build/test/Release/Sdlx_MemoryTest.exe --gtest_brief=1 > /dev/null
expect: exit 0
# Public and internal API are declared
cmd: grep -qE '^namespace Sdlx[[:space:]]*$' include/Sdlx/Memory.h && grep -q '^namespace Sdlx::detail' include/Sdlx/Memory.h && for n in 'struct SdlDeleter' 'using SdlPtr' 'takeString(' 'takeArray(' 'takeStrings(' 'registerCallback(' 'findCallback(' 'unregisterCallback(' 'class CallbackRegistration' 'class OneShotCallback' 'trampoline(' 'invoke('; do grep -qF "$n" include/Sdlx/Memory.h || exit 1; done
expect: exit 0
# Memory.h never includes the C header it shadows
cmd: grep -rlE '#[[:space:]]*include[[:space:]]*[<"]memory\.h[>"]' include src test | wc -l
expect: 0
# No existing library, test, tool or user doc file changed
cmd: git diff --name-only 033ed12c501b855eb8d2dba76c58e5fd3bddb4fa HEAD -- src include test cmake tools CMakePresets.json .github README.md Doxyfile.in .gitignore docs | grep -v -x -e 'include/Sdlx/Memory.h' -e 'src/Memory.cpp' -e 'test/MemoryTest.cpp' | wc -l
expect: 0
# CMakeLists.txt gains exactly the two list entries
cmd: git diff -U0 033ed12c501b855eb8d2dba76c58e5fd3bddb4fa HEAD -- CMakeLists.txt | grep -E '^[-+][^-+]' | tr -d ' \r' | sort | paste -sd, -
expect: +include/Sdlx/Memory.h,+src/Memory.cpp
# CLAUDE.md and DEVELOPMENT.md describe the helpers
cmd: grep -l 'Memory\.h' CLAUDE.md DEVELOPMENT.md | wc -l
expect: 2
# CLAUDE.md names the helper API
cmd: grep -q 'SdlPtr' CLAUDE.md && grep -q 'CallbackRegistration' CLAUDE.md && grep -q 'OneShotCallback' CLAUDE.md && grep -q 'takeArray' CLAUDE.md
expect: exit 0
# The version is unchanged
cmd: grep -c 'VERSION 0.1.0' CMakeLists.txt
expect: 1
```
