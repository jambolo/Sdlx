# implementation-m12 — Brief

## Goal
Milestone 12 (Retrofit GPUDevice and GPU resources, design reference item 1.4 part 1 of 3) of the Sdlx implementation project: make it impossible to use or release a GPU resource after its device is gone. `GPUDevice` becomes a copyable Sdlx share (`detail::Shared<SDL_GPUDevice>`) that holds the video subsystem and makes no destroy call after `SDL_Quit`, plus a borrowed form (`GPUDevice::borrow`, `owns()`). The seven resources (`GPUTexture`, `GPUBuffer`, `GPUTransferBuffer`, `GPUSampler`, `GPUShader`, `GPUGraphicsPipeline`, `GPUComputePipeline`), `GPUFence` and (planner decision A1) `GPUCommandBuffer` are constructed from a `GPUDevice const &`, keep a copy (share) of it, and `getDevice()` returns a `GPUDevice`. `GPUDevice`'s fence functions take `GPUFence`s. `claimWindow` refuses a window that is not alive and registers a pre-destroy step on the window that releases the claim. A GPU `Renderer` keeps a share of the `GPUDevice` it was given, and `Renderer::getGPUDevice` returns a `GPUDevice`. Why: SDL only null-checks device arguments and `SDL_DestroyGPUDevice` frees nothing the application did not release, so today any release, submit or claim release after the device is destroyed uses freed memory; and video quit unloads the Vulkan loader that a Vulkan device destroy calls through.

## Context

### Repository
- product: Sdlx, a C++17 static library wrapping SDL3 (namespace `Sdlx`). Primary checkout: `C:/Users/John/Projects/Sdlx` (Git Bash `/c/Users/John/Projects/Sdlx`; WSL `/mnt/c/Users/John/Projects/Sdlx`).
- working branch: `milestone/12-retrofit-gpu-device`, starting commit `bde76e796ed43ad97dbc3903239964672cf85919`. Integration branch `develop`; remote default `master`. Nothing is pushed.
- layout: `include/Sdlx/*.h` public headers (one class per header); `src/*.cpp` (one per header); `test/*.cpp` (each file becomes its own executable `Sdlx_<filename>`; `test/CMakeLists.txt` globs `*.cpp` WITHOUT `CONFIGURE_DEPENDS` and is NOT edited); `test/GPUTestShaders.h` (shared test shaders: DXBC, DXIL, MSL only — no SPIR-V); `tools/` (`build-and-test.sh`, `check-linux.sh`, `SdlCoverage.cmake`); `docs/`; `implementation-artifacts/` (pipeline artifacts); `CMakeLists.txt`; `CMakePresets.json`; `CLAUDE.md`; `DEVELOPMENT.md`; `README.md`.
- this milestone adds NO file. Every test goes into an existing `test/*.cpp` (a new `test/*.cpp` would not be seen by an already-configured tree). `CMakeLists.txt` and `test/CMakeLists.txt` are NOT changed.
- private include path `include/Sdlx` (library sources and public headers include siblings by bare name: `#include "GPUDevice.h"`); public include path `include` (tests: `#include <Sdlx/GPUDevice.h>`).
- at the start (`ctest --test-dir build -C Release -N`, primary `build/` configured with preset `ci`, read at seeding): `Total Tests: 908`; `-R '^GPU'` 214; `-R '^GPUDevice'` 19 (suites `GPUDeviceTest` 5, `GPUDeviceWithDeviceTest` 14); `-R '^GPUDeviceLifetime'` 0; `-R '^GPUResourceLifetime'` 0; `-R '^GPURenderState'` 15; `-R '^Renderer'` 56; `-R '^LifetimeSdlBehavior'` 46. `TEST`/`TEST_F` count per file: GPUBufferTest 16, GPUCommandBufferTest 18, GPUComputePassTest 11, GPUComputePipelineTest 16, GPUCopyPassTest 13, GPUDeviceTest 19, GPUFenceTest 13, GPUGraphicsPipelineTest 16, GPURenderPassTest 13, GPURenderStateTest 15, GPUSamplerTest 15, GPUShaderTest 15, GPUTextureTest 17, GPUTransferBufferTest 17, RendererTest 56.

### Where the GPU tests run (checked at seeding — this decides how the new behavior gets real coverage)
- Windows, headless (the `tools/build-and-test.sh` gate, `dummy` video driver): every GPU test RUNS on Direct3D 12 (e.g. `Sdlx_GPUDeviceTest.exe` 19 ran, 0 skipped; `Sdlx_GPURenderStateTest.exe` 15 ran). This contradicts the Milestone 6-10 note that they skipped; the DoD counts "ran" so a regression to skipping is caught.
- Windows with `SDL_VIDEO_DRIVER=windows` set (the environment variable beats the tests' `SDL_HINT_VIDEO_DRIVER` hint; windows are created hidden): every existing GPU executable passes (GPUDevice, GPUTexture, GPUBuffer, GPUTransferBuffer, GPUSampler, GPUShader, GPUGraphicsPipeline, GPUComputePipeline, GPUFence, GPUCommandBuffer, GPURenderState: 0 skipped, 0 failed).
- WSL Ubuntu (the `tools/check-linux.sh` gate, `dummy` driver, console build of SDL with only the Vulkan GPU backend): every test that needs a device SKIPS (`No GPU driver is available: No supported SDL_GPU backend found!` / `The GPU device could not be created`).
- WSL with `SDL_VIDEO_DRIVER=offscreen`: the Vulkan backend works on lavapipe; GPUDevice, GPUTexture, GPUBuffer, GPUTransferBuffer, GPUSampler, GPUFence, GPUCommandBuffer, GPUCopyPass tests all RUN (0 skipped); the shader, pipeline, render-state and some pass tests skip (the test shaders are DXBC/DXIL/MSL; Vulkan takes SPIR-V).
- Claiming a window (`SDL_ClaimWindowForGPUDevice`), probe program at seeding: dummy driver + Direct3D 12 → fails, with an EMPTY `SDL_GetError()`; `windows` driver + Direct3D 12 on a hidden window → succeeds, and a swapchain texture is acquired; `offscreen` driver + Vulkan in WSL → succeeds (headless surface; `SDL_AcquireGPUSwapchainTexture` returns true with a NULL texture). Releasing an already-released window is silent on both.
- Consequence: the claim tests skip in both plain gates and are proven by two extra DoD runs: `SDL_VIDEO_DRIVER=windows build/test/Release/Sdlx_GPUDeviceTest.exe` on Windows and the WSL `SDL_VIDEO_DRIVER=offscreen` run of the WSL build tree's executables (commands below). Lifetime tests that need no shader run in all three device-capable modes.
- WSL build tree of the primary checkout (refreshed by `bash tools/check-linux.sh`): `/home/john/sdlx-wsl/build/Sdlx-b7bddcd4` (key = basename + first 8 hex of md5 of `/mnt/c/Users/John/Projects/Sdlx`); executables `/home/john/sdlx-wsl/build/Sdlx-b7bddcd4/test/Sdlx_<Name>Test`.

### Files and their state at the starting commit (line numbers read at `bde76e7`; every edit shifts them — locate by quoted text)
- `include/Sdlx/GPUDevice.h` (359 lines): includes `"GPUBuffer.h"`, `"GPUCommandBuffer.h"`, `"GPUComputePipeline.h"`, `"GPUGraphicsPipeline.h"`, `"GPUSampler.h"`, `"GPUShader.h"`, `"GPUTexture.h"`, `"GPUTransferBuffer.h"`, `"Properties.h"`, `"Window.h"`, `<SDL3/SDL.h>` — this is the header cycle that forced resources to take a raw device. Class doc (~19-33) says move-only and has two `@warning`s reversed by this milestone: `Release every resource created by the device ... before the device is destroyed...` and `A window claimed by the device (see claimWindow) must be released from it, or the device destroyed, before the window is destroyed...`. Inline creating constructors `GPUDevice(SDL_GPUShaderFormat formats, bool debugMode, char const *name = nullptr) : device_(SDL_CreateGPUDevice(formats, debugMode, name))` (~46, doc `@note The SDL video subsystem must be initialized...`) and `explicit GPUDevice(Properties const &props)` (~56); adopting `explicit GPUDevice(SDL_GPUDevice *device = nullptr) noexcept` (~62); `~GPUDevice() { destroy(device_); }`; `GPUDevice(GPUDevice const &) = delete;` and copy-assign deleted (~67-68); move ctor/assign; `get`, `release`, `reset`, `swap`, friend `swap`, `operator bool`. Group Drivers (static `getNumDrivers`, `getDriverName`, `supportsShaderFormats`, `supportsProperties` — unchanged). Group Device values (`getDriver`, `getShaderFormats`, `getProperties` returns `Properties::borrow(SDL_GetGPUDeviceProperties(device_))`, `textureSupportsFormat`, `textureSupportsSampleCount`) — each passes `device_`. Group Windows: `bool claimWindow(Window const &window) { return SDL_ClaimWindowForGPUDevice(device_, window.get()); }` (~185), `void releaseWindow(Window const &window)` (~190), `windowSupportsSwapchainComposition`, `windowSupportsPresentMode`, `setSwapchainParameters`, `getSwapchainTextureFormat`, `waitForSwapchain`, `setAllowedFramesInFlight`. Group Resources (~244-312): inline `[[nodiscard]] GPUBuffer createBuffer(SDL_GPUBufferCreateInfo const &info) const { return GPUBuffer(device_, info); }` and likewise `createTransferBuffer`, `createSampler`, `createShader`, `createComputePipeline`, `createGraphicsPipeline`, `createTexture`, each with `@warning The ... must be destroyed or released before this device.` Group Commands and synchronization: `[[nodiscard]] GPUCommandBuffer acquireCommandBuffer() { return GPUCommandBuffer(device_); }` (~325), `bool waitForIdle()`, `bool waitForFences(bool waitAll, SDL_GPUFence *const *fences, Uint32 count)` (~335), `bool queryFence(SDL_GPUFence *fence) const` (~343), `void releaseFence(SDL_GPUFence *fence)` (~348). Private `static void destroy(SDL_GPUDevice *device) noexcept;` and `SDL_GPUDevice *device_ = nullptr;`.
- `src/GPUDevice.cpp` (46 lines): move-assign `reset(other.release())`, `release`, `reset` (`if (device != device_)`), `swap`, `destroy` (never `SDL_DestroyGPUDevice(nullptr)`).
- The seven resource headers have one shape (shown for `GPUTexture`; `X` = `Texture`, `Buffer`, `TransferBuffer`, `Sampler`, `Shader`, `GraphicsPipeline`, `ComputePipeline`; raw type `SDL_GPUX`, info type `SDL_GPUXCreateInfo`; member names `texture_`, `buffer_`, `transferBuffer_`, `sampler_`, `shader_`, `pipeline_`, `pipeline_`): include only `<SDL3/SDL.h>`; class doc `@warning The device must outlive the GPUX. Destroy or release every GPUX before the GPUDevice.` (reversed); `GPUX(SDL_GPUDevice *device, SDL_GPUXCreateInfo const &info);` (creating, in .cpp); `GPUX(SDL_GPUDevice *device, SDL_GPUX *x, SDL_GPUXCreateInfo const &info = {}) noexcept;` (adopting); `GPUX() noexcept : info_{} {}`; `~GPUX() { destroy(device_, x_); }`; copy deleted; move ctor/assign; `SDL_GPUX *get() const noexcept { return x_; }`; `SDL_GPUDevice *getDevice() const noexcept { return device_; }`; `SDL_GPUXCreateInfo const &getInfo() const noexcept { return info_; }`; `release()`; `void reset(SDL_GPUDevice *device = nullptr, SDL_GPUX *x = nullptr, SDL_GPUXCreateInfo const &info = {}) noexcept;`; `swap`; friend `swap`; `operator bool` (`x_ != nullptr`); private `static void destroy(SDL_GPUDevice *device, SDL_GPUX *x) noexcept;` (`if (x != nullptr) SDL_ReleaseGPUX(device, x);`); members `SDL_GPUDevice *device_ = nullptr; SDL_GPUX *x_ = nullptr; SDL_GPUXCreateInfo info_;`. Sources: an anonymous-namespace `withoutProperties(info)` (zeroes `props`; `GPUShader`, `GPUGraphicsPipeline`, `GPUComputePipeline` also clear the pointers in the info — keep exactly), creating ctor clears device and info on failure, adopting ctor keeps device only for a non-null resource, move-assign `release` + `reset`, `reset` acts only `if (x != x_)`. Extras: `GPUTexture::setName(char const *)` and `GPUBuffer::setName` (call `SDL_SetGPUXName(device_, x_, name)` if owned); `GPUTexture::generateMipmaps(SDL_GPUCommandBuffer *commandBuffer)` (inline, `SDL_GenerateMipmapsForGPUTexture(commandBuffer, texture_)`; its parameter changes in Milestone 13, not here); `GPUTransferBuffer` has nested `class Map` (private ctor `Map(SDL_GPUDevice *device, SDL_GPUTransferBuffer *transferBuffer, Uint32 size, bool cycle)`, members `SDL_GPUDevice *device_`, `SDL_GPUTransferBuffer *transferBuffer_`, `void *data_`, `Uint32 size_`; destructor unmaps) and `[[nodiscard]] Map map(bool cycle) & { return Map(device_, transferBuffer_, info_.size, cycle); }`, `Map map(bool cycle) && = delete;`.
- `include/Sdlx/GPUFence.h` (107 lines) / `src/GPUFence.cpp` (71): adopting only, inline `GPUFence(SDL_GPUDevice *device, SDL_GPUFence *fence) noexcept`; `GPUFence() noexcept = default;`; `getDevice()` raw; `reset(SDL_GPUDevice *device = nullptr, SDL_GPUFence *fence = nullptr)`; `bool query() const { return fence_ != nullptr && SDL_QueryGPUFence(device_, fence_); }`; `bool wait() const;` (empty → `SDL_InvalidParamError("fence")`, else `SDL_WaitForGPUFences(device_, true, fences, 1)`, comment `// SDL_WaitForGPUFences checks the device and the array, but not the fences in it, so a missing fence is reported here.`); members `SDL_GPUDevice *device_`, `SDL_GPUFence *fence_`.
- `include/Sdlx/GPUCommandBuffer.h` (262 lines) / `src/GPUCommandBuffer.cpp` (124): includes `"GPUComputePass.h"`, `"GPUCopyPass.h"`, `"GPUFence.h"`, `"GPURenderPass.h"`, `"Window.h"`. `explicit GPUCommandBuffer(SDL_GPUDevice *device);` (acquires); take-over `GPUCommandBuffer(SDL_GPUDevice *device, SDL_GPUCommandBuffer *commandBuffer) noexcept`; destructor `finish(commandBuffer_, swapchainAcquired_)` (cancel, or submit if a swapchain texture was acquired); `getDevice()` raw; `release()`; `reset(SDL_GPUDevice *device = nullptr, SDL_GPUCommandBuffer *commandBuffer = nullptr)`; `submit()` = `SDL_SubmitGPUCommandBuffer(release())`; `submitAndAcquireFence()` copies `device_` then `GPUFence(device, SDL_SubmitGPUCommandBufferAndAcquireFence(release()))`; `cancel()`; `beginRenderPass`/`beginCopyPass`/`beginComputePass` pass `commandBuffer_`; push-uniform, `blit`, debug-label functions pass `commandBuffer_`; `acquireSwapchainTexture`/`waitAndAcquireSwapchainTexture(Window const &, SDL_GPUTexture *&, Uint32 *, Uint32 *)`. Class doc `@warning The device must outlive a pending GPUCommandBuffer...` (reversed). Members `SDL_GPUDevice *device_`, `SDL_GPUCommandBuffer *commandBuffer_`, `bool swapchainAcquired_`.
- Pass headers `GPURenderPass.h` and `GPUComputePass.h` include `"GPUBuffer.h"` and the pipeline header and have inline functions taking `GPUBuffer const &` / pipeline `const &` that call `.get()`; `GPUCopyPass.h` uses SDL structs. Passes are NOT changed in this milestone.
- `include/Sdlx/GPURenderState.h`: includes only `<SDL3/SDL.h>`; not changed (Milestone 14).
- `include/Sdlx/Renderer.h` (787 lines) / `src/Renderer.cpp` (225): `#include "GPUDevice.h"` and `"GPURenderState.h"`. Ctor `Renderer(GPUDevice const &device, Window const &window);` (~80; doc `@warning A device given here must outlive the renderer.` — reversed) defined as `adopt(SDL_CreateGPURenderer(device.get(), window.get()), Surface());`. `SDL_GPUDevice *getGPUDevice() const { return SDL_GetGPURendererDevice(get()); }` (~210, doc `@note The returned pointer is borrowed...`). Private: `Renderer(SDL_Renderer *, std::shared_ptr<detail::ObjectState>, detail::SubsystemHold, Surface, bool owner) noexcept`, `void adopt(SDL_Renderer *, Surface const &) noexcept`, `void destroy() noexcept` (owner → `SDL_DestroyRenderer(get())`, or the window-destroyed leftover; then `renderer_ = nullptr; state_.reset(); owner_ = false; surface_.reset(); hold_.reset();`), `release()` clears the same members, move ctor/`swap` handle `renderer_`, `state_`, `hold_`, `surface_`, `owner_`.
- Tests (GoogleTest): each `test/GPU<X>Test.cpp` has `TEST(GPU<X>Test, ...)` tests without a device and a fixture `GPU<X>WithDeviceTest` (anonymous namespace; `SetUp`: `SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy")`, raw `SDL_InitSubSystem(SDL_INIT_VIDEO)` or `GTEST_SKIP`, `GPUDevice::supportsShaderFormats` / `GPUDevice(ALL_FORMATS, false)` or `GTEST_SKIP`, shader-format skip for shader/pipeline files; `TearDown`: wrappers reset, `device_.reset()`, raw `SDL_QuitSubSystem(SDL_INIT_VIDEO)`). They build resources with `device_.get()` (e.g. `GPUBuffer b(device_.get(), info)`), compare `b.getDevice()` with `device_.get()` / `nullptr`, release with `SDL_GPUDevice *device = b.getDevice(); ... SDL_ReleaseGPUBuffer(device, raw)`, and assert move-only shape with `static_assert`s. `test/GPUDeviceTest.cpp` (275 lines) includes only `<Sdlx/GPUDevice.h>` (+ gtest, `<cstring>`, `<type_traits>`, `<utility>`), has `static_assert(!std::is_copy_constructible_v<GPUDevice>, ...)` and `!std::is_copy_assignable_v` (~16-17, reversed), `TEST(GPUDeviceTest, CreatingWithoutVideoFails)` (~82; asserts video is down, `supportsShaderFormats` false, `GPUDevice d(ALL_FORMATS, false)` empty — reversed: the device now initializes video itself), and `GPUDeviceWithDeviceTest.CommandBufferAndFence` (~195; uses a raw fence with `waitForFences(true, &fence, 1)`, `queryFence(fence)`, `releaseFence(fence)` — rewritten to wrappers). `test/GPURenderStateTest.cpp`: `TEST(GPURenderStateTest, ASoftwareRendererHasNoGPUDevice)` (~184, `EXPECT_EQ(renderer.getGPUDevice(), nullptr);`), fixture `GPURenderStateWithRendererTest` (`renderer_ = Renderer(device_, Window());` `ASSERT_EQ(renderer_.getGPUDevice(), device_.get());` `redShader_ = GPUShader(renderer_.getGPUDevice(), fragmentInfo);`). `test/LifetimeTest.cpp` (1724 lines): SDL-behavior tripwires (raw SDL calls only) and kernel tests; suites `LifetimeSdlBehavior{Properties,Quit,Render,Subsystem,Surface,SurfaceWindow,Window,WindowInit}`, `Lifetime{ObjectState,ObjectStateVideo,PendingPreDestroy,Session,Share,SubsystemHold,SubsystemHoldExit,SubsystemHoldVideo}`; each tripwire has a one-line `// Answer: ...` comment above it.
- Some test files call `device_.createX(...)`/`device_.acquireCommandBuffer()` while including only `<Sdlx/GPUDevice.h>` for that class; once `GPUDevice.h` stops including the resource headers (phase 1) they must include the header of every class they use (`<Sdlx/GPUCommandBuffer.h>`, `<Sdlx/GPUFence.h>`, `<Sdlx/GPUTexture.h>`, ...). Fix by adding includes only.

### Commands (Git Bash, from a checkout or worktree root)
- Windows gate: `MSBUILDDISABLENODEREUSE=1 bash tools/build-and-test.sh [<build-dir>]` — configures the tree with preset `ci` only if its cache lacks the CI settings, builds Release (warnings as errors), builds `Sdlx_verify_interface_header_sets` (every public header compiles on its own), runs every test with `ctest --output-on-failure --no-tests=error`. Exit 0 only if all pass. Default build dir: the checkout's `build/`.
- Linux gate: `bash tools/check-linux.sh` — builds and tests the checkout containing the script inside WSL distro `Ubuntu` (preset `ci-linux`, headless, g++ 11.4 with `-Wall -Wextra -Wpedantic` as errors; build tree `~/sdlx-wsl/build/<checkout name>-<hash>`, dependency cache `~/sdlx-wsl/deps`). Exit 0 only if build, header verification and tests pass. GPU device tests SKIP there.
- GATE RULE (supervisor and workers): every run of `tools/build-and-test.sh` or `tools/check-linux.sh`, and every compile, runs in the FOREGROUND — never `run_in_background` — and no two builds ever run at the same time (finish one, then start the next; the Windows and Linux gates one after the other). Claude Code kills idle background shells under host memory pressure, which has killed gate runs in earlier milestones.
- real-driver GPU run on Windows (runs an existing executable; not a build): `SDL_VIDEO_DRIVER=windows <tree>/test/Release/Sdlx_GPUDeviceTest.exe` — the claim tests run against hidden real windows instead of skipping. Count: `SDL_VIDEO_DRIVER=windows <tree>/test/Release/Sdlx_GPUDeviceTest.exe --gtest_filter='GPUDeviceLifetime.*' | awk '/^\[  SKIPPED \]/{s++} /^\[       OK \]/{k++} /^\[  FAILED  \]/{f++} END{print "skipped " s+0 ", failed " f+0 ", ran " k+0}'`.
- Vulkan run in WSL (primary checkout only, after `bash tools/check-linux.sh` refreshed its tree; not a build): `MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu -- env SDL_VIDEO_DRIVER=offscreen /home/john/sdlx-wsl/build/Sdlx-b7bddcd4/test/Sdlx_GPUDeviceTest '--gtest_filter=GPU*Lifetime*:LifetimeSdlBehaviorGPU.*' </dev/null` (no shell variables inside the WSL part; `$t` in a Git Bash loop around it is fine).
- worker build tree (a worktree has no build tree). Full form: `MSBUILDDISABLENODEREUSE=1 bash tools/build-and-test.sh C:/Users/John/sb/m12-<step id>` (reuses the primary checkout's `build/_deps` sources, no network; compiles SDL3 from source — minutes — then all tests). Targeted form, cheaper, run from the worktree root:
  ```sh
  B=C:/Users/John/sb/m12-<step id>
  D=C:/Users/John/Projects/Sdlx/build/_deps
  cmake --preset ci -B "$B" -DFETCHCONTENT_SOURCE_DIR_SDL3=$D/sdl3-src -DFETCHCONTENT_SOURCE_DIR_SDL3_IMAGE=$D/sdl3_image-src -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=$D/googletest-src
  MSBUILDDISABLENODEREUSE=1 cmake --build "$B" --config Release --parallel 8 --target Sdlx_GPUDeviceTest
  MSBUILDDISABLENODEREUSE=1 cmake --build "$B" --config Release --parallel 8 --target Sdlx_verify_interface_header_sets
  ctest --test-dir "$B" -C Release -R '^GPU' --output-on-failure --no-tests=error
  "$B/test/Release/Sdlx_GPUDeviceTest.exe" --gtest_brief=1
  SDL_VIDEO_DRIVER=windows "$B/test/Release/Sdlx_GPUDeviceTest.exe" --gtest_brief=1
  ```
  `cmake --preset` must run with the worktree root as current directory. Targets are `Sdlx_<Name>Test` (`Sdlx_GPUTextureTest`, `Sdlx_GPURenderStateTest`, `Sdlx_LifetimeTest`, `Sdlx_RendererTest`, ...). An existing tree is reused by re-running only the build/test lines. Finish with the full form (all tests) before reporting `pass`.
- one test: `ctest --test-dir <tree> -C Release -R '^Suite\.Name$'`, or `<tree>/test/Release/Sdlx_<Name>Test.exe --gtest_filter=Suite.Name`.
- whole executable as ONE process (its tests share one process; this must also pass): `<tree>/test/Release/Sdlx_<Name>Test.exe --gtest_brief=1`.
- clang-format (Microsoft style, 120 columns, `.clang-format`) is not on PATH; optional, C++ files only: `"/c/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/x64/bin/clang-format.exe" -i <file>`. Never run it (or any formatter) on Markdown or CMake files.
- Doxygen 1.18.0 is on PATH; not a gate, but every new or changed declaration in a public header must be documented (zero warnings is a project rule CI checks at project end).

### Host environment
- Windows 11, Git Bash; 16 cores, 15.7 GB RAM (often ~5 GB free); WSL2 `Ubuntu` 22.04. `core.autocrlf=true` (working-tree text files are CRLF; git normalizes on commit); `.gitattributes` forces LF only for `*.sh`.
- memory hazard: two compile-heavy processes at once exhaust memory, and Claude Code kills the run including background shells. At most one compile-heavy process on the machine at a time; `MSBUILDDISABLENODEREUSE=1` for every Windows build.
- worker worktrees: `C:/Users/John/Projects/worktrees/implementation-m12-<step id>`; worker build trees: `C:/Users/John/sb/m12-<step id>` (short path outside the worktree; a long path breaks the SDL3_image clone). Never write under the primary checkout's `build/` from a worker.
- calling WSL from Git Bash: prefix `MSYS_NO_PATHCONV=1` and either run a script file (`wsl.exe -d Ubuntu -- bash <path>`) or pass a literal command with no shell variables (as the Vulkan run above); an inline `bash -lc '...$var...'` loses its variables.
- the environment variable `SDL_VIDEO_DRIVER` is unset on both hosts except where a command sets it.

### Conventions (from CLAUDE.md and the project plan, restated: workers do not see them)
- file convention: class `X` lives in `include/Sdlx/X.h`, `src/X.cpp`, `test/XTest.cpp`.
- every public header compiles on its own (`Sdlx_verify_interface_header_sets`): it includes everything it uses. After phase 1, `GPUDevice.h` includes `"Lifetime.h"`, `"Properties.h"`, `"Window.h"`, `<SDL3/SDL.h>`, `<memory>` and NO `GPU*.h` header; it forward-declares `class GPUBuffer; class GPUCommandBuffer; class GPUComputePipeline; class GPUFence; class GPUGraphicsPipeline; class GPUSampler; class GPUShader; class GPUTexture; class GPUTransferBuffer;`. After phase 2, every resource header, `GPUFence.h` and `GPUCommandBuffer.h` include `"GPUDevice.h"` (they hold a `GPUDevice` by value).
- warnings: MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic` with warnings as errors on both gates (unused parameters/variables, sign compares, shadowing, missing field initializers, a stray `;` at namespace scope, an ignored `[[nodiscard]]` result all fail the build — tests keep the results of `GPUDevice::borrow`, `createX`, `acquireCommandBuffer`, `submitAndAcquireFence` in variables). C++17, no extensions.
- layout: `#pragma once`; Microsoft brace style (braces on their own lines), 4-space indent, access specifiers indented 2 (`  public:`), 120 columns. Keep the look of the existing GPU headers; `Window.h`/`Renderer.h` are the model for an owner with a hold and a borrowed form.
- naming: types PascalCase; functions and member functions camelCase; member variables camelCase with `_` suffix (`device_`, `shared_`, `hold_`), never `m_`; file-scope variables `g_` prefix; function- and class-scope statics `s_` prefix; `constexpr` constants, macros and enum values UPPER_SNAKE_CASE; a runtime `const` follows the variable rules.
- Doxygen: every declaration in a public header gets a `//!` comment; every parameter `@param` (style `//! @param<TAB>name<TAB>description`), `@return` where the existing style uses it; private members documented with `//!<`. `@warning` only for rules that cannot be enforced: raw pointers from `get()`/`release()`/adopting constructors/`borrow`, destruction that bypasses Sdlx (a raw `SDL_DestroyGPUDevice`/`SDL_ReleaseGPU...`/`SDL_DestroyWindow`, a raw `SDL_QuitSubSystem`), releasing the last video hold, what a borrowed handle cannot detect, thread rules. Remove every `@warning` this milestone makes untrue (device must outlive / release resources first / release a claimed window before destroying it).
- errors: no exceptions cross the API. A failed constructor or factory leaves an empty object; functions return SDL's `bool` or a sentinel; the reason is in `SDL_GetError()`. SDL's message must survive letting go of a hold after a failed create: `char buffer[512]; SDL_strlcpy(buffer, SDL_GetError(), sizeof(buffer)); hold.reset(); SDL_SetError("%s", buffer);` (exactly as `src/Window.cpp` does).
- standard owner members: `explicit` adopting constructor from the raw handle, `get()`, `release()`, `reset()`, `swap()` (+ friend `swap`), `explicit operator bool`, no implicit conversion to the raw handle; `static X borrow(raw)` with `owns()` where a borrowed form exists. Constructors take the parent's wrapper (`X(GPUDevice const &, ...)`), never its raw pointer; only adopting constructors and `borrow` take a raw handle, and it is the object's own. No wrapper stores a raw pointer to another wrapped object.
- kernel rule 8: every member function reaches SDL through `get()` (or a local copy of it), never through the stored raw member. SDL calls that crash on `nullptr` get a guard; a destroy/release is never called with `nullptr` (it would overwrite `SDL_GetError`).
- SDL3 only; never SDL 1.2/2 names.
- tests: headless, no shown window (always `SDL_WINDOW_HIDDEN`), no hardware; `GTEST_SKIP() << reason` when a capability is missing. GPU tests set `SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy")` before any video init; committed tests never name the `windows` or `offscreen` driver (the DoD runs set them through the environment). Hints are reset by `SDL_Quit`, so set the hint again in every `SetUp`. Lifetime tests live in fixture suites named `GPUDeviceLifetime` (in `test/GPUDeviceTest.cpp`) and `GPUResourceLifetime` (one fixture class per resource test file, anonymous namespace) whose `TearDown` resets the fixture's own wrappers then calls `SDL_Quit()`, so each executable also passes as one process. `TEST` and `TEST_F` cannot share a suite name. No existing test is weakened or deleted; a test whose subject's API changed is rewritten to the new API (same assertions, new types); the one sanctioned rename is `GPUDeviceTest.CreatingWithoutVideoFails` → `GPUDeviceTest.CreatingInitializesVideo` (T0 below).
- "No SDL call" is checked with `SDL_SetError("unchanged");` before and `EXPECT_STREQ(SDL_GetError(), "unchanged");` after. A wrong `SDL_ReleaseGPU...`/`SDL_DestroyGPUDevice` with an empty device would set `Invalid GPU device`.
- "Device still alive / destroyed" is observed with a borrowed handle: `GPUDevice observer = GPUDevice::borrow(device_.get());` — it reads as empty exactly when SDL destroys the device (G3).
- C++ traps: `GPUTexture t(GPUDevice());` is a function declaration (most vexing parse); use braces or a named variable. Do not compare a `GPUDevice` with `==` (no operator); compare `.get()`.
- SDL trap (Milestone 9): `SDL_Quit` with a live software renderer in a process where video was never initialized leaves the renderer in SDL's list, and the next video quit spins forever in `SDL_QuitRender`. GPU tests always have video up (the device holds it); a test that makes a software renderer (e.g. `ASoftwareRendererHasNoGPUDevice`) must not be followed by `SDL_Quit` while that renderer lives with video never initialized.

### Kernel and wrapper API used (read the headers for exact code; none of these files is changed)
- `include/Sdlx/Lifetime.h` (namespace `Sdlx::detail`): `std::uint64_t currentSession() noexcept`; `bool isCurrentSession(std::uint64_t) noexcept` (no SDL call; false once `SDL_Quit` ran). `std::shared_ptr<ObjectState> getObjectState(SDL_PropertiesID props) noexcept` — the one state block of an SDL object, created on first use under property `STATE_PROPERTY` with a cleanup; `nullptr` on failure. `ObjectState`: `bool alive() const noexcept` (false once the properties are destroyed or the session changed), `attach(void const *key, std::shared_ptr<void>)`, `attached(key)`, `detach(key)`, `std::uint64_t addPreDestroyStep(std::function<void()>)` (0 on failure), `bool removePreDestroyStep(std::uint64_t)`, `void runPreDestroySteps()` (removes every step; runs them newest first only if alive). `class SubsystemHold`: `SubsystemHold() noexcept` (empty, no SDL call); `explicit SubsystemHold(SDL_InitFlags)` (one shared `SDL_InitSubSystem` per flag per session; adds one count over a raw init; empty on failure with the reason in `SDL_GetError`); copy/move (move empties the source), `explicit operator bool` (false if empty or stale), `reset()`, `swap()`; the last hold quits the subsystem, skipped after a session change. `template <typename T> class Shared`: `Shared(T *object, Destroy destroy) noexcept` with `using Destroy = void(SDLCALL *)(T *);` (`nullptr` → empty, no call; session 0 or out of memory → calls `destroy(object)` and is empty); copy (count +1, noexcept), move (source empty), copy/move assign; `T *get() const noexcept` (`nullptr` if empty or the session changed); `explicit operator bool`; `T *release() noexcept` (disowns the object for EVERY copy — none will destroy it — empties this copy, returns the object or `nullptr` if stale); `reset()`; `swap()`; `useCount()`; the last copy calls `destroy` unless released or the session changed.
- `include/Sdlx/Window.h` (Milestone 8): `Window(char const *title, int width, int height, SDL_WindowFlags flags = 0);` `[[nodiscard]] static Window borrow(SDL_Window *) noexcept;` `SDL_Window *get() const noexcept` (`nullptr` once SDL destroyed the window); an owning `Window` holds video and, when Sdlx destroys it, runs the pre-destroy steps of its descendants and then its own (`detail::getObjectState(SDL_GetWindowProperties(w))->runPreDestroySteps()`) before `SDL_DestroyWindow`. `Library`'s destructor runs every pending pre-destroy step before `SDL_Quit`.
- `include/Sdlx/Subsystem.h`: `Sdlx::Subsystem(SDL_InitFlags)` — a copyable public hold (`Sdlx::Subsystem video(SDL_INIT_VIDEO);`).
- `include/Sdlx/Properties.h`: `Properties::borrow(SDL_PropertiesID)`; `Properties const &` ctor argument → `.get()`.

### SDL facts (SDL `release-3.4.20`, sources under `C:/Users/John/Projects/Sdlx/build/_deps/sdl3-src/src/`; line numbers read at seeding — re-verify there, do not trust them)
- G1 Device arguments are only null-checked: `CHECK_DEVICE_MAGIC` (`gpu/SDL_gpu.c` 25-29) fails with exactly `Invalid GPU device` for NULL and nothing else. A destroyed device pointer is used as-is → use after free. Keep-alive is required, not tidy.
- G2 `SDL_DestroyGPUDevice` (`gpu/SDL_gpu.c` 753-757) → backend `DestroyDevice`. Direct3D 12 (`gpu/d3d12/SDL_gpu_d3d12.c` 1769-1786): waits idle, releases every claimed window (`D3D12_ReleaseWindow`), `D3D12_INTERNAL_DestroyRenderer` (1627-; `SDL_DestroyProperties(renderer->props)` ~1688), frees. Vulkan (`gpu/vulkan/SDL_gpu_vulkan.c` 4978-~5082): releases claimed windows, destroys the instance, `SDL_DestroyProperties(renderer->props)` (~5077), frees, `SDL_Vulkan_UnloadLibrary()`. Resources the application did not release are not freed. SDL defers a released resource's destruction until the GPU is finished with it.
- G3 `SDL_GetGPUDeviceProperties` (793-797) returns the backend's `renderer->props`, created unconditionally at device creation (D3D12 ~9152, Vulkan ~12772) and destroyed inside `SDL_DestroyGPUDevice` (G2). So a properties cleanup on them runs exactly when SDL destroys the device, by any path — the basis of `GPUDevice::borrow` observing the device. `SDL_Quit`'s final sweep also destroys them (session change). Confirmed by probe at seeding on D3D12/dummy and Vulkan/offscreen.
- G4 A GPU device needs the video subsystem: with video down, `SDL_GPUSupportsShaderFormats` returns false and `SDL_CreateGPUDevice` fails (existing test `CreatingWithoutVideoFails` passes at the start). With the WSL dummy driver: `No supported SDL_GPU backend found!`.
- G5 Video quit unloads the Vulkan loader (`video/SDL_video.c` ~4702-4705) that `VULKAN_DestroyDevice` calls through, so a device must be destroyed while video is up: `GPUDevice` holds video, and after `SDL_Quit` it is leaked, not destroyed. `SDL_Quit` with a live device and a live buffer returns normally (probe: D3D12/dummy and Vulkan/offscreen).
- G6 Claiming: `SDL_ClaimWindowForGPUDevice` (`gpu/SDL_gpu.c` 3235-3252): NULL device → `Invalid GPU device`; NULL window → `Parameter 'window' is invalid`; a transparent window → error; then the backend reads the window's properties UNVALIDATED (a destroyed window pointer is use after free). Backend claim (D3D12 7161-7204; Vulkan `VULKAN_ClaimWindow`): per-window data lives in the window's properties; a second claim by the same device increments a per-window refcount and succeeds; a claim by another device fails with `Window already claimed`. `SDL_ReleaseWindowFromGPUDevice` (3254-3268): same NULL checks (NULL window → `Parameter 'window' is invalid`), returns void; backend release (D3D12 7206-7251, Vulkan 9992-10046): a window this device does not hold → returns silently with NO error; held by another device → `Window not claimed by this device`; refcount > 1 → decrements; else waits idle, destroys the swapchain, removes the window from the device's list, clears the window property. Because claim and release read the window's properties, releasing must happen while the window is intact → a pre-destroy step, never a properties cleanup.
- G7 Probe results for claims (see "Where the GPU tests run"): dummy+D3D12 claim fails with an empty error; windows+D3D12 and offscreen+Vulkan claims succeed on hidden windows; a second `SDL_ReleaseWindowFromGPUDevice` after the claim is gone is silent.
- G8 GPU renderer (`render/gpu/SDL_render_gpu.c`; `SDL_CreateGPURenderer` in `render/SDL_render.c` ~1291-1303): given a device it sets `external_device = true` (~1717); given none it creates its own device (~1761); with a window it claims it (~1786). `GPU_DestroyRenderer` (~1570-1609) releases samplers, textures, shaders and the window claim through `data->device`, and destroys the device only if it made it. `SDL_DestroyWindow` runs the same teardown for the window's renderer. So a device given to a GPU renderer is used until the renderer (or its window) is destroyed, and SDL does not keep it alive. `SDL_GetGPURendererDevice` (~1306-1316): NULL renderer → `Invalid renderer`; a non-GPU renderer → NULL with `Renderer isn't a GPU renderer`. Offscreen GPU renderers (window NULL), with a given device or SDL's own, work on dummy+D3D12 and offscreen+Vulkan (probe); destroying a renderer that made its own device destroys that device's properties (probe).
- G9 Release functions (`SDL_ReleaseGPUTexture` 1537- and siblings): NULL device → `Invalid GPU device`; NULL resource → silent return. Fences: `SDL_WaitForGPUFences` (3506-): NULL device → `Invalid GPU device`; 0 fences → `true`; NULL array → `Parameter 'fences' is invalid`; the fences IN the array are not checked. `SDL_QueryGPUFence` (3530-): NULL fence → `Parameter 'fence' is invalid`. `SDL_ReleaseGPUFence` (3546-): NULL fence → silent.
- G10 Command buffers: `SDL_AcquireGPUCommandBuffer(NULL)` → `Invalid GPU device`; `SDL_SubmitGPUCommandBuffer(NULL)`/`SDL_CancelGPUCommandBuffer(NULL)` → `Parameter 'command_buffer' is invalid`; a buffer is invalid after submit/cancel even on failure. Submitting/cancelling uses the buffer's device internally.
- G11 `SDL_Quit` (`src/SDL.c`): forces every subsystem down (video quit destroys renderers then windows), then destroys every remaining properties object (the session number changes; every hold taken before reads stale). It does not touch GPU devices. Hints are reset.

### Design (design reference §3 item 1.4 rows `GPUDevice`, Resources; §4 rows "GPU resources, fences, command buffers → device: Sdlx share", "GPU renderer → device: Sdlx share held by the Renderer", "GPU device → claimed window: pre-destroy step on the window"; §6 risk 4; project plan Techniques)
- handle forms: `GPUDevice` is an "Owner sharing an Sdlx count" (copyable; the last copy destroys) and a "Borrowed handle" (`borrow`; copyable like its class; never destroys; `owns()` false). The resources, `GPUFence` and `GPUCommandBuffer` stay move-only owners that keep a `GPUDevice` copy.
- mechanisms: Sdlx share (`detail::Shared<SDL_GPUDevice>`; dependents keep a copy, delay is invisible); Subsystem hold (owner copies hold video, taken before create); Session check (`Shared::get()` is `nullptr` after `SDL_Quit`; no destroy, the device leaks — design §2.3 lists the `GPUDevice` leak as a documented residual); Observe (borrowed only: the device's `ObjectState` through `SDL_GetGPUDeviceProperties`; owners are not observed — rule 4: only Sdlx destroys an owned device); Pre-destroy step (claim release on the window; runs only when the window's destruction goes through Sdlx).
- a dependent of a BORROWED device (a resource created from `Renderer::getGPUDevice()` of a renderer that made its own device) cannot keep it alive; it reads as empty once SDL destroys the device and then makes no release call (leak, no use after free). Documented with `@warning`.
- `release()` on a `GPUDevice` disowns the device for every copy (`Shared::release`); copies (resources) keep using the pointer and nothing destroys it. Documented with `@warning`.

### Required API contract — GPUDevice (`include/Sdlx/GPUDevice.h`, `src/GPUDevice.cpp`, namespace `Sdlx`) — phase 1
Names, signatures and behavior fixed; private helpers allowed; the four private data members are fixed (DoD greps them).
```cpp
class GPUBuffer; class GPUCommandBuffer; class GPUComputePipeline; class GPUFence; class GPUGraphicsPipeline;
class GPUSampler; class GPUShader; class GPUTexture; class GPUTransferBuffer;   // forward declarations, one per line is fine

class GPUDevice
{
  public:
    GPUDevice(SDL_GPUShaderFormat formats, bool debugMode, char const *name = nullptr); // D4; in GPUDevice.cpp
    explicit GPUDevice(Properties const &props);                                         // D4; in GPUDevice.cpp
    explicit GPUDevice(SDL_GPUDevice *device = nullptr) noexcept;                        // D5; in GPUDevice.cpp
    [[nodiscard]] static GPUDevice borrow(SDL_GPUDevice *device) noexcept;               // D6
    ~GPUDevice() = default;                                                              // D7 (member order does it)
    GPUDevice(GPUDevice const &other) noexcept = default;                                // D8 (a copy shares)
    GPUDevice &operator=(GPUDevice const &other) noexcept;                               // D8 copy-and-swap
    GPUDevice(GPUDevice &&other) noexcept;                                               // D8
    GPUDevice &operator=(GPUDevice &&other) noexcept;                                    // D8
    SDL_GPUDevice *get() const noexcept;                                                 // D1
    bool owns() const noexcept;                                                          // D2
    SDL_GPUDevice *release() noexcept;                                                   // D9
    void reset(SDL_GPUDevice *device = nullptr) noexcept;                                // D10
    void swap(GPUDevice &other) noexcept;                                                // D11
    friend void swap(GPUDevice &a, GPUDevice &b) noexcept { a.swap(b); }
    explicit operator bool() const noexcept { return get() != nullptr; }                 // D3
    // Drivers group: unchanged (static getNumDrivers, getDriverName, supportsShaderFormats, supportsProperties)
    // Device values: getDriver, getShaderFormats, getProperties, textureSupportsFormat, textureSupportsSampleCount — pass get()
    bool claimWindow(Window const &window);                                              // D12; in GPUDevice.cpp
    void releaseWindow(Window const &window);                                            // D13; in GPUDevice.cpp
    // windowSupportsSwapchainComposition, windowSupportsPresentMode, setSwapchainParameters,
    // getSwapchainTextureFormat, waitForSwapchain, setAllowedFramesInFlight — signatures unchanged, pass get()
    [[nodiscard]] GPUBuffer createBuffer(SDL_GPUBufferCreateInfo const &info) const;                     // D14
    [[nodiscard]] GPUTransferBuffer createTransferBuffer(SDL_GPUTransferBufferCreateInfo const &info) const;
    [[nodiscard]] GPUSampler createSampler(SDL_GPUSamplerCreateInfo const &info) const;
    [[nodiscard]] GPUShader createShader(SDL_GPUShaderCreateInfo const &info) const;
    [[nodiscard]] GPUComputePipeline createComputePipeline(SDL_GPUComputePipelineCreateInfo const &info) const;
    [[nodiscard]] GPUGraphicsPipeline createGraphicsPipeline(SDL_GPUGraphicsPipelineCreateInfo const &info) const;
    [[nodiscard]] GPUTexture createTexture(SDL_GPUTextureCreateInfo const &info) const;
    [[nodiscard]] GPUCommandBuffer acquireCommandBuffer();                                                // D15
    bool waitForIdle();                                                                                 // pass get()
    bool waitForFences(bool waitAll, GPUFence const *fences, Uint32 count);                             // D16
    bool queryFence(GPUFence const &fence) const;                                                       // D16
    void releaseFence(GPUFence &fence);                                                                 // D16

  private:
    detail::SubsystemHold hold_;                  //!< Owner: the video hold. Declared BEFORE shared_ so it is destroyed after it. ONE line `    detail::SubsystemHold hold_;...`
    detail::Shared<SDL_GPUDevice> shared_;        //!< Owner: the shared device. ONE line `    detail::Shared<SDL_GPUDevice> shared_;...`
    SDL_GPUDevice *borrowed_ = nullptr;           //!< Borrowed: the observed device.
    std::shared_ptr<detail::ObjectState> state_;  //!< Borrowed: the device's state block, through its properties.
};
```
Kinds: empty (no device), owner (`shared_` non-empty, `hold_` non-empty), borrowed (`borrowed_` + `state_`, no hold). Copies of an owner are owners of the same device; copies of a borrowed handle are borrowed.
- D1 `get()`: `if (SDL_GPUDevice *device = shared_.get()) return device; return state_ != nullptr && state_->alive() ? borrowed_ : nullptr;` — owner after `SDL_Quit` → `nullptr` (Shared session check); borrowed → `nullptr` once SDL destroyed the device (G3) or after `SDL_Quit`.
- D2 `owns()`: `shared_.get() != nullptr` (false for empty, borrowed, stale).
- D3 `operator bool`: `get() != nullptr`.
- D4 creating constructors (in `src/GPUDevice.cpp`): (1) `detail::SubsystemHold hold(SDL_INIT_VIDEO);` empty → empty (the hold's error stays). (2) `SDL_CreateGPUDevice(formats, debugMode, name)` / `SDL_CreateGPUDeviceWithProperties(props.get())`. (3) `nullptr` → preserve SDL's message across `hold.reset()` (Conventions, errors) and empty. (4) adopt: `detail::Shared<SDL_GPUDevice> shared(device, SDL_DestroyGPUDevice);` empty (it already destroyed the device) → preserve the error across `hold.reset()`, empty; else `hold_ = std::move(hold); shared_ = std::move(shared);`. The hold comes BEFORE the SDL call, so a `GPUDevice` initializes video itself (G4) — doc: "Initializes the video subsystem if needed and holds it while any copy of this GPUDevice exists" (replaces the `@note The SDL video subsystem must be initialized...`).
- D5 adopting `GPUDevice(SDL_GPUDevice *device)`: `nullptr` → empty, NO SDL call (existing tests `DefaultOwnsNothing`, `DestroyingNothingKeepsTheError`). `SubsystemHold hold(SDL_INIT_VIDEO)` empty → `SDL_DestroyGPUDevice(device)` (ownership was transferred) and empty. Else adopt as D4 step 4. Doc `@warning`s: ownership is transferred, do not call `SDL_DestroyGPUDevice`; never adopt a device another `GPUDevice` already owns (each adoption makes its own share, so it would be destroyed twice); the device must be live (not destroyed, not created before an `SDL_Quit`).
- D6 `borrow(device)`: `nullptr` → empty, NO SDL call. `SDL_PropertiesID props = SDL_GetGPUDeviceProperties(device);` 0 → empty. `state = detail::getObjectState(props);` `nullptr` → empty. Else borrowed `{borrowed_ = device, state_ = state}`. Never initializes or holds video, never destroys. Doc: observes the device through its properties and reads as empty once SDL destroys it (for example a GPU renderer's own device, destroyed with the renderer) or after `SDL_Quit`. `@warning` the device must be live; a raw `SDL_DestroyGPUDevice` is detected (its properties go), but a resource created from a borrowed `GPUDevice` does not keep the device alive.
- D7 destructor: defaulted. Member destruction order (`state_`, `borrowed_`, `shared_`, then `hold_`) destroys the device (last owner copy, current session) BEFORE this copy's video hold goes (G5). Empty, borrowed or stale → NO SDL call.
- D8 copy ctor defaulted (shares: `Shared` copy +1, `SubsystemHold` copy, raw `borrowed_`, `state_` copy). Copy assignment MUST be copy-and-swap: `GPUDevice copy(other); swap(copy); return *this;` (a member-wise assignment would drop the old hold before the old device). Move ctor: `hold_(std::move(other.hold_)), shared_(std::move(other.shared_)), borrowed_(std::exchange(other.borrowed_, nullptr)), state_(std::move(other.state_))` — source left empty. Move assignment: `if (this != &other) { GPUDevice moved(std::move(other)); swap(moved); } return *this;` (self-move keeps the device: existing test `SelfMoveAssignmentKeepsTheDevice`).
- D9 `release()`: `SDL_GPUDevice *result = get(); if (owns()) { shared_.release(); }` then clear: `shared_.reset(); borrowed_ = nullptr; state_.reset(); hold_.reset();` (hold last); return `result`. Doc `@warning`s: ownership of the device passes to the caller for EVERY copy — resources and other copies keep using the pointer and none destroys it, so call `SDL_DestroyGPUDevice` only after they are all gone; letting go of the video hold may quit video, which unloads the Vulkan loader the device needs (keep a `Subsystem` or `Library`); a borrowed handle's pointer carries no ownership.
- D10 `reset(device)`: `if (owns() && device == get()) return;` (existing test `ResetToTheSameDeviceKeepsIt`). Otherwise `GPUDevice adopted(device); swap(adopted);` — new adopted (D5) before the old copy goes.
- D11 `swap`: swaps all four members.
- D12 `claimWindow(window)`: `SDL_Window *raw = window.get();` `nullptr` (an empty `Window`, or one SDL destroyed) → `return SDL_InvalidParamError("window");` (refuses a window that is not alive, before SDL reads it — G6). `SDL_GPUDevice *device = get();` `nullptr` → `return SDL_ClaimWindowForGPUDevice(device, raw);` (SDL fails with `Invalid GPU device`). `std::shared_ptr<detail::ObjectState> state = detail::getObjectState(SDL_GetWindowProperties(raw));` `nullptr` → `return false` (error set). `if (!SDL_ClaimWindowForGPUDevice(device, raw)) return false;`. Register: `std::uint64_t id = state->addPreDestroyStep([keep = *this, raw]() { if (SDL_GPUDevice *d = keep.get()) { SDL_ReleaseWindowFromGPUDevice(d, raw); } });` — the step holds a COPY of this `GPUDevice` (owner copy = keep-alive; borrowed copy = observation only). `id == 0` → `SDL_ReleaseWindowFromGPUDevice(device, raw); return SDL_OutOfMemory();`. Record `id` for D13: a `std::shared_ptr<std::vector<std::uint64_t>>` attached to the window's `state` under key `static_cast<void const *>(device)` (create it with `state->attach(key, ...)` if `state->attached(key)` is null; push `id`). Return `true`. Doc: the claim is released before Sdlx destroys the window (also for a child window destroyed with its parent through Sdlx, and before `SDL_Quit` when a `Library` ends); the window keeps a copy of this `GPUDevice`, so the device lives until `releaseWindow` or the window's destruction; claiming twice needs two `releaseWindow` calls (SDL counts claims per window). `@warning` a window destroyed by a raw `SDL_DestroyWindow`, or by `SDL_Quit` without a `Library`, skips the step and the swapchain leaks. Keep `@note` about SDR/VSYNC and the thread rule.
- D13 `releaseWindow(window)`: `SDL_Window *raw = window.get(); SDL_GPUDevice *device = get();` call `SDL_ReleaseWindowFromGPUDevice(device, raw);` (SDL reports a NULL device/window). Then, if both are non-null: `state = detail::getObjectState(SDL_GetWindowProperties(raw))`; if the vector attached under key `device` is non-empty, pop its LAST id and `state->removePreDestroyStep(id)` — one claim's step per call (that drops the step's device copy).
- D14 create functions: declared in the header, defined in `src/GPUDevice.cpp` (which includes every resource header). Phase 1 body: `return GPUX(get(), info);` (the resources still take a raw device in phase 1); phase 2 body: `return GPUX(*this, info);`. Header doc of the group: include the resource's header (for example `<Sdlx/GPUTexture.h>`) to call its function, because `GPUDevice.h` only forward-declares the resource classes; each returns an empty wrapper on failure (call `SDL_GetError`). Remove each `@warning The ... must be destroyed or released before this device.`
- D15 `acquireCommandBuffer()`: defined in `src/GPUDevice.cpp`. Phase 1: `return GPUCommandBuffer(get());`; phase 2: `return GPUCommandBuffer(*this);`.
- D16 fence functions (in `src/GPUDevice.cpp`; the `GPUFence` is the wrapper): a fence is VALID for this device if `fence.get() != nullptr` and its device is this device (phase 1: `fence.getDevice() == get()`, raw; phase 2: `fence.getDevice().get() == get()`). `waitForFences(waitAll, fences, count)`: `count == 0` → `return SDL_WaitForGPUFences(get(), waitAll, nullptr, 0);` (SDL: true, or `Invalid GPU device`); `fences == nullptr` → `return SDL_InvalidParamError("fences");`; any invalid fence → `return SDL_InvalidParamError("fences");` (SDL does not check the array's entries — G9); else copy the raw pointers into a `std::vector<SDL_GPUFence *>` (catch `std::bad_alloc` → `return SDL_OutOfMemory();`) and `return SDL_WaitForGPUFences(get(), waitAll, raw.data(), count);`. `queryFence(fence)`: invalid → `return SDL_InvalidParamError("fence");` else `return SDL_QueryGPUFence(get(), fence.get());`. `releaseFence(fence)`: `fence.reset();` (the wrapper releases it with its own device; afterwards `fence` is empty). Docs: the fences come from `GPUCommandBuffer::submitAndAcquireFence`.
- D17 rule 8: no member passes `borrowed_` or the `Shared` object to SDL except through `get()`; after phase 1 `grep -cE 'SDL_[A-Za-z0-9_]+\((device_|borrowed_)[,)]' include/Sdlx/GPUDevice.h src/GPUDevice.cpp` prints `0`.
- D18 class documentation states: the three kinds; copies share the device and the last owner copy destroys it (an `SDL_GPUDevice` has no reference count, and resources keep copies so the device outlives them); an owner holds the video subsystem (the creating constructors initialize video if needed; video quits with the last hold — keep a `Subsystem` or `Library` at application scope); after `SDL_Quit` every copy reads as empty and makes no destroy call (SDL can't safely destroy the device then; it leaks); `borrow` observes; no implicit conversion. `@warning`s: destruction that bypasses Sdlx (a raw `SDL_DestroyGPUDevice` on `get()` of an owner) is not detected by owners and resources; `release()` disowns every copy (D9); use from several threads follows SDL's GPU rules (claim on the window's thread). REMOVE both reversed `@warning`s (Context, `GPUDevice.h`).

### Required API contract — resources (the seven `GPUX`), `include/Sdlx/GPUX.h` + `src/GPUX.cpp` — phase 2
For `X` in `Texture`, `Buffer`, `TransferBuffer`, `Sampler`, `Shader`, `GraphicsPipeline`, `ComputePipeline` (raw `SDL_GPUX`, info `SDL_GPUXCreateInfo`, raw member name as today):
```cpp
#include "GPUDevice.h"
class GPUX
{
  public:
    GPUX(GPUDevice const &device, SDL_GPUXCreateInfo const &info);                              // R4 creates
    GPUX(GPUDevice const &device, SDL_GPUX *x, SDL_GPUXCreateInfo const &info = {}) noexcept;   // R5 adopts
    GPUX() noexcept;                                                                            // empty, info_ zeroed
    ~GPUX();                                                                                    // R6
    GPUX(GPUX const &) = delete;
    GPUX &operator=(GPUX const &) = delete;
    GPUX(GPUX &&other) noexcept;                                                                // R7
    GPUX &operator=(GPUX &&other) noexcept;                                                     // R7
    SDL_GPUX *get() const noexcept;                                                             // R1
    GPUDevice getDevice() const noexcept;                                                       // R2
    SDL_GPUXCreateInfo const &getInfo() const noexcept { return info_; }                        // unchanged
    SDL_GPUX *release() noexcept;                                                               // R8
    void reset() noexcept;                                                                      // R9
    void reset(GPUDevice const &device, SDL_GPUX *x, SDL_GPUXCreateInfo const &info = {}) noexcept; // R9
    void swap(GPUX &other) noexcept;
    friend void swap(GPUX &a, GPUX &b) noexcept { a.swap(b); }
    explicit operator bool() const noexcept { return get() != nullptr; }                        // R3
    // extras unchanged in signature: GPUTexture::setName, GPUBuffer::setName, GPUTexture::generateMipmaps,
    // GPUTransferBuffer::map (+ Map)
  private:
    GPUDevice device_;            //!< A copy of the device that created the resource; empty if none. Declared FIRST.
    SDL_GPUX *x_ = nullptr;       //!< The owned resource.
    SDL_GPUXCreateInfo info_;     //!< Its description, with props 0 (and pointers cleared where they are today).
};
```
- R1 `get()`: `device_.get() != nullptr ? x_ : nullptr` — empty after `SDL_Quit` and once a borrowed device was destroyed.
- R2 `getDevice()`: `return device_;` (a copy: an owner share for a resource of an owned device; empty for an empty resource). Doc: keep it before `release()`.
- R3 `operator bool`: `get() != nullptr`.
- R4 creating: `x_ = SDL_CreateGPUX(device.get(), &info)`; on success `device_ = device`, `info_ = withoutProperties(info)` (keep today's helper exactly); on failure everything empty/zeroed (an empty `device` gives SDL's `Invalid GPU device`).
- R5 adopting: `x == nullptr` or `device.get() == nullptr` → empty (nothing is kept; a non-null `x` with no device can't be released and is leaked — doc `@warning`); else `{device, x, withoutProperties(info)}`. Doc `@warning`s: ownership is transferred (do not call `SDL_ReleaseGPUX`); `device` must be the device that created it.
- R6 destructor: `if (SDL_GPUX *x = get()) { SDL_ReleaseGPUX(device_.get(), x); }` then the members go (`device_` last, so the device outlives the release). Empty or stale → NO SDL call.
- R7 move ctor: `device_(std::move(other.device_)), x_(std::exchange(other.x_, nullptr)), info_(std::exchange(other.info_, SDL_GPUXCreateInfo{}))`. Move assignment: `if (this != &other) { GPUX moved(std::move(other)); swap(moved); } return *this;` (self-move keeps it; existing `SelfMoveAssignment...` tests).
- R8 `release()`: `SDL_GPUX *result = get(); x_ = nullptr; info_ = SDL_GPUXCreateInfo{}; device_.reset(); return result;`. Doc `@warning`: the caller must call `SDL_ReleaseGPUX` with the device — call `getDevice()` first and keep that `GPUDevice` until then, because this drops the resource's share and may destroy the device.
- R9 `reset()`: `GPUX empty; swap(empty);`. `reset(device, x, info)`: if `x == x_` → nothing changes (keep today's "reset to the same resource keeps it" behavior); else `GPUX adopted(device, x, info); swap(adopted);` (the old resource is released with its own device by `adopted`'s destructor).
- R10 rule 8: `setName` → `if (SDL_GPUX *x = get()) SDL_SetGPUXName(device_.get(), x, name);`; `generateMipmaps` passes `get()`; `map(cycle) &` → `Map(device_, get(), info_.size, cycle)`.
- R11 `GPUTransferBuffer::Map` (minimal change; Milestone 13 adds tracking): private ctor `Map(GPUDevice const &device, SDL_GPUTransferBuffer *transferBuffer, Uint32 size, bool cycle)`; member `GPUDevice device_;` replaces `SDL_GPUDevice *device_` (a mapped buffer keeps its device alive); `data_ = SDL_MapGPUTransferBuffer(device.get(), transferBuffer, cycle)`; on success keep `device`, `transferBuffer`, `size`; destructor `if (data_ != nullptr && device_.get() != nullptr) SDL_UnmapGPUTransferBuffer(device_.get(), transferBuffer_);`. Its other members and `@warning`s stay.
- R12 class documentation: replace `@warning The device must outlive the GPUX. Destroy or release every GPUX before the GPUDevice.` with: the `GPUX` keeps a copy of its `GPUDevice`, so the device lives at least as long as the resource; it reads as empty after `SDL_Quit` (no release call; the GPU objects leak with the device) and, for a resource of a borrowed `GPUDevice`, once SDL destroys that device. `@warning` a resource of a borrowed `GPUDevice` does not keep the device alive. Keep every other paragraph (description copy, swapchain-texture warning on `GPUTexture`, ...). Remove `@note ... with the device from getDevice, which must be called first` style text only where it is replaced by R8's doc.
- R13 after phase 2 `grep -c 'SDL_GPUDevice \*' include/Sdlx/GPU{Texture,Buffer,TransferBuffer,Sampler,Shader,GraphicsPipeline,ComputePipeline,Fence,CommandBuffer}.h` prints `0` for every file, and `grep -cE 'SDL_[A-Za-z0-9_]+\(.*\b(texture|buffer|transferBuffer|sampler|shader|pipeline|fence|commandBuffer)_[,)]' include/Sdlx/GPU{...}.h src/GPU{...}.cpp` (the nine classes) prints `0` (rule 8; `Map`'s `transferBuffer_` in its own destructor is the one exception allowed — write it through a local copy to keep the count 0).

### Required API contract — GPUFence (`include/Sdlx/GPUFence.h`, `src/GPUFence.cpp`) — phase 2
`#include "GPUDevice.h"`. `GPUFence(GPUDevice const &device, SDL_GPUFence *fence) noexcept` (adopting; R5 rules: null fence or empty device → empty); `GPUFence() noexcept = default;`; `~GPUFence()` (R6 with `SDL_ReleaseGPUFence`); copy deleted; move (R7); `SDL_GPUFence *get() const noexcept` (R1); `GPUDevice getDevice() const noexcept` (R2); `release()` (R8); `void reset() noexcept;` and `void reset(GPUDevice const &device, SDL_GPUFence *fence) noexcept;` (R9); `swap`; `operator bool` (R3); `bool query() const` → `SDL_GPUFence *fence = get(); return fence != nullptr && SDL_QueryGPUFence(device_.get(), fence);`; `bool wait() const` → `get() == nullptr` → `SDL_InvalidParamError("fence")` (keep the comment), else `SDL_WaitForGPUFences(device_.get(), true, fences, 1)`. Members `GPUDevice device_;` (first) and `SDL_GPUFence *fence_ = nullptr;`. Docs as R12. In the same step, D16's validity check in `src/GPUDevice.cpp` becomes `fence.getDevice().get() == get()`.

### Required API contract — GPUCommandBuffer (`include/Sdlx/GPUCommandBuffer.h`, `src/GPUCommandBuffer.cpp`) — phase 2 (planner decision A1)
Add `#include "GPUDevice.h"` (keep the existing includes). Change only the device-related members; pass tracking and swapchain textures are Milestone 13.
- `explicit GPUCommandBuffer(GPUDevice const &device);` → `commandBuffer_ = SDL_AcquireGPUCommandBuffer(device.get())`; success → `device_ = device`.
- `GPUCommandBuffer(GPUDevice const &device, SDL_GPUCommandBuffer *commandBuffer) noexcept;` (take-over; null buffer or empty device → empty; doc keeps "must not have acquired a swapchain texture").
- `GPUCommandBuffer() noexcept = default;`
- B1 `get()`: `device_.get() != nullptr ? commandBuffer_ : nullptr` (after `SDL_Quit` the buffer is gone with its device: empty, and nothing is cancelled).
- B2 `GPUDevice getDevice() const noexcept { return device_; }`.
- B3 destructor: `finish()` of `get()` (cancel, or submit if `swapchainAcquired_`), then the members go (`device_` last). Empty/stale → NO SDL call.
- B4 move ctor takes all three members (`swapchainAcquired_` via `std::exchange(..., false)`); move assignment `if (this != &other) { GPUCommandBuffer moved(std::move(other)); swap(moved); }` (the old buffer is finished by `moved`'s destructor, with its own device).
- B5 `release()`: `SDL_GPUCommandBuffer *result = get(); commandBuffer_ = nullptr; swapchainAcquired_ = false; device_.reset(); return result;`.
- B6 `void reset() noexcept;` and `void reset(GPUDevice const &device, SDL_GPUCommandBuffer *commandBuffer) noexcept;` — `commandBuffer == commandBuffer_` → nothing; else `GPUCommandBuffer adopted(device, commandBuffer); swap(adopted);`.
- B7 `submit()`, `submitAndAcquireFence()`, `cancel()` keep a LOCAL COPY of the device across the SDL call, because `release()` drops this wrapper's share and may otherwise destroy the device before SDL uses it: `GPUDevice device = device_; return SDL_SubmitGPUCommandBuffer(release());` / `GPUDevice device = device_; SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(release()); return GPUFence(device, fence);` / `GPUDevice device = device_; return SDL_CancelGPUCommandBuffer(release());`.
- B8 rule 8: `beginRenderPass`, `beginCopyPass`, `beginComputePass`, the push-uniform functions, `blit`, the debug-label functions and the swapchain functions pass `get()`.
- B9 members: `GPUDevice device_;` (first), `SDL_GPUCommandBuffer *commandBuffer_ = nullptr;`, `bool swapchainAcquired_ = false;`. Class doc: replace `@warning The device must outlive a pending GPUCommandBuffer...` with: it keeps a copy of its `GPUDevice`; after `SDL_Quit` it is empty and finishes nothing. Keep the other `@warning`s.

### Required API contract — Renderer (`include/Sdlx/Renderer.h`, `src/Renderer.cpp`) — phase 3
- N1 new private member `GPUDevice device_; //!< The GPUDevice a GPU renderer was given (a copy); empty otherwise.` Moved by the move ctor, swapped by `swap`, cleared by `release()` and `destroy()` AFTER `SDL_DestroyRenderer` and before `hold_.reset()` (the renderer uses the device while it is destroyed — G8).
- N2 `Renderer(GPUDevice const &device, Window const &window)`: `adopt(SDL_CreateGPURenderer(device.get(), window.get()), Surface());` then `if (get() != nullptr && device.get() != nullptr) { device_ = device; }`. Doc: keeps a copy of `device`, so the device lives as long as the renderer (also when the window is destroyed first); with an empty `GPUDevice` SDL creates its own device and destroys it with the renderer. REMOVE `@warning A device given here must outlive the renderer.`
- N3 `GPUDevice getGPUDevice() const;` (out of line): `SDL_GPUDevice *device = SDL_GetGPURendererDevice(get()); if (device == nullptr) { return GPUDevice(); } if (device_.get() == device) { return device_; } return GPUDevice::borrow(device);` — an owner copy when this `Renderer` was given the device; a borrowed `GPUDevice` for a device SDL made (empty once the renderer is destroyed) or for a borrowed/adopted renderer; empty with SDL's error for a non-GPU renderer. Doc: create the shaders of a `GPURenderState` on this device; `@warning` a borrowed result does not keep the device alive.
- N4 `Renderer(Properties const &props)` doc gains `@warning` that a device given through `SDL_PROP_RENDERER_CREATE_GPU_DEVICE_POINTER` is not kept alive (use the `GPUDevice` constructor); the adopting constructor and `borrow` keep no device. `release()` doc: a released GPU renderer draws with a device the `Renderer` no longer keeps alive.
- N5 the class doc gains: a GPU renderer keeps a copy of the `GPUDevice` it was given.

### Required tests (names fixed; DoD lists them)
- T0 (phase 1) `TEST(GPUDeviceTest, CreatingInitializesVideo)` replaces `TEST(GPUDeviceTest, CreatingWithoutVideoFails)`: `ASSERT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u); EXPECT_FALSE(GPUDevice::supportsShaderFormats(ALL_FORMATS));` (the static queries still need video); `SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");` then in a block `GPUDevice d(ALL_FORMATS, false); if (d) { EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u); }`; after the block `EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);` (video quits with the last hold, or after the failed create); finally `SDL_Quit();`.
- T1 (phase 1) `test/GPUDeviceTest.cpp`: `static_assert`s become `std::is_nothrow_copy_constructible_v<GPUDevice>` and `std::is_nothrow_copy_assignable_v<GPUDevice>` (others kept); add `static_assert(!std::is_convertible_v<GPUDevice, SDL_GPUDevice *>, ...)`. `GPUDeviceWithDeviceTest.CommandBufferAndFence` rewritten: `Sdlx::GPUFence fence = commands.submitAndAcquireFence(); ASSERT_TRUE(fence); EXPECT_TRUE(device_.waitForFences(true, &fence, 1)); EXPECT_TRUE(device_.queryFence(fence)); device_.releaseFence(fence); EXPECT_FALSE(fence); EXPECT_TRUE(device_.waitForIdle());`. Add includes `<Sdlx/GPUCommandBuffer.h>`, `<Sdlx/GPUFence.h>`, `<Sdlx/Lifetime.h>`, `<Sdlx/Window.h>` (phase 3 adds `<Sdlx/Renderer.h>`).
- Fixture `GPUDeviceLifetime` (phase 1, `test/GPUDeviceTest.cpp`, anonymous namespace): `SetUp`: `SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy"); device_ = GPUDevice(ALL_FORMATS, false); if (!device_) GTEST_SKIP() << "The GPU device could not be created: " << SDL_GetError();` (no raw video init: the device takes video). `TearDown`: reset the fixture's wrappers (renderer, windows, device) then `SDL_Quit();`. Helper for the claim tests: create `window_ = Window("test", 8, 8, SDL_WINDOW_HIDDEN)` (ASSERT it), `if (!device_.claimWindow(window_)) GTEST_SKIP() << "The video driver can't give a GPU device a swapchain: " << SDL_GetError();` (skips with the dummy driver — G7). Tests (`GPUDeviceLifetime.<name>`), each with these assertions at least:
  - `CopiesShareTheDevice`: copy `c = device_`; `c.get() == device_.get()`, both `owns()`; `observer = GPUDevice::borrow(device_.get())`; `device_.reset()` → `observer` still true, `c.getDriver() != nullptr`; `c.reset()` → `observer` false.
  - `HoldsVideo`: `SDL_WasInit(SDL_INIT_VIDEO) != 0`; a copy kept, `device_.reset()` → still `!= 0`; copy reset → `== 0`.
  - `IsEmptyAfterQuit`: copy `c`; `SDL_Quit();` → `device_` and `c` false, `get() == nullptr`, `owns()` false; `SDL_SetError("unchanged"); c.reset(); device_.reset();` → `"unchanged"`.
  - `BorrowObservesTheDevice`: `b = GPUDevice::borrow(device_.get())`: `b.get() == device_.get()`, `!b.owns()`, a copy of `b` is also borrowed (`!owns()`); `device_.reset()` → `b` false, `b.get() == nullptr`.
  - `BorrowOfNothingIsEmpty`: `SDL_SetError("unchanged"); GPUDevice b = GPUDevice::borrow(nullptr);` → false, `!owns()`, `"unchanged"`.
  - `BorrowedHandlesNeverDestroy`: `b = borrow(device_.get())`; `{ GPUDevice c = b; }` `b.reset();` → `device_.getDriver() != nullptr` and a fresh `borrow(device_.get())` is true.
  - `ReleaseDisownsEveryCopy`: `c = device_; observer = borrow(device_.get()); SDL_GPUDevice *raw = device_.release();` → `!device_`, `c.get() == raw`; `SDL_DestroyGPUDevice(raw);` (while `c` still holds video — Vulkan needs it, G5) → `observer` false; `SDL_SetError("unchanged"); c.reset();` → `"unchanged"`.
  - `ARefusedClaimKeepsNoShare`: `Window w("test", 8, 8, SDL_WINDOW_HIDDEN); Window dead = Window::borrow(w.get()); w.reset();` → `EXPECT_FALSE(device_.claimWindow(dead))` with `SDL_GetError()` == `Parameter 'window' is invalid`; `EXPECT_FALSE(device_.claimWindow(Window()))`; `observer`; `device_.reset()` → `observer` false.
  - `FenceFunctionsTakeWrappers`: acquire, `GPUFence fence = commands.submitAndAcquireFence()`; `waitForFences(true, &fence, 1)` and `queryFence(fence)` true; `GPUFence none; EXPECT_FALSE(device_.waitForFences(true, &none, 1));` error `Parameter 'fences' is invalid`; `EXPECT_FALSE(device_.queryFence(none));` error `Parameter 'fence' is invalid`; `device_.releaseFence(fence);` → `!fence`.
  - claim tests (skip via the helper with the dummy driver; RUN with `SDL_VIDEO_DRIVER=windows` and in WSL with `offscreen`):
    - `ClaimKeepsTheDeviceUntilTheWindowIsDestroyed`: claim; `observer`; `device_.reset()` → `observer` true; `window_.reset()` → `observer` false.
    - `ReleaseWindowDropsTheShare`: claim; `device_.releaseWindow(window_)`; `observer`; `device_.reset()` → `observer` false.
    - `ThePreDestroyStepReleasesTheClaim`: claim; `GPUDevice other(ALL_FORMATS, false)` (ASSERT); `EXPECT_FALSE(other.claimWindow(window_))` (`Window already claimed`); `Sdlx::detail::getObjectState(SDL_GetWindowProperties(window_.get()))->runPreDestroySteps();` → `EXPECT_TRUE(other.claimWindow(window_))`.
    - `EachClaimNeedsItsOwnRelease`: claim twice (second `EXPECT_TRUE(device_.claimWindow(window_))`); `releaseWindow` once; `observer`; `device_.reset()` → `observer` still true; `window_.reset()` → `observer` false.
    - `DestroyingAClaimedWindowReleasesItFirst`: claim; `window_.reset();` then `SDL_SetError("unchanged"); device_.reset();` → `"unchanged"` and nothing crashes (the device's destroy must not meet a dangling claimed window).
  - phase 3 adds (headless; GPU renderer offscreen with `Window()`):
    - `GPURendererKeepsItsDeviceAlive`: `Renderer r(device_, Window());` ASSERT; `observer`; `device_.reset()` → `observer` true, `r.getGPUDevice().get() == observer.get()`; `r.reset()` → `observer` false.
    - `GPURendererReturnsItsShare`: `Renderer r(device_, Window());` → `r.getGPUDevice().get() == device_.get()` and `r.getGPUDevice().owns()`.
    - `GPURendererOwnDeviceIsBorrowed`: `Renderer r(GPUDevice(), Window());` ASSERT; `GPUDevice d = r.getGPUDevice();` → `d` true, `!d.owns()`; `r.reset()` → `d` false.
- Phase 1 tripwires, appended to `test/LifetimeTest.cpp` (raw SDL calls only; fixture `LifetimeSdlBehaviorGPU`: `SetUp` hint `dummy` + `SDL_InitSubSystem(SDL_INIT_VIDEO)` or `GTEST_SKIP() << SDL_GetError()`, then `device_ = SDL_CreateGPUDevice(<all six shader formats>, false, nullptr)` or `GTEST_SKIP()`; `TearDown`: destroy `device_` if non-null, then `SDL_Quit()`; each test has a `// Answer: ...` line):
  - `GPUDevicePropertiesDieWithTheDevice` — a pointer property with a cleanup set on `SDL_GetGPUDeviceProperties(device_)` runs its cleanup during `SDL_DestroyGPUDevice(device_)` (set `device_ = nullptr` after).
  - `GPURendererDestroysTheDeviceItMade` — `SDL_CreateGPURenderer(nullptr, nullptr)`; a cleanup on `SDL_GetGPUDeviceProperties(SDL_GetGPURendererDevice(r))` runs during `SDL_DestroyRenderer(r)`.
  - `GPURendererLeavesAGivenDevice` — `SDL_CreateGPURenderer(device_, nullptr)`; a cleanup on `device_`'s properties does NOT run during `SDL_DestroyRenderer`, and `SDL_GetGPUDeviceDriver(device_)` is non-null afterwards.
  - `ReleasingAnUnclaimedWindowIsSilent` — `SDL_Window *w = SDL_CreateWindow("test", 8, 8, SDL_WINDOW_HIDDEN)`; `SDL_ClearError(); SDL_ReleaseWindowFromGPUDevice(device_, w);` → `SDL_GetError()` is `""`; destroy `w`.
  - `QuitWithALiveDeviceReturns` — `SDL_Quit()` with `device_` alive returns; then `device_ = nullptr` (leaked; never destroy after quit).
- Phase 2, fixture `GPUResourceLifetime` in each of `test/GPU{Texture,Buffer,TransferBuffer,Sampler,Shader,GraphicsPipeline,ComputePipeline,Fence,CommandBuffer}Test.cpp` (`SetUp`: hint `dummy`, `device_ = GPUDevice(ALL_FORMATS, false)` or skip, plus the file's existing shader-format skip for Shader/GraphicsPipeline/ComputePipeline; `TearDown`: reset wrappers, `SDL_Quit()`), tests `GPUResourceLifetime.<C><T>` for `<C>` = `Texture`, `Buffer`, `TransferBuffer`, `Sampler`, `Shader`, `GraphicsPipeline`, `ComputePipeline`, `Fence`, `CommandBuffer` and `<T>`:
  - `KeepsItsDeviceAlive`: make the object from `device_` (the fence from `device_.acquireCommandBuffer().submitAndAcquireFence()` or equivalent; the command buffer from `device_.acquireCommandBuffer()`); `observer`; `device_.reset()` → `observer` true, the object true, `object.getDevice().get() == observer.get()`; destroy the object (`reset()`, or `cancel()` for the command buffer) → `observer` false.
  - `IsEmptyAfterQuit`: make it; `SDL_Quit();` → object false, `get() == nullptr`, `!object.getDevice()`; `SDL_SetError("unchanged"); object.reset(); device_.reset();` → `"unchanged"`.
  - `GetDeviceSharesTheDevice`: `GPUDevice d = object.getDevice();` → `d.get() == device_.get()`, `d.owns()`; an empty object's `getDevice()` is false.
  - plus `GPUResourceLifetime.CommandBufferSubmitKeepsTheDeviceForTheCall`: acquire; `observer`; `device_.reset()`; `EXPECT_TRUE(commands.submit())` → then `observer` false (B7).
  - each file also gains `static_assert(std::is_constructible_v<GPUC, GPUDevice const &, ...>)` and `static_assert(!std::is_constructible_v<GPUC, SDL_GPUDevice *, ...>)` for its constructors, and its existing tests are rewritten to the new API (`device_.get()` → `device_` in constructors and `reset`; `getDevice()` comparisons through `.get()`; `EXPECT_EQ(x.getDevice(), nullptr)` → `EXPECT_FALSE(x.getDevice())`; release tests keep the `GPUDevice` from `getDevice()` and pass `.get()` to the raw release).
- `test/GPURenderStateTest.cpp`: phase 2 (with `GPUShader`) `redShader_ = GPUShader(device_, fragmentInfo);` (the renderer's device is `device_`); phase 3 `ASoftwareRendererHasNoGPUDevice` → `EXPECT_FALSE(renderer.getGPUDevice());`, fixture `ASSERT_EQ(renderer_.getGPUDevice().get(), device_.get()); ASSERT_TRUE(renderer_.getGPUDevice().owns());`.

### Documentation (phase 3; apply byte-exact, keep CRLF line endings; no formatter)
Each block below is one fenced block at column 0; its content is the exact text (no indentation added or removed). "Old" blocks quote the text being replaced, exactly as it is at the starting commit.

#### DOC-C1 — `CLAUDE.md`: replace the whole one-line bullet that starts with the Old text by the New line
Old (start of the line):
```text
- **`GPUDevice` follows `Window`:**
```
New (one line):
```text
- **`GPUDevice` is an Sdlx share and holds video:** copies share one `detail::Shared<SDL_GPUDevice>`, and the last owner copy destroys the device, because SDL has no count and only null-checks device arguments, so a resource released after its device would use freed memory. An owner holds a `SubsystemHold` on video, taken before it creates the device (SDL needs video for any GPU device, and video quit unloads the Vulkan loader the device needs); after `SDL_Quit` every copy reads as empty and makes no `SDL_DestroyGPUDevice` call, so the device leaks. `GPUDevice::borrow` observes the device through `SDL_GetGPUDeviceProperties`, which `SDL_DestroyGPUDevice` destroys, so it reads as empty once SDL destroys the device (a GPU `Renderer` destroys a device it made itself); it holds nothing. `release` disowns the device for every copy. `GPUDevice.h` only forward-declares the resource classes, so include a resource's header to call its `create...` function. `claimWindow` refuses an empty or dead `Window` and adds a pre-destroy step to the window that releases the claim through a copy of the device, so a claimed window keeps its device alive until `releaseWindow` or the window's destruction; a raw `SDL_DestroyWindow` skips the step. SDL counts claims per window. The dummy video driver can't give a device a swapchain, so the claim tests skip unless `SDL_VIDEO_DRIVER` names a real driver (`windows`, or `offscreen` in WSL). The fence functions take `GPUFence`s. `SDL_SetGPUAllowedFramesInFlight` clamps to 1–3 rather than failing (it asserts on a debug-mode device).
```

#### DOC-C2 — `CLAUDE.md`: replace the whole one-line bullet that starts with the Old text by the New line
Old (start of the line):
```text
- **GPU resource wrappers hold their device:**
```
New (one line):
```text
- **GPU resources hold a share of their device:** `GPUTexture`, `GPUBuffer`, `GPUTransferBuffer`, `GPUSampler`, `GPUShader`, `GPUGraphicsPipeline`, `GPUComputePipeline`, `GPUFence` and `GPUCommandBuffer` are constructed from a `GPUDevice const &` and keep a copy of it, so the device outlives them, and `getDevice()` returns that `GPUDevice`. They read as empty once their device does (after `SDL_Quit`, or when a borrowed device is destroyed) and then make no release call. `release()` drops the share, so call `getDevice()` first. Each keeps a copy of its create info with `props` zeroed, since SDL can't report a resource's description; `GPUShader`, `GPUGraphicsPipeline` and `GPUComputePipeline` also clear the pointers in their create info (code, entry point, shaders, vertex input and color target arrays), which usually don't outlive creation. `GPUTransferBuffer::Map` is like `Texture::Lock`: it doesn't nest, is made only by `map(cycle)`, and must be destroyed before a copy pass uses the transfer buffer. SDL validates GPU create infos only on a debug-mode device, with `SDL_assert_release`, so tests must not pass invalid descriptions. The GPU tests run on Direct3D 12 with the dummy video driver on Windows; in WSL no GPU driver works with it, so they skip, but they run on Vulkan (lavapipe) with `SDL_VIDEO_DRIVER=offscreen`, except those that need DXBC, DXIL or MSL shaders.
```

#### DOC-C3 — `CLAUDE.md`, inside the bullet whose bold lead-in is "`GPUCommandBuffer` cancels by default:": replace the Old text by the New text (the bullet stays one line)
Old:
```text
It keeps its device (SDL has no public way to get it), so its take-over constructor and `reset` take `(device, commandBuffer)`, and `submitAndAcquireFence` returns a `GPUFence`, which keeps the device for `SDL_ReleaseGPUFence`. The `GPUDevice` fence functions still take raw fences, for waiting on several.
```
New:
```text
It keeps a copy of its `GPUDevice` (SDL has no public way to get a buffer's device), so its take-over constructor and `reset` take `(GPUDevice const &, SDL_GPUCommandBuffer *)`, and `submitAndAcquireFence` returns a `GPUFence` that keeps the device too. `submit`, `submitAndAcquireFence` and `cancel` keep a local copy of the device across the SDL call, because forgetting the buffer drops its share.
```

#### DOC-C4 — `CLAUDE.md`, inside the bullet whose bold lead-in is "`Renderer` observes its renderer and frees SDL's leftover:": insert the New text immediately after the Anchor text (the New text begins with one space; the bullet stays one line)
Anchor:
```text
A software `Renderer` holds a copy of its `Surface` (a share for an owner), because SDL adds no reference.
```
New:
```text
 A GPU `Renderer` keeps a copy of the `GPUDevice` it was given, because SDL's GPU renderer uses the device until it is destroyed (even through its window) and doesn't keep it alive; `getGPUDevice` returns that copy, or a borrowed `GPUDevice` for a device SDL made and destroys with the renderer.
```

#### DOC-D1 — `DEVELOPMENT.md`: replace the 4-line entry (Old) by the 7 lines (New)
Old:
```text
- **GPUDevice** (`GPUDevice.h`): a move-only owner of an `SDL_GPUDevice`, with its device-level functions (drivers,
  windows and swapchains, command buffers, fences, format support). `createTexture`, `createBuffer`,
  `createTransferBuffer`, `createSampler`, `createShader`, `createGraphicsPipeline` and `createComputePipeline`
  return the matching wrappers.
```
New:
```text
- **GPUDevice** (`GPUDevice.h`): a copyable owner of an `SDL_GPUDevice`, with its device-level functions (drivers,
  windows and swapchains, command buffers, fences, format support). Copies share the device, and the last one
  destroys it. A `GPUDevice` holds the video subsystem and reads as empty after `SDL_Quit`, when it leaks the device
  rather than destroy it. `GPUDevice::borrow` makes a handle that observes a device without owning it, such as the
  one a GPU `Renderer` makes for itself. `createTexture`, `createBuffer`, `createTransferBuffer`, `createSampler`,
  `createShader`, `createGraphicsPipeline` and `createComputePipeline` return the matching wrappers. A window claimed
  with `claimWindow` keeps a copy of its device until the claim is released or the window is destroyed.
```

#### DOC-D2 — `DEVELOPMENT.md`: replace the 5-line entry (Old) by the 5 lines (New)
Old:
```text
- **GPUTexture**, **GPUBuffer**, **GPUTransferBuffer**, **GPUSampler**, **GPUShader**, **GPUGraphicsPipeline** and
  **GPUComputePipeline** (each in its own header): move-only owners of a GPU resource and the device that created
  it, which they need to release it. Each keeps a copy of its description, since SDL can't report it; the shader's
  and pipelines' copies have their pointers cleared. `GPUTransferBuffer::Map` is an RAII mapping of a transfer
  buffer's memory.
```
New:
```text
- **GPUTexture**, **GPUBuffer**, **GPUTransferBuffer**, **GPUSampler**, **GPUShader**, **GPUGraphicsPipeline** and
  **GPUComputePipeline** (each in its own header): move-only owners of a GPU resource, created from a `GPUDevice`
  that they keep a copy of, so the device lives as long as they do. Each keeps a copy of its description, since SDL
  can't report it; the shader's and pipelines' copies have their pointers cleared. `GPUTransferBuffer::Map` is an
  RAII mapping of a transfer buffer's memory.
```

#### DOC-D3 — `DEVELOPMENT.md`, GPUCommandBuffer entry: replace its last 2 lines (Old) by 2 lines (New)
Old:
```text
  begins the three kinds of pass and wraps the commands recorded outside them. It keeps its device, because SDL
  can't report a command buffer's device, and `submitAndAcquireFence` needs it for the fence.
```
New:
```text
  begins the three kinds of pass and wraps the commands recorded outside them. It keeps a copy of its `GPUDevice`,
  because SDL can't report a command buffer's device, and `submitAndAcquireFence` needs it for the fence.
```

#### DOC-D4 — `DEVELOPMENT.md`: replace the 2-line GPUFence entry (Old) by 2 lines (New)
Old:
```text
- **GPUFence** (`GPUFence.h`): a move-only owner of an `SDL_GPUFence` and its device, which it needs to release the
  fence. `query` and `wait` tell when the command buffer's work has finished.
```
New:
```text
- **GPUFence** (`GPUFence.h`): a move-only owner of an `SDL_GPUFence`, with a copy of the `GPUDevice` it needs to
  release the fence. `query` and `wait` tell when the command buffer's work has finished.
```

#### DOC-D5 — `DEVELOPMENT.md`, Renderer entry: replace its last 2 lines (Old) by 3 lines (New)
Old:
```text
  frees what SDL left allocated. A renderer for a window holds video; a software renderer holds its `Surface`.
  `Renderer::borrow` makes a handle that observes a renderer without owning it.
```
New:
```text
  frees what SDL left allocated. A renderer for a window holds video; a software renderer holds its `Surface`, and a
  GPU renderer the `GPUDevice` it was given. `Renderer::borrow` makes a handle that observes a renderer without
  owning it.
```

#### DOC-D6 — `DEVELOPMENT.md`, section Testing: insert the New 10 lines immediately after the Anchor's closing fence line
Anchor (the existing 3 lines; insert after the third):
````text
```sh
SDL_VIDEO_DRIVER=windows build/test/Release/Sdlx_GLContextTest.exe
```
````
New (10 lines; the first is blank; the blank line that already follows the anchor stays after them):
````text

The GPU tests run on Direct3D 12 on Windows. In WSL no GPU driver works with the dummy video driver, so they skip
there, but the same variable selects the `offscreen` driver, with which they run on Vulkan. The dummy driver can't
give a GPU device a swapchain, so the tests in `GPUDeviceTest.cpp` that claim a window skip unless a real driver is
set:

```sh
SDL_VIDEO_DRIVER=windows build/test/Release/Sdlx_GPUDeviceTest.exe
SDL_VIDEO_DRIVER=offscreen build/test/Sdlx_GPUDeviceTest    # in WSL
```
````

#### DOC-R1 — `README.md`, Status list: insert the New 5 lines immediately before the Anchor line
Anchor (start of the line):
```text
- Image loading into a `Surface`
```
New:
```text
- A GPU device (`GPUDevice`) whose copies share it, holding the video subsystem and reading as empty after
  `SDL_Quit`, and GPU resources, fences and command buffers created from a `GPUDevice` that they keep alive (their
  `getDevice` returns it). `GPUDevice::borrow` observes a device that something else owns, such as the one a GPU
  `Renderer` makes for itself, and a GPU `Renderer` keeps alive the `GPUDevice` it was given. A window claimed by a
  device releases the claim before Sdlx destroys it.
```

#### Expected after phase 3
- LF-normalized line counts (`tr -d '\r' < f | wc -l`): `README.md` 143 (138 + 5), `CLAUDE.md` 60 (unchanged), `DEVELOPMENT.md` 548 (534 + 3 + 1 + 10).
- lines over 120 columns in `DEVELOPMENT.md` + `README.md` stay 2 (both pre-existing). `CLAUDE.md` bullets stay single lines.

## Constraints
- C++17, no extensions; MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic`, warnings as errors on both gates; every public header compiles on its own.
- GATE RULE: `bash tools/build-and-test.sh` and `bash tools/check-linux.sh` always run in the FOREGROUND (never `run_in_background`), never concurrently with each other or with any other build. Steps that compile must not run concurrently with each other (chain them with `depends_on`); only steps that build nothing (documentation) may run beside a compiling step.
- `MSBUILDDISABLENODEREUSE=1` for every Windows build.
- the tree must build at the end of every step (no step may leave a dangling API change for a later step): a change to a class's constructors lands in the same step as every call site of them (`src/GPUDevice.cpp` create functions, other test files).
- no new files; `CMakeLists.txt`, `test/CMakeLists.txt`, `CMakePresets.json`, `tools/`, `Doxyfile.in`, CI workflows unchanged; `project(Sdlx VERSION 0.1.0 ...)` and `cmake_minimum_required(VERSION 3.24...4.5)` unchanged.
- files that may change in this milestone (outside `implementation-artifacts/`): `include/Sdlx/GPUDevice.h`, `src/GPUDevice.cpp`, `include/Sdlx/GPU{Texture,Buffer,TransferBuffer,Sampler,Shader,GraphicsPipeline,ComputePipeline,Fence,CommandBuffer}.h`, the matching `src/*.cpp`, `include/Sdlx/Renderer.h`, `src/Renderer.cpp`, `test/GPU*Test.cpp`, `test/LifetimeTest.cpp` (append only), `README.md`, `CLAUDE.md`, `DEVELOPMENT.md`. Passes (`GPURenderPass`, `GPUCopyPass`, `GPUComputePass`), `GPURenderState`, the kernel, `Window`, `Texture` and `test/RendererTest.cpp` are NOT changed.
- no existing test removed except the sanctioned rename (T0); `test/LifetimeTest.cpp` only gains lines.
- `DEVELOPMENT.md` never records progress, milestones, plans, or what is implemented or missing; its lines stay within 120 columns. `CLAUDE.md` bullets stay single lines.
- never run a formatter or auto-fixer on Markdown or CMake files; clang-format on the C++ files only, optional.
- an SDL behavior that contradicts the SDL facts above or the design reference is a finding, not something to work around: stop and report it (`status: fail` with the evidence).
- git: commits only on the working branch through the pipeline; no push; no `sudo`; never edit anything under `build/` or fetched dependency sources.

## Assumptions
- Milestones 1-11 are merged on this branch; the baseline is green at the starting commit (908 tests on Windows; the WSL gate passes), so a gate failure is a regression from this milestone.
- The pinned SDL is built with default parameter checks on, so the error strings quoted in G1-G10 are exact.
- The Windows host keeps a working Direct3D 12 device under the `dummy` video driver and real hidden windows under `SDL_VIDEO_DRIVER=windows`; WSL keeps lavapipe (`/usr/share/vulkan/icd.d/lvp_icd.json`) usable through the `offscreen` driver. If either stops, the "ran N+" DoD items fail — a host problem to escalate, not a reason to weaken them.
- gtest runs each test body on the process's main thread.
- planner decision A1: `GPUCommandBuffer` gets its device share in this milestone (not Milestone 13), because deliverable 2 requires `GPUFence` to hold a share of its device and only `GPUCommandBuffer::submitAndAcquireFence` makes fences. Its pass tracking, borrowed swapchain textures and `GPUCommandBuffer &` pass constructors stay in Milestone 13.
- planner decision A2: `GPUDevice::borrow` and `owns()` are added (design §2.2 standard members), because `Renderer::getGPUDevice` must return a `GPUDevice` for a device SDL made and owns.
- planner decision A3: `GPUTransferBuffer::Map` keeps a `GPUDevice` copy instead of a raw device pointer (no wrapper stores a raw pointer to another wrapped object); its tracking by the buffer stays in Milestone 13.
- planner decision A4: `GPUDevice.h` stops including the resource headers (the header cycle is broken with forward declarations); a consumer includes the header of each class it uses. The API may break (project decision).
- planner decision A5: the claim's pre-destroy step holds an owner copy of the device (keep-alive, as every other GPU dependent); `releaseWindow` removes one step per call.
- planner decision A6: the creating constructors take the video hold before creating, so a `GPUDevice` no longer needs the caller to initialize video; `GPUDeviceTest.CreatingWithoutVideoFails` is rewritten and renamed (T0).

## Out of scope
- Milestone 13: `GPUCommandBuffer` pass tracking, borrowed swapchain `GPUTexture`s, passes constructed from `GPUCommandBuffer &`, wrapper overloads of binding/upload functions, `GPUTransferBuffer::Map` tracked by its buffer, `GPUTexture::generateMipmaps` taking a wrapper. Milestone 14: `GPURenderState`, `Renderer::createGPURenderState`/`setGPURenderState`.
- observing owned devices; detecting a raw `SDL_DestroyGPUDevice`/`SDL_ReleaseGPU...`/`SDL_DestroyWindow`/`SDL_QuitSubSystem`; destroying a device after `SDL_Quit`; making the static `supports...` queries take a video hold; SPIR-V test shaders (shader/pipeline lifetime tests skip on Vulkan); new SDL GPU functions; coverage gates; `docs/sdl-exclusions.txt`.
- changing the kernel, `Window`, `Texture`, the passes, the tools, `CMakePresets.json`, CI workflows, `Doxyfile.in`, the version; releases; pushing; clang-format, clang-tidy and Doxygen as gates.

## Definition of Done (project)
```dod
# Windows build and all tests
cmd: bash tools/build-and-test.sh
expect: exit 0
# Linux build and all tests in WSL
cmd: bash tools/check-linux.sh
expect: exit 0
# Device lifetime tests exist and pass
cmd: ctest --test-dir build -C Release -R '^GPUDeviceLifetime' --no-tests=error
expect: exit 0
# Resource lifetime tests exist and pass
cmd: ctest --test-dir build -C Release -R '^GPUResourceLifetime' --no-tests=error
expect: exit 0
# Resources are created from the wrapper and return it
cmd: grep -Eq 'GPUTexture\(GPUDevice const &' include/Sdlx/GPUTexture.h && grep -Eq 'GPUDevice +getDevice\(' include/Sdlx/GPUTexture.h && grep -Eq 'GPUBuffer\(GPUDevice const &' include/Sdlx/GPUBuffer.h
expect: exit 0
# GPUDevice is copyable
cmd: ! grep -Eq 'GPUDevice\(GPUDevice const &\) *= *delete' include/Sdlx/GPUDevice.h
expect: exit 0
# The reversed rule is gone from CLAUDE.md
cmd: ! grep -q 'take a raw device pointer' CLAUDE.md
expect: exit 0
# Every required device lifetime test exists
cmd: ctest --test-dir build -C Release -N -R '^GPUDeviceLifetime\.(CopiesShareTheDevice|HoldsVideo|IsEmptyAfterQuit|BorrowObservesTheDevice|BorrowOfNothingIsEmpty|BorrowedHandlesNeverDestroy|ReleaseDisownsEveryCopy|ARefusedClaimKeepsNoShare|FenceFunctionsTakeWrappers|ClaimKeepsTheDeviceUntilTheWindowIsDestroyed|ReleaseWindowDropsTheShare|ThePreDestroyStepReleasesTheClaim|EachClaimNeedsItsOwnRelease|DestroyingAClaimedWindowReleasesItFirst|GPURendererKeepsItsDeviceAlive|GPURendererReturnsItsShare|GPURendererOwnDeviceIsBorrowed)$' | tail -n 1
expect: Total Tests: 17
# Every required resource lifetime test exists
cmd: ctest --test-dir build -C Release -N -R '^GPUResourceLifetime\.' | grep -cE 'GPUResourceLifetime\.((Texture|Buffer|TransferBuffer|Sampler|Shader|GraphicsPipeline|ComputePipeline|Fence|CommandBuffer)(KeepsItsDeviceAlive|IsEmptyAfterQuit|GetDeviceSharesTheDevice)|CommandBufferSubmitKeepsTheDeviceForTheCall)$'
expect: 28
# The GPU tripwires exist and pass
cmd: ctest --test-dir build -C Release -R '^LifetimeSdlBehaviorGPU\.(GPUDevicePropertiesDieWithTheDevice|GPURendererDestroysTheDeviceItMade|GPURendererLeavesAGivenDevice|ReleasingAnUnclaimedWindowIsSilent|QuitWithALiveDeviceReturns)$' --no-tests=error | grep -c 'Passed'
expect: 5
# The device lifetime tests run, not skip, headless on Windows (claim tests excepted)
cmd: build/test/Release/Sdlx_GPUDeviceTest.exe --gtest_filter='GPUDeviceLifetime.*' | tr -d '\r' | awk '/^\[  SKIPPED \] .* ms\)$/{s++} /^\[       OK \] .* ms\)$/{k++} END{print "skipped " s+0 ", ran " (k >= 12 ? "12+" : k+0)}'
expect: skipped 5, ran 12+
# Every lifetime test runs against real hidden windows on Windows
cmd: SDL_VIDEO_DRIVER=windows build/test/Release/Sdlx_GPUDeviceTest.exe --gtest_filter='GPUDeviceLifetime.*' | awk '/^\[  SKIPPED \]/{s++} /^\[       OK \]/{k++} /^\[  FAILED  \]/{f++} END{print "skipped " s+0 ", failed " f+0 ", ran " (k >= 17 ? "17+" : k+0)}'
expect: skipped 0, failed 0, ran 17+
# Every GPU executable passes with a real video driver on Windows
cmd: for t in GPUDeviceTest GPUTextureTest GPUBufferTest GPUTransferBufferTest GPUSamplerTest GPUShaderTest GPUGraphicsPipelineTest GPUComputePipelineTest GPUFenceTest GPUCommandBufferTest GPURenderStateTest GPUCopyPassTest GPURenderPassTest GPUComputePassTest; do SDL_VIDEO_DRIVER=windows build/test/Release/Sdlx_$t.exe --gtest_brief=1 > /dev/null || { echo "failed $t"; exit 1; }; done
expect: exit 0
# Every resource lifetime test runs headless on Windows
cmd: for t in GPUTextureTest GPUBufferTest GPUTransferBufferTest GPUSamplerTest GPUShaderTest GPUGraphicsPipelineTest GPUComputePipelineTest GPUFenceTest GPUCommandBufferTest; do build/test/Release/Sdlx_$t.exe --gtest_filter='GPUResourceLifetime.*'; done | awk '/^\[  SKIPPED \]/{s++} /^\[       OK \]/{k++} /^\[  FAILED  \]/{f++} END{print "skipped " s+0 ", failed " f+0 ", ran " (k >= 28 ? "28+" : k+0)}'
expect: skipped 0, failed 0, ran 28+
# The lifetime tests run on Vulkan in WSL (offscreen driver; needs the Linux gate's tree)
cmd: for t in GPUDeviceTest GPUTextureTest GPUBufferTest GPUTransferBufferTest GPUSamplerTest GPUFenceTest GPUCommandBufferTest LifetimeTest; do MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu -- env SDL_VIDEO_DRIVER=offscreen /home/john/sdlx-wsl/build/Sdlx-b7bddcd4/test/Sdlx_$t '--gtest_filter=GPU*Lifetime*:LifetimeSdlBehaviorGPU.*' </dev/null 2>/dev/null; done | tr -d '\r' | awk '/^\[  SKIPPED \]/{s++} /^\[       OK \]/{k++} /^\[  FAILED  \]/{f++} END{print "skipped " s+0 ", failed " f+0 ", ran " (k >= 41 ? "41+" : k+0)}'
expect: skipped 0, failed 0, ran 41+
# All GPU executables pass as one process each
cmd: for t in GPUDeviceTest GPUTextureTest GPUBufferTest GPUTransferBufferTest GPUSamplerTest GPUShaderTest GPUGraphicsPipelineTest GPUComputePipelineTest GPUFenceTest GPUCommandBufferTest GPURenderStateTest LifetimeTest; do build/test/Release/Sdlx_$t.exe --gtest_brief=1 > /dev/null || { echo "failed $t"; exit 1; }; done
expect: exit 0
# GPUDevice is an Sdlx share with a hold, a borrowed form and wrapper fence functions
cmd: grep -q 'detail::Shared<SDL_GPUDevice> shared_' include/Sdlx/GPUDevice.h && grep -q 'detail::SubsystemHold hold_' include/Sdlx/GPUDevice.h && grep -Eq 'static +GPUDevice +borrow\(' include/Sdlx/GPUDevice.h && grep -Eq 'bool +owns\(\) +const' include/Sdlx/GPUDevice.h && grep -q 'waitForFences(bool waitAll, GPUFence const \*fences, Uint32 count)' include/Sdlx/GPUDevice.h && grep -q 'queryFence(GPUFence const &fence)' include/Sdlx/GPUDevice.h && grep -q 'releaseFence(GPUFence &fence)' include/Sdlx/GPUDevice.h && ! grep -q 'SDL_GPUFence \*' include/Sdlx/GPUDevice.h
expect: exit 0
# The header cycle is broken
cmd: ! grep -q '#include "GPU' include/Sdlx/GPUDevice.h && for h in GPUTexture GPUBuffer GPUTransferBuffer GPUSampler GPUShader GPUGraphicsPipeline GPUComputePipeline GPUFence GPUCommandBuffer; do grep -q '#include "GPUDevice.h"' include/Sdlx/$h.h || { echo "no include in $h"; exit 1; }; done
expect: exit 0
# No GPU wrapper stores or takes a raw device pointer
cmd: grep -c 'SDL_GPUDevice \*' include/Sdlx/GPUTexture.h include/Sdlx/GPUBuffer.h include/Sdlx/GPUTransferBuffer.h include/Sdlx/GPUSampler.h include/Sdlx/GPUShader.h include/Sdlx/GPUGraphicsPipeline.h include/Sdlx/GPUComputePipeline.h include/Sdlx/GPUFence.h include/Sdlx/GPUCommandBuffer.h | awk '!/:0$/{n++} END{print n+0}'
expect: 0
# Every GPU wrapper is created from the device wrapper and returns it
cmd: for h in GPUTexture GPUBuffer GPUTransferBuffer GPUSampler GPUShader GPUGraphicsPipeline GPUComputePipeline GPUFence GPUCommandBuffer; do grep -Eq "$h\(GPUDevice const &" include/Sdlx/$h.h && grep -Eq 'GPUDevice +getDevice\(\) +const' include/Sdlx/$h.h || { echo "missing in $h"; exit 1; }; done
expect: exit 0
# The GPU renderer keeps and returns its device
cmd: grep -Eq 'GPUDevice +getGPUDevice\(\) +const' include/Sdlx/Renderer.h && grep -q 'GPUDevice device_;' include/Sdlx/Renderer.h && ! grep -q 'SDL_GPUDevice \*getGPUDevice' include/Sdlx/Renderer.h
expect: exit 0
# No member passes a stored raw pointer to SDL
cmd: grep -E 'SDL_[A-Za-z0-9_]+\(.*\b(device|borrowed|texture|buffer|transferBuffer|sampler|shader|pipeline|fence|commandBuffer)_[,)]' include/Sdlx/GPUDevice.h src/GPUDevice.cpp include/Sdlx/GPUTexture.h src/GPUTexture.cpp include/Sdlx/GPUBuffer.h src/GPUBuffer.cpp include/Sdlx/GPUTransferBuffer.h src/GPUTransferBuffer.cpp include/Sdlx/GPUSampler.h src/GPUSampler.cpp include/Sdlx/GPUShader.h src/GPUShader.cpp include/Sdlx/GPUGraphicsPipeline.h src/GPUGraphicsPipeline.cpp include/Sdlx/GPUComputePipeline.h src/GPUComputePipeline.cpp include/Sdlx/GPUFence.h src/GPUFence.cpp include/Sdlx/GPUCommandBuffer.h src/GPUCommandBuffer.cpp | wc -l
expect: 0
# The reversed warnings are gone
cmd: ! grep -q 'Release every resource created by the device' include/Sdlx/GPUDevice.h && ! grep -q 'must be released from it, or the device destroyed' include/Sdlx/GPUDevice.h && ! grep -q 'A device given here must outlive the renderer' include/Sdlx/Renderer.h && ! grep -qE 'The device must outlive (the|a pending) GPU' include/Sdlx/GPU*.h && ! grep -q 'must be destroyed or released before this device' include/Sdlx/GPUDevice.h && ! grep -q 'fence functions still take raw fences' CLAUDE.md
expect: exit 0
# Documentation updated
cmd: grep -q 'is an Sdlx share and holds video' CLAUDE.md && grep -q 'GPU resources hold a share of their device' CLAUDE.md && grep -q 'A GPU `Renderer` keeps a copy of the `GPUDevice` it was given' CLAUDE.md && grep -q 'a copyable owner of an `SDL_GPUDevice`' DEVELOPMENT.md && grep -q 'SDL_VIDEO_DRIVER=offscreen build/test/Sdlx_GPUDeviceTest' DEVELOPMENT.md && grep -q 'A GPU device (`GPUDevice`) whose copies share it' README.md
expect: exit 0
# Documentation line counts
cmd: echo $(for f in README.md CLAUDE.md DEVELOPMENT.md; do tr -d '\r' < $f | wc -l; done)
expect: 143 60 548
# Documentation lines stay within 120 columns
cmd: for f in DEVELOPMENT.md README.md; do tr -d '\r' < $f | awk 'length > 120'; done | wc -l
expect: 2
# The test count grew as planned
cmd: ctest --test-dir build -C Release -N | tail -n 1 | awk '{print ($3 >= 958) ? "ok" : "too few: " $3}'
expect: ok
# No existing test was removed except the sanctioned rename
cmd: for f in test/GPU*Test.cpp test/LifetimeTest.cpp test/RendererTest.cpp; do comm -23 <(git show bde76e796ed43ad97dbc3903239964672cf85919:$f | grep -oE '^TEST(_F)?\([A-Za-z0-9_]+, *[A-Za-z0-9_]+\)' | sort) <(grep -oE '^TEST(_F)?\([A-Za-z0-9_]+, *[A-Za-z0-9_]+\)' $f | sort); done | grep -vxF 'TEST(GPUDeviceTest, CreatingWithoutVideoFails)' | wc -l
expect: 0
# LifetimeTest.cpp was only appended to
cmd: git diff --unified=0 bde76e796ed43ad97dbc3903239964672cf85919 HEAD -- test/LifetimeTest.cpp | awk '/^-([^-]|$)/{n++} END{print n+0}'
expect: 0
# Only the milestone's files changed outside the artifacts
cmd: git diff --name-only bde76e796ed43ad97dbc3903239964672cf85919 HEAD -- . ':(exclude)implementation-artifacts' | grep -vxE 'include/Sdlx/GPU(Device|Texture|Buffer|TransferBuffer|Sampler|Shader|GraphicsPipeline|ComputePipeline|Fence|CommandBuffer)\.h|src/GPU(Device|Texture|Buffer|TransferBuffer|Sampler|Shader|GraphicsPipeline|ComputePipeline|Fence|CommandBuffer)\.cpp|include/Sdlx/Renderer\.h|src/Renderer\.cpp|test/GPU[A-Za-z]*Test\.cpp|test/LifetimeTest\.cpp|README\.md|CLAUDE\.md|DEVELOPMENT\.md' | wc -l
expect: 0
# The version is unchanged
cmd: grep -c 'VERSION 0.1.0' CMakeLists.txt
expect: 1
```
