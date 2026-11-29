# expansion-m6 — Brief

## Goal
Remove the per-program shader-loading and pipeline-description boilerplate of SDL_GPU programs in Sdlx (C++17 RAII wrapper library over SDL3): load a `GPUShader` or `GPUComputePipeline` from a directory + base name or from in-memory blobs, picking the format the device accepts; add `GPUGraphicsPipelineBuilder`, a fluent builder that owns every array `SDL_GPUGraphicsPipelineCreateInfo` points to and builds a `GPUGraphicsPipeline`.

## Context

### Repository
- repo root: `C:\Users\John\Projects\Sdlx` (Git Bash path `/c/Users/John/Projects/Sdlx`). Facts below read at commit `95bda9c` on branch `milestone/6-gpu-shaders-pipelines`; line numbers are not given — locate with `grep -n` in live source.
- library: C++17 static library, namespace `Sdlx`, wraps SDL3 (pinned `release-3.4.20`, sources at `build/_deps/sdl3-src/`; never edit anything under `build/` or `out/`).
- layout:

| Path | Contents |
|---|---|
| `include/Sdlx/` | public headers, installed; class `X` in `include/Sdlx/X.h`; consumers write `#include <Sdlx/X.h>` |
| `src/` | `X.cpp` per header, plus internal headers (not installed); sources include headers by bare name (`#include "GPUShader.h"`) |
| `test/` | GoogleTest; every `test/*.cpp` is globbed into its own executable `Sdlx_<filename>` (e.g. `Sdlx_GPUShaderLoadTest`); ctest names are `<Suite>.<Test>`; `src/` is on the test include path; tests include public headers as `<Sdlx/X.h>` |
| `CMakeLists.txt` | lists `PUBLIC_HEADERS` (alphabetical, e.g. `    include/Sdlx/GPUGraphicsPipeline.h`), `PRIVATE_HEADERS` (e.g. `    src/GPURenderStateRegistry.h`), `SOURCES` (e.g. `    src/GPUGraphicsPipeline.cpp`); a new public header goes in `PUBLIC_HEADERS`, a new source in `SOURCES`, a new internal header in `PRIVATE_HEADERS` |
| `tools/build-and-test.sh`, `tools/check-linux.sh` | the gates |

### Build and test commands
- Gate (Windows, Git Bash, from repo root): `bash tools/build-and-test.sh` — configures `build/` with CI settings if needed (warnings as errors: MSVC `/W4`, GCC `-Wall -Wextra -Wpedantic`), builds Release, builds `Sdlx_verify_interface_header_sets` (every public header must compile on its own with only `include/` on the path), runs all tests with `ctest --output-on-failure --no-tests=error`. Exit 0 = pass. Takes several minutes.
- Gate (Linux in WSL): `bash tools/check-linux.sh` — same script inside WSL Ubuntu, headless, own build tree in WSL. Exit 0 = pass.
- Worker build in a worktree: a worktree has no build tree. Use a FRESH short build directory outside the worktree per step: `bash tools/build-and-test.sh ~/sb/m6-<step-id>` (run from the worktree root). It reuses the primary checkout's fetched dependency sources automatically. Never use a long path (Windows "Filename too long").
- The `test/*.cpp` glob has no `CONFIGURE_DEPENDS`: a new test file is picked up only at configure time. A fresh build dir configures from scratch; editing `CMakeLists.txt` also triggers a re-configure at build time. The primary `build/` needs `cmake -S . -B build > /dev/null` before the gate when test files were added.
- Run one test executable (multi-config, Windows): `<build-dir>/test/Release/Sdlx_<File>.exe --gtest_filter=Suite.Test`. One ctest: `ctest --test-dir <build-dir> -C Release -R '^Suite\.'`.
- Host memory is limited: run only one build at a time.
- Formatting is not a gate. Do not run clang-format on anything under `docs/`.

### Existing classes this milestone extends (read the headers before editing)
- `GPUDevice` (`include/Sdlx/GPUDevice.h`): copyable Sdlx share of an `SDL_GPUDevice`. `get()` returns `SDL_GPUDevice *` or `nullptr` (empty, dead, or after `SDL_Quit`). `getShaderFormats()` returns `SDL_GetGPUShaderFormats(get())`. `getDriver()` returns the driver name. Constructor used by tests: `GPUDevice(SDL_GPUShaderFormat formats, bool debugMode, char const *name = nullptr)`. `GPUDevice.h` only forward-declares resource classes (`class GPUShader;` etc.); include the resource's header to use one.
- `GPUShader` (`include/Sdlx/GPUShader.h`, `src/GPUShader.cpp`): move-only owner of `SDL_GPUShader`. `GPUShader(GPUDevice const &device, SDL_GPUShaderCreateInfo const &info)` calls `SDL_CreateGPUShader(device.get(), &info)`; on success keeps a copy of `device` and a copy of `info` with `code`, `entrypoint` set to `nullptr` and `props` to 0 (`code_size`, `format`, `stage`, counts kept), readable with `getInfo()`. `get()`, `getDevice()`, `release()`, `reset()`, `swap()`, `explicit operator bool`. Empty on failure, `SDL_GetError` set.
- `GPUComputePipeline` (`include/Sdlx/GPUComputePipeline.h`, `src/GPUComputePipeline.cpp`): same shape; `GPUComputePipeline(GPUDevice const &device, SDL_GPUComputePipelineCreateInfo const &info)`; `getInfo()` keeps counts/thread counts/format/code_size with `code`, `entrypoint` nullptr, `props` 0.
- `GPUGraphicsPipeline` (`include/Sdlx/GPUGraphicsPipeline.h`, `src/GPUGraphicsPipeline.cpp`): same shape; `GPUGraphicsPipeline(GPUDevice const &device, SDL_GPUGraphicsPipelineCreateInfo const &info)`; its kept `getInfo()` copy has `vertex_shader`, `fragment_shader`, the vertex-input arrays and `color_target_descriptions` cleared to nullptr and `props` 0 (counts kept).
- `IOStream` (`include/Sdlx/IOStream.h`): `static SdlPtr<Uint8[]> IOStream::loadFile(char const *file, std::size_t &size) noexcept` — whole file, extra terminating zero byte not counted in `size`; returns nullptr and sets `SDL_GetError` on failure. `static bool IOStream::saveFile(char const *file, void const *data, std::size_t size) noexcept`.
- `SdlPtr<T>` (`include/Sdlx/Memory.h`): `std::unique_ptr` with `SDL_free` deleter.

### SDL facts (SDL 3.4.20)
- `SDL_GetGPUShaderFormats(device)` returns a bitmask: Direct3D 12 = `SDL_GPU_SHADERFORMAT_DXBC`, plus `SDL_GPU_SHADERFORMAT_DXIL` when the device supports shader model 6.0 (this host's D3D12 device does: the existing DXIL test `GPURenderStateTest` runs); Vulkan = `SDL_GPU_SHADERFORMAT_SPIRV`; Metal = `SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_METALLIB`.
- `SDL_GetGPUShaderFormats`, `SDL_CreateGPUShader`, `SDL_CreateGPUComputePipeline`, `SDL_CreateGPUGraphicsPipeline` check a null device only with `CHECK_PARAM` (compiled out under `SDL_DISABLE_INVALID_PARAMS`), message `Invalid GPU device`. Sdlx code must check an empty `GPUDevice` itself first and call `SDL_SetError("Invalid GPU device")`.
- SDL validates GPU create infos (null shaders, null arrays with nonzero counts, enum ranges) only on a debug-mode device, with `SDL_assert_release`; on a non-debug device an invalid description crashes or misbehaves. Tests must never pass an invalid description to SDL; Sdlx code refuses missing shaders itself.
- SDL copies or compiles shader code during creation; the code buffer may be freed right after the create call returns. A shader may be released after a pipeline using it is created.
- Direct3D 12 cannot mix DXIL and DXBC shaders in one graphics pipeline: both shaders of a pipeline must have the same format.
- Entry points: SPIR-V `main`, DXIL `main`, DXBC `main`, MSL `main0` (Metal reserves `main`).
- Struct fields used here (all in `SDL3/SDL_gpu.h`):
  - `SDL_GPUShaderCreateInfo { size_t code_size; const Uint8 *code; const char *entrypoint; SDL_GPUShaderFormat format; SDL_GPUShaderStage stage; Uint32 num_samplers, num_storage_textures, num_storage_buffers, num_uniform_buffers; SDL_PropertiesID props; }`
  - `SDL_GPUComputePipelineCreateInfo { size_t code_size; const Uint8 *code; const char *entrypoint; SDL_GPUShaderFormat format; Uint32 num_samplers, num_readonly_storage_textures, num_readonly_storage_buffers, num_readwrite_storage_textures, num_readwrite_storage_buffers, num_uniform_buffers, threadcount_x, threadcount_y, threadcount_z; SDL_PropertiesID props; }`
  - `SDL_GPUGraphicsPipelineCreateInfo { SDL_GPUShader *vertex_shader; SDL_GPUShader *fragment_shader; SDL_GPUVertexInputState vertex_input_state; SDL_GPUPrimitiveType primitive_type; SDL_GPURasterizerState rasterizer_state; SDL_GPUMultisampleState multisample_state; SDL_GPUDepthStencilState depth_stencil_state; SDL_GPUGraphicsPipelineTargetInfo target_info; SDL_PropertiesID props; }`
  - `SDL_GPUVertexInputState { const SDL_GPUVertexBufferDescription *vertex_buffer_descriptions; Uint32 num_vertex_buffers; const SDL_GPUVertexAttribute *vertex_attributes; Uint32 num_vertex_attributes; }`
  - `SDL_GPUVertexBufferDescription { Uint32 slot; Uint32 pitch; SDL_GPUVertexInputRate input_rate; Uint32 instance_step_rate; /* must be 0 */ }`
  - `SDL_GPUVertexAttribute { Uint32 location; Uint32 buffer_slot; SDL_GPUVertexElementFormat format; Uint32 offset; }`
  - `SDL_GPUColorTargetDescription { SDL_GPUTextureFormat format; SDL_GPUColorTargetBlendState blend_state; }`
  - `SDL_GPUGraphicsPipelineTargetInfo { const SDL_GPUColorTargetDescription *color_target_descriptions; Uint32 num_color_targets; SDL_GPUTextureFormat depth_stencil_format; bool has_depth_stencil_target; Uint8 padding1, padding2, padding3; }`
  - zero values: `SDL_GPU_PRIMITIVETYPE_TRIANGLELIST`, `SDL_GPU_FILLMODE_FILL`, `SDL_GPU_CULLMODE_NONE`, `SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE`, `SDL_GPU_SAMPLECOUNT_1`, `SDL_GPU_VERTEXINPUTRATE_VERTEX` are all 0, so a value-initialized create info already has the builder's defaults.

### Design (fixed; implement exactly)

#### Public types — add to `include/Sdlx/GPUShader.h` (namespace `Sdlx`, before `class GPUShader`)
```cpp
//! Shader code in one format, in memory. Missing when code is nullptr or size is 0.
struct GPUShaderBlob
{
    Uint8 const *code = nullptr; //!< The code; MSL is UTF-8 source text
    std::size_t size = 0;        //!< Its size in bytes (for MSL, the source length)
};

//! The code of one shader (or compute pipeline) in several formats; any subset may be present.
struct GPUShaderBlobs
{
    GPUShaderBlob spirv; //!< SPIR-V, entry point main
    GPUShaderBlob dxil;  //!< DXIL, entry point main
    GPUShaderBlob msl;   //!< MSL source, entry point main0
    GPUShaderBlob dxbc;  //!< DXBC, entry point main
};
```
`GPUShader.h` adds `#include <cstddef>` and `#include <string>`.

#### Shader loading — static members of `GPUShader`
```cpp
[[nodiscard]] static GPUShader load(GPUDevice const &device, std::string const &directory, std::string const &name,
                                    SDL_GPUShaderStage stage, Uint32 numSamplers = 0, Uint32 numStorageTextures = 0,
                                    Uint32 numStorageBuffers = 0, Uint32 numUniformBuffers = 0);
[[nodiscard]] static GPUShader load(GPUDevice const &device, GPUShaderBlobs const &blobs, SDL_GPUShaderStage stage,
                                    Uint32 numSamplers = 0, Uint32 numStorageTextures = 0,
                                    Uint32 numStorageBuffers = 0, Uint32 numUniformBuffers = 0);
```
Both build an `SDL_GPUShaderCreateInfo` (code, code_size, entrypoint, format from the selection below; `stage` and the four counts from the arguments; `props` 0) and return `GPUShader(device, info)`. On any failure they return an empty `GPUShader` with `SDL_GetError` set.

#### Compute pipeline loading — static members of `GPUComputePipeline`
```cpp
[[nodiscard]] static GPUComputePipeline load(GPUDevice const &device, std::string const &directory,
                                             std::string const &name, SDL_GPUComputePipelineCreateInfo const &info);
[[nodiscard]] static GPUComputePipeline load(GPUDevice const &device, GPUShaderBlobs const &blobs,
                                             SDL_GPUComputePipelineCreateInfo const &info);
```
`info` supplies the counts, thread counts and `props`; its `code`, `code_size`, `entrypoint` and `format` are ignored and replaced by the selection. Returns `GPUComputePipeline(device, filledInfo)`, empty with `SDL_GetError` set on failure. `GPUComputePipeline.h` adds `#include "GPUShader.h"` (for `GPUShaderBlobs`) and `#include <string>`.

#### Format selection — internal header `src/GPUShaderLoad.h` (new; add to `PRIVATE_HEADERS`)
Shared by `src/GPUShader.cpp` and `src/GPUComputePipeline.cpp`. Header-only, functions `inline`, namespace `Sdlx::detail`; includes `"GPUDevice.h"`, `"GPUShader.h"`, `"IOStream.h"`, `"Memory.h"`, `<SDL3/SDL.h>`, `<cstddef>`, `<string>`.
```cpp
struct ShaderCode
{
    SdlPtr<Uint8[]> data;                                     // the file contents when loaded from disk, else null
    Uint8 const *code = nullptr;                              // the code to pass to SDL
    std::size_t size = 0;                                     // its size in bytes
    SDL_GPUShaderFormat format = SDL_GPU_SHADERFORMAT_INVALID;
    char const *entrypoint = nullptr;                         // a string literal: "main" or "main0"
};
inline bool loadShaderCode(GPUDevice const &device, std::string const &directory, std::string const &name, ShaderCode &code);
inline bool selectShaderCode(GPUDevice const &device, GPUShaderBlobs const &blobs, ShaderCode &code);
```
Both return `false` with `SDL_GetError` set on failure, `true` with `code` filled on success.

`loadShaderCode` (disk):
1. `device.get() == nullptr` → `SDL_SetError("Invalid GPU device")`, return false.
2. `formats = device.getShaderFormats()`.
3. Candidates in this order: (`SDL_GPU_SHADERFORMAT_SPIRV`, `.spv`, `"main"`), (`SDL_GPU_SHADERFORMAT_DXIL`, `.dxil`, `"main"`), (`SDL_GPU_SHADERFORMAT_MSL`, `.msl`, `"main0"`). Take the FIRST candidate whose format bit is in `formats`. None → `SDL_SetError("The device accepts none of the shader formats SPIR-V, DXIL and MSL")`, return false.
4. Path (UTF-8 `std::string`): `directory` empty → `name + ext`; `directory` ends with `/` or `\` → `directory + name + ext`; else `directory + "/" + name + ext`.
5. `code.data = IOStream::loadFile(path.c_str(), size)`; nullptr → return false (SDL's error from the open/read stays). Do not fall back to a later candidate.
6. Fill `code.code = code.data.get()`, `code.size = size`, `format`, `entrypoint`; return true.

`selectShaderCode` (memory):
1. Empty device → `SDL_SetError("Invalid GPU device")`, return false.
2. Candidates in this order: (`SPIRV`, `blobs.spirv`, `"main"`), (`DXIL`, `blobs.dxil`, `"main"`), (`MSL`, `blobs.msl`, `"main0"`), (`DXBC`, `blobs.dxbc`, `"main"`). Take the FIRST candidate whose format bit is in `device.getShaderFormats()` AND whose blob is present (`code != nullptr && size > 0`). None → `SDL_SetError("The device accepts none of the given shader formats")`, return false.
3. Fill `code.code`, `code.size`, `format`, `entrypoint` (no copy; `data` stays null); return true.

#### `GPUGraphicsPipelineBuilder` — new `include/Sdlx/GPUGraphicsPipelineBuilder.h`, `src/GPUGraphicsPipelineBuilder.cpp`
Header includes `"GPUDevice.h"`, `"GPUGraphicsPipeline.h"`, `"GPUShader.h"`, `<SDL3/SDL.h>`, `<vector>`. Move-only (it owns `GPUShader`s, which are move-only); copy is implicitly deleted.
```cpp
class GPUGraphicsPipelineBuilder
{
  public:
    GPUGraphicsPipelineBuilder();                                   // all defaults: value-initialized state, no shaders, empty arrays
    GPUGraphicsPipelineBuilder(GPUGraphicsPipelineBuilder &&) noexcept;            // = default is acceptable
    GPUGraphicsPipelineBuilder &operator=(GPUGraphicsPipelineBuilder &&) noexcept; // = default is acceptable

    GPUGraphicsPipelineBuilder &vertexShader(GPUShader &&shader);    // takes ownership; replaces any previous one
    GPUGraphicsPipelineBuilder &fragmentShader(GPUShader &&shader);  // takes ownership; replaces any previous one
    GPUGraphicsPipelineBuilder &primitiveType(SDL_GPUPrimitiveType type);
    GPUGraphicsPipelineBuilder &vertexBuffer(SDL_GPUVertexBufferDescription const &description);      // appends
    GPUGraphicsPipelineBuilder &vertexBuffer(Uint32 slot, Uint32 pitch,
                                             SDL_GPUVertexInputRate inputRate = SDL_GPU_VERTEXINPUTRATE_VERTEX); // appends, instance_step_rate 0
    GPUGraphicsPipelineBuilder &vertexAttribute(SDL_GPUVertexAttribute const &attribute);             // appends
    GPUGraphicsPipelineBuilder &vertexAttribute(Uint32 location, Uint32 bufferSlot,
                                                SDL_GPUVertexElementFormat format, Uint32 offset);    // appends
    GPUGraphicsPipelineBuilder &rasterizer(SDL_GPURasterizerState const &state);
    GPUGraphicsPipelineBuilder &multisample(SDL_GPUMultisampleState const &state);
    GPUGraphicsPipelineBuilder &depthStencil(SDL_GPUDepthStencilState const &state);
    GPUGraphicsPipelineBuilder &colorTarget(SDL_GPUTextureFormat format,
                                            SDL_GPUColorTargetBlendState const &blend = {});          // appends one color target
    GPUGraphicsPipelineBuilder &depthStencilFormat(SDL_GPUTextureFormat format); // sets depth_stencil_format and has_depth_stencil_target = true

    GPUShader const &getVertexShader() const noexcept;
    GPUShader const &getFragmentShader() const noexcept;

    //! The description build passes to SDL; its pointers point into this builder and stay valid until the builder
    //! is modified, moved from or destroyed.
    SDL_GPUGraphicsPipelineCreateInfo getInfo() const noexcept;

    [[nodiscard]] GPUGraphicsPipeline build(GPUDevice const &device) const;

  private:
    GPUShader vertexShader_;
    GPUShader fragmentShader_;
    std::vector<SDL_GPUVertexBufferDescription> vertexBuffers_;
    std::vector<SDL_GPUVertexAttribute> vertexAttributes_;
    std::vector<SDL_GPUColorTargetDescription> colorTargets_;
    SDL_GPUGraphicsPipelineCreateInfo info_; // value-initialized ({}); holds only the non-pointer state (primitive type, rasterizer, multisample, depth-stencil, depth-stencil format/flag)
};
```
Rules:
- Never store a pointer into the builder's own vectors in a member: `getInfo()` assembles a fresh copy of `info_` and sets `vertex_shader = vertexShader_.get()`, `fragment_shader = fragmentShader_.get()`, the vertex-input pointers/counts and `color_target_descriptions`/`num_color_targets` from the vectors (pointer `nullptr` when the vector is empty), `props` 0. This keeps moves safe.
- Defaults (no setter called): triangle list, fill, no cull, counter-clockwise front face, sample count 1, depth/stencil tests off, zero color targets, no depth-stencil target, no vertex buffers or attributes.
- `build(device)` checks in this order, each failure → `SDL_SetError(<message>)` and return an empty `GPUGraphicsPipeline` without calling SDL:
  1. `device.get() == nullptr` → `Invalid GPU device`
  2. `!vertexShader_` → `The pipeline has no vertex shader`
  3. `!fragmentShader_` → `The pipeline has no fragment shader`
  4. `vertexShader_.getDevice().get() != device.get()` → `The vertex shader belongs to another GPU device`
  5. `fragmentShader_.getDevice().get() != device.get()` → `The fragment shader belongs to another GPU device`
  then `return GPUGraphicsPipeline(device, getInfo());`.
- `build` may be called more than once; the builder keeps its shaders.
- Setters return `*this`. A temporary builder can be chained to `build` (`GPUGraphicsPipelineBuilder().vertexShader(...)...build(device)`), but the chained result is an lvalue reference, so `auto b = GPUGraphicsPipelineBuilder().vertexShader(...);` does not compile (document in the class comment).

### Test shaders — `test/GPUTestShaders.h` (namespace `GPUTestShaders`)
- Existing: `FULLSCREEN_DXBC[]`, `RED_DXBC[]`, `FILL_DXBC[]` (`Uint8 const`), `FULLSCREEN_MSL[]`, `RED_MSL[]`, `FILL_MSL[]` (`char const`, entry `main0`), `FILL_THREAD_COUNT` (64), `shaderInfo(formats, stage)` (DXBC, else MSL, else null code), `fillPipelineInfo(formats)` (counts: `num_readwrite_storage_buffers = 1`, thread counts 64,1,1). The HLSL source of each DXBC shader is in the comment above its array. The fill shader writes `id * 3 + 1` to element `id` of a read-write storage buffer (`RWByteAddressBuffer output : register(u0, space1)`).
- To add: DXIL versions of the same three HLSL programs, as `Uint8 const FULLSCREEN_DXIL[]`, `RED_DXIL[]`, `FILL_DXIL[]`, each with the HLSL and the exact compile command in a comment above it, as the DXBC arrays have. Compile with the Windows SDK's dxc (signs with `dxil.dll` next to it; verified working at seeding):
  ```sh
  DXC="/c/Program Files (x86)/Windows Kits/10/bin/10.0.26100.0/x64/dxc.exe"
  "$DXC" -nologo -T vs_6_0 -E main -Qstrip_reflect -Qstrip_debug -Fo fullscreen.dxil fullscreen.hlsl
  "$DXC" -nologo -T ps_6_0 -E main -Qstrip_reflect -Qstrip_debug -Fo red.dxil red.hlsl
  "$DXC" -nologo -T cs_6_0 -E main -Qstrip_reflect -Qstrip_debug -Fo fill.dxil fill.hlsl
  xxd -i fullscreen.dxil   # Git Bash has xxd; paste the bytes as the array body
  ```
  Write the `.hlsl`/`.dxil` scratch files outside the repository (e.g. the system temp dir); only the arrays are committed.
- To add: blob helpers returning `Sdlx::GPUShaderBlobs` with `dxil`, `msl` (size `std::strlen`) and `dxbc` set and `spirv` missing: `fullscreenBlobs()`, `redBlobs()`, `fillBlobs()` (`inline`). `GPUTestShaders.h` then includes `<Sdlx/GPUShader.h>`.
- Update the file's top comment: shaders are embedded as DXBC, DXIL and MSL; no SPIR-V (no SPIR-V compiler exists on the host or in WSL).
- No SPIR-V blob is added. Existing helpers `shaderInfo` and `fillPipelineInfo` keep their behavior (other tests depend on them).

### Test conventions (GPU)
- File per suite group: `test/GPUShaderLoadTest.cpp` (suites start with `GPUShaderLoad`), `test/GPUComputePipelineLoadTest.cpp` (suites start with `GPUComputePipelineLoad`), `test/GPUGraphicsPipelineBuilderTest.cpp` (suites start with `GPUGraphicsPipelineBuilder`). Device-free tests use `TEST(<Prefix>Test, ...)`; device tests use a fixture `<Prefix>WithDeviceTest`.
- Device fixture pattern (copy from `test/GPUGraphicsPipelineTest.cpp`, class `GPUGraphicsPipelineWithDeviceTest`): `SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy")`; `SDL_InitSubSystem(SDL_INIT_VIDEO)` or `GTEST_SKIP()`; `device_ = GPUDevice(ALL_FORMATS, false)` (ALL_FORMATS = PRIVATE|SPIRV|DXBC|DXIL|MSL|METALLIB) or `GTEST_SKIP()`; TearDown resets every GPU object, then the device, then `SDL_QuitSubSystem(SDL_INIT_VIDEO)` if it was initialized. Never create a debug-mode device.
- Skip rule for tests needing a loaded shader from DISK: the disk files written are `.dxil` and `.msl` only, so skip when `formats & SDL_GPU_SHADERFORMAT_SPIRV` or when `!(formats & (SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_MSL))`. From MEMORY: skip when the device accepts none of DXIL, MSL, DXBC.
- On this host (Direct3D 12 with DXIL) no test in the three new suites may skip: a check that only applies to another driver branches inside the test (assert per branch) instead of skipping. The phase DoD counts `[  SKIPPED ]` lines of the three executables and expects 0.
- Disk tests: make a unique directory `std::filesystem::temp_directory_path() / ("Sdlx-" + <suite> + "-" + <test name>)` (`#include <filesystem>`, precedent `test/AudioDeviceTest.cpp`), `create_directories` in SetUp, `remove_all(dir, ec)` in TearDown; write the blobs with `Sdlx::IOStream::saveFile((dir / "fullscreen.dxil").u8string().c_str(), ...)` etc.; pass the directory to `load` as `dir.u8string()` (C++17: `u8string()` returns `std::string`).
- Draw check pattern: `GPUGraphicsPipelineWithDeviceTest.Draws` in `test/GPUGraphicsPipelineTest.cpp` (8x8 `SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM` target, clear black, draw 3 vertices, download, expect every pixel 255,0,0,255). Dispatch check pattern: `GPUComputePipelineWithDeviceTest.Dispatches` in `test/GPUComputePipelineTest.cpp` (64 Uint32 elements, expect element i == i*3+1).
- Both shaders of a test pipeline must have the same format (D3D12 can't mix DXIL and DXBC): with the existing `shaderInfo()` helper both are DXBC; with the loaders both resolve to DXIL on D3D12.
- Errors: call `SDL_ClearError()` before a call expected to fail; assert exact text with `EXPECT_STREQ(SDL_GetError(), "...")` for the Sdlx messages listed in Design; for a missing file assert only that `SDL_GetError()` is non-empty.
- Every wait in a test has a timeout (use `GPUFence::wait`, as the patterns do).
- Tests never create real windows and never show UI.

### Required test coverage (minimum)
- `GPUShaderLoad*`: empty device fails with `Invalid GPU device` (disk and memory; no device needed); missing file fails with an error (device); disk load picks DXIL on D3D12 (`getInfo().format`, `getInfo().stage`, counts, `getInfo().entrypoint == nullptr`, `getInfo().code_size` equals the blob size); disk load with a `directory` ending in `/` works; memory: `{dxil, msl, dxbc}` picks DXIL, `{dxbc}` only picks DXBC, `{msl}` only on D3D12 fails with `The device accepts none of the given shader formats`; `{}` fails with that message; a vertex + fragment shader loaded from disk create a `GPUGraphicsPipeline` (via the plain `GPUGraphicsPipeline` constructor).
- `GPUComputePipelineLoad*`: empty device fails (disk and memory); disk load of `fill` with `fillPipelineInfo`-style counts creates a pipeline whose `getInfo()` keeps the counts and thread counts and has the chosen format; a disk-loaded pipeline dispatches and the buffer holds `i*3+1`; memory selection picks DXIL over DXBC; ignored fields of `info` (garbage `code`/`entrypoint`) do not matter.
- `GPUGraphicsPipelineBuilder*` (no device): default `getInfo()` (triangle list, 0 color targets, null shaders and arrays, no depth-stencil target); setters appear in `getInfo()`; arrays owned (set from locals in an inner scope, read after); moving keeps the arrays and shaders; `build` on an empty device fails with `Invalid GPU device`; static_asserts: not copy-constructible, nothrow move-constructible. (device): build without shaders fails with the two messages in order; build creates a pipeline whose `getInfo()` counts match; a built pipeline draws red; a shader from a second `GPUDevice` fails with the "belongs to another GPU device" message; `build` twice gives two pipelines.

### Documentation (part of this milestone)
- `README.md` § Status: in the GPU wrapper bullet, add that `GPUShader::load` and `GPUComputePipeline::load` load a shader from `<directory>/<name>.spv|.dxil|.msl` or from in-memory blobs in the format the device accepts, and that `GPUGraphicsPipelineBuilder` builds a `GPUGraphicsPipeline` with fluent setters and owns the description's arrays.
- `AGENTS.md`: first paragraph — after "`Video`, `Keyboard` and `Mouse` have only static functions" add a clause naming `GPUGraphicsPipelineBuilder` (a move-only builder that owns its shaders, not an RAII wrapper). Add one "Things that aren't obvious" bullet "**Shader loading and `GPUGraphicsPipelineBuilder`**" stating: format order SPIR-V, DXIL, MSL (+ DXBC last for blobs) and entry points; first device-accepted format wins with no fallback on disk; error texts; `src/GPUShaderLoad.h` is internal; builder owns shaders and arrays, assembles `getInfo()` on demand, refuses empty device / missing shaders / foreign shaders itself because SDL checks only on debug devices; D3D12 can't mix DXIL and DXBC; test shaders now include DXIL, no SPIR-V. Place it after the existing `GPUCommandBuffer` bullet.
- `DEVELOPMENT.md`: in § Architecture, one line for the loaders and `GPUGraphicsPipelineBuilder` next to the existing GPU resources line; in § Testing, the sentence saying the shader and pipeline tests embed shaders "as DXBC ... and as MSL source" becomes DXBC, DXIL and MSL, and add that the load tests write them to a temp directory. Nothing about progress.

## Constraints
- C++17, no compiler extensions; zero warnings under MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic` (CI builds warnings-as-errors).
- Every public header compiles on its own: it includes everything it uses (`Sdlx_verify_interface_header_sets`).
- Public/private header split: no file in `include/Sdlx/` includes `Lifetime.h`, `Callbacks.h`, `Take.h`, `GPUCommandBufferState.h`, `GPURenderStateRegistry.h`, `GPUShaderLoad.h` or any other header in `src/`, directly or indirectly. Internal types appear in public headers only as forward declarations in a `namespace detail { ... }` block behind `std::shared_ptr`. This milestone's public headers need no internal type at all.
- No new SDL functions are wrapped; `docs/sdl-exclusions.txt` is not changed.
- Errors: no exceptions. Failure → empty object, `SDL_GetError` set. Never overwrite `SDL_GetError` in a cleanup path.
- No wrapper stores a raw pointer to another wrapped object (the builder owns its `GPUShader`s; it stores no `SDL_GPUShader *`).
- Style: Doxygen `//!` comments on every public declaration with `@param` for every parameter (tab-separated like the existing headers) and zero Doxygen warnings; types PascalCase; functions camelCase; class members camelCase with `_` suffix; plain-struct fields (`GPUShaderBlob`, `GPUShaderBlobs`) with no suffix; file-scope variables `g_` prefix; constants UPPER_SNAKE_CASE. 120-column, Microsoft brace style (braces on their own lines).
- Tests: headless; no existing test is weakened, deleted or converted; `shaderInfo` and `fillPipelineInfo` keep their behavior.
- `project(... VERSION 0.0.1 ...)` in `CMakeLists.txt` is not changed. Nothing is pushed. No `sudo`.
- Never edit `build/` or `out/`. Never edit `CMakePresets.json` or CI workflows.

## Assumptions
- This host's Direct3D 12 device accepts DXIL (shader model 6.0); the existing DXIL-based `GPURenderStateTest` passes here.
- The Windows SDK dxc at `/c/Program Files (x86)/Windows Kits/10/bin/10.0.26100.0/x64/dxc.exe` with `dxil.dll` beside it produces signed DXIL that D3D12 accepts.
- In WSL the GPU tests skip with the dummy video driver (no device), so `check-linux.sh` exercises only the device-free tests of the new suites.
- The `.spv` branch of the loaders is exercised only on a Vulkan device (e.g. WSL with `SDL_VIDEO_DRIVER=offscreen`), where the disk tests must fail-or-skip cleanly since no `.spv` test file exists; it is not exercised by the gates.

## Out of scope
- SPIR-V or METALLIB test blobs; any shader compiler integration (SDL_shadercross) or runtime compilation.
- A `.dxbc` disk format; fallbacks to a later format when the first accepted format's file is missing.
- Loader functions on `GPUDevice` (`GPUDevice::loadShader` and the like); a compute-pipeline builder; a GPU uploader (milestone 7); a frame helper.
- Builder properties (`props`), clear/remove setters, rvalue-qualified setter overloads.
- Converting existing tests to the new helpers.
- Version bumps, releases, pushing, CI or preset changes; formatting/lint as gates.

## Definition of Done (project)
```dod
# Re-configure build/ so new test files are globbed
cmd: cmake -S . -B build > /dev/null
expect: exit 0
# Windows build and all tests
cmd: bash tools/build-and-test.sh
expect: exit 0
# Linux build and all tests in WSL
cmd: bash tools/check-linux.sh
expect: exit 0
# New tests exist and pass
cmd: ctest --test-dir build -C Release -R '^(GPUShaderLoad|GPUComputePipelineLoad|GPUGraphicsPipelineBuilder)' --no-tests=error
expect: exit 0
# Builder is documented
cmd: grep -q 'GPUGraphicsPipelineBuilder' README.md && grep -q 'GPUGraphicsPipelineBuilder' AGENTS.md && grep -q 'GPUGraphicsPipelineBuilder' DEVELOPMENT.md
expect: exit 0
```
