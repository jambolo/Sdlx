// Tests for GPUFence, the owning SDL_GPUFence wrapper, and the GPUCommandBuffer functions that make one. These run
// headless: they create a GPU device without a window, and get fences by submitting command buffers. They need no
// shaders, so they run on any GPU driver. A machine without a usable GPU driver (such as a CI runner with no GPU) can't
// create a device, so the tests that need one are skipped there.
//
// SDL can't tell whether a fence has been released, so the ownership tests check only which pointers each GPUFence
// holds.

#include <Sdlx/GPUCommandBuffer.h>
#include <Sdlx/GPUDevice.h>
#include <Sdlx/GPUFence.h>

#include <gtest/gtest.h>

#include <type_traits>
#include <utility>

using Sdlx::GPUCommandBuffer;
using Sdlx::GPUDevice;
using Sdlx::GPUFence;

static_assert(!std::is_copy_constructible_v<GPUFence>, "GPUFence must not be copyable");
static_assert(!std::is_copy_assignable_v<GPUFence>, "GPUFence must not be copyable");
static_assert(std::is_nothrow_move_constructible_v<GPUFence>, "GPUFence must be nothrow movable");
static_assert(std::is_nothrow_move_assignable_v<GPUFence>, "GPUFence must be nothrow movable");
static_assert(std::is_nothrow_swappable_v<GPUFence>, "GPUFence must be nothrow swappable");
static_assert(!std::is_convertible_v<GPUFence, bool>, "operator bool must be explicit");
static_assert(std::is_constructible_v<GPUFence, GPUDevice const &, SDL_GPUFence *>, "Adopting takes a GPUDevice");
static_assert(!std::is_constructible_v<GPUFence, SDL_GPUDevice *, SDL_GPUFence *>, "A raw device is not accepted");

namespace
{

constexpr SDL_GPUShaderFormat ALL_FORMATS = SDL_GPU_SHADERFORMAT_PRIVATE | SDL_GPU_SHADERFORMAT_SPIRV |
                                            SDL_GPU_SHADERFORMAT_DXBC | SDL_GPU_SHADERFORMAT_DXIL |
                                            SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_METALLIB;

} // namespace

// These need no device.

TEST(GPUFenceTest, DefaultOwnsNothing)
{
    GPUFence f;
    EXPECT_EQ(f.get(), nullptr);
    EXPECT_FALSE(f.getDevice());
    EXPECT_FALSE(f);
    EXPECT_EQ(f.release(), nullptr);
    EXPECT_FALSE(f.query());
    EXPECT_FALSE(f.wait());
}

TEST(GPUFenceTest, TakingNothingOwnsNothing)
{
    GPUDevice none;
    GPUFence f(none, nullptr);
    EXPECT_FALSE(f);
    EXPECT_FALSE(f.getDevice());
}

TEST(GPUFenceTest, DestroyingNothingKeepsTheError)
{
    SDL_SetError("unchanged");
    {
        GPUFence f;
        f.reset();
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST(GPUFenceTest, SubmittingNothingGivesNoFence)
{
    GPUCommandBuffer commands;
    GPUFence f = commands.submitAndAcquireFence();
    EXPECT_FALSE(f);
}

namespace
{

// Creates a device for each test, or skips the test if no driver works on this machine
class GPUFenceWithDeviceTest : public ::testing::Test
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

    // Submits an empty command buffer and returns its fence
    GPUFence newFence()
    {
        GPUCommandBuffer commands = device_.acquireCommandBuffer();
        EXPECT_TRUE(commands) << SDL_GetError();
        return commands.submitAndAcquireFence();
    }

    // Submits an empty command buffer and returns its raw fence, which the caller must release
    SDL_GPUFence *newRawFence()
    {
        SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(device_.get());
        return commands != nullptr ? SDL_SubmitGPUCommandBufferAndAcquireFence(commands) : nullptr;
    }

    GPUDevice device_;

  private:
    bool videoInitialized_ = false;
};

} // namespace

TEST_F(GPUFenceWithDeviceTest, CommandBufferKnowsItsDevice)
{
    GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    EXPECT_EQ(commands.getDevice().get(), device_.get());
    GPUFence f = commands.submitAndAcquireFence();
    EXPECT_FALSE(commands);
    EXPECT_FALSE(commands.getDevice());
    ASSERT_TRUE(f) << SDL_GetError();
    EXPECT_EQ(f.getDevice().get(), device_.get());
}

TEST_F(GPUFenceWithDeviceTest, WaitsAndQueries)
{
    GPUFence f = newFence();
    ASSERT_TRUE(f) << SDL_GetError();
    EXPECT_TRUE(f.wait()) << SDL_GetError();
    EXPECT_TRUE(f.query());
    EXPECT_TRUE(f.wait()); // already signaled
}

TEST_F(GPUFenceWithDeviceTest, TakesOwnership)
{
    SDL_GPUFence *raw = newRawFence();
    ASSERT_NE(raw, nullptr) << SDL_GetError();
    GPUFence f(device_, raw);
    EXPECT_EQ(f.get(), raw);
    EXPECT_EQ(f.getDevice().get(), device_.get());
    EXPECT_TRUE(f.wait());
}

TEST_F(GPUFenceWithDeviceTest, MoveConstructionTransfersOwnership)
{
    GPUFence a = newFence();
    ASSERT_TRUE(a);
    SDL_GPUFence *raw = a.get();
    GPUFence b(std::move(a));
    EXPECT_EQ(a.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_FALSE(a.getDevice());
    EXPECT_EQ(b.get(), raw);
    EXPECT_EQ(b.getDevice().get(), device_.get());
    EXPECT_TRUE(b.wait());
}

TEST_F(GPUFenceWithDeviceTest, MoveAssignmentTransfersOwnership)
{
    GPUFence a = newFence();
    GPUFence b = newFence();
    ASSERT_TRUE(a && b);
    SDL_GPUFence *raw = b.get();
    a = std::move(b);
    EXPECT_EQ(a.get(), raw);
    EXPECT_EQ(b.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_FALSE(b.getDevice());
    EXPECT_TRUE(a.wait());
}

TEST_F(GPUFenceWithDeviceTest, SelfMoveAssignmentKeepsTheFence)
{
    GPUFence f = newFence();
    ASSERT_TRUE(f);
    SDL_GPUFence *raw = f.get();
    GPUFence &alias = f;
    f = std::move(alias);
    EXPECT_EQ(f.get(), raw);
    EXPECT_EQ(f.getDevice().get(), device_.get());
}

TEST_F(GPUFenceWithDeviceTest, ReleaseGivesUpOwnership)
{
    GPUFence f = newFence();
    ASSERT_TRUE(f);
    GPUDevice device = f.getDevice();
    SDL_GPUFence *raw = f.release();
    ASSERT_NE(raw, nullptr);
    EXPECT_FALSE(f);
    EXPECT_FALSE(f.getDevice());
    SDL_ReleaseGPUFence(device.get(), raw);
}

TEST_F(GPUFenceWithDeviceTest, Reset)
{
    GPUFence f = newFence();
    ASSERT_TRUE(f);
    SDL_GPUFence *raw = newRawFence();
    ASSERT_NE(raw, nullptr) << SDL_GetError();
    f.reset(device_, raw);
    EXPECT_EQ(f.get(), raw);
    f.reset(device_, raw); // the same fence: nothing happens
    EXPECT_EQ(f.get(), raw);
    f.reset();
    EXPECT_FALSE(f);
    EXPECT_FALSE(f.getDevice());
}

TEST_F(GPUFenceWithDeviceTest, SwapExchangesFences)
{
    GPUFence a = newFence();
    GPUFence b;
    ASSERT_TRUE(a);
    SDL_GPUFence *raw = a.get();
    a.swap(b);
    EXPECT_EQ(a.get(), nullptr);
    EXPECT_EQ(b.get(), raw);
    EXPECT_EQ(b.getDevice().get(), device_.get());
    using std::swap;
    swap(a, b);
    EXPECT_EQ(a.get(), raw);
    EXPECT_EQ(b.get(), nullptr);
}

namespace
{

// Lifetime tests. The device takes the video subsystem itself, and each test ends with SDL fully quit (so the
// executable also passes as one process).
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
    }

    // Each test ends with SDL fully quit, so the executable also passes as one process
    void TearDown() override
    {
        fence_.reset();
        device_.reset();
        SDL_Quit();
    }

    // Submits an empty command buffer and keeps its fence
    void makeFence()
    {
        {
            GPUCommandBuffer commands = device_.acquireCommandBuffer();
            ASSERT_TRUE(commands) << SDL_GetError();
            fence_ = commands.submitAndAcquireFence();
        }
        ASSERT_TRUE(fence_) << SDL_GetError();
    }

    GPUFence fence_;
    GPUDevice device_;
};

} // namespace

TEST_F(GPUResourceLifetime, FenceKeepsItsDeviceAlive)
{
    makeFence();
    GPUDevice observer = GPUDevice::borrow(device_.get());
    device_.reset();
    EXPECT_TRUE(observer);
    EXPECT_TRUE(fence_);
    EXPECT_EQ(fence_.getDevice().get(), observer.get());
    EXPECT_TRUE(fence_.wait());
    fence_.reset();
    EXPECT_FALSE(observer);
}

TEST_F(GPUResourceLifetime, FenceIsEmptyAfterQuit)
{
    makeFence();
    EXPECT_TRUE(fence_.wait());
    SDL_Quit();
    EXPECT_FALSE(fence_);
    EXPECT_EQ(fence_.get(), nullptr);
    EXPECT_FALSE(fence_.getDevice());
    SDL_SetError("unchanged");
    fence_.reset();
    device_.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(GPUResourceLifetime, FenceGetDeviceSharesTheDevice)
{
    makeFence();
    GPUDevice d = fence_.getDevice();
    EXPECT_EQ(d.get(), device_.get());
    EXPECT_TRUE(d.owns());
    GPUFence empty;
    EXPECT_FALSE(empty.getDevice());
}
