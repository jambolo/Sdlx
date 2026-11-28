# implementation-m22 — Brief

## Goal
Wrap SDL3's callback timers (`SDL_AddTimer`, `SDL_AddTimerNS`, `SDL_RemoveTimer`) in a new move-only registration class `Sdlx::Timer` that owns a `std::function`, so that the callable is registered before SDL can call it, stays alive until a call in progress returns, and a timer can be removed from inside its own callback. Design reference item 1.10; lifetime catalog row "Timer callback still running at remove: Remove only flags the timer; Registry keeps the callable".

## Context

### Repository
- repo root: `C:\Users\John\Projects\Sdlx` (Git Bash path `/c/Users/John/Projects/Sdlx`). Working branch `milestone/22-timer`. Facts below read at commit `21c4d64`; line numbers shift with edits, re-verify against live source.
- Sdlx: C++17 static library, namespace `Sdlx`, wrapping SDL3 (pinned `release-3.4.20`, sources under `build/_deps/sdl3-src/`; never edit anything under `build/`).
- layout: public headers `include/Sdlx/<Class>.h`; sources `src/<Class>.cpp`; tests `test/<Class>Test.cpp` (GoogleTest v1.18.0; every `test/*.cpp` is globbed into its own executable `Sdlx_<filename>`, tests discovered by `gtest_discover_tests`, so ctest names are `<Suite>.<Test>`). Sources include headers by bare name (`#include "Timer.h"`) through the private include path `include/Sdlx`; tests and consumers use `<Sdlx/Timer.h>`.
- `CMakeLists.txt`: a new public header must be added to the `PUBLIC_HEADERS` list (alphabetical; currently starts line 144, `include/Sdlx/Subsystem.h` ... `include/Sdlx/Texture.h` ... `include/Sdlx/Video.h`), a new source to the `SOURCES` list (starts line 189, alphabetical). `Timer.h` goes between `include/Sdlx/Texture.h` and `include/Sdlx/Video.h`; `src/Timer.cpp` between `src/Texture.cpp` and `src/Video.cpp`. The test needs no CMake edit (glob). Do NOT change `project(... VERSION 0.1.0)`.

### Build and test commands (run from the repository root, Git Bash)
- Windows gate: `bash tools/build-and-test.sh [<build-dir>]` — configures with CI settings if needed (warnings as errors, tests on, `CMAKE_VERIFY_INTERFACE_HEADER_SETS=ON`), builds Release, builds `Sdlx_verify_interface_header_sets` (every public header must compile on its own), runs all tests with `ctest --output-on-failure --no-tests=error`. Exit 0 only if all pass. Default build dir `build/`.
- in a git worktree (worker steps): a worktree has no build tree; run `bash tools/build-and-test.sh ~/sb/<step-id>` (short absolute dir OUTSIDE the worktree; long paths break the SDL3_image clone on Windows). It reuses the primary checkout's `build/_deps/*-src`, never downloads.
- Linux gate: `bash tools/check-linux.sh` — builds and tests this checkout headless in WSL Ubuntu (GCC 11.4, `-Wall -Wextra -Wpedantic`, warnings as errors), build tree `~/sdlx-wsl/build/<checkout-name>-<hash>` in WSL. Exit 0 only if all pass. GCC catches errors MSVC does not: every step that adds or changes C++ must run BOTH gates.
- single test executable after a build: `ctest --test-dir <build-dir> -C Release -R '^Timer' --output-on-failure --no-tests=error`.
- coverage: `cmake -DHEADERS=SDL_timer.h -P tools/SdlCoverage.cmake` — exit 0 when every function `SDL_timer.h` declares is called in `src/` or `include/Sdlx/` or listed in `docs/sdl-exclusions.txt`. At `21c4d64` it reports exactly `missing SDL_timer.h SDL_AddTimer`, `missing SDL_timer.h SDL_AddTimerNS`, `missing SDL_timer.h SDL_RemoveTimer`; the ticks, counter and delay functions (`SDL_GetTicks`, `SDL_GetTicksNS`, `SDL_GetPerformanceCounter`, `SDL_GetPerformanceFrequency`, `SDL_Delay`, `SDL_DelayNS`, `SDL_DelayPrecise`) are already excluded there. Do not edit `docs/sdl-exclusions.txt`.
- MEMORY LIMIT: full builds are memory-heavy on this machine; concurrent full builds have been killed. Only ONE full build (`tools/build-and-test.sh` or `tools/check-linux.sh`, worker or verification) may run at a time.

### SDL timer facts (SDL 3.4.20, `build/_deps/sdl3-src/src/timer/SDL_timer.c`, lines read at tag `release-3.4.20`, commit `f00dc919`)
- signatures (`include/SDL3/SDL_timer.h`): `typedef Uint32 (SDLCALL *SDL_TimerCallback)(void *userdata, SDL_TimerID timerID, Uint32 interval);` `typedef Uint64 (SDLCALL *SDL_NSTimerCallback)(void *userdata, SDL_TimerID timerID, Uint64 interval);` `SDL_TimerID SDL_AddTimer(Uint32 interval, SDL_TimerCallback callback, void *userdata);` `SDL_TimerID SDL_AddTimerNS(Uint64 interval, SDL_NSTimerCallback callback, void *userdata);` `bool SDL_RemoveTimer(SDL_TimerID id);`. `SDL_TimerID` is `Uint32`; 0 means failure.
- the callback runs on SDL's single timer thread (`"SDLTimer"`, lines 100-205). Its return value is the next interval (ms for `SDL_AddTimer`, ns for `SDL_AddTimerNS`); returning 0 stops the timer, and SDL frees it (moves it to a freelist and sets its canceled flag) — lines 162-187.
- the timer is queued and the thread signalled inside `SDL_AddTimer` (lines 298-359), so the callback can fire BEFORE `SDL_AddTimer` returns (e.g. interval 0, or the adding thread is preempted). The callable must therefore be registered before the add call.
- no `SDL_Init` is needed: `SDL_AddTimer` starts the timer system lazily (`SDL_CheckInitTimers`, line 293). There is no timer subsystem flag.
- `SDL_RemoveTimer` (lines 371-410) only removes the ID from SDL's map and sets the canceled flag; it does NOT wait. A callback in progress keeps running after it returns; a canceled timer is skipped at its next dispatch. It returns `false` with error `"Timer not found"` for an unknown ID AND for a timer whose callback already returned 0 (the canceled flag is already set). `SDL_RemoveTimer(0)` is a `CHECK_PARAM` error — never call it with 0.
- the thread holds no SDL lock while a callback runs, so calling `SDL_RemoveTimer` from inside a callback (on the timer thread) is safe.
- after a callback returned 0, SDL's map entry for that ID stays until the timer struct is reused (`SDL_CreateTimer` calls `SDL_RemoveTimer(old id)` then) or `SDL_Quit`; this bounded leftover is SDL's, not Sdlx's, concern.
- timer IDs come from `SDL_GetNextObjectID` (`src/SDL_utils.c:136`), a process-wide atomic counter never reset, so a stale ID is never reused and is rejected by lookup.
- `SDL_Quit` (`src/SDL.c` ~line 724) calls `SDL_QuitTimers`, which signals and JOINS the timer thread (so it waits for a callback in progress), then frees every timer and map entry. After that, `SDL_RemoveTimer` on an old ID fails with `"Timer not found"`. A later `SDL_AddTimer` starts a new timer thread.

### Existing helpers to use (do not modify)
- `include/Sdlx/Memory.h`, `Sdlx::detail::CallbackRegistration<R(Args...)>` (template, ~line 204): move-only registration of a `std::function<R(Args...)>` in a process-wide registry. Constructor `explicit CallbackRegistration(Function)` (empty function → empty registration + `SDL_InvalidParamError("function")`; bad_alloc → `SDL_OutOfMemory`); `void *userdata() const` (the registry key to pass to SDL; nullptr if empty); `explicit operator bool`; `void unregister() noexcept` (removes the key, never waits, safe from inside the callable; makes no SDL call); `static R SDLCALL trampoline(void *userdata, Args...) noexcept` (looks the key up; a call in progress holds its own `shared_ptr` copy of the callable, so the callable lives until that call returns; a call that finds no key returns `R{}`, i.e. 0 for a timer, which makes SDL stop the timer). Move assignment unregisters the target's own callable first. The registry lock is not held during the call.
- `include/Sdlx/Lifetime.h`: `std::uint64_t Sdlx::detail::currentSession() noexcept` (current SDL session number; 0 on failure, SDL error set; works without `SDL_Init`); `bool Sdlx::detail::isCurrentSession(std::uint64_t) noexcept` (no SDL call; false for 0 or after `SDL_Quit`).
- pattern to copy: `include/Sdlx/EventWatch.h` and `src/EventWatch.cpp` (an existing registration class: wraps the user's callable in a lambda inside `try { ... } catch (std::bad_alloc const &) { SDL_OutOfMemory(); return; }`, registers, calls SDL's add with `Registration::trampoline` and `registration_.userdata()`, unregisters if the add fails). `test/EventWatchTest.cpp` shows the test style (static_asserts on the type traits, suites `EventWatchTest`, `EventWatchLifetime`). Tag-type precedent: `Surface::CopyPixels` / `Surface::COPY_PIXELS` in `include/Sdlx/Surface.h` ~line 44-49.

### Timer design (authoritative for this milestone)
File `include/Sdlx/Timer.h` (namespace `Sdlx`), `src/Timer.cpp`. Public API:

```cpp
class Timer
{
  public:
    using Function = std::function<Uint32(SDL_TimerID timerID, Uint32 interval)>;   // ms; returns next interval, 0 stops
    using FunctionNS = std::function<Uint64(SDL_TimerID timerID, Uint64 interval)>; // ns; returns next interval, 0 stops
    struct Nanoseconds { explicit Nanoseconds() = default; };                        // tag selecting the ns constructor
    static constexpr Nanoseconds NANOSECONDS{};
    Timer() noexcept = default;                                                       // empty
    Timer(Uint32 interval, Function function) noexcept;                               // SDL_AddTimer
    Timer(Nanoseconds, Uint64 interval, FunctionNS function) noexcept;                // SDL_AddTimerNS
    Timer(Timer const &) = delete;
    Timer &operator=(Timer const &) = delete;
    Timer(Timer &&other) noexcept;               // source left empty
    Timer &operator=(Timer &&other) noexcept;    // ends this timer first (reset), then takes other's; source empty
    ~Timer();                                    // reset()
    SDL_TimerID get() const noexcept;            // id_ if id_ != 0 and isCurrentSession(session_), else 0
    explicit operator bool() const noexcept;     // get() != 0
    void reset() noexcept;                       // removes the timer and unregisters the callable; never waits
    void swap(Timer &other) noexcept;
};
```

Two constructors are distinguished by the tag because a lambda converts to both `Function` and `FunctionNS` (same arity overloads would be ambiguous). No adopting constructor, no `release()`, no `borrow()`, no implicit conversion: a raw `SDL_TimerID` carries no callable to adopt.

Private members (camelCase with `_` suffix):
- `SDL_TimerID id_ = 0;`
- `std::uint64_t session_ = 0;` (session at creation)
- `std::shared_ptr<std::atomic<bool>> stopped_;` (set to true by the wrapper lambda when the user's callable returns 0)
- `detail::CallbackRegistration<Uint32(SDL_TimerID, Uint32)> registration_;` (ms; empty for an ns timer)
- `detail::CallbackRegistration<Uint64(SDL_TimerID, Uint64)> registrationNS_;` (ns; empty for a ms timer)

Constructor algorithm (both forms):
1. empty `function` → `SDL_InvalidParamError("function")`, return (empty Timer).
2. `session = detail::currentSession()`; 0 → return empty (SDL error already set).
3. inside `try { } catch (std::bad_alloc const &) { SDL_OutOfMemory(); return; }`: `stopped = std::make_shared<std::atomic<bool>>(false)`; register a wrapper lambda capturing `function` (moved) and `stopped` that calls `function(timerID, interval)`, stores `true` into `*stopped` if the result is 0, and returns the result. If the registration is empty, return.
4. `id = SDL_AddTimer(interval, Registration::trampoline, registration.userdata())` (or `SDL_AddTimerNS` with the ns registration). If `id == 0`: unregister (makes no SDL call, so SDL's error is kept) and return empty.
5. store `id_`, `session_`, `stopped_`, and the registration in the members only after step 4 succeeded (assemble locals, then move into members).

`reset()` algorithm: move every member into locals first (so the object is empty even if called from inside the callable); if the timer id is nonzero AND `isCurrentSession(session)` AND `!stopped->load()` → `SDL_RemoveTimer(id)` (result ignored); then unregister both registrations (the order remove-then-unregister: SDL stops scheduling, a call in progress keeps its own copy of the callable, a later call finds no key and returns 0). It never waits for a call in progress. Rationale for the skips: after `SDL_Quit` or after the callable returned 0, `SDL_RemoveTimer` would only fail and overwrite `SDL_GetError` with `"Timer not found"`.

Move constructor MUST zero the source's `id_` and `session_` (use `std::exchange`); a defaulted move would copy `id_` and the source's destructor would remove the moved timer. `swap` swaps every member (`std::swap` on each, or member-wise `std::exchange`).

Semantics to document in Doxygen (`//!`):
- the callable runs on SDL's timer thread, possibly before the constructor returns; it receives the timer ID SDL assigned (equal to `get()` once construction returned) and the current interval; it returns the next interval, 0 to stop. A callable that throws terminates the program (noexcept trampoline).
- ending a `Timer` (reset, destruction, move assignment) never waits for a call in progress; the callable stays alive until that call returns and is then destroyed on SDL's timer thread.
- the callable may end its own `Timer` (call `reset()` or destroy it) from inside a call; the calls stop.
- after the callable returned 0 the `Timer` still reads true until reset (SDL has freed the timer; reset then makes no SDL call).
- after `SDL_Quit` (which frees every timer and waits for a call in progress) the `Timer` reads as empty (`get()` 0) and ends without an SDL call; a callable must not wait for the thread that calls `SDL_Quit`.
- `@warning` (residual rule "use from several threads"): the `Timer` object itself is not synchronized; when the callable ends its own `Timer`, no other thread may use that `Timer` at the same time.
- a `Timer` takes no subsystem hold (timers need none).

### Required tests (`test/TimerTest.cpp`)
Fixture: `TearDown` calls `SDL_Quit()`. Helpers: a mutex + `std::condition_variable` + predicate waits with a ~5 s timeout (`ASSERT_TRUE(cv.wait_for(lock, 5s, pred))`); a "probe" object captured by the callable whose destructor sets an `std::atomic<bool>` and notifies, to observe when the callable is destroyed.
- static_asserts: not copy constructible, nothrow move constructible, nothrow default constructible, not convertible to `bool`, `Timer::Function` not convertible to `Timer`.
- `TimerTest`:
  - default Timer: false, `get()` 0, `reset()` harmless and sets no error (`SDL_ClearError()` first, `SDL_GetError()` stays `""`).
  - empty function refused (ms and ns forms): Timer false, `SDL_GetError()` non-empty.
  - ms timer repeats: callable returns its interval; count reaches at least 3 within the timeout; the `timerID` argument equals `get()`; the `interval` argument equals the given interval; the callable runs on a thread other than the test thread (`std::this_thread::get_id()`).
  - ns timer (`Timer(Timer::NANOSECONDS, ...)`) repeats the same way.
  - the returned value becomes the next `interval` argument (return a different value, observe it on the next call).
  - returning 0 stops: called exactly once (count unchanged after a fixed wait); the Timer still reads true; `SDL_ClearError()` then `reset()` leaves `SDL_GetError()` `""` (no `SDL_RemoveTimer` call).
  - interval 0 with a callable returning 0: called exactly once (the callable was registered before the add; the call may fire before the constructor returns).
  - `reset()` stops calls (count unchanged after a fixed wait) and destroys the callable (probe).
  - destruction stops calls and destroys the callable.
  - move constructor and move assignment keep the timer running under the target; the source reads false; move assignment over a running Timer ends the target's previous timer (its count stops, its probe fires). `swap` exchanges two timers (`get()` values swap).
  - removing from inside its own callback: the callable calls `reset()` on its own Timer (publish the Timer to the callable through a mutex-protected pointer set after construction; before publication the callable just returns its interval); afterwards no further calls. A second test destroys the Timer from inside its callable (e.g. `std::optional<Timer>::reset()` under the same publication scheme); the callable runs to completion and no further calls happen.
- `TimerLifetime`:
  - destroy while the callback runs: the callable signals "entered" and blocks on a CV (timeout) until released; the test waits for "entered", destroys the Timer (the destructor returns while the call is still blocked), asserts the probe has NOT fired (callable alive), releases the call, then waits (timeout) for the probe to fire, and asserts no further call after a fixed wait.
  - `SDL_Quit` with a live Timer: after `SDL_Quit()` the Timer reads false and `get()` is 0, no further calls happen, and `SDL_ClearError()` then destroying/resetting it leaves `SDL_GetError()` `""`.
Never call `SDL_Quit` from a test while a callback is blocked waiting for the test thread (SDL_Quit joins the timer thread); release blocked calls first.

## Constraints
- C++17, no extensions. MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic` with zero warnings (CI and both gates use warnings as errors).
- every public header compiles on its own: `Timer.h` includes everything it uses (`<SDL3/SDL.h>`, `"Memory.h"`, `<atomic>`, `<cstdint>`, `<functional>`, `<memory>`); `Timer.cpp` includes `"Timer.h"`, `"Lifetime.h"`, `<new>`, `<utility>` as used.
- style: Doxygen `//!` comments with `@param` for every parameter and `@return` where applicable on every public member, zero Doxygen warnings; Microsoft clang-format style, 120 columns (formatting is not a gate; match surrounding code); PascalCase types, camelCase functions, members camelCase with `_` suffix, file-scope variables `g_` prefix, class/function-scope statics `s_` prefix, compile-time constants / enum values UPPER_SNAKE_CASE.
- errors: no exceptions escape; a failed constructor leaves an empty object; caller reads `SDL_GetError`. Catch `std::bad_alloc` and call `SDL_OutOfMemory()`.
- callbacks: `std::function` behind the `noexcept` trampoline of `CallbackRegistration`; Doxygen names the thread; a callable is never deleted while SDL may still call it.
- no wrapper stores a raw pointer to another wrapped object.
- `@warning` only for residual rules (raw values from `get()`, use from several threads).
- tests: headless (no windows, no video needed); every wait across threads is bounded by a timeout (`std::condition_variable::wait_for` with a predicate, about 5 s) and the test fails rather than hangs; negative checks ("no further call") sleep a fixed short time (e.g. 100 ms) with a short interval (1-5 ms) and compare counts; shared counters are `std::atomic`. No existing test is weakened or deleted.
- test suites in `test/TimerTest.cpp` are named `TimerTest` and `TimerLifetime` (both start with `Timer`, required by `ctest -R '^Timer'`). Lifetime tests live in `TimerLifetime`.
- documentation (this milestone): `README.md` Status list gets one bullet for `Timer`; `CLAUDE.md` gets `Timer` (backticked) in the RAII wrapper list of its first paragraph (after `Gamepad`) plus one "Things that aren't obvious from one file" bullet headed ``- **`Timer` (`SDL_timer.h`):** ...`` stating the design facts above; `DEVELOPMENT.md` gets exactly one component line in the `## Architecture` component list, after the `**Gamepad**` entry and before `**Lifetime kernel**`, in the existing format starting `- **Timer** (`Timer.h`): ...`. Nothing about progress in `DEVELOPMENT.md`.
- `project(... VERSION 0.1.0)` unchanged. Nothing is pushed. No `sudo`. No edits under `build/`, to `CMakePresets.json`, CI workflows, `tools/`, or `docs/sdl-exclusions.txt`.
- only ONE full build (Windows or WSL gate) at a time on this machine.
- an SDL behavior that contradicts the SDL facts above is a finding: stop and report it (`needs-human`), do not work around it.

## Assumptions
- `detail::CallbackRegistration` and `detail::currentSession` behave as documented in `Memory.h` / `Lifetime.h` (both have their own passing tests).
- the SDL timer thread is available on both CI runners and in WSL (no driver hint needed).
- GoogleTest `TEST`/`TEST_F` with a fixture whose `TearDown` calls `SDL_Quit()` gives each test a fresh timer system (`SDL_Quit` without `SDL_Init` is harmless).

## Out of scope
- the ticks, counter and delay functions of `SDL_timer.h` (excluded; `std::chrono` / `std::this_thread`).
- any change to `Memory.h`, `Lifetime.h` or other existing classes.
- a `release()`, adopting constructor or `borrow()` for `Timer`; querying whether a timer is still running.
- the Emscripten timer implementation.
- version bumps, pushing, CI/preset changes, formatter or lint runs as gates.

## Definition of Done (project)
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
# Timer lifetime tests exist and pass
cmd: ctest --test-dir build -C Release -R '^TimerLifetime' --no-tests=error
expect: exit 0
# Header is listed and documented
cmd: grep -q 'Timer\.h' CMakeLists.txt && grep -q 'Timer' README.md && grep -q 'Timer' CLAUDE.md
expect: exit 0
# Source is listed
cmd: grep -q 'src/Timer\.cpp' CMakeLists.txt
expect: exit 0
# Timer documented by name in README, CLAUDE.md and DEVELOPMENT.md
cmd: grep -qF '`Timer`' README.md && grep -qF '`Timer`' CLAUDE.md && grep -qF '**Timer** (`Timer.h`)' DEVELOPMENT.md
expect: exit 0
# The version is unchanged
cmd: grep -c 'VERSION 0.1.0' CMakeLists.txt
expect: 1
```
