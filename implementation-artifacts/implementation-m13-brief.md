# implementation-m13 — Brief

## Goal
Milestone 13 (Retrofit GPU command buffer, passes and mapping; design reference item 1.4 part 2 of 3) of the Sdlx implementation project: enforce the ordering rules of GPU command recording in code. A `GPUCommandBuffer` tracks its one open pass (beginning another pass, `blit`, a swapchain acquisition, `GPUTexture::generateMipmaps`, submitting, cancelling, releasing or destroying the buffer ends it, and the stale pass object reads as empty); passes are constructed from a `GPUCommandBuffer &`; the swapchain-texture functions give a borrowed `GPUTexture` that is empty once the buffer is finished; pass binding functions and copy-pass upload/download functions gain overloads that take wrappers; `GPUTransferBuffer::Map` is tracked by its transfer buffer, and the wrapper upload/download overloads refuse a mapped buffer. Why: SDL returns the same pass pointer for every pass of a kind on a command buffer and reuses finished command buffers from a pool, so a pass object that outlives its buffer's submission would end a pass on some other, live command buffer; and SDL only checks pass ordering on a debug-mode device (with a release assertion), so on a normal device ordering mistakes corrupt recording silently.

## Context

### Repository
- product: Sdlx, a C++17 static library wrapping SDL3 (namespace `Sdlx`). Primary checkout: `C:/Users/John/Projects/Sdlx` (Git Bash `/c/Users/John/Projects/Sdlx`; WSL `/mnt/c/Users/John/Projects/Sdlx`).
- working branch: `milestone/13-retrofit-gpu-commands`, starting commit `e6152f971569b2e3d67d7b54ae14990e62988f5f`. Integration branch `develop`; remote default `master`. Nothing is pushed. Milestones 1-12 are merged on this branch.
- layout: `include/Sdlx/*.h` public headers (one class per header); `src/*.cpp` (one per header); `test/*.cpp` (each file becomes its own executable `Sdlx_<filename>`; `test/CMakeLists.txt` globs `*.cpp` WITHOUT `CONFIGURE_DEPENDS` and is NOT edited); `test/GPUTestShaders.h` (shared test shaders: DXBC, DXIL, MSL only — no SPIR-V); `tools/` (`build-and-test.sh`, `check-linux.sh`, `SdlCoverage.cmake`); `docs/`; `implementation-artifacts/` (pipeline artifacts); `CMakeLists.txt`; `CMakePresets.json`; `CLAUDE.md`; `DEVELOPMENT.md`; `README.md`.
- this milestone adds NO file. Every test goes into an existing `test/*.cpp` (a new `test/*.cpp` would not be seen by an already-configured tree). `CMakeLists.txt` and `test/CMakeLists.txt` are NOT changed. Every new type lives in an existing header.
- private include path `include/Sdlx` (library sources and public headers include siblings by bare name: `#include "GPUCommandBuffer.h"`); public include path `include` (tests: `#include <Sdlx/GPUCommandBuffer.h>`).
- ctest test names are `Suite.Test` with NO executable prefix (`gtest_discover_tests` without `TEST_PREFIX`), so a test name must be unique across ALL test executables. A fixture suite used in several files (`GPUPassLifetime`) keeps its test names unique by a kind prefix (`RenderPass...`, `CopyPass...`, `ComputePass...`).
- at the start (`ctest --test-dir build -C Release -N`, primary `build/` configured with preset `ci`, read at seeding): `Total Tests: 958`; `-R '^GPU'` 259; `-R '^GPUCommandBufferLifetime'` 0; `-R '^GPUPassLifetime'` 0; `-R '^GPUTransferBufferLifetime'` 0; `-R '^GPUResourceLifetime'` 28; `-R '^LifetimeSdlBehaviorGPU'` 5. `TEST`/`TEST_F` count per file (`grep -cE '^TEST(_F)?\('`): GPUBufferTest 19, GPUCommandBufferTest 22, GPUComputePassTest 11, GPUComputePipelineTest 19, GPUCopyPassTest 13, GPUDeviceTest 36, GPUFenceTest 16, GPUGraphicsPipelineTest 19, GPURenderPassTest 13, GPURenderStateTest 15, GPUSamplerTest 18, GPUShaderTest 18, GPUTextureTest 20, GPUTransferBufferTest 20.

### Where the GPU tests run (from Milestone 12, confirmed in its ledger; this decides how new behavior gets real coverage)
- Windows, headless (the `tools/build-and-test.sh` gate, `dummy` video driver): every GPU test RUNS on Direct3D 12, except the 5 window-claim tests in `GPUDeviceTest.cpp` (`GPUDeviceLifetime.*Claim*`-style), which SKIP: the dummy driver can't give a GPU device a swapchain (claim fails with an EMPTY `SDL_GetError()`).
- Windows with `SDL_VIDEO_DRIVER=windows` set (the environment variable beats the tests' `SDL_HINT_VIDEO_DRIVER` hint; windows are created hidden): every GPU executable passes with 0 skipped; a claim succeeds on a hidden window and a swapchain texture is acquired (Direct3D 12).
- WSL Ubuntu (the `tools/check-linux.sh` gate, `dummy` driver, console build of SDL with only the Vulkan GPU backend): every test that needs a device SKIPS (`No supported SDL_GPU backend found!`).
- WSL with `SDL_VIDEO_DRIVER=offscreen`: the Vulkan backend works on lavapipe. Tests that need no test shader RUN (device, textures, buffers, transfer buffers, samplers, fences, command buffers, copy passes, render passes that only clear, compute passes with no pipeline, blits, mipmaps); shader/pipeline tests SKIP (the test shaders are DXBC/DXIL/MSL; Vulkan takes SPIR-V). A claim succeeds there, but `SDL_AcquireGPUSwapchainTexture` returns true with a NULL texture (headless surface), so swapchain-texture tests cannot run in WSL; they are excluded from the WSL run by name (every swapchain test name contains `Swapchain`).
- NEVER set `SDL_VIDEO_DRIVER` to an empty value: that selects the real driver.
- Consequence: the swapchain tests (phase 2) skip in both plain gates and are proven by the Windows run `SDL_VIDEO_DRIVER=windows build/test/Release/Sdlx_GPUCommandBufferTest.exe`, which must report 0 skipped. Every other new lifetime test runs headless on Windows AND on Vulkan in WSL (`offscreen`).
- WSL build tree of the primary checkout (refreshed by `bash tools/check-linux.sh`): `/home/john/sdlx-wsl/build/Sdlx-b7bddcd4`; executables `/home/john/sdlx-wsl/build/Sdlx-b7bddcd4/test/Sdlx_<Name>Test`.

### Files and their state at the starting commit (line numbers read at `e6152f9`; every edit shifts them — locate by quoted text)
- `include/Sdlx/GPUCommandBuffer.h` (269 lines): includes `"GPUComputePass.h"`, `"GPUCopyPass.h"`, `"GPUDevice.h"`, `"GPUFence.h"`, `"GPURenderPass.h"`, `"Window.h"`, `<SDL3/SDL.h>`. Class doc (15-39) has three `@warning`s; the first (34-35) is REVERSED by this milestone: `End every pass on the buffer before it is finished. Declaring the passes after the GPUCommandBuffer ends them first, since they are destroyed first.` Members already from Milestone 12: `explicit GPUCommandBuffer(GPUDevice const &device);` (47), take-over `GPUCommandBuffer(GPUDevice const &device, SDL_GPUCommandBuffer *commandBuffer) noexcept;` (57), `GPUCommandBuffer() noexcept = default;`, `~GPUCommandBuffer();`, copy deleted, move ctor/assign, `SDL_GPUCommandBuffer *get() const noexcept;`, `GPUDevice getDevice() const noexcept { return device_; }` (81), `release()` (89), `reset()`, `reset(GPUDevice const &, SDL_GPUCommandBuffer *)`, `swap`, friend `swap`, `operator bool`. Group Finishing: `bool submit();`, `[[nodiscard]] GPUFence submitAndAcquireFence();`, `bool cancel();` (`@warning Don't cancel a buffer that acquired a swapchain texture; submit it.`). Group Passes (139-173): inline `[[nodiscard]] GPURenderPass beginRenderPass(SDL_GPUColorTargetInfo const *colorTargets, Uint32 count, SDL_GPUDepthStencilTargetInfo const *depthStencilTarget = nullptr) { return GPURenderPass(get(), colorTargets, count, depthStencilTarget); }`, `[[nodiscard]] GPUCopyPass beginCopyPass() { return GPUCopyPass(get()); }`, `[[nodiscard]] GPUComputePass beginComputePass(...) { return GPUComputePass(get(), ...); }`. Group Commands: `pushVertexUniformData`, `pushFragmentUniformData`, `pushComputeUniformData`, `void blit(SDL_GPUBlitInfo const &info) { SDL_BlitGPUTexture(get(), &info); }` (212), `insertDebugLabel`, `pushDebugGroup`, `popDebugGroup`. Group Swapchain (229-257): `bool acquireSwapchainTexture(Window const &window, SDL_GPUTexture *&texture, Uint32 *width = nullptr, Uint32 *height = nullptr);` and `bool waitAndAcquireSwapchainTexture(...same...)`. Private: `static void finish(SDL_GPUCommandBuffer *commandBuffer, bool swapchainAcquired) noexcept;`, `GPUDevice device_;`, `SDL_GPUCommandBuffer *commandBuffer_ = nullptr;`, `bool swapchainAcquired_ = false;`.
- `src/GPUCommandBuffer.cpp` (139 lines): acquiring ctor keeps `device` only on success; take-over ctor keeps both only for a non-null buffer and non-empty device; destructor `finish(get(), swapchainAcquired_);`; move ctor takes the three members; move-assign `if (this != &other) { GPUCommandBuffer moved(std::move(other)); swap(moved); }`; `get()` = `device_.get() != nullptr ? commandBuffer_ : nullptr`; `release()` (324-331: `result = get(); commandBuffer_ = nullptr; swapchainAcquired_ = false; device_.reset(); return result;`); `reset()` swaps with an empty one; `reset(device, cb)` acts only if `cb != commandBuffer_`; `submit()`/`submitAndAcquireFence()`/`cancel()` (355-372) keep a local `GPUDevice device = device_;` across `SDL_...(release())`; `acquireSwapchainTexture`/`waitAndAcquireSwapchainTexture` (374-391) set `texture = nullptr`, call SDL with `get()`, and set `swapchainAcquired_ = swapchainAcquired_ || texture != nullptr`; `finish` (393-406) submits if a swapchain texture was acquired, else cancels, never with `nullptr`.
- `include/Sdlx/GPURenderPass.h` (272 lines) / `src/GPURenderPass.cpp` (46): includes `"GPUBuffer.h"`, `"GPUGraphicsPipeline.h"`, `<SDL3/SDL.h>`. Class doc `@warning` (23-25) REVERSED: `End the pass (by destroying the GPURenderPass, or calling end) before beginning another pass on the same command buffer, and before submitting or cancelling the command buffer. Use a GPURenderPass only on the thread that acquired the command buffer.` (keep the thread sentence). Inline begin ctor `GPURenderPass(SDL_GPUCommandBuffer *commandBuffer, SDL_GPUColorTargetInfo const *colorTargets, Uint32 count, SDL_GPUDepthStencilTargetInfo const *depthStencilTarget = nullptr) : renderPass_(SDL_BeginGPURenderPass(...))` (38-42) — REPLACED; take-over `explicit GPURenderPass(SDL_GPURenderPass *renderPass = nullptr) noexcept : renderPass_(renderPass) {}` (48); `~GPURenderPass() { finish(renderPass_); }`; move ctor `renderPass_(other.release())`; move-assign (.cpp) `reset(other.release())`; `get()` inline returns `renderPass_`; `release()`, `reset(SDL_GPURenderPass * = nullptr)` (.cpp: acts only if different, ends the old one), `end() { reset(); }`, `swap`, `operator bool` (`renderPass_ != nullptr`). Groups State (`bindGraphicsPipeline(GPUGraphicsPipeline const &)`, `setViewport`, `setScissor`, `setBlendConstants`, `setStencilReference`), Bindings (`bindVertexBuffers(Uint32 firstSlot, SDL_GPUBufferBinding const *bindings, Uint32 count)`, `bindIndexBuffer(SDL_GPUBufferBinding const &binding, SDL_GPUIndexElementSize elementSize)`, `bindVertexSamplers(Uint32, SDL_GPUTextureSamplerBinding const *, Uint32)`, `bindVertexStorageTextures(Uint32, SDL_GPUTexture *const *, Uint32)`, `bindVertexStorageBuffers(Uint32, SDL_GPUBuffer *const *, Uint32)`, and the three `bindFragment...` equivalents), Drawing (`drawPrimitives`, `drawIndexedPrimitives`, `drawPrimitivesIndirect(GPUBuffer const &, Uint32, Uint32)`, `drawIndexedPrimitivesIndirect(GPUBuffer const &, Uint32, Uint32)`). EVERY one of these inline functions passes the raw member `renderPass_` to SDL (kernel rule 8 violation, fixed here). Private `static void finish(SDL_GPURenderPass *) noexcept;` (never `nullptr`) and `SDL_GPURenderPass *renderPass_ = nullptr;`.
- `include/Sdlx/GPUCopyPass.h` (173 lines) / `src/GPUCopyPass.cpp` (46): includes only `<SDL3/SDL.h>`. Same shape: begin ctor `explicit GPUCopyPass(SDL_GPUCommandBuffer *commandBuffer) : copyPass_(SDL_BeginGPUCopyPass(commandBuffer)) {}` (35) — REPLACED; take-over `explicit GPUCopyPass(SDL_GPUCopyPass *copyPass = nullptr) noexcept` (41). Class doc `@warning`s (24-27): the pass-ordering one is REVERSED (same text as the render pass, with GPUCopyPass); `Unmap a transfer buffer (destroy its GPUTransferBuffer::Map) before recording a copy that uses it.` is rewritten (W5). Group Copies: `uploadToTexture(SDL_GPUTextureTransferInfo const &source, SDL_GPUTextureRegion const &destination, bool cycle)`, `uploadToBuffer(SDL_GPUTransferBufferLocation const &source, SDL_GPUBufferRegion const &destination, bool cycle)`, `copyTextureToTexture(...)`, `copyBufferToBuffer(...)`, `downloadFromTexture(SDL_GPUTextureRegion const &source, SDL_GPUTextureTransferInfo const &destination)`, `downloadFromBuffer(SDL_GPUBufferRegion const &source, SDL_GPUTransferBufferLocation const &destination)` — all pass `copyPass_`.
- `include/Sdlx/GPUComputePass.h` (175 lines) / `src/GPUComputePass.cpp` (46): includes `"GPUBuffer.h"`, `"GPUComputePipeline.h"`. Same shape: begin ctor `GPUComputePass(SDL_GPUCommandBuffer *commandBuffer, SDL_GPUStorageTextureReadWriteBinding const *storageTextures, Uint32 storageTextureCount, SDL_GPUStorageBufferReadWriteBinding const *storageBuffers, Uint32 storageBufferCount)` (42-48) — REPLACED; take-over `explicit GPUComputePass(SDL_GPUComputePass *computePass = nullptr) noexcept` (54). Class doc `@warning`s (23-28): KEEP `Reads and writes within a compute pass are not synchronized. ...` (behavior to preserve); the pass-ordering one is REVERSED. Bindings: `bindComputePipeline(GPUComputePipeline const &)`, `bindSamplers(Uint32, SDL_GPUTextureSamplerBinding const *, Uint32)`, `bindStorageTextures(Uint32, SDL_GPUTexture *const *, Uint32)`, `bindStorageBuffers(Uint32, SDL_GPUBuffer *const *, Uint32)`; Dispatching: `dispatch(Uint32, Uint32 = 1, Uint32 = 1)`, `dispatchIndirect(GPUBuffer const &, Uint32)` — all pass `computePass_`.
- `include/Sdlx/GPUTexture.h` (134 lines) / `src/GPUTexture.cpp` (116): includes `"GPUDevice.h"`, `<SDL3/SDL.h>`. Members per the Milestone 12 resource contract: `GPUDevice device_;` (first), `SDL_GPUTexture *texture_ = nullptr;`, `SDL_GPUTextureCreateInfo info_;`; `get()` (out of line) = `device_.get() != nullptr ? texture_ : nullptr`; destructor releases with `SDL_ReleaseGPUTexture(device_.get(), texture)` only for a non-null `get()`; move ctor/assign (moved + swap), `release()`, `reset()`, `reset(device, texture, info)` (acts only if `texture != texture_`), `swap`, `setName`. Class doc keeps `@warning Don't wrap a swapchain texture (from SDL_AcquireGPUSwapchainTexture). It belongs to SDL.` (29). `generateMipmaps` (118-126) is inline: `void generateMipmaps(SDL_GPUCommandBuffer *commandBuffer) { SDL_GenerateMipmapsForGPUTexture(commandBuffer, get()); }` — REPLACED.
- `include/Sdlx/GPUTransferBuffer.h` (181 lines) / `src/GPUTransferBuffer.cpp` (130): same resource shape (`GPUDevice device_;`, `SDL_GPUTransferBuffer *transferBuffer_`, `SDL_GPUTransferBufferCreateInfo info_`). Nested `class Map` (119-158): doc `@warning Mappings don't nest. Don't map a transfer buffer that is already mapped, and destroy the Map before recording a copy that uses the transfer buffer. The GPUTransferBuffer must keep its SDL_GPUTransferBuffer for as long as the Map exists.` — REVERSED; `@warning The memory belongs to the graphics driver. Don't free it.` stays. `~Map();`, copy deleted (and therefore not movable; `map` relies on guaranteed copy elision), `explicit operator bool() const noexcept { return data_ != nullptr; }`, `void *data() const noexcept`, `Uint32 size() const noexcept`; private `friend class GPUTransferBuffer;`, `Map(GPUDevice const &device, SDL_GPUTransferBuffer *transferBuffer, Uint32 size, bool cycle);` (.cpp 291-300: `data_ = SDL_MapGPUTransferBuffer(device.get(), transferBuffer, cycle)`; keeps device, buffer and size only on success), members `GPUDevice device_; SDL_GPUTransferBuffer *transferBuffer_; void *data_; Uint32 size_;`; destructor (.cpp 302-309) unmaps through a local copy if `data_ != nullptr && device_.get() != nullptr`. `[[nodiscard]] Map map(bool cycle) & { return Map(device_, get(), info_.size, cycle); }` (168), `Map map(bool cycle) && = delete;`.
- Tests (GoogleTest). Every GPU test file has `TEST(GPU<X>Test, ...)` tests that need no device, a fixture `GPU<X>WithDeviceTest` (anonymous namespace; `SetUp`: `SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy")`, raw `SDL_InitSubSystem(SDL_INIT_VIDEO)` or `GTEST_SKIP`, `device_ = GPUDevice(ALL_FORMATS, false)` or `GTEST_SKIP`; `TearDown`: wrappers reset, `device_.reset()`, raw `SDL_QuitSubSystem(SDL_INIT_VIDEO)`), and (resource files) a fixture `GPUResourceLifetime` (`SetUp`: hint `dummy`, `device_ = GPUDevice(ALL_FORMATS, false)` or skip — no raw video init, the device holds video; `TearDown`: reset wrappers, `SDL_Quit()`). `ALL_FORMATS` is a file-local `constexpr` of all six shader formats.
  - pass call sites that use the REMOVED raw-buffer constructors (they stop compiling, which finds them all): `test/GPURenderPassTest.cpp` line 75 `GPURenderPass p(nullptr, nullptr, 0);` (test `GPURenderPassTest.BeginningWithoutACommandBufferFails`) and 9 `GPURenderPass x(commands.get(), &..., 1)` (lines 238-399); `test/GPUCopyPassTest.cpp` line 61 `GPUCopyPass p(static_cast<SDL_GPUCommandBuffer *>(nullptr));` and 9 `GPUCopyPass x(commands.get())` (211-361); `test/GPUComputePassTest.cpp` line 65 `GPUComputePass p(nullptr, nullptr, 0, nullptr, 0);`, 7 `GPUComputePass x(commands.get(), nullptr, 0, &binding_, 1)` (184-318) AND 2 `GPUCopyPass copyPass(commands.get());` (135 in the fixture's `finish`, 209 in `DispatchesIndirectly`) — so removing GPUCopyPass's raw constructor also breaks `GPUComputePassTest.cpp`; `include/Sdlx/GPUCommandBuffer.h` lines 152, 156, 169 (the `begin...` functions). Raw SDL passes on `commands.get()` (`SDL_BeginGPUCopyPass(commands.get())` in GPUBufferTest, GPUComputePipelineTest, GPUGraphicsPipelineTest, GPURenderPassTest `finish`, GPUTextureTest, GPUTransferBufferTest) keep compiling and stay as they are (untracked raw passes, ended by the test itself).
  - `test/GPUCommandBufferTest.cpp` (546 lines): `NoSwapchainWithoutAWindow` (456-467) uses `SDL_GPUTexture *texture = reinterpret_cast<SDL_GPUTexture *>(1); EXPECT_FALSE(commands.acquireSwapchainTexture(Window(), texture)); EXPECT_EQ(texture, nullptr);` (twice) — rewritten in phase 2. Other tests use `commands.beginCopyPass()`/`beginRenderPass`/`beginComputePass` and keep compiling.
  - `test/GPUTextureTest.cpp` line 349 `t.generateMipmaps(commands.get());` (test `GPUTextureWithDeviceTest.GenerateMipmaps`) — rewritten to `t.generateMipmaps(commands);` in phase 1.
  - `test/LifetimeTest.cpp` (1818 lines): SDL tripwires (raw SDL only); fixture `LifetimeSdlBehaviorGPU` (line 1726; `SetUp`: hint `dummy`, `SDL_InitSubSystem(SDL_INIT_VIDEO)` or skip, `device_ = SDL_CreateGPUDevice(<six formats>, false, nullptr)` or skip; `TearDown`: destroy `device_` if non-null, `SDL_Quit()`), 5 tests, each preceded by a one-line `// Answer: ...` comment. The file is ONLY appended to.

### Commands (Git Bash, from a checkout or worktree root)
- Windows gate: `MSBUILDDISABLENODEREUSE=1 bash tools/build-and-test.sh [<build-dir>]` — configures the tree with preset `ci` only if its cache lacks the CI settings, builds Release (warnings as errors), builds `Sdlx_verify_interface_header_sets` (every public header compiles on its own), runs every test with `ctest --output-on-failure --no-tests=error`. Exit 0 only if all pass. Default build dir: the checkout's `build/`.
- Linux gate: `bash tools/check-linux.sh` — builds and tests the checkout containing the script inside WSL distro `Ubuntu` (preset `ci-linux`, headless, g++ 11.4 with `-Wall -Wextra -Wpedantic` as errors; build tree `~/sdlx-wsl/build/<checkout name>-<hash>`, dependency cache `~/sdlx-wsl/deps`). Exit 0 only if build, header verification and tests pass. GPU device tests SKIP there.
- GATE RULE (supervisor and workers): every run of `tools/build-and-test.sh` or `tools/check-linux.sh`, and every compile, runs in the FOREGROUND — never `run_in_background` — and no two builds ever run at the same time (finish one, then start the next; the Windows and Linux gates one after the other). Claude Code kills idle background shells under host memory pressure, which has killed gate runs in earlier milestones.
- real-driver GPU run on Windows (runs an existing executable; not a build): `SDL_VIDEO_DRIVER=windows <tree>/test/Release/Sdlx_GPUCommandBufferTest.exe --gtest_brief=1`. Count for a filter: `SDL_VIDEO_DRIVER=windows <tree>/test/Release/Sdlx_GPUCommandBufferTest.exe --gtest_filter='GPUCommandBufferLifetime.*' | tr -d '\r' | awk '/^\[  SKIPPED \] .* ms\)$/{s++} /^\[       OK \] .* ms\)$/{k++} /^\[  FAILED  \] .* ms\)$/{f++} END{print "skipped " s+0 ", failed " f+0 ", ran " k+0}'` (the ` ms)` anchor counts only per-test result lines, not gtest's summary lists).
- Vulkan run in WSL (primary checkout only, after `bash tools/check-linux.sh` refreshed its tree; not a build): `MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu -- env SDL_VIDEO_DRIVER=offscreen /home/john/sdlx-wsl/build/Sdlx-b7bddcd4/test/Sdlx_GPUCommandBufferTest '--gtest_filter=GPUCommandBufferLifetime.*:GPUPassLifetime.*:GPUTransferBufferLifetime.*:LifetimeSdlBehaviorGPU.*-*Swapchain*' </dev/null` (no shell variables inside the WSL part; `$t` in a Git Bash loop around it is fine).
- worker build tree (a worktree has no build tree). Full form: `MSBUILDDISABLENODEREUSE=1 bash tools/build-and-test.sh C:/Users/John/sb/m13-<step id>` (reuses the primary checkout's `build/_deps` sources, no network; compiles SDL3 from source — minutes — then all tests). Targeted form, cheaper, run from the worktree root:
  ```sh
  B=C:/Users/John/sb/m13-<step id>
  D=C:/Users/John/Projects/Sdlx/build/_deps
  cmake --preset ci -B "$B" -DFETCHCONTENT_SOURCE_DIR_SDL3=$D/sdl3-src -DFETCHCONTENT_SOURCE_DIR_SDL3_IMAGE=$D/sdl3_image-src -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=$D/googletest-src
  MSBUILDDISABLENODEREUSE=1 cmake --build "$B" --config Release --parallel 8 --target Sdlx_GPUCommandBufferTest
  MSBUILDDISABLENODEREUSE=1 cmake --build "$B" --config Release --parallel 8 --target Sdlx_verify_interface_header_sets
  ctest --test-dir "$B" -C Release -R '^GPU' --output-on-failure --no-tests=error
  "$B/test/Release/Sdlx_GPUCommandBufferTest.exe" --gtest_brief=1
  SDL_VIDEO_DRIVER=windows "$B/test/Release/Sdlx_GPUCommandBufferTest.exe" --gtest_brief=1
  ```
  `cmake --preset` must run with the worktree root as current directory. Targets are `Sdlx_<Name>Test` (`Sdlx_GPUCommandBufferTest`, `Sdlx_GPURenderPassTest`, `Sdlx_GPUCopyPassTest`, `Sdlx_GPUComputePassTest`, `Sdlx_GPUTransferBufferTest`, `Sdlx_GPUTextureTest`, `Sdlx_LifetimeTest`, ...). An existing tree is reused by re-running only the build/test lines. Finish with the full form (all tests) before reporting `pass`.
- one test: `ctest --test-dir <tree> -C Release -R '^Suite\.Name$'`, or `<tree>/test/Release/Sdlx_<Name>Test.exe --gtest_filter=Suite.Name`.
- whole executable as ONE process (its tests share one process; this must also pass): `<tree>/test/Release/Sdlx_<Name>Test.exe --gtest_brief=1`.
- clang-format (Microsoft style, 120 columns, `.clang-format`) is not on PATH; optional, C++ files only: `"/c/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/x64/bin/clang-format.exe" -i <file>`. Never run it (or any formatter) on Markdown or CMake files.
- Doxygen 1.18.0 is on PATH; not a gate, but every new or changed declaration in a public header must be documented (`WARN_IF_UNDOCUMENTED = YES`, `EXTRACT_PRIVATE = NO`; zero warnings is a project rule CI checks at project end). A public struct in `namespace detail` needs a `//!` comment and a `//!<` on each field.

### Host environment
- Windows 11, Git Bash; 16 cores, 15.7 GB RAM (often ~5 GB free); WSL2 `Ubuntu` 22.04. `core.autocrlf=true` (working-tree text files are CRLF; git normalizes on commit); `.gitattributes` forces LF only for `*.sh`. No Python on the Windows side (`perl` is available in Git Bash).
- memory hazard: two compile-heavy processes at once exhaust memory, and Claude Code kills the run including background shells. At most one compile-heavy process on the machine at a time; `MSBUILDDISABLENODEREUSE=1` for every Windows build.
- worker worktrees: `C:/Users/John/Projects/worktrees/implementation-m13-<step id>`; worker build trees: `C:/Users/John/sb/m13-<step id>` (short path outside the worktree; a long path breaks the SDL3_image clone). Never write under the primary checkout's `build/` from a worker.
- calling WSL from Git Bash: prefix `MSYS_NO_PATHCONV=1` and either run a script file (`wsl.exe -d Ubuntu -- bash <path>`) or pass a literal command with no shell variables (as the Vulkan run above); an inline `bash -lc '...$var...'` loses its variables.
- the environment variable `SDL_VIDEO_DRIVER` is unset on both hosts except where a command sets it.

### Conventions (from CLAUDE.md and the project plan, restated: workers do not see them)
- file convention: class `X` lives in `include/Sdlx/X.h`, `src/X.cpp`, `test/XTest.cpp`.
- every public header compiles on its own (`Sdlx_verify_interface_header_sets`): it includes everything it uses (`<memory>` for `std::shared_ptr`, `<cstdint>` for `std::uint64_t`). A forward-declared class is enough for a reference parameter or a `std::shared_ptr<T>` member; any function that reads a member of a forward-declared type is defined in the `.cpp`.
- warnings: MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic` with warnings as errors on both gates (unused parameters/variables, sign compares, shadowing, missing field initializers, a stray `;` at namespace scope, an ignored `[[nodiscard]]` result all fail the build — tests keep the results of `beginRenderPass`, `beginCopyPass`, `beginComputePass`, `map`, `acquireCommandBuffer`, `submitAndAcquireFence` in variables). C++17, no extensions.
- layout: `#pragma once`; Microsoft brace style (braces on their own lines), 4-space indent, access specifiers indented 2 (`  public:`), 120 columns. Keep the look of the existing GPU headers.
- naming: types PascalCase; functions and member functions camelCase; member variables camelCase with `_` suffix (`state_`, `token_`), never `m_`; fields of plain structs have no suffix (`openToken`, `pending`); file-scope variables `g_` prefix; function- and class-scope statics `s_` prefix; `constexpr` constants, macros and enum values UPPER_SNAKE_CASE; a runtime `const` follows the variable rules.
- Doxygen: every declaration in a public header gets a `//!` comment; every parameter `@param` (style `//! @param<TAB>name<TAB>description`), `@return` where the existing style uses it; private members documented with `//!<`. `@warning` only for rules that cannot be enforced: raw pointers from `get()`/`release()`/take-over constructors, destruction or recording that bypasses Sdlx (raw `SDL_Begin...Pass`/`SDL_End...Pass`/`SDL_Submit...` on `get()`), thread rules, memory SDL keeps by pointer. Remove every `@warning` this milestone makes untrue.
- errors: no exceptions cross the API. A failed constructor leaves an empty object; functions return SDL's `bool` or a sentinel; the reason is in `SDL_GetError()`. Sdlx's own refusals use `SDL_InvalidParamError("<name>")` (message exactly `Parameter '<name>' is invalid`) or `SDL_SetError("<exact text below>")`, and `std::bad_alloc` from a heap allocation is caught and reported with `SDL_OutOfMemory()` (message `Out of memory`).
- standard owner members: `explicit` take-over constructor from the raw handle, `get()`, `release()`, `reset()`, `swap()` (+ friend `swap`), `explicit operator bool`, no implicit conversion to the raw handle. Constructors take the parent's wrapper, never its raw pointer; only take-over constructors take a raw handle, and it is the object's own. No wrapper stores a raw pointer to another wrapped object (the shared state block below stores SDL's raw pass pointers as the command buffer's own bookkeeping, which is allowed).
- kernel rule 8: every member function reaches SDL through `get()` (or a local copy of it), never through the stored raw member. SDL calls that crash on `nullptr` get a guard; an end/destroy/release is never called with `nullptr` (it would overwrite `SDL_GetError`).
- SDL3 only; never SDL 1.2/2 names.
- tests: headless, no shown window (always `SDL_WINDOW_HIDDEN`), no hardware; `GTEST_SKIP() << reason` when a capability is missing. GPU tests set `SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy")` before any video init; committed tests never name the `windows` or `offscreen` driver (the DoD runs set them through the environment). Hints are reset by `SDL_Quit`, so set the hint again in every `SetUp`. Lifetime fixtures (`GPUCommandBufferLifetime`, `GPUPassLifetime`, `GPUTransferBufferLifetime`) follow the Milestone 12 `GPUResourceLifetime` pattern: anonymous namespace; `SetUp` sets the hint and creates `device_ = GPUDevice(ALL_FORMATS, false)` (no raw video init — the device holds video) or skips; `TearDown` resets the fixture's own wrappers (passes/textures first, then command buffer, then window, then device) and calls `SDL_Quit()`, so each executable also passes as one process. `TEST` and `TEST_F` cannot share a suite name. No existing test is weakened or deleted; a test whose subject's API changed is rewritten to the new API (same assertions, new types).
- a test that lets the last video hold go through a wrapper's reset can make video quit and set an SDL error; where a test checks the error after such a reset, it keeps an extra `Sdlx::detail::SubsystemHold keep(SDL_INIT_VIDEO);` (from `<Sdlx/Lifetime.h>`) for the test's duration (Milestone 12 practice).
- "No SDL call" is checked with `SDL_SetError("unchanged");` before and `EXPECT_STREQ(SDL_GetError(), "unchanged");` after. A wrong `SDL_End...Pass(nullptr)` would set `Parameter 'render_pass' is invalid` (or `copy_pass`/`compute_pass`).
- C++ traps: `GPUCopyPass p(GPUCommandBuffer());` does not compile (a temporary can't bind to `GPUCommandBuffer &`) — that is intended. `GPUTransferBuffer::Map` can't be moved; keep it in a local (`auto map = t.map(false);`) or hold the buffer in a `std::unique_ptr` to destroy the buffer first. Do not compare wrappers with `==`; compare `.get()`.

### Kernel and wrapper API used (read the headers for exact code; none of these files is changed)
- `include/Sdlx/GPUDevice.h` (Milestone 12): `GPUDevice` is a copyable Sdlx share (`GPUDevice(SDL_GPUShaderFormat formats, bool debugMode, char const *name = nullptr)` initializes and holds video); `SDL_GPUDevice *get() const noexcept` (`nullptr` after `SDL_Quit` and, for a borrowed one, once SDL destroyed the device); `bool owns() const noexcept`; `static GPUDevice borrow(SDL_GPUDevice *)`; `reset()`; `getShaderFormats()`, `getDriver()`; `bool claimWindow(Window const &)` (fails under the dummy driver); `releaseWindow`; `createTexture`, `createBuffer`, `createTransferBuffer`, `createSampler` (defined in `src/GPUDevice.cpp`; include the resource's header to call them); `[[nodiscard]] GPUCommandBuffer acquireCommandBuffer();`; `waitForIdle()`. `GPUDevice.h` forward-declares `GPUCommandBuffer` and the resource classes; it is NOT changed.
- `include/Sdlx/GPUBuffer.h`, `include/Sdlx/GPUSampler.h`: resources with `get()` (raw pointer or `nullptr` when empty) and `explicit operator bool`; constructed `GPUBuffer(GPUDevice const &, SDL_GPUBufferCreateInfo const &)`, `GPUSampler(GPUDevice const &, SDL_GPUSamplerCreateInfo const &)`. NOT changed.
- `include/Sdlx/Window.h`: `Window(char const *title, int width, int height, SDL_WindowFlags flags = 0)`; `SDL_Window *get() const noexcept` (`nullptr` for an empty or dead window). NOT changed.
- `include/Sdlx/Lifetime.h` (`Sdlx::detail`): `class SubsystemHold` (`explicit SubsystemHold(SDL_InitFlags)`). NOT changed.

### SDL facts (SDL `release-3.4.20`, sources under `C:/Users/John/Projects/Sdlx/build/_deps/sdl3-src/`; line numbers read at seeding — re-verify there, do not trust them)
- S1 A pass is not a separate object: `SDL_BeginGPURenderPass` (`src/gpu/SDL_gpu.c` 1784-1913) returns `(SDL_GPURenderPass *)&(commandBufferHeader->render_pass)`; `SDL_BeginGPUComputePass` (2471-) returns `&commandBufferHeader->compute_pass`; `SDL_BeginGPUCopyPass` (2800-2825) returns `&commandBufferHeader->copy_pass`. So every pass of one kind on one command buffer has the SAME pointer; a pass's identity needs a token, not its pointer. Pinned by tripwire X0.
- S2 Command buffers are pooled: Direct3D 12 `D3D12_INTERNAL_AcquireCommandBufferFromPool` (`src/gpu/d3d12/SDL_gpu_d3d12.c` 7509-7535) and Vulkan `VULKAN_INTERNAL_GetInactiveCommandBufferFromPool` (`src/gpu/vulkan/SDL_gpu_vulkan.c` 9611-9649) hand finished buffers out again. A raw pass pointer kept past its buffer's submit or cancel can therefore point into a different, live command buffer; ending it corrupts that buffer.
- S3 Ordering is checked only on a debug-mode device, with `SDL_assert_release` (`CHECK_ANY_PASS_IN_PROGRESS`, `SDL_gpu.c` 49-56): beginning a pass during another (1808, 2503, 2812), generating mipmaps (3101), blitting (3143) and acquiring a swapchain texture (3352, 3405) during a pass, and submitting with a pass in progress (3433-3442, 3460-3469). On a normal device nothing is checked. Tests must never trigger these on a debug device (an assertion would stop the test); they use `GPUDevice(ALL_FORMATS, false)`.
- S4 NULL arguments: every pass function checks its pass with `CHECK_PARAM(render_pass == NULL)` / `compute_pass` / `copy_pass` and fails with `Parameter 'render_pass' is invalid` (or `'compute_pass'`, `'copy_pass'`), no crash (with the pinned SDL's default parameter checks). `SDL_Begin...Pass(NULL, ...)`, `SDL_GenerateMipmapsForGPUTexture(NULL, ...)`, `SDL_BlitGPUTexture(NULL, ...)`, `SDL_AcquireGPUSwapchainTexture(NULL, ...)` fail with `Parameter 'command_buffer' is invalid`. `SDL_End...Pass(NULL)` sets `Parameter '..._pass' is invalid` — never call it with NULL. The resources INSIDE binding arrays and transfer/region structs are NOT checked on a normal device (`SDL_BindGPUVertexBuffers` 2030-2058, `SDL_BindGPUVertexSamplers` 2084-, `SDL_UploadToGPUBuffer` 2865-2901 checks `source->transfer_buffer` only in debug mode): a NULL resource there reaches the backend, which dereferences it. `SDL_DrawGPUPrimitivesIndirect` and `SDL_BindGPUGraphicsPipeline`/`SDL_BindGPUComputePipeline` do check their buffer/pipeline for NULL.
- S5 Swapchain textures (`SDL_AcquireGPUSwapchainTexture` 3331-3367, `SDL_WaitAndAcquireGPUSwapchainTexture` 3384-3420; header docs `include/SDL3/SDL_gpu.h` ~4245-4290, ~4318-4335): the texture belongs to SDL and must not be released; it is presented when the buffer is submitted and should only be referenced by the buffer that acquired it; a NULL texture with a `true` result is not an error (too many frames in flight, minimized window, or a headless surface). SDL marks `swapchain_texture_acquired` only for a non-null texture, and cancelling afterwards is forbidden (debug-mode assertion, 3482-3487).
- S6 Submit/cancel: `SDL_SubmitGPUCommandBuffer` (3422-3447), `SDL_SubmitGPUCommandBufferAndAcquireFence` (3449-3474), `SDL_CancelGPUCommandBuffer` (3476-3492): NULL → `Parameter 'command_buffer' is invalid`; the buffer is invalid afterwards even on failure (Sdlx forgets it first).
- S7 Mapping (`SDL_MapGPUTransferBuffer` 2764-2780, `SDL_UnmapGPUTransferBuffer` 2782-2797; header doc ~3866: "You must unmap the transfer buffer before encoding upload commands"): NULL device → `Invalid GPU device`; NULL buffer → `Parameter 'transfer_buffer' is invalid`. Direct3D 12 (`d3d12/SDL_gpu_d3d12.c` 5927-5972): upload buffers are persistently mapped, download buffers are mapped with `ID3D12Resource_Map` and unmapped with `ID3D12Resource_Unmap`; `cycle` may switch the buffer's memory. Vulkan (`vulkan/SDL_gpu_vulkan.c` 8821-8850): persistently mapped, unmap is a no-op. SDL does not track whether a buffer is mapped.
- S8 `SDL_GenerateMipmapsForGPUTexture` (3086-3126) and `SDL_BlitGPUTexture` (3128-) record outside any pass; push-uniform and debug-label functions may be called inside or outside a pass.
- S9 `SDL_Quit` (`src/SDL.c`) does not touch GPU devices; after it a `GPUDevice` reads as empty and leaks its device (Milestone 12). Video quit unloads the Vulkan loader, so no GPU call may be made after `SDL_Quit` (ending a pass after quit would call through an unloaded loader on Vulkan).

### Design (design reference §3 item 1.4 rows `GPUCommandBuffer`, Passes, `GPUTransferBuffer::Map`; §4 row "Command buffer → open pass, swapchain texture: both invalid after submit → Guard tracked by the buffer"; project plan Techniques "Guard: scoped object made only from an lvalue; ... or is tracked by a move-only subject that ends it first")
- handle forms: `GPUCommandBuffer` stays a move-only owner that keeps a `GPUDevice` copy (Milestone 12, already met — deliverable 1's "holds a share of its device" is verified, not redone). The three passes and `GPUTransferBuffer::Map` are guards tracked by their move-only subject. A swapchain `GPUTexture` is a borrowed handle (`owns()` false; never released).
- mechanism: tracking through a shared heap block, never through raw pointers between wrappers (both the buffer and its passes are movable). The block (`detail::GPUCommandBufferState`, contract B0) is shared by `std::shared_ptr` between the buffer, its tracked passes and its swapchain textures; each pass records the token it was given, and is the open pass only while the block's `openToken` equals it (S1, S2). The transfer buffer and its `Map` share a `GPUTransferBuffer::MapState` the same way (contract M).
- residual rules (documented with `@warning`, not enforced): passes begun or ended with raw SDL calls on `get()`, passes taken over from a raw pointer, and passes given up with `release()` are not tracked; a buffer given up with `release()` and then finished with raw SDL calls; the SDL-struct overloads of upload/download don't know the wrapper and so can't refuse a mapped buffer; `cancel()` after a swapchain acquisition (unchanged rule); use from several threads.

### Required API contract B — GPUCommandBuffer (`include/Sdlx/GPUCommandBuffer.h`, `src/GPUCommandBuffer.cpp`)
B0 (phase 1) the shared block, defined in `include/Sdlx/GPUCommandBuffer.h` inside `namespace Sdlx { namespace detail { ... } }`, before `class GPUCommandBuffer`. Name and fields fixed (DoD greps the struct name):
```cpp
namespace detail
{
//! Bookkeeping that a GPUCommandBuffer shares with the passes it begins and the swapchain textures it acquires
struct GPUCommandBufferState
{
    GPUDevice device;                          //!< A copy of the command buffer's GPUDevice
    bool pending = true;                       //!< False once the buffer is submitted, cancelled, released or destroyed
    std::uint64_t openToken = 0;               //!< The token of the open tracked pass, or 0 if none is open
    std::uint64_t lastToken = 0;               //!< The last token handed out
    SDL_GPURenderPass *renderPass = nullptr;   //!< The open tracked render pass, if it is one
    SDL_GPUCopyPass *copyPass = nullptr;       //!< The open tracked copy pass, if it is one
    SDL_GPUComputePass *computePass = nullptr; //!< The open tracked compute pass, if it is one
};
} // namespace detail
```
At most one of the three pass pointers is non-null, and only while `openToken != 0`.

Class changes (phase 1 unless marked):
```cpp
class GPUCommandBuffer
{
  public:
    // constructors, destructor, move, get, getDevice, release, reset, swap, operator bool: signatures unchanged
    void endPass() noexcept;                                                            // B2 (public)
    // Passes group: begin functions unchanged in signature, B7
    // Commands group: blit gains endPass(), B8
    bool acquireSwapchainTexture(Window const &window, GPUTexture &texture, Uint32 *width = nullptr,
                                 Uint32 *height = nullptr);                             // S1-S3 (phase 2)
    bool waitAndAcquireSwapchainTexture(Window const &window, GPUTexture &texture, Uint32 *width = nullptr,
                                        Uint32 *height = nullptr);                      // S1-S3 (phase 2)
  private:
    friend class GPURenderPass;
    friend class GPUCopyPass;
    friend class GPUComputePass;
    std::shared_ptr<detail::GPUCommandBufferState> track() noexcept;                    // B1
    void closeState() noexcept;                                                         // B3
    static void finish(SDL_GPUCommandBuffer *commandBuffer, bool swapchainAcquired) noexcept; // unchanged
    GPUDevice device_;                                     //!< unchanged, first
    SDL_GPUCommandBuffer *commandBuffer_ = nullptr;        //!< unchanged
    bool swapchainAcquired_ = false;                       //!< unchanged
    std::shared_ptr<detail::GPUCommandBufferState> state_; //!< Shared with the tracked pass and swapchain textures; created on first use
};
```
Includes added: `<cstdint>`, `<memory>`; phase 2 adds `"GPUTexture.h"`. Keep the existing includes.
- B1 `track()`: `if (get() == nullptr) return nullptr;` (no error set). If `state_ == nullptr`: `try { auto s = std::make_shared<detail::GPUCommandBufferState>(); s->device = device_; state_ = std::move(s); } catch (std::bad_alloc const &) { SDL_OutOfMemory(); return nullptr; }`. Return `state_`. The block is created lazily (first pass or swapchain acquisition), so the constructors stay as they are.
- B2 `endPass()`: if `state_ == nullptr` or `state_->openToken == 0` → return, NO SDL call. Else, only if `get() != nullptr` (current session, device alive): call `SDL_EndGPURenderPass(state_->renderPass)` / `SDL_EndGPUCopyPass(state_->copyPass)` / `SDL_EndGPUComputePass(state_->computePass)` for whichever is non-null. Then always: `openToken = 0` and all three pointers `nullptr`. The pass object then reads as empty (P2). Doc: ends the pass begun through Sdlx on this buffer that is still open, if any (a pass begun with a raw SDL call is unknown to it); the other functions call it themselves where SDL requires no open pass.
- B3 `closeState()`: `if (state_ != nullptr) { state_->pending = false; state_.reset(); }` — swapchain textures of this buffer read as empty from then on (T2).
- B4 destructor: `endPass(); finish(get(), swapchainAcquired_); closeState();` (behavior to preserve: a pending buffer is cancelled, or submitted if it acquired a swapchain texture; nothing after `SDL_Quit`).
- B5 `release()`: `endPass(); closeState();` then as now (`result = get(); commandBuffer_ = nullptr; swapchainAcquired_ = false; device_.reset(); return result;`). `submit()`, `submitAndAcquireFence()`, `cancel()` keep their bodies (`GPUDevice device = device_;` then the SDL call on `release()`), so each ends the open pass first and leaves the stale pass and the swapchain textures empty; the buffer is invalid afterwards even on failure (preserved). Doc of `release()`: ends the open tracked pass first, so the returned buffer has no tracked pass in progress; swapchain textures acquired through this wrapper read as empty.
- B6 move ctor additionally moves `state_`; `swap` additionally swaps `state_`; move assignment unchanged (moved + swap: the old buffer is finished by `moved`'s destructor, B4). Moving a buffer keeps its passes tracked (they share the block, not the wrapper).
- B7 `beginRenderPass(...)` → `return GPURenderPass(*this, colorTargets, count, depthStencilTarget);`, `beginCopyPass()` → `return GPUCopyPass(*this);`, `beginComputePass(...)` → `return GPUComputePass(*this, storageTextures, storageTextureCount, storageBuffers, storageBufferCount);`. Group doc: beginning a pass ends the open one first.
- B8 `blit(info)`: `endPass(); SDL_BlitGPUTexture(get(), &info);` (S3, S8). Push-uniform and debug-label functions unchanged.
- B9 class doc: REMOVE the reversed `@warning` (Context). Add: the buffer tracks the pass begun through it that is still open, and ends it before another pass begins, before `blit`, a swapchain acquisition or `GPUTexture::generateMipmaps`, and before the buffer is submitted, cancelled, released or destroyed; the stale pass object then reads as empty. `@warning`s: a pass begun with a raw SDL call on `get()`, taken over from a raw pointer, or given up with `release()` is not tracked — end it before the buffer does any of those; keep the thread warning and the swapchain-textures-through-raw-calls warning.

S (phase 2) swapchain functions (`src/GPUCommandBuffer.cpp`):
- S1 `acquireSwapchainTexture(window, texture, width, height)`: `texture.reset();` `endPass();` `std::shared_ptr<detail::GPUCommandBufferState> state = track();` `if (get() != nullptr && state == nullptr) return false;` (out of memory). `SDL_GPUTexture *raw = nullptr; bool const result = SDL_AcquireGPUSwapchainTexture(get(), window.get(), &raw, width, height);` `if (raw != nullptr) { swapchainAcquired_ = true; texture = GPUTexture(device_, raw, std::move(state)); }` (the private borrowed constructor, T2) `return result;`.
- S2 `waitAndAcquireSwapchainTexture`: same with `SDL_WaitAndAcquireGPUSwapchainTexture`.
- S3 doc: `texture` receives a borrowed `GPUTexture` (`owns()` false; it never releases the texture, which belongs to SDL) that reads as empty once this buffer is submitted, cancelled, released or destroyed, or an empty one if none is available (not a failure); whatever `texture` held before is released first; an open tracked pass is ended first. Remove the `SDL_GPUTexture *&` forms entirely (DoD greps).

### Required API contract P — passes (phase 1). `X` = `Render` / `Copy` / `Compute`; raw type `SDL_GPUXPass`; member `renderPass_` / `copyPass_` / `computePass_`; SDL `SDL_BeginGPUXPass` / `SDL_EndGPUXPass`
Header additions: `#include <cstdint>`, `#include <memory>`; before the class, inside `namespace Sdlx`: `class GPUCommandBuffer;` and `namespace detail { struct GPUCommandBufferState; }` (forward declarations; the pass headers do NOT include `GPUCommandBuffer.h`, which includes them). `src/GPUXPass.cpp` includes `"GPUCommandBuffer.h"`.
```cpp
class GPURenderPass
{
  public:
    GPURenderPass(GPUCommandBuffer &commandBuffer, SDL_GPUColorTargetInfo const *colorTargets, Uint32 count,
                  SDL_GPUDepthStencilTargetInfo const *depthStencilTarget = nullptr);       // P1, in .cpp
    explicit GPURenderPass(SDL_GPURenderPass *renderPass = nullptr) noexcept;               // take-over, untracked (inline is fine)
    ~GPURenderPass();                                                                       // P3, in .cpp
    GPURenderPass(GPURenderPass const &) = delete;
    GPURenderPass &operator=(GPURenderPass const &) = delete;
    GPURenderPass(GPURenderPass &&other) noexcept;                                          // P4, in .cpp
    GPURenderPass &operator=(GPURenderPass &&other) noexcept;                               // P4, in .cpp
    SDL_GPURenderPass *get() const noexcept;                                                // P2, in .cpp
    SDL_GPURenderPass *release() noexcept;                                                  // P5
    void reset(SDL_GPURenderPass *renderPass = nullptr) noexcept;                           // P6
    void end() noexcept { reset(); }
    void swap(GPURenderPass &other) noexcept;                                               // P7
    friend void swap(GPURenderPass &a, GPURenderPass &b) noexcept { a.swap(b); }
    explicit operator bool() const noexcept { return get() != nullptr; }
    // every existing State/Bindings/Drawing function: same signature, passes get() (P8)
  private:
    std::shared_ptr<detail::GPUCommandBufferState> state_; //!< Shared with the command buffer while tracked; empty otherwise
    std::uint64_t token_ = 0;                              //!< The token the command buffer gave this pass
    SDL_GPURenderPass *renderPass_ = nullptr;              //!< The pass to end
};
```
`GPUCopyPass`: begin ctor `explicit GPUCopyPass(GPUCommandBuffer &commandBuffer);`. `GPUComputePass`: begin ctor `GPUComputePass(GPUCommandBuffer &commandBuffer, SDL_GPUStorageTextureReadWriteBinding const *storageTextures, Uint32 storageTextureCount, SDL_GPUStorageBufferReadWriteBinding const *storageBuffers, Uint32 storageBufferCount);`. The raw `SDL_GPUCommandBuffer *` begin constructors are REMOVED (DoD greps).
- P1 begin ctor: `commandBuffer.endPass();` `std::shared_ptr<detail::GPUCommandBufferState> state = commandBuffer.track();` `if (commandBuffer.get() != nullptr && state == nullptr) return;` (empty; `Out of memory`). `SDL_GPUXPass *pass = SDL_BeginGPUXPass(commandBuffer.get(), <args>);` `if (pass == nullptr) return;` (empty; SDL's error — for an empty buffer `Parameter 'command_buffer' is invalid`). Else `state->xPass = pass; state->openToken = ++state->lastToken; token_ = state->openToken; xPass_ = pass; state_ = std::move(state);`. Beginning ends the open pass even if the new begin then fails. Doc: begins a pass on the buffer, ending the buffer's open pass first; on failure the pass is empty (call `SDL_GetError`).
- P2 `get()`: `if (state_ == nullptr) return xPass_;` (empty, or taken over: untracked) `return state_->openToken == token_ && state_->device.get() != nullptr ? xPass_ : nullptr;` — empty once the buffer ended the pass (another pass, finish, `endPass`), and after `SDL_Quit` or the death of a borrowed device (S9).
- P3 destructor: `if (SDL_GPUXPass *pass = get()) { SDL_EndGPUXPass(pass); }` then, if `state_ != nullptr && state_->openToken == token_`: `state_->openToken = 0; state_->xPass = nullptr;`. A stale or empty pass makes NO SDL call; never `SDL_EndGPUXPass(nullptr)`. (A private helper `void untrack() noexcept` for the second part is allowed.)
- P4 move ctor: `state_(std::move(other.state_)), token_(std::exchange(other.token_, 0)), xPass_(std::exchange(other.xPass_, nullptr))`. Move assignment: `if (this != &other) { GPUXPass moved(std::move(other)); swap(moved); } return *this;` (the old pass is ended by `moved`'s destructor; self-move keeps the pass — existing test `MoveAssignmentTransfersTheDutyToEnd`). The old form `reset(other.release())` must NOT be kept: `release` stops the tracking.
- P5 `release()`: `SDL_GPUXPass *result = get();` untrack as in P3 (only if the token matches), then `state_.reset(); token_ = 0; xPass_ = nullptr; return result;`. Doc `@warning`: the duty to end the pass passes to the caller and the command buffer no longer tracks it — end it (`SDL_EndGPUXPass`) before another pass begins on the buffer or the buffer is finished.
- P6 `reset(pass)`: `if (pass != nullptr && pass == get()) return;` (the same pass: nothing — existing test `TakesOverAPass`). Else `GPUXPass taken(pass); swap(taken);` (the old pass ends in `taken`'s destructor; the new one is untracked).
- P7 `swap`: swaps `state_`, `token_`, `xPass_`.
- P8 rule 8: every SDL call in the pass headers and sources passes `get()` or a local from it. After phase 1, `grep -cE 'SDL_[A-Za-z0-9_]+\((renderPass_|copyPass_|computePass_)[,)]'` over the six pass files prints 0 for each.
- P9 take-over ctor doc `@warning`: the pass isn't tracked by its command buffer; end it before another pass begins or the buffer is finished. The phrase `before beginning another pass on the` must not appear in any pass header afterwards (DoD grep); likewise `Declaring the passes after the GPUCommandBuffer` in `GPUCommandBuffer.h` and `The GPUTransferBuffer must keep its` in `GPUTransferBuffer.h`. Class doc: REMOVE the reversed ordering `@warning` (keep "Use ... only on the thread that acquired the command buffer" as its own `@warning`); state that a pass is begun from a `GPUCommandBuffer`, which tracks it while it is open and ends it before another pass begins or the buffer is finished, after which the pass object reads as empty and its destructor does nothing. `GPUComputePass` keeps its `@warning` that reads and writes within a compute pass are not synchronized.

### Required API contract T — GPUTexture (`include/Sdlx/GPUTexture.h`, `src/GPUTexture.cpp`)
- T1 (phase 1) `void generateMipmaps(GPUCommandBuffer &commandBuffer);` replaces the raw-pointer form; declared in the header (forward-declare `class GPUCommandBuffer;` before the class), defined in `src/GPUTexture.cpp` (which includes `"GPUCommandBuffer.h"`): `commandBuffer.endPass(); SDL_GenerateMipmapsForGPUTexture(commandBuffer.get(), get());`. Doc: records outside any pass, so it ends the buffer's open tracked pass first; keep the existing `@note` about levels and usage.
- T2 (phase 2) borrowed form. Header: forward-declare `namespace detail { struct GPUCommandBufferState; }`; `#include <memory>`. Add:
  ```cpp
  public:
    bool owns() const noexcept;   // scope_ == nullptr && get() != nullptr
  private:
    friend class GPUCommandBuffer;
    // A borrowed swapchain texture of a command buffer: never released, empty once the buffer is finished
    GPUTexture(GPUDevice const &device, SDL_GPUTexture *texture,
               std::shared_ptr<detail::GPUCommandBufferState> scope) noexcept;
    std::shared_ptr<detail::GPUCommandBufferState> scope_; //!< Set for a swapchain texture: the command buffer's state
  ```
  The private ctor keeps `device` (copy), `texture`, `scope` and a zeroed `info_` (SDL can't report a swapchain texture's description) — only if `texture != nullptr` and `device.get() != nullptr`; otherwise empty.
  - `get()`: `device_.get() != nullptr && (scope_ == nullptr || scope_->pending) ? texture_ : nullptr` (defined in the .cpp, which includes `"GPUCommandBuffer.h"`).
  - destructor: releases (`SDL_ReleaseGPUTexture(device_.get(), texture)`) only when `scope_ == nullptr` and `get() != nullptr`; a borrowed texture makes NO SDL call, ever.
  - move ctor/assign and `swap` include `scope_`; `release()` returns `get()` and empties the texture (clears `scope_` too; doc: a borrowed texture's pointer carries no ownership); `reset()` empties without an SDL call for a borrowed texture; `reset(device, texture, info)` adopts as an owner (clears `scope_`); `setName` unchanged (through `get()`); `getDevice()` returns `device_`.
  - class doc: a `GPUTexture` is either an owner or (from `GPUCommandBuffer::acquireSwapchainTexture` / `waitAndAcquireSwapchainTexture`) a borrowed swapchain texture that SDL owns, which is never released and reads as empty once its command buffer is finished; `owns()` tells them apart. Keep `@warning Don't wrap a swapchain texture ...` (it concerns the take-over constructor) and point to the swapchain functions.

### Required API contract M — GPUTransferBuffer::Map tracking (phase 2; `include/Sdlx/GPUTransferBuffer.h`, `src/GPUTransferBuffer.cpp`)
```cpp
class GPUTransferBuffer
{
  private:
    //! What a GPUTransferBuffer shares with its Map
    struct MapState
    {
        std::uint64_t mappedToken = 0; //!< The token of the live Map, or 0 if the buffer isn't mapped
        std::uint64_t lastToken = 0;   //!< The last token handed out
    };
  public:
    // ... existing members unchanged ...
    bool isMapped() const noexcept;   // M1
    class Map
    {
      public:
        ~Map();                                                         // M4
        Map(Map const &) = delete;
        Map &operator=(Map const &) = delete;
        explicit operator bool() const noexcept { return data() != nullptr; }
        void *data() const noexcept;                                    // M3: data_ while live, else nullptr
        Uint32 size() const noexcept;                                   // M3: size_ while live, else 0
      private:
        friend class GPUTransferBuffer;
        Map(GPUTransferBuffer &transferBuffer, bool cycle);             // M2, in .cpp
        bool live() const noexcept;                                     // M3
        GPUDevice device_;                                //!< A copy of the device that created the transfer buffer
        std::shared_ptr<MapState> state_;                 //!< Shared with the transfer buffer
        std::uint64_t token_ = 0;                         //!< The token the transfer buffer gave this Map
        SDL_GPUTransferBuffer *transferBuffer_ = nullptr; //!< The mapped transfer buffer
        void *data_ = nullptr;                            //!< The mapped memory, or nullptr if the mapping failed
        Uint32 size_ = 0;                                 //!< The size of the mapped memory, if known
    };
    [[nodiscard]] Map map(bool cycle) & { return Map(*this, cycle); }
    Map map(bool cycle) && = delete;
  private:
    void unmap() noexcept;                                // M5
    GPUDevice device_;                                    // unchanged, first
    SDL_GPUTransferBuffer *transferBuffer_ = nullptr;     // unchanged
    SDL_GPUTransferBufferCreateInfo info_;                // unchanged
    std::shared_ptr<MapState> mapState_;                  //!< Shared with the live Map; created on first map
};
```
(`MapState` must be declared before `class Map`; a private nested struct is reachable from the nested `Map`.) Includes added: `<cstdint>`, `<memory>`.
- M1 `isMapped()`: `get() != nullptr && mapState_ != nullptr && mapState_->mappedToken != 0`.
- M2 `Map(transferBuffer, cycle)`: `SDL_GPUTransferBuffer *raw = transferBuffer.get();` If `raw != nullptr && transferBuffer.isMapped()` → `SDL_SetError("The transfer buffer is already mapped");` return (invalid Map, NO SDL call). If `raw != nullptr && transferBuffer.mapState_ == nullptr` → create it (`std::make_shared<MapState>()`; `std::bad_alloc` → `SDL_OutOfMemory()`, return). `void *data = SDL_MapGPUTransferBuffer(transferBuffer.device_.get(), raw, cycle);` (an empty buffer gets SDL's error: `Invalid GPU device`) — `nullptr` → return. Else `device_ = transferBuffer.device_; state_ = transferBuffer.mapState_; token_ = ++state_->lastToken; state_->mappedToken = token_; transferBuffer_ = raw; data_ = data; size_ = transferBuffer.info_.size;`.
- M3 `live()`: `data_ != nullptr && state_ != nullptr && state_->mappedToken == token_ && device_.get() != nullptr`. `data()` → `live() ? data_ : nullptr`; `size()` → `live() ? size_ : 0`.
- M4 `~Map()`: if `live()` → `SDL_GPUTransferBuffer *transferBuffer = transferBuffer_; SDL_UnmapGPUTransferBuffer(device_.get(), transferBuffer); state_->mappedToken = 0;`. A stale Map (its buffer unmapped it) or one after `SDL_Quit` makes NO SDL call.
- M5 `unmap()` (private): `if (isMapped()) { SDL_UnmapGPUTransferBuffer(device_.get(), get()); mapState_->mappedToken = 0; }`. Called FIRST by the destructor (before `SDL_ReleaseGPUTransferBuffer`) and by `release()`; `reset()`, `reset(...)` and move assignment reach it through the destructor of the temporary they swap with. The live `Map` then reads as empty and its destructor does nothing.
- M6 `release()`: `unmap();` then as now, plus `mapState_.reset();`. Move ctor moves `mapState_`; `swap` swaps it (a `Map` stays valid across moves of its buffer — the block moves, not the Map). `reset(device, raw, info)` with `raw == transferBuffer_` changes nothing (the mapping stays).
- M7 docs: REMOVE the reversed `@warning` (Context); the Map doc states: made only by `map`; `map` refuses a buffer that is already mapped (`The transfer buffer is already mapped`); the transfer buffer unmaps before it releases or gives up its SDL_GPUTransferBuffer, after which the Map reads as empty; the `GPUCopyPass` upload and download overloads that take a `GPUTransferBuffer` refuse a mapped one; the data pointer must not be used after the Map is destroyed or reads as empty (`@warning`, residual); keep `@warning The memory belongs to the graphics driver. Don't free it.` `isMapped` doc: true while a `Map` of this buffer is live.

### Required API contract W — wrapper overloads (phase 2)
Every new function below returns `bool`: `false` when refused (with the error named), `true` once the call has been passed to SDL (SDL reports no failure for these). Checks run in the order listed; a refused call makes NO SDL call. The existing SDL-struct functions stay unchanged in signature (they now pass `get()`, P8).
- W1 `GPURenderPass` (include `"GPUSampler.h"`, `"GPUTexture.h"` in addition to its includes). For every function: first `if (get() == nullptr) return SDL_InvalidParamError("render_pass");` (SDL_InvalidParamError returns false), then each wrapper argument in parameter order: empty → `SDL_InvalidParamError("buffer")` / `("texture")` / `("sampler")`.
  ```cpp
  bool bindVertexBuffer(Uint32 slot, GPUBuffer const &buffer, Uint32 offset = 0);              // SDL_BindGPUVertexBuffers(get(), slot, &binding, 1), binding {buffer.get(), offset}
  bool bindIndexBuffer(GPUBuffer const &buffer, SDL_GPUIndexElementSize elementSize, Uint32 offset = 0); // SDL_BindGPUIndexBuffer(get(), &binding, elementSize)
  bool bindVertexSampler(Uint32 slot, GPUTexture const &texture, GPUSampler const &sampler);  // SDL_BindGPUVertexSamplers(get(), slot, &binding, 1), binding {texture.get(), sampler.get()}
  bool bindVertexStorageTexture(Uint32 slot, GPUTexture const &texture);                     // SDL_BindGPUVertexStorageTextures(get(), slot, &raw, 1)
  bool bindVertexStorageBuffer(Uint32 slot, GPUBuffer const &buffer);                        // SDL_BindGPUVertexStorageBuffers(get(), slot, &raw, 1)
  bool bindFragmentSampler(Uint32 slot, GPUTexture const &texture, GPUSampler const &sampler);
  bool bindFragmentStorageTexture(Uint32 slot, GPUTexture const &texture);
  bool bindFragmentStorageBuffer(Uint32 slot, GPUBuffer const &buffer);
  ```
- W2 `GPUComputePass` (include `"GPUSampler.h"`, `"GPUTexture.h"`); pass check `SDL_InvalidParamError("compute_pass")`:
  ```cpp
  bool bindSampler(Uint32 slot, GPUTexture const &texture, GPUSampler const &sampler);   // SDL_BindGPUComputeSamplers(get(), slot, &binding, 1)
  bool bindStorageTexture(Uint32 slot, GPUTexture const &texture);                      // SDL_BindGPUComputeStorageTextures(get(), slot, &raw, 1)
  bool bindStorageBuffer(Uint32 slot, GPUBuffer const &buffer);                         // SDL_BindGPUComputeStorageBuffers(get(), slot, &raw, 1)
  ```
- W3 `GPUCopyPass` (include `"GPUBuffer.h"`, `"GPUTexture.h"`, `"GPUTransferBuffer.h"`); pass check `SDL_InvalidParamError("copy_pass")`; then the wrappers in parameter order (`"source"` for the first wrapper, `"destination"` for the second); then, for the `GPUTransferBuffer` argument, `isMapped()` → `return SDL_SetError("The transfer buffer is mapped");`:
  ```cpp
  bool uploadToBuffer(GPUTransferBuffer const &source, Uint32 sourceOffset, GPUBuffer const &destination,
                      Uint32 destinationOffset, Uint32 size, bool cycle);
      // SDL_GPUTransferBufferLocation{source.get(), sourceOffset}, SDL_GPUBufferRegion{destination.get(), destinationOffset, size}
  bool uploadToTexture(GPUTransferBuffer const &source, SDL_GPUTextureTransferInfo const &layout,
                       GPUTexture const &destination, SDL_GPUTextureRegion const &region, bool cycle);
      // copies of layout and region with layout.transfer_buffer = source.get() and region.texture = destination.get()
  bool downloadFromBuffer(GPUBuffer const &source, Uint32 sourceOffset, Uint32 size,
                          GPUTransferBuffer const &destination, Uint32 destinationOffset);
  bool downloadFromTexture(GPUTexture const &source, SDL_GPUTextureRegion const &region,
                           GPUTransferBuffer const &destination, SDL_GPUTextureTransferInfo const &layout);
      // copies with region.texture = source.get() and layout.transfer_buffer = destination.get()
  ```
  Doc: the pointer fields of `layout` and `region` are ignored; the wrappers supply them.
- W4 docs: each overload says it refuses an empty wrapper (and a mapped transfer buffer, W3) and returns false; why: SDL doesn't check the resources inside a binding or transfer struct on a normal device and the backend would dereference NULL (S4), and SDL requires a transfer buffer to be unmapped before a copy uses it (S7).
- W5 `GPUCopyPass` class doc: replace the `@warning Unmap a transfer buffer ...` with: the overloads that take a `GPUTransferBuffer` refuse a mapped one; with the SDL-struct overloads, destroy the `GPUTransferBuffer::Map` before recording a copy that uses the transfer buffer (`@warning`, residual).

### Required tests (names fixed; the DoD lists them)
- X0 (phase 1) tripwire appended to `test/LifetimeTest.cpp` in the existing fixture `LifetimeSdlBehaviorGPU` (raw SDL only; a `// Answer: ...` line above it): `EachPassOfAKindHasOnePointer` — `SDL_GPUCommandBuffer *cb = SDL_AcquireGPUCommandBuffer(device_)` (ASSERT non-null); `SDL_GPUCopyPass *a = SDL_BeginGPUCopyPass(cb); SDL_EndGPUCopyPass(a); SDL_GPUCopyPass *b = SDL_BeginGPUCopyPass(cb); EXPECT_EQ(a, b); SDL_EndGPUCopyPass(b);` the same for compute passes (`SDL_BeginGPUComputePass(cb, nullptr, 0, nullptr, 0)`); `EXPECT_TRUE(SDL_SubmitGPUCommandBuffer(cb));`. Answer line: `// Answer: every pass of one kind on one command buffer has the same pointer (it is embedded in the buffer), so a pass's identity needs a token.` A failure is an SDL finding (escalate), not something to work around.
- `GPUCommandBufferLifetime` (fixture in `test/GPUCommandBufferTest.cpp`; members `GPUDevice device_; Window window_; GPUCommandBuffer commands_;` in that order; `SetUp`: hint `dummy`, `device_ = GPUDevice(ALL_FORMATS, false)` or skip, `commands_ = device_.acquireCommandBuffer()` ASSERT; `TearDown`: `commands_.reset(); window_.reset(); device_.reset(); SDL_Quit();`; tests declare their passes/textures as locals so they go before `TearDown`). Phase 1, each with at least these assertions (`unchanged` = the "No SDL call" check):
  - `BeginningAPassEndsTheOpenPass`: `GPUCopyPass first(commands_);` ASSERT; `GPUComputePass second(commands_, nullptr, 0, nullptr, 0);` ASSERT → `EXPECT_FALSE(first)`, `first.get() == nullptr`; unchanged across `first.end(); first.reset();`; `second.end();` `EXPECT_TRUE(commands_.submit())`.
  - `SubmitEndsTheOpenPass`: copy pass open; `EXPECT_TRUE(commands_.submit())` → pass false; unchanged across `pass.reset()`.
  - `CancelEndsTheOpenPass`: same with `cancel()`.
  - `DestroyingTheBufferEndsTheOpenPass`: `GPUCopyPass pass; { GPUCommandBuffer c = device_.acquireCommandBuffer(); pass = GPUCopyPass(c); ASSERT_TRUE(pass); }` → `EXPECT_FALSE(pass)`; unchanged across `pass.reset()`.
  - `ReleaseEndsTheOpenPass`: copy pass open; `SDL_GPUCommandBuffer *raw = commands_.release();` → pass false; `EXPECT_TRUE(SDL_SubmitGPUCommandBuffer(raw))` (no pass in progress).
  - `EndPassEndsTheOpenPass`: copy pass open; `commands_.endPass();` → pass false; unchanged across a second `commands_.endPass()` and `pass.end()`; a new `GPUCopyPass(commands_)` is true; `EXPECT_TRUE(commands_.submit())`.
  - `BlitEndsTheOpenPass`: two 4x4 RGBA8 textures with `SAMPLER | COLOR_TARGET` usage (1 level); copy pass open; `commands_.blit(info)` (as the existing `Blits` test builds it) → pass false; `EXPECT_TRUE(commands_.submit())`.
  - `GenerateMipmapsEndsTheOpenPass`: a 4x4 RGBA8 texture with `SAMPLER | COLOR_TARGET` usage and `num_levels = 2`; copy pass open; `texture.generateMipmaps(commands_);` → pass false; `EXPECT_TRUE(commands_.submit())`.
  - `MovingTheBufferKeepsThePassTracked`: copy pass open; `GPUCommandBuffer moved(std::move(commands_));` → pass still true; `EXPECT_TRUE(moved.submit())` → pass false.
  - `IsEmptyAfterQuitWithAnOpenPass`: copy pass open; `SDL_Quit();` → pass false and `commands_` false; unchanged across `pass.reset(); commands_.reset(); device_.reset();`.
- `GPUCommandBufferLifetime` phase 2 swapchain tests (names contain `Swapchain`; helper in the fixture: `window_ = Window("test", 8, 8, SDL_WINDOW_HIDDEN);` ASSERT; `if (!device_.claimWindow(window_)) GTEST_SKIP() << "The video driver can't give a GPU device a swapchain: " << SDL_GetError();` — skip from the helper as the Milestone 12 `claimWindowOrSkip()` does (`if (IsSkipped() || HasFatalFailure()) return;` after calling it); after acquiring, `if (!texture) GTEST_SKIP() << "No swapchain texture is available";`). They SKIP headless and in WSL; they RUN with `SDL_VIDEO_DRIVER=windows` (DoD requires 0 skipped there):
  - `SwapchainTextureIsBorrowed`: `GPUTexture texture; ASSERT_TRUE(commands_.acquireSwapchainTexture(window_, texture)) << SDL_GetError();` (skip if empty) → `EXPECT_FALSE(texture.owns())`, `texture.getDevice().get() == device_.get()`; an owned texture from `device_.createTexture(...)` has `owns()` true; `EXPECT_TRUE(commands_.submit())`.
  - `SwapchainTextureIsEmptyAfterSubmit`: acquire; `EXPECT_TRUE(commands_.submit())` → `EXPECT_FALSE(texture)`, `texture.get() == nullptr`; unchanged across `texture.reset()`.
  - `SwapchainTextureIsEmptyAfterTheBufferIsDestroyed`: `GPUTexture texture; { GPUCommandBuffer c = device_.acquireCommandBuffer(); ASSERT_TRUE(c.acquireSwapchainTexture(window_, texture)); (skip if empty) }` (the destructor submits) → `EXPECT_FALSE(texture)`.
  - `SwapchainAcquisitionEndsTheOpenPass`: copy pass open; `acquireSwapchainTexture(window_, texture)` → pass false (whatever the texture); `EXPECT_TRUE(commands_.submit())`.
  - `WaitedSwapchainTextureIsEmptyAfterSubmit`: as `SwapchainTextureIsEmptyAfterSubmit` with `waitAndAcquireSwapchainTexture`.
- `GPUPassLifetime` (phase 1; one fixture class per file, anonymous namespace; members `GPUDevice device_; GPUCommandBuffer commands_;` plus, in `test/GPURenderPassTest.cpp`, a 4x4 RGBA8 `COLOR_TARGET` texture `target_` and a helper returning an `SDL_GPUColorTargetInfo` that clears it (`load_op = CLEAR`, `store_op = STORE`); `SetUp`: hint `dummy`, device or skip, `commands_ = device_.acquireCommandBuffer()` ASSERT, target ASSERT; `TearDown`: `commands_.reset(); target_.reset(); device_.reset(); SDL_Quit();`):
  - `test/GPURenderPassTest.cpp`: `RenderPassIsEmptyOnceAnotherPassBegins` (render pass open; `GPUCopyPass next(commands_)` ASSERT → render pass false; unchanged across its `end()`); `RenderPassIsEmptyAfterSubmit` (open; `submit()` true → false; unchanged across `reset()`); `RenderPassMoveKeepsTheTracking` (open; `GPURenderPass b(std::move(a))` → b true; `commands_.endPass()` → b false); `RenderPassReleaseStopsTheTracking` (open; `SDL_GPURenderPass *raw = a.release()` non-null; `commands_.endPass()` must not end it: unchanged across it; `SDL_EndGPURenderPass(raw)`; `EXPECT_TRUE(commands_.submit())`); `RenderPassOnAnEmptyBufferBeginsNothing` (`GPUCommandBuffer none; GPURenderPass p(none, &target, 1);` → false, `SDL_GetError()` == `Parameter 'command_buffer' is invalid`).
  - `test/GPUCopyPassTest.cpp`: `CopyPassIsEmptyOnceAnotherPassBegins` (copy open; `GPUComputePass next(commands_, nullptr, 0, nullptr, 0)` ASSERT → copy false); `CopyPassIsEmptyAfterCancel` (open; `cancel()` true → false; unchanged across `reset()`); `CopyPassMoveAssignmentKeepsTheTracking` (open `a`; `GPUCopyPass b; b = std::move(a);` → b true, a false; `commands_.endPass()` → b false); `CopyPassOnAnEmptyBufferBeginsNothing` (`GPUCommandBuffer none; GPUCopyPass p(none);` → false, error `Parameter 'command_buffer' is invalid`).
  - `test/GPUComputePassTest.cpp`: `ComputePassIsEmptyOnceAnotherPassBegins` (compute open with no bindings; `GPUCopyPass next(commands_)` → compute false); `ComputePassIsEmptyAfterSubmit`; `ComputePassOnAnEmptyBufferBeginsNothing` (error `Parameter 'command_buffer' is invalid`); `ComputePassIsEmptyAfterQuit` (open; `SDL_Quit();` → false; unchanged across `pass.reset(); commands_.reset(); device_.reset();`).
  - each pass file also gains `static_assert`s: `std::is_constructible_v<GPUXPass, GPUCommandBuffer &, <begin args>>`, `!std::is_constructible_v<GPUXPass, SDL_GPUCommandBuffer *, <begin args>>`, and `!std::is_constructible_v<GPUXPass, GPUCommandBuffer, <begin args>>` (no temporary buffer); the existing `static_assert`s stay.
- Phase 1 rewrites (same assertions, new API; names unchanged): `GPURenderPassTest.BeginningWithoutACommandBufferFails` → `Sdlx::GPUCommandBuffer none; GPURenderPass p(none, nullptr, 0); EXPECT_FALSE(p);` (likewise `GPUCopyPass p(none);`, `GPUComputePass p(none, nullptr, 0, nullptr, 0);`); every `GPUXPass x(commands.get(), ...)` → `GPUXPass x(commands, ...)` (including the two `GPUCopyPass copyPass(commands.get())` in `test/GPUComputePassTest.cpp`); `GPUTextureWithDeviceTest.GenerateMipmaps` → `t.generateMipmaps(commands);`. `test/GPUTextureTest.cpp` also gains `static_assert(!std::is_invocable_v<decltype(&Sdlx::GPUTexture::generateMipmaps), Sdlx::GPUTexture &, SDL_GPUCommandBuffer *>, "...")`.
- Phase 2 rewrite: `GPUCommandBufferWithDeviceTest.NoSwapchainWithoutAWindow` → `GPUTexture texture; EXPECT_FALSE(commands.acquireSwapchainTexture(Window(), texture)); EXPECT_FALSE(texture); EXPECT_FALSE(commands.waitAndAcquireSwapchainTexture(Window(), texture)); EXPECT_FALSE(texture);` (keep the closing comment).
- `GPUTransferBufferLifetime` (phase 2; fixture in `test/GPUTransferBufferTest.cpp`; members `GPUDevice device_;`; `SetUp`/`TearDown` as the file's `GPUResourceLifetime`; an upload transfer buffer of 64 bytes per test unless stated):
  - `MapIsTrackedByItsBuffer`: `EXPECT_FALSE(t.isMapped())`; `{ auto map = t.map(false); ASSERT_TRUE(map); EXPECT_TRUE(t.isMapped()); }` → `EXPECT_FALSE(t.isMapped())`.
  - `MappingAMappedBufferFails`: `auto a = t.map(false);` ASSERT; `auto b = t.map(false);` → `EXPECT_FALSE(b)`, `SDL_GetError()` == `The transfer buffer is already mapped`, `EXPECT_TRUE(a)`.
  - `ResetUnmapsFirst`: map; `t.reset();` → `EXPECT_FALSE(map)`, `map.data() == nullptr`, `map.size() == 0u`; unchanged across the Map's destruction (put the Map in an inner scope with the reset inside it).
  - `DestroyingTheBufferUnmapsFirst`: `auto holder = std::make_unique<GPUTransferBuffer>(device_, info);` `auto map = holder->map(false);` ASSERT; `holder.reset();` → `EXPECT_FALSE(map)`; unchanged across the Map's destruction.
  - `ReleaseUnmapsFirst`: map; `GPUDevice keep = t.getDevice(); SDL_GPUTransferBuffer *raw = t.release();` → `EXPECT_FALSE(map)`; after the Map's scope `SDL_ReleaseGPUTransferBuffer(keep.get(), raw);`.
  - `MoveKeepsTheMap`: map; `GPUTransferBuffer moved(std::move(t));` → `EXPECT_TRUE(map)`, `EXPECT_TRUE(moved.isMapped())`; after the Map's scope `EXPECT_FALSE(moved.isMapped())`.
  - `IsEmptyAfterQuitWithAMap`: map; `SDL_Quit();` → `EXPECT_FALSE(map)`, `EXPECT_FALSE(t.isMapped())`; unchanged across the Map's destruction, `t.reset()` and `device_.reset()`.
  - `UploadRefusesAMappedBuffer`: upload transfer buffer and a 64-byte `GPUBuffer` (`SDL_GPU_BUFFERUSAGE_VERTEX`); `GPUCommandBuffer commands = device_.acquireCommandBuffer(); GPUCopyPass pass(commands);` ASSERT; with a live Map: `EXPECT_FALSE(pass.uploadToBuffer(upload, 0, buffer, 0, 64, false))`, error `The transfer buffer is mapped`; after the Map's scope: `EXPECT_TRUE(pass.uploadToBuffer(upload, 0, buffer, 0, 64, false))`; `pass.end(); EXPECT_TRUE(commands.submit())`.
  - `DownloadRefusesAMappedBuffer`: the same with a download transfer buffer and `downloadFromBuffer(buffer, 0, 64, download, 0)`.
- Phase 2 tests in the existing device fixtures (they run headless on Windows; on Vulkan only where their fixture runs):
  - `GPURenderPassWithDeviceTest.WrapperBindingsRefuseEmptyWrappers`: a render pass on the fixture's target; `EXPECT_FALSE(pass.bindVertexBuffer(0, GPUBuffer()))` with error `Parameter 'buffer' is invalid`; `EXPECT_FALSE(pass.bindFragmentSampler(0, GPUTexture(), sampler))` with `Parameter 'texture' is invalid` (a real `GPUSampler` from `device_.createSampler(SDL_GPUSamplerCreateInfo{})`); `EXPECT_FALSE(pass.bindFragmentSampler(0, texture, GPUSampler()))` with `Parameter 'sampler' is invalid` (a real 4x4 `SAMPLER` texture); after `pass.end()`: `EXPECT_FALSE(pass.bindVertexBuffer(0, buffer))` with `Parameter 'render_pass' is invalid`. Use named empty wrappers (`GPUBuffer none;`) if the temporaries trip `[[nodiscard]]` or vexing-parse issues.
  - `GPURenderPassWithDeviceTest.BindsWrappers`: real `VERTEX` buffer, `INDEX` buffer (16 bytes each), 4x4 `SAMPLER` texture and sampler, `GRAPHICS_STORAGE_READ` buffer; `SDL_SetError("unchanged")`; `bindVertexBuffer(0, vertex)`, `bindIndexBuffer(index, SDL_GPU_INDEXELEMENTSIZE_16BIT)`, `bindFragmentSampler(0, texture, sampler)`, `bindFragmentStorageBuffer(0, storage)` each true; error still `unchanged`; end the pass; `EXPECT_TRUE(commands.submit())`.
  - `GPUComputePassWithDeviceTest.WrapperBindingsRefuseEmptyWrappers`: compute pass as the fixture begins it; `EXPECT_FALSE(pass.bindStorageBuffer(0, GPUBuffer()))` (`Parameter 'buffer' is invalid`), `EXPECT_FALSE(pass.bindStorageTexture(0, GPUTexture()))` (`Parameter 'texture' is invalid`), `EXPECT_FALSE(pass.bindSampler(0, texture, GPUSampler()))` (`Parameter 'sampler' is invalid`); after `pass.end()`: `EXPECT_FALSE(pass.bindStorageBuffer(0, output_))` (`Parameter 'compute_pass' is invalid`).
  - `GPUCopyPassWithDeviceTest.UploadsAndDownloadsWithWrappers`: as `UploadsAndDownloadsABuffer` and `UploadsAndDownloadsATexture` combined, through the wrapper overloads only (`uploadToBuffer(upload_, 0, bufferA_, 0, BYTE_COUNT, false)`, `downloadFromBuffer(bufferA_, 0, BYTE_COUNT, download_, 0)` → `finish(commands) == data_`; then in a new command buffer `uploadToTexture(upload_, layout, textureA_, region, false)` and `downloadFromTexture(textureA_, region, download_, layout)` with `layout = SDL_GPUTextureTransferInfo{nullptr, 0, SIZE, SIZE}` and a region whose `texture` is `nullptr` (the overloads supply both) → `finish(...) == data_`); each call returns true.
  - `GPUCopyPassWithDeviceTest.WrapperOverloadsRefuseEmptyWrappers`: `uploadToBuffer(GPUTransferBuffer(), 0, bufferA_, 0, BYTE_COUNT, false)` → false, `Parameter 'source' is invalid`; `uploadToBuffer(upload_, 0, GPUBuffer(), 0, BYTE_COUNT, false)` → `Parameter 'destination' is invalid`; `downloadFromTexture(GPUTexture(), region, download_, layout)` → `Parameter 'source' is invalid`; after `pass.end()`: `uploadToBuffer(upload_, 0, bufferA_, 0, BYTE_COUNT, false)` → `Parameter 'copy_pass' is invalid`.

### Documentation (phase 3; apply byte-exact, keep CRLF line endings; no formatter)
Each block below is one fenced block at column 0; its content is the exact text (no indentation added or removed). "Old" blocks quote the text being replaced, exactly as it is at the starting commit. Dry-run at seeding on LF-normalized copies: applying all seven blocks gives README.md 146 lines (md5 `5bf9ba9781b8031060806c6e841816fc`), CLAUDE.md 60 (md5 `f9c551673e410a73f3e047274a7219d9`), DEVELOPMENT.md 553 (md5 `3410d9782cac243cb591857485ec7ade`) — md5 of `tr -d '\r' < <file>` after the edit.

#### DOC-C1 — `CLAUDE.md`: replace the whole one-line bullet that starts with the Old text by the New line
Old (start of the line):
```text
- **`GPURenderPass`, `GPUCopyPass` and `GPUComputePass` end rather than free:**
```
New (one line):
```text
- **`GPURenderPass`, `GPUCopyPass` and `GPUComputePass` end rather than free, and their command buffer tracks them:** the pass belongs to its command buffer, so the wrapper's job is to call `SDL_EndGPURenderPass`, `SDL_EndGPUCopyPass` or `SDL_EndGPUComputePass` once (never with `nullptr`, which sets an error). A pass is constructed from a `GPUCommandBuffer &`. The buffer ends the pass it tracks before another pass begins, before `blit`, a swapchain acquisition or `GPUTexture::generateMipmaps` (SDL forbids them during a pass), and before it is submitted, cancelled, released or destroyed; the stale pass object then reads as empty and makes no end call. SDL returns the same pointer for every pass of a kind on one buffer and reuses finished buffers, so the buffer and its passes share a `detail::GPUCommandBufferState`, and a pass is open only while its token matches the state's. Each pass is move-only; `release` hands back the duty to end the pass and stops the tracking, and a pass taken over from a raw pointer (or begun with a raw SDL call on `get()`) isn't tracked. The binding overloads that take wrappers (`bindVertexBuffer`, `bindFragmentSampler`, `bindStorageBuffer`, ...) bind one resource per call and refuse an empty wrapper, because SDL doesn't check the resources in a binding array. The GPU tests share their full-screen, red and fill shaders through `test/GPUTestShaders.h`; add new test shaders there. Reads and writes within one compute pass aren't synchronized, so a dispatch that reads another's output needs a new pass.
```

#### DOC-C2 — `CLAUDE.md`, inside the bullet whose bold lead-in is "`GPUCommandBuffer` cancels by default:": replace the Old text by the New text (the bullet stays one line)
Old:
```text
`GPUDevice::acquireCommandBuffer` returns a `GPUCommandBuffer`; the tests declare passes after the buffer so they end first.
```
New:
```text
`GPUDevice::acquireCommandBuffer` returns a `GPUCommandBuffer`. `acquireSwapchainTexture` and `waitAndAcquireSwapchainTexture` fill a borrowed `GPUTexture` (`owns()` is false; it never releases the texture, which belongs to SDL) that reads as empty once the buffer is submitted or otherwise finished.
```

#### DOC-C3 — `CLAUDE.md`, inside the bullet whose bold lead-in is "GPU resources hold a share of their device:": replace the Old text by the New text (the bullet stays one line)
Old:
```text
`GPUTransferBuffer::Map` is like `Texture::Lock`: it doesn't nest, is made only by `map(cycle)`, and must be destroyed before a copy pass uses the transfer buffer.
```
New:
```text
`GPUTransferBuffer::Map` is made only by `map(cycle)` and is tracked by its transfer buffer through a shared token, as a pass is by its command buffer: `map` refuses a buffer that is already mapped, the buffer unmaps before it releases its transfer buffer (the stale `Map` then reads as empty), and the `GPUCopyPass` upload and download overloads that take wrappers refuse a mapped buffer (`isMapped`).
```

#### DOC-D1 — `DEVELOPMENT.md`: replace the 5-line entry (Old) by the 7 lines (New)
Old:
```text
- **GPURenderPass**, **GPUCopyPass** and **GPUComputePass** (each in its own header): RAII passes. The constructor
  begins the pass on a command buffer and the destructor (or `end`) ends it; it frees nothing, since the pass belongs
  to the command buffer. They are move-only. `GPURenderPass` wraps the functions that set state, bind resources and
  draw within the pass, `GPUCopyPass` the uploads, copies and downloads, and `GPUComputePass` the bindings and
  dispatches.
```
New:
```text
- **GPURenderPass**, **GPUCopyPass** and **GPUComputePass** (each in its own header): RAII passes. The constructor
  begins the pass on a `GPUCommandBuffer` and the destructor (or `end`) ends it; it frees nothing, since the pass
  belongs to the command buffer. They are move-only. The command buffer tracks its open pass and ends it when another
  pass begins or the buffer is finished, after which the pass object reads as empty. `GPURenderPass` wraps the
  functions that set state, bind resources and draw within the pass, `GPUCopyPass` the uploads, copies and
  downloads, and `GPUComputePass` the bindings and dispatches. Their binding, upload and download functions also
  take wrappers.
```

#### DOC-D2 — `DEVELOPMENT.md`: replace the 5-line GPUCommandBuffer entry (Old) by the 7 lines (New)
Old:
```text
- **GPUCommandBuffer** (`GPUCommandBuffer.h`): a move-only owner of an acquired `SDL_GPUCommandBuffer`, which must be
  submitted or cancelled exactly once (`GPUDevice::acquireCommandBuffer` returns one). If still pending when
  destroyed, it is cancelled, or submitted if it acquired a swapchain texture, which SDL doesn't allow cancelling. It
  begins the three kinds of pass and wraps the commands recorded outside them. It keeps a copy of its `GPUDevice`,
  because SDL can't report a command buffer's device, and `submitAndAcquireFence` needs it for the fence.
```
New:
```text
- **GPUCommandBuffer** (`GPUCommandBuffer.h`): a move-only owner of an acquired `SDL_GPUCommandBuffer`, which must be
  submitted or cancelled exactly once (`GPUDevice::acquireCommandBuffer` returns one). If still pending when
  destroyed, it is cancelled, or submitted if it acquired a swapchain texture, which SDL doesn't allow cancelling. It
  begins the three kinds of pass, tracks the one that is open, and wraps the commands recorded outside them. Its
  swapchain textures are borrowed `GPUTexture`s that read as empty once the buffer is finished. It keeps a copy of
  its `GPUDevice`, because SDL can't report a command buffer's device, and `submitAndAcquireFence` needs it for the
  fence.
```

#### DOC-D3 — `DEVELOPMENT.md`, resources entry: replace its last 2 lines (Old) by 3 lines (New)
Old:
```text
  can't report it; the shader's and pipelines' copies have their pointers cleared. `GPUTransferBuffer::Map` is an
  RAII mapping of a transfer buffer's memory.
```
New:
```text
  can't report it; the shader's and pipelines' copies have their pointers cleared. `GPUTransferBuffer::Map` is an
  RAII mapping of a transfer buffer's memory, tracked by the transfer buffer, which unmaps it before it lets go of
  the transfer buffer.
```

#### DOC-R1 — `README.md`, Status list: replace the 2-line entry (Old) by 5 lines (New)
Old:
```text
- RAII scopes for GPU render, copy and compute passes (`GPURenderPass`, `GPUCopyPass`, `GPUComputePass`), which begin
  the pass and end it, and for GPU command buffers (`GPUCommandBuffer`), which submit or cancel them.
```
New:
```text
- RAII scopes for GPU render, copy and compute passes (`GPURenderPass`, `GPUCopyPass`, `GPUComputePass`), which begin
  the pass and end it, and for GPU command buffers (`GPUCommandBuffer`), which submit or cancel them. A command buffer
  ends its open pass when another pass begins or the buffer is finished, and the swapchain textures it acquires read
  as empty once it is submitted. A transfer buffer unmaps its `GPUTransferBuffer::Map` before it is released, and the
  copy pass functions that take wrappers refuse a mapped transfer buffer.
```

#### Expected after phase 3
- LF-normalized line counts (`tr -d '\r' < f | wc -l`): `README.md` 146 (143 + 3), `CLAUDE.md` 60 (unchanged), `DEVELOPMENT.md` 553 (548 + 2 + 2 + 1).
- lines over 120 columns in `DEVELOPMENT.md` + `README.md` stay 2 (both pre-existing). `CLAUDE.md` bullets stay single lines; its class list (line 5) is unchanged (no new class).

## Constraints
- C++17, no extensions; MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic`, warnings as errors on both gates; every public header compiles on its own.
- GATE RULE: `bash tools/build-and-test.sh` and `bash tools/check-linux.sh` always run in the FOREGROUND (never `run_in_background`), never concurrently with each other or with any other build. Steps that compile must not run concurrently with each other (chain them with `depends_on`); only steps that build nothing (documentation) may run beside a compiling step.
- `MSBUILDDISABLENODEREUSE=1` for every Windows build.
- the tree must build at the end of every step (no step may leave a dangling API change for a later step): a change to a class's constructors or signatures lands in the same step as every call site of them (`include/Sdlx/GPUCommandBuffer.h` `begin...` functions, and every test file listed in Context — removing `GPUCopyPass`'s raw constructor also breaks `test/GPUComputePassTest.cpp`).
- no new files; `CMakeLists.txt`, `test/CMakeLists.txt`, `CMakePresets.json`, `tools/`, `Doxyfile.in`, CI workflows unchanged; `project(Sdlx VERSION 0.1.0 ...)` and `cmake_minimum_required(VERSION 3.24...4.5)` unchanged.
- files that may change in this milestone (outside `implementation-artifacts/`): `include/Sdlx/GPU{CommandBuffer,RenderPass,CopyPass,ComputePass,Texture,TransferBuffer}.h`, the matching `src/*.cpp`, `test/GPU*Test.cpp`, `test/LifetimeTest.cpp` (append only), `README.md`, `CLAUDE.md`, `DEVELOPMENT.md`. `GPUDevice`, `GPUBuffer`, `GPUSampler`, the other resources, `GPUFence`, `GPURenderState`, `Renderer`, `Window`, the kernel and `test/GPUTestShaders.h` are NOT changed.
- no existing test removed or renamed; `test/LifetimeTest.cpp` only gains lines.
- SDL tripwire failures, or SDL behavior that contradicts a test's expectation or the SDL facts above, are findings: stop and report them with evidence (`status: fail`), never weaken an assertion, add a skip, or work around them.
- a test that must run under a real driver (the swapchain tests) is run in acceptance with `SDL_VIDEO_DRIVER=windows` and must report 0 skipped; a skip there is a failure, not a pass.
- `DEVELOPMENT.md` never records progress, milestones, plans, or what is implemented or missing; its lines stay within 120 columns. `CLAUDE.md` bullets stay single lines.
- never run a formatter or auto-fixer on Markdown or CMake files; clang-format on the C++ files only, optional.
- git: commits only on the working branch through the pipeline; no push; no `sudo`; never edit anything under `build/` or fetched dependency sources.

## Assumptions
- The baseline is green at the starting commit (958 tests on Windows with the `dummy` driver; every GPU executable passes with `SDL_VIDEO_DRIVER=windows`; the WSL gate passes), so a gate failure is a regression from this milestone.
- The pinned SDL is built with default parameter checks on (no `SDL_DISABLE_INVALID_PARAMS`), so the `Parameter '...' is invalid` strings in S4/S6/S7 are exact and a NULL pass or command buffer fails without a crash.
- The Windows host keeps a working Direct3D 12 device under the `dummy` video driver and hidden real windows with a swapchain texture under `SDL_VIDEO_DRIVER=windows`; WSL keeps lavapipe usable through the `offscreen` driver. If either stops, the "ran N+" DoD items fail — a host problem to escalate, not a reason to weaken them.
- gtest runs each test body on the process's main thread (the swapchain calls need the window's thread).
- planner decision A1: deliverable 1's "holds a share of its device" was delivered by Milestone 12 (its decision A1); this milestone only verifies it (DoD grep of `GPUDevice device_;` and `GPUDevice getDevice() const noexcept`).
- planner decision A2: tracking uses one shared heap block per command buffer (`detail::GPUCommandBufferState`) and a token per pass, created lazily, because SDL's pass pointers are not unique per pass (S1) and both the buffer and its passes are movable (no raw pointers between wrappers).
- planner decision A3: besides beginning a pass, submitting and cancelling (deliverable 1), `blit`, the swapchain functions, `GPUTexture::generateMipmaps`, `release()` and the destructor also end the open pass, because SDL forbids each during a pass (S3) — this is the milestone objective "enforce the ordering rules in code". `generateMipmaps` therefore takes `GPUCommandBuffer &`. `GPUCommandBuffer::endPass()` is public.
- planner decision A4: the take-over pass constructors keep their raw form and are untracked; a pass's `release()` stops the tracking (the caller ends the pass); `GPUCommandBuffer::release()` ends the open tracked pass before handing the buffer over.
- planner decision A5: the swapchain functions keep their `bool` result (failure is distinct from "no texture available", S5) and deliver the borrowed `GPUTexture` through a `GPUTexture &` parameter; `GPUTexture` gains `owns()` and a private borrowed constructor, not a public `borrow`.
- planner decision A6: the wrapper binding overloads are new single-resource functions with singular names (`bindVertexBuffer`, `bindFragmentSampler`, `bindStorageBuffer`, ...) plus a `bindIndexBuffer(GPUBuffer const &, ...)` overload, each returning `bool`; the copy pass gains wrapper overloads for upload and download only. Wrapper forms of the begin-pass target/storage structs, `blit`, `copyBufferToBuffer` and `copyTextureToTexture` are not added.
- planner decision A7: `map` on an already-mapped buffer is refused with `The transfer buffer is already mapped` (the documented "mappings don't nest" rule becomes enforced); a copy-pass wrapper overload given a mapped buffer fails with `The transfer buffer is mapped`.

## Out of scope
- Milestone 14: `GPURenderState`, `Renderer::createGPURenderState`/`setGPURenderState`. Other milestones' items.
- enforcing `cancel()` after a swapchain acquisition (stays a documented `@warning`); tracking passes begun with raw SDL calls or taken over from raw pointers; detecting raw `SDL_Submit...`/`SDL_Cancel...` on `get()`; debug-mode device validation; wrapper forms of `SDL_GPUColorTargetInfo`, `SDL_GPUDepthStencilTargetInfo`, storage read-write bindings, `SDL_GPUBlitInfo`, `copyBufferToBuffer`, `copyTextureToTexture`, and multi-slot wrapper bindings; a public `GPUTexture::borrow`; swapchain texture descriptions in `getInfo()` (zeros); SPIR-V test shaders; new SDL GPU functions; coverage gates; `docs/sdl-exclusions.txt`.
- changing `GPUDevice`, the other resources, `GPUFence`, the kernel, `Window`, the tools, `CMakePresets.json`, CI workflows, `Doxyfile.in`, the version; releases; pushing; clang-format, clang-tidy and Doxygen as gates.

## Definition of Done (project)
```dod
# Windows build and all tests
cmd: bash tools/build-and-test.sh
expect: exit 0
# Linux build and all tests in WSL
cmd: bash tools/check-linux.sh
expect: exit 0
# Command buffer lifetime tests exist and pass
cmd: ctest --test-dir build -C Release -R '^GPUCommandBufferLifetime' --no-tests=error
expect: exit 0
# Pass lifetime tests exist and pass
cmd: ctest --test-dir build -C Release -R '^GPUPassLifetime' --no-tests=error
expect: exit 0
# Mapping lifetime tests exist and pass
cmd: ctest --test-dir build -C Release -R '^GPUTransferBufferLifetime' --no-tests=error
expect: exit 0
# Passes are created from the wrapper
cmd: grep -Eq 'GPURenderPass\(GPUCommandBuffer &' include/Sdlx/GPURenderPass.h && grep -Eq 'GPUCopyPass\(GPUCommandBuffer &' include/Sdlx/GPUCopyPass.h && grep -Eq 'GPUComputePass\(GPUCommandBuffer &' include/Sdlx/GPUComputePass.h
expect: exit 0
# No pass is begun from a raw command buffer
cmd: ! grep -Eq '(GPURenderPass|GPUCopyPass|GPUComputePass)\(SDL_GPUCommandBuffer \*' include/Sdlx/GPURenderPass.h include/Sdlx/GPUCopyPass.h include/Sdlx/GPUComputePass.h
expect: exit 0
# The command buffer keeps its device (deliverable 1, met in Milestone 12)
cmd: grep -q 'GPUDevice device_;' include/Sdlx/GPUCommandBuffer.h && grep -Eq 'GPUDevice +getDevice\(\) +const +noexcept' include/Sdlx/GPUCommandBuffer.h
expect: exit 0
# The command buffer shares its tracking state and ends its open pass
cmd: grep -q 'struct GPUCommandBufferState' include/Sdlx/GPUCommandBuffer.h && grep -Eq 'void +endPass\(\) +noexcept' include/Sdlx/GPUCommandBuffer.h && grep -Eq 'void +generateMipmaps\(GPUCommandBuffer &commandBuffer\)' include/Sdlx/GPUTexture.h
expect: exit 0
# The swapchain functions give a borrowed GPUTexture
cmd: grep -q 'acquireSwapchainTexture(Window const &window, GPUTexture &texture' include/Sdlx/GPUCommandBuffer.h && grep -q 'waitAndAcquireSwapchainTexture(Window const &window, GPUTexture &texture' include/Sdlx/GPUCommandBuffer.h && ! grep -q 'SDL_GPUTexture \*&' include/Sdlx/GPUCommandBuffer.h && grep -Eq 'bool +owns\(\) +const +noexcept' include/Sdlx/GPUTexture.h
expect: exit 0
# The mapping is tracked and the wrapper copies refuse a mapped buffer
cmd: grep -Eq 'bool +isMapped\(\) +const +noexcept' include/Sdlx/GPUTransferBuffer.h && grep -Eq 'bool +uploadToBuffer\(GPUTransferBuffer const &source' include/Sdlx/GPUCopyPass.h && grep -Eq 'bool +uploadToTexture\(GPUTransferBuffer const &source' include/Sdlx/GPUCopyPass.h && grep -Eq 'bool +downloadFromBuffer\(GPUBuffer const &source' include/Sdlx/GPUCopyPass.h && grep -Eq 'bool +downloadFromTexture\(GPUTexture const &source' include/Sdlx/GPUCopyPass.h
expect: exit 0
# Binding functions accept wrappers
cmd: for f in 'bindVertexBuffer(Uint32 slot, GPUBuffer const &buffer' 'bindIndexBuffer(GPUBuffer const &buffer' 'bindVertexSampler(Uint32 slot, GPUTexture const &texture, GPUSampler const &sampler)' 'bindVertexStorageTexture(Uint32 slot, GPUTexture const &texture)' 'bindVertexStorageBuffer(Uint32 slot, GPUBuffer const &buffer)' 'bindFragmentSampler(Uint32 slot, GPUTexture const &texture, GPUSampler const &sampler)' 'bindFragmentStorageTexture(Uint32 slot, GPUTexture const &texture)' 'bindFragmentStorageBuffer(Uint32 slot, GPUBuffer const &buffer)'; do grep -qF "bool $f" include/Sdlx/GPURenderPass.h || { echo "missing $f"; exit 1; }; done; for f in 'bindSampler(Uint32 slot, GPUTexture const &texture, GPUSampler const &sampler)' 'bindStorageTexture(Uint32 slot, GPUTexture const &texture)' 'bindStorageBuffer(Uint32 slot, GPUBuffer const &buffer)'; do grep -qF "bool $f" include/Sdlx/GPUComputePass.h || { echo "missing $f"; exit 1; }; done
expect: exit 0
# Every required command buffer lifetime test exists
cmd: ctest --test-dir build -C Release -N -R '^GPUCommandBufferLifetime\.(BeginningAPassEndsTheOpenPass|SubmitEndsTheOpenPass|CancelEndsTheOpenPass|DestroyingTheBufferEndsTheOpenPass|ReleaseEndsTheOpenPass|EndPassEndsTheOpenPass|BlitEndsTheOpenPass|GenerateMipmapsEndsTheOpenPass|MovingTheBufferKeepsThePassTracked|IsEmptyAfterQuitWithAnOpenPass|SwapchainTextureIsBorrowed|SwapchainTextureIsEmptyAfterSubmit|SwapchainTextureIsEmptyAfterTheBufferIsDestroyed|SwapchainAcquisitionEndsTheOpenPass|WaitedSwapchainTextureIsEmptyAfterSubmit)$' | tail -n 1
expect: Total Tests: 15
# Every required pass lifetime test exists
cmd: ctest --test-dir build -C Release -N -R '^GPUPassLifetime\.(RenderPassIsEmptyOnceAnotherPassBegins|RenderPassIsEmptyAfterSubmit|RenderPassMoveKeepsTheTracking|RenderPassReleaseStopsTheTracking|RenderPassOnAnEmptyBufferBeginsNothing|CopyPassIsEmptyOnceAnotherPassBegins|CopyPassIsEmptyAfterCancel|CopyPassMoveAssignmentKeepsTheTracking|CopyPassOnAnEmptyBufferBeginsNothing|ComputePassIsEmptyOnceAnotherPassBegins|ComputePassIsEmptyAfterSubmit|ComputePassOnAnEmptyBufferBeginsNothing|ComputePassIsEmptyAfterQuit)$' | tail -n 1
expect: Total Tests: 13
# Every required mapping lifetime test exists
cmd: ctest --test-dir build -C Release -N -R '^GPUTransferBufferLifetime\.(MapIsTrackedByItsBuffer|MappingAMappedBufferFails|ResetUnmapsFirst|DestroyingTheBufferUnmapsFirst|ReleaseUnmapsFirst|MoveKeepsTheMap|IsEmptyAfterQuitWithAMap|UploadRefusesAMappedBuffer|DownloadRefusesAMappedBuffer)$' | tail -n 1
expect: Total Tests: 9
# The wrapper overload tests and the tripwire exist and pass
cmd: ctest --test-dir build -C Release -R '^(GPURenderPassWithDeviceTest\.(WrapperBindingsRefuseEmptyWrappers|BindsWrappers)|GPUComputePassWithDeviceTest\.WrapperBindingsRefuseEmptyWrappers|GPUCopyPassWithDeviceTest\.(UploadsAndDownloadsWithWrappers|WrapperOverloadsRefuseEmptyWrappers)|LifetimeSdlBehaviorGPU\.EachPassOfAKindHasOnePointer)$' --no-tests=error | grep -c 'Passed'
expect: 6
# The lifetime tests run headless on Windows (swapchain tests excepted)
cmd: for t in GPUCommandBufferTest GPURenderPassTest GPUCopyPassTest GPUComputePassTest GPUTransferBufferTest; do build/test/Release/Sdlx_$t.exe --gtest_filter='GPUCommandBufferLifetime.*:GPUPassLifetime.*:GPUTransferBufferLifetime.*'; done | tr -d '\r' | awk '/^\[  SKIPPED \] .* ms\)$/{s++} /^\[       OK \] .* ms\)$/{k++} /^\[  FAILED  \] .* ms\)$/{f++} END{print "skipped " s+0 ", failed " f+0 ", ran " (k >= 32 ? "32+" : k+0)}'
expect: skipped 5, failed 0, ran 32+
# Every command buffer lifetime test runs against real hidden windows on Windows
cmd: SDL_VIDEO_DRIVER=windows build/test/Release/Sdlx_GPUCommandBufferTest.exe --gtest_filter='GPUCommandBufferLifetime.*' | tr -d '\r' | awk '/^\[  SKIPPED \] .* ms\)$/{s++} /^\[       OK \] .* ms\)$/{k++} /^\[  FAILED  \] .* ms\)$/{f++} END{print "skipped " s+0 ", failed " f+0 ", ran " (k >= 15 ? "15+" : k+0)}'
expect: skipped 0, failed 0, ran 15+
# Every GPU executable passes as one process, headless and with a real video driver on Windows
cmd: for t in GPUDeviceTest GPUTextureTest GPUBufferTest GPUTransferBufferTest GPUSamplerTest GPUShaderTest GPUGraphicsPipelineTest GPUComputePipelineTest GPUFenceTest GPUCommandBufferTest GPURenderStateTest GPUCopyPassTest GPURenderPassTest GPUComputePassTest; do build/test/Release/Sdlx_$t.exe --gtest_brief=1 > /dev/null || { echo "failed $t"; exit 1; }; SDL_VIDEO_DRIVER=windows build/test/Release/Sdlx_$t.exe --gtest_brief=1 > /dev/null || { echo "failed $t (windows)"; exit 1; }; done && build/test/Release/Sdlx_LifetimeTest.exe --gtest_brief=1 > /dev/null
expect: exit 0
# The lifetime tests run on Vulkan in WSL (offscreen driver; needs the Linux gate's tree)
cmd: for t in GPUCommandBufferTest GPURenderPassTest GPUCopyPassTest GPUComputePassTest GPUTransferBufferTest LifetimeTest; do MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu -- env SDL_VIDEO_DRIVER=offscreen /home/john/sdlx-wsl/build/Sdlx-b7bddcd4/test/Sdlx_$t '--gtest_filter=GPUCommandBufferLifetime.*:GPUPassLifetime.*:GPUTransferBufferLifetime.*:LifetimeSdlBehaviorGPU.*-*Swapchain*' </dev/null 2>/dev/null; done | tr -d '\r' | awk '/^\[  SKIPPED \] .* ms\)$/{s++} /^\[       OK \] .* ms\)$/{k++} /^\[  FAILED  \] .* ms\)$/{f++} END{print "skipped " s+0 ", failed " f+0 ", ran " (k >= 38 ? "38+" : k+0)}'
expect: skipped 0, failed 0, ran 38+
# No pass member passes a stored raw pointer to SDL
cmd: grep -E 'SDL_[A-Za-z0-9_]+\((renderPass_|copyPass_|computePass_)[,)]' include/Sdlx/GPURenderPass.h src/GPURenderPass.cpp include/Sdlx/GPUCopyPass.h src/GPUCopyPass.cpp include/Sdlx/GPUComputePass.h src/GPUComputePass.cpp | wc -l
expect: 0
# The reversed warnings are gone
cmd: ! grep -q 'Declaring the passes after the GPUCommandBuffer' include/Sdlx/GPUCommandBuffer.h && ! grep -q 'before beginning another pass on the' include/Sdlx/GPURenderPass.h include/Sdlx/GPUCopyPass.h include/Sdlx/GPUComputePass.h && ! grep -q 'The GPUTransferBuffer must keep its' include/Sdlx/GPUTransferBuffer.h && grep -q 'Reads and writes within a compute pass are not synchronized' include/Sdlx/GPUComputePass.h
expect: exit 0
# Documentation updated, reversed rules gone
cmd: grep -q 'end rather than free, and their command buffer tracks them' CLAUDE.md && grep -q 'fill a borrowed `GPUTexture`' CLAUDE.md && grep -q 'is tracked by its transfer buffer through a shared token' CLAUDE.md && ! grep -q 'the tests declare passes after the buffer so they end first' CLAUDE.md && ! grep -q 'A pass must end before another pass begins on the same command buffer' CLAUDE.md && ! grep -q 'must be destroyed before a copy pass uses the transfer buffer' CLAUDE.md && grep -q 'The command buffer tracks its open pass' DEVELOPMENT.md && grep -q 'tracks the one that is open' DEVELOPMENT.md && grep -q 'tracked by the transfer buffer, which unmaps it' DEVELOPMENT.md && grep -q 'ends its open pass when another pass begins' README.md
expect: exit 0
# Documentation line counts
cmd: echo $(for f in README.md CLAUDE.md DEVELOPMENT.md; do tr -d '\r' < $f | wc -l; done)
expect: 146 60 553
# Documentation lines stay within 120 columns
cmd: for f in DEVELOPMENT.md README.md; do tr -d '\r' < $f | awk 'length > 120'; done | wc -l
expect: 2
# The test count grew as planned
cmd: ctest --test-dir build -C Release -N | tail -n 1 | awk '{print ($3 >= 1001) ? "ok" : "too few: " $3}'
expect: ok
# No existing test was removed
cmd: for f in test/GPU*Test.cpp test/LifetimeTest.cpp; do comm -23 <(git show e6152f971569b2e3d67d7b54ae14990e62988f5f:$f | grep -oE '^TEST(_F)?\([A-Za-z0-9_]+, *[A-Za-z0-9_]+\)' | sort) <(grep -oE '^TEST(_F)?\([A-Za-z0-9_]+, *[A-Za-z0-9_]+\)' $f | sort); done | wc -l
expect: 0
# LifetimeTest.cpp was only appended to
cmd: git diff --unified=0 e6152f971569b2e3d67d7b54ae14990e62988f5f HEAD -- test/LifetimeTest.cpp | awk '/^-([^-]|$)/{n++} END{print n+0}'
expect: 0
# Only the milestone's files changed outside the artifacts
cmd: git diff --name-only e6152f971569b2e3d67d7b54ae14990e62988f5f HEAD -- . ':(exclude)implementation-artifacts' | grep -vxE 'include/Sdlx/GPU(CommandBuffer|RenderPass|CopyPass|ComputePass|Texture|TransferBuffer)\.h|src/GPU(CommandBuffer|RenderPass|CopyPass|ComputePass|Texture|TransferBuffer)\.cpp|test/GPU[A-Za-z]*Test\.cpp|test/LifetimeTest\.cpp|README\.md|CLAUDE\.md|DEVELOPMENT\.md' | wc -l
expect: 0
# The version is unchanged
cmd: grep -c 'VERSION 0.1.0' CMakeLists.txt
expect: 1
```
