# expansion-m1 — Brief

## Goal
Wrap SDL3's `SDL_hints.h` and `SDL_log.h` in Sdlx (static `Hints` and `Log` classes, the guard `ScopedHint`, the registration `HintCallback`, the guard `LogOutput`), and add `ErrorSaver`, a guard that keeps `SDL_GetError` intact across cleanup code. Every function of the two SDL headers ends up wrapped (called) or excluded with a reason in `docs/sdl-exclusions.txt`.

## Context

### Repository
- Sdlx: C++17 static library, namespace `Sdlx`, RAII wrappers over the SDL3 C API. Repo root `C:\Users\John\Projects\Sdlx` (WSL: `/mnt/c/Users/John/Projects/Sdlx`). Working branch `milestone/1-hints-log-error`.
- SDL pinned at `release-3.4.20`; its sources are at `build/_deps/sdl3-src/` (read-only: never edit anything under `build/` or `out/`). SDL headers: `build/_deps/sdl3-src/include/SDL3/`.
- Layout:
  | Path | Contents |
  |---|---|
  | `include/Sdlx/` | public headers (installed), one class per `<Class>.h`; sources include them by bare name (`#include "Hints.h"`), consumers as `<Sdlx/Hints.h>` |
  | `src/` | one `<Class>.cpp` per header, plus internal headers `Lifetime.h`, `Callbacks.h`, `Take.h`, `GPUCommandBufferState.h`, `GPURenderStateRegistry.h` (not installed) |
  | `test/` | GoogleTest; every `test/*.cpp` is globbed into its own executable `Sdlx_<filename>` (no CMake edit needed for a new test file); `src/` is on the tests' include path; ctest names are `<Suite>.<Test>` (`gtest_discover_tests`, each ctest test runs in its own process) |
  | `tools/` | `build-and-test.sh`, `check-linux.sh`, `SdlCoverage.cmake` |
  | `docs/sdl-exclusions.txt` | coverage accounting file (format below) |
  | `CMakeLists.txt` | lists `PUBLIC_HEADERS` (starts `set(PUBLIC_HEADERS`, entries `    include/Sdlx/<X>.h`, alphabetical), `SOURCES` (entries `    src/<X>.cpp`, alphabetical), `PRIVATE_HEADERS` (internal `src/*.h`) |
  | `AGENTS.md`, `DEVELOPMENT.md`, `README.md` | conventions, developer orientation, usage + `## Status` list |
- New files of this milestone (file convention: class `X` → `include/Sdlx/X.h`, `src/X.cpp`, `test/XTest.cpp`; a header holding several classes is named for the group):
  | File | Holds |
  |---|---|
  | `include/Sdlx/Hints.h`, `src/Hints.cpp`, `test/HintsTest.cpp` | `Hints`, `ScopedHint`, `HintCallback` |
  | `include/Sdlx/Log.h`, `src/Log.cpp`, `test/LogTest.cpp` | `Log`, `LogOutput` |
  | `include/Sdlx/ErrorSaver.h`, `src/ErrorSaver.cpp`, `test/ErrorSaverTest.cpp` | `ErrorSaver` |
  Each header goes in `PUBLIC_HEADERS`, each source in `SOURCES` of `CMakeLists.txt`, in alphabetical position.

### Commands (run from the repository root, Git Bash)
- Gate, Windows: `bash tools/build-and-test.sh` — configures `build/` with CI settings if needed (preset `ci`: warnings as errors, tests on, `CMAKE_VERIFY_INTERFACE_HEADER_SETS`), builds Release, builds `Sdlx_verify_interface_header_sets` (every public header compiles alone with only `include/` on the path), runs all tests with ctest. Exit 0 = pass.
- Gate, Linux: `bash tools/check-linux.sh` — the same inside WSL Ubuntu (preset `ci-linux`, headless). Exit 0 = pass; exit 2 = missing prerequisite.
- Worker build tree (a git worktree has no build tree): `bash tools/build-and-test.sh <short absolute dir outside the worktree>`, e.g. `bash tools/build-and-test.sh ~/sb/<step-id>`. It reuses the primary checkout's fetched sources. Keep the path short (Windows "Filename too long").
- Single test executable: `<build-dir>/test/Release/Sdlx_HintsTest.exe --gtest_filter=Suite.Test` (Windows, multi-config), `<build-dir>/test/Sdlx_HintsTest --gtest_filter=...` (Linux).
- ctest subset: `ctest --test-dir build -C Release -R '^(Hints|ScopedHint|HintCallback|Log|LogOutput|ErrorSaver)' --no-tests=error`.
- Coverage: `cmake -DHEADERS=SDL_hints.h,SDL_log.h -P tools/SdlCoverage.cmake` — exits 1 and prints `missing <header> <function>` for every function of those headers that is neither called (`name(` appears anywhere under `src/` or `include/Sdlx/`) nor listed in `docs/sdl-exclusions.txt`.
- clang-format (not on PATH, not a gate; for changed `.h`/`.cpp` files only): `"/c/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/x64/bin/clang-format.exe" -i <files>` (style file `.clang-format`, Microsoft, 120 columns). Never run it on `.md` or `.txt` files.

### Existing code to imitate (read these before writing; paths exact)
- `include/Sdlx/EventFilter.h`, `src/EventFilter.cpp`: guard that installs a callable as SDL's single callback and restores what it replaced. `LogOutput` copies this shape exactly. Its `reset()`: if SDL's current (function, userdata) is still (own trampoline, own key) → if the replaced function is the same class's trampoline and `detail::findCallback(previousUserdata_)` is empty (that guard ended) → install SDL's initial state; else reinstall the replaced (function, userdata). Then `registration_.reset()`. Its private static `trampoline` calls `detail::findCallback(userdata)` and handles a missing key itself.
- `include/Sdlx/EventWatch.h`, `src/EventWatch.cpp`: registration with add/remove; registers the callable, calls SDL's add with `Registration::trampoline` and `registration_.get()`, resets the registration if add fails; `reset()` calls SDL's remove then `registration_.reset()`. `HintCallback` copies this shape plus a session check.
- `include/Sdlx/Timer.h`, `src/Timer.cpp`: registration that records the session (`std::uint64_t session_`, from `detail::currentSession()`; creation fails if it returns 0) and reads as empty after `SDL_Quit` (`operator bool` defined in the source with `detail::isCurrentSession(session_)`); reset after a session change makes no SDL call. Also shows registering the callable BEFORE the SDL add call, because SDL may call it before the add returns.
- `test/EventFilterTest.cpp`, `test/TimerTest.cpp`: test style (file header comment, `static_assert`s on copy/move/default/explicit-bool traits, `TEST(Suite, Name)`), and how lifetime tests call `SDL_Init`/`SDL_Quit` directly.

### Internal helpers (internal headers; include only from `src/*.cpp` and `test/*.cpp`)
- `src/Callbacks.h`, namespace `Sdlx::detail`:
  - `template <typename R, typename... Args> class CallbackRegistration<R(Args...)>`: `using Function = std::function<R(Args...)>`; `explicit CallbackRegistration(Function)` (empty function → `SDL_InvalidParamError("function")`, registration empty; `std::bad_alloc` → `SDL_OutOfMemory()`, empty); `userdata()` = registry key to pass to SDL; `explicit operator bool`; `unregister()` (never waits; a call in progress keeps its own reference; safe from inside the callable); `static R SDLCALL trampoline(void *userdata, Args...) noexcept` (calls the callable, or returns `R{}` / nothing if the key is not registered); `static R invoke(void *userdata, Args...)`; rvalue conversion `operator std::shared_ptr<void>() &&` hands over the token; `explicit CallbackRegistration(std::shared_ptr<void> token)` turns a token back.
  - free functions: `void *registerCallback(std::shared_ptr<void>)`, `std::shared_ptr<void> findCallback(void *key)`, `bool unregisterCallback(void *key)`, `std::shared_ptr<void> registerCallbackToken(std::shared_ptr<void>)`.
  - The callable stored by `CallbackRegistration<R(Args...)>` is a `Function` object: `*static_cast<Registration::Function *>(detail::findCallback(key).get())`.
- `src/Lifetime.h`, namespace `Sdlx::detail`: `std::uint64_t currentSession() noexcept` (number of the current SDL session, 0 on failure; changes exactly when `SDL_Quit` runs; works without `SDL_Init`); `bool isCurrentSession(std::uint64_t session) noexcept` (makes no SDL call).
- `src/Take.h`: `takeString`, `takeArray`, `takeStrings` (copy SDL-allocated memory and free it). Not needed here: SDL_GetHint returns memory SDL keeps.

### Public/private header rule (applies to every step that touches `include/Sdlx/`)
- No file in `include/Sdlx/` includes `Lifetime.h`, `Callbacks.h`, `Take.h`, `GPUCommandBufferState.h`, `GPURenderStateRegistry.h` or any header in `src/`, directly or indirectly. `Sdlx_verify_interface_header_sets` (built by the gate) compiles each public header with only `include/` on the path and fails otherwise.
- A public header names an internal type only through a forward declaration in its own `namespace detail { ... }` block, behind a pointer. A `CallbackRegistration` is stored as a bare `std::shared_ptr<void> registration_` token: `registration_.get()` is the userdata, `registration_.reset()` unregisters, an rvalue `Registration(...)` assigns to it directly. `Hints.h`, `Log.h`, `ErrorSaver.h` need no forward declarations at all (the session is a plain `std::uint64_t`).
- Any member function that needs an internal header (`detail::isCurrentSession`, `detail::findCallback`, `CallbackRegistration`) is defined in the `.cpp`, not inline.
- A public header includes everything it uses (`<SDL3/SDL.h>`, `<cstdint>`, `<functional>`, `<memory>`, `<optional>`, `<string>` as needed).

### SDL facts (verified in SDL release-3.4.20 sources; line numbers read at that tag, which is pinned)
Hints (`build/_deps/sdl3-src/src/SDL_hints.c`):
- H1 Hints live in one SDL properties set; `SDL_Quit` calls `SDL_QuitHints` (`src/SDL.c` line 740), which destroys it (`SDL_hints.c` line 50): every hint value AND every hint callback is freed. After `SDL_Quit`, `SDL_GetHint` returns the environment variable's value or NULL, and a callback added before the quit is never called again, even if the same hint is set in a later session. `SDL_RemoveHintCallback` after the quit finds no entry and does nothing.
- H2 `SDL_SetHintWithPriority` (line 105): an empty or null name fails only through `CHECK_PARAM` (compiled out under `SDL_DISABLE_INVALID_PARAMS`) with `Parameter 'name' is invalid`. If an environment variable of the same name exists and priority < `SDL_HINT_OVERRIDE`, it fails with `An environment variable is taking priority`. If the hint already has a higher priority (line 127: `priority >= hint->priority` is false), it returns false WITHOUT setting an error and leaves the value unchanged. When the value changes it calls every callback of that hint with (name, oldValue, newValue); setting an equal value calls none. `SDL_SetHint` = priority `SDL_HINT_NORMAL`. Priorities: `SDL_HINT_DEFAULT` < `SDL_HINT_NORMAL` < `SDL_HINT_OVERRIDE` (enum `SDL_HintPriority`).
- H3 `SDL_ResetHint` (line 166): `CHECK_PARAM` on empty/null name (same message). Returns false without an error when the hint was never set (or no hint exists at all). Otherwise calls the callbacks if the value changes (new value = environment variable or NULL), sets value NULL and priority `SDL_HINT_DEFAULT`, returns true. `SDL_ResetHints` (line 248) does this for every hint.
- H4 `SDL_GetHint` (line 258): NULL name → NULL. Returns the environment variable's value unless the hint has priority `SDL_HINT_OVERRIDE`; NULL when unset; `""` when set to the empty string — so NULL vs `""` tells unset from empty. The returned pointer is SDL-owned; the SDL header documents it as valid only until the hint changes, so Sdlx copies it. `SDL_GetHintBoolean(name, default)`: default if unset or empty, false for `"0"` or case-insensitive `"false"`, else true.
- H5 `SDL_AddHintCallback` (line 317): `CHECK_PARAM` on empty/null name (`Parameter 'name' is invalid`) and null callback. It first removes an identical (name, callback, userdata) entry, adds the entry, then calls the callback ONCE before returning (line 367) as `callback(userdata, name, value, value)` with the current value (may be NULL). So the callable must be registered before the add call, and it runs inside the `HintCallback` constructor.
- H6 `SDL_RemoveHintCallback(name, callback, userdata)` (line 374) removes the entry whose callback AND userdata both match (line 390), looked up under that name; it sets no error.
- H7 Callbacks run on the thread that changes the hint (`SDL_SetHint*`, `SDL_ResetHint`, `SDL_ResetHints`, or the add), while SDL holds the hint properties lock (`SDL_LockProperties`, a recursive mutex). SDL saves `entry->next` before each call (line 134), so a callback may remove ITS OWN entry during the call, but removing another entry of the same hint during the call makes SDL read freed memory.
Log (`build/_deps/sdl3-src/src/SDL_log.c`):
- L1 SDL's log state initializes lazily on the first of `SDL_SetLogPriorities`, `SDL_SetLogPriority`, `SDL_GetLogPriority`, `SDL_ResetLogPriorities` or a message call (`SDL_CheckInitLog`, line 170); `SDL_Init` does not do it. Initialization (`SDL_InitLog`, line 132) creates SDL's log mutexes and adds a hint callback on `SDL_HINT_LOGGING` (line 142), which (H5) immediately calls `SDL_ResetLogPriorities`. `SDL_SetLogPriorityPrefix`, `SDL_GetLogOutputFunction` and `SDL_SetLogOutputFunction` do NOT initialize it; while it is uninitialized their mutex is NULL and they lock nothing.
- L2 `SDL_Quit` calls `SDL_QuitLog` (`src/SDL.c` line 739; `SDL_log.c` line 147). Only if the log was initialized: it frees custom-category priorities and all priority prefixes, destroys the mutexes and marks the log uninitialized. Built-in category priorities are not cleared then, but the next log call after the quit reinitializes, which resets every priority (L1). Net effect: after `SDL_Quit`, priorities read as SDL's defaults and prefixes are SDL's defaults — provided the log was initialized before the quit.
- L3 `SDL_QuitLog` does NOT reset the output function: `SDL_log_function`/`SDL_log_userdata` (line 70, initially `SDL_LogOutput` with NULL userdata) survive `SDL_Quit`, and messages logged after the quit still reach it. So a `LogOutput` must keep its callable valid until it ends, whatever the session; it uses no session check.
- L4 Defaults after `SDL_ResetLogPriorities` (line 376), with no `SDL_LOGGING` hint/env and no `DEBUG_INVOCATION` env: `SDL_LOG_CATEGORY_APPLICATION` → INFO, `SDL_LOG_CATEGORY_ASSERT` → WARN, `SDL_LOG_CATEGORY_TEST` → VERBOSE, every other built-in and every custom category → ERROR. Tests must not hard-code these: read the baseline with `Log::getPriority` after `Log::resetPriorities()`.
- L5 `SDL_LogMessageV` (line 587): returns if the output function is NULL; drops the message if priority < `SDL_GetLogPriority(category)`; formats; removes one trailing `"\n"` or `"\r\n"`; then calls the output function as `function(userdata, category, priority, message)` while holding SDL's log-function mutex (line 644; SDL mutexes are recursive). So `SDL_SetLogOutputFunction` (line 831), which takes the same mutex, blocks while another thread is inside the output function (when the log is initialized). The priority prefix (`SDL_SetLogPriorityPrefix`) is applied only inside SDL's default output function (`GetLogPriorityPrefix`, line 442); a custom output function receives the message without it.
- L6 `SDL_SetLogPriorityPrefix` (line 464): `CHECK_PARAM` on priority ≤ `SDL_LOG_PRIORITY_INVALID` or ≥ `SDL_LOG_PRIORITY_COUNT` → `Parameter 'priority' is invalid`. A null or empty prefix sets the empty prefix (no prefix); there is no function that restores the default prefix except `SDL_Quit` (L2).
- L7 `SDL_GetDefaultLogOutputFunction()` (line 812) returns SDL's default output function, which ignores its userdata. `SDL_GetLogOutputFunction(&fn, &userdata)` (line 817) reads the current pair.
- L8 `SDL_Log`, `SDL_LogTrace` … `SDL_LogCritical` and `SDL_LogMessage` are printf-style variadics that all forward to `SDL_LogMessageV`; `SDL_Log` uses `SDL_LOG_CATEGORY_APPLICATION`, `SDL_LOG_PRIORITY_INFO`.
Errors (`build/_deps/sdl3-src/src/SDL_error.c`, `src/thread/SDL_thread.c`):
- E1 The error string is thread-local (TLS buffer, `SDL_GetErrBuf`). `SDL_GetError()` returns `""` if the thread has none. `SDL_SetError("%s", text)` sets it (SDL writes the new error into the other slot, so passing `SDL_GetError()`'s own pointer is safe).
- E2 `SDL_Quit` ends with `SDL_QuitMainThread` → `SDL_QuitTLSData` → `SDL_CleanupTLS` (`src/SDL.c` lines 743, 326), which frees the calling thread's TLS, so `SDL_GetError()` returns `""` on that thread after `SDL_Quit`.
- E3 `SDL_InvalidParamError("x")` is an SDL macro for `SDL_SetError("Parameter '%s' is invalid", "x")`; `SDL_OutOfMemory()` sets `Out of memory`.

### SDL functions of this milestone (26; all must end wrapped or excluded)
- `SDL_hints.h` (8, all wrapped): `SDL_SetHintWithPriority`, `SDL_SetHint`, `SDL_ResetHint`, `SDL_ResetHints`, `SDL_GetHint`, `SDL_GetHintBoolean`, `SDL_AddHintCallback`, `SDL_RemoveHintCallback`.
- `SDL_log.h` wrapped (9): `SDL_SetLogPriorities`, `SDL_SetLogPriority`, `SDL_GetLogPriority`, `SDL_ResetLogPriorities`, `SDL_SetLogPriorityPrefix`, `SDL_LogMessage`, `SDL_GetDefaultLogOutputFunction`, `SDL_GetLogOutputFunction`, `SDL_SetLogOutputFunction`.
- `SDL_log.h` excluded (9): `SDL_Log`, `SDL_LogTrace`, `SDL_LogVerbose`, `SDL_LogDebug`, `SDL_LogInfo`, `SDL_LogWarn`, `SDL_LogError`, `SDL_LogCritical`, `SDL_LogMessageV`.
- `SDL_error.h` stays a header-level `excluded` entry (line `excluded SDL_error.h       the error string is read with SDL_GetError directly`); calling `SDL_GetError`/`SDL_SetError` is fine.

### Design (the API to build; names, signatures and behavior are fixed)
All in namespace `Sdlx`. Every class/function gets `//!` Doxygen comments with `@param` for every parameter and `@return` where it returns; every callback's comment names the thread it runs on; unenforceable rules go in `@warning` only. All functions `noexcept` unless they must allocate in a way they cannot recover from (follow `EventFilter`: catch `std::bad_alloc`, call `SDL_OutOfMemory()`, leave the object empty — except `ErrorSaver`, see below).

`Hints` (`Hints.h`; static members only; `Hints() = delete;` as in `include/Sdlx/Keyboard.h`):
| Member | Behavior |
|---|---|
| `static bool set(std::string const &name, std::string const &value) noexcept` | `SDL_SetHint`. Refuses an empty name first: `SDL_InvalidParamError("name")`, returns false. |
| `static bool set(std::string const &name, std::string const &value, SDL_HintPriority priority) noexcept` | `SDL_SetHintWithPriority`; same name check. Doc: returns false without setting an error when the hint holds a higher priority (H2). |
| `static std::optional<std::string> get(std::string const &name)` | copy of `SDL_GetHint`; `std::nullopt` when SDL returns NULL (unset), `""` when set empty. |
| `static bool getBoolean(std::string const &name, bool defaultValue) noexcept` | `SDL_GetHintBoolean`. |
| `static bool reset(std::string const &name) noexcept` | `SDL_ResetHint`; same name check. Doc: false without an error for a hint never set (H3). |
| `static void resetAll() noexcept` | `SDL_ResetHints`. |

`ScopedHint` (`Hints.h`; guard; move-only; not copyable):
- members: `ScopedHint() noexcept` (empty); `ScopedHint(std::string const &name, std::string const &value) noexcept` (priority `SDL_HINT_NORMAL`); `ScopedHint(std::string const &name, std::string const &value, SDL_HintPriority priority) noexcept`; move constructor and move assignment (assignment ends this guard first; source left empty); destructor ends it; `explicit operator bool() const noexcept` (active and session current; defined in the .cpp); `void reset() noexcept` (ends it now; idempotent).
- private state: `std::string name_`, `std::optional<std::string> previous_`, `SDL_HintPriority priority_`, `std::uint64_t session_ = 0`, `bool active_ = false`.
- construct: empty name → `SDL_InvalidParamError("name")`, empty guard. `session = detail::currentSession()`; 0 → empty guard. `previous_ = copy of SDL_GetHint(name)` (nullopt if NULL). Then `SDL_SetHintWithPriority(name, value, priority)`; false → empty guard (nothing to restore; SDL's error, if any, stays). True → active.
- end (`reset`, destructor, move-assigned over): if active and `detail::isCurrentSession(session_)`: under an `ErrorSaver` (so a failing restore never overwrites `SDL_GetError`): if `previous_` is nullopt → `SDL_ResetHint(name_)`; else `SDL_SetHintWithPriority(name_, previous_->c_str(), priority_)`. If the session changed (`SDL_Quit` erased all hints, H1) → no SDL call (never write an old session's value into a later one). Then inactive.
- nesting: guards of one name nest when they end in reverse order of creation (LIFO); each restores what it saw when made.
- `@warning`s: end in LIFO order (out-of-order ending restores stale values); SDL cannot report a hint's priority, so after restoring a previous value the hint keeps this guard's priority; a previous value that came from an environment variable is restored as a hint value; reading the previous value and setting the new one is not atomic across threads.

`HintCallback` (`Hints.h`; registration; move-only):
- `using Function = std::function<void(char const *name, char const *oldValue, char const *newValue)>;` — `oldValue`/`newValue` are nullptr when the hint is unset; pointers valid only during the call.
- members: `HintCallback() noexcept`; `HintCallback(std::string name, Function function) noexcept`; move constructor/assignment (assignment ends this one first); destructor; `explicit operator bool() const noexcept` (registered and session current; defined in .cpp); `void reset() noexcept`.
- private state: `std::string name_`, `std::uint64_t session_ = 0`, `std::shared_ptr<void> registration_` (token of `detail::CallbackRegistration<void(char const *, char const *, char const *)>`).
- construct: empty function → `SDL_InvalidParamError("function")` (the registration does it), empty; empty name → `SDL_InvalidParamError("name")`, empty; `session = detail::currentSession()`, 0 → empty; register the callable FIRST (H5), then `SDL_AddHintCallback(name.c_str(), Registration::trampoline, registration_.get())`; false → `registration_.reset()`, empty. The callable runs once inside the constructor (H5).
- end: if registered and `detail::isCurrentSession(session_)` → `SDL_RemoveHintCallback(name_.c_str(), Registration::trampoline, registration_.get())` (exact triple, H6); then `registration_.reset()`. After a session change: no SDL call, just unregister (SDL already freed the entry, H1).
- Doc: runs on the thread that changes the hint, with SDL's hint lock held (H7); `@warning`: the callable may reset its own `HintCallback` but must not end another `HintCallback` of the same hint during a call (H7), and must not wait for another thread that changes hints.

`Log` (`Log.h`; static members only; `Log() = delete;`):
| Member | Behavior |
|---|---|
| `static void log(std::string const &message) noexcept` | `SDL_LogMessage(SDL_LOG_CATEGORY_APPLICATION, SDL_LOG_PRIORITY_INFO, "%s", message.c_str())` (what `SDL_Log` does) |
| `static void trace/verbose/debug/info/warn/error/critical(int category, std::string const &message) noexcept` (7 functions) | `SDL_LogMessage(category, SDL_LOG_PRIORITY_<X>, "%s", message.c_str())` |
| `static void message(int category, SDL_LogPriority priority, std::string const &message) noexcept` | `SDL_LogMessage(category, priority, "%s", message.c_str())` |
| `static void setPriorities(SDL_LogPriority priority) noexcept` | `SDL_SetLogPriorities` (all categories) |
| `static void setPriority(int category, SDL_LogPriority priority) noexcept` | `SDL_SetLogPriority` |
| `static SDL_LogPriority getPriority(int category) noexcept` | `SDL_GetLogPriority` |
| `static void resetPriorities() noexcept` | `SDL_ResetLogPriorities` |
| `static bool setPriorityPrefix(SDL_LogPriority priority, std::string const &prefix) noexcept` | refuses priority ≤ `SDL_LOG_PRIORITY_INVALID` or ≥ `SDL_LOG_PRIORITY_COUNT` first: `SDL_InvalidParamError("priority")`, false (L6). Then calls `SDL_GetLogPriority(SDL_LOG_CATEGORY_APPLICATION)` to make SDL initialize its log state (L1), so the prefix is set under SDL's lock and freed by the next `SDL_Quit` (L2), then `SDL_SetLogPriorityPrefix`. Doc: an empty prefix means no prefix; only `SDL_Quit` restores the defaults; the prefix appears only in SDL's default output. |
| `static void defaultOutput(int category, SDL_LogPriority priority, std::string const &message) noexcept` | `SDL_GetDefaultLogOutputFunction()(nullptr, category, priority, message.c_str())`: writes with SDL's default output, bypassing the priority filter and the current output function (for a `LogOutput` callable that also wants SDL's output). |
Doc on the message functions: the text is passed as `"%s"` (no printf formatting; format with C++ first); SDL drops one trailing newline (L5).

`LogOutput` (`Log.h`; guard; move-only; shape of `EventFilter`):
- `using Function = std::function<void(int category, SDL_LogPriority priority, char const *message)>;` — message valid only during the call.
- members: `LogOutput() noexcept`; `explicit LogOutput(Function function) noexcept`; move constructor/assignment (assignment ends this one first); destructor; `explicit operator bool() const noexcept` (registration held; no session check, L3); `void reset() noexcept`.
- private state: `std::shared_ptr<void> registration_` (token of `detail::CallbackRegistration<void(int, SDL_LogPriority, char const *)>`), `SDL_LogOutputFunction previousFunction_ = nullptr`, `void *previousUserdata_ = nullptr`, private `static void SDLCALL trampoline(void *userdata, int category, SDL_LogPriority priority, char const *message) noexcept`.
- construct: empty function → `SDL_InvalidParamError("function")`, empty. Register. Call `SDL_GetLogPriority(SDL_LOG_CATEGORY_APPLICATION)` so SDL's log mutex exists (L1). `SDL_GetLogOutputFunction(&previousFunction_, &previousUserdata_)`, then `SDL_SetLogOutputFunction(&LogOutput::trampoline, registration_.get())`.
- trampoline: `detail::findCallback(userdata)`; found → call the `Function`; not found (an ended guard whose pair someone else reinstalled) → forward to `SDL_GetDefaultLogOutputFunction()(nullptr, category, priority, message)` so the message is not lost.
- end: if registered: read the current pair with `SDL_GetLogOutputFunction`; if it is (own trampoline, own key) → if `previousFunction_ == &LogOutput::trampoline` and `!detail::findCallback(previousUserdata_)` → `SDL_SetLogOutputFunction(SDL_GetDefaultLogOutputFunction(), nullptr)` (SDL's initial state); else `SDL_SetLogOutputFunction(previousFunction_, previousUserdata_)`. If another function replaced it, change nothing. Then `registration_.reset()`. No session check: SDL keeps the output function across `SDL_Quit` (L3).
- Doc: runs on whichever thread logs, inside SDL's log-function mutex (calls are serialized while SDL's log is initialized), possibly during `SDL_Quit`; `@warning`s: the callable must not log through SDL (it would recurse into itself) and should make no other SDL call; reading and replacing the current function is not atomic against other threads changing it.

`ErrorSaver` (`ErrorSaver.h`; guard; move-only):
- members: `ErrorSaver() noexcept` (copies `SDL_GetError()` into `saved_` and becomes active; on `std::bad_alloc` it becomes empty and calls NO SDL function, so the error is left untouched); move constructor/assignment (assignment restores this one first; source left empty); destructor restores; `explicit operator bool() const noexcept` (active); `std::string const &saved() const noexcept` (the copy); `void reset() noexcept` (restores now with `SDL_SetError("%s", saved_.c_str())` and becomes empty; idempotent); `void release() noexcept` (becomes empty without restoring).
- private state: `std::string saved_`, `bool active_ = false`.
- No session check: the error string is plain thread-local data, and restoring after `SDL_Quit` (which cleared it, E2) is the point.
- `@warning`: the error string is thread-local (E1), so an ErrorSaver must end on the thread that made it.

### Tests (headless; GoogleTest; style of `test/EventFilterTest.cpp`)
- Files and suites: `test/HintsTest.cpp` → suites `HintsTest`, `HintsLifetime`, `ScopedHintTest`, `ScopedHintLifetime`, `HintCallbackTest`, `HintCallbackLifetime`; `test/LogTest.cpp` → `LogTest`, `LogLifetime`, `LogOutputTest`, `LogOutputLifetime`; `test/ErrorSaverTest.cpp` → `ErrorSaverTest`, `ErrorSaverLifetime`. Every suite name starts with `Hints`, `ScopedHint`, `HintCallback`, `Log`, `LogOutput` or `ErrorSaver`.
- `static_assert`s per class: not copy-constructible, nothrow move-constructible, nothrow default-constructible, not implicitly convertible to bool.
- Hint names unique to these tests, e.g. `constexpr char const *TEST_HINT = "SDLX_TEST_HINT_A";` (any name works; SDL also reads an environment variable of that name, which is unset). Log category unique to these tests: `constexpr int TEST_CATEGORY = SDL_LOG_CATEGORY_CUSTOM + 42;`. Never use real SDL hints or built-in categories in assertions.
- Restore global state at the end of every test: reset each hint set (`SDL_ResetHint`), end every guard, `SDL_ResetLogPriorities()` after changing priorities, and end with `SDL_Quit()` in a test that set a priority prefix (L2; `Log::setPriorityPrefix` initializes the log so the quit frees it).
- A `LogOutput` callable may also receive SDL's own messages: filter on `TEST_CATEGORY`.
- Lifetime tests ("across `SDL_Quit`") call `SDL_Init(0)` (or nothing) and `SDL_Quit()` directly with the object alive, then assert:
  - `HintsLifetime`: a hint set before `SDL_Quit` reads `std::nullopt` after it (H1); also an `SDL behavior` test that a set with lower priority than the current one returns false and leaves the value (H2), and that the callback runs once inside add (H5).
  - `ScopedHintLifetime`: a guard alive at `SDL_Quit` reads false afterwards; ending it makes no SDL call: the hint stays unset after it ends, and a value set for that name in the new session is left untouched.
  - `HintCallbackLifetime`: after `SDL_Quit` the object reads false, setting the hint again does not call the callable, and ending it is harmless.
  - `LogLifetime`: after `SDL_Quit`, `Log::getPriority(TEST_CATEGORY)` equals the baseline read after `Log::resetPriorities()` (log initialized before the quit, L2).
  - `LogOutputLifetime`: a guard alive across `SDL_Quit` still receives messages logged after the quit (L3) and reads true; ending it afterwards restores the function it replaced (`SDL_GetLogOutputFunction` reports `SDL_GetDefaultLogOutputFunction()` and nullptr when it replaced the initial state).
  - `ErrorSaverLifetime`: `SDL_SetError("saved")`, make an ErrorSaver, `SDL_Quit()` → `SDL_GetError()` is `""` (E2), end the ErrorSaver → `SDL_GetError()` is `"saved"`.
- Also cover: empty objects, refused arguments with SDL's exact messages (`Parameter 'name' is invalid`, `Parameter 'function' is invalid`, `Parameter 'priority' is invalid`), moves (moved-from empty and inert), `reset` idempotence, `Hints::get` unset vs empty, `getBoolean`, `resetAll`, ScopedHint restore-previous / reset-when-unset / LIFO nesting of two guards / failed set (lower priority) leaves an empty guard that restores nothing, HintCallback old/new values and the thread it runs on (change the hint from a `std::thread`, record `std::this_thread::get_id()`, join), HintCallback seeing a ScopedHint's set and restore, priority filtering through a `LogOutput`, LogOutput nesting (B over A; ending B restores A; ending A first then B restores SDL's default), the thread a LogOutput callable runs on, ErrorSaver `release`, `saved`, restore of `""`, move.
- Every cross-thread wait has a timeout (join a thread that finishes on its own; no unbounded polling loops).

### Coverage file `docs/sdl-exclusions.txt`
- Format: one entry per line; `#` comment lines and blank lines ignored; fields separated by spaces/tabs; `excluded <entry> <reason>` (reason required), `deferred <entry> <item>`. `<entry>` = header, exact function name, or prefix ending in `*`. The file must not contain `;`, `[` or `]`. Duplicate entries and entries matching no declared function are errors.
- Current lines to delete (in the `# Deferred headers` group): `deferred SDL_hints.h       2.1` and `deferred SDL_log.h         2.1`.
- Add a comment group (e.g. `# Printf-style loggers, Log takes a formatted std::string`) with one `excluded` line for each of the 9 excluded log functions listed above, reason e.g. `printf-style variadic, Log statics pass a formatted std::string to SDL_LogMessage` (for `SDL_LogMessageV`: `va_list form of SDL_LogMessage, Log statics pass a formatted std::string`).

### Documentation updates
- `README.md` `## Status` list: one bullet for hints (`Hints`, `ScopedHint`, `HintCallback`), one for logging (`Log`, `LogOutput`), one for `ErrorSaver`, in the list's existing style (lines start `- `, wrapped at 120 columns).
- `AGENTS.md`: first paragraph — add `ScopedHint`, `HintCallback`, `LogOutput` and `ErrorSaver` to the list of RAII wrappers (before "are the only RAII wrappers so far"), and `Hints` and `Log` to the classes that "have only static functions" (currently "`Video`, `Keyboard` and `Mouse` have only static functions"). Section `## Things that aren't obvious from one file`: add three bullets in the existing style (`- **Title (header, SDL header):** ...`): hints (`Hints.h`, `SDL_hints.h`: copy on get / nullopt for unset; ScopedHint session check, LIFO, restore under ErrorSaver, priority residual; HintCallback registered before add, called once in add, exact triple on remove, thread and lock, dropped at `SDL_Quit`), log (`Log.h`, `SDL_log.h`: `"%s"` messages, lazy init and why `setPriorityPrefix`/`LogOutput` initialize it, quit resets priorities and prefixes, output function survives quit so `LogOutput` has no session check, EventFilter-style restore, trampoline fallback to the default output), `ErrorSaver` (`ErrorSaver.h`: thread-local, `SDL_Quit` clears the quitting thread's error, use in cleanup paths). Must contain the literal words `LogOutput` and `ErrorSaver`.
- `DEVELOPMENT.md` `## Architecture` component list (bullets `- **Name** (`Header.h`): ...`, e.g. the `**Timer**` bullet): one bullet each for **Hints** (`Hints.h`), **Log** (`Log.h`), **ErrorSaver** (`ErrorSaver.h`), placed before `- **Lifetime kernel**`. Nothing about progress.
- Doxygen reads `src/` and `include/Sdlx/` and must stay warning-free: every public declaration documented, `@param` names matching the parameters.

## Constraints
- C++17, no compiler extensions; MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic` with zero warnings (the gate builds with warnings as errors). Trampolines are `noexcept` and declared `SDLCALL`.
- Public/private header rule above (hard; the gate's `Sdlx_verify_interface_header_sets` fails otherwise).
- No exceptions thrown. A failed constructor leaves an empty object; functions return SDL's `bool` or a sentinel; the caller reads `SDL_GetError`. Never overwrite `SDL_GetError` in a cleanup path (destructor, `reset`, move-assignment over an active object).
- Callbacks: `std::function` behind a `noexcept` trampoline (a callable that throws terminates the program); the callable is never freed while SDL may still call it (CallbackRegistration guarantees this; unregister only after the SDL remove/replace call).
- Returned memory: `std::string` / `std::optional<std::string>` copies; never a raw pointer the caller must free.
- Naming (`AGENTS.md` § Style): PascalCase types; camelCase functions; class members camelCase with `_` suffix (`name_`, `session_`); file-scope variables `g_` prefix; class/function-scope statics `s_` prefix; compile-time constants, macros and enum values UPPER_SNAKE_CASE; plain SDL types and enums (`SDL_HintPriority`, `SDL_LogPriority`, `SDL_LogOutputFunction`) used as they are.
- Doxygen `//!` comments with `@param` for every parameter; zero Doxygen warnings.
- Tests headless: no window, no hardware, no UI. Existing tests are not modified (other test files set hints with raw SDL calls; do not convert them). No existing test weakened or deleted.
- Do not change `project(... VERSION ...)` in `CMakeLists.txt` (`VERSION 0.0.1`; a change triggers a release tag). Do not change `CMakePresets.json`, CI workflows, or anything under `build/`/`out/`.
- Do not convert existing Sdlx cleanup code to use `ErrorSaver` (only `ScopedHint` uses it in this milestone).
- git: commit only; never push; never use `sudo`.
- Memory: the host has run out of memory when several builds ran at once; run one build at a time per machine where possible.
- An SDL behavior observed to differ from the SDL facts above is a finding: report it (worker: `status: fail` with evidence) rather than working around it.

## Assumptions
- SDL stays at `release-3.4.20` for this milestone; the SDL facts above hold for it.
- `ScopedHint` and `HintCallback` use the kernel's session check (an object from before `SDL_Quit` reads empty and makes no SDL call), because `SDL_Quit` erases hints and hint callbacks; `LogOutput` and `ErrorSaver` use none, because SDL keeps the output function across `SDL_Quit` and the error string is plain thread-local data.
- The `HintCallback` and `LogOutput` callables take `char const *` arguments (SDL's pointers, valid during the call), and `Hints::get` returns `std::optional<std::string>`.
- No test environment sets `SDL_LOGGING`, `DEBUG_INVOCATION` or the test hint names; tests still avoid hard-coding SDL's default priorities.

## Out of scope
- `SDL_error.h` wrappers (`SDL_ClearError`, `SDL_OutOfMemory`, `SDL_SetErrorV`): the header stays excluded.
- printf-style formatting in the public API.
- Converting existing tests or existing wrappers to `ScopedHint`, `HintCallback`, `LogOutput` or `ErrorSaver`.
- Any other SDL header; later milestones of the `expansion` project; version bumps, releases, pushing, CI or preset changes.
- clang-format, clang-tidy and Doxygen as automated gates.

## Definition of Done (project)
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
