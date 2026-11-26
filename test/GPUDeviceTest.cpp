// Tests for GPUDevice, the owning SDL_GPUDevice wrapper. These run headless: they create a device without a window.
// A machine without a usable GPU driver (such as a CI runner with no GPU) can't create a device, so the tests that
// need one are skipped there.

#include <Sdlx/GPUCommandBuffer.h>
#include <Sdlx/GPUDevice.h>
#include <Sdlx/GPUFence.h>
#include <Sdlx/Lifetime.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Window.h>

#include <gtest/gtest.h>

#include <cstring>
#include <type_traits>
#include <utility>

using Sdlx::GPUDevice;
using Sdlx::Renderer;
using Sdlx::Window;

static_assert(std::is_nothrow_copy_constructible_v<GPUDevice>, "GPUDevice must be nothrow copyable");
static_assert(std::is_nothrow_copy_assignable_v<GPUDevice>, "GPUDevice must be nothrow copy assignable");
static_assert(!std::is_convertible_v<GPUDevice, SDL_GPUDevice *>, "GPUDevice must not convert implicitly");
static_assert(std::is_nothrow_move_constructible_v<GPUDevice>, "GPUDevice must be nothrow movable");
static_assert(std::is_nothrow_move_assignable_v<GPUDevice>, "GPUDevice must be nothrow movable");
static_assert(std::is_nothrow_swappable_v<GPUDevice>, "GPUDevice must be nothrow swappable");
static_assert(!std::is_convertible_v<SDL_GPUDevice *, GPUDevice>, "Taking ownership must be explicit");
static_assert(!std::is_constructible_v<GPUDevice, SDL_PropertiesID>, "Raw property IDs must not create a device");
static_assert(!std::is_convertible_v<Sdlx::Properties const &, GPUDevice>, "Creating a device must be explicit");
static_assert(!std::is_convertible_v<GPUDevice, bool>, "operator bool must be explicit");

namespace
{

// Every shader format, so that any available driver is acceptable
constexpr SDL_GPUShaderFormat ALL_FORMATS = SDL_GPU_SHADERFORMAT_PRIVATE | SDL_GPU_SHADERFORMAT_SPIRV |
                                            SDL_GPU_SHADERFORMAT_DXBC | SDL_GPU_SHADERFORMAT_DXIL |
                                            SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_METALLIB;

} // namespace

// These need no device.

TEST(GPUDeviceTest, DefaultOwnsNothing)
{
    GPUDevice d;
    EXPECT_EQ(d.get(), nullptr);
    EXPECT_FALSE(d);
    EXPECT_EQ(d.release(), nullptr);
}

TEST(GPUDeviceTest, AccessorsFailWithoutADevice)
{
    GPUDevice d;
    EXPECT_EQ(d.getDriver(), nullptr);
    EXPECT_EQ(d.getShaderFormats(), SDL_GPU_SHADERFORMAT_INVALID);
    EXPECT_FALSE(d.getProperties());
    EXPECT_FALSE(d.textureSupportsFormat(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_TEXTURETYPE_2D,
                                         SDL_GPU_TEXTUREUSAGE_SAMPLER));
    EXPECT_FALSE(d.acquireCommandBuffer());
    EXPECT_FALSE(d.waitForIdle());
    EXPECT_FALSE(d.setAllowedFramesInFlight(2));
    EXPECT_FALSE(d.claimWindow(Window()));
    EXPECT_EQ(d.getSwapchainTextureFormat(Window()), SDL_GPU_TEXTUREFORMAT_INVALID);
}

TEST(GPUDeviceTest, DestroyingNothingKeepsTheError)
{
    SDL_SetError("unchanged");
    {
        GPUDevice d;
        d.reset();
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST(GPUDeviceTest, Drivers)
{
    int const count = GPUDevice::getNumDrivers();
    EXPECT_GE(count, 0);
    for (int i = 0; i < count; ++i)
    {
        EXPECT_NE(GPUDevice::getDriverName(i), nullptr);
    }
    EXPECT_EQ(GPUDevice::getDriverName(count), nullptr);
}

TEST(GPUDeviceTest, CreatingInitializesVideo)
{
    ASSERT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    EXPECT_FALSE(GPUDevice::supportsShaderFormats(ALL_FORMATS));
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    {
        GPUDevice d(ALL_FORMATS, false);
        if (d)
        {
            EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
        }
    }
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    SDL_Quit();
}

namespace
{

// Creates a device for each test, or skips the test if no driver works on this machine
class GPUDeviceWithDeviceTest : public ::testing::Test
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
        if (!GPUDevice::supportsShaderFormats(ALL_FORMATS))
        {
            GTEST_SKIP() << "No GPU driver is available: " << SDL_GetError();
        }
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

    GPUDevice device_;

  private:
    bool videoInitialized_ = false;
};

} // namespace

TEST_F(GPUDeviceWithDeviceTest, DescribesTheDevice)
{
    char const *driver = device_.getDriver();
    ASSERT_NE(driver, nullptr);
    bool known = false;
    for (int i = 0; i < GPUDevice::getNumDrivers(); ++i)
    {
        known = known || std::strcmp(driver, GPUDevice::getDriverName(i)) == 0;
    }
    EXPECT_TRUE(known) << driver;
    EXPECT_TRUE(GPUDevice::supportsShaderFormats(ALL_FORMATS, driver));
    EXPECT_NE(device_.getShaderFormats() & ALL_FORMATS, 0u);
    EXPECT_TRUE(device_.getProperties());
    EXPECT_FALSE(device_.getProperties().owns());
    EXPECT_EQ(device_.getProperties().get(), SDL_GetGPUDeviceProperties(device_.get()));
}

TEST_F(GPUDeviceWithDeviceTest, PropertiesOutliveABorrowedHandle)
{
    {
        Sdlx::Properties a = device_.getProperties();
        EXPECT_TRUE(a.setNumber("sdlx.test", 42));
    }
    Sdlx::Properties b = device_.getProperties();
    EXPECT_EQ(b.getNumber("sdlx.test"), 42);
    EXPECT_FALSE(b.owns());
}

TEST_F(GPUDeviceWithDeviceTest, CreatesADeviceWithProperties)
{
    Sdlx::Properties props = Sdlx::Properties::create();
    ASSERT_TRUE(props);
    props.setBoolean(SDL_PROP_GPU_DEVICE_CREATE_SHADERS_PRIVATE_BOOLEAN, true);
    props.setBoolean(SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN, true);
    props.setBoolean(SDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXBC_BOOLEAN, true);
    props.setBoolean(SDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXIL_BOOLEAN, true);
    props.setBoolean(SDL_PROP_GPU_DEVICE_CREATE_SHADERS_MSL_BOOLEAN, true);
    props.setBoolean(SDL_PROP_GPU_DEVICE_CREATE_SHADERS_METALLIB_BOOLEAN, true);
    props.setBoolean(SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, false);
    EXPECT_EQ(GPUDevice::supportsProperties(props), SDL_GPUSupportsProperties(props.get()));
    EXPECT_TRUE(GPUDevice::supportsProperties(props));
    GPUDevice fromProps(props);
    EXPECT_TRUE(fromProps);
}

TEST_F(GPUDeviceWithDeviceTest, TextureSupport)
{
    EXPECT_TRUE(device_.textureSupportsFormat(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_TEXTURETYPE_2D,
                                              SDL_GPU_TEXTUREUSAGE_SAMPLER));
    EXPECT_TRUE(device_.textureSupportsSampleCount(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_SAMPLECOUNT_1));
}

TEST_F(GPUDeviceWithDeviceTest, AllowedFramesInFlight)
{
    EXPECT_TRUE(device_.setAllowedFramesInFlight(1));
    EXPECT_TRUE(device_.setAllowedFramesInFlight(3));
    // Outside a debug-mode device, SDL clamps a value outside 1 to 3
    EXPECT_TRUE(device_.setAllowedFramesInFlight(4));
}

TEST_F(GPUDeviceWithDeviceTest, CommandBufferAndFence)
{
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    // The device's fence functions take the GPUFence the command buffer returns
    Sdlx::GPUFence fence = commands.submitAndAcquireFence();
    ASSERT_TRUE(fence) << SDL_GetError();
    EXPECT_TRUE(device_.waitForFences(true, &fence, 1));
    EXPECT_TRUE(device_.queryFence(fence));
    device_.releaseFence(fence);
    EXPECT_FALSE(fence);
    EXPECT_TRUE(device_.waitForIdle());
}

TEST_F(GPUDeviceWithDeviceTest, CancelledCommandBuffer)
{
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    EXPECT_TRUE(commands.cancel());
}

TEST_F(GPUDeviceWithDeviceTest, ClaimingNoWindowFails)
{
    EXPECT_FALSE(device_.claimWindow(Window()));
}

TEST_F(GPUDeviceWithDeviceTest, MoveConstructionTransfersOwnership)
{
    SDL_GPUDevice *raw = device_.get();
    GPUDevice moved(std::move(device_));
    EXPECT_EQ(device_.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_EQ(moved.get(), raw);
    EXPECT_NE(moved.getDriver(), nullptr);
}

TEST_F(GPUDeviceWithDeviceTest, MoveAssignmentTransfersOwnership)
{
    SDL_GPUDevice *raw = device_.get();
    GPUDevice other;
    other = std::move(device_);
    EXPECT_EQ(device_.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_EQ(other.get(), raw);
}

TEST_F(GPUDeviceWithDeviceTest, SelfMoveAssignmentKeepsTheDevice)
{
    SDL_GPUDevice *raw = device_.get();
    GPUDevice &alias = device_;
    device_ = std::move(alias);
    EXPECT_EQ(device_.get(), raw);
    EXPECT_NE(device_.getDriver(), nullptr);
}

TEST_F(GPUDeviceWithDeviceTest, ReleaseGivesUpOwnership)
{
    SDL_GPUDevice *raw = device_.release();
    ASSERT_NE(raw, nullptr);
    EXPECT_FALSE(device_);
    EXPECT_NE(SDL_GetGPUDeviceDriver(raw), nullptr);
    SDL_DestroyGPUDevice(raw);
}

TEST_F(GPUDeviceWithDeviceTest, ResetToTheSameDeviceKeepsIt)
{
    SDL_GPUDevice *raw = device_.get();
    device_.reset(raw);
    EXPECT_EQ(device_.get(), raw);
    EXPECT_NE(device_.getDriver(), nullptr);
}

TEST_F(GPUDeviceWithDeviceTest, SwapExchangesDevices)
{
    SDL_GPUDevice *raw = device_.get();
    GPUDevice other;
    device_.swap(other);
    EXPECT_EQ(device_.get(), nullptr);
    EXPECT_EQ(other.get(), raw);
    using std::swap;
    swap(device_, other);
    EXPECT_EQ(device_.get(), raw);
    EXPECT_EQ(other.get(), nullptr);
}

namespace
{
// Each test ends with SDL fully quit (TearDown calls SDL_Quit).
class GPUDeviceLifetime : public ::testing::Test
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

    void TearDown() override
    {
        window_.reset();
        device_.reset();
        SDL_Quit();
    }

    // The dummy video driver can't give a GPU device a swapchain, so claiming a window fails there and the test skips.
    void claimWindowOrSkip()
    {
        window_ = Window("test", 8, 8, SDL_WINDOW_HIDDEN);
        ASSERT_TRUE(window_) << SDL_GetError();
        if (!device_.claimWindow(window_))
        {
            GTEST_SKIP() << "The video driver can't give a GPU device a swapchain: " << SDL_GetError();
        }
    }

    GPUDevice device_;
    Window window_;
};
} // namespace

TEST_F(GPUDeviceLifetime, CopiesShareTheDevice)
{
    GPUDevice c = device_;
    EXPECT_EQ(c.get(), device_.get());
    EXPECT_TRUE(c.owns());
    EXPECT_TRUE(device_.owns());
    GPUDevice observer = GPUDevice::borrow(device_.get());
    device_.reset();
    EXPECT_TRUE(observer);
    EXPECT_NE(c.getDriver(), nullptr);
    c.reset();
    EXPECT_FALSE(observer);
}

TEST_F(GPUDeviceLifetime, HoldsVideo)
{
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    GPUDevice copy = device_;
    device_.reset();
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    copy.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST_F(GPUDeviceLifetime, IsEmptyAfterQuit)
{
    GPUDevice c = device_;
    SDL_Quit();
    EXPECT_FALSE(device_);
    EXPECT_FALSE(c);
    EXPECT_EQ(device_.get(), nullptr);
    EXPECT_EQ(c.get(), nullptr);
    EXPECT_FALSE(device_.owns());
    EXPECT_FALSE(c.owns());
    SDL_SetError("unchanged");
    c.reset();
    device_.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(GPUDeviceLifetime, BorrowObservesTheDevice)
{
    GPUDevice b = GPUDevice::borrow(device_.get());
    EXPECT_EQ(b.get(), device_.get());
    EXPECT_FALSE(b.owns());
    GPUDevice bc = b;
    EXPECT_FALSE(bc.owns());
    device_.reset();
    EXPECT_FALSE(b);
    EXPECT_EQ(b.get(), nullptr);
}

TEST_F(GPUDeviceLifetime, BorrowOfNothingIsEmpty)
{
    SDL_SetError("unchanged");
    GPUDevice b = GPUDevice::borrow(nullptr);
    EXPECT_FALSE(b);
    EXPECT_FALSE(b.owns());
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(GPUDeviceLifetime, BorrowedHandlesNeverDestroy)
{
    GPUDevice b = GPUDevice::borrow(device_.get());
    {
        GPUDevice c = b;
    }
    b.reset();
    EXPECT_NE(device_.getDriver(), nullptr);
    GPUDevice again = GPUDevice::borrow(device_.get());
    EXPECT_TRUE(again);
}

TEST_F(GPUDeviceLifetime, ReleaseDisownsEveryCopy)
{
    Sdlx::detail::SubsystemHold keep(SDL_INIT_VIDEO);
    GPUDevice c = device_;
    GPUDevice observer = GPUDevice::borrow(device_.get());
    SDL_GPUDevice *raw = device_.release();
    ASSERT_NE(raw, nullptr);
    EXPECT_FALSE(device_);
    EXPECT_EQ(c.get(), raw);
    SDL_DestroyGPUDevice(raw);
    EXPECT_FALSE(observer);
    SDL_SetError("unchanged");
    c.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(GPUDeviceLifetime, ARefusedClaimKeepsNoShare)
{
    Window w("test", 8, 8, SDL_WINDOW_HIDDEN);
    ASSERT_TRUE(w) << SDL_GetError();
    Window dead = Window::borrow(w.get());
    w.reset();
    EXPECT_FALSE(device_.claimWindow(dead));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'window' is invalid");
    EXPECT_FALSE(device_.claimWindow(Window()));
    GPUDevice observer = GPUDevice::borrow(device_.get());
    device_.reset();
    EXPECT_FALSE(observer);
}

TEST_F(GPUDeviceLifetime, FenceFunctionsTakeWrappers)
{
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    Sdlx::GPUFence fence = commands.submitAndAcquireFence();
    ASSERT_TRUE(fence) << SDL_GetError();
    EXPECT_TRUE(device_.waitForFences(true, &fence, 1));
    EXPECT_TRUE(device_.queryFence(fence));
    Sdlx::GPUFence none;
    EXPECT_FALSE(device_.waitForFences(true, &none, 1));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'fences' is invalid");
    EXPECT_FALSE(device_.queryFence(none));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'fence' is invalid");
    device_.releaseFence(fence);
    EXPECT_FALSE(fence);
}

TEST_F(GPUDeviceLifetime, ClaimKeepsTheDeviceUntilTheWindowIsDestroyed)
{
    claimWindowOrSkip();
    if (IsSkipped() || HasFatalFailure())
    {
        return;
    }
    GPUDevice observer = GPUDevice::borrow(device_.get());
    device_.reset();
    EXPECT_TRUE(observer);
    window_.reset();
    EXPECT_FALSE(observer);
}

TEST_F(GPUDeviceLifetime, ReleaseWindowDropsTheShare)
{
    claimWindowOrSkip();
    if (IsSkipped() || HasFatalFailure())
    {
        return;
    }
    device_.releaseWindow(window_);
    GPUDevice observer = GPUDevice::borrow(device_.get());
    device_.reset();
    EXPECT_FALSE(observer);
}

TEST_F(GPUDeviceLifetime, ThePreDestroyStepReleasesTheClaim)
{
    claimWindowOrSkip();
    if (IsSkipped() || HasFatalFailure())
    {
        return;
    }
    GPUDevice other(ALL_FORMATS, false);
    ASSERT_TRUE(other) << SDL_GetError();
    EXPECT_FALSE(other.claimWindow(window_));
    auto state = Sdlx::detail::getObjectState(SDL_GetWindowProperties(window_.get()));
    ASSERT_NE(state, nullptr);
    state->runPreDestroySteps();
    EXPECT_TRUE(other.claimWindow(window_));
}

TEST_F(GPUDeviceLifetime, EachClaimNeedsItsOwnRelease)
{
    claimWindowOrSkip();
    if (IsSkipped() || HasFatalFailure())
    {
        return;
    }
    EXPECT_TRUE(device_.claimWindow(window_));
    device_.releaseWindow(window_);
    GPUDevice observer = GPUDevice::borrow(device_.get());
    device_.reset();
    EXPECT_TRUE(observer);
    window_.reset();
    EXPECT_FALSE(observer);
}

TEST_F(GPUDeviceLifetime, DestroyingAClaimedWindowReleasesItFirst)
{
    claimWindowOrSkip();
    if (IsSkipped() || HasFatalFailure())
    {
        return;
    }
    // An extra video hold, so that resetting the device is not the last hold: quitting video can set an SDL error.
    Sdlx::detail::SubsystemHold keep(SDL_INIT_VIDEO);
    window_.reset();
    SDL_SetError("unchanged");
    device_.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(GPUDeviceLifetime, GPURendererKeepsItsDeviceAlive)
{
    Renderer r(device_, Window());
    ASSERT_TRUE(r) << SDL_GetError();
    GPUDevice observer = GPUDevice::borrow(device_.get());
    device_.reset();
    EXPECT_TRUE(observer);
    GPUDevice kept = r.getGPUDevice();
    EXPECT_EQ(kept.get(), observer.get());
    EXPECT_TRUE(kept.owns());
    kept.reset();
    r.reset();
    EXPECT_FALSE(observer);
}

TEST_F(GPUDeviceLifetime, GPURendererReturnsItsShare)
{
    Renderer r(device_, Window());
    ASSERT_TRUE(r) << SDL_GetError();
    GPUDevice d = r.getGPUDevice();
    EXPECT_EQ(d.get(), device_.get());
    EXPECT_TRUE(d.owns());
}

TEST_F(GPUDeviceLifetime, GPURendererOwnDeviceIsBorrowed)
{
    GPUDevice none;
    Renderer r(none, Window());
    ASSERT_TRUE(r) << SDL_GetError();
    GPUDevice d = r.getGPUDevice();
    EXPECT_TRUE(d);
    EXPECT_FALSE(d.owns());
    r.reset();
    EXPECT_FALSE(d);
}
