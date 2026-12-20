// Tests for GPUUploader, the batching uploader. They run headless: they create a GPU device without a window, upload
// data, download it and check it.

#include <Sdlx/GPUBuffer.h>
#include <Sdlx/GPUCommandBuffer.h>
#include <Sdlx/GPUCopyPass.h>
#include <Sdlx/GPUDevice.h>
#include <Sdlx/GPUFence.h>
#include <Sdlx/GPUTexture.h>
#include <Sdlx/GPUTransferBuffer.h>
#include <Sdlx/GPUUploader.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

using namespace Sdlx;

static_assert(!std::is_copy_constructible_v<GPUUploader>, "GPUUploader must not be copyable");
static_assert(!std::is_copy_assignable_v<GPUUploader>, "GPUUploader must not be copyable");
static_assert(std::is_nothrow_move_constructible_v<GPUUploader>, "GPUUploader must be nothrow movable");
static_assert(std::is_nothrow_move_assignable_v<GPUUploader>, "GPUUploader must be nothrow movable");
static_assert(GPUUploader::DEFAULT_CHUNK_SIZE == 4 * 1024 * 1024, "The default chunk size is 4 MiB");

namespace {

constexpr Sdlx::GPUDevice::ShaderFormat ALL_FORMATS =
    Sdlx::GPUDevice::ShaderFormat::PRIVATE | Sdlx::GPUDevice::ShaderFormat::SPIRV |
    Sdlx::GPUDevice::ShaderFormat::DXBC | Sdlx::GPUDevice::ShaderFormat::DXIL | Sdlx::GPUDevice::ShaderFormat::MSL |
    Sdlx::GPUDevice::ShaderFormat::METALLIB;

std::vector<std::uint8_t> pattern(std::uint32_t count, std::uint32_t seed = 3) {
    std::vector<std::uint8_t> bytes(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        bytes[i] = static_cast<std::uint8_t>(i * 5 + seed);
    }
    return bytes;
}

// Downloads a whole buffer through the GPUCopyPass overloads that take Sdlx objects
std::vector<std::uint8_t> downloadBuffer(GPUDevice &device, GPUBuffer const &buffer, std::uint32_t size) {
    GPUTransferBuffer download(device, SDL_GPUTransferBufferCreateInfo{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, size, 0});
    std::vector<std::uint8_t> result;
    if (!download) {
        return result;
    }
    GPUCommandBuffer commands = device.acquireCommandBuffer();
    if (!commands) {
        return result;
    }
    {
        GPUCopyPass pass(commands);
        if (!pass || !pass.downloadFromBuffer(buffer, 0, size, download, 0)) {
            return result;
        }
    }
    GPUFence fence = commands.submitAndAcquireFence();
    if (!fence || !fence.wait()) {
        return result;
    }
    auto map = download.map(false);
    if (!map) {
        return result;
    }
    result.assign(static_cast<std::uint8_t *>(map.data()), static_cast<std::uint8_t *>(map.data()) + size);
    return result;
}

// Downloads a whole 2D texture level 0
std::vector<std::uint8_t> downloadTexture(GPUDevice &device, GPUTexture const &texture, std::uint32_t width,
                                          std::uint32_t height, std::uint32_t size) {
    GPUTransferBuffer download(device, SDL_GPUTransferBufferCreateInfo{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, size, 0});
    std::vector<std::uint8_t> result;
    if (!download) {
        return result;
    }
    GPUCommandBuffer commands = device.acquireCommandBuffer();
    if (!commands) {
        return result;
    }
    {
        GPUCopyPass pass(commands);
        SDL_GPUTextureRegion region{};
        region.w = width;
        region.h = height;
        region.d = 1;
        SDL_GPUTextureTransferInfo layout{};
        layout.pixels_per_row = width;
        layout.rows_per_layer = height;
        if (!pass || !pass.downloadFromTexture(texture, region, download, layout)) {
            return result;
        }
    }
    GPUFence fence = commands.submitAndAcquireFence();
    if (!fence || !fence.wait()) {
        return result;
    }
    auto map = download.map(false);
    if (!map) {
        return result;
    }
    result.assign(static_cast<std::uint8_t *>(map.data()), static_cast<std::uint8_t *>(map.data()) + size);
    return result;
}

// Downloads size bytes of a buffer starting at an offset
std::vector<std::uint8_t> downloadBufferRange(GPUDevice &device, GPUBuffer const &buffer, std::uint32_t offset,
                                              std::uint32_t size) {
    GPUTransferBuffer download(device, SDL_GPUTransferBufferCreateInfo{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, size, 0});
    std::vector<std::uint8_t> result;
    if (!download) {
        return result;
    }
    GPUCommandBuffer commands = device.acquireCommandBuffer();
    if (!commands) {
        return result;
    }
    {
        GPUCopyPass pass(commands);
        if (!pass || !pass.downloadFromBuffer(buffer, offset, size, download, 0)) {
            return result;
        }
    }
    GPUFence fence = commands.submitAndAcquireFence();
    if (!fence || !fence.wait()) {
        return result;
    }
    auto map = download.map(false);
    if (!map) {
        return result;
    }
    result.assign(static_cast<std::uint8_t *>(map.data()), static_cast<std::uint8_t *>(map.data()) + size);
    return result;
}

// Downloads a region of an RGBA8 texture, tightly packed
std::vector<std::uint8_t> downloadRegion(GPUDevice &device, GPUTexture const &texture, SDL_GPUTextureRegion region) {
    std::uint32_t const size = region.w * region.h * region.d * 4;
    GPUTransferBuffer download(device, SDL_GPUTransferBufferCreateInfo{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, size, 0});
    std::vector<std::uint8_t> result;
    if (!download) {
        return result;
    }
    GPUCommandBuffer commands = device.acquireCommandBuffer();
    if (!commands) {
        return result;
    }
    {
        GPUCopyPass pass(commands);
        SDL_GPUTextureTransferInfo layout{};
        layout.pixels_per_row = region.w;
        layout.rows_per_layer = region.h;
        if (!pass || !pass.downloadFromTexture(texture, region, download, layout)) {
            return result;
        }
    }
    GPUFence fence = commands.submitAndAcquireFence();
    if (!fence || !fence.wait()) {
        return result;
    }
    auto map = download.map(false);
    if (!map) {
        return result;
    }
    result.assign(static_cast<std::uint8_t *>(map.data()), static_cast<std::uint8_t *>(map.data()) + size);
    return result;
}

SDL_GPUTextureCreateInfo textureInfo(std::uint32_t dim, SDL_GPUTextureType type = SDL_GPU_TEXTURETYPE_2D,
                                     std::uint32_t layers = 1, std::uint32_t levels = 1) {
    SDL_GPUTextureCreateInfo info{};
    info.type = type;
    info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    info.width = dim;
    info.height = dim;
    info.layer_count_or_depth = layers;
    info.num_levels = levels;
    return info;
}

SDL_GPUTextureRegion fullRegion(std::uint32_t dim) {
    SDL_GPUTextureRegion region{};
    region.w = dim;
    region.h = dim;
    region.d = 1;
    return region;
}

SDL_GPUBufferCreateInfo bufferInfo(std::uint32_t size) {
    return SDL_GPUBufferCreateInfo{SDL_GPU_BUFFERUSAGE_VERTEX, size, 0};
}

// Like the lifetime tests of the other GPU classes: no video subsystem, and each test ends with SDL fully quit
class GPUUploaderLifetime : public ::testing::Test {
  protected:
    void SetUp() override {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        device_ = GPUDevice(ALL_FORMATS, false);
        if (!device_) {
            GTEST_SKIP() << "The GPU device could not be created: " << SDL_GetError();
        }
    }

    void TearDown() override {
        device_.reset();
        SDL_Quit();
    }

    GPUDevice device_;
};

// Creates a device for each test, or skips the test if no driver works on this machine
class GPUUploaderWithDeviceTest : public ::testing::Test {
  protected:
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
    }

    void TearDown() override {
        device_.reset();
        if (videoInitialized_) {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

    GPUDevice device_;
    bool videoInitialized_ = false;
};

} // namespace

TEST(GPUUploaderTest, DefaultIsEmpty) {
    GPUUploader u;
    EXPECT_FALSE(u);
    EXPECT_EQ(u.getPendingCount(), 0u);
    EXPECT_EQ(u.getTransferBufferCount(), 0u);
}

TEST(GPUUploaderTest, EmptyDeviceGivesAnEmptyUploader) {
    GPUUploader u{GPUDevice{}};
    EXPECT_FALSE(u);
}

TEST(GPUUploaderTest, EmptyUploaderFails) {
    GPUUploader u;
    GPUBuffer buffer;
    GPUTexture texture;
    GPUCommandBuffer commands;
    std::uint8_t byte = 0;
    SDL_GPUTextureRegion region{};
    region.w = region.h = region.d = 1;

    SDL_ClearError();
    EXPECT_FALSE(u.queueBuffer(buffer, 0, &byte, 1));
    EXPECT_STREQ(SDL_GetError(), "Invalid GPU device");
    SDL_ClearError();
    EXPECT_FALSE(u.queueTexture(texture, region, &byte));
    EXPECT_STREQ(SDL_GetError(), "Invalid GPU device");
    SDL_ClearError();
    EXPECT_FALSE(u.record(commands));
    EXPECT_STREQ(SDL_GetError(), "Invalid GPU device");
    SDL_ClearError();
    EXPECT_FALSE(u.submit());
    EXPECT_STREQ(SDL_GetError(), "Invalid GPU device");
    EXPECT_FALSE(u.submitAndAcquireFence());
    EXPECT_FALSE(u.submitAndWait());
}

// Checks the SDL behavior GPUUploader relies on: a transfer buffer released right after the commands that read it were
// recorded is freed only after the GPU finishes, so the data still arrives.
TEST(GPUUploaderSdlBehavior, TransferBufferReleasedAfterRecordingStillUploads) {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        GTEST_SKIP() << "The dummy video driver is not available: " << SDL_GetError();
    }
    {
        GPUDevice device(ALL_FORMATS, false);
        if (!device) {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
            GTEST_SKIP() << "The GPU device could not be created: " << SDL_GetError();
        }
        constexpr std::uint32_t SIZE = 256;
        std::vector<std::uint8_t> const data = pattern(SIZE);
        GPUBuffer buffer(device, SDL_GPUBufferCreateInfo{SDL_GPU_BUFFERUSAGE_VERTEX, SIZE, 0});
        GPUTransferBuffer transfer(device,
                                   SDL_GPUTransferBufferCreateInfo{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, SIZE, 0});
        ASSERT_TRUE(buffer && transfer) << SDL_GetError();
        {
            auto map = transfer.map(false);
            ASSERT_TRUE(map) << SDL_GetError();
            std::memcpy(map.data(), data.data(), SIZE);
        }
        GPUCommandBuffer commands = device.acquireCommandBuffer();
        ASSERT_TRUE(commands) << SDL_GetError();
        {
            GPUCopyPass pass(commands);
            ASSERT_TRUE(pass) << SDL_GetError();
            EXPECT_TRUE(pass.uploadToBuffer(transfer, 0, buffer, 0, SIZE, false));
            pass.end();
            transfer.reset();
        }
        GPUFence fence = commands.submitAndAcquireFence();
        ASSERT_TRUE(fence) << SDL_GetError();
        ASSERT_TRUE(fence.wait());
        EXPECT_EQ(downloadBuffer(device, buffer, SIZE), data);
    }
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

TEST_F(GPUUploaderWithDeviceTest, UploadsABuffer) {
    constexpr std::uint32_t SIZE = 256;
    GPUBuffer buffer(device_, SDL_GPUBufferCreateInfo{SDL_GPU_BUFFERUSAGE_VERTEX, SIZE, 0});
    ASSERT_TRUE(buffer) << SDL_GetError();
    std::vector<std::uint8_t> const data = pattern(SIZE);
    GPUUploader uploader(device_);
    ASSERT_TRUE(uploader.queueBuffer(buffer, 0, data.data(), SIZE)) << SDL_GetError();
    EXPECT_EQ(uploader.getPendingCount(), 1u);
    EXPECT_EQ(uploader.getTransferBufferCount(), 1u);
    ASSERT_TRUE(uploader.submitAndWait()) << SDL_GetError();
    EXPECT_EQ(uploader.getPendingCount(), 0u);
    EXPECT_EQ(downloadBuffer(device_, buffer, SIZE), data);
}

TEST_F(GPUUploaderWithDeviceTest, UploadsATexture) {
    constexpr std::uint32_t DIM = 8;
    constexpr std::uint32_t SIZE = DIM * DIM * 4;
    SDL_GPUTextureCreateInfo info{};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    info.width = DIM;
    info.height = DIM;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    GPUTexture texture(device_, info);
    ASSERT_TRUE(texture) << SDL_GetError();
    std::vector<std::uint8_t> const pixels = pattern(SIZE, 7);
    GPUUploader uploader(device_);
    SDL_GPUTextureRegion region{};
    region.w = DIM;
    region.h = DIM;
    region.d = 1;
    ASSERT_TRUE(uploader.queueTexture(texture, region, pixels.data())) << SDL_GetError();
    ASSERT_TRUE(uploader.submitAndWait()) << SDL_GetError();
    EXPECT_EQ(downloadTexture(device_, texture, DIM, DIM, SIZE), pixels);
}

TEST_F(GPUUploaderWithDeviceTest, UploadsAtABufferOffset) {
    GPUBuffer buffer(device_, bufferInfo(256));
    ASSERT_TRUE(buffer) << SDL_GetError();
    std::vector<std::uint8_t> const data = pattern(64);
    GPUUploader uploader(device_);
    ASSERT_TRUE(uploader.queueBuffer(buffer, 128, data.data(), 64)) << SDL_GetError();
    ASSERT_TRUE(uploader.submitAndWait()) << SDL_GetError();
    EXPECT_EQ(downloadBufferRange(device_, buffer, 128, 64), data);
}

TEST_F(GPUUploaderWithDeviceTest, UploadsATextureRegionAtALayerAndMipLevel) {
    GPUTexture texture(device_, textureInfo(8, SDL_GPU_TEXTURETYPE_2D_ARRAY, 2, 2));
    ASSERT_TRUE(texture) << SDL_GetError();
    SDL_GPUTextureRegion region{};
    region.mip_level = 1;
    region.layer = 1;
    region.x = 1;
    region.y = 1;
    region.w = 2;
    region.h = 2;
    region.d = 1;
    std::vector<std::uint8_t> const pixels = pattern(2 * 2 * 4, 11);
    GPUUploader uploader(device_);
    ASSERT_TRUE(uploader.queueTexture(texture, region, pixels.data())) << SDL_GetError();
    ASSERT_TRUE(uploader.submitAndWait()) << SDL_GetError();
    EXPECT_EQ(downloadRegion(device_, texture, region), pixels);
}

TEST_F(GPUUploaderWithDeviceTest, MixedUploadsShareOneTransferBuffer) {
    GPUBuffer buffer(device_, bufferInfo(128));
    GPUTexture texture(device_, textureInfo(4));
    ASSERT_TRUE(buffer && texture) << SDL_GetError();
    std::vector<std::uint8_t> const data = pattern(128);
    std::vector<std::uint8_t> const pixels = pattern(4 * 4 * 4, 9);
    GPUUploader uploader(device_);
    ASSERT_TRUE(uploader.queueBuffer(buffer, 0, data.data(), 128)) << SDL_GetError();
    ASSERT_TRUE(uploader.queueTexture(texture, fullRegion(4), pixels.data())) << SDL_GetError();
    EXPECT_EQ(uploader.getTransferBufferCount(), 1u);
    EXPECT_EQ(uploader.getPendingCount(), 2u);
    ASSERT_TRUE(uploader.submitAndWait()) << SDL_GetError();
    EXPECT_EQ(downloadBuffer(device_, buffer, 128), data);
    EXPECT_EQ(downloadTexture(device_, texture, 4, 4, 64), pixels);
}

TEST_F(GPUUploaderWithDeviceTest, SmallChunkSizeUsesSeveralTransferBuffers) {
    GPUBuffer buffer(device_, bufferInfo(256));
    ASSERT_TRUE(buffer) << SDL_GetError();
    std::vector<std::uint8_t> const data = pattern(192);
    GPUUploader uploader(device_, 64);
    for (std::uint32_t i = 0; i < 4; ++i) {
        ASSERT_TRUE(uploader.queueBuffer(buffer, i * 48, data.data() + i * 48, 48)) << SDL_GetError();
    }
    EXPECT_GT(uploader.getTransferBufferCount(), 1u);
    ASSERT_TRUE(uploader.submitAndWait()) << SDL_GetError();
    EXPECT_EQ(downloadBufferRange(device_, buffer, 0, 192), data);
}

TEST_F(GPUUploaderWithDeviceTest, CopiesCallerMemoryAtQueueTime) {
    GPUBuffer buffer(device_, bufferInfo(256));
    ASSERT_TRUE(buffer) << SDL_GetError();
    std::vector<std::uint8_t> const expected = pattern(256);
    GPUUploader uploader(device_);
    {
        std::vector<std::uint8_t> data = expected;
        ASSERT_TRUE(uploader.queueBuffer(buffer, 0, data.data(), 256)) << SDL_GetError();
        std::fill(data.begin(), data.end(), std::uint8_t(0xAA));
    }
    ASSERT_TRUE(uploader.submitAndWait()) << SDL_GetError();
    EXPECT_EQ(downloadBuffer(device_, buffer, 256), expected);
}

TEST_F(GPUUploaderWithDeviceTest, PitchSkipsRowPadding) {
    GPUTexture texture(device_, textureInfo(4));
    ASSERT_TRUE(texture) << SDL_GetError();
    constexpr std::uint32_t PITCH = 4 * 4 + 8;
    std::vector<std::uint8_t> const tight = pattern(4 * 4 * 4, 13);
    std::vector<std::uint8_t> padded(PITCH * 4, std::uint8_t(0xEE));
    for (std::uint32_t r = 0; r < 4; ++r) {
        std::memcpy(padded.data() + r * PITCH, tight.data() + r * 16, 16);
    }
    GPUUploader uploader(device_);
    ASSERT_TRUE(uploader.queueTexture(texture, fullRegion(4), padded.data(), PITCH)) << SDL_GetError();
    ASSERT_TRUE(uploader.submitAndWait()) << SDL_GetError();
    EXPECT_EQ(downloadTexture(device_, texture, 4, 4, 64), tight);
}

TEST_F(GPUUploaderWithDeviceTest, RecordsIntoACallerCommandBuffer) {
    GPUBuffer buffer(device_, bufferInfo(256));
    ASSERT_TRUE(buffer) << SDL_GetError();
    std::vector<std::uint8_t> const data = pattern(256);
    GPUUploader uploader(device_);
    ASSERT_TRUE(uploader.queueBuffer(buffer, 0, data.data(), 256)) << SDL_GetError();
    GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    EXPECT_TRUE(uploader.record(commands)) << SDL_GetError();
    EXPECT_EQ(uploader.getPendingCount(), 0u);
    EXPECT_EQ(uploader.getTransferBufferCount(), 0u);
    GPUFence fence = commands.submitAndAcquireFence();
    ASSERT_TRUE(fence) << SDL_GetError();
    ASSERT_TRUE(fence.wait());
    EXPECT_EQ(downloadBuffer(device_, buffer, 256), data);
}

TEST_F(GPUUploaderWithDeviceTest, RecordWithNothingQueuedSucceeds) {
    GPUUploader uploader(device_);
    GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    EXPECT_TRUE(uploader.record(commands)) << SDL_GetError();
    EXPECT_TRUE(commands.submit()) << SDL_GetError();
}

TEST_F(GPUUploaderWithDeviceTest, SubmitAndAcquireFenceWithNothingQueuedGivesAFence) {
    GPUUploader uploader(device_);
    GPUFence fence = uploader.submitAndAcquireFence();
    ASSERT_TRUE(fence) << SDL_GetError();
    EXPECT_TRUE(fence.wait());
}

TEST_F(GPUUploaderWithDeviceTest, SubmitThenWaitForIdleDeliversTheData) {
    GPUBuffer buffer(device_, bufferInfo(256));
    ASSERT_TRUE(buffer) << SDL_GetError();
    std::vector<std::uint8_t> const data = pattern(256);
    GPUUploader uploader(device_);
    ASSERT_TRUE(uploader.queueBuffer(buffer, 0, data.data(), 256)) << SDL_GetError();
    ASSERT_TRUE(uploader.submit()) << SDL_GetError();
    EXPECT_TRUE(device_.waitForIdle()) << SDL_GetError();
    EXPECT_EQ(downloadBuffer(device_, buffer, 256), data);
}

TEST_F(GPUUploaderWithDeviceTest, CanBeReused) {
    GPUBuffer first(device_, bufferInfo(128));
    GPUBuffer second(device_, bufferInfo(128));
    ASSERT_TRUE(first && second) << SDL_GetError();
    std::vector<std::uint8_t> const a = pattern(128, 1);
    std::vector<std::uint8_t> const b = pattern(128, 2);
    GPUUploader uploader(device_);
    ASSERT_TRUE(uploader.queueBuffer(first, 0, a.data(), 128)) << SDL_GetError();
    ASSERT_TRUE(uploader.submitAndWait()) << SDL_GetError();
    ASSERT_TRUE(uploader.queueBuffer(second, 0, b.data(), 128)) << SDL_GetError();
    ASSERT_TRUE(uploader.submitAndWait()) << SDL_GetError();
    EXPECT_EQ(downloadBuffer(device_, first, 128), a);
    EXPECT_EQ(downloadBuffer(device_, second, 128), b);
}

TEST_F(GPUUploaderWithDeviceTest, ClearDiscardsQueuedUploads) {
    GPUBuffer buffer(device_, bufferInfo(128));
    ASSERT_TRUE(buffer) << SDL_GetError();
    std::vector<std::uint8_t> const a = pattern(128, 1);
    std::vector<std::uint8_t> const b = pattern(128, 2);
    GPUUploader uploader(device_);
    ASSERT_TRUE(uploader.queueBuffer(buffer, 0, a.data(), 128)) << SDL_GetError();
    ASSERT_TRUE(uploader.submitAndWait()) << SDL_GetError();
    ASSERT_TRUE(uploader.queueBuffer(buffer, 0, b.data(), 128)) << SDL_GetError();
    uploader.clear();
    EXPECT_EQ(uploader.getPendingCount(), 0u);
    EXPECT_EQ(uploader.getTransferBufferCount(), 0u);
    ASSERT_TRUE(uploader.submitAndWait()) << SDL_GetError();
    EXPECT_EQ(downloadBuffer(device_, buffer, 128), a);
}

TEST_F(GPUUploaderWithDeviceTest, MoveKeepsPendingUploads) {
    GPUBuffer buffer(device_, bufferInfo(128));
    ASSERT_TRUE(buffer) << SDL_GetError();
    std::vector<std::uint8_t> const data = pattern(128);
    GPUUploader u(device_);
    ASSERT_TRUE(u.queueBuffer(buffer, 0, data.data(), 128)) << SDL_GetError();
    GPUUploader moved = std::move(u);
    EXPECT_EQ(moved.getPendingCount(), 1u);
    EXPECT_FALSE(u);
    EXPECT_EQ(u.getPendingCount(), 0u);
    EXPECT_EQ(u.getTransferBufferCount(), 0u);
    ASSERT_TRUE(moved.submitAndWait()) << SDL_GetError();
    EXPECT_EQ(downloadBuffer(device_, buffer, 128), data);

    // Move assignment
    std::vector<std::uint8_t> const other = pattern(128, 9);
    ASSERT_TRUE(moved.queueBuffer(buffer, 0, other.data(), 128)) << SDL_GetError();
    GPUUploader assigned;
    assigned = std::move(moved);
    EXPECT_EQ(assigned.getPendingCount(), 1u);
    EXPECT_FALSE(moved);
    EXPECT_EQ(moved.getPendingCount(), 0u);
    EXPECT_EQ(moved.getTransferBufferCount(), 0u);
    ASSERT_TRUE(assigned.submitAndWait()) << SDL_GetError();
    EXPECT_EQ(downloadBuffer(device_, buffer, 128), other);
}

TEST_F(GPUUploaderWithDeviceTest, QueueBufferErrors) {
    GPUBuffer buffer(device_, bufferInfo(64));
    ASSERT_TRUE(buffer) << SDL_GetError();
    GPUDevice other(ALL_FORMATS, false);
    ASSERT_TRUE(other) << SDL_GetError();
    GPUBuffer foreign(other, bufferInfo(64));
    ASSERT_TRUE(foreign) << SDL_GetError();
    std::vector<std::uint8_t> const data = pattern(64);
    GPUUploader uploader(device_);

    SDL_ClearError();
    EXPECT_FALSE(uploader.queueBuffer(GPUBuffer{}, 0, data.data(), 16));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'destination' is invalid");
    SDL_ClearError();
    EXPECT_FALSE(uploader.queueBuffer(foreign, 0, data.data(), 16));
    EXPECT_STREQ(SDL_GetError(), "The buffer belongs to another GPU device");
    SDL_ClearError();
    EXPECT_FALSE(uploader.queueBuffer(buffer, 0, nullptr, 16));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'data' is invalid");
    SDL_ClearError();
    EXPECT_FALSE(uploader.queueBuffer(buffer, 32, data.data(), 33));
    EXPECT_STREQ(SDL_GetError(), "The upload doesn't fit in the buffer");
    EXPECT_EQ(uploader.getPendingCount(), 0u);

    GPUUploader empty;
    SDL_ClearError();
    EXPECT_FALSE(empty.queueBuffer(buffer, 0, data.data(), 16));
    EXPECT_STREQ(SDL_GetError(), "Invalid GPU device");
    EXPECT_EQ(empty.getPendingCount(), 0u);
}

TEST_F(GPUUploaderWithDeviceTest, QueueTextureErrors) {
    GPUTexture texture(device_, textureInfo(8));
    GPUTexture array(device_, textureInfo(8, SDL_GPU_TEXTURETYPE_2D_ARRAY, 2, 1));
    GPUTexture tiny(device_, textureInfo(4));
    ASSERT_TRUE(texture && array && tiny) << SDL_GetError();
    GPUDevice other(ALL_FORMATS, false);
    ASSERT_TRUE(other) << SDL_GetError();
    GPUTexture foreign(other, textureInfo(8));
    ASSERT_TRUE(foreign) << SDL_GetError();
    SDL_GPUTextureCreateInfo realInfo = textureInfo(4);
    GPUTexture unknown(device_, SDL_CreateGPUTexture(device_.get(), &realInfo), SDL_GPUTextureCreateInfo{});
    ASSERT_TRUE(unknown) << SDL_GetError();
    SDL_GPUTextureCreateInfo fake{};
    fake.type = SDL_GPU_TEXTURETYPE_2D;
    fake.format = SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT;
    fake.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    fake.width = 65536;
    fake.height = 65536;
    fake.layer_count_or_depth = 1;
    fake.num_levels = 1;
    GPUTexture huge(device_, SDL_CreateGPUTexture(device_.get(), &realInfo), fake);
    ASSERT_TRUE(huge) << SDL_GetError();

    std::vector<std::uint8_t> const pixels = pattern(8 * 8 * 4);
    GPUUploader uploader(device_);

    SDL_ClearError();
    EXPECT_FALSE(uploader.queueTexture(GPUTexture{}, fullRegion(8), pixels.data()));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'destination' is invalid");
    SDL_ClearError();
    EXPECT_FALSE(uploader.queueTexture(foreign, fullRegion(8), pixels.data()));
    EXPECT_STREQ(SDL_GetError(), "The texture belongs to another GPU device");
    SDL_ClearError();
    EXPECT_FALSE(uploader.queueTexture(unknown, fullRegion(4), pixels.data()));
    EXPECT_STREQ(SDL_GetError(), "The texture's format is unknown");
    // A description whose format is past the last one SDL defines has no texel block size to divide by
    SDL_GPUTextureCreateInfo pastInfo = textureInfo(4);
    pastInfo.format = static_cast<SDL_GPUTextureFormat>(static_cast<int>(SDL_GPU_TEXTUREFORMAT_ASTC_12x12_FLOAT) + 1);
    GPUTexture past(device_, SDL_CreateGPUTexture(device_.get(), &realInfo), pastInfo);
    ASSERT_TRUE(past) << SDL_GetError();
    SDL_ClearError();
    EXPECT_FALSE(uploader.queueTexture(past, fullRegion(4), pixels.data()));
    EXPECT_STREQ(SDL_GetError(), "The texture's format is unknown");
    SDL_GPUTextureRegion emptyRegion = fullRegion(8);
    emptyRegion.d = 0;
    SDL_ClearError();
    EXPECT_FALSE(uploader.queueTexture(texture, emptyRegion, pixels.data()));
    EXPECT_STREQ(SDL_GetError(), "The region is empty");
    SDL_ClearError();
    EXPECT_FALSE(uploader.queueTexture(texture, fullRegion(8), nullptr));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'pixels' is invalid");

    SDL_GPUTextureRegion outside = fullRegion(8);
    outside.mip_level = 1;
    SDL_ClearError();
    EXPECT_FALSE(uploader.queueTexture(texture, outside, pixels.data()));
    EXPECT_STREQ(SDL_GetError(), "The region is outside the texture");
    outside = fullRegion(8);
    outside.x = 1;
    SDL_ClearError();
    EXPECT_FALSE(uploader.queueTexture(texture, outside, pixels.data()));
    EXPECT_STREQ(SDL_GetError(), "The region is outside the texture");
    outside = fullRegion(8);
    outside.layer = 1;
    SDL_ClearError();
    EXPECT_FALSE(uploader.queueTexture(texture, outside, pixels.data()));
    EXPECT_STREQ(SDL_GetError(), "The region is outside the texture");
    outside.layer = 2;
    SDL_ClearError();
    EXPECT_FALSE(uploader.queueTexture(array, outside, pixels.data()));
    EXPECT_STREQ(SDL_GetError(), "The region is outside the texture");

    SDL_ClearError();
    EXPECT_FALSE(uploader.queueTexture(huge, fullRegion(65536), pixels.data()));
    EXPECT_STREQ(SDL_GetError(), "The upload is too large");

    SDL_ClearError();
    EXPECT_FALSE(uploader.queueTexture(tiny, fullRegion(4), pixels.data(), 1));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'pitch' is invalid");
    EXPECT_EQ(uploader.getPendingCount(), 0u);
    EXPECT_EQ(uploader.getTransferBufferCount(), 0u);

    GPUUploader empty;
    SDL_ClearError();
    EXPECT_FALSE(empty.queueTexture(texture, fullRegion(8), pixels.data()));
    EXPECT_STREQ(SDL_GetError(), "Invalid GPU device");
}

TEST_F(GPUUploaderWithDeviceTest, RecordErrors) {
    GPUDevice other(ALL_FORMATS, false);
    ASSERT_TRUE(other) << SDL_GetError();
    GPUCommandBuffer foreign = other.acquireCommandBuffer();
    ASSERT_TRUE(foreign) << SDL_GetError();
    GPUUploader uploader(device_);
    GPUCommandBuffer none;

    SDL_ClearError();
    EXPECT_FALSE(uploader.record(none));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'commandBuffer' is invalid");
    SDL_ClearError();
    EXPECT_FALSE(uploader.record(foreign));
    EXPECT_STREQ(SDL_GetError(), "The command buffer belongs to another GPU device");
    EXPECT_TRUE(foreign.submit());
}

TEST_F(GPUUploaderWithDeviceTest, ZeroSizeQueuesNothing) {
    GPUBuffer buffer(device_, bufferInfo(64));
    ASSERT_TRUE(buffer) << SDL_GetError();
    GPUUploader uploader(device_);
    EXPECT_TRUE(uploader.queueBuffer(buffer, 0, nullptr, 0));
    EXPECT_EQ(uploader.getPendingCount(), 0u);
    EXPECT_EQ(uploader.getTransferBufferCount(), 0u);
}

TEST_F(GPUUploaderLifetime, KeepsItsDeviceAlive) {
    GPUBuffer buffer(device_, bufferInfo(128));
    ASSERT_TRUE(buffer) << SDL_GetError();
    std::vector<std::uint8_t> const data = pattern(128);
    GPUUploader uploader(device_);
    ASSERT_TRUE(uploader.queueBuffer(buffer, 0, data.data(), 128)) << SDL_GetError();
    device_.reset();
    ASSERT_TRUE(uploader.submitAndWait()) << SDL_GetError();
    GPUDevice device = buffer.getDevice();
    EXPECT_EQ(downloadBuffer(device, buffer, 128), data);
}

TEST_F(GPUUploaderLifetime, QuitWithAPendingUpload) {
    std::optional<GPUBuffer> buffer(std::in_place, device_, bufferInfo(128));
    ASSERT_TRUE(*buffer) << SDL_GetError();
    std::vector<std::uint8_t> const data = pattern(128);
    std::optional<GPUUploader> uploader(std::in_place, device_);
    ASSERT_TRUE(uploader->queueBuffer(*buffer, 0, data.data(), 128)) << SDL_GetError();
    SDL_Quit();
    EXPECT_FALSE(*uploader);
    GPUCommandBuffer none;
    SDL_ClearError();
    EXPECT_FALSE(uploader->record(none));
    EXPECT_STREQ(SDL_GetError(), "Invalid GPU device");
    SDL_ClearError();
    EXPECT_FALSE(uploader->submit());
    EXPECT_STREQ(SDL_GetError(), "Invalid GPU device");
    SDL_SetError("unchanged");
    uploader.reset();
    buffer.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}
