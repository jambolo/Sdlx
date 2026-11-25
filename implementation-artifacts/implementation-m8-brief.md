# implementation-m8 — Brief

## Goal
Milestone 8 (Retrofit Window and Event, design reference item 1.3 part 2 of 5) of the Sdlx implementation project: make a `Window` impossible to dangle and stop returning raw window pointers. An owning `Window` holds the video subsystem and observes its own window, so it reads as empty (and makes no destroy call) once SDL destroys the window by any path — with its parent window, or at `SDL_Quit`. `Window` gains `borrow(raw)` and `owns()`; `getParent()` and `Event::getWindow()` return borrowed `Window`s; `getSurface()` returns a borrowed `Surface` that empties once SDL replaces or frees the window surface. Pre-destroy steps registered on a window (through the lifetime kernel's state block) run before Sdlx destroys the window, for the window and for every descendant window. Why: today a `Window` whose parent was destroyed calls `SDL_DestroyWindow` on a freed pointer (a new window may reuse the address), a `Window` used after `SDL_Quit` reads freed memory, the window surface is handed out raw, and nothing can undo per-window state (a GPU swapchain claim, Milestone 12) before SDL tears the window down.

## Context

### Repository
- product: Sdlx, a C++17 static library wrapping SDL3 (namespace `Sdlx`). Primary checkout: `C:/Users/John/Projects/Sdlx` (Git Bash `/c/Users/John/Projects/Sdlx`; WSL `/mnt/c/Users/John/Projects/Sdlx`).
- working branch: `milestone/8-retrofit-window`, starting commit `69c420f50b6fe7c8b0572660aa90e152265e897e`. Integration branch `develop`; remote default `master`. Nothing is pushed.
- layout: `include/Sdlx/*.h` public headers (29, incl. `Lifetime.h`, `Memory.h`, `Properties.h`, `Library.h`, `Subsystem.h`, `Surface.h`, `Window.h`, `Event.h`); `src/*.cpp` (one per header); `test/*.cpp` (each file becomes its own executable `Sdlx_<filename>`; `test/CMakeLists.txt` globs `*.cpp` WITHOUT `CONFIGURE_DEPENDS` and is NOT edited); `tools/` (`build-and-test.sh`, `check-linux.sh`, `SdlCoverage.cmake`); `docs/`; `implementation-artifacts/` (pipeline artifacts); `CMakeLists.txt`; `CMakePresets.json`; `CLAUDE.md`; `DEVELOPMENT.md`; `README.md`.
- this milestone adds NO file. All tests go into the existing `test/WindowTest.cpp`, `test/EventTest.cpp` and `test/LifetimeTest.cpp` (a new `test/*.cpp` would not be seen by an already-configured tree). `CMakeLists.txt` is NOT changed.
- at the start (`ctest --test-dir build -C Release -N`, primary `build/` configured with preset `ci`): `Total Tests: 783`; `-R '^Window'` 21 (suites `WindowTest`, `WindowWithVideoTest`); `-R '^Event'` 27; `-R '^LifetimeSdlBehaviorWindow'` 5; `-R '^WindowLifetime'` 0; `-R '^EventWindow\.'` 0.
- files and their state at the starting commit (line numbers read at `69c420f`; every edit shifts them — locate by the quoted text, not the number):
  - `include/Sdlx/Window.h` (472 lines): includes `"Properties.h"`, `"Surface.h"`, `<SDL3/SDL.h>`, `<cstddef>`, `<vector>`. One private member `SDL_Window *window_ = nullptr;` (~469) and `static void destroy(SDL_Window *window) noexcept;`. Creating constructors inline: `Window(char const *title, int width, int height, SDL_WindowFlags flags = 0)` (~38) and `explicit Window(Properties const &props)` (~48); adopting `explicit Window(SDL_Window *window = nullptr) noexcept` (~54); `~Window() { destroy(window_); }` (~57). About 60 inline wrappers call SDL with `window_` directly (`grep -E 'SDL_[A-Za-z]+\(window_' include/Sdlx/Window.h src/Window.cpp | wc -l` prints 66). `SDL_Window *getParent() const { return SDL_GetWindowParent(window_); }` (~130); `SDL_Surface *getSurface() const { return SDL_GetWindowSurface(window_); }` (~432). Three doc comments contain `Destroy or release` (class doc ~25, `createPopup` ~105, `setParent` ~135): each tells callers to destroy children first — this milestone reverses that rule.
  - `src/Window.cpp` (78 lines): move assignment, `release`, `reset`, `swap`, `createPopup` (guard: no window → `SDL_InvalidParamError("parent")`, empty `Window`; because `SDL_CreatePopupWindow` initializes video before it checks the parent), `getICCProfile` (guard: no window → `SDL_InvalidParamError("window")`, empty vector; because `SDL_GetWindowICCProfile` crashes on `nullptr`), `destroy` (never calls `SDL_DestroyWindow(nullptr)`, which would overwrite `SDL_GetError`).
  - `include/Sdlx/Event.h` (222 lines): includes only `<SDL3/SDL.h>`, `<string>`. `SDL_Window *getWindow() const { return SDL_GetWindowFromEvent(&event_); }` (~100). `Event` holds `SDL_Event event_` by value; constructors `Event()`, `explicit Event(Uint32 type)`, `explicit Event(SDL_Event const &)`; `operator->` (const and non-const) gives the `SDL_Event`. `src/Event.cpp` (57 lines).
  - `test/WindowTest.cpp` (356 lines): `static_assert`s at the top (not copyable, nothrow move/swap, explicit adoption, explicit bool); plain `TEST(WindowTest, ...)` (`DefaultOwnsNothing`, `AccessorsFailWithoutAWindow` — asserts `EXPECT_EQ(w.getParent(), nullptr)`, `EXPECT_EQ(w.getSurface(), nullptr)` and finally `SDL_WasInit(SDL_INIT_VIDEO) == 0` —, `DestroyingNothingKeepsTheError`); fixture `WindowWithVideoTest` (anonymous namespace; `SetUp`: hint `dummy` + raw `SDL_InitSubSystem(SDL_INIT_VIDEO)` or `GTEST_SKIP`; `TearDown`: raw `SDL_QuitSubSystem(SDL_INIT_VIDEO)`; helpers `newWindow()` = `SDL_CreateWindow("test", 64, 48, SDL_WINDOW_HIDDEN)`, `exists(SDL_WindowID)`); `TEST_F(WindowWithVideoTest, Surface)` (~339) uses `SDL_Surface *surface = w.getSurface();`.
  - `test/EventTest.cpp` (278 lines): `TEST(EventTest, NoWindow)` (~67) asserts `EXPECT_EQ(e.getWindow(), nullptr);` for `Event e(SDL_EVENT_QUIT)`. Fixtures `EventWithQueueTest` etc. (raw `SDL_InitSubSystem(SDL_INIT_EVENTS)`).
  - `test/LifetimeTest.cpp` (1397 lines): SDL-behavior tripwires (raw SDL only) and kernel tests. Helpers at the top (anonymous namespace): `struct CleanupRecord { std::string name; std::vector<std::string> *order; int count; std::thread::id thread; }`, `bool observe(SDL_PropertiesID props, CleanupRecord *record, char const *name = "test.observed")` (installs a pointer property whose cleanup appends `record->name` to `*record->order`; use a distinct `name` per record on one properties set). Fixture `LifetimeSdlBehaviorWindow` (~334: `SetUp` hint `dummy` + `SDL_InitSubSystem(SDL_INIT_VIDEO)` or `GTEST_SKIP`; `TearDown` `SDL_Quit()`; members `order`, `textureRecord`, `rendererRecord`, `windowRecord`, `childRecord`, `globalRecord`, `lookup`) with 5 tests incl. `DummyDriverParentAtCreation` (~468). The alias `namespace kernel = Sdlx::detail;` is declared (~503) AFTER those tests, inside an anonymous namespace; new tests appended at the END of the file may use `kernel::` or `Sdlx::detail::`.
- other users of `Window` (unchanged by this milestone, must keep compiling and passing): `Renderer.h` (`Renderer(Window const &, ...)`, `Renderer(GPUDevice const &, Window const &)`, `createWithWindow(..., Window &window, Renderer &renderer)` which calls `window.reset(newWindow)`; `Renderer::getWindow()` still returns `SDL_Window *` — Milestone 9), `GLContext.h` (`GLContext(Window const &)`, `makeCurrent(Window const &)`, `swapWindow(Window const &)`; `getCurrentWindow()` still returns `SDL_Window *` — Milestone 10), `GPUDevice.h` (`claimWindow`, `releaseWindow`, swapchain functions take `Window const &`), `GPUCommandBuffer.h` (`acquireSwapchainTexture(Window const &, ...)`). All use only `window.get()` and `reset(raw)`. Tests in `RendererTest.cpp`, `GLContextTest.cpp` (fixture member `Window window_;` reset in `TearDown` before a raw `SDL_QuitSubSystem(SDL_INIT_VIDEO)`), `GPU*Test.cpp` (only empty `Window()`), `SurfaceTest.cpp` (raw SDL windows) use `Window` or raw windows. No `src/` or `include/` file calls `Window::getParent`, `Window::getSurface` or `Event::getWindow` (checked at seeding with `grep -rn`); only `test/WindowTest.cpp` and `test/EventTest.cpp` do.
- private include path `include/Sdlx` (library sources and public headers include siblings by bare name: `#include "Window.h"`); public include path `include` (tests: `#include <Sdlx/Window.h>`).

### Commands (Git Bash, from a checkout or worktree root)
- Windows gate: `MSBUILDDISABLENODEREUSE=1 bash tools/build-and-test.sh [<build-dir>]` — configures the tree with preset `ci` only if its cache lacks the CI settings, builds Release (warnings as errors), builds `Sdlx_verify_interface_header_sets` (every public header compiles on its own), runs every test with `ctest --output-on-failure --no-tests=error`. Exit 0 only if all pass. Default build dir: the checkout's `build/`.
- Linux gate: `bash tools/check-linux.sh` — builds and tests the checkout containing the script inside WSL distro `Ubuntu` (preset `ci-linux`, headless, g++ 11.4 with `-Wall -Wextra -Wpedantic` as errors; build tree `~/sdlx-wsl/build/<checkout name>-<hash>`, dependency cache `~/sdlx-wsl/deps`, offline once cached). Exit 0 only if build, header verification and tests pass.
- GATE RULE (supervisor and workers): every run of `tools/build-and-test.sh` or `tools/check-linux.sh` runs in the FOREGROUND — never `run_in_background` — and no two builds ever run at the same time (finish one, then start the next; the Windows and Linux gates one after the other). Claude Code kills idle background shells under host memory pressure, which has killed gate runs in milestones 1 and 3.
- worker build tree (a worktree has no build tree). Full form: `MSBUILDDISABLENODEREUSE=1 bash tools/build-and-test.sh C:/Users/John/sb/m8-<step id>` (reuses the primary checkout's `build/_deps` sources, no network; compiles SDL3 from source — minutes — then all tests). Targeted form, cheaper, run from the worktree root:
  ```sh
  B=C:/Users/John/sb/m8-<step id>
  D=C:/Users/John/Projects/Sdlx/build/_deps
  cmake --preset ci -B "$B" -DFETCHCONTENT_SOURCE_DIR_SDL3=$D/sdl3-src -DFETCHCONTENT_SOURCE_DIR_SDL3_IMAGE=$D/sdl3_image-src -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=$D/googletest-src
  MSBUILDDISABLENODEREUSE=1 cmake --build "$B" --config Release --parallel 8 --target <Sdlx_WindowTest | Sdlx_EventTest | Sdlx_LifetimeTest>
  MSBUILDDISABLENODEREUSE=1 cmake --build "$B" --config Release --parallel 8 --target Sdlx_verify_interface_header_sets
  ctest --test-dir "$B" -C Release -R '<^Window | ^Event | ^Lifetime>' --output-on-failure --no-tests=error
  "$B/test/Release/Sdlx_<Name>Test.exe" --gtest_brief=1
  ```
  `cmake --preset` must run with the worktree root as current directory. An existing tree is reused by re-running only the build/test lines. Finish with the full form (all tests) before reporting `pass`: `Window.h` is included by `Renderer.h`, `GLContext.h`, `GPUDevice.h`, `GPUCommandBuffer.h` (and by `Event.h` after phase 2), so nearly every test executable recompiles against it, and the video hold changes how other executables' fixtures initialize and quit video.
- one test: `ctest --test-dir <tree> -C Release -R '^Suite\.Name$'`, or `<tree>/test/Release/Sdlx_<Name>Test.exe --gtest_filter=Suite.Name`.
- whole executable as ONE process (its tests share one process; this must also pass): `<tree>/test/Release/Sdlx_<Name>Test.exe --gtest_brief=1`.
- clang-format (Microsoft style, 120 columns, `.clang-format`) is not on PATH; optional, C++ files only: `"/c/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/x64/bin/clang-format.exe" -i <file>`. Never run it (or any formatter) on Markdown or CMake files.
- Doxygen 1.18.0 is on PATH; not a gate, but every new or changed declaration in a public header must be documented (zero warnings is a project rule CI checks at project end).

### Host environment
- Windows 11, Git Bash; 16 cores, 15.7 GB RAM (often ~5 GB free); WSL2 `Ubuntu` 22.04 with ~7 GB. `core.autocrlf=true` (working-tree text files are CRLF; git normalizes on commit); `.gitattributes` forces LF only for `*.sh`.
- memory hazard: two compile-heavy processes at once (two builds, a build and a gate, the Windows and WSL gates overlapping) exhausted memory in milestones 1 and 3, and Claude Code killed the run including background shells. At most one compile-heavy process on the machine at a time; `MSBUILDDISABLENODEREUSE=1` for every Windows build.
- worker worktrees: `C:/Users/John/Projects/worktrees/implementation-m8-<step id>`; worker build trees: `C:/Users/John/sb/m8-<step id>` (short path outside the worktree; a long path breaks the SDL3_image clone). Never write under the primary checkout's `build/` from a worker.

### Conventions (from CLAUDE.md and the project plan, restated: workers do not see them)
- file convention: class `X` lives in `include/Sdlx/X.h`, `src/X.cpp`, `test/XTest.cpp`.
- every public header compiles on its own (`Sdlx_verify_interface_header_sets`): it includes everything it uses. `Window.h` adds `#include "Lifetime.h"`, `#include "Subsystem.h"` only if it uses `Subsystem` (it should use `detail::SubsystemHold` from `Lifetime.h` instead), `<memory>` (keeps `"Properties.h"`, `"Surface.h"`, `<SDL3/SDL.h>`, `<cstddef>`, `<vector>`). `Event.h` adds `#include "Window.h"` (phase 2). No cycle: `Window.h`, `Surface.h`, `Properties.h`, `Lifetime.h` never include `Event.h`.
- warnings: MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic` with warnings as errors on both gates (unused parameters/variables, sign compares, shadowing, missing field initializers, a stray `;` at namespace scope, and an ignored `[[nodiscard]]` result all fail the build — tests keep the result of `Window::borrow`, `createPopup`, `Surface::borrow` etc. in a variable). C++17, no extensions.
- layout: `#pragma once`; Microsoft brace style (braces on their own lines), 4-space indent, access specifiers indented 2 (`  public:`), 120 columns. Keep the look of the existing `Window.h`/`Window.cpp`.
- naming: types PascalCase; functions and member functions camelCase; member variables camelCase with `_` suffix (`window_`, `state_`, `hold_`), never `m_`; file-scope variables `g_` prefix; function- and class-scope statics `s_` prefix; `constexpr` constants, macros and enum values UPPER_SNAKE_CASE; a runtime `const` follows the variable rules.
- Doxygen: every declaration in a public header gets a `//!` comment; every parameter `@param` (style `//! @param<TAB>name<TAB>description`), `@return` where the existing style uses it; private members documented with `//!<` or `//` as the file already does. `@warning` only for rules that cannot be enforced: raw pointers from `get()`/`release()`/the adopting constructor/`borrow`, destruction that bypasses Sdlx (a raw `SDL_DestroyWindow` or `SDL_Quit` skips pre-destroy steps), releasing the last video hold (W10), use from several threads / the main-thread rule.
- errors: no exceptions cross the API. A failed constructor or factory leaves an empty object; functions return SDL's `bool` or a sentinel/default; the reason is in `SDL_GetError()`. Allocation failure (`std::bad_alloc` caught inside) → `SDL_OutOfMemory()` + sentinel.
- standard owner members: `explicit` adopting constructor from the raw handle, `get()`, `release()`, `reset()`, `swap()` (+ friend `swap`), `explicit operator bool`, no implicit conversion to the raw handle; `static X borrow(raw)` with `owns()`. A getter that would return a raw handle to a wrapped object returns a wrapper. No wrapper stores a raw pointer to another wrapped object.
- kernel rule 8: every member function reaches SDL through `get()`. SDL calls that crash on `nullptr` get a guard (the existing `getICCProfile` and `createPopup` guards stay, now testing `get()`).
- SDL3 only; never SDL 1.2/2 names.
- tests: headless, no shown window (always `SDL_WINDOW_HIDDEN`), no hardware; `GTEST_SKIP` when a capability is missing. Video in tests uses the `dummy` driver: `SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy")` before any video init (hints are reset by `SDL_Quit`, so set it again after a quit). Lifetime tests live in fixture suites named `<Class>Lifetime...` whose `TearDown` calls `SDL_Quit()`, so each executable also passes as one process. `TEST` and `TEST_F` cannot share a suite name. No existing test is weakened or deleted; a test whose subject's API changed is rewritten to the new API (same assertions, new types).
- C++ trap: `Window w(Window());` is a function declaration (most vexing parse); use braces or a named variable.

### Kernel API used (`include/Sdlx/Lifetime.h`, namespace `Sdlx::detail`; read the file for exact code; it is NOT changed)
- `std::uint64_t currentSession() noexcept`; `bool isCurrentSession(std::uint64_t) noexcept` — the SDL session number changes exactly when `SDL_Quit` destroys the global properties.
- `inline constexpr char STATE_PROPERTY[] = "Sdlx.lifetime.state";` — the property, on an object's properties, that holds its state block.
- `std::shared_ptr<ObjectState> getObjectState(SDL_PropertiesID props) noexcept` — the one state block of an SDL object, created on first use (under `SDL_LockProperties`) and installed under `STATE_PROPERTY`; `nullptr` on failure (a 0 or stale ID fails).
- `class ObjectState`: `bool alive() const noexcept` (false once the object's properties are destroyed by any path, or once the session changed); `std::uint64_t addPreDestroyStep(std::function<void()> step) noexcept` (nonzero ID; 0 if empty/failure); `bool removePreDestroyStep(std::uint64_t id) noexcept`; `void runPreDestroySteps() noexcept` (removes every step; if alive, runs each once, newest first, outside the lock; if not alive, discards them unrun). A step added while the block had none registers the block in a pending registry.
- `void runPendingPreDestroySteps() noexcept` — runs the steps of every registered block; `Sdlx::Library`'s destructor calls it before `SDL_Quit`.
- `class SubsystemHold` — `SubsystemHold() noexcept` (empty, no SDL call); `explicit SubsystemHold(SDL_InitFlags flags) noexcept` (one shared `SDL_InitSubSystem` per flag per session; empty on failure with the reason kept in `SDL_GetError`); copy/move (move leaves the source empty), `flags()`, `explicit operator bool` (false if empty or stale), `reset()`, `swap()`. The last hold on a flag going calls `SDL_QuitSubSystem(flag)`, skipped if the session changed (a stale hold quits nothing).
- `include/Sdlx/Memory.h`: `template <typename T, typename Count> std::vector<T> takeArray(T *items, Count const &count) noexcept` — copies an SDL-allocated array into a `std::vector` and frees it with `SDL_free`; empty on `nullptr`, non-positive count, or `std::bad_alloc` (calls `SDL_OutOfMemory`). Usage: `int count = 0; auto windows = detail::takeArray(SDL_GetWindows(&count), count);`.
- `include/Sdlx/Surface.h` (Milestone 7): `[[nodiscard]] static Surface borrow(SDL_Surface *surface) noexcept` — observes a surface without touching its reference count; reads as empty (`get()` is `nullptr`) once SDL frees the surface (any path, incl. `SDL_Quit`); `borrow(nullptr)` is empty with no SDL call; copies of a borrowed `Surface` are borrowed; `owns()` is false for a borrowed handle. Never use `Surface::share`, the adopting constructor or `addAlternateImage` with a window surface (fact W8).
- `include/Sdlx/Subsystem.h` (`Sdlx::Subsystem`, a copyable public wrapper over `SubsystemHold`: `explicit Subsystem(SDL_InitFlags)`, `reset()`, `explicit operator bool`) and `include/Sdlx/Library.h` (`explicit Library(SDL_InitFlags flags = 0) noexcept`, `explicit operator bool`; destructor: `runPendingPreDestroySteps()` then `SDL_Quit()`) are for tests.
- `include/Sdlx/Properties.h`: `static Properties create() noexcept`, `bool setPointer(char const *, void *) noexcept`, `setNumber`, `setBoolean`, `setString`, `get()`.

### SDL facts (SDL `release-3.4.20`, sources under `C:/Users/John/Projects/Sdlx/build/_deps/sdl3-src/`; line numbers are of that pinned source, read at seeding — re-verify there, do not trust them)
- W1 `SDL_DestroyWindow` (`src/video/SDL_video.c` 4518-4625): `CHECK_WINDOW_MAGIC`; `is_destroying = true`; destroys every child first (`while (window->first_child) SDL_DestroyWindow(window->first_child);`, recursively, so the deepest descendants go first); sends `SDL_EVENT_WINDOW_DESTROYED`; `SDL_DestroyWindowSurface` (frees the window surface, W7); half-destroys the window's renderer; hides; `SDL_DestroyProperties(window->props)` (this fires the property cleanups, i.e. kills the window's kernel state block); then the driver's `DestroyWindow`; invalidates the object; unlinks; `SDL_free(window)`. A property cleanup therefore runs after children, surface and renderer are gone — too late to undo anything that reads the window's properties (a GPU backend finds its swapchain data there) — which is why pre-destroy steps exist and run BEFORE `SDL_DestroyWindow`.
- W2 `CHECK_WINDOW_MAGIC` (`src/video/SDL_video.c` 164-172): no video → `SDL_UninitializedVideo()` error; else `SDL_ObjectValid(window, SDL_OBJECT_TYPE_WINDOW)` — a lookup in SDL's object table (`src/SDL_utils_c.h` 79-90; on by default, `src/SDL_utils.c` 149), else error `Invalid window`. So SDL rejects a freed window pointer unless a NEW window was allocated at the same address — then a stale `SDL_DestroyWindow` destroys an unrelated window. That is the hazard observation removes. Every window function given `nullptr` fails this way without crashing, except `SDL_GetWindowICCProfile` (crashes on `nullptr`).
- W3 `SDL_CreateWindowWithProperties` (2390-; `SDL_CreateWindow` 2616-2629 and `SDL_CreatePopupWindow` 2631-2651 both call it): if video is not initialized it calls `SDL_Init(SDL_INIT_VIDEO)` itself (2406-2416) — a count nothing ever balances, so video then stays up until `SDL_Quit`. A `Window` therefore takes its video hold BEFORE it creates the window, so SDL finds video initialized. Validation: `SDL_WINDOW_MODAL` without a valid parent fails with `Modal windows must specify a parent window` (2418-2421, error at 2419; driver-independent, after the video init); tooltip/popup flags need driver popup support (the `dummy` driver has none: `SDL_Unsupported`). A parent passed in `SDL_PROP_WINDOW_CREATE_PARENT_POINTER` is linked with `SDL_UpdateWindowHierarchy` (245-270) for any window type; every window, child or not, is in the global list (`window->next = _this->windows`).
- W4 `SDL_GetWindowParent` (2908-2913) returns `window->parent` (NULL for a top-level window); `SDL_GetWindowProperties` (2915-2923) creates the window's properties on first use and returns the same ID afterwards; 0 on an invalid window. `SDL_GetWindows(int *count)` (2243-) returns an `SDL_malloc`ed NULL-terminated array of every window (children included; caller frees), NULL + 0 without video. `SDL_GetWindowFromID` returns NULL (error `Invalid window ID`) for a destroyed window.
- W5 `SDL_GetWindowFromEvent(const SDL_Event *)` (`src/events/SDL_categories.c` 192-): by event category reads the event's `windowID` (`window.windowID` for window events, `key.windowID` for key events, `user.windowID`, `motion.windowID`, ...) and returns `SDL_GetWindowFromID(windowID)`; NULL for events without a window (e.g. `SDL_EVENT_QUIT`) and for a destroyed window. It never initializes video.
- W6 Video quit: `SDL_VideoQuit` (4672-) destroys every window (`while (_this->windows) SDL_DestroyWindow(_this->windows);`) — it runs only when SDL's video count reaches zero or at `SDL_Quit`. `SDL_Quit` also destroys every remaining properties object at the end. Both kill a window's state block (existing kernel tests `LifetimeObjectStateVideo.WindowBlockDiesOnDestroyWindow`, `VideoQuitKillsWindowBlock`).
- W7 Window surface: `SDL_GetWindowSurface` (3710-3728) creates the framebuffer surface when `surface_valid` is false, first destroying the old one (clears `SDL_INTERNAL_SURFACE_DONTFREE`, `SDL_DestroySurface` → count 1 → 0 → the old surface's properties are destroyed); it sets the do-not-free flag on the new surface. A resize invalidates the surface without freeing it: `SDL_SetWindowSize` (3184-3230) → driver; the `dummy` driver's `DUMMY_SetWindowSize` (`src/video/dummy/SDL_nullvideo.c` 69-72) sends `SDL_EVENT_WINDOW_RESIZED` synchronously → `SDL_OnWindowResized` (4300) → `SDL_CheckWindowPixelSizeChanged` (4314) → `SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED` → `SDL_OnWindowPixelSizeChanged` (4324-4327) sets `surface_valid = false`. So the old surface stays allocated (and a borrowed `Surface` of it stays alive) until the NEXT `SDL_GetWindowSurface`, which replaces it. `SDL_DestroyWindowSurface` (3777-3794; also called by `SDL_DestroyWindow`) frees it. The `dummy` driver implements framebuffers (`src/video/dummy/SDL_nullframebuffer.c`), so all of this works headless.
- W8 Never share a window surface: `SDL_DestroySurface` returns BEFORE decrementing while the do-not-free flag is set, so a reference added to a window surface (`Surface::share`, the adopting `Surface` constructor, `addAlternateImage`) is never dropped — the surface leaks and its driver-owned pixels dangle. `Surface::borrow` never touches the count; that is the only form `getSurface` may return. (Milestone 7, tripwires `LifetimeSdlBehaviorSurfaceWindow`.)
- W9 `dummy` driver (settled by Milestone 2, test `LifetimeSdlBehaviorWindow.DummyDriverParentAtCreation`): accepts a parent at creation (`SDL_PROP_WINDOW_CREATE_PARENT_POINTER`; the child is linked and destroyed with its parent, the child's properties cleanup firing before the parent's); `SDL_SetWindowParent` FAILS on it; no popups, icons or system cursors. Grandchildren (a child whose parent is itself a child) go through the same generic code (W3) and are expected to work; a tripwire asserts it.

### Design (design reference §3 item 1.3 rows `Window`, `Event`; §4 rows "Window → child windows" (Observe), "Window → window surface" (borrowed `Surface`, observed, never shared), "GPU device → claimed window" (pre-destroy step on the window, implemented by Milestone 12); project plan Techniques)
- handle forms: `Window` is an "Owner" (move-only; creating constructors, adopting constructor, `createPopup`) and a "Borrowed handle" (`Window::borrow`, `getParent`, `Event::getWindow`; move-only like its class; never destroys; `owns()` false).
- lifetime mechanisms: Observe — every non-empty `Window` (owner or borrowed) holds the window's kernel state block (`getObjectState(SDL_GetWindowProperties(window))`); `alive()` also covers the session check, so after `SDL_Quit` every `Window` is empty. Subsystem hold — an owner holds `detail::SubsystemHold(SDL_INIT_VIDEO)`, so video stays up while it lives and only `SDL_Quit` can take it down; a borrowed `Window` holds nothing (it observes; a borrow must never initialize or keep up video). Pre-destroy step — run by the owner before `SDL_DestroyWindow`, for every descendant (deepest first, mirroring SDL's order, W1) and then the window itself; runs only when destruction goes through Sdlx (a raw `SDL_DestroyWindow` or raw `SDL_Quit` skips them; `Library`'s destructor runs pending steps before its `SDL_Quit`).
- registering a step: there is no public `Window` API for it in this milestone. Callers (Milestone 12's `GPUDevice::claimWindow`, and tests) use the kernel directly: `Sdlx::detail::getObjectState(SDL_GetWindowProperties(window.get()))->addPreDestroyStep(step)` — the same block the `Window` holds.
- why the creating constructors take the hold first: W3 (otherwise SDL initializes video itself with a count nobody balances).
- `release()` transfers ownership of the window AND lets go of the hold; if that was the last video hold, video quits and SDL destroys the released window (W6). Documented with `@warning` (keep a `Subsystem` or `Library`); not prevented.

### Required API contract (`include/Sdlx/Window.h`, `src/Window.cpp`, `include/Sdlx/Event.h`, namespace `Sdlx`). Names, signatures and behavior fixed; private helpers and extra private member functions allowed; the three private data members are fixed (the DoD greps `detail::SubsystemHold hold_`). Items marked [P1] belong to phase 1, [P2] to phase 2.
```cpp
class Window
{
  public:
    Window(char const *title, int width, int height, SDL_WindowFlags flags = 0);    // [P1] W4; defined in Window.cpp; may be noexcept
    explicit Window(Properties const &props);                                        // [P1] W4; defined in Window.cpp; may be noexcept
    explicit Window(SDL_Window *window = nullptr) noexcept;                          // [P1] W5
    [[nodiscard]] static Window borrow(SDL_Window *window) noexcept;                // [P1] W6
    ~Window();                                                                       // [P1] W7
    Window(Window const &) = delete;
    Window &operator=(Window const &) = delete;
    Window(Window &&other) noexcept;                                                 // [P1] W8
    Window &operator=(Window &&other) noexcept;                                      // [P1] W9
    SDL_Window *get() const noexcept;                                                // [P1] W1 (inline)
    bool owns() const noexcept;                                                      // [P1] W2 (inline)
    SDL_Window *release() noexcept;                                                  // [P1] W10
    void reset(SDL_Window *window = nullptr) noexcept;                               // [P1] W11
    void swap(Window &other) noexcept;                                               // [P1] W12
    friend void swap(Window &a, Window &b) noexcept { a.swap(b); }
    explicit operator bool() const noexcept { return get() != nullptr; }            // [P1] W3

    [[nodiscard]] Window createPopup(int offsetX, int offsetY, int width, int height, SDL_WindowFlags flags) const; // unchanged signature; W15
    Window getParent() const;          // [P1] W13 (was SDL_Window *getParent() const); ONE line: `    Window getParent() const ...`
    Surface getSurface() const;        // [P1] W14 (was SDL_Surface *getSurface() const); ONE line: `    Surface getSurface() const ...`
    // ... every other existing member keeps its name and signature, with its SDL call made through get() [P1] (W15)

  private:
    // private constructor(s) and helpers are free, e.g. Window(SDL_Window *, std::shared_ptr<detail::ObjectState>, detail::SubsystemHold) noexcept;
    // and a noexcept destroy helper implementing W16.
    SDL_Window *window_ = nullptr;                //!< The window; nullptr if empty.
    std::shared_ptr<detail::ObjectState> state_;  //!< The window's state block; nullptr if empty.
    detail::SubsystemHold hold_;                  //!< Owner only: the video hold; empty for a borrowed handle. ONE line: `    detail::SubsystemHold hold_; ...`
};
```
```cpp
// include/Sdlx/Event.h [P2]: #include "Window.h"; replace getWindow:
Window getWindow() const;   // ONE line: `    Window getWindow() const ...`; returns Window::borrow(SDL_GetWindowFromEvent(&event_)) (inline or in Event.cpp)
```

Behavior. Kinds: empty (`window_ == nullptr`), owner (non-empty with a non-empty `hold_`), borrowed (non-empty with an empty `hold_`). "Alive" = `get() != nullptr`. "Clear" = set `window_` to `nullptr`, reset `state_` and `hold_`.
- W1 `get()`: `state_ != nullptr && state_->alive() ? window_ : nullptr`.
- W2 `owns()`: `get() != nullptr && static_cast<bool>(hold_)` (false for empty, borrowed, and a dead or stale owner).
- W3 `operator bool`: `get() != nullptr`.
- W4 creating constructors: (1) `detail::SubsystemHold hold(SDL_INIT_VIDEO)`; empty → the `Window` is empty, the hold's error stays in `SDL_GetError`, and NO `SDL_CreateWindow...` call is made (so SDL never initializes video itself, W3). (2) `SDL_CreateWindow(title, width, height, flags)` / `SDL_CreateWindowWithProperties(props.get())`; `nullptr` → the `Window` is empty and the hold is let go (which may quit video) WITHOUT losing SDL's error message: save the message before letting go of the hold and restore it after (`SDL_SetError("%s", saved)`), as `SubsystemHold`'s own constructor does; no exception may escape (a fixed-size `char` buffer with `SDL_strlcpy`, or a `std::string` inside `try`/`catch`). (3) otherwise adopt exactly as W5 steps 2-3, reusing `hold` (do not take a second hold). `SDL_WasInit(SDL_INIT_VIDEO)` is therefore nonzero while the `Window` owns its window, and returns to its previous value when the last hold goes.
- W5 adopting constructor `Window(SDL_Window *window)`: (1) `window == nullptr` → empty, NO SDL call (existing tests assert the default `Window` initializes nothing). (2) `detail::SubsystemHold hold(SDL_INIT_VIDEO)`; empty → `SDL_DestroyWindow(window)` (ownership was transferred) and empty. (3) `SDL_PropertiesID props = SDL_GetWindowProperties(window)`; `auto state = props != 0 ? detail::getObjectState(props) : nullptr`; `nullptr` → `SDL_DestroyWindow(window)` BEFORE the local hold goes, and empty (kernel rule 2). Else owner `{window, state, hold}`.
- W6 `borrow(window)`: `nullptr` → empty, NO SDL call. `props = SDL_GetWindowProperties(window)`; 0 → empty. `state = detail::getObjectState(props)`; `nullptr` → empty. Else borrowed `{window, state}` with an EMPTY `hold_` — a borrow never calls `SDL_InitSubSystem` and never keeps video up. A borrowed handle never destroys the window.
- W7 destructor: W16.
- W8 move constructor: takes all three members (`std::move`), source left empty; no SDL call.
- W9 move assignment: `if (this != &other) { Window moved(std::move(other)); swap(moved); }` — the old window is destroyed (W16) by `moved`'s destructor; self-move changes nothing.
- W10 `release()`: `SDL_Window *result = get();` then clear (the hold goes; the pre-destroy steps stay attached to the window's state block and are NOT run); return `result`. Owner: the caller now owns the window. Borrowed: the pointer carries no ownership. Dead/stale/empty: `nullptr`. Doc `@warning`: the caller must destroy the window, a raw `SDL_DestroyWindow` skips pre-destroy steps, and if this `Window` held the last video hold (no `Library`, `Subsystem` or other owning `Window`), video quits and SDL destroys the released window — keep a `Subsystem` or `Library`.
- W11 `reset(window)`: if `owns() && window == window_` → nothing changes (existing test `WindowWithVideoTest.ResetToTheSameWindowKeepsIt`). Otherwise `Window adopted(window); swap(adopted);` — the new window is adopted (W5, taking its hold) BEFORE the old one is destroyed (W16) by `adopted`'s destructor, so video stays up across a reset from one window to another.
- W12 `swap`: swaps all three members.
- W13 `getParent()`: `return Window::borrow(SDL_GetWindowParent(get()));` — empty for a top-level window, an empty `Window`, or a dead one (no video init: `SDL_GetWindowParent(nullptr)` only sets an error, W2). Doc: a borrowed `Window`; it never destroys the parent and reads as empty once SDL destroys the parent.
- W14 `getSurface()`: `return Surface::borrow(SDL_GetWindowSurface(get()));` Doc (replaces the old `@warning`): returns the window surface as a borrowed `Surface` (never a share: W8), creating the surface if necessary, or an empty `Surface` on failure; it reads as empty once SDL replaces the surface (at the next `getSurface` after the window's size changes) or frees it (`destroySurface`, the window's destruction, `SDL_Quit`); call `getSurface` again after a resize. Don't use it with an `SDL_Renderer` for the same window (keep the group note).
- W15 rule 8: every wrapper passes `get()` where it passed `window_` (`getProperties` included; `setParent(Window const &parent)` passes `parent.get()` as before). `createPopup`: `if (get() == nullptr) { SDL_InvalidParamError("parent"); return Window(); }` then `return Window(SDL_CreatePopupWindow(get(), ...));`. `getICCProfile`: the guard tests `get() == nullptr`. After the change `grep -E 'SDL_[A-Za-z]+\(window_' include/Sdlx/Window.h src/Window.cpp | wc -l` prints `0` (66 at the start): use a local `SDL_Window *window = get();` where the pointer is needed twice.
- W16 destroy (destructor, and the old window in move assignment and `reset`): only for an owner whose window is alive (`owns()`); otherwise make NO SDL call (an empty, borrowed, dead or stale `Window` just clears — existing test `WindowTest.DestroyingNothingKeepsTheError` and new tests assert `SDL_GetError()` is unchanged). For a live owner, in this order, all `noexcept` (catch `std::bad_alloc` around any allocation and skip the descendant pass on failure):
  1. descendants' steps: `int count = 0; std::vector<SDL_Window *> windows = detail::takeArray(SDL_GetWindows(&count), count);` (`#include "Memory.h"` in `Window.cpp`); a window is a descendant if walking `SDL_GetWindowParent` from it reaches `get()`; its depth is the number of steps. Run, deepest first (descendants of equal depth in any order), for each descendant `d` whose properties carry a state block — `SDL_PropertiesID p = SDL_GetWindowProperties(d); if (p != 0 && SDL_HasProperty(p, detail::STATE_PROPERTY))` — `if (auto s = detail::getObjectState(p)) s->runPreDestroySteps();` (the `SDL_HasProperty` test avoids installing a block on a window that has none; a descendant without a block has no steps). Comment that SDL destroys children first (W1), so their steps run first.
  2. own steps: `state_->runPreDestroySteps()`.
  3. `if (SDL_Window *window = get()) SDL_DestroyWindow(window);` (re-checked: a step may have destroyed the window) — while `hold_` is still held.
  4. clear (the hold goes last; it may quit video).
  Each step runs exactly once (`runPreDestroySteps` removes them); a descendant's own `Window` (owner or borrowed) reads as empty afterwards and its destructor makes no SDL call.
- W17 class documentation (header comment of `class Window`) states: the three kinds (empty, owner, borrowed); an owner holds the video subsystem — the creating constructors initialize video if needed (they no longer require it to be initialized; drop that `@note` from both), and video quits with the last hold, so keep a `Subsystem` or `Library` at application scope; every `Window` observes its window and reads as empty (`get()` is `nullptr`, the destructor does nothing) once SDL destroys it by any path — with its parent window (child windows and popups), when video quits, or at `SDL_Quit` — so a child `Window` may outlive its parent's; before an owner destroys its window it runs the pre-destroy steps registered on the window's state block, first those of every descendant window (deepest first), then its own; `borrow` observes a window it never destroys and holds no video. `@warning`s: destruction that bypasses Sdlx (a raw `SDL_DestroyWindow` on `get()`, a raw `SDL_Quit`) skips pre-destroy steps; create, use and destroy `Window`s only on the main thread (keep). Remove every `Destroy or release ...` instruction: the class `@warning` about children, `createPopup`'s `@warning` (now: the popup reads as empty once SDL destroys it with this window) and `setParent`'s `@warning` (now: SDL destroys this window with the parent, after which this `Window` reads as empty). `@warning` on the adopting constructor and `borrow`: the window must be a live window (not one destroyed or created before an `SDL_Quit`); on the adopting constructor also: ownership is transferred, do not call `SDL_DestroyWindow`. Keep `getProperties`' borrowed-handle note.
- W18 `Event::getWindow()` [P2]: `Window::borrow(SDL_GetWindowFromEvent(&event_))`. Doc: returns the window the event is about as a borrowed `Window` (it never destroys the window), or an empty `Window` if there is none or it was destroyed; it never initializes video. `Event` stays trivially copyable (it gains no member) and keeps all other members.

### Required tests (minimum; more welcome). Suite names are fixed (the DoD selects by prefix and checks each exists). Every new fixture's `TearDown` calls `SDL_Quit()`; every test leaves SDL fully quit or never initialized; no test depends on another's order; each executable passes as one process (`--gtest_brief=1`). Register a pre-destroy step in a test with `Sdlx::detail::getObjectState(SDL_GetWindowProperties(raw))->addPreDestroyStep(...)` (assert the block is non-null). Create a child window for a test with `Sdlx::Properties p = Sdlx::Properties::create(); p.setPointer(SDL_PROP_WINDOW_CREATE_PARENT_POINTER, parent.get()); p.setBoolean(SDL_PROP_WINDOW_CREATE_HIDDEN_BOOLEAN, true); p.setNumber(SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, 16); p.setNumber(SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, 16); Window child(p);` (or the raw `SDL_CreateWindowWithProperties` for a child no `Window` owns).

[P1] `test/LifetimeTest.cpp`, SDL behavior tripwires (raw SDL calls plus `kernel::getObjectState` only; no `Window`), appended at the END of the file:
- `TEST_F(LifetimeSdlBehaviorWindow, ...)` (existing fixture; video initialized), at least 4 new tests:
  - window surface replaced at the next get after a resize (W7): `s1 = SDL_GetWindowSurface(w)` (`GTEST_SKIP` if `nullptr`); `b1 = getObjectState(SDL_GetSurfaceProperties(s1))`; `SDL_SetWindowSize(w, <new size>)` true → `b1->alive()` still true; `s2 = SDL_GetWindowSurface(w)` non-null → `b1->alive()` false and `s2->w` equals the new pixel width (`SDL_GetWindowSizeInPixels`).
  - `SDL_DestroyWindowSurface(w)` kills the surface's state block (W7).
  - grandchildren (W3, W9): parent `P`, child `C` (parent `P`), grandchild `G` (parent `C`) via `SDL_PROP_WINDOW_CREATE_PARENT_POINTER`; `SDL_GetWindowParent(G) == C`, `SDL_GetWindowParent(C) == P`, `SDL_GetWindowParent(P) == nullptr`; `SDL_GetWindows` lists all three; with `observe` records on the three windows' properties, `SDL_DestroyWindow(P)` gives order `{G, C, P}` and none of the three IDs is found afterwards.
  - `SDL_GetWindowFromEvent` (W5): for `SDL_Event e{}` with `e.type = SDL_EVENT_WINDOW_SHOWN; e.window.windowID = SDL_GetWindowID(w)` → `w`; the same with `SDL_EVENT_KEY_DOWN` and `e.key.windowID` → `w`; `SDL_EVENT_QUIT` → `nullptr`; after `SDL_DestroyWindow(w)` the window event → `nullptr`.
- new fixture `LifetimeSdlBehaviorWindowInit` (`SetUp`: hint `dummy`, `ASSERT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u)`; `TearDown`: `SDL_Quit()`), at least 1 test: `SDL_CreateWindow` with video uninitialized returns a window (`GTEST_SKIP` if `nullptr`) and `SDL_WasInit(SDL_INIT_VIDEO) != 0`; after `SDL_DestroyWindow` video is STILL initialized (the unbalanced init of W3).

[P1] `test/WindowTest.cpp`:
- rewrite (same intent, new types): `WindowTest.AccessorsFailWithoutAWindow` — `EXPECT_FALSE(w.getParent());` and `EXPECT_FALSE(w.getSurface());` (the final `SDL_WasInit(SDL_INIT_VIDEO) == 0` assertion stays and must pass); `WindowWithVideoTest.Surface` — `Sdlx::Surface surface = w.getSurface(); ASSERT_TRUE(surface); EXPECT_FALSE(surface.owns());` then the same checks through the wrapper or `surface.get()` (size 64x48, fill red, `updateSurface`, `updateSurfaceRects`, `destroySurface`, `hasSurface` false) plus `EXPECT_FALSE(surface)` after `destroySurface`. Every other existing test and `static_assert` stays unchanged and passes. Add `static_assert(noexcept(Window::borrow(nullptr)));`.
- fixture suite `WindowLifetime` (`SetUp`: hint `dummy`, `video_ = Sdlx::Subsystem(SDL_INIT_VIDEO)`, `GTEST_SKIP` with `SDL_GetError()` if `!video_`; `TearDown`: `video_.reset(); SDL_Quit();`), at least 10 tests covering:
  - child cascade: owner `P`, owner child `C` (and a grandchild `G` of `C`) → `C.getParent().get() == P.get()`; `P.reset()` → `C` and `G` read as empty (`get() == nullptr`, `!C`, `!C.owns()`, `C.getID() == 0`); `SDL_SetError("unchanged"); C.reset();` and `G`'s destruction leave `SDL_GetError()` equal to `"unchanged"` (no SDL call).
  - functions of a dead owner fail like an empty `Window`: `setTitle` false, `getParent()` empty, `getSurface()` empty, `getICCProfile()` empty, `createPopup(...)` empty.
  - `borrow`: `Window b = Window::borrow(raw)` of an owner's window → `b.get() == raw`, `b` true, `!b.owns()`, `w.owns()`; `b` going leaves the window alive (`SDL_GetWindowFromID(id) == raw`); a moved borrowed handle stays borrowed; swapping an owner and a borrowed handle swaps `owns()`; `b.release()` returns `raw`, leaves `b` empty and the window alive; `Window::borrow(nullptr)` is empty.
  - a borrowed handle empties when its owner destroys the window, and its destructor then makes no SDL call (`SDL_GetError()` unchanged); a borrowed handle empties after `SDL_Quit()`.
  - `getParent`: empty for a top-level window; for a child it is borrowed (`!owns()`), equals the parent, and empties when the parent is destroyed.
  - owner after `SDL_Quit()`: empty, `!owns()`, and `reset()`/destruction do not crash.
  - pre-destroy steps on the window itself run exactly once, before the window is destroyed — inside the step `SDL_GetWindowFromID(id) != nullptr` and `Window::borrow(raw)` is non-empty — for each path: destructor, `reset()`, `reset(other)`, move assignment.
  - descendants first: steps on `P`, `C` (child of `P`), `G` (child of `C`) and `D` (second child of `P`, a raw window no `Window` owns), each appending its name to a `std::vector<std::string>`; `P.reset()` → every step ran exactly once, `G` before `C`, `C` and `D` before `P`, `P` last; the owners of `C` and `G` read as empty and their destruction runs nothing again.
  - destroying a child directly (`C.reset()`) runs `G`'s then `C`'s steps and not `P`'s.
  - `release()` keeps the steps unrun; a raw `SDL_DestroyWindow` of the released pointer does not run them (documented residual).
  - `getSurface`: `Sdlx::Surface s = w.getSurface();` → `s` true, `!s.owns()`, `s.get() == SDL_GetWindowSurface(w.get())`, and `s.get()->refcount` is unchanged by `s`, by a copy of `s`, and after both go.
  - surface replaced after a resize: `s = w.getSurface()`; `w.setSize(<new>)` true; `s` still true; `Sdlx::Surface t = w.getSurface();` → `!s`, `t` true, `t->w` equals the new pixel width.
  - surface freed: `destroySurface()` empties it; destroying the window empties it; a child window's surface empties when its parent is destroyed; a surface handle empties after `SDL_Quit()`.
- fixture suite `WindowLifetimeHold` (`SetUp`: hint `dummy`, `ASSERT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u)`; `TearDown`: `SDL_Quit()`), at least 7 tests covering:
  - the creating constructor initializes video: `Window a("a", 16, 16, SDL_WINDOW_HIDDEN)` (`GTEST_SKIP` if empty) → `SDL_WasInit(SDL_INIT_VIDEO) != 0`; a second `Window b`; `a.reset()` → still initialized; `b.reset()` → `SDL_WasInit(SDL_INIT_VIDEO) == 0`.
  - the `Properties` constructor holds video the same way.
  - the adopting constructor holds video: `Sdlx::Subsystem video(SDL_INIT_VIDEO); Window w(SDL_CreateWindow(...)); video.reset();` → `w` true and video initialized; `w.reset()` → 0.
  - a raw `SDL_InitSubSystem` / `SDL_QuitSubSystem` pair around a `Window`'s creation does not destroy it: after the raw quit, `w` true and video initialized; `w.reset()` → 0.
  - `borrow` takes no hold: `Sdlx::Subsystem video(SDL_INIT_VIDEO); SDL_Window *raw = SDL_CreateWindow(...); Window b = Window::borrow(raw); video.reset();` → `SDL_WasInit(SDL_INIT_VIDEO) == 0` and `!b` (video quit destroyed the window, W6).
  - a failed hold makes no window and no SDL video init: `SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "nonexistent")`; `Window w("w", 16, 16, SDL_WINDOW_HIDDEN)` → `!w`, `SDL_GetError()` non-empty, `SDL_WasInit(SDL_INIT_VIDEO) == 0`.
  - a failed creation lets go of the hold and keeps the error: `Window w("w", 16, 16, SDL_WINDOW_HIDDEN | SDL_WINDOW_MODAL)` → `!w`, `std::string(SDL_GetError())` contains `Modal`, `SDL_WasInit(SDL_INIT_VIDEO) == 0`.
  - a stale hold quits nothing: `Window w(...)`; `SDL_Quit();` → `!w`; set the hint again, raw `SDL_InitSubSystem(SDL_INIT_VIDEO)`; `w.reset()` → `SDL_WasInit(SDL_INIT_VIDEO) != 0`.
  - `Library` end: `Window w; { Sdlx::Library lib(SDL_INIT_VIDEO); /* GTEST_SKIP if !lib */ w = Window(...); /* add a step */ }` → the step ran exactly once (while the window was alive) and `w` is empty afterwards.

[P2] `test/EventTest.cpp`:
- rewrite `EventTest.NoWindow`: `EXPECT_FALSE(e.getWindow());` and `EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);`.
- fixture suite `EventWindow` (`SetUp`: hint `dummy`, `video_ = Sdlx::Subsystem(SDL_INIT_VIDEO)` or `GTEST_SKIP`; `TearDown`: `video_.reset(); SDL_Quit();`), at least 3 tests: a window event (`Event e(SDL_EVENT_WINDOW_SHOWN); e->window.windowID = w.getID();`) gives a borrowed `Window` (`get() == w.get()`, `!owns()`) that empties when `w` is reset, after which `e.getWindow()` is empty; a key event (`SDL_EVENT_KEY_DOWN`, `e->key.windowID`) gives its window; a window event with `windowID` 0 gives an empty `Window`.
- keep the existing `static_assert`s of `EventTest.cpp` (trivially copyable etc.) passing.

### Required documentation [P2] (verbatim; apply exactly, change nothing else in these files)
Each block is fenced with four backticks; fence lines are not part of the text; single backticks inside are literal Markdown code-span backticks; every space inside a block is significant. Locate edits by their quoted anchor text, not by line number. Never run a formatter on these files. The files have CRLF line endings in the working tree (git normalizes them); keep each file's existing line endings.

DOC-R1 — `README.md` § Status: insert block R1 directly after the line `  the surface), and a constructor that copies caller pixels. Every `Surface` reads as empty after `SDL_Quit`.` and before the line starting `- Image loading, with optional color keying`.
````text
- Windows (`Window`) that hold the video subsystem and read as empty once SDL destroys their window, with its
  parent or at `SDL_Quit`, with `Window::borrow` for a window that something else owns. `getParent`, `getSurface`
  and `Event::getWindow` return borrowed handles.
````

DOC-C1 — `CLAUDE.md` § Things that aren't obvious: insert block C1 as ONE new line directly AFTER the line starting `- **`Window` guards some SDL calls itself:**` and BEFORE the line starting `- **`Surface` owns, shares or borrows:**`. Every `CLAUDE.md` bullet is one unwrapped line; the file goes from 60 to 61 lines (`tr -d '\r' < CLAUDE.md | wc -l`).
````text
- **`Window` observes its window and holds video:** an owning `Window` keeps a `SubsystemHold` on video and its window's `ObjectState`, so it reads as empty once SDL destroys the window by any path (with its parent, when video quits, or at `SDL_Quit`) and then makes no destroy call: SDL validates window pointers, but a new window can reuse a freed one's address. The creating constructors take the hold before they create the window, because `SDL_CreateWindow` otherwise calls `SDL_Init` itself, which nothing balances. Before `SDL_DestroyWindow`, a `Window` runs the pre-destroy steps of each descendant window, deepest first (found with `SDL_GetWindows` and `SDL_GetWindowParent`, since SDL destroys children first), and then its own: a properties cleanup is too late to undo anything that reads the window's properties. `Window::borrow`, `getParent` and `Event::getWindow` return handles that observe a window without owning it or holding video. `getSurface` returns a borrowed `Surface`, which empties when SDL replaces the window surface (at the next `SDL_GetWindowSurface` after a resize) or frees it. `release` lets go of the hold, so releasing the `Window` that held video last quits video, which destroys the released window.
````

DOC-D1 — `DEVELOPMENT.md` § Architecture: replace the three lines of the `**Window**` bullet (`- **Window** (`Window.h`): a move-only owner of an `SDL_Window`, with member functions that wrap SDL's window`, `  functions. An `SDL_Window` has no reference count, so a `Window` can't be copied. SDL destroys a window's child` and `  windows along with it, so destroy or release a `Window` that owns a child before the one that owns its parent.`) with block D1.
````text
- **Window** (`Window.h`): a move-only owner of an `SDL_Window`, with member functions that wrap SDL's window
  functions. An `SDL_Window` has no reference count, so a `Window` can't be copied. A `Window` holds video and
  observes its window, so it reads as empty once SDL destroys the window (with its parent, or at `SDL_Quit`), and it
  runs the pre-destroy steps of the window and its descendants before it destroys the window. `Window::borrow` makes
  a handle that observes a window without owning it.
````

## Constraints
- files this milestone may change (outside `implementation-artifacts/`): phase 1 — `include/Sdlx/Window.h`, `src/Window.cpp`, `test/WindowTest.cpp`, `test/LifetimeTest.cpp` (only new tests and the new fixture appended at the end; existing tests untouched); phase 2 — `include/Sdlx/Event.h`, `src/Event.cpp` (only if `getWindow` is defined there), `test/EventTest.cpp`, `README.md`, `CLAUDE.md`, `DEVELOPMENT.md` (only the DOC blocks). Nothing else: not `CMakeLists.txt`, `test/CMakeLists.txt`, `include/Sdlx/Lifetime.h`, `src/Lifetime.cpp`, `Memory.h`, `Surface.h`, `Properties.h`, `Subsystem.h`, `Library.h`, `Renderer.h`, `GLContext.h`, `GPUDevice.h`, `GPUCommandBuffer.h`, `Cursor.h`, `Sdlx.h`, `Sprite.h` or their sources/tests, `docs/`, `tools/`, `CMakePresets.json`, `.github/`, `Doxyfile.in`, `cmake/`.
- API names, signatures and behavior exactly as in § Required API contract; private helpers are allowed. A contract item found wrong or unsatisfiable (SDL behaves differently from a fact above, a required test cannot pass for a reason unrelated to the change) is a brief defect: report it (`status: fail` with the evidence), never work around it. An SDL behavior that contradicts the design reference or a fact above is a finding: stop and report it.
- every existing test keeps working (no test weakened or deleted; tests of changed APIs rewritten to the new types with the same intent) — in every test executable, not only `Sdlx_WindowTest`: the video hold changes how `RendererTest`, `GLContextTest` and the GPU tests' fixtures see video.
- the Windows gate passes at the end of every phase; both gates pass at the end of the milestone. Warnings are errors on MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic`; every public header compiles on its own.
- GATE RULE: `bash tools/build-and-test.sh` and `bash tools/check-linux.sh` always run in the FOREGROUND (never `run_in_background`), never concurrently with each other or with any other build. Steps that compile must not run concurrently with each other (chain them with `depends_on`); only steps that build nothing (documentation) may run beside a compiling step.
- `MSBUILDDISABLENODEREUSE=1` for every Windows build.
- `project(Sdlx VERSION 0.1.0 ...)` and `cmake_minimum_required(VERSION 3.24...4.5)` unchanged.
- `DEVELOPMENT.md` never records progress, milestones, plans, or what is implemented or missing; its lines stay within 120 columns (exactly one pre-existing longer line remains; `README.md` likewise keeps its one). `CLAUDE.md` bullets stay single lines.
- never run a formatter or auto-fixer on Markdown or CMake files; clang-format on the C++ files only, optional.
- git: commits only on the working branch through the pipeline; no push; no `sudo`; never edit anything under `build/` or fetched dependency sources.

## Assumptions
- Milestones 1-7 are merged on this branch: the tools work as documented; `Lifetime.h`, `Memory.h`, `Properties.h`, `Subsystem.h`, `Library.h` and `Surface.h` (with `borrow`) are as described; the baseline is green (783 tests pass on Windows and in WSL at the starting commit), so a gate failure is a regression from this milestone's changes.
- The pinned SDL is built with default parameter checks and object validation on (W2), so window functions given `nullptr` or a destroyed window return an error rather than crash (except `SDL_GetWindowICCProfile`).
- The `dummy` video driver is available on both hosts (the existing window fixtures use it in both gates), accepts parents (and grandparents) at creation, implements window framebuffers and resizes synchronously (W7, W9). If a capability is missing headless, the test that needs it skips with the reason.
- The environment variable `SDL_VIDEO_DRIVER` is unset on both hosts.
- gtest runs each test body on the process's main thread.

## Out of scope
- `Renderer::getWindow` returning a `Window` and `Renderer` observation (Milestone 9); `GLContext::getCurrentWindow`, `Cursor` (Milestone 10); `GPUDevice::claimWindow` registering its pre-destroy step (Milestone 12 — this milestone only makes `Window` run steps); `Window::getAll`, `fromID`, `getGrabbed`, `getDisplay` returning `Display` (Milestone 16); `Window::TextInput`, relative mouse mode, `warpMouse` (Milestone 17).
- a public `Window` member for adding pre-destroy steps (callers use the kernel's `ObjectState`); a `std::function` hit-test callback (`setHitTest` keeps its C callback).
- preventing `release()` of the last video hold (documented with `@warning`); running pre-destroy steps when video quits with the last hold or on a raw `SDL_Quit` (only `Library` and Sdlx-owned destruction run them).
- measuring the per-object cost of observation (design reference §6 risk 7).
- new SDL functions beyond those this contract calls, coverage gates, `docs/sdl-exclusions.txt`.
- changing the kernel, the tools, `CMakePresets.json`, CI workflows, `Doxyfile.in`, the version; releases; pushing.
- clang-format, clang-tidy and Doxygen as gates.

## Definition of Done (project)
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
# Window SDL behavior tripwires pass
cmd: ctest --test-dir build -C Release -R '^LifetimeSdlBehaviorWindow' --no-tests=error
expect: exit 0
# Event window tests exist and pass
cmd: ctest --test-dir build -C Release -R '^EventWindow\.' --no-tests=error
expect: exit 0
# Every required suite exists
cmd: for s in WindowLifetime WindowLifetimeHold EventWindow LifetimeSdlBehaviorWindowInit; do ctest --test-dir build -C Release -N -R "^$s\." | grep -q 'Total Tests: [1-9]' || { echo "missing $s"; exit 1; }; done
expect: exit 0
# Window has borrow and returns wrappers
cmd: grep -Eq 'static +Window +borrow\(' include/Sdlx/Window.h && grep -Eq 'Window +getParent\(' include/Sdlx/Window.h && grep -Eq 'Surface +getSurface\(' include/Sdlx/Window.h
expect: exit 0
# Window has owns, holds video, observes its window and runs pre-destroy steps
cmd: grep -Eq 'bool +owns\(\) +const' include/Sdlx/Window.h && grep -q 'detail::SubsystemHold hold_' include/Sdlx/Window.h && grep -q '#include "Lifetime.h"' include/Sdlx/Window.h && grep -q 'getObjectState' src/Window.cpp && grep -q 'runPreDestroySteps' src/Window.cpp && grep -q 'SDL_GetWindows' src/Window.cpp
expect: exit 0
# No Window member passes the stored pointer to SDL
cmd: grep -E 'SDL_[A-Za-z]+\(window_' include/Sdlx/Window.h src/Window.cpp | wc -l
expect: 0
# No raw window or surface pointer is returned and the reversed warnings are gone
cmd: ! grep -Eq 'SDL_Window \*getParent|SDL_Surface \*getSurface|Destroy or release' include/Sdlx/Window.h
expect: exit 0
# Event returns the wrapper
cmd: grep -Eq 'Window +getWindow\(' include/Sdlx/Event.h && grep -q '#include "Window.h"' include/Sdlx/Event.h && ! grep -q 'SDL_Window \*getWindow' include/Sdlx/Event.h
expect: exit 0
# Documentation updated
cmd: grep -q 'Window::borrow' README.md && grep -q 'Window::borrow' CLAUDE.md && grep -q 'Window::borrow' DEVELOPMENT.md && ! grep -q 'owns a child before the one that owns its parent' DEVELOPMENT.md
expect: exit 0
# CLAUDE.md gained exactly one line
cmd: tr -d '\r' < CLAUDE.md | wc -l
expect: 61
# Documentation lines stay within 120 columns
cmd: for f in DEVELOPMENT.md README.md; do tr -d '\r' < $f | awk 'length > 120'; done | wc -l
expect: 2
# Only the milestone's files changed outside the artifacts
cmd: git diff --name-only 69c420f50b6fe7c8b0572660aa90e152265e897e HEAD -- . ':(exclude)implementation-artifacts' | grep -vxE 'include/Sdlx/Window\.h|src/Window\.cpp|test/WindowTest\.cpp|test/LifetimeTest\.cpp|include/Sdlx/Event\.h|src/Event\.cpp|test/EventTest\.cpp|README\.md|CLAUDE\.md|DEVELOPMENT\.md' | wc -l
expect: 0
# The version is unchanged
cmd: grep -c 'VERSION 0.1.0' CMakeLists.txt
expect: 1
```
