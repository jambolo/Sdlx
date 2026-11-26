// Tests for GPURenderPass, the RAII render pass. These run headless: they create a GPU device without a window, and
// render into a texture, which they download and check. A machine without a usable GPU driver (such as a CI runner
// with no GPU) can't create a device, so the tests that need one are skipped there. The tests that draw also need the
// shared test shaders (GPUTestShaders.h) in a format the device accepts, and are skipped on a device that accepts
// neither DXBC nor MSL, such as a Vulkan device.

#include <Sdlx/GPUCommandBuffer.h>
#include <Sdlx/GPUDevice.h>
#include <Sdlx/GPUFence.h>
#include <Sdlx/GPUGraphicsPipeline.h>
#include <Sdlx/GPURenderPass.h>
#include <Sdlx/GPUShader.h>
#include <Sdlx/GPUTexture.h>
#include <Sdlx/GPUTransferBuffer.h>

#include <gtest/gtest.h>

#include "GPUTestShaders.h"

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

namespace
{

constexpr SDL_GPUShaderFormat ALL_FORMATS = SDL_GPU_SHADERFORMAT_PRIVATE | SDL_GPU_SHADERFORMAT_SPIRV |
                                            SDL_GPU_SHADERFORMAT_DXBC | SDL_GPU_SHADERFORMAT_DXIL |
                                            SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_METALLIB;

constexpr SDL_GPUTextureFormat TARGET_FORMAT = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
constexpr Uint32 SIZE = 8;

struct Rgba
{
    Uint8 r, g, b, a;
};

constexpr Rgba RED{255, 0, 0, 255};
constexpr Rgba GREEN{0, 255, 0, 255};
constexpr Rgba BLACK{0, 0, 0, 255};

} // namespace

// These need no device.

TEST(GPURenderPassTest, DefaultHoldsNothing)
{
    GPURenderPass p;
    EXPECT_EQ(p.get(), nullptr);
    EXPECT_FALSE(p);
    EXPECT_EQ(p.release(), nullptr);
    p.end(); // does nothing
}

TEST(GPURenderPassTest, BeginningWithoutACommandBufferFails)
{
    GPURenderPass p(nullptr, nullptr, 0);
    EXPECT_FALSE(p);
}

TEST(GPURenderPassTest, EndingNothingKeepsTheError)
{
    SDL_SetError("unchanged");
    {
        GPURenderPass p;
        p.reset();
        p.end();
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

namespace
{

// Creates a device and a render target for each test, and a pipeline that draws the test shaders if the device
// accepts their format. Skips the test if no driver works on this machine.
class GPURenderPassWithDeviceTest : public ::testing::Test
{
  protected:
    // A GPU device needs the video subsystem, even without a window. The dummy driver keeps it headless.
    void SetUp() override
    {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
        {
            GTEST_SKIP() << "The dummy video driver is not available: " << SDL_GetError();
        }
        videoInitialized_ = true;
        device_ = GPUDevice(ALL_FORMATS, false);
        if (!device_)
        {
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

        SDL_GPUShaderFormat const formats = device_.getShaderFormats();
        SDL_GPUShaderCreateInfo const vertexInfo = shaderInfo(formats, SDL_GPU_SHADERSTAGE_VERTEX);
        if (vertexInfo.code != nullptr)
        {
            GPUShader vertexShader = device_.createShader(vertexInfo);
            GPUShader fragmentShader = device_.createShader(shaderInfo(formats, SDL_GPU_SHADERSTAGE_FRAGMENT));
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
    void TearDown() override
    {
        pipeline_.reset();
        download_.reset();
        target_.reset();
        device_.reset();
        if (videoInitialized_)
        {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

    // Returns a color target that clears the target to a color and stores the result
    SDL_GPUColorTargetInfo clearTo(Rgba color) const
    {
        SDL_GPUColorTargetInfo info{};
        info.texture = target_.get();
        info.clear_color = SDL_FColor{color.r / 255.0f, color.g / 255.0f, color.b / 255.0f, color.a / 255.0f};
        info.load_op = SDL_GPU_LOADOP_CLEAR;
        info.store_op = SDL_GPU_STOREOP_STORE;
        return info;
    }

    // Records a download of the target, submits the command buffer, waits for it, and returns the target's pixels.
    // Any render pass must have ended.
    std::vector<Rgba> finish(Sdlx::GPUCommandBuffer &commands)
    {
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
        if (!fence)
        {
            ADD_FAILURE() << SDL_GetError();
            return pixels;
        }
        EXPECT_TRUE(fence.wait());
        auto map = download_.map(false);
        if (!map)
        {
            ADD_FAILURE() << SDL_GetError();
            return pixels;
        }
        pixels.resize(SIZE * SIZE);
        std::memcpy(pixels.data(), map.data(), SIZE * SIZE * 4);
        return pixels;
    }

    // Expects every pixel in a range of columns of the target to have a color
    static void expectColumns(std::vector<Rgba> const &pixels, Uint32 first, Uint32 last, Rgba color)
    {
        ASSERT_EQ(pixels.size(), SIZE * SIZE);
        for (Uint32 y = 0; y < SIZE; ++y)
        {
            for (Uint32 x = first; x < last; ++x)
            {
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

TEST_F(GPURenderPassWithDeviceTest, ClearsTheTarget)
{
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUColorTargetInfo const colorTarget = clearTo(GREEN);
    {
        GPURenderPass pass(commands.get(), &colorTarget, 1);
        ASSERT_TRUE(pass) << SDL_GetError();
    } // ended by the destructor
    expectColumns(finish(commands), 0, SIZE, GREEN);
}

TEST_F(GPURenderPassWithDeviceTest, Draws)
{
    if (!pipeline_)
    {
        GTEST_SKIP() << "The device (" << device_.getDriver() << ") accepts none of the test shaders' formats";
    }
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUColorTargetInfo const colorTarget = clearTo(BLACK);
    {
        GPURenderPass pass(commands.get(), &colorTarget, 1);
        ASSERT_TRUE(pass) << SDL_GetError();
        pass.bindGraphicsPipeline(pipeline_);
        pass.drawPrimitives(3);
    }
    expectColumns(finish(commands), 0, SIZE, RED);
}

TEST_F(GPURenderPassWithDeviceTest, Scissor)
{
    if (!pipeline_)
    {
        GTEST_SKIP() << "The device (" << device_.getDriver() << ") accepts none of the test shaders' formats";
    }
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUColorTargetInfo const colorTarget = clearTo(BLACK);
    {
        GPURenderPass pass(commands.get(), &colorTarget, 1);
        ASSERT_TRUE(pass) << SDL_GetError();
        pass.bindGraphicsPipeline(pipeline_);
        pass.setScissor(SDL_Rect{0, 0, int(SIZE / 2), int(SIZE)});
        pass.drawPrimitives(3);
    }
    std::vector<Rgba> const pixels = finish(commands);
    expectColumns(pixels, 0, SIZE / 2, RED);
    expectColumns(pixels, SIZE / 2, SIZE, BLACK);
}

TEST_F(GPURenderPassWithDeviceTest, Viewport)
{
    if (!pipeline_)
    {
        GTEST_SKIP() << "The device (" << device_.getDriver() << ") accepts none of the test shaders' formats";
    }
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUColorTargetInfo const colorTarget = clearTo(BLACK);
    {
        GPURenderPass pass(commands.get(), &colorTarget, 1);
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

TEST_F(GPURenderPassWithDeviceTest, EndLetsAnotherPassBegin)
{
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUColorTargetInfo const clearToBlack = clearTo(BLACK);
    GPURenderPass first(commands.get(), &clearToBlack, 1);
    ASSERT_TRUE(first) << SDL_GetError();
    first.end();
    EXPECT_FALSE(first);

    SDL_GPUColorTargetInfo const clearToGreen = clearTo(GREEN);
    GPURenderPass second(commands.get(), &clearToGreen, 1);
    ASSERT_TRUE(second) << SDL_GetError();
    second.end();
    expectColumns(finish(commands), 0, SIZE, GREEN);
}

TEST_F(GPURenderPassWithDeviceTest, MoveConstructionTransfersTheDutyToEnd)
{
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUColorTargetInfo const colorTarget = clearTo(GREEN);
    {
        GPURenderPass a(commands.get(), &colorTarget, 1);
        ASSERT_TRUE(a) << SDL_GetError();
        SDL_GPURenderPass *raw = a.get();
        GPURenderPass b(std::move(a));
        EXPECT_EQ(a.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        EXPECT_EQ(b.get(), raw);
    }
    expectColumns(finish(commands), 0, SIZE, GREEN);
}

TEST_F(GPURenderPassWithDeviceTest, MoveAssignmentTransfersTheDutyToEnd)
{
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUColorTargetInfo const colorTarget = clearTo(GREEN);
    {
        GPURenderPass b;
        GPURenderPass a(commands.get(), &colorTarget, 1);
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

TEST_F(GPURenderPassWithDeviceTest, ReleaseGivesUpTheDutyToEnd)
{
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUColorTargetInfo const colorTarget = clearTo(GREEN);
    SDL_GPURenderPass *raw = nullptr;
    {
        GPURenderPass pass(commands.get(), &colorTarget, 1);
        ASSERT_TRUE(pass) << SDL_GetError();
        raw = pass.release();
        EXPECT_FALSE(pass);
    }
    ASSERT_NE(raw, nullptr);
    SDL_EndGPURenderPass(raw);
    expectColumns(finish(commands), 0, SIZE, GREEN);
}

TEST_F(GPURenderPassWithDeviceTest, TakesOverAPass)
{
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

TEST_F(GPURenderPassWithDeviceTest, SwapExchangesPasses)
{
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUColorTargetInfo const colorTarget = clearTo(GREEN);
    {
        GPURenderPass a(commands.get(), &colorTarget, 1);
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
