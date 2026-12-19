// Tests for GPURenderPass, the RAII render pass. These run headless: they create a GPU device without a window, and
// render into a texture, which they download and check. A machine without a usable GPU driver (such as a CI runner
// with no GPU) can't create a device, so the tests that need one are skipped there. The tests that draw also need the
// shared test shaders (GPUTestShaders.h) in a format the device accepts, and are skipped on a device that accepts
// neither DXBC nor MSL, such as a Vulkan device.

#include <Sdlx/GPUBuffer.h>
#include <Sdlx/GPUCommandBuffer.h>
#include <Sdlx/GPUCopyPass.h>
#include <Sdlx/GPUDevice.h>
#include <Sdlx/GPUFence.h>
#include <Sdlx/GPUGraphicsPipeline.h>
#include <Sdlx/GPURenderPass.h>
#include <Sdlx/GPUSampler.h>
#include <Sdlx/GPUShader.h>
#include <Sdlx/GPUTexture.h>
#include <Sdlx/GPUTransferBuffer.h>

#include <gtest/gtest.h>

#include "GPUTestShaders.h"

#include <cstdint>
#include <cstring>
#include <type_traits>
#include <utility>
#include <vector>

using GPUTestShaders::shaderInfo;
using Sdlx::GPUDevice;
using Sdlx::GPUGraphicsPipeline;
using Sdlx::GPURenderPass;
using Sdlx::GPUShader;
using Sdlx::GPUTexture;
using Sdlx::GPUTransferBuffer;

static_assert(!std::is_copy_constructible_v<GPURenderPass>, "GPURenderPass must not be copyable");
static_assert(!std::is_copy_assignable_v<GPURenderPass>, "GPURenderPass must not be copyable");
static_assert(std::is_nothrow_move_constructible_v<GPURenderPass>, "GPURenderPass must be nothrow movable");
static_assert(std::is_nothrow_move_assignable_v<GPURenderPass>, "GPURenderPass must be nothrow movable");
static_assert(std::is_nothrow_swappable_v<GPURenderPass>, "GPURenderPass must be nothrow swappable");
static_assert(!std::is_convertible_v<SDL_GPURenderPass *, GPURenderPass>, "Taking over a pass must be explicit");
static_assert(!std::is_convertible_v<GPURenderPass, bool>, "operator bool must be explicit");
static_assert(
    std::is_constructible_v<GPURenderPass, Sdlx::GPUCommandBuffer &, SDL_GPUColorTargetInfo const *, std::uint32_t>,
    "A render pass is begun from a GPUCommandBuffer");
static_assert(
    !std::is_constructible_v<GPURenderPass, SDL_GPUCommandBuffer *, SDL_GPUColorTargetInfo const *, std::uint32_t>,
    "A render pass is not begun from a raw command buffer");
static_assert(
    !std::is_constructible_v<GPURenderPass, Sdlx::GPUCommandBuffer, SDL_GPUColorTargetInfo const *, std::uint32_t>,
    "A render pass is not begun from a temporary buffer");

namespace {

constexpr Sdlx::GPUDevice::ShaderFormat ALL_FORMATS =
    Sdlx::GPUDevice::ShaderFormat::PRIVATE | Sdlx::GPUDevice::ShaderFormat::SPIRV |
    Sdlx::GPUDevice::ShaderFormat::DXBC | Sdlx::GPUDevice::ShaderFormat::DXIL | Sdlx::GPUDevice::ShaderFormat::MSL |
    Sdlx::GPUDevice::ShaderFormat::METALLIB;

constexpr SDL_GPUTextureFormat TARGET_FORMAT = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
constexpr std::uint32_t SIZE = 8;

struct Rgba {
    std::uint8_t r, g, b, a;
};

constexpr Rgba RED{255, 0, 0, 255};
constexpr Rgba GREEN{0, 255, 0, 255};
constexpr Rgba BLACK{0, 0, 0, 255};

} // namespace

// These need no device.

TEST(GPURenderPassTest, DefaultHoldsNothing) {
    GPURenderPass p;
    EXPECT_EQ(p.get(), nullptr);
    EXPECT_FALSE(p);
    EXPECT_EQ(p.release(), nullptr);
    p.end(); // does nothing
}

TEST(GPURenderPassTest, BeginningWithoutACommandBufferFails) {
    Sdlx::GPUCommandBuffer none;
    GPURenderPass p(none, nullptr, 0);
    EXPECT_FALSE(p);
}

TEST(GPURenderPassTest, EndingNothingKeepsTheError) {
    SDL_SetError("unchanged");
    {
        GPURenderPass p;
        p.reset();
        p.end();
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

namespace {

// Creates a device and a render target for each test, and a pipeline that draws the test shaders if the device
// accepts their format. Skips the test if no driver works on this machine.
class GPURenderPassWithDeviceTest : public ::testing::Test {
  protected:
    // A GPU device needs the video subsystem, even without a window. The dummy driver keeps it headless.
    void SetUp() override {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
            GTEST_SKIP() << "The dummy video driver is not available: " << SDL_GetError();
        }
        videoInitialized_ = true;
        device_ = GPUDevice(ALL_FORMATS, false);
        if (!device_) {
            GTEST_SKIP() << "The GPU device could not be created: " << SDL_GetError();
        }

        SDL_GPUTextureCreateInfo targetInfo{};
        targetInfo.type = SDL_GPU_TEXTURETYPE_2D;
        targetInfo.format = TARGET_FORMAT;
        targetInfo.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
        targetInfo.width = SIZE;
        targetInfo.height = SIZE;
        targetInfo.layer_count_or_depth = 1;
        targetInfo.num_levels = 1;
        target_ = device_.createTexture(targetInfo);
        download_ = device_.createTransferBuffer(
            SDL_GPUTransferBufferCreateInfo{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, SIZE * SIZE * 4, 0});
        ASSERT_TRUE(target_) << SDL_GetError();
        ASSERT_TRUE(download_) << SDL_GetError();

        Sdlx::GPUDevice::ShaderFormat const formats = device_.getShaderFormats();
        SDL_GPUShaderCreateInfo const vertexInfo = shaderInfo(formats, Sdlx::GPUShader::Stage::VERTEX);
        if (vertexInfo.code != nullptr) {
            GPUShader vertexShader = device_.createShader(vertexInfo);
            GPUShader fragmentShader = device_.createShader(shaderInfo(formats, Sdlx::GPUShader::Stage::FRAGMENT));
            ASSERT_TRUE(vertexShader) << SDL_GetError();
            ASSERT_TRUE(fragmentShader) << SDL_GetError();
            SDL_GPUColorTargetDescription colorTarget{};
            colorTarget.format = TARGET_FORMAT;
            SDL_GPUGraphicsPipelineCreateInfo pipelineInfo{};
            pipelineInfo.vertex_shader = vertexShader.get();
            pipelineInfo.fragment_shader = fragmentShader.get();
            pipelineInfo.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
            pipelineInfo.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
            pipelineInfo.target_info.color_target_descriptions = &colorTarget;
            pipelineInfo.target_info.num_color_targets = 1;
            pipeline_ = device_.createGraphicsPipeline(pipelineInfo);
            ASSERT_TRUE(pipeline_) << SDL_GetError();
        }
    }

    // Everything the device created is released before it, and the device before the video subsystem quits
    void TearDown() override {
        pipeline_.reset();
        download_.reset();
        target_.reset();
        device_.reset();
        if (videoInitialized_) {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

    // Returns a color target that clears the target to a color and stores the result
    SDL_GPUColorTargetInfo clearTo(Rgba color) const {
        SDL_GPUColorTargetInfo info{};
        info.texture = target_.get();
        info.clear_color = SDL_FColor{color.r / 255.0f, color.g / 255.0f, color.b / 255.0f, color.a / 255.0f};
        info.load_op = SDL_GPU_LOADOP_CLEAR;
        info.store_op = SDL_GPU_STOREOP_STORE;
        return info;
    }

    // Records a download of the target, submits the command buffer, waits for it, and returns the target's pixels.
    // Any render pass must have ended.
    std::vector<Rgba> finish(Sdlx::GPUCommandBuffer &commands) {
        std::vector<Rgba> pixels;
        SDL_GPUCopyPass *copyPass = SDL_BeginGPUCopyPass(commands.get());
        SDL_GPUTextureRegion region{};
        region.texture = target_.get();
        region.w = SIZE;
        region.h = SIZE;
        region.d = 1;
        SDL_GPUTextureTransferInfo destination{download_.get(), 0, SIZE, SIZE};
        SDL_DownloadFromGPUTexture(copyPass, &region, &destination);
        SDL_EndGPUCopyPass(copyPass);
        Sdlx::GPUFence fence = commands.submitAndAcquireFence();
        if (!fence) {
            ADD_FAILURE() << SDL_GetError();
            return pixels;
        }
        EXPECT_TRUE(fence.wait());
        auto map = download_.map(false);
        if (!map) {
            ADD_FAILURE() << SDL_GetError();
            return pixels;
        }
        pixels.resize(SIZE * SIZE);
        std::memcpy(pixels.data(), map.data(), SIZE * SIZE * 4);
        return pixels;
    }

    // Expects every pixel in a range of columns of the target to have a color
    static void expectColumns(std::vector<Rgba> const &pixels, std::uint32_t first, std::uint32_t last, Rgba color) {
        ASSERT_EQ(pixels.size(), SIZE * SIZE);
        for (std::uint32_t y = 0; y < SIZE; ++y) {
            for (std::uint32_t x = first; x < last; ++x) {
                Rgba const p = pixels[y * SIZE + x];
                EXPECT_TRUE(p.r == color.r && p.g == color.g && p.b == color.b && p.a == color.a)
                    << "pixel (" << x << ", " << y << ") is " << int(p.r) << ", " << int(p.g) << ", " << int(p.b)
                    << ", " << int(p.a);
            }
        }
    }

    GPUDevice device_;
    GPUTexture target_;
    GPUTransferBuffer download_;
    GPUGraphicsPipeline pipeline_; // Draws red over the whole target, or owns nothing if the shaders aren't accepted

  private:
    bool videoInitialized_ = false;
};

} // namespace

TEST_F(GPURenderPassWithDeviceTest, ClearsTheTarget) {
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUColorTargetInfo const colorTarget = clearTo(GREEN);
    {
        GPURenderPass pass(commands, &colorTarget, 1);
        ASSERT_TRUE(pass) << SDL_GetError();
    } // ended by the destructor
    expectColumns(finish(commands), 0, SIZE, GREEN);
}

TEST_F(GPURenderPassWithDeviceTest, Draws) {
    if (!pipeline_) {
        GTEST_SKIP() << "The device (" << device_.getDriver() << ") accepts none of the test shaders' formats";
    }
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUColorTargetInfo const colorTarget = clearTo(BLACK);
    {
        GPURenderPass pass(commands, &colorTarget, 1);
        ASSERT_TRUE(pass) << SDL_GetError();
        pass.bindGraphicsPipeline(pipeline_);
        pass.drawPrimitives(3);
    }
    expectColumns(finish(commands), 0, SIZE, RED);
}

TEST_F(GPURenderPassWithDeviceTest, Scissor) {
    if (!pipeline_) {
        GTEST_SKIP() << "The device (" << device_.getDriver() << ") accepts none of the test shaders' formats";
    }
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUColorTargetInfo const colorTarget = clearTo(BLACK);
    {
        GPURenderPass pass(commands, &colorTarget, 1);
        ASSERT_TRUE(pass) << SDL_GetError();
        pass.bindGraphicsPipeline(pipeline_);
        pass.setScissor(SDL_Rect{0, 0, int(SIZE / 2), int(SIZE)});
        pass.drawPrimitives(3);
    }
    std::vector<Rgba> const pixels = finish(commands);
    expectColumns(pixels, 0, SIZE / 2, RED);
    expectColumns(pixels, SIZE / 2, SIZE, BLACK);
}

TEST_F(GPURenderPassWithDeviceTest, Viewport) {
    if (!pipeline_) {
        GTEST_SKIP() << "The device (" << device_.getDriver() << ") accepts none of the test shaders' formats";
    }
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUColorTargetInfo const colorTarget = clearTo(BLACK);
    {
        GPURenderPass pass(commands, &colorTarget, 1);
        ASSERT_TRUE(pass) << SDL_GetError();
        pass.bindGraphicsPipeline(pipeline_);
        pass.setViewport(SDL_GPUViewport{SIZE / 2.0f, 0.0f, SIZE / 2.0f, float(SIZE), 0.0f, 1.0f});
        pass.setBlendConstants(SDL_FColor{1.0f, 1.0f, 1.0f, 1.0f}); // unused by the pipeline
        pass.setStencilReference(0);                                // unused by the pipeline
        pass.drawPrimitives(3);
    }
    std::vector<Rgba> const pixels = finish(commands);
    expectColumns(pixels, 0, SIZE / 2, BLACK);
    expectColumns(pixels, SIZE / 2, SIZE, RED);
}

TEST_F(GPURenderPassWithDeviceTest, EndLetsAnotherPassBegin) {
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUColorTargetInfo const clearToBlack = clearTo(BLACK);
    GPURenderPass first(commands, &clearToBlack, 1);
    ASSERT_TRUE(first) << SDL_GetError();
    first.end();
    EXPECT_FALSE(first);

    SDL_GPUColorTargetInfo const clearToGreen = clearTo(GREEN);
    GPURenderPass second(commands, &clearToGreen, 1);
    ASSERT_TRUE(second) << SDL_GetError();
    second.end();
    expectColumns(finish(commands), 0, SIZE, GREEN);
}

TEST_F(GPURenderPassWithDeviceTest, MoveConstructionTransfersTheDutyToEnd) {
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUColorTargetInfo const colorTarget = clearTo(GREEN);
    {
        GPURenderPass a(commands, &colorTarget, 1);
        ASSERT_TRUE(a) << SDL_GetError();
        SDL_GPURenderPass *raw = a.get();
        GPURenderPass b(std::move(a));
        EXPECT_EQ(a.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        EXPECT_EQ(b.get(), raw);
    }
    expectColumns(finish(commands), 0, SIZE, GREEN);
}

TEST_F(GPURenderPassWithDeviceTest, MoveAssignmentTransfersTheDutyToEnd) {
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUColorTargetInfo const colorTarget = clearTo(GREEN);
    {
        GPURenderPass b;
        GPURenderPass a(commands, &colorTarget, 1);
        ASSERT_TRUE(a) << SDL_GetError();
        SDL_GPURenderPass *raw = a.get();
        b = std::move(a);
        EXPECT_EQ(a.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        EXPECT_EQ(b.get(), raw);
        GPURenderPass &alias = b;
        b = std::move(alias);
        EXPECT_EQ(b.get(), raw);
    }
    expectColumns(finish(commands), 0, SIZE, GREEN);
}

TEST_F(GPURenderPassWithDeviceTest, ReleaseGivesUpTheDutyToEnd) {
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUColorTargetInfo const colorTarget = clearTo(GREEN);
    SDL_GPURenderPass *raw = nullptr;
    {
        GPURenderPass pass(commands, &colorTarget, 1);
        ASSERT_TRUE(pass) << SDL_GetError();
        raw = pass.release();
        EXPECT_FALSE(pass);
    }
    ASSERT_NE(raw, nullptr);
    SDL_EndGPURenderPass(raw);
    expectColumns(finish(commands), 0, SIZE, GREEN);
}

TEST_F(GPURenderPassWithDeviceTest, TakesOverAPass) {
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUColorTargetInfo const colorTarget = clearTo(GREEN);
    {
        GPURenderPass pass;
        SDL_GPURenderPass *raw = SDL_BeginGPURenderPass(commands.get(), &colorTarget, 1, nullptr);
        ASSERT_NE(raw, nullptr) << SDL_GetError();
        pass.reset(raw);
        EXPECT_EQ(pass.get(), raw);
        pass.reset(raw); // the same pass: nothing happens
        EXPECT_EQ(pass.get(), raw);
    }
    expectColumns(finish(commands), 0, SIZE, GREEN);
}

TEST_F(GPURenderPassWithDeviceTest, SwapExchangesPasses) {
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUColorTargetInfo const colorTarget = clearTo(GREEN);
    {
        GPURenderPass a(commands, &colorTarget, 1);
        GPURenderPass b;
        ASSERT_TRUE(a) << SDL_GetError();
        SDL_GPURenderPass *raw = a.get();
        a.swap(b);
        EXPECT_EQ(a.get(), nullptr);
        EXPECT_EQ(b.get(), raw);
        using std::swap;
        swap(a, b);
        EXPECT_EQ(a.get(), raw);
        EXPECT_EQ(b.get(), nullptr);
    }
    expectColumns(finish(commands), 0, SIZE, GREEN);
}

namespace {

class GPUPassLifetime : public ::testing::Test {
  protected:
    void SetUp() override {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        device_ = GPUDevice(ALL_FORMATS, false);
        if (!device_) {
            GTEST_SKIP() << "The GPU device could not be created: " << SDL_GetError();
        }
        SDL_GPUTextureCreateInfo info = {};
        info.type = SDL_GPU_TEXTURETYPE_2D;
        info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
        info.width = 4;
        info.height = 4;
        info.layer_count_or_depth = 1;
        info.num_levels = 1;
        target_ = device_.createTexture(info);
        ASSERT_TRUE(target_) << SDL_GetError();
        commands_ = device_.acquireCommandBuffer();
        ASSERT_TRUE(commands_) << SDL_GetError();
    }

    void TearDown() override {
        // Each test ends with SDL fully quit, so the executable also passes as one process.
        commands_.reset();
        target_.reset();
        device_.reset();
        SDL_Quit();
    }

    SDL_GPUColorTargetInfo clearTarget() const {
        SDL_GPUColorTargetInfo info = {};
        info.texture = target_.get();
        info.clear_color = SDL_FColor{0.0f, 0.0f, 0.0f, 1.0f};
        info.load_op = SDL_GPU_LOADOP_CLEAR;
        info.store_op = SDL_GPU_STOREOP_STORE;
        return info;
    }

    GPUDevice device_;
    Sdlx::GPUCommandBuffer commands_;
    GPUTexture target_;
};

TEST_F(GPUPassLifetime, RenderPassIsEmptyOnceAnotherPassBegins) {
    SDL_GPUColorTargetInfo const target = clearTarget();
    GPURenderPass pass(commands_, &target, 1);
    ASSERT_TRUE(pass) << SDL_GetError();
    Sdlx::GPUCopyPass next(commands_);
    ASSERT_TRUE(next) << SDL_GetError();
    EXPECT_FALSE(pass);
    EXPECT_EQ(pass.get(), nullptr);
    SDL_SetError("unchanged");
    pass.end();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
    next.end();
    EXPECT_TRUE(commands_.submit());
}

TEST_F(GPUPassLifetime, RenderPassIsEmptyAfterSubmit) {
    SDL_GPUColorTargetInfo const target = clearTarget();
    GPURenderPass pass(commands_, &target, 1);
    ASSERT_TRUE(pass) << SDL_GetError();
    EXPECT_TRUE(commands_.submit());
    EXPECT_FALSE(pass);
    SDL_SetError("unchanged");
    pass.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(GPUPassLifetime, RenderPassMoveKeepsTheTracking) {
    SDL_GPUColorTargetInfo const target = clearTarget();
    GPURenderPass a(commands_, &target, 1);
    ASSERT_TRUE(a) << SDL_GetError();
    GPURenderPass b(std::move(a));
    EXPECT_TRUE(b);
    commands_.endPass();
    EXPECT_FALSE(b);
    EXPECT_TRUE(commands_.submit());
}

TEST_F(GPUPassLifetime, RenderPassReleaseStopsTheTracking) {
    SDL_GPUColorTargetInfo const target = clearTarget();
    GPURenderPass a(commands_, &target, 1);
    ASSERT_TRUE(a) << SDL_GetError();
    SDL_GPURenderPass *raw = a.release();
    ASSERT_NE(raw, nullptr);
    SDL_SetError("unchanged");
    commands_.endPass();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
    SDL_EndGPURenderPass(raw);
    EXPECT_TRUE(commands_.submit());
}

TEST_F(GPUPassLifetime, RenderPassOnAnEmptyBufferBeginsNothing) {
    SDL_GPUColorTargetInfo const target = clearTarget();
    Sdlx::GPUCommandBuffer none;
    GPURenderPass p(none, &target, 1);
    EXPECT_FALSE(p);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'command_buffer' is invalid");
}

TEST_F(GPUPassLifetime, TakenOverRenderPassIsEmptyAfterQuit) {
    SDL_GPUColorTargetInfo const target = clearTarget();
    SDL_GPURenderPass *raw = SDL_BeginGPURenderPass(commands_.get(), &target, 1, nullptr);
    ASSERT_NE(raw, nullptr) << SDL_GetError();
    GPURenderPass taken(raw);
    EXPECT_EQ(taken.get(), raw);
    GPURenderPass pass(std::move(taken)); // the session moves with the pass
    EXPECT_EQ(pass.get(), raw);
    SDL_Quit();
    EXPECT_FALSE(pass);
    EXPECT_EQ(pass.get(), nullptr);
    EXPECT_EQ(pass.release(), nullptr);
    SDL_SetError("unchanged");
    pass.end();
    commands_.reset();
    target_.reset();
    device_.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(GPUPassLifetime, RenderPassTakenOverBeforeQuitIsNotEndedAfterIt) {
    SDL_GPUColorTargetInfo const target = clearTarget();
    SDL_GPURenderPass *raw = SDL_BeginGPURenderPass(commands_.get(), &target, 1, nullptr);
    ASSERT_NE(raw, nullptr) << SDL_GetError();
    {
        GPURenderPass pass(raw);
        GPURenderPass other;
        pass.swap(other); // the session is exchanged with the pass
        EXPECT_EQ(other.get(), raw);
        SDL_Quit();
        EXPECT_FALSE(other);
        SDL_SetError("unchanged");
    }
    commands_.reset();
    target_.reset();
    device_.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

// A 4x4 texture that can be sampled
SDL_GPUTextureCreateInfo samplerTextureInfo() {
    SDL_GPUTextureCreateInfo info{};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    info.width = 4;
    info.height = 4;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    return info;
}

TEST_F(GPURenderPassWithDeviceTest, WrapperBindingsRefuseEmptyWrappers) {
    GPUTexture texture = device_.createTexture(samplerTextureInfo());
    Sdlx::GPUSampler sampler = device_.createSampler(SDL_GPUSamplerCreateInfo{});
    Sdlx::GPUBuffer buffer = device_.createBuffer(SDL_GPUBufferCreateInfo{SDL_GPU_BUFFERUSAGE_VERTEX, 16, 0});
    ASSERT_TRUE(texture) << SDL_GetError();
    ASSERT_TRUE(sampler) << SDL_GetError();
    ASSERT_TRUE(buffer) << SDL_GetError();
    Sdlx::GPUBuffer none;
    GPUTexture noTexture;
    Sdlx::GPUSampler noSampler;
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUColorTargetInfo colorTarget = clearTo(GREEN);
    GPURenderPass pass(commands, &colorTarget, 1);
    ASSERT_TRUE(pass) << SDL_GetError();

    EXPECT_FALSE(pass.bindVertexBuffer(0, none));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'buffer' is invalid");
    EXPECT_FALSE(pass.bindFragmentSampler(0, noTexture, sampler));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'texture' is invalid");
    EXPECT_FALSE(pass.bindFragmentSampler(0, texture, noSampler));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'sampler' is invalid");

    pass.end();
    EXPECT_FALSE(pass.bindVertexBuffer(0, buffer));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'render_pass' is invalid");
}

TEST_F(GPURenderPassWithDeviceTest, BindsWrappers) {
    Sdlx::GPUBuffer vertex = device_.createBuffer(SDL_GPUBufferCreateInfo{SDL_GPU_BUFFERUSAGE_VERTEX, 16, 0});
    Sdlx::GPUBuffer index = device_.createBuffer(SDL_GPUBufferCreateInfo{SDL_GPU_BUFFERUSAGE_INDEX, 16, 0});
    Sdlx::GPUBuffer storage =
        device_.createBuffer(SDL_GPUBufferCreateInfo{SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, 16, 0});
    GPUTexture texture = device_.createTexture(samplerTextureInfo());
    Sdlx::GPUSampler sampler = device_.createSampler(SDL_GPUSamplerCreateInfo{});
    ASSERT_TRUE(vertex) << SDL_GetError();
    ASSERT_TRUE(index) << SDL_GetError();
    ASSERT_TRUE(storage) << SDL_GetError();
    ASSERT_TRUE(texture) << SDL_GetError();
    ASSERT_TRUE(sampler) << SDL_GetError();
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUColorTargetInfo colorTarget = clearTo(GREEN);
    GPURenderPass pass(commands, &colorTarget, 1);
    ASSERT_TRUE(pass) << SDL_GetError();

    SDL_SetError("unchanged");
    EXPECT_TRUE(pass.bindVertexBuffer(0, vertex));
    EXPECT_TRUE(pass.bindIndexBuffer(index, Sdlx::GPURenderPass::IndexElementSize::BITS_16));
    EXPECT_TRUE(pass.bindFragmentSampler(0, texture, sampler));
    EXPECT_TRUE(pass.bindFragmentStorageBuffer(0, storage));
    EXPECT_STREQ(SDL_GetError(), "unchanged");
    pass.end();
    EXPECT_TRUE(commands.submit()) << SDL_GetError();
}

} // namespace
