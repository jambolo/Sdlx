// Tests for GPUTransferBuffer, the owning SDL_GPUTransferBuffer wrapper, and its Map. These run headless: they create
// a GPU device without a window. A machine without a usable GPU driver (such as a CI runner with no GPU) can't create
// a device, so the tests that need one are skipped there.
//
// SDL can't tell whether a transfer buffer has been released, so the ownership tests check only which pointers each
// GPUTransferBuffer holds. The round-trip test checks that mapping, uploading and downloading work.

#include <Sdlx/GPUBuffer.h>
#include <Sdlx/GPUDevice.h>
#include <Sdlx/GPUTransferBuffer.h>

#include <gtest/gtest.h>

#include <cstring>
#include <type_traits>
#include <utility>

using Sdlx::GPUBuffer;
using Sdlx::GPUDevice;
using Sdlx::GPUTransferBuffer;

static_assert(!std::is_copy_constructible_v<GPUTransferBuffer>, "GPUTransferBuffer must not be copyable");
static_assert(!std::is_copy_assignable_v<GPUTransferBuffer>, "GPUTransferBuffer must not be copyable");
static_assert(std::is_nothrow_move_constructible_v<GPUTransferBuffer>, "GPUTransferBuffer must be nothrow movable");
static_assert(std::is_nothrow_move_assignable_v<GPUTransferBuffer>, "GPUTransferBuffer must be nothrow movable");
static_assert(std::is_nothrow_swappable_v<GPUTransferBuffer>, "GPUTransferBuffer must be nothrow swappable");
static_assert(!std::is_convertible_v<GPUTransferBuffer, bool>, "operator bool must be explicit");
static_assert(!std::is_copy_constructible_v<GPUTransferBuffer::Map>, "Map must not be copyable");
static_assert(!std::is_move_constructible_v<GPUTransferBuffer::Map>, "Map must not be movable");
static_assert(!std::is_constructible_v<GPUTransferBuffer::Map, GPUTransferBuffer &>, "Mapping must go through map");

namespace
{

// True if map can be called on a T: GPUTransferBuffer & for a named buffer, GPUTransferBuffer for a temporary
template <typename T, typename = void>
struct CanMap : std::false_type
{
};

template <typename T>
struct CanMap<T, std::void_t<decltype(std::declval<T>().map(false))>> : std::true_type
{
};

} // anonymous namespace

static_assert(CanMap<GPUTransferBuffer &>::value, "A named GPUTransferBuffer must be mappable");
static_assert(!CanMap<GPUTransferBuffer>::value, "Mapping a temporary GPUTransferBuffer would leave the Map dangling");

namespace
{

constexpr SDL_GPUShaderFormat ALL_FORMATS = SDL_GPU_SHADERFORMAT_PRIVATE | SDL_GPU_SHADERFORMAT_SPIRV |
                                            SDL_GPU_SHADERFORMAT_DXBC | SDL_GPU_SHADERFORMAT_DXIL |
                                            SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_METALLIB;

constexpr Uint32 SIZE = 64;

// Returns the description of a small transfer buffer
SDL_GPUTransferBufferCreateInfo transferInfo(SDL_GPUTransferBufferUsage usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
                                             Uint32 size = SIZE)
{
    SDL_GPUTransferBufferCreateInfo info{};
    info.usage = usage;
    info.size = size;
    return info;
}

} // namespace

// These need no device.

TEST(GPUTransferBufferTest, DefaultOwnsNothing)
{
    GPUTransferBuffer t;
    EXPECT_EQ(t.get(), nullptr);
    EXPECT_EQ(t.getDevice(), nullptr);
    EXPECT_FALSE(t);
    EXPECT_EQ(t.getInfo().size, 0u);
    EXPECT_EQ(t.release(), nullptr);
}

TEST(GPUTransferBufferTest, MappingNothingFails)
{
    GPUTransferBuffer t;
    auto map = t.map(false);
    EXPECT_FALSE(map);
    EXPECT_EQ(map.data(), nullptr);
    EXPECT_EQ(map.size(), 0u);
}

TEST(GPUTransferBufferTest, CreatingWithoutADeviceFails)
{
    GPUTransferBuffer t(nullptr, transferInfo());
    EXPECT_FALSE(t);
    EXPECT_EQ(t.getDevice(), nullptr);
    EXPECT_EQ(t.getInfo().size, 0u);
}

TEST(GPUTransferBufferTest, TakingNothingOwnsNothing)
{
    GPUTransferBuffer t(reinterpret_cast<SDL_GPUDevice *>(1), nullptr, transferInfo());
    EXPECT_FALSE(t);
    EXPECT_EQ(t.getDevice(), nullptr);
    EXPECT_EQ(t.getInfo().size, 0u);
}

TEST(GPUTransferBufferTest, DestroyingNothingKeepsTheError)
{
    SDL_SetError("unchanged");
    {
        GPUTransferBuffer t;
        t.reset();
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

namespace
{

// Creates a device for each test, or skips the test if no driver works on this machine
class GPUTransferBufferWithDeviceTest : public ::testing::Test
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

    // Returns a new transfer buffer
    SDL_GPUTransferBuffer *newTransferBuffer() const
    {
        SDL_GPUTransferBufferCreateInfo const info = transferInfo();
        return SDL_CreateGPUTransferBuffer(device_.get(), &info);
    }

    GPUDevice device_;

  private:
    bool videoInitialized_ = false;
};

} // namespace

TEST_F(GPUTransferBufferWithDeviceTest, CreatesATransferBuffer)
{
    SDL_GPUTransferBufferCreateInfo info = transferInfo(SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD);
    info.props = SDL_CreateProperties();
    GPUTransferBuffer t(device_.get(), info);
    SDL_DestroyProperties(info.props);
    ASSERT_TRUE(t) << SDL_GetError();
    EXPECT_EQ(t.getDevice(), device_.get());
    EXPECT_EQ(t.getInfo().usage, SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD);
    EXPECT_EQ(t.getInfo().size, SIZE);
    EXPECT_EQ(t.getInfo().props, 0u); // the properties may no longer exist
}

TEST_F(GPUTransferBufferWithDeviceTest, DeviceCreatesATransferBuffer)
{
    GPUTransferBuffer t = device_.createTransferBuffer(transferInfo());
    ASSERT_TRUE(t) << SDL_GetError();
    EXPECT_EQ(t.getDevice(), device_.get());
    EXPECT_EQ(t.getInfo().size, SIZE);
}

TEST_F(GPUTransferBufferWithDeviceTest, TakesOwnership)
{
    SDL_GPUTransferBuffer *raw = newTransferBuffer();
    ASSERT_NE(raw, nullptr);
    GPUTransferBuffer t(device_.get(), raw, transferInfo());
    EXPECT_EQ(t.get(), raw);
    EXPECT_EQ(t.getDevice(), device_.get());
    EXPECT_EQ(t.getInfo().size, SIZE);

    SDL_GPUTransferBuffer *unknown = newTransferBuffer();
    ASSERT_NE(unknown, nullptr);
    GPUTransferBuffer withoutInfo(device_.get(), unknown);
    EXPECT_EQ(withoutInfo.getInfo().size, 0u);
    auto map = withoutInfo.map(false);
    EXPECT_TRUE(map);
    EXPECT_EQ(map.size(), 0u); // the size isn't known
}

TEST_F(GPUTransferBufferWithDeviceTest, MoveConstructionTransfersOwnership)
{
    GPUTransferBuffer a = device_.createTransferBuffer(transferInfo());
    ASSERT_TRUE(a);
    SDL_GPUTransferBuffer *raw = a.get();
    GPUTransferBuffer b(std::move(a));
    EXPECT_EQ(a.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_EQ(a.getDevice(), nullptr);
    EXPECT_EQ(a.getInfo().size, 0u);
    EXPECT_EQ(b.get(), raw);
    EXPECT_EQ(b.getDevice(), device_.get());
    EXPECT_EQ(b.getInfo().size, SIZE);
}

TEST_F(GPUTransferBufferWithDeviceTest, MoveAssignmentTransfersOwnership)
{
    GPUTransferBuffer a = device_.createTransferBuffer(transferInfo());
    GPUTransferBuffer b = device_.createTransferBuffer(transferInfo(SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, 2 * SIZE));
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    SDL_GPUTransferBuffer *raw = b.get();
    a = std::move(b);
    EXPECT_EQ(a.get(), raw);
    EXPECT_EQ(a.getInfo().size, 2 * SIZE);
    EXPECT_EQ(b.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_EQ(b.getDevice(), nullptr);
}

TEST_F(GPUTransferBufferWithDeviceTest, SelfMoveAssignmentKeepsTheTransferBuffer)
{
    GPUTransferBuffer t = device_.createTransferBuffer(transferInfo());
    ASSERT_TRUE(t);
    SDL_GPUTransferBuffer *raw = t.get();
    GPUTransferBuffer &alias = t;
    t = std::move(alias);
    EXPECT_EQ(t.get(), raw);
    EXPECT_EQ(t.getDevice(), device_.get());
    EXPECT_EQ(t.getInfo().size, SIZE);
}

TEST_F(GPUTransferBufferWithDeviceTest, ReleaseGivesUpOwnership)
{
    GPUTransferBuffer t = device_.createTransferBuffer(transferInfo());
    ASSERT_TRUE(t);
    SDL_GPUDevice *device = t.getDevice();
    SDL_GPUTransferBuffer *raw = t.release();
    ASSERT_NE(raw, nullptr);
    EXPECT_FALSE(t);
    EXPECT_EQ(t.getDevice(), nullptr);
    EXPECT_EQ(t.getInfo().size, 0u);
    SDL_ReleaseGPUTransferBuffer(device, raw);
}

TEST_F(GPUTransferBufferWithDeviceTest, Reset)
{
    GPUTransferBuffer t = device_.createTransferBuffer(transferInfo());
    ASSERT_TRUE(t);
    SDL_GPUTransferBuffer *raw = newTransferBuffer();
    ASSERT_NE(raw, nullptr);
    t.reset(device_.get(), raw, transferInfo(SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, 2 * SIZE));
    EXPECT_EQ(t.get(), raw);
    EXPECT_EQ(t.getInfo().size, 2 * SIZE);
    t.reset();
    EXPECT_FALSE(t);
    EXPECT_EQ(t.getDevice(), nullptr);
    EXPECT_EQ(t.getInfo().size, 0u);
}

TEST_F(GPUTransferBufferWithDeviceTest, ResetToTheSameTransferBufferKeepsIt)
{
    GPUTransferBuffer t = device_.createTransferBuffer(transferInfo());
    ASSERT_TRUE(t);
    SDL_GPUTransferBuffer *raw = t.get();
    t.reset(device_.get(), raw, transferInfo());
    EXPECT_EQ(t.get(), raw);
    EXPECT_EQ(t.getDevice(), device_.get());
}

TEST_F(GPUTransferBufferWithDeviceTest, SwapExchangesTransferBuffers)
{
    GPUTransferBuffer a = device_.createTransferBuffer(transferInfo());
    GPUTransferBuffer b = device_.createTransferBuffer(transferInfo(SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, 2 * SIZE));
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    SDL_GPUTransferBuffer *first = a.get();
    SDL_GPUTransferBuffer *second = b.get();
    a.swap(b);
    EXPECT_EQ(a.get(), second);
    EXPECT_EQ(a.getInfo().size, 2 * SIZE);
    EXPECT_EQ(b.get(), first);
    using std::swap;
    swap(a, b);
    EXPECT_EQ(a.get(), first);
    EXPECT_EQ(a.getInfo().size, SIZE);
}

TEST_F(GPUTransferBufferWithDeviceTest, Map)
{
    GPUTransferBuffer t = device_.createTransferBuffer(transferInfo());
    ASSERT_TRUE(t);
    {
        auto map = t.map(false);
        ASSERT_TRUE(map) << SDL_GetError();
        EXPECT_NE(map.data(), nullptr);
        EXPECT_EQ(map.size(), SIZE);
    }
    // Unmapped by the Map's destructor, so it can be mapped again
    auto again = t.map(true);
    EXPECT_TRUE(again) << SDL_GetError();
}

TEST_F(GPUTransferBufferWithDeviceTest, RoundTripThroughABuffer)
{
    GPUTransferBuffer upload = device_.createTransferBuffer(transferInfo(SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD));
    GPUTransferBuffer download = device_.createTransferBuffer(transferInfo(SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD));
    SDL_GPUBufferCreateInfo bufferInfo{SDL_GPU_BUFFERUSAGE_VERTEX, SIZE, 0};
    GPUBuffer buffer = device_.createBuffer(bufferInfo);
    ASSERT_TRUE(upload) << SDL_GetError();
    ASSERT_TRUE(download) << SDL_GetError();
    ASSERT_TRUE(buffer) << SDL_GetError();

    Uint8 bytes[SIZE];
    for (Uint32 i = 0; i < SIZE; ++i)
    {
        bytes[i] = static_cast<Uint8>(255 - i);
    }
    {
        auto map = upload.map(false);
        ASSERT_TRUE(map) << SDL_GetError();
        std::memcpy(map.data(), bytes, map.size());
    } // unmapped before the copy is recorded

    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(commands.get());
    SDL_GPUTransferBufferLocation source{upload.get(), 0};
    SDL_GPUBufferRegion region{buffer.get(), 0, SIZE};
    SDL_UploadToGPUBuffer(pass, &source, &region, false);
    SDL_GPUTransferBufferLocation destination{download.get(), 0};
    SDL_DownloadFromGPUBuffer(pass, &region, &destination);
    SDL_EndGPUCopyPass(pass);
    Sdlx::GPUFence fence = commands.submitAndAcquireFence();
    ASSERT_TRUE(fence) << SDL_GetError();
    EXPECT_TRUE(fence.wait());

    auto map = download.map(false);
    ASSERT_TRUE(map) << SDL_GetError();
    EXPECT_EQ(std::memcmp(map.data(), bytes, SIZE), 0);
}
