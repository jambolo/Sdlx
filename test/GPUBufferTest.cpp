// Tests for GPUBuffer, the owning SDL_GPUBuffer wrapper. These run headless: they create a GPU device without a
// window. A machine without a usable GPU driver (such as a CI runner with no GPU) can't create a device, so the tests
// that need one are skipped there.
//
// SDL can't tell whether a GPU buffer has been released, so the ownership tests check only which pointers each
// GPUBuffer holds. The upload and download test checks that a buffer works.

#include <Sdlx/GPUBuffer.h>
#include <Sdlx/GPUCommandBuffer.h>
#include <Sdlx/GPUDevice.h>
#include <Sdlx/GPUFence.h>

#include <gtest/gtest.h>

#include <cstring>
#include <type_traits>
#include <utility>

using Sdlx::GPUBuffer;
using Sdlx::GPUDevice;

static_assert(!std::is_copy_constructible_v<GPUBuffer>, "GPUBuffer must not be copyable");
static_assert(!std::is_copy_assignable_v<GPUBuffer>, "GPUBuffer must not be copyable");
static_assert(std::is_nothrow_move_constructible_v<GPUBuffer>, "GPUBuffer must be nothrow movable");
static_assert(std::is_nothrow_move_assignable_v<GPUBuffer>, "GPUBuffer must be nothrow movable");
static_assert(std::is_nothrow_swappable_v<GPUBuffer>, "GPUBuffer must be nothrow swappable");
static_assert(!std::is_convertible_v<GPUBuffer, bool>, "operator bool must be explicit");
static_assert(std::is_constructible_v<GPUBuffer, GPUDevice const &, SDL_GPUBufferCreateInfo const &>,
              "GPUBuffer must be created from a GPUDevice");
static_assert(!std::is_constructible_v<GPUBuffer, SDL_GPUDevice *, SDL_GPUBufferCreateInfo const &>,
              "GPUBuffer must not be created from a raw device");
static_assert(std::is_constructible_v<GPUBuffer, GPUDevice const &, SDL_GPUBuffer *>,
              "GPUBuffer must adopt a buffer with a GPUDevice");
static_assert(!std::is_constructible_v<GPUBuffer, SDL_GPUDevice *, SDL_GPUBuffer *>,
              "GPUBuffer must not adopt a buffer with a raw device");

namespace
{

constexpr SDL_GPUShaderFormat ALL_FORMATS = SDL_GPU_SHADERFORMAT_PRIVATE | SDL_GPU_SHADERFORMAT_SPIRV |
                                            SDL_GPU_SHADERFORMAT_DXBC | SDL_GPU_SHADERFORMAT_DXIL |
                                            SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_METALLIB;

constexpr Uint32 SIZE = 64;

// Returns the description of a small buffer
SDL_GPUBufferCreateInfo bufferInfo(SDL_GPUBufferUsageFlags usage = SDL_GPU_BUFFERUSAGE_VERTEX, Uint32 size = SIZE)
{
    SDL_GPUBufferCreateInfo info{};
    info.usage = usage;
    info.size = size;
    return info;
}

} // namespace

// These need no device.

TEST(GPUBufferTest, DefaultOwnsNothing)
{
    GPUBuffer b;
    EXPECT_EQ(b.get(), nullptr);
    EXPECT_FALSE(b.getDevice());
    EXPECT_FALSE(b);
    EXPECT_EQ(b.getInfo().size, 0u);
    EXPECT_EQ(b.release(), nullptr);
    b.setName("nothing"); // does nothing
}

TEST(GPUBufferTest, CreatingWithoutADeviceFails)
{
    GPUDevice none;
    GPUBuffer b(none, bufferInfo());
    EXPECT_FALSE(b);
    EXPECT_FALSE(b.getDevice());
    EXPECT_EQ(b.getInfo().size, 0u);
}

TEST(GPUBufferTest, TakingNothingOwnsNothing)
{
    GPUDevice none;
    GPUBuffer b(none, nullptr, bufferInfo());
    EXPECT_FALSE(b);
    EXPECT_FALSE(b.getDevice());
    EXPECT_EQ(b.getInfo().size, 0u);
}

TEST(GPUBufferTest, DestroyingNothingKeepsTheError)
{
    SDL_SetError("unchanged");
    {
        GPUBuffer b;
        b.reset();
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

namespace
{

// Creates a device for each test, or skips the test if no driver works on this machine
class GPUBufferWithDeviceTest : public ::testing::Test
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

    // Returns a new buffer
    SDL_GPUBuffer *newBuffer() const
    {
        SDL_GPUBufferCreateInfo const info = bufferInfo();
        return SDL_CreateGPUBuffer(device_.get(), &info);
    }

    GPUDevice device_;

  private:
    bool videoInitialized_ = false;
};

} // namespace

TEST_F(GPUBufferWithDeviceTest, CreatesABuffer)
{
    SDL_GPUBufferCreateInfo info = bufferInfo(SDL_GPU_BUFFERUSAGE_INDEX);
    info.props = SDL_CreateProperties();
    GPUBuffer b(device_, info);
    SDL_DestroyProperties(info.props);
    ASSERT_TRUE(b) << SDL_GetError();
    EXPECT_EQ(b.getDevice().get(), device_.get());
    EXPECT_EQ(b.getInfo().usage, SDL_GPU_BUFFERUSAGE_INDEX);
    EXPECT_EQ(b.getInfo().size, SIZE);
    EXPECT_EQ(b.getInfo().props, 0u); // the properties may no longer exist
}

TEST_F(GPUBufferWithDeviceTest, DeviceCreatesABuffer)
{
    GPUBuffer b = device_.createBuffer(bufferInfo());
    ASSERT_TRUE(b) << SDL_GetError();
    EXPECT_EQ(b.getDevice().get(), device_.get());
    EXPECT_EQ(b.getInfo().size, SIZE);
}

TEST_F(GPUBufferWithDeviceTest, TakesOwnership)
{
    SDL_GPUBuffer *raw = newBuffer();
    ASSERT_NE(raw, nullptr);
    GPUBuffer b(device_, raw, bufferInfo());
    EXPECT_EQ(b.get(), raw);
    EXPECT_EQ(b.getDevice().get(), device_.get());
    EXPECT_EQ(b.getInfo().size, SIZE);

    SDL_GPUBuffer *unknown = newBuffer();
    ASSERT_NE(unknown, nullptr);
    GPUBuffer withoutInfo(device_, unknown);
    EXPECT_EQ(withoutInfo.getInfo().size, 0u);
}

TEST_F(GPUBufferWithDeviceTest, MoveConstructionTransfersOwnership)
{
    GPUBuffer a = device_.createBuffer(bufferInfo());
    ASSERT_TRUE(a);
    SDL_GPUBuffer *raw = a.get();
    GPUBuffer b(std::move(a));
    EXPECT_EQ(a.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_FALSE(a.getDevice());
    EXPECT_EQ(a.getInfo().size, 0u);
    EXPECT_EQ(b.get(), raw);
    EXPECT_EQ(b.getDevice().get(), device_.get());
    EXPECT_EQ(b.getInfo().size, SIZE);
}

TEST_F(GPUBufferWithDeviceTest, MoveAssignmentTransfersOwnership)
{
    GPUBuffer a = device_.createBuffer(bufferInfo());
    GPUBuffer b = device_.createBuffer(bufferInfo(SDL_GPU_BUFFERUSAGE_VERTEX, 2 * SIZE));
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    SDL_GPUBuffer *raw = b.get();
    a = std::move(b);
    EXPECT_EQ(a.get(), raw);
    EXPECT_EQ(a.getInfo().size, 2 * SIZE);
    EXPECT_EQ(b.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_FALSE(b.getDevice());
}

TEST_F(GPUBufferWithDeviceTest, SelfMoveAssignmentKeepsTheBuffer)
{
    GPUBuffer b = device_.createBuffer(bufferInfo());
    ASSERT_TRUE(b);
    SDL_GPUBuffer *raw = b.get();
    GPUBuffer &alias = b;
    b = std::move(alias);
    EXPECT_EQ(b.get(), raw);
    EXPECT_EQ(b.getDevice().get(), device_.get());
    EXPECT_EQ(b.getInfo().size, SIZE);
}

TEST_F(GPUBufferWithDeviceTest, ReleaseGivesUpOwnership)
{
    GPUBuffer b = device_.createBuffer(bufferInfo());
    ASSERT_TRUE(b);
    GPUDevice device = b.getDevice();
    SDL_GPUBuffer *raw = b.release();
    ASSERT_NE(raw, nullptr);
    EXPECT_FALSE(b);
    EXPECT_FALSE(b.getDevice());
    EXPECT_EQ(b.getInfo().size, 0u);
    SDL_ReleaseGPUBuffer(device.get(), raw);
}

TEST_F(GPUBufferWithDeviceTest, Reset)
{
    GPUBuffer b = device_.createBuffer(bufferInfo());
    ASSERT_TRUE(b);
    SDL_GPUBuffer *raw = newBuffer();
    ASSERT_NE(raw, nullptr);
    b.reset(device_, raw, bufferInfo(SDL_GPU_BUFFERUSAGE_VERTEX, 2 * SIZE));
    EXPECT_EQ(b.get(), raw);
    EXPECT_EQ(b.getInfo().size, 2 * SIZE);
    b.reset();
    EXPECT_FALSE(b);
    EXPECT_FALSE(b.getDevice());
    EXPECT_EQ(b.getInfo().size, 0u);
}

TEST_F(GPUBufferWithDeviceTest, ResetToTheSameBufferKeepsIt)
{
    GPUBuffer b = device_.createBuffer(bufferInfo());
    ASSERT_TRUE(b);
    SDL_GPUBuffer *raw = b.get();
    b.reset(device_, raw, bufferInfo());
    EXPECT_EQ(b.get(), raw);
    EXPECT_EQ(b.getDevice().get(), device_.get());
}

TEST_F(GPUBufferWithDeviceTest, SwapExchangesBuffers)
{
    GPUBuffer a = device_.createBuffer(bufferInfo());
    GPUBuffer b = device_.createBuffer(bufferInfo(SDL_GPU_BUFFERUSAGE_VERTEX, 2 * SIZE));
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    SDL_GPUBuffer *first = a.get();
    SDL_GPUBuffer *second = b.get();
    a.swap(b);
    EXPECT_EQ(a.get(), second);
    EXPECT_EQ(a.getInfo().size, 2 * SIZE);
    EXPECT_EQ(b.get(), first);
    using std::swap;
    swap(a, b);
    EXPECT_EQ(a.get(), first);
    EXPECT_EQ(a.getInfo().size, SIZE);
}

TEST_F(GPUBufferWithDeviceTest, SetName)
{
    GPUBuffer b = device_.createBuffer(bufferInfo());
    ASSERT_TRUE(b);
    b.setName("test buffer");
}

TEST_F(GPUBufferWithDeviceTest, UploadAndDownload)
{
    GPUBuffer b = device_.createBuffer(bufferInfo());
    ASSERT_TRUE(b) << SDL_GetError();

    SDL_GPUTransferBufferCreateInfo uploadInfo{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, SIZE, 0};
    SDL_GPUTransferBuffer *upload = SDL_CreateGPUTransferBuffer(device_.get(), &uploadInfo);
    SDL_GPUTransferBufferCreateInfo downloadInfo{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, SIZE, 0};
    SDL_GPUTransferBuffer *download = SDL_CreateGPUTransferBuffer(device_.get(), &downloadInfo);
    ASSERT_NE(upload, nullptr) << SDL_GetError();
    ASSERT_NE(download, nullptr) << SDL_GetError();

    Uint8 bytes[SIZE];
    for (Uint32 i = 0; i < SIZE; ++i)
    {
        bytes[i] = static_cast<Uint8>(i * 3 + 1);
    }
    void *mapped = SDL_MapGPUTransferBuffer(device_.get(), upload, false);
    ASSERT_NE(mapped, nullptr) << SDL_GetError();
    std::memcpy(mapped, bytes, SIZE);
    SDL_UnmapGPUTransferBuffer(device_.get(), upload);

    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(commands.get());
    SDL_GPUTransferBufferLocation source{upload, 0};
    SDL_GPUBufferRegion region{b.get(), 0, SIZE};
    SDL_UploadToGPUBuffer(pass, &source, &region, false);
    SDL_GPUTransferBufferLocation destination{download, 0};
    SDL_DownloadFromGPUBuffer(pass, &region, &destination);
    SDL_EndGPUCopyPass(pass);
    Sdlx::GPUFence fence = commands.submitAndAcquireFence();
    ASSERT_TRUE(fence) << SDL_GetError();
    EXPECT_TRUE(fence.wait());

    mapped = SDL_MapGPUTransferBuffer(device_.get(), download, false);
    ASSERT_NE(mapped, nullptr) << SDL_GetError();
    EXPECT_EQ(std::memcmp(mapped, bytes, SIZE), 0);
    SDL_UnmapGPUTransferBuffer(device_.get(), download);

    SDL_ReleaseGPUTransferBuffer(device_.get(), upload);
    SDL_ReleaseGPUTransferBuffer(device_.get(), download);
}

namespace
{

// Each of these tests makes its device with the video subsystem the device takes itself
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
        device_.reset();
        SDL_Quit();
    }

    GPUDevice device_;
};

} // namespace

TEST_F(GPUResourceLifetime, BufferKeepsItsDeviceAlive)
{
    GPUBuffer v(device_, bufferInfo());
    ASSERT_TRUE(v) << SDL_GetError();
    GPUDevice observer = GPUDevice::borrow(device_.get());
    device_.reset();
    EXPECT_TRUE(observer);
    EXPECT_TRUE(v);
    EXPECT_EQ(v.getDevice().get(), observer.get());
    v.reset();
    EXPECT_FALSE(observer);
}

TEST_F(GPUResourceLifetime, BufferIsEmptyAfterQuit)
{
    GPUBuffer v(device_, bufferInfo());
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

TEST_F(GPUResourceLifetime, BufferGetDeviceSharesTheDevice)
{
    GPUBuffer v(device_, bufferInfo());
    ASSERT_TRUE(v) << SDL_GetError();
    GPUDevice d = v.getDevice();
    EXPECT_EQ(d.get(), device_.get());
    EXPECT_TRUE(d.owns());
    GPUBuffer empty;
    EXPECT_FALSE(empty.getDevice());
}
