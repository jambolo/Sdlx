# implementation-m14 — Brief

## Goal
Milestone 14 (Retrofit GPURenderState; design reference item 1.4 part 3 of 3) of the Sdlx implementation project: remove the documented rule "clear a GPU render state from its renderer before destroying it" by doing it in the library. Deliverables: (1) `GPURenderState` is constructed from a `Renderer const &`; (2) the renderer tracks which of its states is current, and a state destroyed while current is cleared from its renderer first; (3) a renderer destroys (empties) its render states before Sdlx destroys the renderer. Why: `SDL_DestroyGPURenderState` does not clear the state from its renderer, so the renderer's next drawing reads freed memory; SDL cannot report a renderer's current state; and destroying a state reads its renderer, so a state outliving its renderer cannot be destroyed safely.

## Context

### Repository
- product: Sdlx, a C++17 static library wrapping SDL3 (namespace `Sdlx`). Primary checkout: `C:/Users/John/Projects/Sdlx` (Git Bash `/c/Users/John/Projects/Sdlx`; WSL `/mnt/c/Users/John/Projects/Sdlx`).
- working branch: `milestone/14-retrofit-gpu-render-state`, starting commit `949a50bb14d12c9e37fefa99532fa1c97262a53f`. Integration branch `develop`; remote default `master`. Nothing is pushed. Milestones 1-13 are merged on this branch.
- layout: `include/Sdlx/*.h` public headers (one class per header); `src/*.cpp` (one per header); `test/*.cpp` (each file becomes its own executable `Sdlx_<filename>`; `test/CMakeLists.txt` globs `*.cpp` WITHOUT `CONFIGURE_DEPENDS` and is NOT edited); `test/GPUTestShaders.h` (shared test shaders: DXBC and MSL only — no SPIR-V, no DXIL); `tools/` (`build-and-test.sh`, `check-linux.sh`, `SdlCoverage.cmake`); `docs/`; `implementation-artifacts/` (pipeline artifacts); `CMakeLists.txt`; `CMakePresets.json`; `CLAUDE.md`; `DEVELOPMENT.md`; `README.md`.
- this milestone adds NO file. New tests go into the existing `test/GPURenderStateTest.cpp`. `CMakeLists.txt` and `test/CMakeLists.txt` are NOT changed. New types live in existing headers.
- private include path `include/Sdlx` (library sources and public headers include siblings by bare name: `#include "Renderer.h"`); public include path `include` (tests: `#include <Sdlx/GPURenderState.h>`).
- ctest test names are `Suite.Test` with NO executable prefix (`gtest_discover_tests` without `TEST_PREFIX`), so a test name must be unique across ALL test executables. gtest discovery runs at build time, so new `TEST_F`s in an existing file are picked up by a rebuild.
- at the start (primary `build/`, configured with preset `ci`, read at seeding): `ctest --test-dir build -C Release -N | tail -n 1` = `Total Tests: 1001`; `-R '^GPURenderState'` 15; `-R '^GPURenderStateLifetime'` 0. `grep -cE '^TEST(_F)?\(' test/GPURenderStateTest.cpp` = 15; `test/RendererTest.cpp` = 56.

### Where the render-state tests run (checked at seeding on this host; decides how the new behavior gets real coverage)
- A GPU render state needs a non-null fragment shader, and the only render-state test shader is `RENDERER_RED_DXIL` in `test/GPURenderStateTest.cpp` (DXIL). The DXIL fixtures skip on any device without `SDL_GPU_SHADERFORMAT_DXIL`.
- Windows, headless (the `tools/build-and-test.sh` gate, `dummy` video driver): Direct3D 12 device, offscreen GPU renderer (`Renderer(device_, Window())`) works; `build/test/Release/Sdlx_GPURenderStateTest.exe` ran 15, skipped 0, failed 0 at seeding. So every new lifetime test RUNS headless on Windows and must report 0 skipped there.
- Windows with `SDL_VIDEO_DRIVER=windows`: `Sdlx_GPURenderStateTest.exe` and `Sdlx_TextureTest.exe` pass as one process. `Sdlx_RendererTest.exe` FAILS there at baseline (`RendererLifetimeHold.CreateWithWindowFailsWithoutVideo` assumes the dummy driver) — a pre-existing, driver-dependent failure; not this milestone's concern; never run RendererTest with the windows driver as evidence.
- WSL Ubuntu (the `tools/check-linux.sh` gate, `dummy` driver, console SDL build with only the Vulkan backend): every test that needs a GPU device SKIPS. With `SDL_VIDEO_DRIVER=offscreen` Vulkan works (lavapipe) but Vulkan takes SPIR-V only, so every DXIL fixture test still SKIPS. Linux therefore proves compilation (GCC, warnings as errors), header self-containment and the non-device tests only.
- NEVER set `SDL_VIDEO_DRIVER` to an empty value: that selects the real driver.
- WSL build tree of the primary checkout (refreshed by `bash tools/check-linux.sh`): `/home/john/sdlx-wsl/build/Sdlx-b7bddcd4`; executables `/home/john/sdlx-wsl/build/Sdlx-b7bddcd4/test/Sdlx_<Name>Test`.

### Files and their state at the starting commit (line numbers read at `949a50b`; every edit shifts them — locate by quoted text)
- `include/Sdlx/GPURenderState.h` (114 lines): includes only `<SDL3/SDL.h>`. Class doc (8-35). `@warning`s: (24-26) `Clear the state from its renderer (Renderer::setGPURenderState with a GPURenderState that owns nothing) before destroying it. SDL doesn't clear it, and the renderer's next drawing would use the destroyed state.` — REVERSED, delete; (27-28) `The renderer, the fragment shader, and the samplers, textures and buffers the state binds must outlive the GPURenderState. The state refers to them; it doesn't own them.` — rewrite without "The renderer, " (the shader and bound resources stay a residual rule); (29) `Use a GPURenderState only on the thread that created its renderer.` — keep; (30-35) the shader-linking warning (DXIL on Direct3D 12, TEXCOORD0/TEXCOORD1) — keep. Members: inline creating ctor `GPURenderState(SDL_Renderer *renderer, SDL_GPURenderStateCreateInfo const &info) : state_(SDL_CreateGPURenderState(renderer, &info)) {}` (45-48) — REPLACED; `explicit GPURenderState(SDL_GPURenderState *state = nullptr) noexcept : state_(state) {}` (54) — REMOVED (replaced by a default ctor and a renderer-taking take-over ctor); `~GPURenderState() { SDL_DestroyGPURenderState(state_); }` (57); copy deleted; move ctor `state_(other.release())` (63); move-assign (.cpp); `SDL_GPURenderState *get() const noexcept { return state_; }`; `release()` (76); `void reset(SDL_GPURenderState *state = nullptr) noexcept;` (82) — REPLACED by `reset()` + `reset(Renderer const &, SDL_GPURenderState *)`; `swap`, friend `swap`, `explicit operator bool() const noexcept { return state_ != nullptr; }`; `bool setFragmentUniforms(Uint32 slot, void const *data, Uint32 length) { return SDL_SetGPURenderStateFragmentUniforms(state_, slot, data, length); }` (105-108) — passes the stored raw member (kernel rule 8 violation; with a dead renderer it would read freed memory) — must use `get()`. Private `SDL_GPURenderState *state_ = nullptr;` (111).
- `src/GPURenderState.cpp` (38 lines): includes `"GPURenderState.h"`, `<utility>`. Move-assign `reset(other.release())`; `release()`; `reset(state)` acts only if `state != state_`, then `SDL_DestroyGPURenderState(old)`; `swap`.
- `include/Sdlx/Renderer.h` (792 lines): includes `"Event.h"`, `"GPUDevice.h"`, `"GPURenderState.h"`, `"Lifetime.h"`, `"Properties.h"`, `"Surface.h"`, `"Texture.h"`, `"Window.h"`, `<SDL3/SDL.h>`, `<memory>`. Class doc (19-45). `SDL_Renderer *get() const noexcept { return state_ != nullptr && state_->alive() ? renderer_ : nullptr; }` (116-119); `bool owns() const noexcept { return owner_ && get() != nullptr; }`; `release()` (134); `reset(SDL_Renderer * = nullptr)`; `static Renderer borrow(SDL_Renderer *)` (99). Group "Custom shaders" (206-237): `GPUDevice getGPUDevice() const;`; inline `[[nodiscard]] GPURenderState createGPURenderState(SDL_GPURenderStateCreateInfo const &info) const { return GPURenderState(get(), info); }` (223-226) with `@warning    The state must be destroyed or released before this renderer.` (222) — REVERSED, delete; inline `bool setGPURenderState(GPURenderState const &state) { return SDL_SetGPURenderState(get(), state.get()); }` (232-235) with `@warning    Clear the state before destroying it. SDL doesn't clear it when it is destroyed.` (231) — REVERSED, delete. Private (777-789): `Renderer(SDL_Renderer *, std::shared_ptr<detail::ObjectState>, detail::SubsystemHold, Surface, bool owner) noexcept;`, `void adopt(SDL_Renderer *, Surface const &) noexcept;`, `void destroy() noexcept;`, members `SDL_Renderer *renderer_`, `std::shared_ptr<detail::ObjectState> state_` (the renderer's state block, found with `detail::getObjectState(SDL_GetRendererProperties(renderer))`), `detail::SubsystemHold hold_`, `Surface surface_`, `GPUDevice device_`, `bool owner_`.
- `src/Renderer.cpp` (247 lines): `destroy()` (224-245): `if (owns()) { SDL_DestroyRenderer(get()); } else if (isLeftover(owner_, renderer_, state_, hold_)) { SDL_DestroyRenderer(renderer_); }` then resets members (surface, device, hold last). The destructor, `reset` (adopt-then-swap) and move-assignment (move-then-swap) all destroy through `destroy()`. `release()` (130-145) hands the renderer over without destroying it. No pre-destroy steps are run today.
- `test/GPURenderStateTest.cpp` (401 lines): `static_assert`s (36-42: not copyable, nothrow move ctor/assign, nothrow swappable, `!std::is_convertible_v<SDL_GPURenderState *, GPURenderState>`, `!std::is_convertible_v<GPURenderState, bool>`) — all must still hold. Anonymous-namespace `constexpr SDL_GPUShaderFormat ALL_FORMATS` (47), `constexpr int SIZE = 4;` (51), `Uint8 const RENDERER_RED_DXIL[]` (62-151). `TEST(GPURenderStateTest, ...)`: `DefaultOwnsNothing` (157), `CreatingWithoutARendererFails` (167: `SDL_GPURenderStateCreateInfo info{}; GPURenderState s(nullptr, info); EXPECT_FALSE(s);` — REWRITE to `GPURenderState s(Renderer(), info);`), `DestroyingNothingKeepsTheError` (174), `ASoftwareRendererHasNoGPUDevice` (184). Fixture `GPURenderStateWithRendererTest` (198-281; `SetUp`: hint `dummy`, raw `SDL_InitSubSystem(SDL_INIT_VIDEO)` or skip, `device_ = GPUDevice(ALL_FORMATS, false)` or skip, DXIL check or skip, `renderer_ = Renderer(device_, Window())`, `target_` = 4x4 RGBA32 TARGET texture set as target, `redShader_ = GPUShader(device_, fragmentInfo)`, `info_.fragment_shader = redShader_.get()`; `TearDown` clears the state with `renderer_.setGPURenderState(GPURenderState())`, resets the target, then `redShader_`, `target_`, `renderer_`, `device_`, raw `SDL_QuitSubSystem(SDL_INIT_VIDEO)`; helper `SDL_Color fill()` = `setDrawColor(0, 0, 255, 255)`, `fillRect(nullptr)`, `readPixels()`, `readPixel(0, 0, ...)`). Its 11 `TEST_F`s (285-401): `CreatesAState` (287: `GPURenderState s(renderer_.get(), info_);` — REWRITE to `GPURenderState s(renderer_, info_);`), `RendererCreatesAState`, `CreatingWithoutAShaderFails`, `ReplacesTheFragmentShader` (keeps its explicit clear; unchanged), `FragmentUniforms`, `MoveConstructionTransfersOwnership`, `MoveAssignmentTransfersOwnership`, `SelfMoveAssignmentKeepsTheState`, `ReleaseGivesUpOwnership` (releases then `SDL_DestroyGPURenderState(raw)`; unchanged), `Reset` (378-385: `SDL_GPURenderState *raw = SDL_CreateGPURenderState(renderer_.get(), &info_); s.reset(raw); ... s.reset(raw); ... s.reset();` — REWRITE both `s.reset(raw)` to `s.reset(renderer_, raw)`), `SwapExchangesStates`. No other file in `test/`, `src/` or `include/` names `GPURenderState`'s raw constructors or `reset(SDL_GPURenderState *)` (grep at seeding: only `include/Sdlx/Renderer.h` and `test/GPURenderStateTest.cpp`).
- `include/Sdlx/Texture.h` (precedent, NOT changed): forward-declares `class Renderer;` and declares `Texture(Renderer const &renderer, ...)` constructors that `src/Texture.cpp` defines (it includes `Renderer.h`), because `Renderer.h` includes `Texture.h`. `GPURenderState` uses the same pattern: `Renderer.h` includes `GPURenderState.h`.

### Commands (Git Bash, from a checkout or worktree root)
- Windows gate: `MSBUILDDISABLENODEREUSE=1 bash tools/build-and-test.sh [<build-dir>]` — configures the tree with preset `ci` only if its cache lacks the CI settings, builds Release (warnings as errors), builds `Sdlx_verify_interface_header_sets` (every public header compiles on its own), runs every test with `ctest --output-on-failure --no-tests=error`. Exit 0 only if all pass. Default build dir: the checkout's `build/`.
- Linux gate: `bash tools/check-linux.sh` — builds and tests the checkout containing the script inside WSL distro `Ubuntu` (preset `ci-linux`, headless, g++ 11.4 with `-Wall -Wextra -Wpedantic` as errors; build tree `~/sdlx-wsl/build/<checkout name>-<md5-8 of its WSL path>`, dependency cache `~/sdlx-wsl/deps`). Exit 0 only if build, header verification and tests pass. If the Bash tool's 600 s timeout cuts it off, rerun it in the foreground; it resumes from its tree.
- GATE RULE (supervisor and workers): every run of `tools/build-and-test.sh` or `tools/check-linux.sh`, and every compile, runs in the FOREGROUND — never `run_in_background` — and no two builds ever run at the same time (finish one, then start the next; the Windows and Linux gates one after the other). Claude Code kills background shells under host memory pressure, which has killed gate runs in earlier milestones.
- worker build tree (a worktree has no build tree). Full form: `MSBUILDDISABLENODEREUSE=1 bash tools/build-and-test.sh C:/Users/John/sb/m14-<step id>` (reuses the primary checkout's `build/_deps` sources, no network; compiles SDL3 from source — minutes — then runs all tests). Targeted form, cheaper, run from the worktree root:
  ```sh
  B=C:/Users/John/sb/m14-<step id>
  D=C:/Users/John/Projects/Sdlx/build/_deps
  cmake --preset ci -B "$B" -DFETCHCONTENT_SOURCE_DIR_SDL3=$D/sdl3-src -DFETCHCONTENT_SOURCE_DIR_SDL3_IMAGE=$D/sdl3_image-src -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=$D/googletest-src
  MSBUILDDISABLENODEREUSE=1 cmake --build "$B" --config Release --parallel 8 --target Sdlx_GPURenderStateTest
  MSBUILDDISABLENODEREUSE=1 cmake --build "$B" --config Release --parallel 8 --target Sdlx_RendererTest
  MSBUILDDISABLENODEREUSE=1 cmake --build "$B" --config Release --parallel 8 --target Sdlx_verify_interface_header_sets
  ctest --test-dir "$B" -C Release -R '^(GPURenderState|Renderer|Texture)' --output-on-failure --no-tests=error
  "$B/test/Release/Sdlx_GPURenderStateTest.exe" --gtest_brief=1
  ```
  `cmake --preset` must run with the worktree root as current directory. Targets are `Sdlx_<Name>Test` (`Sdlx_GPURenderStateTest`, `Sdlx_RendererTest`, `Sdlx_TextureTest`, `Sdlx_LifetimeTest`, ...). An existing tree is reused by re-running only the build/test lines. Finish with the full form (all tests) before reporting `pass`.
- count results for a filter (run an existing executable; not a build): `<tree>/test/Release/Sdlx_GPURenderStateTest.exe --gtest_filter='GPURenderStateLifetime.*' | tr -d '\r' | awk '/^\[  SKIPPED \] .* ms\)$/{s++} /^\[       OK \] .* ms\)$/{k++} /^\[  FAILED  \] .* ms\)$/{f++} END{print "skipped " s+0 ", failed " f+0 ", ran " k+0}'` (the ` ms)` anchor counts only per-test result lines). Headless on Windows this must print `skipped 0, failed 0, ran 15` once phase 1 is done; a skip there is a failure, not a pass.
- one test: `ctest --test-dir <tree> -C Release -R '^Suite\.Name$'`, or `<tree>/test/Release/Sdlx_<Name>Test.exe --gtest_filter=Suite.Name`.
- whole executable as ONE process (its tests share one process; this must also pass): `<tree>/test/Release/Sdlx_<Name>Test.exe --gtest_brief=1`.
- Vulkan run in WSL (primary checkout only, after `bash tools/check-linux.sh` refreshed its tree; not a build): `MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu -- env SDL_VIDEO_DRIVER=offscreen /home/john/sdlx-wsl/build/Sdlx-b7bddcd4/test/Sdlx_GPURenderStateTest --gtest_brief=1 </dev/null` (no shell variables inside the WSL part). The DXIL tests skip there; the run must exit 0.
- clang-format (Microsoft style, 120 columns, `.clang-format`) is not on PATH; optional, C++ files only: `"/c/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/x64/bin/clang-format.exe" -i <file>`. Never run it (or any formatter) on Markdown or CMake files.
- Doxygen 1.18.0 is on PATH; not a gate, but every new or changed declaration in a public header must be documented (`WARN_IF_UNDOCUMENTED = YES`, `EXTRACT_PRIVATE = NO`; zero warnings is a project rule CI checks at project end). A public struct in `namespace detail` needs a `//!` comment and a `//!<` on each field; a `detail` function needs `//!` with `@param` and `@return`.

### Host environment
- Windows 11, Git Bash; 16 cores, 15.7 GB RAM (often ~5 GB free); WSL2 `Ubuntu` 22.04. `core.autocrlf=true` (working-tree text files are CRLF; git normalizes on commit); `.gitattributes` forces LF only for `*.sh`. No Python on the Windows side (`perl` is available in Git Bash).
- memory hazard: two compile-heavy processes at once exhaust memory, and Claude Code kills the run including background shells. At most one compile-heavy process on the machine at a time; `MSBUILDDISABLENODEREUSE=1` for every Windows build.
- worker worktrees: `C:/Users/John/Projects/worktrees/implementation-m14-<step id>`; worker build trees: `C:/Users/John/sb/m14-<step id>` (short path outside the worktree; a long path breaks the SDL3_image clone). Never write under the primary checkout's `build/` from a worker.
- calling WSL from Git Bash: prefix `MSYS_NO_PATHCONV=1` and either run a script file (`wsl.exe -d Ubuntu -- bash <path>`) or pass a literal command with no shell variables; an inline `bash -lc '...$var...'` loses its variables.
- the environment variable `SDL_VIDEO_DRIVER` is unset on both hosts except where a command sets it.

### Conventions (from CLAUDE.md and the project plan, restated: workers do not see them)
- file convention: class `X` lives in `include/Sdlx/X.h`, `src/X.cpp`, `test/XTest.cpp`.
- every public header compiles on its own (`Sdlx_verify_interface_header_sets`): it includes everything it uses (`<cstdint>` for `std::uint64_t`, `<map>` for `std::map`, `<memory>` for `std::shared_ptr`, `"Lifetime.h"` for `detail::ObjectState`). A forward-declared class is enough for a reference parameter; any function that calls into a forward-declared type is defined in the `.cpp`.
- warnings: MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic` with warnings as errors on both gates (unused parameters/variables, sign compares, shadowing, missing field initializers, a stray `;` at namespace scope, an ignored `[[nodiscard]]` result all fail the build — tests keep the result of `createGPURenderState` in a variable). C++17, no extensions.
- layout: `#pragma once`; Microsoft brace style (braces on their own lines), 4-space indent, access specifiers indented 2 (`  public:`), 120 columns. Keep the look of the existing headers.
- naming: types PascalCase; functions and member functions camelCase; member variables camelCase with `_` suffix (`token_`, `registry_`), never `m_`; fields of plain structs have no suffix (`current`, `lastToken`); file-scope variables `g_` prefix; function- and class-scope statics `s_` prefix; `constexpr` constants, macros and enum values UPPER_SNAKE_CASE; a runtime `const` follows the variable rules.
- Doxygen: every declaration in a public header gets a `//!` comment; every parameter `@param` (style `//! @param<TAB>name<TAB>description`); private members documented with `//!<`. `@warning` only for rules that cannot be enforced: raw pointers from `get()`/`release()`/take-over constructors, destruction or calls that bypass Sdlx (raw `SDL_SetGPURenderState`/`SDL_DestroyGPURenderState` on `get()`), thread rules, memory SDL keeps by pointer (the shader and bound resources). Remove every `@warning` this milestone makes untrue.
- errors: no exceptions cross the API. A failed constructor leaves an empty object; functions return SDL's `bool` or a sentinel; the reason is in `SDL_GetError()`. Sdlx's own refusals use `SDL_InvalidParamError("<name>")` (message exactly `Parameter '<name>' is invalid`) or `SDL_SetError("<exact text below>")` (returns `false`), and `std::bad_alloc` from a heap allocation is caught and reported with `SDL_OutOfMemory()` (message `Out of memory`).
- standard owner members: take-over constructor from the raw handle, `get()`, `release()`, `reset()`, `swap()` (+ friend `swap`), `explicit operator bool`, no implicit conversion to the raw handle. Constructors take the parent's wrapper, never its raw pointer. Where SDL cannot report an object's parent, the take-over constructor and `reset` take the parent's wrapper too (Milestone 13 precedent: `GPUCommandBuffer(GPUDevice const &, SDL_GPUCommandBuffer *)`). No wrapper stores a raw pointer to another wrapped object; a shared bookkeeping block may hold SDL's raw pointers as the parent's own bookkeeping (Milestone 13 precedent: `detail::GPUCommandBufferState`).
- kernel rule 8: every member function reaches SDL through `get()` (or a local copy of it), never through the stored raw member. SDL calls that crash on `nullptr` get a guard; a destroy call is never made with `nullptr`.
- kernel rule 3: code that can run from a properties cleanup (destructors of anything attached to an `ObjectState`, captured objects of its pre-destroy steps) does plain C++ only and makes no SDL call. So `detail::GPURenderStateRegistry`'s destructor must NOT destroy states.
- SDL3 only; never SDL 1.2/2 names.
- tests: headless, no shown window, no hardware; `GTEST_SKIP() << reason` when a capability is missing. GPU tests set `SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy")` in every `SetUp` (`SDL_Quit` resets hints); committed tests never name the `windows` or `offscreen` driver. Lifetime fixtures follow the Milestone 12 `GPUResourceLifetime` pattern: anonymous namespace; `SetUp` sets the hint and creates `device_ = GPUDevice(ALL_FORMATS, false)` (no raw video init — the device holds video) or skips; `TearDown` resets the fixture's wrappers and calls `SDL_Quit()`, so the executable also passes as one process. gtest runs `TearDown` even when `SetUp` skipped. `TEST` and `TEST_F` cannot share a suite name. No existing test is weakened or deleted; a test whose subject's API changed is rewritten to the new API (same assertions, new call).
- "No SDL call" is checked with `SDL_SetError("unchanged");` before and `EXPECT_STREQ(SDL_GetError(), "unchanged");` after.
- a test that lets the last video hold go through a wrapper's reset can make video quit and set an SDL error; where a test checks the error after such a reset, it keeps an extra `Sdlx::detail::SubsystemHold keep(SDL_INIT_VIDEO);` (from `<Sdlx/Lifetime.h>`) for the test's duration. (In `GPURenderStateLifetime` the fixture's `device_` holds video throughout, so this is normally not needed.)
- C++ traps: do not compare wrappers with `==`; compare `.get()`. A moved-from object used on purpose gets `// NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)`.

### Kernel and wrapper API used (read the headers for exact code; none of these files is changed except `Renderer`)
- `include/Sdlx/Lifetime.h` (`Sdlx::detail`): `std::shared_ptr<ObjectState> getObjectState(SDL_PropertiesID props) noexcept` (gets or creates the one state block of an SDL object; nullptr on failure with the SDL error set). `class ObjectState`: `bool alive() const noexcept` (false once SDL destroyed the object's properties by any path, or after `SDL_Quit`); `std::shared_ptr<void> attach(void const *key, std::shared_ptr<void> value) noexcept` (returns the replaced value); `std::shared_ptr<void> attached(void const *key) const noexcept` (nullptr if none); `std::shared_ptr<void> detach(void const *key) noexcept`; `std::uint64_t addPreDestroyStep(std::function<void()> step) noexcept` (nonzero ID, 0 on failure); `bool removePreDestroyStep(std::uint64_t id) noexcept`; `void runPreDestroySteps() noexcept` (removes every step; if the object is alive runs each once, newest first, outside the block's lock; if not alive discards them unrun). `void runPendingPreDestroySteps() noexcept` runs the steps of every block with pending steps. `class SubsystemHold` (`explicit SubsystemHold(SDL_InitFlags)`). NOT changed.
- `include/Sdlx/Library.h`: `Library::~Library()` calls `detail::runPendingPreDestroySteps()` and then `SDL_Quit()` (only in its own session). So a pre-destroy step registered on a renderer's block also runs when the application's `Library` ends. NOT changed.
- `include/Sdlx/Window.h` / `src/Window.cpp`: `Window::destroy` runs the pre-destroy steps of the window and of its descendant windows (not of their renderers) before `SDL_DestroyWindow`. NOT changed.
- `include/Sdlx/GPUDevice.h`: `GPUDevice(SDL_GPUShaderFormat formats, bool debugMode, char const *name = nullptr)` (holds video); `SDL_GPUDevice *get() const noexcept`; `getShaderFormats()`, `getDriver()`. `include/Sdlx/GPUShader.h`: `GPUShader(GPUDevice const &, SDL_GPUShaderCreateInfo const &)`. `include/Sdlx/Texture.h`: `Texture`; `Renderer::createTexture(SDL_PixelFormat, SDL_TextureAccess, int, int)`. NOT changed.
- `Renderer` (changed here): `Renderer(GPUDevice const &device, Window const &window)` (a `Window()` that owns nothing gives an offscreen GPU renderer with no window and no video hold); `static Renderer borrow(SDL_Renderer *)` (observes the same renderer, same state block); `setDrawColor(Uint8, Uint8, Uint8, Uint8)`, `fillRect(SDL_FRect const *)`, `setTarget(Texture const &)`, `[[nodiscard]] Surface readPixels(SDL_Rect const * = nullptr) const` (flushes the queue); `Surface::readPixel(int x, int y, Uint8 &r, Uint8 &g, Uint8 &b, Uint8 &a)`.

### SDL facts (SDL `release-3.4.20`, sources under `C:/Users/John/Projects/Sdlx/build/_deps/sdl3-src/`; line numbers read at seeding — re-verify there, do not trust them)
- F1 `struct SDL_GPURenderState` (`src/render/SDL_sysrender.h` 134-153) holds `SDL_Renderer *renderer`, `Uint32 last_command_generation`, the fragment shader pointer, copied sampler/storage-texture/storage-buffer arrays and uniform buffers. The struct is private: Sdlx cannot read a state's renderer.
- F2 `SDL_CreateGPURenderState` (`src/render/SDL_render.c` 6088-6147): `CHECK_RENDERER_MAGIC` (a NULL or invalid renderer → `Parameter 'renderer' is invalid`; a renderer whose window was destroyed → `Renderer's window has been destroyed, can't use further`); NULL `fragment_shader` → `A fragment_shader is required`; a renderer without `SDL_PROP_RENDERER_GPU_DEVICE_POINTER` → `Renderer isn't associated with a GPU device`. It stores the shader pointer without validating or using it (a shader that doesn't link fails silently at draw time).
- F3 `SDL_SetGPURenderState` (6193-6199): `CHECK_RENDERER_MAGIC`, then `renderer->gpu_render_state = state;` — it does NOT check that the state was created for this renderer, and NULL clears. The only other references to `gpu_render_state` are the draw-command queueing (603-610, which stamps `state->last_command_generation`) and the GPU backend's command execution (`src/render/gpu/SDL_render_gpu.c` 948, 1255-1315). `SDL_DestroyRenderer`/`SDL_DestroyRendererWithoutFreeing` (5639-5733) never touch or free the current state, and SDL cannot report it.
- F4 `SDL_DestroyGPURenderState` (6201-6220): returns on NULL; otherwise `FlushRenderCommandsIfGPURenderStateNeeded(state)` (365-373), which READS `state->renderer->render_command_generation` and flushes the renderer's queue if a queued command uses the state — so destroying a state whose renderer is freed reads freed memory; then frees the arrays and the state. It does not clear `renderer->gpu_render_state`. It sets no error.
- F5 `render_command_generation` starts at 1 (1198) and increments on each flush (339); a new state's `last_command_generation` is 0, so destroying a never-drawn state does not flush.
- F6 `SDL_SetGPURenderStateFragmentUniforms` (6149-6191): NULL state → `Parameter 'state' is invalid`; otherwise it also calls `FlushRenderCommandsIfGPURenderStateNeeded` (reads the renderer).
- F7 A renderer's state block dies (its `ObjectState::alive()` turns false) when SDL destroys the renderer's properties: by `SDL_DestroyRenderer`, by `SDL_DestroyWindow` of its window (which half-destroys the renderer and leaves the `SDL_Renderer` allocated until `SDL_DestroyRenderer`), at video quit, and at `SDL_Quit` (session change).

### Design (design reference §3 item 1.4 row `GPURenderState`: "Constructed from a `Renderer const &`. Cleared from its renderer automatically if destroyed while current."; §3 item 1.3 row `Renderer`: "It empties its `GPURenderState`s before it is destroyed."; §4 row "Renderer → GPU render state: Never clears it; destroying the state uses the renderer → Tracked; cleared and emptied by the renderer")
- mechanism "Attached state" (project plan Techniques): the renderer's bookkeeping lives in a `detail::GPURenderStateRegistry` attached to the renderer's `ObjectState`, not in any wrapper, so moving, borrowing or re-wrapping the `Renderer` never strands it, and every `Renderer` handle of the same SDL renderer (owner or borrowed) sees the same registry.
- mechanism "Pre-destroy step": the registry registers one pre-destroy step on the renderer's block that clears the current state and destroys every live tracked state. `Renderer::destroy` runs the block's pre-destroy steps before `SDL_DestroyRenderer`; `Library`'s destructor runs them before `SDL_Quit`.
- identity by token, never by address: each tracked `GPURenderState` gets a unique token from its registry (SDL reuses freed addresses; both wrappers are movable). A state is current iff `registry.current == token_`.
- mechanism "Observe": a `GPURenderState` holds its renderer's `ObjectState`; once the renderer is gone (F7) the state reads as empty and is DROPPED (no SDL call; its small heap block leaks), because destroying it would read the freed renderer (F4).

### Required API contract G — GPURenderState (`include/Sdlx/GPURenderState.h`, `src/GPURenderState.cpp`)
- G0 header: `#pragma once`; includes `"Lifetime.h"`, `<SDL3/SDL.h>`, `<cstdint>`, `<map>`, `<memory>`; forward-declares `class Renderer;` in `namespace Sdlx` (do NOT include `Renderer.h`: `Renderer.h` includes this header).
- G1 in `namespace Sdlx::detail` (written `namespace Sdlx { namespace detail { ... } }` as the other headers do), exactly:
  ```cpp
  //! The GPU render state bookkeeping of one renderer, attached to the renderer's ObjectState.
  struct GPURenderStateRegistry
  {
      SDL_Renderer *renderer = nullptr;                   //!< The renderer; valid while its ObjectState is alive
      std::map<std::uint64_t, SDL_GPURenderState *> live; //!< The tracked states not yet destroyed, by token
      std::uint64_t current = 0;                          //!< The token of the tracked state that is current, or 0
      std::uint64_t lastToken = 0;                        //!< The last token handed out
      std::uint64_t stepId = 0; //!< The registered pre-destroy step that destroys the live states, or 0 if none
  };

  //! Returns the GPU render state registry attached to a renderer's state block.
  //!
  //! @param	rendererState	The renderer's state block
  //! @return The registry, or nullptr if none is attached.
  std::shared_ptr<GPURenderStateRegistry> findGPURenderStateRegistry(ObjectState &rendererState) noexcept;
  ```
  Its destructor is the implicit one (plain C++; never destroys states — kernel rule 3). The attachment key is the address of a file-scope object in `src/GPURenderState.cpp` (e.g. `char const g_registryKey = 0;`); `findGPURenderStateRegistry` returns `std::static_pointer_cast<GPURenderStateRegistry>(rendererState.attached(&g_registryKey))`. A file-local get-or-create helper in the `.cpp` attaches a new registry (`renderer` set) when none is attached, catching `std::bad_alloc` (→ `SDL_OutOfMemory()`, nullptr).
- G2 file-local `void destroyLiveStates(detail::GPURenderStateRegistry &registry) noexcept` (the pre-destroy step body; runs only while the renderer is alive): `registry.stepId = 0;` if `registry.current != 0`, `SDL_SetGPURenderState(registry.renderer, nullptr)` and `current = 0`; move `live` out (leave it empty), then `SDL_DestroyGPURenderState` on each moved-out non-null pointer. Every wrapper of those states then reads as empty (its token is no longer in `live`).
- G3 public members (doc comments required; signatures exact):
  - `GPURenderState() noexcept = default;` — empty.
  - `GPURenderState(Renderer const &renderer, SDL_GPURenderStateCreateInfo const &info);` — out of line: `track(renderer, SDL_CreateGPURenderState(renderer.get(), &info));`. On failure empty, SDL's error stays (an empty renderer gives `Parameter 'renderer' is invalid`).
  - `GPURenderState(Renderer const &renderer, SDL_GPURenderState *state) noexcept;` — takes over a state created for `renderer`: `track(renderer, state)`. With an empty or dead `renderer` and a non-null `state`, the `GPURenderState` stays empty, sets `SDL_InvalidParamError("renderer")`, and does NOT destroy `state` (its renderer can't be checked; the caller keeps it) — document this with `@warning`.
  - `~GPURenderState();` — `destroy()`.
  - copy ctor/assign `= delete`; `GPURenderState(GPURenderState &&other) noexcept;` (takes all four members, leaves `other` empty); `GPURenderState &operator=(GPURenderState &&other) noexcept;` (`if (this != &other) { GPURenderState moved(std::move(other)); swap(moved); }` — self-move keeps the state).
  - `SDL_GPURenderState *get() const noexcept;` — out of line: `state_` if `state_ != nullptr`, `rendererState_ != nullptr && rendererState_->alive()`, `registry_ != nullptr` and `registry_->live.count(token_) != 0`; else `nullptr`.
  - `explicit operator bool() const noexcept { return get() != nullptr; }`.
  - `SDL_GPURenderState *release() noexcept;` — `result = get()`; if non-null: erase `token_` from `live`, and if `registry_->current == token_` set `current = 0` WITHOUT any SDL call (the released state stays set on the renderer); then clear all four members; return `result` (nullptr for an empty, emptied or dropped state). `@warning`: the caller destroys it with `SDL_DestroyGPURenderState`, after clearing it from the renderer if it is current, and before the renderer is destroyed.
  - `void reset() noexcept;` — `destroy()`.
  - `void reset(Renderer const &renderer, SDL_GPURenderState *state) noexcept;` — if `state != nullptr && state == get()` do nothing; else `GPURenderState adopted(renderer, state); swap(adopted);` (the new state is tracked before the old one is destroyed, cleared first if current).
  - `void swap(GPURenderState &other) noexcept;` (swaps all four members) and `friend void swap(GPURenderState &a, GPURenderState &b) noexcept { a.swap(b); }`.
  - `bool setFragmentUniforms(Uint32 slot, void const *data, Uint32 length)` — `return SDL_SetGPURenderStateFragmentUniforms(get(), slot, data, length);` (an empty or dropped state fails with `Parameter 'state' is invalid`, F6, never touching a freed renderer).
- G4 private: `friend class Renderer;` (for `Renderer::setGPURenderState`); `void track(Renderer const &renderer, SDL_GPURenderState *state) noexcept;` — (a) `state == nullptr` → return; (b) `SDL_Renderer *raw = renderer.get()`; `raw == nullptr` → `SDL_InvalidParamError("renderer")`, return (state NOT destroyed); (c) `block = detail::getObjectState(SDL_GetRendererProperties(raw))` (props 0 → failure), registry = get-or-create on `*block`; failure → `SDL_DestroyGPURenderState(state)` (the renderer is alive) and return with the error set; (d) `token = ++registry->lastToken`; insert `{token, state}` into `live` (catch `std::bad_alloc` → `SDL_OutOfMemory()`, destroy `state`, return); (e) if `registry->stepId == 0`, `registry->stepId = block->addPreDestroyStep([registry]() { destroyLiveStates(*registry); })` (constructing the `std::function` may throw `std::bad_alloc`: catch it); a 0 result or a throw → erase the token, `SDL_OutOfMemory()`, destroy `state`, return; (f) store `rendererState_ = block`, `registry_ = registry`, `state_ = state`, `token_ = token`. `void destroy() noexcept;` — if `SDL_GPURenderState *state = get()` is non-null: if `registry_->current == token_` then `SDL_SetGPURenderState(registry_->renderer, nullptr)` and `current = 0`; erase `token_` from `live`; `SDL_DestroyGPURenderState(state)`. Otherwise (empty, emptied by the renderer, renderer gone, after `SDL_Quit`) make NO SDL call (dropped). Then clear all four members. Members, in this order, each with `//!<`: `std::shared_ptr<detail::ObjectState> rendererState_;` (the renderer's state block; nullptr if empty), `std::shared_ptr<detail::GPURenderStateRegistry> registry_;` (nullptr if empty), `SDL_GPURenderState *state_ = nullptr;`, `std::uint64_t token_ = 0;`.
- G5 no single-argument raw constructor and no `reset(SDL_GPURenderState *)` remain (DoD greps `GPURenderState(SDL_Renderer`, `GPURenderState(SDL_GPURenderState`, `reset(SDL_GPURenderState`); no SDL function is called with the raw member `state_` (DoD grep `SDL_[A-Za-z]+\(state_[,)]` in the header and the `.cpp` must find nothing — use `get()` or a local).
- G6 class doc: describe the tracking (created from a `Renderer`; a state destroyed while current is cleared from the renderer first; the renderer destroys its states before Sdlx destroys it, and they then read as empty; once SDL destroys the renderer by another path — with its window, at `SDL_Quit`, a raw `SDL_DestroyRenderer` — the state reads as empty and is dropped, not destroyed). Delete the reversed `@warning` (`Clear the state from its renderer ...`); rewrite the outlive warning to name only the fragment shader and the bound samplers, textures and buffers; add a `@warning` that a state given up with `release`, or set or destroyed with raw SDL calls on `get`, is not tracked; keep the thread and shader-linking warnings. New comments in `GPURenderState.h` and `Renderer.h` must not contain the exact phrases `Clear the state`, `must be destroyed or released before this renderer` or `The renderer, the fragment shader` (the DoD greps for them to prove the reversed warnings are gone).

### Required API contract R — Renderer (`include/Sdlx/Renderer.h`, `src/Renderer.cpp`)
- R1 `[[nodiscard]] GPURenderState createGPURenderState(SDL_GPURenderStateCreateInfo const &info) const { return GPURenderState(*this, info); }` (inline stays); delete its `@warning    The state must be destroyed or released before this renderer.`; document that the result is tracked by this renderer.
- R2 `bool setGPURenderState(GPURenderState const &state);` declared in `Renderer.h` (delete `@warning    Clear the state before destroying it. ...`; document: sets or, with an empty `GPURenderState`, clears; refuses a state of another renderer; returns false on failure) and defined in `src/Renderer.cpp`, exactly this behavior:
  ```cpp
  bool Renderer::setGPURenderState(GPURenderState const &state)
  {
      SDL_Renderer *renderer = get();
      SDL_GPURenderState *raw = state.get();
      if (renderer != nullptr && raw != nullptr && state.rendererState_ != state_)
      {
          return SDL_SetError("The GPU render state belongs to another renderer");
      }
      if (!SDL_SetGPURenderState(renderer, raw))
      {
          return false;
      }
      if (std::shared_ptr<detail::GPURenderStateRegistry> registry = detail::findGPURenderStateRegistry(*state_))
      {
          registry->current = raw != nullptr ? state.token_ : 0;
      }
      return true;
  }
  ```
  (an empty or dead `Renderer` fails inside `SDL_SetGPURenderState(nullptr, ...)` with `Parameter 'renderer' is invalid`; when it succeeds `renderer` was non-null, so `state_` is non-null.)
- R3 `Renderer::destroy()`: the owner branch becomes `if (owns()) { state_->runPreDestroySteps(); if (SDL_Renderer *renderer = get()) { SDL_DestroyRenderer(renderer); } }`; the leftover branch and the member resets are unchanged. `release()` runs NO steps (a released renderer keeps its states valid). Update the function comment above `destroy()` accordingly.
- R4 class doc: add that before Sdlx destroys the renderer (destructor, `reset`, move assignment) it destroys the renderer's tracked `GPURenderState`s (through its pre-destroy steps), which then read as empty; `release` leaves them alone.

### Required tests (names fixed; the DoD lists them)
- T0 existing-test rewrites in `test/GPURenderStateTest.cpp` (same assertions, new API): `GPURenderStateTest.CreatingWithoutARendererFails` → `GPURenderState s(Renderer(), info);`; `GPURenderStateWithRendererTest.CreatesAState` → `GPURenderState s(renderer_, info_);`; `GPURenderStateWithRendererTest.Reset` → both `s.reset(raw)` become `s.reset(renderer_, raw)`. All 15 existing tests keep their names and pass.
- T1 new fixture `GPURenderStateLifetime` (anonymous namespace, appended after the existing tests in `test/GPURenderStateTest.cpp`; add `#include <Sdlx/Lifetime.h>`): members `GPUDevice device_; Renderer renderer_; Texture target_; GPUShader redShader_; SDL_GPURenderStateCreateInfo info_{};`. `SetUp`: `SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy")`; `device_ = GPUDevice(ALL_FORMATS, false)` else `GTEST_SKIP`; no `SDL_GPU_SHADERFORMAT_DXIL` in `device_.getShaderFormats()` → `GTEST_SKIP`; `renderer_ = Renderer(device_, Window())` (`ASSERT_TRUE`); `target_` = `renderer_.createTexture(SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, SIZE, SIZE)` set with `renderer_.setTarget(target_)` (`ASSERT_TRUE` both); `redShader_ = GPUShader(device_, <the DXIL fragment info used by the existing fixture>)` (`ASSERT_TRUE`); `info_.fragment_shader = redShader_.get()`. No raw `SDL_InitSubSystem` (the device holds video). `TearDown`: `target_.reset(); renderer_.reset(); redShader_.reset(); device_.reset(); SDL_Quit();`. A helper `SDL_Color fill(Renderer &renderer)` (fixture member or file-local) does what the existing `fill()` does on the given renderer: `setDrawColor(0, 0, 255, 255)`, `fillRect(nullptr)`, `readPixels()`, `readPixel(0, 0, ...)`. "Red" below = `r == 255, g == 0, b == 0`; "plain" = `r == 0, b == 255` (no custom state applied). The fixture/test code may share a file-local function that builds the DXIL fragment info with the existing fixture.
- T2 the 15 `TEST_F(GPURenderStateLifetime, ...)` tests; each must RUN (not skip) headless on Windows:
  1. `DestroyingTheCurrentStateClearsIt` — in an inner scope create `a`, set it, fill → red; leave the scope; fill → plain. Then create `b`, set it, fill → red, `b.reset()`, fill → plain.
  2. `DestroyingAnotherStateKeepsTheCurrentOne` — `a` set; `b` created, never set; `b.reset()`; fill → red.
  3. `DestroyingAFormerlyCurrentStateKeepsTheNewOne` — set `a`, then set `b`; `a.reset()`; fill → red; `b.reset()`; fill → plain.
  4. `MovedStateStaysCurrent` — `a` set; `GPURenderState b(std::move(a));` `a.reset()` (moved-from: nothing); fill → red; `GPURenderState c; c = std::move(b);` fill → red; `c.reset()`; fill → plain.
  5. `ResetClearsTheOldCurrentState` — `a` set; `raw = SDL_CreateGPURenderState(renderer_.get(), &info_)` (`ASSERT_NE` nullptr); `a.reset(renderer_, raw)`; `EXPECT_EQ(a.get(), raw)`; fill → plain; `a.reset(renderer_, raw)` again keeps it (`EXPECT_EQ(a.get(), raw)`).
  6. `AdoptedStateIsTracked` — `raw` as in 5; `GPURenderState s(renderer_, raw)`; `EXPECT_EQ(s.get(), raw)`; set `s`; fill → red; `s.reset()`; fill → plain.
  7. `AdoptingWithAnEmptyRendererLeavesTheStateToTheCaller` — `raw` as in 5; in an inner scope `GPURenderState s(Renderer(), raw)`: `EXPECT_FALSE(s)`, `EXPECT_EQ(s.get(), nullptr)`, `EXPECT_STREQ(SDL_GetError(), "Parameter 'renderer' is invalid")`; after the scope `SDL_DestroyGPURenderState(raw)`.
  8. `ReleaseLeavesTheStateCurrent` — `a` set; `raw = a.release()` (`ASSERT_NE` nullptr); `EXPECT_FALSE(a)`; fill → red; `ASSERT_TRUE(renderer_.setGPURenderState(GPURenderState()))`; fill → plain; `SDL_DestroyGPURenderState(raw)`.
  9. `BorrowedRendererSharesTheTracking` — `Renderer view = Renderer::borrow(renderer_.get())`; `GPURenderState a(view, info_)`; `ASSERT_TRUE(renderer_.setGPURenderState(a))`; fill → red; `a.reset()`; fill → plain; `b = renderer_.createGPURenderState(info_)`; `ASSERT_TRUE(view.setGPURenderState(b))`; fill → red; `b.reset()`; fill → plain.
  10. `SettingAStateOfAnotherRendererFails` — `Renderer other(device_, Window())` (`ASSERT_TRUE`); `foreign = other.createGPURenderState(info_)` (`ASSERT_TRUE`); `EXPECT_FALSE(renderer_.setGPURenderState(foreign))`; `EXPECT_STREQ(SDL_GetError(), "The GPU render state belongs to another renderer")`; fill(renderer_) → plain; `EXPECT_TRUE(other.setGPURenderState(foreign))`.
  11. `RendererEmptiesItsStatesBeforeItIsDestroyed` — `a` set, `b` created; `renderer_.setDrawColor(0, 0, 255, 255)` and `ASSERT_TRUE(renderer_.fillRect(nullptr))` (a queued, unflushed draw that uses `a`); `renderer_.reset()`; `EXPECT_FALSE(a)`, `EXPECT_FALSE(b)`, `EXPECT_EQ(a.get(), nullptr)`; `SDL_SetError("unchanged"); a.reset(); b.reset(); EXPECT_STREQ(SDL_GetError(), "unchanged");`.
  12. `PreDestroyStepsEmptyTheStates` (the path `Library` takes) — `a` set, `b` created; `auto block = Sdlx::detail::getObjectState(SDL_GetRendererProperties(renderer_.get()))` (`ASSERT_NE` nullptr); `block->runPreDestroySteps()`; `EXPECT_FALSE(a)`, `EXPECT_FALSE(b)`, `EXPECT_TRUE(renderer_)`; fill → plain; `c = renderer_.createGPURenderState(info_)`, set, fill → red; `block->runPreDestroySteps()` again; `EXPECT_FALSE(c)`; fill → plain.
  13. `MovingTheRendererKeepsItsStates` — `a` set; `Renderer moved(std::move(renderer_))`; `EXPECT_TRUE(a)`; fill(moved) → red; `moved.reset()`; `EXPECT_FALSE(a)`; `SDL_SetError("unchanged"); a.reset(); EXPECT_STREQ(SDL_GetError(), "unchanged");`.
  14. `StateIsDroppedOnceSDLDestroysTheRenderer` — `a` set; `SDL_Renderer *raw = renderer_.release()` (`ASSERT_NE` nullptr); `SDL_DestroyRenderer(raw)`; `EXPECT_FALSE(a)`, `EXPECT_EQ(a.get(), nullptr)`; `float const value = 1.0f; EXPECT_FALSE(a.setFragmentUniforms(0, &value, sizeof(value))); EXPECT_STREQ(SDL_GetError(), "Parameter 'state' is invalid");` `SDL_SetError("unchanged"); a.reset(); EXPECT_STREQ(SDL_GetError(), "unchanged");` (the state's heap block leaks by design).
  15. `StateIsEmptyAfterQuit` — `a` set; `SDL_Quit()`; `EXPECT_FALSE(a)`; `SDL_SetError("unchanged"); a.reset(); EXPECT_STREQ(SDL_GetError(), "unchanged");`.
- T3 the whole executable passes as one process headless (`build/test/Release/Sdlx_GPURenderStateTest.exe --gtest_brief=1`), and with `SDL_VIDEO_DRIVER=windows`; `Sdlx_RendererTest.exe` and `Sdlx_TextureTest.exe` pass as one process headless.
- T4 expected counts after phase 1: `grep -cE '^TEST(_F)?\(' test/GPURenderStateTest.cpp` = 30; ctest total ≥ 1016; `-R '^GPURenderStateLifetime\.'` 15.

### Documentation (phase 2; apply byte-exact, keep CRLF line endings; no formatter)
#### DOC-C1 — `CLAUDE.md`, inside the bullet whose bold lead-in is "`GPURenderState` is for the 2D renderer:": replace the Old text by the New text (the bullet stays ONE line; nothing else in it changes)
Old:
```text
`SDL_DestroyGPURenderState` doesn't clear the state from its renderer, which then draws with freed memory, so callers must `setGPURenderState(GPURenderState())` first; the wrapper can't, because SDL can't report the current state.
```
New:
```text
`SDL_DestroyGPURenderState` doesn't clear the state from its renderer, which then draws with freed memory, and SDL can't report a renderer's current state, so Sdlx tracks it: a `GPURenderState` is constructed from a `Renderer const &` (its take-over constructor and `reset` take the renderer too), and a `detail::GPURenderStateRegistry` attached to the renderer's `ObjectState` records the live states by token and which one is current. A state destroyed while current is cleared first, `setGPURenderState` refuses another renderer's state, and a `Renderer` runs its pre-destroy steps before `SDL_DestroyRenderer` (as `Library` does before `SDL_Quit`), one of which destroys its live states, which then read as empty. A state whose renderer SDL destroyed (with its window, at `SDL_Quit`, or by a raw `SDL_DestroyRenderer`) reads as empty and is dropped, not destroyed, because `SDL_DestroyGPURenderState` reads its renderer; `release` stops the tracking and leaves the state current.
```
#### DOC-D1 — `DEVELOPMENT.md`: replace the 4-line entry (Old) by the 5 lines (New)
Old:
```text
- **GPURenderState** (`GPURenderState.h`): a move-only owner of an `SDL_GPURenderState`, a custom fragment shader
  for a GPU renderer (an `SDL_Renderer` using the "gpu" driver; `Renderer` has a constructor for one, and
  `createGPURenderState` and `setGPURenderState`). SDL doesn't clear a state from its renderer when it is destroyed,
  so clear it first.
```
New:
```text
- **GPURenderState** (`GPURenderState.h`): a move-only owner of an `SDL_GPURenderState`, a custom fragment shader
  for a GPU renderer (an `SDL_Renderer` using the "gpu" driver; `Renderer` has a constructor for one, and
  `createGPURenderState` and `setGPURenderState`). It is created from a `Renderer`, which tracks its states: a state
  destroyed while current is cleared from the renderer first, and the renderer destroys its remaining states before
  Sdlx destroys the renderer.
```
#### DOC-R1 — `README.md`, Status list: replace the 1-line entry (Old) by 3 lines (New)
Old:
```text
- An RAII wrapper for `SDL_GPURenderState` (`GPURenderState`), for custom fragment shaders with a GPU `Renderer`.
```
New:
```text
- An RAII wrapper for `SDL_GPURenderState` (`GPURenderState`), for custom fragment shaders with a GPU `Renderer`. A
  state destroyed while current is cleared from its renderer first, and a `Renderer` destroys its states before it is
  destroyed.
```
#### Expected after phase 2
- line counts (`tr -d '\r' < f | wc -l`): `README.md` 148 (was 146), `CLAUDE.md` 60 (unchanged), `DEVELOPMENT.md` 554 (was 553).
- lines over 120 columns (`tr -d '\r' < f | awk 'length > 120'`): `DEVELOPMENT.md` 1 and `README.md` 1, both pre-existing (DEVELOPMENT.md line 515, README.md line 3) — total stays 2.
- `CLAUDE.md`'s class list (line 5) already names `GPURenderState`; no other `CLAUDE.md`, `DEVELOPMENT.md` or `README.md` text changes.

## Constraints
- C++17, no extensions; MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic`, warnings as errors on both gates; every public header compiles on its own (`Sdlx_verify_interface_header_sets`); zero-warning Doxygen is a project rule (every new or changed public declaration documented).
- GATE RULE: `bash tools/build-and-test.sh` and `bash tools/check-linux.sh` always run in the FOREGROUND (never `run_in_background`), never concurrently with each other or with any other build. Steps that compile must not run concurrently with each other (chain them with `depends_on`); only steps that build nothing (documentation) may run beside a compiling step. If `check-linux.sh` hits the Bash tool's 600 s timeout, rerun it in the foreground; it resumes.
- `MSBUILDDISABLENODEREUSE=1` for every Windows build.
- the tree must build at the end of every step: the constructor/`reset` signature change lands in the same step as every call site (`include/Sdlx/Renderer.h` `createGPURenderState`, and the three rewrites in `test/GPURenderStateTest.cpp`, T0).
- no new files; `CMakeLists.txt`, `test/CMakeLists.txt`, `CMakePresets.json`, `tools/`, `Doxyfile.in`, CI workflows unchanged; `project(Sdlx VERSION 0.1.0 ...)` and `cmake_minimum_required(VERSION 3.24...4.5)` unchanged.
- files that may change in this milestone (outside `implementation-artifacts/`): `include/Sdlx/GPURenderState.h`, `src/GPURenderState.cpp`, `include/Sdlx/Renderer.h`, `src/Renderer.cpp`, `test/GPURenderStateTest.cpp`, `README.md`, `CLAUDE.md`, `DEVELOPMENT.md`. The kernel (`Lifetime.h`/`.cpp`), `Library`, `Window`, `Texture`, `GPUDevice`, `GPUShader`, `test/GPUTestShaders.h`, `test/RendererTest.cpp` and `test/LifetimeTest.cpp` are NOT changed.
- no existing test removed, renamed or weakened; the 15 existing tests in `test/GPURenderStateTest.cpp` keep their names.
- SDL tripwire failures, or SDL behavior that contradicts a test's expectation or the SDL facts above, are findings: stop and report them with evidence (`status: fail`), never weaken an assertion, add a skip, or work around them.
- behavior that runs only on a device that accepts DXIL (the `GPURenderStateLifetime` tests) is proven by running those tests headless on Windows in acceptance and requiring `skipped 0, failed 0, ran 15`; a skip there is a failure, not a pass.
- `DEVELOPMENT.md` never records progress, milestones, plans, or what is implemented or missing; its lines stay within 120 columns. `CLAUDE.md` bullets stay single lines.
- never run a formatter or auto-fixer on Markdown or CMake files; clang-format on the C++ files only, optional.
- git: commits only on the working branch through the pipeline; no push; no `sudo`; never edit anything under `build/` or fetched dependency sources.

## Assumptions
- The baseline is green at the starting commit (1001 tests on Windows with the `dummy` driver; `Sdlx_GPURenderStateTest.exe` ran 15/15 headless on Direct3D 12; the WSL gate passes), so a gate failure is a regression from this milestone.
- The pinned SDL is built with default parameter checks on (no `SDL_DISABLE_INVALID_PARAMS`), so the `Parameter '...' is invalid` strings in F2/F3/F6 are exact.
- The Windows host keeps a working Direct3D 12 device under the `dummy` driver that accepts DXIL; if that stops, the "ran 15" DoD item fails — a host problem to escalate, not a reason to weaken it.
- Two offscreen GPU renderers can share one `GPUDevice` (test 10); if SDL refuses, that is a finding to report with evidence.
- `SDL_Quit` with a live offscreen GPU renderer and a live `GPUDevice` (test 15) completes; the device leaks by design (Milestone 12). If it hangs or crashes, that is a finding.
- planner decision A1: tracking is attached state on the renderer's `ObjectState` (`detail::GPURenderStateRegistry`, contract G1) with a token per state, so it survives moving or borrowing either wrapper and never compares SDL addresses.
- planner decision A2: the take-over constructor and `reset` take `(Renderer const &, SDL_GPURenderState *)`, because SDL can't report a state's renderer (F1); the single-argument raw forms are removed (public API break, allowed). Taking over with an empty renderer leaves the state with the caller and sets `Parameter 'renderer' is invalid`.
- planner decision A3: "empties its render states" is implemented as one pre-destroy step per registry on the renderer's block; `Renderer::destroy` runs the block's steps before `SDL_DestroyRenderer`, and `Library`'s destructor already runs pending steps before `SDL_Quit`. `Renderer::release` runs none.
- planner decision A4: `setGPURenderState` refuses a state tracked by another renderer with `The GPU render state belongs to another renderer`, because SDL accepts it silently (F3) and the registry could not track it.
- planner decision A5: `GPURenderState::release` stops tracking and leaves the state current on the renderer (no SDL call), documented with `@warning`.
- planner decision A6: a state whose renderer SDL destroyed by another path (window destruction — including through `Window`'s destructor, which runs only window pre-destroy steps — video quit, `SDL_Quit`, a raw `SDL_DestroyRenderer`) is dropped: it reads as empty, makes no SDL call, and its small heap block leaks (planner-context: "a state whose renderer is already gone is dropped, not destroyed").
- planner decision A7: the lifetime tests use the DXIL red shader and therefore run only on Windows (Direct3D 12); WSL proves compilation and the non-device tests. No SPIR-V shader is added.

## Out of scope
- Other milestones' items; `Window` running its renderer's pre-destroy steps (so states of a renderer destroyed with its window are destroyed rather than dropped); a `GPURenderState::borrow`, `owns()` or `getRenderer()`; detecting raw `SDL_SetGPURenderState`/`SDL_DestroyGPURenderState` calls on `get()`; validating that the fragment shader belongs to the renderer's device or links with its shaders (a bad shader still fails silently at draw time); SPIR-V or MSL render-state test shaders; new SDL functions; coverage gates; `docs/sdl-exclusions.txt`.
- changing the kernel, `Library`, `Window`, `Texture`, `GPUDevice`, other GPU classes, the tools, `CMakePresets.json`, CI workflows, `Doxyfile.in`, the version; releases; pushing; clang-format, clang-tidy and Doxygen as gates.

## Definition of Done (project)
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
# The take-over constructor and reset take the renderer; no raw-renderer or single-argument raw forms remain
cmd: grep -q 'GPURenderState(Renderer const &renderer, SDL_GPURenderStateCreateInfo const &info);' include/Sdlx/GPURenderState.h && grep -q 'GPURenderState(Renderer const &renderer, SDL_GPURenderState \*state) noexcept;' include/Sdlx/GPURenderState.h && grep -q 'void reset(Renderer const &renderer, SDL_GPURenderState \*state) noexcept;' include/Sdlx/GPURenderState.h && ! grep -Eq 'GPURenderState\((SDL_Renderer|SDL_GPURenderState) \*|reset\(SDL_GPURenderState \*' include/Sdlx/GPURenderState.h include/Sdlx/Renderer.h
expect: exit 0
# The renderer's registry and the tracking hooks exist
cmd: grep -q 'struct GPURenderStateRegistry' include/Sdlx/GPURenderState.h && grep -q 'findGPURenderStateRegistry(ObjectState &rendererState) noexcept;' include/Sdlx/GPURenderState.h && grep -q 'friend class Renderer;' include/Sdlx/GPURenderState.h && grep -q 'bool Renderer::setGPURenderState(GPURenderState const &state)' src/Renderer.cpp && grep -q 'The GPU render state belongs to another renderer' src/Renderer.cpp && grep -q 'runPreDestroySteps()' src/Renderer.cpp && grep -q 'addPreDestroyStep' src/GPURenderState.cpp
expect: exit 0
# No SDL call receives the stored raw state
cmd: grep -E 'SDL_[A-Za-z]+\(state_[,)]' include/Sdlx/GPURenderState.h src/GPURenderState.cpp | wc -l
expect: 0
# The reversed warnings are gone
cmd: ! grep -Eq 'Clear the state|must be destroyed or released before this renderer|The renderer, the fragment shader' include/Sdlx/GPURenderState.h include/Sdlx/Renderer.h
expect: exit 0
# Every required lifetime test exists
cmd: ctest --test-dir build -C Release -N -R '^GPURenderStateLifetime\.(DestroyingTheCurrentStateClearsIt|DestroyingAnotherStateKeepsTheCurrentOne|DestroyingAFormerlyCurrentStateKeepsTheNewOne|MovedStateStaysCurrent|ResetClearsTheOldCurrentState|AdoptedStateIsTracked|AdoptingWithAnEmptyRendererLeavesTheStateToTheCaller|ReleaseLeavesTheStateCurrent|BorrowedRendererSharesTheTracking|SettingAStateOfAnotherRendererFails|RendererEmptiesItsStatesBeforeItIsDestroyed|PreDestroyStepsEmptyTheStates|MovingTheRendererKeepsItsStates|StateIsDroppedOnceSDLDestroysTheRenderer|StateIsEmptyAfterQuit)$' | tail -n 1
expect: Total Tests: 15
# The lifetime tests run headless on Windows (none skipped)
cmd: build/test/Release/Sdlx_GPURenderStateTest.exe --gtest_filter='GPURenderStateLifetime.*' | tr -d '\r' | awk '/^\[  SKIPPED \] .* ms\)$/{s++} /^\[       OK \] .* ms\)$/{k++} /^\[  FAILED  \] .* ms\)$/{f++} END{print "skipped " s+0 ", failed " f+0 ", ran " k+0}'
expect: skipped 0, failed 0, ran 15
# The affected executables pass as one process (headless; the render-state executable also with a real video driver)
cmd: build/test/Release/Sdlx_GPURenderStateTest.exe --gtest_brief=1 > /dev/null && SDL_VIDEO_DRIVER=windows build/test/Release/Sdlx_GPURenderStateTest.exe --gtest_brief=1 > /dev/null && build/test/Release/Sdlx_RendererTest.exe --gtest_brief=1 > /dev/null && build/test/Release/Sdlx_TextureTest.exe --gtest_brief=1 > /dev/null
expect: exit 0
# The render-state executable passes as one process on Vulkan in WSL (offscreen driver; needs the Linux gate's tree)
cmd: MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu -- env SDL_VIDEO_DRIVER=offscreen /home/john/sdlx-wsl/build/Sdlx-b7bddcd4/test/Sdlx_GPURenderStateTest --gtest_brief=1 </dev/null > /dev/null 2>&1
expect: exit 0
# The existing render-state tests are all still there
cmd: ctest --test-dir build -C Release -N -R '^GPURenderState(Test|WithRendererTest)\.' | tail -n 1
expect: Total Tests: 15
# No existing test was removed
cmd: f=test/GPURenderStateTest.cpp; comm -23 <(git show 949a50bb14d12c9e37fefa99532fa1c97262a53f:$f | grep -oE '^TEST(_F)?\([A-Za-z0-9_]+, *[A-Za-z0-9_]+\)' | sort) <(grep -oE '^TEST(_F)?\([A-Za-z0-9_]+, *[A-Za-z0-9_]+\)' $f | sort) | wc -l
expect: 0
# The test count grew as planned
cmd: echo $(grep -cE '^TEST(_F)?\(' test/GPURenderStateTest.cpp) $(ctest --test-dir build -C Release -N | tail -n 1 | awk '{print ($3 >= 1016) ? "ok" : "too few: " $3}')
expect: 30 ok
# Documentation updated, reversed rules gone
cmd: grep -qF 'so Sdlx tracks it: a `GPURenderState` is constructed from a `Renderer const &`' CLAUDE.md && grep -qF 'and is dropped, not destroyed, because `SDL_DestroyGPURenderState` reads its renderer' CLAUDE.md && grep -qF 'It is created from a `Renderer`, which tracks its states: a state' DEVELOPMENT.md && ! grep -qF 'so clear it first.' DEVELOPMENT.md && grep -qF 'state destroyed while current is cleared from its renderer first, and a `Renderer` destroys its states before it is' README.md
expect: exit 0
# Documentation line counts
cmd: echo $(for f in README.md CLAUDE.md DEVELOPMENT.md; do tr -d '\r' < $f | wc -l; done)
expect: 148 60 554
# Documentation lines stay within 120 columns (2 pre-existing long lines)
cmd: for f in DEVELOPMENT.md README.md; do tr -d '\r' < $f | awk 'length > 120'; done | wc -l
expect: 2
# Only the milestone's files changed outside the artifacts
cmd: git diff --name-only 949a50bb14d12c9e37fefa99532fa1c97262a53f HEAD -- . ':(exclude)implementation-artifacts' | grep -vxE 'include/Sdlx/(GPURenderState|Renderer)\.h|src/(GPURenderState|Renderer)\.cpp|test/GPURenderStateTest\.cpp|README\.md|CLAUDE\.md|DEVELOPMENT\.md' | wc -l
expect: 0
# The version is unchanged
cmd: grep -c 'VERSION 0.1.0' CMakeLists.txt
expect: 1
```
