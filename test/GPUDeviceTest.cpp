// Tests for GPUDevice, the owning SDL_GPUDevice wrapper. These run headless: they create a device without a window.
// A machine without a usable GPU driver (such as a CI runner with no GPU) can't create a device, so the tests that
// need one are skipped there.

#include <Sdlx/GPUDevice.h>

#include <gtest/gtest.h>

#include <cstring>
#include <type_traits>
#include <utility>

using Sdlx::GPUDevice;
using Sdlx::Window;

static_assert(!std::is_copy_constructible_v<GPUDevice>, "GPUDevice must not be copyable");
static_assert(!std::is_copy_assignable_v<GPUDevice>, "GPUDevice must not be copyable");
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

TEST(GPUDeviceTest, CreatingWithoutVideoFails)
{
    ASSERT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    EXPECT_FALSE(GPUDevice::supportsShaderFormats(ALL_FORMATS));
    GPUDevice d(ALL_FORMATS, false);
    EXPECT_FALSE(d);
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
    // The device's fence functions work on the raw fence
    SDL_GPUFence *fence = commands.submitAndAcquireFence().release();
    ASSERT_NE(fence, nullptr) << SDL_GetError();
    EXPECT_TRUE(device_.waitForFences(true, &fence, 1));
    EXPECT_TRUE(device_.queryFence(fence));
    device_.releaseFence(fence);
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
