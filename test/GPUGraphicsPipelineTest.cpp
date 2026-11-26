// Tests for GPUGraphicsPipeline, the owning SDL_GPUGraphicsPipeline wrapper. These run headless: they create a GPU
// device without a window, and draw into a texture. A machine without a usable GPU driver (such as a CI runner with
// no GPU) can't create a device, so the tests that need one are skipped there.
//
// A pipeline needs shaders in a format the device accepts. These tests use the shared test shaders in GPUTestShaders.h,
// a full-screen vertex shader and a solid red fragment shader, as DXBC and MSL. A device that accepts neither, such as
// a Vulkan device (SPIR-V only), skips the tests that create pipelines.
//
// SDL can't tell whether a pipeline has been released, so the ownership tests check only which pointers each
// GPUGraphicsPipeline holds. The drawing test checks that a pipeline works.

#include <Sdlx/GPUCommandBuffer.h>
#include <Sdlx/GPUDevice.h>
#include <Sdlx/GPUFence.h>
#include <Sdlx/GPUGraphicsPipeline.h>
#include <Sdlx/GPUShader.h>
#include <Sdlx/GPUTexture.h>
#include <Sdlx/GPUTransferBuffer.h>

#include <gtest/gtest.h>

#include "GPUTestShaders.h"

#include <cstring>
#include <type_traits>
#include <utility>

using Sdlx::GPUDevice;
using Sdlx::GPUGraphicsPipeline;
using Sdlx::GPUShader;
using Sdlx::GPUTexture;
using Sdlx::GPUTransferBuffer;
using GPUTestShaders::shaderInfo;

static_assert(!std::is_copy_constructible_v<GPUGraphicsPipeline>, "GPUGraphicsPipeline must not be copyable");
static_assert(!std::is_copy_assignable_v<GPUGraphicsPipeline>, "GPUGraphicsPipeline must not be copyable");
static_assert(std::is_nothrow_move_constructible_v<GPUGraphicsPipeline>, "GPUGraphicsPipeline must be nothrow movable");
static_assert(std::is_nothrow_move_assignable_v<GPUGraphicsPipeline>, "GPUGraphicsPipeline must be nothrow movable");
static_assert(std::is_nothrow_swappable_v<GPUGraphicsPipeline>, "GPUGraphicsPipeline must be nothrow swappable");
static_assert(!std::is_convertible_v<GPUGraphicsPipeline, bool>, "operator bool must be explicit");
static_assert(std::is_constructible_v<GPUGraphicsPipeline, GPUDevice const &, SDL_GPUGraphicsPipelineCreateInfo const &>,
              "GPUGraphicsPipeline must be created from a GPUDevice");
static_assert(!std::is_constructible_v<GPUGraphicsPipeline, SDL_GPUDevice *, SDL_GPUGraphicsPipelineCreateInfo const &>,
              "GPUGraphicsPipeline must not be created from a raw device");
static_assert(std::is_constructible_v<GPUGraphicsPipeline, GPUDevice const &, SDL_GPUGraphicsPipeline *>,
              "GPUGraphicsPipeline must adopt with a GPUDevice");
static_assert(!std::is_constructible_v<GPUGraphicsPipeline, SDL_GPUDevice *, SDL_GPUGraphicsPipeline *>,
              "GPUGraphicsPipeline must not adopt with a raw device");

namespace
{

constexpr SDL_GPUShaderFormat ALL_FORMATS = SDL_GPU_SHADERFORMAT_PRIVATE | SDL_GPU_SHADERFORMAT_SPIRV |
                                            SDL_GPU_SHADERFORMAT_DXBC | SDL_GPU_SHADERFORMAT_DXIL |
                                            SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_METALLIB;

constexpr SDL_GPUTextureFormat TARGET_FORMAT = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
constexpr Uint32 SIZE = 8;

} // namespace

// These need no device.

TEST(GPUGraphicsPipelineTest, DefaultOwnsNothing)
{
    GPUGraphicsPipeline p;
    EXPECT_EQ(p.get(), nullptr);
    EXPECT_FALSE(p.getDevice());
    EXPECT_FALSE(p);
    EXPECT_EQ(p.getInfo().target_info.num_color_targets, 0u);
    EXPECT_EQ(p.release(), nullptr);
}

TEST(GPUGraphicsPipelineTest, CreatingWithoutADeviceFails)
{
    GPUDevice none;
    GPUGraphicsPipeline p(none, SDL_GPUGraphicsPipelineCreateInfo{});
    EXPECT_FALSE(p);
    EXPECT_FALSE(p.getDevice());
}

TEST(GPUGraphicsPipelineTest, TakingNothingOwnsNothing)
{
    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.target_info.num_color_targets = 1;
    GPUDevice none;
    GPUGraphicsPipeline p(none, nullptr, info);
    EXPECT_FALSE(p);
    EXPECT_FALSE(p.getDevice());
    EXPECT_EQ(p.getInfo().target_info.num_color_targets, 0u);
}

TEST(GPUGraphicsPipelineTest, DestroyingNothingKeepsTheError)
{
    SDL_SetError("unchanged");
    {
        GPUGraphicsPipeline p;
        p.reset();
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

namespace
{

// Creates a device and the test shaders for each test, or skips the test if no driver works on this machine or the
// device accepts none of the test shaders' formats
class GPUGraphicsPipelineWithDeviceTest : public ::testing::Test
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
        SDL_GPUShaderFormat const formats = device_.getShaderFormats();
        SDL_GPUShaderCreateInfo const vertexInfo = shaderInfo(formats, SDL_GPU_SHADERSTAGE_VERTEX);
        if (vertexInfo.code == nullptr)
        {
            GTEST_SKIP() << "The device (" << device_.getDriver() << ") accepts none of the test shaders' formats";
        }
        vertexShader_ = device_.createShader(vertexInfo);
        fragmentShader_ = device_.createShader(shaderInfo(formats, SDL_GPU_SHADERSTAGE_FRAGMENT));
        ASSERT_TRUE(vertexShader_) << SDL_GetError();
        ASSERT_TRUE(fragmentShader_) << SDL_GetError();

        colorTarget_.format = TARGET_FORMAT;
        info_.vertex_shader = vertexShader_.get();
        info_.fragment_shader = fragmentShader_.get();
        info_.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        info_.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        info_.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        info_.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
        info_.target_info.color_target_descriptions = &colorTarget_;
        info_.target_info.num_color_targets = 1;
    }

    // Everything the device created is released before it, and the device before the video subsystem quits
    void TearDown() override
    {
        vertexShader_.reset();
        fragmentShader_.reset();
        device_.reset();
        if (videoInitialized_)
        {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

    // Returns a new pipeline
    SDL_GPUGraphicsPipeline *newPipeline() const { return SDL_CreateGPUGraphicsPipeline(device_.get(), &info_); }

    GPUDevice device_;
    GPUShader vertexShader_;
    GPUShader fragmentShader_;
    SDL_GPUColorTargetDescription colorTarget_{};
    SDL_GPUGraphicsPipelineCreateInfo info_{}; // A pipeline that draws the test shaders to one RGBA target

  private:
    bool videoInitialized_ = false;
};

} // namespace

TEST_F(GPUGraphicsPipelineWithDeviceTest, CreatesAPipeline)
{
    SDL_GPUGraphicsPipelineCreateInfo info = info_;
    info.props = SDL_CreateProperties();
    GPUGraphicsPipeline p(device_, info);
    SDL_DestroyProperties(info.props);
    ASSERT_TRUE(p) << SDL_GetError();
    EXPECT_EQ(p.getDevice().get(), device_.get());
    EXPECT_EQ(p.getInfo().primitive_type, SDL_GPU_PRIMITIVETYPE_TRIANGLELIST);
    EXPECT_EQ(p.getInfo().target_info.num_color_targets, 1u);
    // The pointers may no longer be valid, so they aren't kept
    EXPECT_EQ(p.getInfo().vertex_shader, nullptr);
    EXPECT_EQ(p.getInfo().fragment_shader, nullptr);
    EXPECT_EQ(p.getInfo().target_info.color_target_descriptions, nullptr);
    EXPECT_EQ(p.getInfo().props, 0u);
}

TEST_F(GPUGraphicsPipelineWithDeviceTest, DeviceCreatesAPipeline)
{
    GPUGraphicsPipeline p = device_.createGraphicsPipeline(info_);
    ASSERT_TRUE(p) << SDL_GetError();
    EXPECT_EQ(p.getDevice().get(), device_.get());
    EXPECT_EQ(p.getInfo().target_info.num_color_targets, 1u);
}

TEST_F(GPUGraphicsPipelineWithDeviceTest, ShadersCanBeReleasedAfterCreation)
{
    GPUGraphicsPipeline p = device_.createGraphicsPipeline(info_);
    ASSERT_TRUE(p) << SDL_GetError();
    vertexShader_.reset();
    fragmentShader_.reset();
    EXPECT_TRUE(p);
}

TEST_F(GPUGraphicsPipelineWithDeviceTest, Draws)
{
    GPUGraphicsPipeline pipeline = device_.createGraphicsPipeline(info_);
    ASSERT_TRUE(pipeline) << SDL_GetError();

    SDL_GPUTextureCreateInfo targetInfo{};
    targetInfo.type = SDL_GPU_TEXTURETYPE_2D;
    targetInfo.format = TARGET_FORMAT;
    targetInfo.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    targetInfo.width = SIZE;
    targetInfo.height = SIZE;
    targetInfo.layer_count_or_depth = 1;
    targetInfo.num_levels = 1;
    GPUTexture target = device_.createTexture(targetInfo);
    GPUTransferBuffer download =
        device_.createTransferBuffer(SDL_GPUTransferBufferCreateInfo{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD,
                                                                     SIZE * SIZE * 4, 0});
    ASSERT_TRUE(target) << SDL_GetError();
    ASSERT_TRUE(download) << SDL_GetError();

    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();

    // Clear the target to black, then draw the full-screen red triangle
    SDL_GPUColorTargetInfo colorTarget{};
    colorTarget.texture = target.get();
    colorTarget.clear_color = SDL_FColor{0.0f, 0.0f, 0.0f, 1.0f};
    colorTarget.load_op = SDL_GPU_LOADOP_CLEAR;
    colorTarget.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass *renderPass = SDL_BeginGPURenderPass(commands.get(), &colorTarget, 1, nullptr);
    ASSERT_NE(renderPass, nullptr) << SDL_GetError();
    SDL_BindGPUGraphicsPipeline(renderPass, pipeline.get());
    SDL_DrawGPUPrimitives(renderPass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(renderPass);

    SDL_GPUCopyPass *copyPass = SDL_BeginGPUCopyPass(commands.get());
    SDL_GPUTextureRegion region{};
    region.texture = target.get();
    region.w = SIZE;
    region.h = SIZE;
    region.d = 1;
    SDL_GPUTextureTransferInfo destination{download.get(), 0, SIZE, SIZE};
    SDL_DownloadFromGPUTexture(copyPass, &region, &destination);
    SDL_EndGPUCopyPass(copyPass);

    Sdlx::GPUFence fence = commands.submitAndAcquireFence();
    ASSERT_TRUE(fence) << SDL_GetError();
    EXPECT_TRUE(fence.wait());

    auto map = download.map(false);
    ASSERT_TRUE(map) << SDL_GetError();
    Uint8 const *pixels = static_cast<Uint8 const *>(map.data());
    for (Uint32 i = 0; i < SIZE * SIZE; ++i)
    {
        EXPECT_EQ(pixels[i * 4 + 0], 255) << "pixel " << i;
        EXPECT_EQ(pixels[i * 4 + 1], 0) << "pixel " << i;
        EXPECT_EQ(pixels[i * 4 + 2], 0) << "pixel " << i;
        EXPECT_EQ(pixels[i * 4 + 3], 255) << "pixel " << i;
    }
}

TEST_F(GPUGraphicsPipelineWithDeviceTest, TakesOwnership)
{
    SDL_GPUGraphicsPipeline *raw = newPipeline();
    ASSERT_NE(raw, nullptr) << SDL_GetError();
    GPUGraphicsPipeline p(device_, raw, info_);
    EXPECT_EQ(p.get(), raw);
    EXPECT_EQ(p.getDevice().get(), device_.get());
    EXPECT_EQ(p.getInfo().target_info.num_color_targets, 1u);
    EXPECT_EQ(p.getInfo().vertex_shader, nullptr);

    SDL_GPUGraphicsPipeline *unknown = newPipeline();
    ASSERT_NE(unknown, nullptr);
    GPUGraphicsPipeline withoutInfo(device_, unknown);
    EXPECT_EQ(withoutInfo.getInfo().target_info.num_color_targets, 0u);
}

TEST_F(GPUGraphicsPipelineWithDeviceTest, MoveConstructionTransfersOwnership)
{
    GPUGraphicsPipeline a = device_.createGraphicsPipeline(info_);
    ASSERT_TRUE(a);
    SDL_GPUGraphicsPipeline *raw = a.get();
    GPUGraphicsPipeline b(std::move(a));
    EXPECT_EQ(a.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_FALSE(a.getDevice());
    EXPECT_EQ(a.getInfo().target_info.num_color_targets, 0u);
    EXPECT_EQ(b.get(), raw);
    EXPECT_EQ(b.getDevice().get(), device_.get());
    EXPECT_EQ(b.getInfo().target_info.num_color_targets, 1u);
}

TEST_F(GPUGraphicsPipelineWithDeviceTest, MoveAssignmentTransfersOwnership)
{
    GPUGraphicsPipeline a = device_.createGraphicsPipeline(info_);
    GPUGraphicsPipeline b = device_.createGraphicsPipeline(info_);
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    SDL_GPUGraphicsPipeline *raw = b.get();
    a = std::move(b);
    EXPECT_EQ(a.get(), raw);
    EXPECT_EQ(b.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_FALSE(b.getDevice());
}

TEST_F(GPUGraphicsPipelineWithDeviceTest, SelfMoveAssignmentKeepsThePipeline)
{
    GPUGraphicsPipeline p = device_.createGraphicsPipeline(info_);
    ASSERT_TRUE(p);
    SDL_GPUGraphicsPipeline *raw = p.get();
    GPUGraphicsPipeline &alias = p;
    p = std::move(alias);
    EXPECT_EQ(p.get(), raw);
    EXPECT_EQ(p.getDevice().get(), device_.get());
    EXPECT_EQ(p.getInfo().target_info.num_color_targets, 1u);
}

TEST_F(GPUGraphicsPipelineWithDeviceTest, ReleaseGivesUpOwnership)
{
    GPUGraphicsPipeline p = device_.createGraphicsPipeline(info_);
    ASSERT_TRUE(p);
    GPUDevice device = p.getDevice();
    SDL_GPUGraphicsPipeline *raw = p.release();
    ASSERT_NE(raw, nullptr);
    EXPECT_FALSE(p);
    EXPECT_FALSE(p.getDevice());
    EXPECT_EQ(p.getInfo().target_info.num_color_targets, 0u);
    SDL_ReleaseGPUGraphicsPipeline(device.get(), raw);
}

TEST_F(GPUGraphicsPipelineWithDeviceTest, Reset)
{
    GPUGraphicsPipeline p = device_.createGraphicsPipeline(info_);
    ASSERT_TRUE(p);
    SDL_GPUGraphicsPipeline *raw = newPipeline();
    ASSERT_NE(raw, nullptr);
    p.reset(device_, raw, info_);
    EXPECT_EQ(p.get(), raw);
    p.reset();
    EXPECT_FALSE(p);
    EXPECT_FALSE(p.getDevice());
    EXPECT_EQ(p.getInfo().target_info.num_color_targets, 0u);
}

TEST_F(GPUGraphicsPipelineWithDeviceTest, ResetToTheSamePipelineKeepsIt)
{
    GPUGraphicsPipeline p = device_.createGraphicsPipeline(info_);
    ASSERT_TRUE(p);
    SDL_GPUGraphicsPipeline *raw = p.get();
    p.reset(device_, raw, info_);
    EXPECT_EQ(p.get(), raw);
    EXPECT_EQ(p.getDevice().get(), device_.get());
}

TEST_F(GPUGraphicsPipelineWithDeviceTest, SwapExchangesPipelines)
{
    GPUGraphicsPipeline a = device_.createGraphicsPipeline(info_);
    GPUGraphicsPipeline b;
    ASSERT_TRUE(a);
    SDL_GPUGraphicsPipeline *raw = a.get();
    a.swap(b);
    EXPECT_EQ(a.get(), nullptr);
    EXPECT_EQ(b.get(), raw);
    EXPECT_EQ(b.getInfo().target_info.num_color_targets, 1u);
    using std::swap;
    swap(a, b);
    EXPECT_EQ(a.get(), raw);
    EXPECT_EQ(b.get(), nullptr);
}

namespace
{

// Each test makes a pipeline from the device and ends with SDL fully quit
class GPUResourceLifetime : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        device_ = GPUDevice(ALL_FORMATS, false);
        if (!device_)
        {
            GTEST_SKIP() << "The GPU device could not be created: " << SDL_GetError();
        }
        SDL_GPUShaderFormat const formats = device_.getShaderFormats();
        SDL_GPUShaderCreateInfo const vertexInfo = shaderInfo(formats, SDL_GPU_SHADERSTAGE_VERTEX);
        if (vertexInfo.code == nullptr)
        {
            GTEST_SKIP() << "The device (" << device_.getDriver() << ") accepts none of the test shaders' formats";
        }
        vertexShader_ = device_.createShader(vertexInfo);
        fragmentShader_ = device_.createShader(shaderInfo(formats, SDL_GPU_SHADERSTAGE_FRAGMENT));
        ASSERT_TRUE(vertexShader_) << SDL_GetError();
        ASSERT_TRUE(fragmentShader_) << SDL_GetError();

        colorTarget_.format = TARGET_FORMAT;
        info_.vertex_shader = vertexShader_.get();
        info_.fragment_shader = fragmentShader_.get();
        info_.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        info_.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        info_.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        info_.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
        info_.target_info.color_target_descriptions = &colorTarget_;
        info_.target_info.num_color_targets = 1;
    }

    // Resources first, the device last. Each test ends with SDL fully quit, so the executable also passes as one
    // process.
    void TearDown() override
    {
        vertexShader_.reset();
        fragmentShader_.reset();
        device_.reset();
        SDL_Quit();
    }

    GPUDevice device_;
    GPUShader vertexShader_;
    GPUShader fragmentShader_;
    SDL_GPUColorTargetDescription colorTarget_{};
    SDL_GPUGraphicsPipelineCreateInfo info_{};
};

} // namespace

TEST_F(GPUResourceLifetime, GraphicsPipelineKeepsItsDeviceAlive)
{
    GPUGraphicsPipeline v(device_, info_);
    vertexShader_.reset();
    fragmentShader_.reset();
    ASSERT_TRUE(v) << SDL_GetError();
    GPUDevice observer = GPUDevice::borrow(device_.get());
    device_.reset();
    EXPECT_TRUE(observer);
    EXPECT_TRUE(v);
    EXPECT_EQ(v.getDevice().get(), observer.get());
    v.reset();
    EXPECT_FALSE(observer);
}

TEST_F(GPUResourceLifetime, GraphicsPipelineIsEmptyAfterQuit)
{
    GPUGraphicsPipeline v(device_, info_);
    vertexShader_.reset();
    fragmentShader_.reset();
    ASSERT_TRUE(v) << SDL_GetError();
    SDL_Quit();
    EXPECT_FALSE(v);
    EXPECT_EQ(v.get(), nullptr);
    EXPECT_FALSE(v.getDevice());
    SDL_SetError("unchanged");
    v.reset();
    device_.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(GPUResourceLifetime, GraphicsPipelineGetDeviceSharesTheDevice)
{
    GPUGraphicsPipeline v(device_, info_);
    vertexShader_.reset();
    fragmentShader_.reset();
    ASSERT_TRUE(v) << SDL_GetError();
    GPUDevice d = v.getDevice();
    EXPECT_EQ(d.get(), device_.get());
    EXPECT_TRUE(d.owns());
    GPUGraphicsPipeline empty;
    EXPECT_FALSE(empty.getDevice());
}
