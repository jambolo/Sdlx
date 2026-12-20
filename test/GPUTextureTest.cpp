// Tests for GPUTexture. These run headless: they create a GPU device without a window. A machine without a usable GPU
// driver (such as a CI runner with no GPU) can't create a device, so the tests that need one are skipped there.
//
// SDL can't tell whether a GPU texture has been released, so the ownership tests check only which pointers each
// GPUTexture holds. The upload and download test checks that a texture works.

#include <Sdlx/GPUCommandBuffer.h>
#include <Sdlx/GPUDevice.h>
#include <Sdlx/GPUFence.h>
#include <Sdlx/GPUTexture.h>

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <type_traits>
#include <utility>

using Sdlx::GPUDevice;
using Sdlx::GPUTexture;

static_assert(!std::is_copy_constructible_v<GPUTexture>, "GPUTexture must not be copyable");
static_assert(!std::is_copy_assignable_v<GPUTexture>, "GPUTexture must not be copyable");
static_assert(std::is_nothrow_move_constructible_v<GPUTexture>, "GPUTexture must be nothrow movable");
static_assert(std::is_nothrow_move_assignable_v<GPUTexture>, "GPUTexture must be nothrow movable");
static_assert(std::is_nothrow_swappable_v<GPUTexture>, "GPUTexture must be nothrow swappable");
static_assert(!std::is_convertible_v<GPUTexture, bool>, "operator bool must be explicit");
static_assert(std::is_constructible_v<GPUTexture, GPUDevice const &, SDL_GPUTextureCreateInfo const &>,
              "GPUTexture must be created from a GPUDevice");
static_assert(!std::is_constructible_v<GPUTexture, SDL_GPUDevice *, SDL_GPUTextureCreateInfo const &>,
              "GPUTexture must not be created from a raw device");
static_assert(std::is_constructible_v<GPUTexture, GPUDevice const &, SDL_GPUTexture *>,
              "GPUTexture must adopt a texture with a GPUDevice");
static_assert(
    !std::is_invocable_v<decltype(&Sdlx::GPUTexture::generateMipmaps), Sdlx::GPUTexture &, SDL_GPUCommandBuffer *>,
    "Mipmaps are generated through a GPUCommandBuffer");
static_assert(!std::is_constructible_v<GPUTexture, SDL_GPUDevice *, SDL_GPUTexture *>,
              "GPUTexture must not adopt a texture with a raw device");

namespace {

constexpr Sdlx::GPUDevice::ShaderFormat ALL_FORMATS =
    Sdlx::GPUDevice::ShaderFormat::PRIVATE | Sdlx::GPUDevice::ShaderFormat::SPIRV |
    Sdlx::GPUDevice::ShaderFormat::DXBC | Sdlx::GPUDevice::ShaderFormat::DXIL | Sdlx::GPUDevice::ShaderFormat::MSL |
    Sdlx::GPUDevice::ShaderFormat::METALLIB;

constexpr std::uint32_t SIZE = 4;

// Returns the description of a small 2D RGBA texture
SDL_GPUTextureCreateInfo textureInfo(SDL_GPUTextureUsageFlags usage = SDL_GPU_TEXTUREUSAGE_SAMPLER,
                                     std::uint32_t levels = 1) {
    SDL_GPUTextureCreateInfo info{};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    info.usage = usage;
    info.width = SIZE;
    info.height = SIZE;
    info.layer_count_or_depth = 1;
    info.num_levels = levels;
    info.sample_count = SDL_GPU_SAMPLECOUNT_1;
    return info;
}

} // namespace

// These need no device.

TEST(GPUTextureTest, DefaultOwnsNothing) {
    GPUTexture t;
    EXPECT_EQ(t.get(), nullptr);
    EXPECT_FALSE(t.getDevice());
    EXPECT_FALSE(t);
    EXPECT_EQ(t.getInfo().width, 0u);
    EXPECT_EQ(t.release(), nullptr);
    t.setName("nothing"); // does nothing
}

TEST(GPUTextureTest, CreatingWithoutADeviceFails) {
    GPUDevice none;
    GPUTexture t(none, textureInfo());
    EXPECT_FALSE(t);
    EXPECT_FALSE(t.getDevice());
    EXPECT_EQ(t.getInfo().width, 0u);
}

TEST(GPUTextureTest, TakingNothingOwnsNothing) {
    GPUDevice none;
    GPUTexture t(none, nullptr, textureInfo());
    EXPECT_FALSE(t);
    EXPECT_FALSE(t.getDevice());
    EXPECT_EQ(t.getInfo().width, 0u);
}

TEST(GPUTextureTest, DestroyingNothingKeepsTheError) {
    SDL_SetError("unchanged");
    {
        GPUTexture t;
        t.reset();
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

namespace {

// Creates a device for each test, or skips the test if no driver works on this machine
class GPUTextureWithDeviceTest : public ::testing::Test {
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
    }

    // The device is destroyed before the video subsystem quits
    void TearDown() override {
        device_.reset();
        if (videoInitialized_) {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

    // Returns a new texture
    SDL_GPUTexture *newTexture() const {
        SDL_GPUTextureCreateInfo const info = textureInfo();
        return SDL_CreateGPUTexture(device_.get(), &info);
    }

    GPUDevice device_;

  private:
    bool videoInitialized_ = false;
};

} // namespace

TEST_F(GPUTextureWithDeviceTest, CreatesATexture) {
    SDL_GPUTextureCreateInfo info = textureInfo();
    info.props = SDL_CreateProperties();
    GPUTexture t(device_, info);
    SDL_DestroyProperties(info.props);
    ASSERT_TRUE(t) << SDL_GetError();
    EXPECT_EQ(t.getDevice().get(), device_.get());
    EXPECT_EQ(t.getInfo().format, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    EXPECT_EQ(t.getInfo().width, SIZE);
    EXPECT_EQ(t.getInfo().height, SIZE);
    EXPECT_EQ(t.getInfo().props, 0u); // the properties may no longer exist
}

TEST_F(GPUTextureWithDeviceTest, DeviceCreatesATexture) {
    GPUTexture t = device_.createTexture(textureInfo());
    ASSERT_TRUE(t) << SDL_GetError();
    EXPECT_EQ(t.getDevice().get(), device_.get());
    EXPECT_EQ(t.getInfo().width, SIZE);
}

TEST_F(GPUTextureWithDeviceTest, TakesOwnership) {
    SDL_GPUTexture *raw = newTexture();
    ASSERT_NE(raw, nullptr);
    GPUTexture t(device_, raw, textureInfo());
    EXPECT_EQ(t.get(), raw);
    EXPECT_EQ(t.getDevice().get(), device_.get());
    EXPECT_EQ(t.getInfo().width, SIZE);

    SDL_GPUTexture *unknown = newTexture();
    ASSERT_NE(unknown, nullptr);
    GPUTexture withoutInfo(device_, unknown);
    EXPECT_EQ(withoutInfo.getInfo().width, 0u);
}

TEST_F(GPUTextureWithDeviceTest, MoveConstructionTransfersOwnership) {
    GPUTexture a = device_.createTexture(textureInfo());
    ASSERT_TRUE(a);
    SDL_GPUTexture *raw = a.get();
    GPUTexture b(std::move(a));
    EXPECT_EQ(a.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_FALSE(a.getDevice());
    EXPECT_EQ(a.getInfo().width, 0u);
    EXPECT_EQ(b.get(), raw);
    EXPECT_EQ(b.getDevice().get(), device_.get());
    EXPECT_EQ(b.getInfo().width, SIZE);
}

TEST_F(GPUTextureWithDeviceTest, MoveAssignmentTransfersOwnership) {
    GPUTexture a = device_.createTexture(textureInfo());
    GPUTexture b = device_.createTexture(textureInfo(SDL_GPU_TEXTUREUSAGE_SAMPLER, 2));
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    SDL_GPUTexture *raw = b.get();
    a = std::move(b);
    EXPECT_EQ(a.get(), raw);
    EXPECT_EQ(a.getInfo().num_levels, 2u);
    EXPECT_EQ(b.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_FALSE(b.getDevice());
}

TEST_F(GPUTextureWithDeviceTest, SelfMoveAssignmentKeepsTheTexture) {
    GPUTexture t = device_.createTexture(textureInfo());
    ASSERT_TRUE(t);
    SDL_GPUTexture *raw = t.get();
    GPUTexture &alias = t;
    t = std::move(alias);
    EXPECT_EQ(t.get(), raw);
    EXPECT_EQ(t.getDevice().get(), device_.get());
    EXPECT_EQ(t.getInfo().width, SIZE);
}

TEST_F(GPUTextureWithDeviceTest, ReleaseGivesUpOwnership) {
    GPUTexture t = device_.createTexture(textureInfo());
    ASSERT_TRUE(t);
    GPUDevice device = t.getDevice();
    SDL_GPUTexture *raw = t.release();
    ASSERT_NE(raw, nullptr);
    EXPECT_FALSE(t);
    EXPECT_FALSE(t.getDevice());
    EXPECT_EQ(t.getInfo().width, 0u);
    SDL_ReleaseGPUTexture(device.get(), raw);
}

TEST_F(GPUTextureWithDeviceTest, Reset) {
    GPUTexture t = device_.createTexture(textureInfo());
    ASSERT_TRUE(t);
    SDL_GPUTexture *raw = newTexture();
    ASSERT_NE(raw, nullptr);
    t.reset(device_, raw, textureInfo(SDL_GPU_TEXTUREUSAGE_SAMPLER, 2));
    EXPECT_EQ(t.get(), raw);
    EXPECT_EQ(t.getInfo().num_levels, 2u);
    t.reset();
    EXPECT_FALSE(t);
    EXPECT_FALSE(t.getDevice());
    EXPECT_EQ(t.getInfo().width, 0u);
}

TEST_F(GPUTextureWithDeviceTest, ResetToTheSameTextureKeepsIt) {
    GPUTexture t = device_.createTexture(textureInfo());
    ASSERT_TRUE(t);
    SDL_GPUTexture *raw = t.get();
    t.reset(device_, raw, textureInfo());
    EXPECT_EQ(t.get(), raw);
    EXPECT_EQ(t.getDevice().get(), device_.get());
}

TEST_F(GPUTextureWithDeviceTest, SwapExchangesTextures) {
    GPUTexture a = device_.createTexture(textureInfo());
    GPUTexture b = device_.createTexture(textureInfo(SDL_GPU_TEXTUREUSAGE_SAMPLER, 2));
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    SDL_GPUTexture *first = a.get();
    SDL_GPUTexture *second = b.get();
    a.swap(b);
    EXPECT_EQ(a.get(), second);
    EXPECT_EQ(a.getInfo().num_levels, 2u);
    EXPECT_EQ(b.get(), first);
    using std::swap;
    swap(a, b);
    EXPECT_EQ(a.get(), first);
    EXPECT_EQ(a.getInfo().num_levels, 1u);
}

TEST_F(GPUTextureWithDeviceTest, SetName) {
    GPUTexture t = device_.createTexture(textureInfo());
    ASSERT_TRUE(t);
    t.setName("test texture");
}

TEST_F(GPUTextureWithDeviceTest, UploadAndDownload) {
    GPUTexture t = device_.createTexture(textureInfo());
    ASSERT_TRUE(t) << SDL_GetError();
    std::uint32_t const byteCount = SIZE * SIZE * 4;

    SDL_GPUTransferBufferCreateInfo uploadInfo{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, byteCount, 0};
    SDL_GPUTransferBuffer *upload = SDL_CreateGPUTransferBuffer(device_.get(), &uploadInfo);
    SDL_GPUTransferBufferCreateInfo downloadInfo{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, byteCount, 0};
    SDL_GPUTransferBuffer *download = SDL_CreateGPUTransferBuffer(device_.get(), &downloadInfo);
    ASSERT_NE(upload, nullptr) << SDL_GetError();
    ASSERT_NE(download, nullptr) << SDL_GetError();

    std::uint8_t pixels[byteCount];
    for (std::uint32_t i = 0; i < byteCount; ++i) {
        pixels[i] = static_cast<std::uint8_t>(i * 7);
    }
    void *mapped = SDL_MapGPUTransferBuffer(device_.get(), upload, false);
    ASSERT_NE(mapped, nullptr) << SDL_GetError();
    std::memcpy(mapped, pixels, byteCount);
    SDL_UnmapGPUTransferBuffer(device_.get(), upload);

    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(commands.get());
    SDL_GPUTextureTransferInfo source{upload, 0, SIZE, SIZE};
    SDL_GPUTextureRegion region{};
    region.texture = t.get();
    region.w = SIZE;
    region.h = SIZE;
    region.d = 1;
    SDL_UploadToGPUTexture(pass, &source, &region, false);
    SDL_GPUTextureTransferInfo destination{download, 0, SIZE, SIZE};
    SDL_DownloadFromGPUTexture(pass, &region, &destination);
    SDL_EndGPUCopyPass(pass);
    Sdlx::GPUFence fence = commands.submitAndAcquireFence();
    ASSERT_TRUE(fence) << SDL_GetError();
    EXPECT_TRUE(fence.wait());

    mapped = SDL_MapGPUTransferBuffer(device_.get(), download, false);
    ASSERT_NE(mapped, nullptr) << SDL_GetError();
    EXPECT_EQ(std::memcmp(mapped, pixels, byteCount), 0);
    SDL_UnmapGPUTransferBuffer(device_.get(), download);

    SDL_ReleaseGPUTransferBuffer(device_.get(), upload);
    SDL_ReleaseGPUTransferBuffer(device_.get(), download);
}

TEST_F(GPUTextureWithDeviceTest, GenerateMipmaps) {
    GPUTexture t =
        device_.createTexture(textureInfo(SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, 3));
    ASSERT_TRUE(t) << SDL_GetError();
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    t.generateMipmaps(commands);
    EXPECT_TRUE(commands.submit());
    EXPECT_TRUE(device_.waitForIdle());
}

namespace {

// Creates a device for each test, with the video subsystem taken by the device itself
class GPUResourceLifetime : public ::testing::Test {
  protected:
    void SetUp() override {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        device_ = GPUDevice(ALL_FORMATS, false);
        if (!device_) {
            GTEST_SKIP() << "The GPU device could not be created: " << SDL_GetError();
        }
    }

    // Each test ends with SDL fully quit, so the executable also passes as one process
    void TearDown() override {
        device_.reset();
        SDL_Quit();
    }

    GPUDevice device_;
};

} // namespace

TEST_F(GPUResourceLifetime, TextureKeepsItsDeviceAlive) {
    GPUTexture v(device_, textureInfo());
    ASSERT_TRUE(v) << SDL_GetError();
    GPUDevice observer = GPUDevice::borrow(device_.get());
    device_.reset();
    EXPECT_TRUE(observer);
    EXPECT_TRUE(v);
    EXPECT_EQ(v.getDevice().get(), observer.get());
    v.reset();
    EXPECT_FALSE(observer);
}

TEST_F(GPUResourceLifetime, TextureIsEmptyAfterQuit) {
    GPUTexture v(device_, textureInfo());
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

TEST_F(GPUResourceLifetime, TextureGetDeviceSharesTheDevice) {
    GPUTexture v(device_, textureInfo());
    ASSERT_TRUE(v) << SDL_GetError();
    GPUDevice d = v.getDevice();
    EXPECT_EQ(d.get(), device_.get());
    EXPECT_TRUE(d.owns());
    GPUTexture empty;
    EXPECT_FALSE(empty.getDevice());
}

TEST(GPUTextureFormatTest, TexelBlockSizes) {
    EXPECT_EQ(GPUTexture::getFormatTexelBlockSize(Sdlx::GPUTextureFormat::R8G8B8A8_UNORM), 4u);
    EXPECT_EQ(GPUTexture::getFormatTexelBlockSize(Sdlx::GPUTextureFormat::D16_UNORM), 2u);
    EXPECT_EQ(GPUTexture::getFormatTexelBlockSize(Sdlx::GPUTextureFormat::BC1_RGBA_UNORM), 8u);
    EXPECT_EQ(GPUTexture::getFormatTexelBlockSize(Sdlx::GPUTextureFormat::R32G32B32A32_FLOAT), 16u);
    EXPECT_EQ(GPUTexture::getFormatTexelBlockSize(Sdlx::GPUTextureFormat::ASTC_12X12_FLOAT), 16u);
}

TEST(GPUTextureFormatTest, CalculatesSizes) {
    EXPECT_EQ(GPUTexture::calculateFormatSize(Sdlx::GPUTextureFormat::R8G8B8A8_UNORM, 4, 2, 1), 32u);
    EXPECT_EQ(GPUTexture::calculateFormatSize(Sdlx::GPUTextureFormat::BC1_RGBA_UNORM, 8, 8, 1), 32u);
    EXPECT_EQ(GPUTexture::calculateFormatSize(Sdlx::GPUTextureFormat::BC1_RGBA_UNORM, 5, 5, 1), 32u);
    EXPECT_EQ(GPUTexture::calculateFormatSize(Sdlx::GPUTextureFormat::BC1_RGBA_UNORM, 8, 8, 3), 96u);
}

TEST(GPUTextureFormatTest, ConvertsPixelFormats) {
    EXPECT_EQ(GPUTexture::getFormatFromPixelFormat(SDL_PIXELFORMAT_RGBA32), Sdlx::GPUTextureFormat::R8G8B8A8_UNORM);
    EXPECT_EQ(GPUTexture::getFormatFromPixelFormat(SDL_PIXELFORMAT_RGBX32), Sdlx::GPUTextureFormat::R8G8B8A8_UNORM);
    EXPECT_EQ(GPUTexture::getFormatFromPixelFormat(SDL_PIXELFORMAT_BGRA32), Sdlx::GPUTextureFormat::B8G8R8A8_UNORM);
    EXPECT_EQ(GPUTexture::getFormatFromPixelFormat(SDL_PIXELFORMAT_INDEX8), Sdlx::GPUTextureFormat::INVALID);
    EXPECT_EQ(GPUTexture::getPixelFormatFromFormat(Sdlx::GPUTextureFormat::R8G8B8A8_UNORM), SDL_PIXELFORMAT_RGBA32);
    EXPECT_EQ(GPUTexture::getPixelFormatFromFormat(Sdlx::GPUTextureFormat::D16_UNORM), SDL_PIXELFORMAT_UNKNOWN);
}

TEST(GPUTextureFormatTest, RefusesAnInvalidFormat) {
    auto const past =
        static_cast<Sdlx::GPUTextureFormat>(static_cast<int>(Sdlx::GPUTextureFormat::ASTC_12X12_FLOAT) + 1);
    SDL_ClearError();
    EXPECT_EQ(GPUTexture::getFormatTexelBlockSize(Sdlx::GPUTextureFormat::INVALID), 0u);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'format' is invalid");
    SDL_ClearError();
    EXPECT_EQ(GPUTexture::getFormatTexelBlockSize(past), 0u);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'format' is invalid");
    SDL_ClearError();
    EXPECT_EQ(GPUTexture::calculateFormatSize(Sdlx::GPUTextureFormat::INVALID, 4, 4, 1), 0u);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'format' is invalid");
}
