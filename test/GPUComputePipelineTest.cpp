// Tests for GPUComputePipeline, the owning SDL_GPUComputePipeline wrapper. These run headless: they create a GPU
// device without a window. A machine without a usable GPU driver (such as a CI runner with no GPU) can't create a
// device, so the tests that need one are skipped there.
//
// A pipeline needs a compute shader in a format the device accepts. These tests use the shared fill shader in
// GPUTestShaders.h, as DXBC and MSL. A device that accepts neither, such as a Vulkan device (SPIR-V only), skips the
// tests that create pipelines.
//
// SDL can't tell whether a pipeline has been released, so the ownership tests check only which pointers each
// GPUComputePipeline holds. The dispatch test checks that a pipeline works.

#include <Sdlx/GPUBuffer.h>
#include <Sdlx/GPUCommandBuffer.h>
#include <Sdlx/GPUComputePipeline.h>
#include <Sdlx/GPUDevice.h>
#include <Sdlx/GPUFence.h>
#include <Sdlx/GPUTransferBuffer.h>

#include <gtest/gtest.h>

#include "GPUTestShaders.h"

#include <cstring>
#include <type_traits>
#include <utility>

using Sdlx::GPUBuffer;
using Sdlx::GPUComputePipeline;
using Sdlx::GPUDevice;
using Sdlx::GPUTransferBuffer;
using GPUTestShaders::FILL_THREAD_COUNT;
using GPUTestShaders::fillPipelineInfo;

static_assert(!std::is_copy_constructible_v<GPUComputePipeline>, "GPUComputePipeline must not be copyable");
static_assert(!std::is_copy_assignable_v<GPUComputePipeline>, "GPUComputePipeline must not be copyable");
static_assert(std::is_nothrow_move_constructible_v<GPUComputePipeline>, "GPUComputePipeline must be nothrow movable");
static_assert(std::is_nothrow_move_assignable_v<GPUComputePipeline>, "GPUComputePipeline must be nothrow movable");
static_assert(std::is_nothrow_swappable_v<GPUComputePipeline>, "GPUComputePipeline must be nothrow swappable");
static_assert(!std::is_convertible_v<GPUComputePipeline, bool>, "operator bool must be explicit");
static_assert(std::is_constructible_v<GPUComputePipeline, GPUDevice const &, SDL_GPUComputePipelineCreateInfo const &>,
              "GPUComputePipeline must be created from a GPUDevice");
static_assert(!std::is_constructible_v<GPUComputePipeline, SDL_GPUDevice *, SDL_GPUComputePipelineCreateInfo const &>,
              "GPUComputePipeline must not be created from a raw device");
static_assert(std::is_constructible_v<GPUComputePipeline, GPUDevice const &, SDL_GPUComputePipeline *>,
              "GPUComputePipeline must adopt a pipeline with a GPUDevice");
static_assert(!std::is_constructible_v<GPUComputePipeline, SDL_GPUDevice *, SDL_GPUComputePipeline *>,
              "GPUComputePipeline must not adopt a pipeline with a raw device");

namespace
{

constexpr SDL_GPUShaderFormat ALL_FORMATS = SDL_GPU_SHADERFORMAT_PRIVATE | SDL_GPU_SHADERFORMAT_SPIRV |
                                            SDL_GPU_SHADERFORMAT_DXBC | SDL_GPU_SHADERFORMAT_DXIL |
                                            SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_METALLIB;

} // namespace

// These need no device.

TEST(GPUComputePipelineTest, DefaultOwnsNothing)
{
    GPUComputePipeline p;
    EXPECT_EQ(p.get(), nullptr);
    EXPECT_FALSE(p.getDevice());
    EXPECT_FALSE(p);
    EXPECT_EQ(p.getInfo().threadcount_x, 0u);
    EXPECT_EQ(p.release(), nullptr);
}

TEST(GPUComputePipelineTest, CreatingWithoutADeviceFails)
{
    GPUDevice none;
    GPUComputePipeline p(none, fillPipelineInfo(SDL_GPU_SHADERFORMAT_DXBC));
    EXPECT_FALSE(p);
    EXPECT_FALSE(p.getDevice());
    EXPECT_EQ(p.getInfo().threadcount_x, 0u);
}

TEST(GPUComputePipelineTest, TakingNothingOwnsNothing)
{
    GPUDevice none;
    GPUComputePipeline p(none, nullptr, fillPipelineInfo(SDL_GPU_SHADERFORMAT_DXBC));
    EXPECT_FALSE(p);
    EXPECT_FALSE(p.getDevice());
    EXPECT_EQ(p.getInfo().threadcount_x, 0u);
}

TEST(GPUComputePipelineTest, DestroyingNothingKeepsTheError)
{
    SDL_SetError("unchanged");
    {
        GPUComputePipeline p;
        p.reset();
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

namespace
{

// Creates a device for each test, or skips the test if no driver works on this machine or the device accepts none of
// the test shader's formats
class GPUComputePipelineWithDeviceTest : public ::testing::Test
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
        info_ = fillPipelineInfo(device_.getShaderFormats());
        if (info_.code == nullptr)
        {
            GTEST_SKIP() << "The device (" << device_.getDriver() << ") accepts none of the test shader's formats";
        }
    }

    // The device is destroyed before the video subsystem quits
    void TearDown() override
    {
        device_.reset();
        if (videoInitialized_)
        {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

    // Returns a new pipeline
    SDL_GPUComputePipeline *newPipeline() const { return SDL_CreateGPUComputePipeline(device_.get(), &info_); }

    GPUDevice device_;
    SDL_GPUComputePipelineCreateInfo info_{}; // The test pipeline, in a format the device accepts

  private:
    bool videoInitialized_ = false;
};

} // namespace

TEST_F(GPUComputePipelineWithDeviceTest, CreatesAPipeline)
{
    SDL_GPUComputePipelineCreateInfo info = info_;
    info.props = SDL_CreateProperties();
    GPUComputePipeline p(device_, info);
    SDL_DestroyProperties(info.props);
    ASSERT_TRUE(p) << SDL_GetError();
    EXPECT_EQ(p.getDevice().get(), device_.get());
    EXPECT_EQ(p.getInfo().format, info_.format);
    EXPECT_EQ(p.getInfo().code_size, info_.code_size);
    EXPECT_EQ(p.getInfo().num_readwrite_storage_buffers, 1u);
    EXPECT_EQ(p.getInfo().threadcount_x, FILL_THREAD_COUNT);
    // The pointers may no longer be valid, so they aren't kept
    EXPECT_EQ(p.getInfo().code, nullptr);
    EXPECT_EQ(p.getInfo().entrypoint, nullptr);
    EXPECT_EQ(p.getInfo().props, 0u);
}

TEST_F(GPUComputePipelineWithDeviceTest, DeviceCreatesAPipeline)
{
    GPUComputePipeline p = device_.createComputePipeline(info_);
    ASSERT_TRUE(p) << SDL_GetError();
    EXPECT_EQ(p.getDevice().get(), device_.get());
    EXPECT_EQ(p.getInfo().threadcount_x, FILL_THREAD_COUNT);
}

TEST_F(GPUComputePipelineWithDeviceTest, CodeCanBeFreedAfterCreation)
{
    Uint8 *code = static_cast<Uint8 *>(SDL_malloc(info_.code_size));
    ASSERT_NE(code, nullptr);
    std::memcpy(code, info_.code, info_.code_size);
    SDL_GPUComputePipelineCreateInfo info = info_;
    info.code = code;
    GPUComputePipeline p = device_.createComputePipeline(info);
    std::memset(code, 0, info_.code_size);
    SDL_free(code);
    ASSERT_TRUE(p) << SDL_GetError();
}

TEST_F(GPUComputePipelineWithDeviceTest, Dispatches)
{
    GPUComputePipeline pipeline = device_.createComputePipeline(info_);
    ASSERT_TRUE(pipeline) << SDL_GetError();

    Uint32 const byteCount = FILL_THREAD_COUNT * sizeof(Uint32);
    GPUBuffer output =
        device_.createBuffer(SDL_GPUBufferCreateInfo{SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE, byteCount, 0});
    GPUTransferBuffer download = device_.createTransferBuffer(
        SDL_GPUTransferBufferCreateInfo{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, byteCount, 0});
    ASSERT_TRUE(output) << SDL_GetError();
    ASSERT_TRUE(download) << SDL_GetError();

    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();

    SDL_GPUStorageBufferReadWriteBinding binding{};
    binding.buffer = output.get();
    SDL_GPUComputePass *computePass = SDL_BeginGPUComputePass(commands.get(), nullptr, 0, &binding, 1);
    ASSERT_NE(computePass, nullptr) << SDL_GetError();
    SDL_BindGPUComputePipeline(computePass, pipeline.get());
    SDL_DispatchGPUCompute(computePass, 1, 1, 1);
    SDL_EndGPUComputePass(computePass);

    SDL_GPUCopyPass *copyPass = SDL_BeginGPUCopyPass(commands.get());
    SDL_GPUBufferRegion region{output.get(), 0, byteCount};
    SDL_GPUTransferBufferLocation destination{download.get(), 0};
    SDL_DownloadFromGPUBuffer(copyPass, &region, &destination);
    SDL_EndGPUCopyPass(copyPass);

    Sdlx::GPUFence fence = commands.submitAndAcquireFence();
    ASSERT_TRUE(fence) << SDL_GetError();
    EXPECT_TRUE(fence.wait());

    auto map = download.map(false);
    ASSERT_TRUE(map) << SDL_GetError();
    Uint32 values[FILL_THREAD_COUNT];
    std::memcpy(values, map.data(), byteCount);
    for (Uint32 i = 0; i < FILL_THREAD_COUNT; ++i)
    {
        EXPECT_EQ(values[i], i * 3 + 1) << "element " << i;
    }
}

TEST_F(GPUComputePipelineWithDeviceTest, TakesOwnership)
{
    SDL_GPUComputePipeline *raw = newPipeline();
    ASSERT_NE(raw, nullptr) << SDL_GetError();
    GPUComputePipeline p(device_, raw, info_);
    EXPECT_EQ(p.get(), raw);
    EXPECT_EQ(p.getDevice().get(), device_.get());
    EXPECT_EQ(p.getInfo().threadcount_x, FILL_THREAD_COUNT);
    EXPECT_EQ(p.getInfo().code, nullptr);

    SDL_GPUComputePipeline *unknown = newPipeline();
    ASSERT_NE(unknown, nullptr);
    GPUComputePipeline withoutInfo(device_, unknown);
    EXPECT_EQ(withoutInfo.getInfo().threadcount_x, 0u);
}

TEST_F(GPUComputePipelineWithDeviceTest, MoveConstructionTransfersOwnership)
{
    GPUComputePipeline a = device_.createComputePipeline(info_);
    ASSERT_TRUE(a);
    SDL_GPUComputePipeline *raw = a.get();
    GPUComputePipeline b(std::move(a));
    EXPECT_EQ(a.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_FALSE(a.getDevice());
    EXPECT_EQ(a.getInfo().threadcount_x, 0u);
    EXPECT_EQ(b.get(), raw);
    EXPECT_EQ(b.getDevice().get(), device_.get());
    EXPECT_EQ(b.getInfo().threadcount_x, FILL_THREAD_COUNT);
}

TEST_F(GPUComputePipelineWithDeviceTest, MoveAssignmentTransfersOwnership)
{
    GPUComputePipeline a = device_.createComputePipeline(info_);
    GPUComputePipeline b = device_.createComputePipeline(info_);
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    SDL_GPUComputePipeline *raw = b.get();
    a = std::move(b);
    EXPECT_EQ(a.get(), raw);
    EXPECT_EQ(b.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_FALSE(b.getDevice());
}

TEST_F(GPUComputePipelineWithDeviceTest, SelfMoveAssignmentKeepsThePipeline)
{
    GPUComputePipeline p = device_.createComputePipeline(info_);
    ASSERT_TRUE(p);
    SDL_GPUComputePipeline *raw = p.get();
    GPUComputePipeline &alias = p;
    p = std::move(alias);
    EXPECT_EQ(p.get(), raw);
    EXPECT_EQ(p.getDevice().get(), device_.get());
    EXPECT_EQ(p.getInfo().threadcount_x, FILL_THREAD_COUNT);
}

TEST_F(GPUComputePipelineWithDeviceTest, ReleaseGivesUpOwnership)
{
    GPUComputePipeline p = device_.createComputePipeline(info_);
    ASSERT_TRUE(p);
    GPUDevice device = p.getDevice();
    SDL_GPUComputePipeline *raw = p.release();
    ASSERT_NE(raw, nullptr);
    EXPECT_FALSE(p);
    EXPECT_FALSE(p.getDevice());
    EXPECT_EQ(p.getInfo().threadcount_x, 0u);
    SDL_ReleaseGPUComputePipeline(device.get(), raw);
}

TEST_F(GPUComputePipelineWithDeviceTest, Reset)
{
    GPUComputePipeline p = device_.createComputePipeline(info_);
    ASSERT_TRUE(p);
    SDL_GPUComputePipeline *raw = newPipeline();
    ASSERT_NE(raw, nullptr);
    p.reset(device_, raw, info_);
    EXPECT_EQ(p.get(), raw);
    p.reset();
    EXPECT_FALSE(p);
    EXPECT_FALSE(p.getDevice());
    EXPECT_EQ(p.getInfo().threadcount_x, 0u);
}

TEST_F(GPUComputePipelineWithDeviceTest, ResetToTheSamePipelineKeepsIt)
{
    GPUComputePipeline p = device_.createComputePipeline(info_);
    ASSERT_TRUE(p);
    SDL_GPUComputePipeline *raw = p.get();
    p.reset(device_, raw, info_);
    EXPECT_EQ(p.get(), raw);
    EXPECT_EQ(p.getDevice().get(), device_.get());
}

TEST_F(GPUComputePipelineWithDeviceTest, SwapExchangesPipelines)
{
    GPUComputePipeline a = device_.createComputePipeline(info_);
    GPUComputePipeline b;
    ASSERT_TRUE(a);
    SDL_GPUComputePipeline *raw = a.get();
    a.swap(b);
    EXPECT_EQ(a.get(), nullptr);
    EXPECT_EQ(b.get(), raw);
    EXPECT_EQ(b.getInfo().threadcount_x, FILL_THREAD_COUNT);
    using std::swap;
    swap(a, b);
    EXPECT_EQ(a.get(), raw);
    EXPECT_EQ(b.get(), nullptr);
}

namespace
{

// Each test ends with SDL fully quit
class GPUResourceLifetime : public ::testing::Test
{
  protected:
    // The device takes the video subsystem itself, so there is no SDL_InitSubSystem here
    void SetUp() override
    {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        device_ = GPUDevice(ALL_FORMATS, false);
        if (!device_)
        {
            GTEST_SKIP() << "The GPU device could not be created: " << SDL_GetError();
        }
        info_ = fillPipelineInfo(device_.getShaderFormats());
        if (info_.code == nullptr)
        {
            GTEST_SKIP() << "The device (" << device_.getDriver() << ") accepts none of the test shader's formats";
        }
    }

    // Each test ends with SDL fully quit, so the executable also passes as one process
    void TearDown() override
    {
        device_.reset();
        SDL_Quit();
    }

    GPUDevice device_;
    SDL_GPUComputePipelineCreateInfo info_{}; // The test pipeline, in a format the device accepts
};

} // namespace

TEST_F(GPUResourceLifetime, ComputePipelineKeepsItsDeviceAlive)
{
    GPUComputePipeline v(device_, info_);
    ASSERT_TRUE(v) << SDL_GetError();
    GPUDevice observer = GPUDevice::borrow(device_.get());
    device_.reset();
    EXPECT_TRUE(observer);
    EXPECT_TRUE(v);
    EXPECT_EQ(v.getDevice().get(), observer.get());
    v.reset();
    EXPECT_FALSE(observer);
}

TEST_F(GPUResourceLifetime, ComputePipelineIsEmptyAfterQuit)
{
    GPUComputePipeline v(device_, info_);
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

TEST_F(GPUResourceLifetime, ComputePipelineGetDeviceSharesTheDevice)
{
    GPUComputePipeline v(device_, info_);
    ASSERT_TRUE(v) << SDL_GetError();
    GPUDevice d = v.getDevice();
    EXPECT_EQ(d.get(), device_.get());
    EXPECT_TRUE(d.owns());
    GPUComputePipeline empty;
    EXPECT_FALSE(empty.getDevice());
}
