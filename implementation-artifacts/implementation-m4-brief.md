# implementation-m4 — Brief

## Goal
Milestone 4 (Housekeeping and design documentation, design reference item 0.4) of the Sdlx implementation project: write the wrapper design rules and the procedure for adding a wrapper into `DEVELOPMENT.md`, where developers and later planners read them (they name the real kernel and helper APIs of `include/Sdlx/Lifetime.h` and `include/Sdlx/Memory.h`), and fix four small inconsistencies: `.gitignore` ignores the local Doxygen output `docs/html/`; an installed SDL3 must be 3.4 or newer (`FIND_PACKAGE_ARGS` in `CMakeLists.txt`, `find_dependency` in `cmake/SdlxConfig.cmake.in`); `DEVELOPMENT.md` and `CLAUDE.md` stop claiming that Doxygen reads `README.md` and `DEVELOPMENT.md`. No library, test, tool or Doxyfile change. Every change is given verbatim below (§ Required changes); the work is applying it exactly and passing both build gates.

## Context

### Repository
- product: Sdlx, a C++17 static library wrapping SDL3 (namespace `Sdlx`). Primary checkout: `C:/Users/John/Projects/Sdlx` (Git Bash `/c/Users/John/Projects/Sdlx`; WSL `/mnt/c/Users/John/Projects/Sdlx`).
- working branch: `milestone/4-housekeeping`, starting commit `eeb04d233662630fb02381fde31790b8f394f75b` (equal to `develop` at seeding). Integration branch `develop`; remote default `master`. Nothing is pushed.
- layout: `include/Sdlx/*.h` public headers (26, incl. `Lifetime.h`, `Memory.h`); `src/*.cpp`; `test/*.cpp` (each becomes executable `Sdlx_<filename>`); `cmake/SdlxConfig.cmake.in` (package config template); `Doxyfile.in`; `tools/` (`build-and-test.sh`, `check-linux.sh`, `SdlCoverage.cmake`); `docs/` (`claude-implementation-plan-for-reference.md`, `sdl-exclusions.txt`; no `docs/html/`); `implementation-artifacts/` (pipeline artifacts); `CMakeLists.txt`; `CMakePresets.json`; `CLAUDE.md`; `DEVELOPMENT.md`; `README.md`; `.gitignore`.
- at the start: `ctest --test-dir build -C Release -N` reports `Total Tests: 613`; primary `build/` is configured with preset `ci` (Visual Studio 17 2022, warnings as errors, header verification) and its SDL3 and SDL3_image are fetched (cache `SDL3_DIR` points at `build/CMakeFiles/pkgRedirects`), not found installed.
- `DEVELOPMENT.md` orients a developer new to the project: architecture, file structure, tools, procedures, environment. It NEVER records progress, what is implemented, what is missing, milestones or plans. Its prose is wrapped at 120 columns, bullets continue with a 2-space indent, numbered-list items with a 3-space indent; one pre-existing line (§ Documentation, `Doxygen must be installed. Graphviz ...`) is longer than 120 columns and stays as it is.
- `CLAUDE.md` holds conventions and non-obvious decisions; every bullet is ONE unwrapped line.

### Files this milestone changes
md5 is of the file content with every CR removed (`tr -d '\r' < FILE | md5sum`); line counts are `wc -l` of the same.

| file | start: lines | start: md5 | end: lines | end: md5 | working-tree EOL |
| --- | --- | --- | --- | --- | --- |
| `DEVELOPMENT.md` | 330 | `e4e0e3b5fed286d48b6abd27e69e6d5d` | 509 | `57902b8e7c52abb8f854c033b4704c93` | CRLF |
| `CLAUDE.md` | 57 | `85a06948690fe693df6d3f23baa4d90c` | 57 | `a8a75950063ef69923d3ff220c780d95` | CRLF |
| `CMakeLists.txt` | 416 | `e20b70113858bfcd42a50d6a860516b8` | 417 | `f55dd10b1a9401c7c3949c82fdded4a5` | CRLF |
| `cmake/SdlxConfig.cmake.in` | 10 | `b079574db7bf00ad2b469e34d4b17cab` | 10 | `dd94a0e56a010f85b05bbabde18ae928` | LF |
| `.gitignore` | 80 | `38cc68cc07ac8c2ce130c5227a5a9eab` | 83 | `4eeb13a73bd2261b6499d0b0c9a4e9bc` | CRLF |

- The end md5s were computed by applying § Required changes to the start files exactly (verified at seeding). An end md5 that does not match means the edit is not byte-exact (a missing/extra space, blank line, wrapped line, changed backtick, smart quote, trailing whitespace, or an edit outside the anchors). Fix the edit; never change the text to "improve" it.
- `core.autocrlf=true`: the working tree may hold CRLF, the index holds LF. The md5 strips CR, so either line ending passes; git normalizes on commit. Every file ends with a newline.
- Line numbers below are of the starting commit `eeb04d2`; an earlier edit to the same file shifts them. Locate every edit by its quoted anchor text, not by number.

### Commands (Git Bash, from a checkout or worktree root)
- full gate, Windows: `MSBUILDDISABLENODEREUSE=1 bash tools/build-and-test.sh [<build-dir>]` — configures the tree with preset `ci` only if its cache lacks the CI settings, builds Release (warnings as errors), builds `Sdlx_verify_interface_header_sets` (every public header compiles on its own), runs every test with `ctest --output-on-failure --no-tests=error`. Exit 0 only if all pass. Default build dir is the checkout's `build/`. A change to `CMakeLists.txt` makes the next build re-run CMake by itself.
- full gate, Linux: `bash tools/check-linux.sh` — builds and tests the checkout containing the script inside WSL distro `Ubuntu` (preset `ci-linux`, headless, g++ 11.4; build tree `~/sdlx-wsl/build/<checkout name>-<hash>`, dependency cache `~/sdlx-wsl/deps`, offline once cached). Exit 0 only if build, header verification and tests pass.
- worker build tree (a worktree has no build tree; needed only to test a `CMakeLists.txt` change in a worktree): `MSBUILDDISABLENODEREUSE=1 bash tools/build-and-test.sh C:/Users/John/sb/m4-<step id>` (reuses the primary checkout's `build/_deps` sources, no network; compiles SDL3 from source, minutes). Configure only, no compile (proves `CMakeLists.txt` still parses and configures), from the worktree root:
  ```sh
  B=C:/Users/John/sb/m4-<step id>
  D=C:/Users/John/Projects/Sdlx/build/_deps
  cmake --preset ci -B "$B" -DFETCHCONTENT_SOURCE_DIR_SDL3=$D/sdl3-src -DFETCHCONTENT_SOURCE_DIR_SDL3_IMAGE=$D/sdl3_image-src -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=$D/googletest-src
  ```
  With `FETCHCONTENT_SOURCE_DIR_SDL3` set, FetchContent uses that source and does not try `find_package`, so this proves the file configures, not the version check.
- whole-file check: `tr -d '\r' < FILE | md5sum | cut -d' ' -f1` (compare with the end md5 above).
- Doxygen 1.18.0 is on PATH but is not a gate; Doxygen does not read any file this milestone changes.
- never run a formatter (clang-format, Prettier) on Markdown, `.gitignore` or CMake files.

### Host environment
- Windows 11, Git Bash; 16 cores, 15.7 GB RAM (often ~5 GB free); WSL2 `Ubuntu` 22.04 with ~7 GB.
- memory hazard (observed in milestones 1 and 3): two compile-heavy processes at once (two builds, a build and a gate, the Windows and WSL gates overlapping) exhausted memory and Claude Code killed the run, including background shells. Never run two at once; run gates in the foreground; `MSBUILDDISABLENODEREUSE=1` for Windows builds.
- worker worktrees: `C:/Users/John/Projects/worktrees/implementation-m4-<step id>`; worker build trees `C:/Users/John/sb/m4-<step id>` (short path outside the worktree: a long path breaks the SDL3_image clone). Never write under the primary checkout's `build/` from a worker.

### Facts (verified at the starting commit)
- F1 `Doxyfile.in`: `INPUT = src include/@PROJECT_NAME@` (lines ~994-995), `RECURSIVE = NO`, `USE_MDFILE_AS_MAINPAGE` empty. Doxygen therefore reads `src/` and `include/Sdlx/` only, not `README.md` or `DEVELOPMENT.md`. `Doxyfile.in` is NOT changed (the docs are corrected to match it).
- F2 Statements to correct: `DEVELOPMENT.md` lines 300-301 ("Doxygen reads `README.md` (as the main page), `DEVELOPMENT.md`, `src/` and `include/Sdlx/`"); `CLAUDE.md` line 24 ("It reads `README.md`, `DEVELOPMENT.md`, `src/` and `include/Sdlx/`"). No other file states it (`README.md` line 107 only says the docs are generated with Doxygen and stays).
- F3 Local Doxygen command (documented in `DEVELOPMENT.md` § Documentation and `CLAUDE.md` § Commands): `cmake -S . -B build -DSdlx_DOXYGEN_OUTPUT_DIRECTORY=docs && cmake --build build --target docs` writes HTML to `docs/html/`, beside the tracked `docs/*.md`/`docs/*.txt`. `.gitignore` has no rule for it today. `git check-ignore -q docs/html/index.html` with the pattern `docs/html/` exits 0 even when the path does not exist, and `docs/sdl-exclusions.txt` stays not ignored (verified in a scratch repo with git 2.56).
- F4 `CMakeLists.txt` lines 86-100: `if(NOT TARGET SDL3::SDL3)` / `FetchContent_Declare(SDL3 ... GIT_TAG release-3.4.20 ... ${FETCH_SYSTEM} ... FIND_PACKAGE_ARGS 3 CONFIG  # Must come last, since it takes every argument after it)`. `FIND_PACKAGE_ARGS` takes every argument after it, so it must stay the LAST argument, after `${FETCH_SYSTEM}`. The SDL3_image block (lines 102-111) has a textually identical `FIND_PACKAGE_ARGS 3 CONFIG ...` line that must NOT change. `cmake/SdlxConfig.cmake.in` line 3 `find_dependency(SDL3 3 CONFIG)`, line 4 `find_dependency(SDL3_image 3 CONFIG)` (line 4 must NOT change).
- F5 SDL3's package version file is written with `write_basic_package_version_file(... COMPATIBILITY AnyNewerVersion)` (`build/_deps/sdl3-src/CMakeLists.txt` ~line 4196): a request for `3.4` accepts any installed SDL3 >= 3.4 (3.4.20 included) and rejects 3.0-3.3, after which FetchContent fetches the pinned `release-3.4.20`.
- F6 Sdlx already needs SDL 3.4: `src/Cursor.cpp` calls `SDL_CreateAnimatedCursor`, documented "available since SDL 3.4.0" (`build/_deps/sdl3-src/include/SDL3/SDL_mouse.h` ~line 663).
- F7 Kernel API (`include/Sdlx/Lifetime.h`, namespace `Sdlx::detail`): `SESSION_PROPERTY`, `STATE_PROPERTY`, `currentSession()` (0 on failure), `isCurrentSession(session)`, `runDeferredReleases()`, class `ObjectState` (`alive()`, `session()`, `attach`, `attached`, `detach`, `addPreDestroyStep`, `removePreDestroyStep`, `runPreDestroySteps` — newest first, only if alive), `getObjectState(SDL_PropertiesID)` (nullptr on failure), class `SubsystemHold(SDL_InitFlags)` (copyable, `flags()`, `reset()`, `swap()`), `template <typename T> class Shared` (`Shared(T *, Destroy)`, `get()`, `release()` disowns for every copy, `reset()`, `swap()`, `useCount()`). Helper API (`include/Sdlx/Memory.h`): namespace `Sdlx`: `SdlDeleter`, `SdlPtr<T>`; namespace `Sdlx::detail`: `takeString`, `takeArray`, `takeStrings`, `registerCallback`, `findCallback`, `unregisterCallback`, `CallbackRegistration<R(Args...)>` (`userdata()`, `unregister()`, static `trampoline`, static `invoke`), `OneShotCallback<R(Args...)>` (`userdata()`, `release()`, static `trampoline`, static `invoke`). The verbatim text in § Required changes already uses these names; this list is for checking it, not for adding to it.
- F8 Source of the two new sections: design reference `docs/claude-implementation-plan-for-reference.md` §2.1-§2.6 (handle forms, standard members, lifetime mechanisms, the eight kernel rules, documented residual rules, errors/callbacks/returned memory, per-item definition of done, headless testing). The verbatim text restates §2 without class examples that would describe progress (no "after this project" class lists).

## Required changes (verbatim)

Apply each change exactly. Each block is fenced with four backticks (````text ... ````); the fence lines are not part of the text; every single backtick inside a block is a literal Markdown code-span backtick; every space and blank line inside a block is significant. "Line N" refers to the starting commit. Insert nothing else, change nothing else.

### D1 — `DEVELOPMENT.md` § Architecture / § Dependencies: SDL 3.4 requirement
Replace the paragraph of block D1-OLD (lines 69-73; it directly follows the line `### Dependencies` and a blank line) with the paragraph of block D1-NEW (6 lines). The blank line after it and the bullet list below stay.

D1-OLD:
````text
SDL3 and SDL3_image are linked through CMake targets. If the targets `SDL3::SDL3` or `SDL3_image::SDL3_image`
already exist, because a parent project added the library itself, Sdlx uses them. Otherwise they are fetched with
`FetchContent`, but only when they are not already installed (`FIND_PACKAGE_ARGS`). `SDL3::SDL3` is a public
dependency, because the public headers include `<SDL3/SDL.h>`. `SDL3_image::SDL3_image` is private. Notes on the
fetch:
````

D1-NEW:
````text
SDL3 and SDL3_image are linked through CMake targets. If the targets `SDL3::SDL3` or `SDL3_image::SDL3_image`
already exist, because a parent project added the library itself, Sdlx uses them. Otherwise they are fetched with
`FetchContent`, but only when they are not already installed (`FIND_PACKAGE_ARGS`). An installed SDL3 must be version
3.4 or later, because Sdlx calls functions that SDL added in 3.4, and the package config (`cmake/SdlxConfig.cmake.in`)
asks for the same version. `SDL3::SDL3` is a public dependency, because the public headers include `<SDL3/SDL.h>`.
`SDL3_image::SDL3_image` is private. Notes on the fetch:
````

### D2 — `DEVELOPMENT.md`: new section `## Wrapper design`
Insert block D2 (141 lines) as a new top-level section between the end of § Architecture and `## File structure`. At the start, line 88 is the last line of the last `### Dependencies` bullet (`  because Sdlx's install rules may install them.`), line 89 is blank, line 90 is `## File structure`. Result: `  because Sdlx's install rules may install them.` / blank line / block D2 (first line `## Wrapper design`, last line `  SDL refused, let it go and it is deleted uncalled.`) / blank line / `## File structure`.

D2:
````text
## Wrapper design

These rules apply to every wrapper. Their principle is to mirror SDL's ownership tree instead of fighting it.

### Handle forms

Each kind of SDL object becomes one form of handle:

| Form | SDL shape | Copyable | Destroys the SDL object |
|---|---|---|---|
| Owner | handle or ID with create and destroy, or open and close | no (move-only) | yes |
| Owner sharing SDL's count | handle that SDL reference-counts | yes; a copy adds a reference | when SDL's count is 0 |
| Owner sharing an Sdlx count | uncounted handle that a dependent must keep alive | yes | when the last copy goes |
| Borrowed handle (`X::borrow(raw)`) | object that SDL or another owner owns | as its class | never |
| ID value | ID that names something SDL owns | yes | not applicable |
| Guard | paired calls: lock and unlock, begin and end, map and unmap | no; made from an lvalue | no; ends the pairing |
| Registration | callback registered with add and remove | no (move-only) | no; it unregisters the callback |
| Static members | functions on subsystem-wide state | not applicable | not applicable |

Functions on subsystem-wide state are static members of the most closely related class. Plain SDL structs
(`SDL_Rect`, `SDL_Color`, `SDL_AudioSpec`, create-info structs) are used as they are. Stateless queries with nothing
to own are not wrapped, and neither is anything the C++ standard library covers (threads, mutexes, atomics, time).

### Standard members

Every owner has an `explicit` constructor that adopts a raw handle, `get()`, `release()`, `reset()`, `swap()` and
`explicit operator bool`, and no implicit conversion to the raw handle. In addition:

- `static X borrow(raw)` returns a non-owning `X` for an object that SDL or someone else owns, and `owns()` tells an
  owning handle from a borrowed one. A getter that would return a raw pointer to a wrapped object returns a borrowed
  handle instead.
- `static X share(raw)`, on a class that shares SDL's count, adds a reference.
- A constructor takes its parent's wrapper (`X(Parent const &, ...)`), never the parent's raw pointer. Only the
  adopting constructor, `borrow` and `share` take a raw handle, and it is the handle of the object itself.
- No wrapper stores a raw pointer to another wrapped object. It holds that object's wrapper or a share of it.
- Member functions are named for the SDL function without `SDL_` and the entity noun, in camelCase
  (`SDL_SetWindowTitle` becomes `Window::setTitle`).

### Lifetime mechanisms

Where SDL destroys dependents along with a parent, the parent is destroyed when its owner says so, and every dependent
wrapper reads as empty from then on: `get()` returns `nullptr`, `operator bool` is false and the destructor does
nothing. Where a dependent only needs its parent to exist, and nobody can see when the parent is destroyed, the
dependent keeps the parent alive. Where SDL counts references itself, copies and dependents use that count.

Each mechanism is used only where a relationship between objects calls for it:

- **SDL share** (SDL counts references): a copy adds a reference, and a dependent that needs the object holds a copy.
- **Sdlx share** (a dependent needs its parent alive, SDL has no count, and the delay is invisible): the parent is a
  copyable handle over a `Shared<T>`, which destroys the object when the last copy goes.
- **Observe** (SDL can destroy the object along with something else): the object's `ObjectState` hangs from a property
  of the object's own properties. SDL's cleanup of that property clears `alive()` whatever path destroys the object,
  and a wrapper that sees it cleared is empty.
- **Session check** (`SDL_Quit` destroys or invalidates the object): the wrapper records `currentSession()` when it
  takes the object. Once `isCurrentSession` returns false for that number, the wrapper is empty and makes no destroy
  call.
- **Subsystem hold** (the object needs a subsystem to stay up): the wrapper keeps a `SubsystemHold`, so only
  `SDL_Quit` can take the subsystem down.
- **Guard** (paired calls): a scoped object made only from an lvalue. It holds a share of a counted subject, or is
  tracked by a move-only subject that ends it first if the subject finishes.
- **Attached state** (an SDL object needs a C++ callable or bookkeeping for as long as it exists): it is stored in the
  object's `ObjectState` (`attach`, `attached`, `detach`), not in the wrapper, so moving or releasing the wrapper
  doesn't strand it.
- **Pre-destroy step** (something must be undone while the object is still intact): it is added with
  `ObjectState::addPreDestroyStep`, and the wrapper calls `runPreDestroySteps` before SDL's destroy function. It runs
  only when destruction goes through Sdlx.

### Lifetime kernel

The mechanisms are built from the lifetime kernel, `include/Sdlx/Lifetime.h`. It is in namespace `Sdlx::detail`
and is not for application use.

- `currentSession()` returns the number of the current SDL session, or 0 on failure. It installs a pointer property,
  `SESSION_PROPERTY`, on SDL's global properties, whose cleanup changes the number exactly when `SDL_Quit` runs.
  `isCurrentSession(session)` compares a recorded number with the current one and makes no SDL call.
- `getObjectState(props)` returns the one `ObjectState` of an SDL object, creating it on first use under the pointer
  property `STATE_PROPERTY` of the object's properties, or `nullptr` on failure. An `ObjectState` reports `alive()`
  and `session()`, holds attached values (`attach`, `attached`, `detach`) and holds pre-destroy steps
  (`addPreDestroyStep`, `removePreDestroyStep`, `runPreDestroySteps`, which runs them newest first, and only if the
  object is alive).
- `SubsystemHold(flags)` takes a share of Sdlx's single `SDL_InitSubSystem` call for each subsystem flag. Copies share
  it. The subsystem quits when the last hold on it goes, and a hold made before `SDL_Quit` quits nothing.
- `Shared<T>(object, destroy)` owns an object that has no SDL reference count. Copies share it, and the last copy
  destroys it unless the session changed. `release()` disowns the object for every copy.
- `runDeferredReleases()` frees the state blocks that property cleanups handed over. `currentSession` and
  `getObjectState` call it.

### Kernel rules

The kernel follows these rules, and so does every wrapper that uses it. Each comes from SDL's source;
`test/LifetimeTest.cpp` asserts the SDL behavior they rely on, so run it whenever the SDL version changes.

1. One state block per SDL object, reached through one pointer property with a cleanup callback. Get-or-create runs
   inside `SDL_LockProperties`, because a second set of the property would fire the first one's cleanup.
2. If the property can't be installed, creation fails like any other failure and leaves an empty wrapper.
3. A cleanup callback does atomic writes and plain C++ only. It makes no SDL call: during the final sweep of
   `SDL_Quit`, anything that creates a properties object (`SDL_Log` and `SDL_SetHint` included) never returns. It
   never writes to the properties being destroyed, and never drops the last share of another object.
4. Observation is installed only where something other than the owner can destroy the object. The sole owner of an
   object that SDL never destroys needs none.
5. Sdlx makes exactly one `SDL_InitSubSystem` call per subsystem flag and shares it, because SDL's own count is a
   non-atomic `Uint8` that wraps at 255. The matching quit call is skipped if the session changed, or it would take
   down a later session.
6. A software renderer takes no video hold, so it keeps working with video uninitialized.
7. Kernel statics are never destroyed, so wrappers with static storage duration can still use them at exit.
8. Every member function reaches SDL through `get()`. An SDL call that crashes on `nullptr` gets a guard.

Some rules can't be enforced, so they are documented with `@warning` where they apply, and nothing else is:

- raw pointers taken through `get()` or `release()`, and pixel pointers kept after a lock ends;
- memory SDL keeps by pointer, such as a surface over caller pixels or a memory I/O stream (each such function has
  an owning alternative);
- use from several threads: "check alive, then use" is not atomic, and SDL's threading rules still apply;
- destruction that bypasses Sdlx (a raw `SDL_DestroyWindow` or `SDL_Quit`), which skips pre-destroy steps;
- an unbalanced `SDL_QuitSubSystem` in application code, which can take a subsystem down without a session change.

### Errors, callbacks and returned memory

- Errors: no exceptions. A failed constructor leaves an empty object, functions return SDL's `bool` or sentinel, and
  the caller reads `SDL_GetError`.
- Callbacks: a `std::function` behind a `noexcept` trampoline. A callable that throws terminates the program, since
  an exception can't cross SDL's C frames. The Doxygen comment names the thread each callback runs on. A callable is
  never deleted while SDL may still call it.
- Returned memory never reaches the caller as a raw pointer to free: strings come back as `std::string`, short lists
  as `std::vector` and large buffers as `SdlPtr<T>`.

The helpers for these are in `include/Sdlx/Memory.h`:

- `SdlPtr<T>` (namespace `Sdlx`) is a `std::unique_ptr` whose deleter, `SdlDeleter`, calls `SDL_free`.
- `takeString`, `takeArray` and `takeStrings` (namespace `Sdlx::detail`) copy SDL-allocated memory into a
  `std::string` or `std::vector` and always free the original. They accept only non-const pointers, since SDL returns
  memory it keeps as const. `takeArray` takes its count by reference, so `takeArray(SDL_GetDisplays(&count), count)`
  reads the count after SDL writes it, whatever the order the arguments are evaluated in.
- `CallbackRegistration<R(Args...)>` (namespace `Sdlx::detail`) is for a callback registered with add and remove.
  Pass SDL its static `trampoline` and its `userdata()`, which is a registry key, not a pointer. `unregister()`
  removes the key without waiting: a call in progress keeps the callable alive, and a call that finds no key returns
  `R{}`. `registerCallback`, `findCallback` and `unregisterCallback` are the registry underneath, for a trampoline
  of another shape.
- `OneShotCallback<R(Args...)>` (namespace `Sdlx::detail`) is for a callback SDL calls once. Pass SDL its
  `trampoline` and `userdata()`, then `release()` it if SDL accepted it; the trampoline deletes it after the call. If
  SDL refused, let it go and it is deleted uncalled.
````

### D3 — `DEVELOPMENT.md`: new section `## Adding a wrapper`
Insert block D3 (34 lines) as a new top-level section between the end of § Tools and `## Documentation`. At the start, line 289 is `naming the line.` (last line of § Tools → `### docs/sdl-exclusions.txt`), line 290 is blank, line 291 is `## Documentation`. Result: `naming the line.` / blank line / block D3 (first line `## Adding a wrapper`, last line `9. Commit one class at a time.`) / blank line / `## Documentation`. Its links `#handle-forms`, `#lifetime-mechanisms`, `#standard-members` and `#architecture` are the GitHub anchors of the headings `### Handle forms`, `### Lifetime mechanisms`, `### Standard members` (block D2) and `## Architecture`.

D3:
````text
## Adding a wrapper

To wrap a family of SDL functions as a class `X`:

1. Choose the form from [Handle forms](#handle-forms), and for each relationship between the object and other SDL
   objects (its parent, its dependents, the subsystem it needs, `SDL_Quit`), the mechanism from
   [Lifetime mechanisms](#lifetime-mechanisms). Base the choice on what SDL's source does when it destroys the
   object, and add a test that asserts each SDL behavior the choice relies on, so an SDL version that changes it
   fails the test.
2. Put the class in `include/Sdlx/X.h` and `src/X.cpp`, and add them to `PUBLIC_HEADERS` and `SOURCES` in
   `CMakeLists.txt`. The header must compile on its own, so it includes everything it uses, and the code must build
   without warnings with MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic`.
3. Wrap every function of the SDL family, or list it in `docs/sdl-exclusions.txt` with a reason.
   `cmake -DHEADERS=<SDL header> -P tools/SdlCoverage.cmake` must report nothing missing for the header.
4. Give the class the [standard members](#standard-members). Use the kernel (`Lifetime.h`) for its lifetimes and the
   helpers (`Memory.h`) for returned memory and callbacks. Store no raw pointer to another wrapped object, and use
   `@warning` only for the rules that can't be enforced.
5. Write `test/XTest.cpp`. Cover creation, failure, the empty object, moves and the escape hatches (`borrow`, `share`,
   `release`), as the existing tests do. Add lifetime tests, in GoogleTest suites whose names start with `XLifetime`:
   destroy objects in the wrong order and assert the result (empty, or the parent still alive), and quit SDL with the
   object alive where the session check applies.
6. Keep the tests headless:
   - Set driver hints before initializing: video `dummy` (`offscreen` for OpenGL and Vulkan), audio `dummy` or
     `disk`, camera `dummy`.
   - Use no hardware: joysticks and gamepads are virtual (`SDL_AttachVirtualJoystick`).
   - Never show UI. A message-box test sets `SDL_HINT_VIDEO_DRIVER` to `dummy` first; otherwise SDL tries every
     driver's message box, which can open a real, blocking dialog on Windows.
   - Skip with `GTEST_SKIP` when a capability is missing, as the GPU tests do. Where a subsystem has no headless
     device, test enumeration, failure paths and the empty object.
7. Run `bash tools/build-and-test.sh` and `bash tools/check-linux.sh`; both must pass. Format the changed files with
   clang-format, and keep clang-tidy and Doxygen free of warnings.
8. Add the class to the `Status` list in `README.md`, to `CLAUDE.md` (replacing any note the change reverses) and,
   as one line, to [Architecture](#architecture) in this file.
9. Commit one class at a time.
````

### D4 — `DEVELOPMENT.md` § Documentation: Doxygen input statement
Replace the two lines of block D4-OLD (lines 300-301; they follow the fenced `cmake ... --target docs` example and a blank line) with the three lines of block D4-NEW. The blank line after them and the paragraph `When CI builds the documentation on ...` stay.

D4-OLD:
````text
The HTML is written to `docs/html`. Doxygen reads `README.md` (as the main page), `DEVELOPMENT.md`, `src/` and
`include/Sdlx/`. Keep the build free of Doxygen warnings.
````

D4-NEW:
````text
The HTML is written to `docs/html`, which git ignores. Doxygen reads only `src/` and `include/Sdlx/` (`INPUT` in
`Doxyfile.in`), so `README.md` and this file are not part of the generated documentation. Keep the build free of
Doxygen warnings.
````

### C1 — `CLAUDE.md` § Commands: Doxygen input statement
Replace line 24 (the whole line, block C1-OLD) with the single line of block C1-NEW.

C1-OLD:
````text
- Doxygen must build with zero warnings. It reads `README.md`, `DEVELOPMENT.md`, `src/` and `include/Sdlx/`.
````

C1-NEW:
````text
- Doxygen must build with zero warnings. It reads only `src/` and `include/Sdlx/` (`INPUT` in `Doxyfile.in`); `README.md` and `DEVELOPMENT.md` are not part of the generated docs.
````

### C2 — `CLAUDE.md` § Things that aren't obvious: SDL 3.4 requirement
Line 30 is the bullet that starts `- **Dependency fetch flags in `CMakeLists.txt` are deliberate:**` and ends `The package config (`cmake/SdlxConfig.cmake.in`) must keep matching the public dependencies.`. Append the text of block C2 to the END of that same line (no line break; block C2 begins with ONE space character, which separates it from the period). The line count of `CLAUDE.md` stays 57; no other line changes.

C2:
````text
 An installed SDL3 must be 3.4 or later (`FIND_PACKAGE_ARGS 3.4 CONFIG`, `find_dependency(SDL3 3.4 CONFIG)`), because Sdlx calls SDL 3.4 functions such as `SDL_CreateAnimatedCursor`; the SDL3_image requirement stays at 3.
````

### G1 — `.gitignore`: ignore the local Doxygen output
After the last line (line 80, `*.orig`, under `# Araxis Merge artifacts`), append one blank line and the two lines of block G1, so the file ends `*.orig` / blank / `# Doxygen output (...)` / `docs/html/` and a final newline.

G1:
````text
# Doxygen output (cmake -DSdlx_DOXYGEN_OUTPUT_DIRECTORY=docs writes docs/html)
docs/html/
````

### K1 — `CMakeLists.txt`: comment on the SDL3 requirement
Insert the single line of block K1 (4-space indent) directly after line 86 `if(NOT TARGET SDL3::SDL3)` and before line 87 `    FetchContent_Declare(`.

K1:
````text
    # Sdlx calls SDL 3.4 functions (SDL_CreateAnimatedCursor), so an installed SDL3 must be 3.4 or newer
````

### K2 — `CMakeLists.txt`: require SDL3 3.4
In the SDL3 `FetchContent_Declare` ONLY (line 93 at the start, the line after `        ${FETCH_SYSTEM}     # Not EXCLUDE_FROM_ALL, because Sdlx's install rules may install it` inside `if(NOT TARGET SDL3::SDL3)`), replace block K2-OLD with block K2-NEW: the only difference is `3` → `3.4`. It stays the last argument, directly followed by the line `    )`. The SDL3_image block's line (line 110 at the start, inside `if(NOT TARGET SDL3_image::SDL3_image)`) has the same text and stays `3`.

K2-OLD:
````text
        FIND_PACKAGE_ARGS 3 CONFIG  # Must come last, since it takes every argument after it
````

K2-NEW:
````text
        FIND_PACKAGE_ARGS 3.4 CONFIG  # Must come last, since it takes every argument after it
````

### P1 — `cmake/SdlxConfig.cmake.in`: require SDL3 3.4
Replace line 3 (block P1-OLD) with block P1-NEW. Line 4 `find_dependency(SDL3_image 3 CONFIG)` stays.

P1-OLD:
````text
find_dependency(SDL3 3 CONFIG)
````

P1-NEW:
````text
find_dependency(SDL3 3.4 CONFIG)
````

### Ripple notes (already reflected in the blocks; nothing extra to do)
- `.gitignore` (G1) is mentioned in D4-NEW ("which git ignores").
- The SDL 3.4 requirement (K1, K2, P1) is mentioned in D1-NEW and C2.
- `README.md` is not changed: its Requirements list does not mention an SDL version.

## Constraints
- files this milestone may change: `DEVELOPMENT.md`, `CLAUDE.md`, `.gitignore`, `CMakeLists.txt`, `cmake/SdlxConfig.cmake.in`, plus pipeline artifacts under `implementation-artifacts/`. Nothing else: no file under `src/`, `include/`, `test/`, `tools/`, `docs/`, `.github/`; not `Doxyfile.in`, `README.md`, `CMakePresets.json`, `.gitattributes`, `.clang-format`, `.clang-tidy`, `test/CMakeLists.txt`.
- every change is exactly as given in § Required changes: each changed file's end md5 must match the table in § Files this milestone changes. A block found to be factually wrong is a brief defect: report it (`status: fail` with the evidence), never rewrite the text yourself.
- `Doxyfile.in` is unchanged (`git diff --quiet develop -- Doxyfile.in`).
- `CMakeLists.txt`: only K1 and K2. `project(Sdlx VERSION 0.1.0 ...)` unchanged (a version change triggers a release tag). `FIND_PACKAGE_ARGS` stays the last argument of each `FetchContent_Declare`. The SDL3_image requirement (`FIND_PACKAGE_ARGS 3 CONFIG` in its block, `find_dependency(SDL3_image 3 CONFIG)`) is unchanged. `cmake_minimum_required(VERSION 3.24...4.5)` unchanged.
- `DEVELOPMENT.md` never records progress, milestones, plans, or what is implemented or missing.
- `CLAUDE.md` bullets stay single lines; line count stays 57.
- never run a formatter or auto-fixer on any changed file (all are Markdown, CMake or gitignore).
- builds: at most one compile-heavy process on the machine at a time; Windows and WSL gates never overlap; gates run in the foreground; `MSBUILDDISABLENODEREUSE=1` for Windows builds.
- git: commit only on the working branch (via the pipeline); no push; no `sudo`; never edit anything under `build/` or fetched dependency sources.

## Assumptions
- Milestones 1-3 are merged on this branch: the tools work as documented in `DEVELOPMENT.md` § Tools; `include/Sdlx/Lifetime.h` and `include/Sdlx/Memory.h` hold the API of fact F7.
- The baseline is green: 613 tests pass on Windows and in WSL at the starting commit, so a gate failure after this milestone's changes is a regression caused by the `CMakeLists.txt` edit (the only edit the build reads).
- No SDL3 is installed on the Windows host or in WSL (both trees fetch it), so raising the requested version changes nothing in the gate builds except a CMake re-run.
- The verbatim text in § Required changes is the planner's decision; later milestones' planners read `DEVELOPMENT.md` § Wrapper design as the restated design rules (project plan § Planner standard context).

## Out of scope
- any change to the design itself, to `Doxyfile.in` (including making Doxygen read `README.md`), to library, test or tool code.
- updating the existing § Architecture bullets of `DEVELOPMENT.md` or `CLAUDE.md` bullets that describe current class lifetimes (later retrofit milestones replace them).
- `README.md` (no SDL version or Doxygen statement to fix there), `CMakePresets.json`, CI workflows, version, releases, pushing.
- clang-format, clang-tidy and Doxygen as gates.

## Definition of Done (project)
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
# Tracked docs are not ignored
cmd: ! git check-ignore -q docs/sdl-exclusions.txt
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
# DEVELOPMENT.md sections are in order
cmd: grep -E '^## ' DEVELOPMENT.md | tr -d '\r' | paste -sd, -
expect: ## Architecture,## Wrapper design,## File structure,## Building,## Testing,## Tools,## Adding a wrapper,## Documentation,## CI/CD
# Wrapper design subsections are in order
cmd: sed -n '/^## Wrapper design/,/^## File structure/p' DEVELOPMENT.md | grep -E '^### ' | tr -d '\r' | paste -sd, -
expect: ### Handle forms,### Standard members,### Lifetime mechanisms,### Lifetime kernel,### Kernel rules,### Errors, callbacks and returned memory
# Wrapper design names the real kernel and helper APIs
cmd: s="$(sed -n '/^## Wrapper design/,/^## File structure/p' DEVELOPMENT.md)"; for n in 'include/Sdlx/Lifetime.h' 'include/Sdlx/Memory.h' 'Sdlx::detail' currentSession isCurrentSession SESSION_PROPERTY getObjectState STATE_PROPERTY ObjectState 'alive()' attach detach addPreDestroyStep removePreDestroyStep runPreDestroySteps SubsystemHold 'Shared<T>' runDeferredReleases 'SdlPtr<T>' SdlDeleter takeString takeArray takeStrings 'CallbackRegistration<R(Args...)>' 'OneShotCallback<R(Args...)>' registerCallback findCallback unregisterCallback trampoline 'userdata()' 'release()'; do printf '%s' "$s" | grep -qF -- "$n" || { echo "missing $n"; exit 1; }; done
expect: exit 0
# Wrapper design states the eight kernel rules
cmd: sed -n '/^### Kernel rules/,/^### Errors/p' DEVELOPMENT.md | grep -cE '^[1-8]\. '
expect: 8
# Adding a wrapper is a nine-step procedure
cmd: sed -n '/^## Adding a wrapper/,/^## Documentation/p' DEVELOPMENT.md | grep -cE '^[1-9]\. '
expect: 9
# The new sections record no progress
cmd: sed -n '/^## Wrapper design/,/^## File structure/p;/^## Adding a wrapper/,/^## Documentation/p' DEVELOPMENT.md | grep -iE 'milestone|not yet|so far|today|planned|retrofit|implemented|will be' | wc -l
expect: 0
# DEVELOPMENT.md lines fit in 120 columns, except the one long line already there
cmd: tr -d '\r' < DEVELOPMENT.md | awk 'length > 120' | wc -l
expect: 1
# DEVELOPMENT.md is exactly the specified text
cmd: tr -d '\r' < DEVELOPMENT.md | md5sum | cut -d' ' -f1
expect: 57902b8e7c52abb8f854c033b4704c93
# CLAUDE.md is exactly the specified text
cmd: tr -d '\r' < CLAUDE.md | md5sum | cut -d' ' -f1
expect: a8a75950063ef69923d3ff220c780d95
# CMakeLists.txt is exactly the specified text
cmd: tr -d '\r' < CMakeLists.txt | md5sum | cut -d' ' -f1
expect: f55dd10b1a9401c7c3949c82fdded4a5
# SdlxConfig.cmake.in is exactly the specified text
cmd: tr -d '\r' < cmake/SdlxConfig.cmake.in | md5sum | cut -d' ' -f1
expect: dd94a0e56a010f85b05bbabde18ae928
# .gitignore is exactly the specified text
cmd: tr -d '\r' < .gitignore | md5sum | cut -d' ' -f1
expect: 4eeb13a73bd2261b6499d0b0c9a4e9bc
# FIND_PACKAGE_ARGS 3.4 is in the SDL3 declaration and is its last argument
cmd: grep -A1 'FIND_PACKAGE_ARGS 3\.4 CONFIG' CMakeLists.txt | tr -d '\r' | sed 's/  *#.*//; s/^ *//' | paste -sd'|' -
expect: FIND_PACKAGE_ARGS 3.4 CONFIG|)
# The SDL3_image requirement is unchanged
cmd: [ "$(grep -c 'FIND_PACKAGE_ARGS 3 CONFIG' CMakeLists.txt)" = 1 ] && [ "$(grep -c 'find_dependency(SDL3_image 3 CONFIG)' cmake/SdlxConfig.cmake.in)" = 1 ]
expect: exit 0
# Only the five scoped files changed outside the artifacts
cmd: git diff --name-only eeb04d233662630fb02381fde31790b8f394f75b HEAD -- . ':(exclude)implementation-artifacts' | LC_ALL=C sort | paste -sd, -
expect: .gitignore,CLAUDE.md,CMakeLists.txt,DEVELOPMENT.md,cmake/SdlxConfig.cmake.in
# The working tree matches what is committed
cmd: git diff --quiet HEAD -- DEVELOPMENT.md CLAUDE.md CMakeLists.txt cmake/SdlxConfig.cmake.in .gitignore
expect: exit 0
# The version is unchanged
cmd: grep -c 'VERSION 0.1.0' CMakeLists.txt
expect: 1
```
