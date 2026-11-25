# implementation-m6 — Brief

## Goal
Milestone 6 (Properties, design reference item 1.2) of the Sdlx implementation project: wrap SDL's property sets (`SDL_properties.h`, 21 functions) as a new move-only class `Properties` (owner of an `SDL_PropertiesID`, with `borrow`, `global`, `create`, typed set/get, `has`, `getType`, `clear`, `copyTo`, `names()`, a pointer property with a `std::function` cleanup, and `Properties::Lock`), then sweep the existing classes so that no public function takes or returns a raw `SDL_PropertiesID`: every `getProperties()` returns a borrowed `Properties`, and every constructor or function that took an `SDL_PropertiesID` takes a `Properties const &`. Why: property IDs are passed raw through the public API today, nothing stops an application from destroying a set an SDL object owns, and `SDL_properties.h` must be fully wrapped.

## Context

### Repository
- product: Sdlx, a C++17 static library wrapping SDL3 (namespace `Sdlx`). Primary checkout: `C:/Users/John/Projects/Sdlx` (Git Bash `/c/Users/John/Projects/Sdlx`; WSL `/mnt/c/Users/John/Projects/Sdlx`).
- working branch: `milestone/6-properties`, starting commit `6624aa86a570957a090c4f521966f8256bf82495` (equal to `develop` at seeding). Integration branch `develop`; remote default `master`. Nothing is pushed.
- layout: `include/Sdlx/*.h` public headers (28 at the start, incl. `Lifetime.h`, `Memory.h`, `Library.h`, `Subsystem.h`); `src/*.cpp` (one per header); `test/*.cpp` (each file becomes its own executable `Sdlx_<filename>`; `test/CMakeLists.txt` globs `*.cpp` and is NOT edited); `tools/` (`build-and-test.sh`, `check-linux.sh`, `SdlCoverage.cmake`); `docs/` (design reference, `sdl-exclusions.txt`); `implementation-artifacts/` (pipeline artifacts); `CMakeLists.txt`; `CMakePresets.json`; `CLAUDE.md`; `DEVELOPMENT.md`; `README.md`.
- at the start: `ctest --test-dir build -C Release -N` reports `Total Tests: 657`; none match `^Properties` (the existing test `SurfaceTest.Properties` does not start with `Properties`). Primary `build/` is configured with preset `ci` (Visual Studio 17 2022, `Sdlx_WARNINGS_AS_ERRORS=ON`, header verification on). `include/Sdlx/Properties.h`, `src/Properties.cpp`, `test/PropertiesTest.cpp` do not exist.
- coverage at the start: `cmake -DHEADERS=SDL_properties.h -P tools/SdlCoverage.cmake` → `SDL_properties.h 21 5 0 0 16`. Already "wrapped" through `src/Lifetime.cpp`: `SDL_GetGlobalProperties`, `SDL_LockProperties`, `SDL_UnlockProperties`, `SDL_SetPointerPropertyWithCleanup`, `SDL_GetPointerProperty`. Missing: `SDL_ClearProperty SDL_CopyProperties SDL_CreateProperties SDL_DestroyProperties SDL_EnumerateProperties SDL_GetBooleanProperty SDL_GetFloatProperty SDL_GetNumberProperty SDL_GetPropertyType SDL_GetStringProperty SDL_HasProperty SDL_SetBooleanProperty SDL_SetFloatProperty SDL_SetNumberProperty SDL_SetPointerProperty SDL_SetStringProperty`. The script counts any `SDL_Name(` text under `src/` and `include/Sdlx/`, comments included. This milestone calls ALL 21 functions in real (non-comment) code of `include/Sdlx/Properties.h` + `src/Properties.cpp`. `docs/sdl-exclusions.txt` is NOT changed.
- `CMakeLists.txt`: `set(PUBLIC_HEADERS ...)` (line 144 at the starting commit, one `    include/Sdlx/X.h` per line, alphabetical) and `set(SOURCES ...)` (line 175, one `    src/X.cpp` per line). Add `    include/Sdlx/Properties.h` directly after `    include/Sdlx/Palette.h` (before `    include/Sdlx/Renderer.h`), and `    src/Properties.cpp` directly after `    src/Palette.cpp` (before `    src/Renderer.cpp`). Line numbers were read at the starting commit and shift with edits: locate by the `set(` lines and the neighbor entries. `PUBLIC_HEADERS` is the installed header set and the set `Sdlx_verify_interface_header_sets` compiles one header at a time. Change nothing else in `CMakeLists.txt` (never `project(... VERSION 0.1.0 ...)`).
- `test/CMakeLists.txt` uses `file(GLOB SOURCES "*.cpp")` without `CONFIGURE_DEPENDS`: a new `test/*.cpp` is seen only when CMake re-runs. Editing `CMakeLists.txt` (the header/source entries) makes the next build re-run CMake, which picks it up. If `Sdlx_PropertiesTest` is unknown to a tree, re-run `cmake <tree>` once. Tests are registered by `gtest_discover_tests`: CTest names are `<Suite>.<Test>`, so `ctest -R '^Properties'` selects every suite whose name starts with `Properties`.
- private include path `include/Sdlx` (library sources: `#include "Properties.h"`); public include path `include` (tests and consumers: `#include <Sdlx/Properties.h>`). Public headers include sibling headers by bare name (`#include "Properties.h"`, as `Surface.h` does `#include "Palette.h"`).

### Commands (Git Bash, from a checkout or worktree root)
- Windows gate: `MSBUILDDISABLENODEREUSE=1 bash tools/build-and-test.sh [<build-dir>]` — configures the tree with preset `ci` only if its cache lacks the CI settings, builds Release (warnings as errors), builds `Sdlx_verify_interface_header_sets` (every public header compiles on its own), runs every test with `ctest --output-on-failure --no-tests=error`. Exit 0 only if all pass. Default build dir: the checkout's `build/`.
- Linux gate: `bash tools/check-linux.sh` — builds and tests the checkout containing the script inside WSL distro `Ubuntu` (preset `ci-linux`, headless, g++ 11.4 with `-Wall -Wextra -Wpedantic` as errors; build tree `~/sdlx-wsl/build/<checkout name>-<hash>`, dependency cache `~/sdlx-wsl/deps`, offline once cached). Exit 0 only if build, header verification and tests pass.
- GATE RULE (supervisor and workers): every run of `tools/build-and-test.sh` or `tools/check-linux.sh` runs in the FOREGROUND — never `run_in_background` — and no two builds ever run at the same time (finish one, then start the next; the Windows and Linux gates one after the other). Claude Code kills idle background shells under host memory pressure, which has killed gate runs in milestones 1 and 3.
- worker build tree (a worktree has no build tree). Full form: `MSBUILDDISABLENODEREUSE=1 bash tools/build-and-test.sh C:/Users/John/sb/m6-<step id>` (reuses the primary checkout's `build/_deps` sources, no network; compiles SDL3 from source — minutes — then all tests). Targeted form, cheaper, run from the worktree root:
  ```sh
  B=C:/Users/John/sb/m6-<step id>
  D=C:/Users/John/Projects/Sdlx/build/_deps
  cmake --preset ci -B "$B" -DFETCHCONTENT_SOURCE_DIR_SDL3=$D/sdl3-src -DFETCHCONTENT_SOURCE_DIR_SDL3_IMAGE=$D/sdl3_image-src -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=$D/googletest-src
  MSBUILDDISABLENODEREUSE=1 cmake --build "$B" --config Release --parallel 8 --target <Sdlx_PropertiesTest | Sdlx_WindowTest | Sdlx_RendererTest | Sdlx_TextureTest | Sdlx_SurfaceTest | Sdlx_GPUDeviceTest>
  MSBUILDDISABLENODEREUSE=1 cmake --build "$B" --config Release --parallel 8 --target Sdlx_verify_interface_header_sets
  ctest --test-dir "$B" -C Release -R '<^Properties | ^Window | ...>' --output-on-failure --no-tests=error
  "$B/test/Release/Sdlx_<Name>Test.exe" --gtest_brief=1
  ```
  `cmake --preset` must run with the worktree root as current directory. An existing tree is reused by re-running only the build/test lines. Finish with the full form (all tests) before reporting `pass`, because the sweep changes headers that many tests include.
- one test: `ctest --test-dir <tree> -C Release -R '^Suite\.Name$'`, or `<tree>/test/Release/Sdlx_<Name>Test.exe --gtest_filter=Suite.Name`.
- whole executable as ONE process (all its tests share one process; this must also pass): `<tree>/test/Release/Sdlx_<Name>Test.exe --gtest_brief=1`.
- coverage: `cmake -DHEADERS=SDL_properties.h -P tools/SdlCoverage.cmake` (exit 0 = nothing missing).
- clang-format (Microsoft style, 120 columns, `.clang-format`) is not on PATH; optional, C++ files only: `"/c/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/x64/bin/clang-format.exe" -i <file>`. Never run it (or any formatter) on Markdown or CMake files.
- Doxygen 1.18.0 is on PATH; not a gate, but the new and changed headers must document everything (zero warnings is a project rule CI checks at project end).

### Host environment
- Windows 11, Git Bash; 16 cores, 15.7 GB RAM (often ~5 GB free); WSL2 `Ubuntu` 22.04 with ~7 GB. `core.autocrlf=true` (working-tree text files may be CRLF; git normalizes on commit); `.gitattributes` forces LF only for `*.sh`.
- memory hazard: two compile-heavy processes at once (two builds, a build and a gate, the Windows and WSL gates overlapping) exhausted memory in milestones 1 and 3, and Claude Code killed the run including background shells. At most one compile-heavy process on the machine at a time; `MSBUILDDISABLENODEREUSE=1` for every Windows build.
- worker worktrees: `C:/Users/John/Projects/worktrees/implementation-m6-<step id>`; worker build trees: `C:/Users/John/sb/m6-<step id>` (short path outside the worktree; a long path breaks the SDL3_image clone). Never write under the primary checkout's `build/` from a worker.

### Conventions (from CLAUDE.md and the project plan, restated: workers do not see them)
- file convention: class `X` lives in `include/Sdlx/X.h`, `src/X.cpp`, `test/XTest.cpp`; header in `PUBLIC_HEADERS`, source in `SOURCES`.
- every public header compiles on its own (`Sdlx_verify_interface_header_sets`): it includes everything it uses. `Properties.h`: `<SDL3/SDL.h>`, `<functional>`, `<memory>`, `<string>`, `<vector>` (plus anything else it uses). Each swept header (`Window.h`, `Renderer.h`, `Texture.h`, `Surface.h`, `GPUDevice.h`) adds `#include "Properties.h"` itself, even if another include already brings it in.
- warnings: MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic` with warnings as errors on both gates (unused parameters/variables, sign compares, shadowing, missing field initializers all fail the build). C++17, no extensions.
- layout: `#pragma once`; Microsoft brace style (braces on their own lines), 4-space indent, access specifiers indented 2 (`  public:`), 120 columns. Copy the look of `include/Sdlx/Subsystem.h` / `src/Subsystem.cpp` / `test/SubsystemTest.cpp` and `include/Sdlx/Library.h`.
- naming: types PascalCase; functions and member functions camelCase; member variables camelCase with `_` suffix (`props_`, `owns_`), never `m_`; file-scope variables `g_` prefix; function- and class-scope statics `s_` prefix; `constexpr` constants, macros and enum values UPPER_SNAKE_CASE; a runtime `const` follows the variable rules.
- Doxygen: every declaration in a public header gets a `//!` comment; every parameter `@param` (style `//! @param<TAB>name<TAB>description`), return values `@return`; private members documented with `//!<`. Comments name the thread any callback runs on and carry `@warning` only for rules that cannot be enforced (raw IDs from `get()`/`release()`/the adopting constructor, use from several threads, what a cleanup callable must not do).
- errors: no exceptions cross the API. A failed constructor or factory leaves an empty object; functions return SDL's `bool` or a sentinel/default; the reason is in `SDL_GetError()`. Allocation failure (`std::bad_alloc` caught inside) → `SDL_OutOfMemory()` + sentinel.
- callbacks: `std::function` behind a `noexcept` trampoline; a callable that throws terminates the program; a callable is never deleted while SDL may still call it.
- returned memory: strings as `std::string`, short lists `std::vector`; never a raw pointer the caller frees.
- naming of wrapped functions: drop `SDL_` and the entity noun, camelCase (`SDL_SetNumberProperty` → `setNumber`, `SDL_HasProperty` → `has`, `SDL_GetPropertyType` → `getType`, `SDL_ClearProperty` → `clear`, `SDL_CopyProperties` → `copyTo`, `SDL_EnumerateProperties` → `names`).
- standard owner members: `explicit` adopting constructor from the raw handle, `get()`, `release()`, `reset()`, `swap()` (+ friend `swap`), `explicit operator bool`, no implicit conversion to the raw handle; `static X borrow(raw)` with `owns()`. A getter that would return a raw handle returns a borrowed wrapper. Constructors take wrappers (`Properties const &`), never raw IDs. No wrapper stores a raw pointer to another wrapped object.
- SDL3 only; never SDL 1.2/2 names.
- tests: headless, no window, no hardware; `GTEST_SKIP` when a capability is missing. Every `PropertiesTest.cpp` fixture's `TearDown` calls `SDL_Quit()`, so each executable also passes as one process. Lifetime tests live in suites named `<Class>Lifetime...`. No existing test is weakened or deleted; a test whose subject's API changed is rewritten to the new API (same assertions, new types). `TEST` and `TEST_F` cannot share a suite name.
- C++ trap: `Window w(Properties());` is a function declaration (most vexing parse). Tests pass a named `Properties` variable or use braces.

### Helpers used (`include/Sdlx/Memory.h`, namespace `Sdlx::detail`; read the file for exact code)
- `template <typename R, typename... Args> class OneShotCallback<R(Args...)>` — `explicit OneShotCallback(std::function<R(Args...)>) noexcept` (empty function → empty record + `SDL_InvalidParamError("function")`; `bad_alloc` → empty record + `SDL_OutOfMemory()`); move-only; `void *userdata() const noexcept`; `explicit operator bool`; `void *release() noexcept` (gives the record up untouched); destructor deletes an unreleased record uncalled; `static R SDLCALL trampoline(void *userdata, Args...) noexcept` takes ownership, calls the callable once and deletes the record on the calling thread (plain C++, no SDL call). `OneShotCallback<void(void *)>::trampoline` has exactly the shape of `SDL_CleanupPropertyCallback` (`void (SDLCALL *)(void *userdata, void *value)`). Memory.h's own protocol note: "For an SDL function that always calls back exactly once (even on failure), release() the record before or right after the call." `SDL_SetPointerPropertyWithCleanup` is such a function (fact P5).
- The lifetime kernel (`include/Sdlx/Lifetime.h`) is NOT used or changed by this milestone. Its `getObjectState(SDL_PropertiesID)` stays as it is (internal `Sdlx::detail` API, not part of the sweep). Kernel rule 3, which every properties cleanup follows: a cleanup callback does atomic writes and plain C++ only — no SDL call (inside `SDL_Quit`'s final sweep anything that creates a properties object, incl. `SDL_Log`/`SDL_SetHint`, never returns), never writes to the properties being destroyed, never drops the last share of another object.

### SDL facts (SDL `release-3.4.20`, sources under `C:/Users/John/Projects/Sdlx/build/_deps/sdl3-src/`; line numbers are of that pinned source read at seeding — re-verify there, do not trust them)
- P1 No init needed: `SDL_CreateProperties()` (`src/SDL_properties.c` 156-198) lazily creates SDL's table of sets (`SDL_InitProperties` 93) and works with no subsystem initialized; so do `SDL_GetGlobalProperties()` and every get/set. IDs come from the atomic counter `SDL_last_properties_id` (53), incremented and skipping 0; `SDL_QuitProperties` (111-135) never resets it, so an ID is never reused within a process, even across `SDL_Quit` (until 2^32 creations).
- P2 `SDL_GetGlobalProperties()` (142-154) creates the global set on first use; can return 0 on failure. `SDL_Quit` calls `SDL_QuitProperties` (`src/SDL.c` 741) as its last steps: it destroys the global set first, then every other set (pointer cleanups run during this sweep), and sets SDL's table to NULL. After `SDL_Quit`, `SDL_GetGlobalProperties()` creates a new global set with a new ID. The application must never destroy the global set (SDL keeps its ID in `SDL_global_properties` and would hand out the dead ID) nor a set an SDL object owns (`SDL_GetWindowProperties`, `SDL_GetRendererProperties`, `SDL_GetTextureProperties`, `SDL_GetSurfaceProperties`, `SDL_GetGPUDeviceProperties` return the object's own set, created on demand and destroyed with the object; given NULL they return 0 and set an error).
- P3 Lookup and validation: every function looks the ID up in SDL's table. A 0, destroyed or pre-`SDL_Quit` ID is rejected: getters (`SDL_GetPointerProperty` 508, `SDL_GetStringProperty` 542, `SDL_GetNumberProperty` 600, `SDL_GetFloatProperty` 644, `SDL_GetBooleanProperty` 688) return the default value; `SDL_GetPropertyType` (479) returns `SDL_PROPERTY_TYPE_INVALID`; `SDL_HasProperty` (474) returns false; `SDL_Set*Property`, `SDL_ClearProperty` (732), `SDL_CopyProperties` (251), `SDL_LockProperties` (286) and `SDL_EnumerateProperties` (754) return false with an invalid-parameter error; `SDL_UnlockProperties` (303) and `SDL_DestroyProperties` (812) do nothing. Getters check a 0 ID and a NULL/empty name with plain `if`s, but setters, clear, copy, lock and enumerate use `CHECK_PARAM` (`src/SDL_internal.h` 289-304), which an SDL built with `SDL_DISABLE_INVALID_PARAMS` compiles to `if (false)`, so a 0 ID or NULL name would then be dereferenced; `Properties` therefore checks a 0 ID and a NULL or empty name itself before those calls. (After `SDL_Quit`, the table pointer is NULL and `SDL_FindInHashTable` also sets "Parameter 'table' is invalid" — even for getters and destroy; harmless.) The pinned build defines neither `SDL_DISABLE_INVALID_PARAMS` nor `SDL_ASSERT_INVALID_PARAMS`.
- P4 Setting (`SDL_PrivateSetProperty` 319-353): NULL or empty name → false + invalid-parameter error. A set replaces an existing property of any type with the same name; the old value's cleanup (if a pointer with cleanup) runs during the call, on the calling thread, with the set's mutex held. `SDL_SetStringProperty(props, name, NULL)` (420-426) and `SDL_SetPointerProperty(props, name, NULL)` (381-387) are `SDL_ClearProperty`. `SDL_SetStringProperty` copies the string. `SDL_ClearProperty` of a missing name returns true.
- P5 `SDL_SetPointerPropertyWithCleanup(props, name, value, cleanup, userdata)` (355-379) calls `cleanup(userdata, value)` EXACTLY ONCE in every path: value NULL → at once, then clears the property (returns the clear's result); allocation failure → at once, false; invalid/stale ID or invalid name → at once via `SDL_FreePropertyWithCleanup(..., true)` (325-336), false; insert failure (345) → at once, false; otherwise later, when the property is replaced, cleared, or its set is destroyed (`SDL_FreePropertyWithCleanup` 57-77), including by `SDL_Quit`'s final sweep. The header says the cleanup "may fire without any locks held". On replace/clear it runs with the set's mutex held; on destroy it runs on the destroying thread without the set's mutex.
- P6 Conversions (getters 542-730): `SDL_GetPointerProperty` returns the value only for a POINTER property, else the default. `SDL_GetStringProperty`: STRING → the string; NUMBER → `"%" SDL_PRIs64` text; FLOAT → `"%f"` text (`1.5f` → `"1.500000"`); BOOLEAN → `"true"`/`"false"`; POINTER/missing → default. `SDL_GetNumberProperty`: STRING → `SDL_strtoll(s, NULL, 0)` (`"42"` → 42, `"0x10"` → 16); NUMBER → value; FLOAT → `SDL_round` (`2.5f` → 3, `-2.5f` → -3); BOOLEAN → 0/1; else default. `SDL_GetFloatProperty`: STRING → `SDL_atof`; NUMBER → `(float)`; FLOAT → value; BOOLEAN → 0.0f/1.0f; else default. `SDL_GetBooleanProperty`: STRING → `SDL_GetStringBoolean` (`src/SDL_hints.c` 300-309: empty → default; first char `'0'` or case-insensitive `"false"` → false; anything else → true); NUMBER → `!= 0`; FLOAT → `!= 0.0f`; BOOLEAN → value; else default.
- P7 SDL BUG (copy of a cached number/float string): `SDL_GetStringProperty` on a NUMBER or FLOAT property caches the text in `property->string_storage` (571, 581). `CopyOneProperty` (206-249) copies the whole struct with `SDL_copyp` (232) — including the `string_storage` pointer — and re-duplicates only a STRING's `string_value`; `SDL_FreePropertyWithCleanup` frees `string_storage` (73), so after a copy the source and destination free the same buffer (double free). Workaround (binding): `Properties::getString` NEVER calls `SDL_GetStringProperty` for a NUMBER or FLOAT property; it formats those itself (see § Required API contract). `SDL_CopyProperties` also skips every property that has a cleanup (209-212), overwrites destination properties with the same name, keeps the destination's others, and locks the source mutex then the destination mutex (273-274); copying a set onto itself would iterate a (non-thread-safe) hash table while inserting into it, so `copyTo` treats source == destination as a no-op.
- P8 Locking: `SDL_LockProperties` (286-301) locks the set's `SDL_Mutex`; SDL mutexes are recursive ("SDL mutexes are reentrant", `include/SDL3/SDL_mutex.h` 306), so the locking thread may lock again and call any properties function on that set. Every set/get takes the same mutex, so other threads' calls wait. SDL's header: "Properties must be unlocked before they are destroyed." `SDL_UnlockProperties` on a stale ID does nothing.
- P9 `SDL_EnumerateProperties(props, callback, userdata)` (754-778) calls `callback(userdata, props, name)` once per property, with the set's mutex held, in unspecified (hash) order; returns true (also for an empty set). The names include properties SDL and Sdlx set: the lifetime kernel puts `Sdlx.lifetime.session` on the global set and `Sdlx.lifetime.state` on an object's set.
- P10 `SDL_DestroyProperties` (812-824) frees every property (pointer cleanups run on the calling thread) and the set's mutex; a 0 or unknown ID is ignored.

### Design (design reference §3 item 1.2, §2.2; project plan Architecture and Techniques)
- handle form: `Properties` is an "Owner" (move-only; an owning handle destroys its set) and a "Borrowed handle" (`Properties::borrow(id)`, `Properties::global()`, every `getProperties()`: `owns()` false, never destroys). `Properties::Lock` is a "Guard" (made only from an lvalue; tracked by the move-only owner, which ends it before it destroys the set).
- lifetime mechanisms: NONE of observe / session check / subsystem hold. Stale IDs are looked up and rejected by SDL (P1, P3), and IDs are never reused, so a `Properties` whose set was destroyed (by its SDL object, by `SDL_Quit`) simply fails or returns defaults; `operator bool` keeps reporting the ID (it tests `get() != 0`). The design reference §4 row "Stale audio, timer, window, display, properties IDs → SDL safe" covers this.
- cleanup callables follow kernel rule 3: the trampoline does plain C++ only; the user's callable may run inside `SDL_Quit`'s final sweep, so its documentation forbids SDL calls and dropping the last share of an Sdlx object.

### Required API contract (`include/Sdlx/Properties.h` / `src/Properties.cpp`, namespace `Sdlx`; names, signatures and behavior fixed; private helpers and extra members allowed; parameter names are fixed because DoD greps match them)
```cpp
class Properties
{
  private:
    struct LockState;                                   // declared first so Lock can name it; defined below
  public:
    class Lock
    {
      public:
        explicit Lock(Properties const &properties) noexcept;
        Lock(Properties &&) = delete;                   // only from an lvalue
        Lock(Lock const &) = delete;
        Lock &operator=(Lock const &) = delete;
        Lock(Lock &&) = delete;
        Lock &operator=(Lock &&) = delete;
        ~Lock();
        explicit operator bool() const noexcept;        // locked and not ended
      private:
        std::shared_ptr<LockState> state_;              //!< Shared with the Properties; nullptr if the lock failed.
    };

    Properties() noexcept = default;                    // empty; no SDL call
    explicit Properties(SDL_PropertiesID props) noexcept; // adopts (owns) props; 0 gives an empty Properties
    static Properties create() noexcept;                // SDL_CreateProperties; failure → empty, error kept
    static Properties borrow(SDL_PropertiesID props) noexcept; // non-owning; 0 gives an empty Properties
    static Properties global() noexcept;                // borrow(SDL_GetGlobalProperties()); failure → empty
    Properties(Properties const &) = delete;
    Properties &operator=(Properties const &) = delete;
    Properties(Properties &&other) noexcept;            // takes props_, owns_, locks_; source left empty
    Properties &operator=(Properties &&other) noexcept; // reset() first (self-move: no change)
    ~Properties();                                      // reset()
    SDL_PropertiesID get() const noexcept;
    bool owns() const noexcept;                         // true only for an owning, non-empty handle
    SDL_PropertiesID release() noexcept;                // gives up the ID (not destroyed); empty afterwards
    void reset(SDL_PropertiesID props = 0) noexcept;    // ends/destroys as below, then adopts props (owning)
    void swap(Properties &other) noexcept;
    friend void swap(Properties &a, Properties &b) noexcept { a.swap(b); }
    explicit operator bool() const noexcept;            // get() != 0

    bool setPointer(char const *name, void *value) noexcept;
    bool setPointer(char const *name, void *value, std::function<void(void *)> cleanup) noexcept;
    bool setString(char const *name, char const *value) noexcept;
    bool setNumber(char const *name, Sint64 value) noexcept;
    bool setFloat(char const *name, float value) noexcept;
    bool setBoolean(char const *name, bool value) noexcept;
    bool has(char const *name) const noexcept;
    SDL_PropertyType getType(char const *name) const noexcept;
    void *getPointer(char const *name, void *defaultValue = nullptr) const noexcept;
    std::string getString(char const *name, char const *defaultValue = "") const noexcept;
    Sint64 getNumber(char const *name, Sint64 defaultValue = 0) const noexcept;
    float getFloat(char const *name, float defaultValue = 0.0f) const noexcept;
    bool getBoolean(char const *name, bool defaultValue = false) const noexcept;
    bool clear(char const *name) noexcept;
    bool copyTo(Properties const &destination) const noexcept;
    std::vector<std::string> names() const noexcept;
    [[nodiscard]] Lock lock() const & noexcept { return Lock(*this); }
    Lock lock() const && = delete;

  private:
    struct LockState
    {
        SDL_PropertiesID props = 0; //!< The locked set; 0 once the owner ended the locks.
        int count = 0;              //!< Live Locks on the set made through this handle (changed only while locked).
    };
    SDL_PropertiesID props_ = 0;                   //!< The set; 0 if empty.
    bool owns_ = false;                            //!< True if this handle destroys the set.
    mutable std::shared_ptr<LockState> locks_;     //!< Created by the first Lock; shared with every Lock.
};
```
Behavior (every SDL call goes through `props_`; "guard" = return without calling SDL):
- `Properties(SDL_PropertiesID props)`: `props_ = props; owns_ = props != 0;`. `borrow(props)`: `props_ = props; owns_ = false`. `create()`: adopt `SDL_CreateProperties()` (0 → empty, error kept). `global()`: `borrow(SDL_GetGlobalProperties())`.
- `reset(props)`: (1) if `locks_`: when `owns_`, end the locks — call `SDL_UnlockProperties(props_)` `locks_->count` times, set `count = 0` and `locks_->props = 0` (those Locks now read false and unlock nothing); in every case then `locks_.reset()` (a borrowed handle's Locks keep their state and unlock by ID when they end). (2) if `owns_ && props_ != 0`: `SDL_DestroyProperties(props_)` (P10: cleanups run). (3) `props_ = props; owns_ = props != 0`. `reset()` with a borrowed handle never destroys anything.
- `release()`: `locks_.reset()` (live Locks keep their state and unlock by ID); return `props_` and become empty (`props_ = 0; owns_ = false`). Works the same for borrowed handles.
- move assignment: `if (this != &other) { reset(); take other's props_, owns_, locks_; leave other empty }`. `swap` swaps all three members.
- `Lock(properties)`: if `properties.props_ == 0` → `SDL_InvalidParamError("props")`, invalid Lock (no SDL call). Else get or create `properties.locks_` (`std::make_shared<LockState>()` with `props = properties.props_`; `std::bad_alloc` → `SDL_OutOfMemory()`, invalid Lock, no lock taken). Then `if (!SDL_LockProperties(properties.props_))` → invalid Lock (error kept). Else `++state->count; state_ = state`. `~Lock()`: if `state_ && state_->props != 0`: `--state_->count; SDL_UnlockProperties(state_->props)`. `operator bool`: `state_ && state_->props != 0`. Doxygen: recursive (the locking thread may lock again and use the set); other threads' calls on the set wait; destroying the owning `Properties` (or the one it moved into) ends the Lock first, since SDL requires a set to be unlocked before it is destroyed; a Lock made through a borrowed handle is not ended by anything but its own destructor. `@warning` (use from several threads): end a Lock on the thread that made it; an owner that ends a Lock made on another thread unlocks a mutex it does not hold.
- setters `setPointer`, `setString`, `setNumber`, `setFloat`, `setBoolean` and `clear`: guard `props_ == 0` → `SDL_InvalidParamError("props")`, false; guard `name == nullptr || *name == '\0'` → `SDL_InvalidParamError("name")`, false. Else return `SDL_SetPointerProperty` / `SDL_SetStringProperty` / `SDL_SetNumberProperty` / `SDL_SetFloatProperty` / `SDL_SetBooleanProperty` / `SDL_ClearProperty`. A NULL `value` to `setString` or `setPointer` clears the property (P4).
- `setPointer(name, value, cleanup)`: if `!cleanup` → `return setPointer(name, value);` (no cleanup). Guards as for setters, but before setting the error and returning false the guard CALLS `cleanup(value)` once itself (so the cleanup runs exactly once in every path, like SDL's). Else `detail::OneShotCallback<void(void *)> record(std::move(cleanup)); if (!record) return false;` (allocation failure: `SDL_OutOfMemory` set by the record; the callable is destroyed uncalled — the one path where it does not run; document it). `void *userdata = record.release();` then `return SDL_SetPointerPropertyWithCleanup(props_, name, value, detail::OneShotCallback<void(void *)>::trampoline, userdata);` (P5: SDL calls the trampoline exactly once, so the record is always released). Doxygen names the thread: the cleanup runs once with the value, on the thread that replaces or clears the property or destroys the set (`reset`, an SDL object's destroy, `SDL_Quit`'s final sweep), or during this call if it fails or `value` is NULL. `@warning`: the cleanup must make no SDL call (it may run inside `SDL_Quit`, where SDL calls that create properties never return) and must not destroy the last share of an Sdlx object; a callable that throws terminates the program. Note: `copyTo` skips properties with a cleanup.
- getters `has`, `getType`, `getPointer`, `getNumber`, `getFloat`, `getBoolean`: guard `props_ == 0 || name == nullptr` → `false` / `SDL_PROPERTY_TYPE_INVALID` / the default value, no error set. Else return `SDL_HasProperty` / `SDL_GetPropertyType` / `SDL_GetPointerProperty` / `SDL_GetNumberProperty` / `SDL_GetFloatProperty` / `SDL_GetBooleanProperty` (P6 conversions apply).
- `getString(name, defaultValue)`: `std::string fallback = defaultValue ? defaultValue : ""` semantics. Guard `props_ == 0 || name == nullptr || *name == '\0'` → the default. Else `SDL_LockProperties(props_)` (false → the default) and, holding it, read `SDL_GetPropertyType(props_, name)`: NUMBER → `std::to_string(static_cast<long long>(SDL_GetNumberProperty(props_, name, 0)))`; FLOAT → `std::snprintf` with `"%f"` of `static_cast<double>(SDL_GetFloatProperty(props_, name, 0.0f))` (same text as SDL in the C locale, e.g. `"1.500000"`); STRING or BOOLEAN → copy `SDL_GetStringProperty(props_, name, nullptr)` (NULL → the default); anything else → the default. Always `SDL_UnlockProperties(props_)` before returning, also after a caught `std::bad_alloc` (→ `SDL_OutOfMemory()`, return `std::string()`). It NEVER calls `SDL_GetStringProperty` for NUMBER or FLOAT (P7). The copy is made under the lock, so another thread's set cannot free the string mid-copy.
- `copyTo(destination)`: guard `props_ == 0` → `SDL_InvalidParamError("src")`, false; guard `destination.get() == 0` → `SDL_InvalidParamError("dst")`, false; `destination.get() == props_` → true, no SDL call. Else `SDL_CopyProperties(props_, destination.get())`.
- `names()`: guard `props_ == 0` → `SDL_InvalidParamError("props")`, empty vector. Else `SDL_EnumerateProperties` with a `noexcept` file-scope `SDLCALL` trampoline that appends `name` to a local `std::vector<std::string>` (catching `std::bad_alloc` inside and recording it); SDL false → empty vector; a recorded `bad_alloc` → `SDL_OutOfMemory()`, empty vector. Order unspecified. Doxygen: includes properties SDL and Sdlx set (`Sdlx.lifetime.*`), which must not be changed.
- `get()`, `owns()`, `operator bool`, `release()`, `swap()` make no SDL call.
- class Doxygen: an SDL property set; an owning `Properties` (from `create()` or the adopting constructor) destroys its set, a borrowed one (`borrow`, `global`, every wrapper's `getProperties()`) never does; works without `SDL_Init`; a set destroyed by its SDL object or by `SDL_Quit` is rejected by SDL, so functions on it fail or return their defaults while `operator bool` still reports the ID; IDs are never reused. `@warning` on the adopting constructor, `reset(props)` and `release()`/`get()`: never adopt the global set or a set an SDL object owns (use `borrow`); a raw ID taken through `get()` or `release()` is not tracked. Thread notes: functions are as thread-safe as SDL's (each takes the set's mutex); a pointer read with `getPointer` may be freed by another thread at any time.

### Required sweep (existing headers; keep each function inline in its header as it is today; change nothing else in them)
No public header other than `Lifetime.h` and `Properties.h` may contain the token `SDL_PropertiesID` afterwards, comments included (the DoD greps with `grep -lw`).
| Header | Before (at the starting commit) | After |
|---|---|---|
| `include/Sdlx/Window.h` | `explicit Window(SDL_PropertiesID props) : window_(SDL_CreateWindowWithProperties(props)) {}` | `explicit Window(Properties const &props) : window_(SDL_CreateWindowWithProperties(props.get())) {}` |
| `include/Sdlx/Window.h` | `SDL_PropertiesID getProperties() const { return SDL_GetWindowProperties(window_); }` | `Properties getProperties() const { return Properties::borrow(SDL_GetWindowProperties(window_)); }` |
| `include/Sdlx/Renderer.h` | `explicit Renderer(SDL_PropertiesID props) : renderer_(SDL_CreateRendererWithProperties(props)) {}` | `explicit Renderer(Properties const &props) : renderer_(SDL_CreateRendererWithProperties(props.get())) {}` |
| `include/Sdlx/Renderer.h` | `[[nodiscard]] Texture createTexture(SDL_PropertiesID props) const { return Texture(renderer_, props); }` | `[[nodiscard]] Texture createTexture(Properties const &props) const { return Texture(renderer_, props); }` |
| `include/Sdlx/Renderer.h` | `SDL_PropertiesID getProperties() const { return SDL_GetRendererProperties(renderer_); }` | `Properties getProperties() const { return Properties::borrow(SDL_GetRendererProperties(renderer_)); }` |
| `include/Sdlx/Texture.h` | `Texture(SDL_Renderer *renderer, SDL_PropertiesID props)` `: texture_(SDL_CreateTextureWithProperties(renderer, props))` | `Texture(SDL_Renderer *renderer, Properties const &props)` `: texture_(SDL_CreateTextureWithProperties(renderer, props.get()))` (the raw renderer parameter stays; a later milestone retrofits it) |
| `include/Sdlx/Texture.h` | `SDL_PropertiesID getProperties() const { return SDL_GetTextureProperties(texture_); }` | `Properties getProperties() const { return Properties::borrow(SDL_GetTextureProperties(texture_)); }` |
| `include/Sdlx/Surface.h` | `SDL_PropertiesID getProperties() const` `{ return SDL_GetSurfaceProperties(surface_); }` | `Properties getProperties() const` `{ return Properties::borrow(SDL_GetSurfaceProperties(surface_)); }` |
| `include/Sdlx/Surface.h` | `converted(SDL_PixelFormat format, SDL_Palette *palette, SDL_Colorspace colorspace,` `SDL_PropertiesID props) const` → `SDL_ConvertSurfaceAndColorspace(surface_, format, palette, colorspace, props)` | same, last parameter `Properties const &props) const`, passing `props.get()`; `@param props` text: additional color properties, or an empty `Properties` for none |
| `include/Sdlx/GPUDevice.h` | `explicit GPUDevice(SDL_PropertiesID props) : device_(SDL_CreateGPUDeviceWithProperties(props)) {}` | `explicit GPUDevice(Properties const &props) : device_(SDL_CreateGPUDeviceWithProperties(props.get())) {}` |
| `include/Sdlx/GPUDevice.h` | `static bool supportsProperties(SDL_PropertiesID props) { return SDL_GPUSupportsProperties(props); }` | `static bool supportsProperties(Properties const &props) { return SDL_GPUSupportsProperties(props.get()); }` |
| `include/Sdlx/GPUDevice.h` | `SDL_PropertiesID getProperties() const { return SDL_GetGPUDeviceProperties(device_); }` | `Properties getProperties() const { return Properties::borrow(SDL_GetGPUDeviceProperties(device_)); }` |
- Doxygen of each changed `getProperties`: returns the object's properties as a borrowed `Properties` (it never destroys them; they are destroyed with the object), or an empty `Properties` if there is no object. Constructors keep their existing comments with `@param props` unchanged in meaning.
- Not in the sweep: the `props` field of GPU create-info structs (`SDL_GPUTextureCreateInfo::props` etc.) is part of a plain SDL struct used as is; the GPU resource wrappers keep zeroing it. `Sdlx::detail::getObjectState(SDL_PropertiesID)` stays.
- `Renderer::createTexture(Properties const &)` and `Texture(SDL_Renderer *, Properties const &)` change together (one calls the other).

### Required tests (minimum; more welcome). GoogleTest suite names below are fixed (the DoD selects by prefix and checks each exists).

`test/PropertiesTest.cpp` — six fixture suites (each fixture's `TearDown` calls `SDL_Quit()`; no `SDL_Init` needed, P1), `#include <Sdlx/Properties.h>`, no window, no other Sdlx header:
- `PropertiesTest` (ownership): default is empty (`get() == 0`, `false`, `!owns()`, `release() == 0`); `create()` → `true`, `owns()`, two creates give different IDs; the adopting constructor owns and destroys: `SDL_PropertiesID raw = SDL_CreateProperties();` adopt it, let it go, then `SDL_SetNumberProperty(raw, "n", 1)` is false; `borrow(raw)` does not destroy: after the borrowed handle goes `SDL_SetNumberProperty(raw, "n", 1)` is true (then `SDL_DestroyProperties(raw)`); `borrow(0)` empty; `global()`: `!owns()`, `get() == SDL_GetGlobalProperties()`, a value set through it survives the handle (read back through a new `global()`); move construction and move assignment transfer (source empty, `owns()` moves too); move assignment destroys the target's own set first (its raw ID rejects a set afterwards); self-move keeps the set; `release()` gives the ID up undestroyed (caller destroys it); `reset()` destroys; `reset(raw)` adopts; member and friend `swap`; `static_assert`s: not copy-constructible/assignable, nothrow move-constructible/assignable, `std::is_nothrow_swappable_v`, `!std::is_convertible_v<SDL_PropertiesID, Properties>`, `!std::is_convertible_v<Properties, bool>`.
- `PropertiesValues`: round trips for pointer, string, number (incl. `INT64_MIN`/`INT64_MAX` via `SDL_MIN_SINT64`/`SDL_MAX_SINT64`), float and boolean; `getType` of each and `SDL_PROPERTY_TYPE_INVALID` for a missing name; `has`; defaults for missing names (incl. a non-empty `getString` default); conversions exactly as fact P6 (`"42"` → 42, `"0x10"` → 16, number 42 → `"42"`, float `2.5f` → number 3, float `1.5f` → `"1.500000"`, boolean → `"true"`/`"false"`, `true` → number 1 and float `1.0f`, number 0 → boolean false, strings `"false"` and `"0"` → false, `"yes"` → true, `getPointer` of a number → its default); a set replaces another type (`getType` changes); `setString(name, nullptr)` and `setPointer(name, nullptr)` clear; `clear` removes (`has` false) and `clear` of a missing name → true; an empty `Properties`: every setter and `clear` → false with a non-empty `SDL_GetError()`, getters → defaults, `has` false, `getType` INVALID, `names()` empty, `copyTo` false; a `nullptr` and a `""` name: setters → false with an error, getters → defaults, no crash; `names()` of a fresh set is empty and of a set with three properties equals the three names (compare sorted); `copyTo`: copies string/number/float/boolean/plain pointer, overwrites same-named destination properties, keeps the destination's others, skips a pointer set with a cleanup, `copyTo` itself → true and unchanged; P7 regression: `setNumber("n", 7)`, `setFloat("f", 1.5f)`, `getString` of both (`"7"`, `"1.500000"`), `copyTo` a new set, read both back from the copy, then destroy the copy and then the source — no crash (run also as one process).
- `PropertiesCleanup`: the cleanup runs exactly once, with the value, when the property is replaced (by a pointer and by another type), cleared, when its set is destroyed (`reset()`), and when `SDL_Quit` sweeps a set still alive (set it on `Properties::global()` from a handle that is then let go; call `SDL_Quit()` in the test; count is 1 afterwards) — and not before; `value == nullptr` → runs at once with `nullptr`, returns true; an empty `Properties` → runs once, false, error non-empty; a `nullptr` name → runs once, false; an empty `std::function` → stored like `setPointer(name, value)` (getPointer returns it, nothing called); `getPointer` returns the value; a `std::shared_ptr` token captured by the callable expires after the cleanup ran (record deleted); destroyed on a `std::thread` (the owning `Properties` moved into the thread and reset there) → the cleanup ran on that thread (record `std::this_thread::get_id()`). Cleanups in tests only touch atomics/locals (no SDL call).
- `PropertiesLock`: `Lock` on a created set → `true`; `lock()` → `true`; on an empty `Properties` → `false`, error non-empty; nested Locks on one thread and a `setNumber`/`getNumber` inside a Lock work (recursive, P8); another thread's `setNumber` waits: start it with `std::async(std::launch::async, ...)` while a Lock is held, `wait_for(50ms)` reports not ready, end the Lock, then `wait_for(5s)` is ready and the value is set; an owning `Properties` reset while its Lock is alive ends the Lock (`false` afterwards, destructor harmless) and the set is destroyed; the same after the owner was moved into another `Properties` that is then reset; a Lock made through a borrowed handle survives `reset()` of that handle (still `true`), and after the Lock ends another thread can lock the set (`std::async` + `SDL_LockProperties`/`SDL_UnlockProperties`, ready within 5 s); `static_assert`s: `!std::is_copy_constructible_v<Properties::Lock>`, `!std::is_move_constructible_v<Properties::Lock>`, `!std::is_constructible_v<Properties::Lock, Properties &&>`, `std::is_constructible_v<Properties::Lock, Properties const &>`.
- `PropertiesLifetime`: quit with a set alive: `Properties p = Properties::create(); SDL_Quit();` → `p` is still `true` with the same ID, `has` false, `setNumber` false, `getNumber("n", 5) == 5`, `names()` empty, `Lock` `false`; letting `p` go afterwards is harmless; `create()` afterwards gives a different ID; `global()` after `SDL_Quit` has a different ID than before; a borrowed handle of a set its owner destroyed (`Properties o = create(); Properties b = Properties::borrow(o.get()); o.reset();`) → `has` false, setters false, defaults; a borrowed handle of a surface's set (`SDL_CreateSurface(4, 4, SDL_PIXELFORMAT_RGBA32)`, `borrow(SDL_GetSurfaceProperties(s))`, set a value, `SDL_DestroySurface(s)`) reads the default afterwards; a namespace-scope `Sdlx::Properties` assigned `create()` in a test and left alive is destroyed at process exit (after `SDL_Quit`) without crashing.
- `PropertiesSdlBehavior` (tripwires for the facts this design relies on; raw SDL calls, C callbacks counting into a static atomic): an ID is not reused after `SDL_Quit` (P1); every function works with `SDL_WasInit(0) == 0` (P1); `SDL_SetPointerPropertyWithCleanup` calls its cleanup once on an invalid ID and once at once for a NULL value (P5); `SDL_CopyProperties` skips a property with a cleanup (P7); `SDL_LockProperties` twice then `SDL_UnlockProperties` twice on one thread does not deadlock (P8); after `SDL_DestroyProperties(id)`, `SDL_HasProperty(id, ...)` is false and `SDL_SetNumberProperty(id, ...)` is false (P3).
- every test leaves SDL fully quit; no test depends on another's order; `Sdlx_PropertiesTest.exe --gtest_brief=1` passes as one process. Waits on other threads have a 5 s deadline (fail, don't hang).

Sweep test changes (in the existing files; rewrite to the new API, keep every existing assertion's intent):
- `test/WindowTest.cpp`: `CreatesAWindowWithProperties` builds a `Sdlx::Properties` (`create()`, `setString`/`setNumber`/`setBoolean`) and passes it to `Window`; the `static_assert` about `SDL_PropertiesID` becomes `!std::is_constructible_v<Window, SDL_PropertiesID>` plus `!std::is_convertible_v<Sdlx::Properties const &, Window>`; `EXPECT_EQ(w.getProperties(), 0u)` → `EXPECT_FALSE(w.getProperties())`; `EXPECT_NE(w.getProperties(), 0u)` → `EXPECT_TRUE(...)`, `EXPECT_FALSE(w.getProperties().owns())`, `EXPECT_EQ(w.getProperties().get(), SDL_GetWindowProperties(w.get()))`; add: a number set through one `getProperties()` handle is read back through a second one after the first is gone (borrowed handles do not destroy).
- `test/RendererTest.cpp`: same pattern (`static_assert` on `Renderer`, `getProperties()` assertions, the borrowed-survives check); the `createTexture(props)` test builds a `Sdlx::Properties`.
- `test/TextureTest.cpp`: `CreatesATextureWithProperties` builds a `Sdlx::Properties` for `Texture(renderer_, props)`; `getProperties()` assertions as above (+ borrowed-survives check).
- `test/SurfaceTest.cpp`: `SurfaceTest.Properties` and `AccessorsFailWithoutASurface` assertions as above (+ borrowed-survives check, `get() == SDL_GetSurfaceProperties(s.get())`); the two `converted(..., 0)` calls pass a named empty `Sdlx::Properties`.
- `test/GPUDeviceTest.cpp`: the `static_assert` becomes `!std::is_constructible_v<GPUDevice, SDL_PropertiesID>` plus `!std::is_convertible_v<Sdlx::Properties const &, GPUDevice>`; `getProperties()` assertions as above; add in `GPUDeviceWithDeviceTest`: a `Sdlx::Properties` with all six `SDL_PROP_GPU_DEVICE_CREATE_SHADERS_{PRIVATE,SPIRV,DXBC,DXIL,MSL,METALLIB}_BOOLEAN` set true → `GPUDevice::supportsProperties(props)` equals `SDL_GPUSupportsProperties(props.get())` and is true, and `GPUDevice fromProps(props)` is `true` (destroyed before `TearDown`). These skip with the fixture when no GPU driver works.
- each of the five files contains at least one `owns()` assertion (DoD checks).

### Required documentation (verbatim; apply exactly, change nothing else in these files)
Each block is fenced with four backticks; fence lines are not part of the text; single backticks inside are literal Markdown code-span backticks; every space and blank line inside a block is significant. Locate edits by their quoted anchor text, not by line number. Never run a formatter on these files.

DOC-R1 — `README.md` § Status: insert block R1 directly after the third line of the `Library` bullet (the line `  copy goes.`) and before the line starting `- Image loading, with optional color keying`.
````text
- Property sets: `Properties`, a move-only owner of an `SDL_PropertiesID` with typed getters and setters, which the
  wrappers take to create objects from properties and return, borrowed, from `getProperties()`.
````

DOC-C1 — `CLAUDE.md` line 5 (the paragraph starting `Sdlx is a C++17 library wrapping SDL3`): replace the exact text `` `GLContext`, `Library` and `Subsystem` are the only RAII wrappers so far`` with `` `GLContext`, `Library`, `Subsystem` and `Properties` are the only RAII wrappers so far``. Nothing else on the line changes.

DOC-C2 — `CLAUDE.md` § Things that aren't obvious: insert block C2 as ONE new line directly after the line starting `- **`Library` and `Subsystem` (`SDL_init.h`):**` and before the line starting `- **Memory and callback helpers (`Memory.h`):**`. Every `CLAUDE.md` bullet is one unwrapped line; the file goes from 58 to 59 lines (`tr -d '\r' < CLAUDE.md | wc -l`).
````text
- **`Properties` (`SDL_properties.h`):** a move-only owner of an `SDL_PropertiesID`. `Properties::create()` makes a set; `Properties::borrow(id)`, `Properties::global()` and every wrapper's `getProperties()` return handles whose `owns()` is false and which never destroy the set, because the application must never destroy SDL's global set or a set an SDL object owns. It has no observation or session check: SDL looks every ID up and rejects a destroyed one, and IDs are never reused, even across `SDL_Quit`, so a stale `Properties` fails or returns its defaults while `operator bool` still reports the ID. It checks for an empty set and a null or empty name before the SDL calls that validate them with `CHECK_PARAM`, which an SDL built with `SDL_DISABLE_INVALID_PARAMS` compiles out. `setPointer` with a `std::function` cleanup passes a released `OneShotCallback`, because SDL calls the cleanup exactly once in every path, failure included (Sdlx calls it itself when it refuses an empty set or a bad name); the cleanup runs on the thread that replaces, clears or destroys the property, possibly inside `SDL_Quit`, so it must make no SDL call. `SDL_CopyProperties` skips properties with a cleanup, and copies a number's or float's cached string pointer, which both sets then free, so `getString` formats numbers and floats itself and never calls `SDL_GetStringProperty` for them. `Properties::Lock` is recursive and made only from an lvalue; an owning `Properties` ends the locks made through it before it destroys the set, because SDL requires a set to be unlocked first. `names()` includes Sdlx's own `Sdlx.lifetime.*` properties.
````

DOC-D1 — `DEVELOPMENT.md` § Architecture: insert block D1 directly before the line starting `- **Lifetime kernel** (`Lifetime.h`):` (after the last line of the `**Subsystem**` bullet, `  keeps video, for example, from quitting with its last window.`).
````text
- **Properties** (`Properties.h`): a move-only owner of an SDL property set (`SDL_PropertiesID`), with typed getters
  and setters, pointer properties with a cleanup function, and `Properties::Lock`, an RAII lock on the set.
  `Properties::borrow` and `Properties::global` return handles that never destroy their set; every `getProperties()`
  returns one, because a set that belongs to an SDL object, or SDL's global set, must not be destroyed by the
  application.
````

## Constraints
- files this milestone may change (outside `implementation-artifacts/`): `include/Sdlx/Properties.h`, `src/Properties.cpp`, `test/PropertiesTest.cpp`, `CMakeLists.txt` (only the two list entries), `include/Sdlx/Window.h`, `include/Sdlx/Renderer.h`, `include/Sdlx/Texture.h`, `include/Sdlx/Surface.h`, `include/Sdlx/GPUDevice.h` (only the § Required sweep rows and the `#include "Properties.h"`), `test/WindowTest.cpp`, `test/RendererTest.cpp`, `test/TextureTest.cpp`, `test/SurfaceTest.cpp`, `test/GPUDeviceTest.cpp`, `README.md`, `CLAUDE.md`, `DEVELOPMENT.md` (only the DOC blocks). `src/Window.cpp`, `src/Renderer.cpp`, `src/Texture.cpp`, `src/Surface.cpp`, `src/GPUDevice.cpp` only if a build error forces it. Nothing else: not `include/Sdlx/Lifetime.h`, `src/Lifetime.cpp`, `include/Sdlx/Memory.h`, `src/Memory.cpp`, `docs/`, `tools/`, `test/CMakeLists.txt`, `CMakePresets.json`, `.github/`, `Doxyfile.in`, `cmake/`, any other header/source/test.
- API names, signatures and behavior are exactly as in § Required API contract and § Required sweep; private helpers and extra members are allowed. A contract item found to be wrong or unsatisfiable (e.g., SDL behaves differently from a fact above, or a required `static_assert` fails for a reason unrelated to the change) is a brief defect: report it (`status: fail` with the evidence), never work around it. An SDL behavior that contradicts the design reference is a finding: stop and report it.
- every existing test keeps working (no test weakened or deleted; tests of changed APIs rewritten to the new types with the same intent).
- both gates pass at the end of the milestone; the Windows gate passes at the end of every phase. Warnings are errors on MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic`; every public header compiles on its own.
- GATE RULE: `bash tools/build-and-test.sh` and `bash tools/check-linux.sh` always run in the FOREGROUND (never `run_in_background`), never concurrently with each other or with any other build. Steps that compile must not run concurrently with each other (chain them with `depends_on`); only steps that build nothing (documentation) may run beside a compiling step.
- `MSBUILDDISABLENODEREUSE=1` for every Windows build.
- `project(Sdlx VERSION 0.1.0 ...)` unchanged; `cmake_minimum_required(VERSION 3.24...4.5)` unchanged.
- `DEVELOPMENT.md` never records progress, milestones, plans, or what is implemented or missing; its lines stay within 120 columns (exactly one pre-existing longer line remains; `README.md` likewise keeps its one). `CLAUDE.md` bullets stay single lines.
- never run a formatter or auto-fixer on Markdown or CMake files; clang-format on the C++ files only, optional.
- git: commits only on the working branch through the pipeline; no push; no `sudo`; never edit anything under `build/` or fetched dependency sources (SDL's own repository forbids AI-written contributions; the P7 bug is not reported upstream by the pipeline).

## Assumptions
- Milestones 1-5 are merged on this branch: the tools work as documented; `Memory.h`'s `OneShotCallback` is as described; the baseline is green (657 tests pass on Windows and in WSL at the starting commit), so a gate failure is a regression from this milestone's changes.
- The pinned SDL is built with default parameter checks (neither `SDL_DISABLE_INVALID_PARAMS` nor `SDL_ASSERT_INVALID_PARAMS`), so raw SDL calls with invalid IDs in `PropertiesSdlBehavior` return errors rather than assert.
- The environment variable `SDL_VIDEO_DRIVER` is unset on both hosts.
- No existing source file calls the swept functions with a raw ID except the tests listed in § Required tests (checked at seeding with `grep -rn 'getProperties\|SDL_PropertiesID' src include test`).
- gtest runs each test body on the process's main thread.

## Out of scope
- retrofitting lifetimes of the swept classes (observation, session checks, subsystem holds, constructors taking `Renderer const &` instead of `SDL_Renderer *`): later milestones.
- the kernel's `getObjectState(SDL_PropertiesID)`, the `props` fields of SDL create-info structs, hints (`SDL_hints.h`), `SDL_IOStream`-based property functions, any new wrapper other than `Properties`.
- changing `docs/sdl-exclusions.txt`, the tools, `CMakePresets.json`, CI workflows, `Doxyfile.in`, the version; releases; pushing; reporting the P7 SDL bug upstream.
- clang-format, clang-tidy and Doxygen as gates.

## Definition of Done (project)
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
# Every Properties suite exists
cmd: for s in PropertiesTest PropertiesValues PropertiesCleanup PropertiesLock PropertiesLifetime PropertiesSdlBehavior; do ctest --test-dir build -C Release -N -R "^$s\." | grep -q 'Total Tests: [1-9]' || { echo "missing $s"; exit 1; }; done
expect: exit 0
# Existing classes return the wrapper
cmd: grep -Eq 'Properties +getProperties\(' include/Sdlx/Window.h && grep -Eq 'Properties +getProperties\(' include/Sdlx/Renderer.h && grep -Eq 'Properties +getProperties\(' include/Sdlx/Surface.h && grep -Eq 'Properties +getProperties\(' include/Sdlx/Texture.h && grep -Eq 'Properties +getProperties\(' include/Sdlx/GPUDevice.h
expect: exit 0
# Constructors and functions take the wrapper
cmd: grep -Eq 'explicit +Window\(Properties const &props\)' include/Sdlx/Window.h && grep -Eq 'explicit +Renderer\(Properties const &props\)' include/Sdlx/Renderer.h && grep -Eq 'createTexture\(Properties const &props\)' include/Sdlx/Renderer.h && grep -Eq 'Texture\(SDL_Renderer \*renderer, Properties const &props\)' include/Sdlx/Texture.h && grep -Eq 'explicit +GPUDevice\(Properties const &props\)' include/Sdlx/GPUDevice.h && grep -Eq 'static +bool +supportsProperties\(Properties const &props\)' include/Sdlx/GPUDevice.h && grep -Eq 'Properties const &props\) const' include/Sdlx/Surface.h
expect: exit 0
# No other public header mentions a raw property ID
cmd: grep -lw 'SDL_PropertiesID' include/Sdlx/*.h | LC_ALL=C sort | paste -sd, -
expect: include/Sdlx/Lifetime.h,include/Sdlx/Properties.h
# The swept tests assert borrowed handles
cmd: for f in Window Renderer Surface Texture GPUDevice; do grep -q 'owns()' test/${f}Test.cpp || { echo "missing $f"; exit 1; }; done
expect: exit 0
# Header is listed and documented
cmd: grep -q 'Properties\.h' CMakeLists.txt && grep -q 'Properties' README.md && grep -q 'Properties' CLAUDE.md
expect: exit 0
# Header and source are listed
cmd: grep -q 'include/Sdlx/Properties\.h' CMakeLists.txt && grep -q 'src/Properties\.cpp' CMakeLists.txt
expect: exit 0
# All 21 SDL_properties.h functions are called in real code of Properties
cmd: cat include/Sdlx/Properties.h src/Properties.cpp | grep -v '^[[:space:]]*//' | grep -oE 'SDL_(GetGlobalProperties|CreateProperties|CopyProperties|LockProperties|UnlockProperties|SetPointerPropertyWithCleanup|SetPointerProperty|SetStringProperty|SetNumberProperty|SetFloatProperty|SetBooleanProperty|HasProperty|GetPropertyType|GetPointerProperty|GetStringProperty|GetNumberProperty|GetFloatProperty|GetBooleanProperty|ClearProperty|EnumerateProperties|DestroyProperties)\(' | sort -u | wc -l
expect: 21
# Properties is move-only
cmd: grep -Eq 'Properties\(Properties const &\) *= *delete' include/Sdlx/Properties.h && grep -Eq 'Properties\(Properties &&other\) +noexcept' include/Sdlx/Properties.h
expect: exit 0
# Factories, borrow, global and Lock exist
cmd: grep -Eq 'static +Properties +create\(\)' include/Sdlx/Properties.h && grep -Eq 'static +Properties +borrow\(SDL_PropertiesID' include/Sdlx/Properties.h && grep -Eq 'static +Properties +global\(\)' include/Sdlx/Properties.h && grep -Eq '^ *class +Lock' include/Sdlx/Properties.h && grep -Eq 'bool +owns\(\) +const' include/Sdlx/Properties.h
expect: exit 0
# names returns a vector and setPointer takes a std::function cleanup
cmd: grep -Eq 'std::vector<std::string> +names\(\) +const' include/Sdlx/Properties.h && grep -Eq 'bool +setPointer\(char const \*name, void \*value, std::function<void\(void \*\)> cleanup\)' include/Sdlx/Properties.h
expect: exit 0
# README documents Properties
cmd: grep -q '^- Property sets: `Properties`, a move-only owner of an `SDL_PropertiesID`' README.md
expect: exit 0
# README lines fit in 120 columns, except the one long line already there
cmd: tr -d '\r' < README.md | awk 'length > 120' | wc -l
expect: 1
# CLAUDE.md lists the class and has the new bullet
cmd: grep -q '`GLContext`, `Library`, `Subsystem` and `Properties` are the only RAII wrappers so far' CLAUDE.md && grep -c '^- \*\*`Properties` (`SDL_properties.h`):\*\*' CLAUDE.md
expect: 1
# CLAUDE.md gained exactly one line
cmd: tr -d '\r' < CLAUDE.md | wc -l
expect: 59
# DEVELOPMENT.md has the component line
cmd: grep -c '^- \*\*Properties\*\* (`Properties.h`)' DEVELOPMENT.md
expect: 1
# DEVELOPMENT.md lines fit in 120 columns, except the one long line already there
cmd: tr -d '\r' < DEVELOPMENT.md | awk 'length > 120' | wc -l
expect: 1
# DEVELOPMENT.md records no progress in the new text
cmd: sed -n '/^- \*\*Properties\*\* /,/^- \*\*Lifetime kernel\*\* /p' DEVELOPMENT.md | grep -iE 'milestone|not yet|so far|today|planned|retrofit|will be' | wc -l
expect: 0
# Only the scoped files changed outside the artifacts
cmd: git diff --name-only 6624aa86a570957a090c4f521966f8256bf82495 HEAD -- . ':(exclude)implementation-artifacts' | grep -vxE 'CLAUDE\.md|CMakeLists\.txt|DEVELOPMENT\.md|README\.md|include/Sdlx/(Properties|Window|Renderer|Texture|Surface|GPUDevice)\.h|src/(Properties|Window|Renderer|Texture|Surface|GPUDevice)\.cpp|test/(Properties|Window|Renderer|Texture|Surface|GPUDevice)Test\.cpp' | wc -l
expect: 0
# The working tree matches what is committed
cmd: git diff --quiet HEAD -- include src test CMakeLists.txt README.md CLAUDE.md DEVELOPMENT.md
expect: exit 0
# The version is unchanged
cmd: grep -c 'VERSION 0.1.0' CMakeLists.txt
expect: 1
```
