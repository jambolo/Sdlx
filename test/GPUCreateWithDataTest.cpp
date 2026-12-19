// Tests for GPUBuffer::createWithData and GPUTexture::createFromSurface. The device tests run headless: they create a
// buffer or texture from data, download it, and compare the bytes.

#include <Sdlx/GPUBuffer.h>
#include <Sdlx/GPUCommandBuffer.h>
#include <Sdlx/GPUCopyPass.h>
#include <Sdlx/GPUDevice.h>
#include <Sdlx/GPUFence.h>
#include <Sdlx/GPUTexture.h>
#include <Sdlx/GPUTransferBuffer.h>
#include <Sdlx/Surface.h>

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <vector>

using Sdlx::GPUBuffer;
using Sdlx::GPUDevice;
using Sdlx::GPUTexture;
using Sdlx::GPUTransferBuffer;
using Sdlx::Surface;

namespace {

constexpr Sdlx::GPUDevice::ShaderFormat ALL_FORMATS =
    Sdlx::GPUDevice::ShaderFormat::PRIVATE | Sdlx::GPUDevice::ShaderFormat::SPIRV |
    Sdlx::GPUDevice::ShaderFormat::DXBC | Sdlx::GPUDevice::ShaderFormat::DXIL | Sdlx::GPUDevice::ShaderFormat::MSL |
    Sdlx::GPUDevice::ShaderFormat::METALLIB;

} // namespace

// These need no device.

TEST(GPUCreateWithDataTest, CreateWithDataNeedsADevice) {
    std::uint8_t const bytes[16] = {};
    SDL_ClearError();
    GPUBuffer buffer = GPUBuffer::createWithData(GPUDevice{}, Sdlx::GPUBuffer::UsageFlags::VERTEX, bytes, 16);
    EXPECT_FALSE(buffer);
    EXPECT_STREQ(SDL_GetError(), "Invalid GPU device");
}

TEST(GPUCreateWithDataTest, CreateFromSurfaceNeedsADevice) {
    Surface surface(4, 4, SDL_PIXELFORMAT_RGBA32);
    SDL_ClearError();
    GPUTexture texture = GPUTexture::createFromSurface(GPUDevice{}, surface);
    EXPECT_FALSE(texture);
    EXPECT_STREQ(SDL_GetError(), "Invalid GPU device");
}

namespace {

class GPUCreateWithDataWithDeviceTest : public ::testing::Test {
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

    void TearDown() override {
        buffer_.reset();
        texture_.reset();
        device_.reset();
        if (videoInitialized_) {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

    // Downloads a whole buffer
    std::vector<std::uint8_t> downloadBuffer(GPUBuffer const &buffer, std::uint32_t size) {
        std::vector<std::uint8_t> bytes;
        GPUTransferBuffer transfer(device_,
                                   SDL_GPUTransferBufferCreateInfo{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, size, 0});
        Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
        if (!transfer || !commands) {
            ADD_FAILURE() << SDL_GetError();
            return bytes;
        }
        {
            Sdlx::GPUCopyPass pass(commands);
            if (!pass || !pass.downloadFromBuffer(buffer, 0, size, transfer, 0)) {
                ADD_FAILURE() << SDL_GetError();
                return bytes;
            }
        }
        return finish(commands, transfer, size);
    }

    // Downloads one mip level of a texture, tightly packed (4 bytes per texel)
    std::vector<std::uint8_t> downloadTexture(GPUTexture const &texture, std::uint32_t level, std::uint32_t w,
                                              std::uint32_t h) {
        std::vector<std::uint8_t> bytes;
        std::uint32_t const size = w * h * 4;
        GPUTransferBuffer transfer(device_,
                                   SDL_GPUTransferBufferCreateInfo{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, size, 0});
        Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
        if (!transfer || !commands) {
            ADD_FAILURE() << SDL_GetError();
            return bytes;
        }
        {
            Sdlx::GPUCopyPass pass(commands);
            SDL_GPUTextureRegion const region{texture.get(), level, 0, 0, 0, 0, w, h, 1};
            SDL_GPUTextureTransferInfo const layout{transfer.get(), 0, w, h};
            if (!pass || !pass.downloadFromTexture(texture, region, transfer, layout)) {
                ADD_FAILURE() << SDL_GetError();
                return bytes;
            }
        }
        return finish(commands, transfer, size);
    }

    static std::vector<std::uint8_t> finish(Sdlx::GPUCommandBuffer &commands, GPUTransferBuffer &transfer,
                                            std::uint32_t size) {
        std::vector<std::uint8_t> bytes;
        Sdlx::GPUFence fence = commands.submitAndAcquireFence();
        if (!fence) {
            ADD_FAILURE() << SDL_GetError();
            return bytes;
        }
        EXPECT_TRUE(fence.wait());
        auto map = transfer.map(false);
        if (!map) {
            ADD_FAILURE() << SDL_GetError();
            return bytes;
        }
        std::uint8_t const *data = static_cast<std::uint8_t const *>(map.data());
        bytes.assign(data, data + size);
        return bytes;
    }

    // Returns the packed rows of a 4-byte-per-pixel surface
    static std::vector<std::uint8_t> packedRows(Surface const &surface) {
        int const w = surface.get()->w;
        int const h = surface.get()->h;
        std::vector<std::uint8_t> rows;
        for (int y = 0; y < h; ++y) {
            std::uint8_t const *row = static_cast<std::uint8_t const *>(surface.get()->pixels) +
                                      static_cast<size_t>(y) * static_cast<size_t>(surface.get()->pitch);
            rows.insert(rows.end(), row, row + w * 4);
        }
        return rows;
    }

    // Fills a 4-byte-per-pixel surface with a pattern, row by row
    static void fillPattern(Surface &surface) {
        int const w = surface.get()->w;
        int const h = surface.get()->h;
        for (int y = 0; y < h; ++y) {
            std::uint8_t *row = static_cast<std::uint8_t *>(surface.get()->pixels) +
                                static_cast<size_t>(y) * static_cast<size_t>(surface.get()->pitch);
            for (int i = 0; i < w * 4; ++i) {
                row[i] = static_cast<std::uint8_t>((y * w * 4 + i) * 7 + 1);
            }
        }
    }

    GPUDevice device_;
    GPUBuffer buffer_;
    GPUTexture texture_;
    bool videoInitialized_ = false;
};

} // namespace

TEST_F(GPUCreateWithDataWithDeviceTest, CreatesABufferWithData) {
    std::vector<std::uint8_t> data(256);
    for (size_t i = 0; i < data.size(); ++i) {
        data[i] = static_cast<std::uint8_t>(i * 3 + 5);
    }
    buffer_ = GPUBuffer::createWithData(device_, Sdlx::GPUBuffer::UsageFlags::VERTEX, data.data(), 256);
    ASSERT_TRUE(buffer_) << SDL_GetError();
    EXPECT_EQ(buffer_.getInfo().size, 256u);
    EXPECT_EQ(buffer_.getInfo().usage, SDL_GPU_BUFFERUSAGE_VERTEX);
    EXPECT_EQ(downloadBuffer(buffer_, 256), data);
}

TEST_F(GPUCreateWithDataWithDeviceTest, CreateWithDataRefusesNullData) {
    SDL_ClearError();
    buffer_ = GPUBuffer::createWithData(device_, Sdlx::GPUBuffer::UsageFlags::VERTEX, nullptr, 16);
    EXPECT_FALSE(buffer_);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'data' is invalid");
}

TEST_F(GPUCreateWithDataWithDeviceTest, CreateWithDataRefusesSizeZero) {
    std::uint8_t const bytes[16] = {};
    SDL_ClearError();
    buffer_ = GPUBuffer::createWithData(device_, Sdlx::GPUBuffer::UsageFlags::VERTEX, bytes, 0);
    EXPECT_FALSE(buffer_);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'size' is invalid");
}

TEST_F(GPUCreateWithDataWithDeviceTest, CreatesATextureFromAnRGBA32Surface) {
    Surface surface(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(surface) << SDL_GetError();
    fillPattern(surface);
    texture_ = GPUTexture::createFromSurface(device_, surface);
    ASSERT_TRUE(texture_) << SDL_GetError();
    SDL_GPUTextureCreateInfo const &info = texture_.getInfo();
    EXPECT_EQ(info.type, SDL_GPU_TEXTURETYPE_2D);
    EXPECT_EQ(info.format, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    EXPECT_EQ(info.width, 8u);
    EXPECT_EQ(info.height, 8u);
    EXPECT_EQ(info.layer_count_or_depth, 1u);
    EXPECT_EQ(info.num_levels, 1u);
    EXPECT_EQ(info.usage, SDL_GPU_TEXTUREUSAGE_SAMPLER);
    EXPECT_EQ(downloadTexture(texture_, 0, 8, 8), packedRows(surface));
}

TEST_F(GPUCreateWithDataWithDeviceTest, DefaultFormatOfABGRA32Surface) {
    Surface surface(4, 4, SDL_PIXELFORMAT_BGRA32);
    ASSERT_TRUE(surface) << SDL_GetError();
    fillPattern(surface);
    texture_ = GPUTexture::createFromSurface(device_, surface);
    ASSERT_TRUE(texture_) << SDL_GetError();
    bool const supported = device_.textureSupportsFormat(
        Sdlx::GPUTextureFormat::B8G8R8A8_UNORM, Sdlx::GPUTextureType::T2D, Sdlx::GPUTextureUsageFlags::SAMPLER);
    EXPECT_EQ(texture_.getInfo().format,
              supported ? SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM : SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
}

TEST_F(GPUCreateWithDataWithDeviceTest, ConvertsToAnExplicitFormat) {
    Surface surface(4, 4, SDL_PIXELFORMAT_ARGB8888);
    ASSERT_TRUE(surface) << SDL_GetError();
    std::uint32_t const color = SDL_MapSurfaceRGBA(surface.get(), 10, 20, 30, 255);
    ASSERT_TRUE(surface.fillRect(nullptr, color)) << SDL_GetError();
    texture_ = GPUTexture::createFromSurface(device_, surface, Sdlx::GPUTextureFormat::R8G8B8A8_UNORM);
    ASSERT_TRUE(texture_) << SDL_GetError();
    EXPECT_EQ(texture_.getInfo().format, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    std::vector<std::uint8_t> const bytes = downloadTexture(texture_, 0, 4, 4);
    ASSERT_EQ(bytes.size(), 64u);
    for (size_t i = 0; i < bytes.size(); i += 4) {
        EXPECT_EQ(bytes[i], 10);
        EXPECT_EQ(bytes[i + 1], 20);
        EXPECT_EQ(bytes[i + 2], 30);
        EXPECT_EQ(bytes[i + 3], 255);
    }
}

TEST_F(GPUCreateWithDataWithDeviceTest, PaddedPitchUploadsOnlyRowBytes) {
    int const pitch = 4 * 4 + 8;
    std::vector<std::uint8_t> buffer(static_cast<size_t>(pitch) * 4, 0xEE);
    std::vector<std::uint8_t> packed;
    for (int y = 0; y < 4; ++y) {
        for (int i = 0; i < 16; ++i) {
            std::uint8_t const value = static_cast<std::uint8_t>(y * 16 + i + 1);
            buffer[static_cast<size_t>(y * pitch + i)] = value;
            packed.push_back(value);
        }
    }
    Surface surface(4, 4, SDL_PIXELFORMAT_RGBA32, buffer.data(), pitch);
    ASSERT_TRUE(surface) << SDL_GetError();
    texture_ = GPUTexture::createFromSurface(device_, surface);
    ASSERT_TRUE(texture_) << SDL_GetError();
    EXPECT_EQ(downloadTexture(texture_, 0, 4, 4), packed);
}

TEST_F(GPUCreateWithDataWithDeviceTest, GeneratesMipmaps) {
    Surface surface(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(surface) << SDL_GetError();
    ASSERT_TRUE(surface.fillRect(nullptr, SDL_MapSurfaceRGBA(surface.get(), 200, 100, 50, 255))) << SDL_GetError();
    texture_ = GPUTexture::createFromSurface(device_, surface, Sdlx::GPUTextureFormat::INVALID,
                                             Sdlx::GPUTextureUsageFlags::SAMPLER, true);
    ASSERT_TRUE(texture_) << SDL_GetError();
    EXPECT_EQ(texture_.getInfo().num_levels, 4u);
    EXPECT_NE(texture_.getInfo().usage & SDL_GPU_TEXTUREUSAGE_SAMPLER, 0u);
    EXPECT_NE(texture_.getInfo().usage & SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, 0u);
    std::uint32_t const sizes[2][2] = {{3, 1}, {1, 4}};
    for (auto const &s : sizes) {
        std::vector<std::uint8_t> const bytes = downloadTexture(texture_, s[0], s[1], s[1]);
        ASSERT_EQ(bytes.size(), static_cast<size_t>(s[1] * s[1] * 4));
        for (size_t i = 0; i < bytes.size(); i += 4) {
            EXPECT_EQ(bytes[i], 200);
            EXPECT_EQ(bytes[i + 1], 100);
            EXPECT_EQ(bytes[i + 2], 50);
            EXPECT_EQ(bytes[i + 3], 255);
        }
    }
}

TEST_F(GPUCreateWithDataWithDeviceTest, RefusesAFormatWithoutAPixelFormat) {
    Surface surface(4, 4, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(surface) << SDL_GetError();
    SDL_ClearError();
    texture_ = GPUTexture::createFromSurface(device_, surface, Sdlx::GPUTextureFormat::D16_UNORM);
    EXPECT_FALSE(texture_);
    EXPECT_STREQ(SDL_GetError(), "The texture format has no matching pixel format");
}

TEST_F(GPUCreateWithDataWithDeviceTest, RefusesAnEmptySurface) {
    SDL_ClearError();
    texture_ = GPUTexture::createFromSurface(device_, Surface{});
    EXPECT_FALSE(texture_);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'surface' is invalid");
}
