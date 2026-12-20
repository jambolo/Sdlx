// Tests for GPUCopyPass, the RAII copy pass. These run headless: they create a GPU device without a window, move data
// through buffers and textures, download it, and check it. They need no shaders, so they run on any GPU driver. A
// machine without a usable GPU driver (such as a CI runner with no GPU) can't create a device, so the tests that need
// one are skipped there.

#include <Sdlx/GPUBuffer.h>
#include <Sdlx/GPUCommandBuffer.h>
#include <Sdlx/GPUCopyPass.h>
#include <Sdlx/GPUDevice.h>
#include <Sdlx/GPUFence.h>
#include <Sdlx/GPUTexture.h>
#include <Sdlx/GPUTransferBuffer.h>

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <type_traits>
#include <utility>
#include <vector>

using Sdlx::GPUBuffer;
using Sdlx::GPUCopyPass;
using Sdlx::GPUDevice;
using Sdlx::GPUTexture;
using Sdlx::GPUTransferBuffer;

static_assert(!std::is_copy_constructible_v<GPUCopyPass>, "GPUCopyPass must not be copyable");
static_assert(!std::is_copy_assignable_v<GPUCopyPass>, "GPUCopyPass must not be copyable");
static_assert(std::is_nothrow_move_constructible_v<GPUCopyPass>, "GPUCopyPass must be nothrow movable");
static_assert(std::is_nothrow_move_assignable_v<GPUCopyPass>, "GPUCopyPass must be nothrow movable");
static_assert(std::is_nothrow_swappable_v<GPUCopyPass>, "GPUCopyPass must be nothrow swappable");
static_assert(!std::is_convertible_v<SDL_GPUCopyPass *, GPUCopyPass>, "Taking over a pass must be explicit");
static_assert(!std::is_convertible_v<SDL_GPUCommandBuffer *, GPUCopyPass>, "Beginning a pass must be explicit");
static_assert(!std::is_convertible_v<GPUCopyPass, bool>, "operator bool must be explicit");
static_assert(std::is_constructible_v<GPUCopyPass, Sdlx::GPUCommandBuffer &>,
              "A copy pass is begun from a GPUCommandBuffer");
static_assert(!std::is_constructible_v<GPUCopyPass, SDL_GPUCommandBuffer *>,
              "A copy pass is not begun from a raw command buffer");
static_assert(!std::is_constructible_v<GPUCopyPass, Sdlx::GPUCommandBuffer>,
              "A copy pass is not begun from a temporary buffer");

namespace {

constexpr Sdlx::GPUDevice::ShaderFormat ALL_FORMATS =
    Sdlx::GPUDevice::ShaderFormat::PRIVATE | Sdlx::GPUDevice::ShaderFormat::SPIRV |
    Sdlx::GPUDevice::ShaderFormat::DXBC | Sdlx::GPUDevice::ShaderFormat::DXIL | Sdlx::GPUDevice::ShaderFormat::MSL |
    Sdlx::GPUDevice::ShaderFormat::METALLIB;

constexpr std::uint32_t SIZE = 4;                     // The width and height of the textures
constexpr std::uint32_t BYTE_COUNT = SIZE * SIZE * 4; // The size of the buffers, and of an RGBA texture's data

} // namespace

// These need no device.

TEST(GPUCopyPassTest, DefaultHoldsNothing) {
    GPUCopyPass p;
    EXPECT_EQ(p.get(), nullptr);
    EXPECT_FALSE(p);
    EXPECT_EQ(p.release(), nullptr);
    p.end(); // does nothing
}

TEST(GPUCopyPassTest, BeginningWithoutACommandBufferFails) {
    Sdlx::GPUCommandBuffer none;
    GPUCopyPass p(none);
    EXPECT_FALSE(p);
}

TEST(GPUCopyPassTest, EndingNothingKeepsTheError) {
    SDL_SetError("unchanged");
    {
        GPUCopyPass p;
        p.reset();
        p.end();
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

namespace {

// Creates a device, two buffers, two textures and the transfer buffers for each test, or skips the test if no driver
// works on this machine
class GPUCopyPassWithDeviceTest : public ::testing::Test {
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

        upload_ = device_.createTransferBuffer(
            SDL_GPUTransferBufferCreateInfo{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, BYTE_COUNT, 0});
        download_ = device_.createTransferBuffer(
            SDL_GPUTransferBufferCreateInfo{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, BYTE_COUNT, 0});
        SDL_GPUBufferCreateInfo const bufferInfo{SDL_GPU_BUFFERUSAGE_VERTEX, BYTE_COUNT, 0};
        bufferA_ = device_.createBuffer(bufferInfo);
        bufferB_ = device_.createBuffer(bufferInfo);
        SDL_GPUTextureCreateInfo textureInfo{};
        textureInfo.type = SDL_GPU_TEXTURETYPE_2D;
        textureInfo.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        textureInfo.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
        textureInfo.width = SIZE;
        textureInfo.height = SIZE;
        textureInfo.layer_count_or_depth = 1;
        textureInfo.num_levels = 1;
        textureA_ = device_.createTexture(textureInfo);
        textureB_ = device_.createTexture(textureInfo);
        ASSERT_TRUE(upload_ && download_ && bufferA_ && bufferB_ && textureA_ && textureB_) << SDL_GetError();

        // The test data, written to the upload transfer buffer
        data_.resize(BYTE_COUNT);
        for (std::uint32_t i = 0; i < BYTE_COUNT; ++i) {
            data_[i] = static_cast<std::uint8_t>(i * 5 + 3);
        }
        auto map = upload_.map(false);
        ASSERT_TRUE(map) << SDL_GetError();
        std::memcpy(map.data(), data_.data(), BYTE_COUNT);
    }

    // Everything the device created is released before it, and the device before the video subsystem quits
    void TearDown() override {
        textureB_.reset();
        textureA_.reset();
        bufferB_.reset();
        bufferA_.reset();
        download_.reset();
        upload_.reset();
        device_.reset();
        if (videoInitialized_) {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

    // Returns a region covering a whole buffer
    static SDL_GPUBufferRegion wholeBuffer(GPUBuffer const &buffer) {
        return SDL_GPUBufferRegion{buffer.get(), 0, BYTE_COUNT};
    }

    // Returns a region covering a whole texture
    static SDL_GPUTextureRegion wholeTexture(GPUTexture const &texture) {
        SDL_GPUTextureRegion region{};
        region.texture = texture.get();
        region.w = SIZE;
        region.h = SIZE;
        region.d = 1;
        return region;
    }

    // Returns the layout of a whole texture's data in a transfer buffer
    static SDL_GPUTextureTransferInfo textureData(GPUTransferBuffer const &transferBuffer) {
        return SDL_GPUTextureTransferInfo{transferBuffer.get(), 0, SIZE, SIZE};
    }

    // Submits the command buffer, waits for it, and returns the contents of the download transfer buffer. Any pass
    // must have ended.
    std::vector<std::uint8_t> finish(Sdlx::GPUCommandBuffer &commands) {
        std::vector<std::uint8_t> bytes;
        Sdlx::GPUFence fence = commands.submitAndAcquireFence();
        if (!fence) {
            ADD_FAILURE() << SDL_GetError();
            return bytes;
        }
        EXPECT_TRUE(fence.wait());
        auto map = download_.map(false);
        if (!map) {
            ADD_FAILURE() << SDL_GetError();
            return bytes;
        }
        std::uint8_t const *data = static_cast<std::uint8_t const *>(map.data());
        bytes.assign(data, data + BYTE_COUNT);
        return bytes;
    }

    GPUDevice device_;
    GPUTransferBuffer upload_;   // Holds the test data
    GPUTransferBuffer download_; // Receives the downloads
    GPUBuffer bufferA_;
    GPUBuffer bufferB_;
    GPUTexture textureA_;
    GPUTexture textureB_;
    std::vector<std::uint8_t> data_; // The test data

  private:
    bool videoInitialized_ = false;
};

} // namespace

TEST_F(GPUCopyPassWithDeviceTest, UploadsAndDownloadsABuffer) {
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    {
        GPUCopyPass pass(commands);
        ASSERT_TRUE(pass) << SDL_GetError();
        pass.uploadToBuffer(SDL_GPUTransferBufferLocation{upload_.get(), 0}, wholeBuffer(bufferA_), false);
        pass.downloadFromBuffer(wholeBuffer(bufferA_), SDL_GPUTransferBufferLocation{download_.get(), 0});
    } // ended by the destructor
    EXPECT_EQ(finish(commands), data_);
}

TEST_F(GPUCopyPassWithDeviceTest, CopiesABuffer) {
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    {
        GPUCopyPass pass(commands);
        ASSERT_TRUE(pass) << SDL_GetError();
        pass.uploadToBuffer(SDL_GPUTransferBufferLocation{upload_.get(), 0}, wholeBuffer(bufferA_), false);
        pass.copyBufferToBuffer(SDL_GPUBufferLocation{bufferA_.get(), 0}, SDL_GPUBufferLocation{bufferB_.get(), 0},
                                BYTE_COUNT, false);
        pass.downloadFromBuffer(wholeBuffer(bufferB_), SDL_GPUTransferBufferLocation{download_.get(), 0});
    }
    EXPECT_EQ(finish(commands), data_);
}

TEST_F(GPUCopyPassWithDeviceTest, UploadsAndDownloadsATexture) {
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    {
        GPUCopyPass pass(commands);
        ASSERT_TRUE(pass) << SDL_GetError();
        pass.uploadToTexture(textureData(upload_), wholeTexture(textureA_), false);
        pass.downloadFromTexture(wholeTexture(textureA_), textureData(download_));
    }
    EXPECT_EQ(finish(commands), data_);
}

TEST_F(GPUCopyPassWithDeviceTest, UploadsAndDownloadsWithWrappers) {
    {
        Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
        ASSERT_TRUE(commands) << SDL_GetError();
        {
            GPUCopyPass pass(commands);
            ASSERT_TRUE(pass) << SDL_GetError();
            EXPECT_TRUE(pass.uploadToBuffer(upload_, 0, bufferA_, 0, BYTE_COUNT, false));
            EXPECT_TRUE(pass.downloadFromBuffer(bufferA_, 0, BYTE_COUNT, download_, 0));
        }
        EXPECT_EQ(finish(commands), data_);
    }
    Sdlx::GPUCommandBuffer commands2 = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands2) << SDL_GetError();
    {
        GPUCopyPass pass(commands2);
        ASSERT_TRUE(pass) << SDL_GetError();
        SDL_GPUTextureTransferInfo const layout{nullptr, 0, SIZE, SIZE};
        SDL_GPUTextureRegion region = wholeTexture(textureA_);
        region.texture = nullptr;
        EXPECT_TRUE(pass.uploadToTexture(upload_, layout, textureA_, region, false));
        EXPECT_TRUE(pass.downloadFromTexture(textureA_, region, download_, layout));
    }
    EXPECT_EQ(finish(commands2), data_);
}

TEST_F(GPUCopyPassWithDeviceTest, WrapperOverloadsRefuseEmptyWrappers) {
    GPUTransferBuffer noTransfer;
    GPUBuffer noBuffer;
    GPUTexture noTexture;
    SDL_GPUTextureTransferInfo const layout{nullptr, 0, SIZE, SIZE};
    SDL_GPUTextureRegion region = wholeTexture(textureA_);
    region.texture = nullptr;
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    GPUCopyPass pass(commands);
    ASSERT_TRUE(pass) << SDL_GetError();
    EXPECT_FALSE(pass.uploadToBuffer(noTransfer, 0, bufferA_, 0, BYTE_COUNT, false));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'source' is invalid");
    EXPECT_FALSE(pass.uploadToBuffer(upload_, 0, noBuffer, 0, BYTE_COUNT, false));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'destination' is invalid");
    EXPECT_FALSE(pass.downloadFromTexture(noTexture, region, download_, layout));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'source' is invalid");
    pass.end();
    EXPECT_FALSE(pass.uploadToBuffer(upload_, 0, bufferA_, 0, BYTE_COUNT, false));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'copy_pass' is invalid");
}

TEST_F(GPUCopyPassWithDeviceTest, CopiesATexture) {
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    {
        GPUCopyPass pass(commands);
        ASSERT_TRUE(pass) << SDL_GetError();
        pass.uploadToTexture(textureData(upload_), wholeTexture(textureA_), false);
        SDL_GPUTextureLocation source{};
        source.texture = textureA_.get();
        SDL_GPUTextureLocation destination{};
        destination.texture = textureB_.get();
        pass.copyTextureToTexture(source, destination, SIZE, SIZE, 1, false);
        pass.downloadFromTexture(wholeTexture(textureB_), textureData(download_));
    }
    EXPECT_EQ(finish(commands), data_);
}

TEST_F(GPUCopyPassWithDeviceTest, EndLetsAnotherPassBegin) {
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    GPUCopyPass first(commands);
    ASSERT_TRUE(first) << SDL_GetError();
    first.uploadToBuffer(SDL_GPUTransferBufferLocation{upload_.get(), 0}, wholeBuffer(bufferA_), false);
    first.end();
    EXPECT_FALSE(first);

    GPUCopyPass second(commands);
    ASSERT_TRUE(second) << SDL_GetError();
    second.downloadFromBuffer(wholeBuffer(bufferA_), SDL_GPUTransferBufferLocation{download_.get(), 0});
    second.end();
    EXPECT_EQ(finish(commands), data_);
}

TEST_F(GPUCopyPassWithDeviceTest, MoveConstructionTransfersTheDutyToEnd) {
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    {
        GPUCopyPass a(commands);
        ASSERT_TRUE(a) << SDL_GetError();
        SDL_GPUCopyPass *raw = a.get();
        GPUCopyPass b(std::move(a));
        EXPECT_EQ(a.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        EXPECT_EQ(b.get(), raw);
        b.uploadToBuffer(SDL_GPUTransferBufferLocation{upload_.get(), 0}, wholeBuffer(bufferA_), false);
        b.downloadFromBuffer(wholeBuffer(bufferA_), SDL_GPUTransferBufferLocation{download_.get(), 0});
    }
    EXPECT_EQ(finish(commands), data_);
}

TEST_F(GPUCopyPassWithDeviceTest, MoveAssignmentTransfersTheDutyToEnd) {
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    {
        GPUCopyPass b;
        GPUCopyPass a(commands);
        ASSERT_TRUE(a) << SDL_GetError();
        SDL_GPUCopyPass *raw = a.get();
        b = std::move(a);
        EXPECT_EQ(a.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        EXPECT_EQ(b.get(), raw);
        GPUCopyPass &alias = b;
        b = std::move(alias);
        EXPECT_EQ(b.get(), raw);
        b.uploadToBuffer(SDL_GPUTransferBufferLocation{upload_.get(), 0}, wholeBuffer(bufferA_), false);
        b.downloadFromBuffer(wholeBuffer(bufferA_), SDL_GPUTransferBufferLocation{download_.get(), 0});
    }
    EXPECT_EQ(finish(commands), data_);
}

TEST_F(GPUCopyPassWithDeviceTest, ReleaseGivesUpTheDutyToEnd) {
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUCopyPass *raw = nullptr;
    {
        GPUCopyPass pass(commands);
        ASSERT_TRUE(pass) << SDL_GetError();
        pass.uploadToBuffer(SDL_GPUTransferBufferLocation{upload_.get(), 0}, wholeBuffer(bufferA_), false);
        pass.downloadFromBuffer(wholeBuffer(bufferA_), SDL_GPUTransferBufferLocation{download_.get(), 0});
        raw = pass.release();
        EXPECT_FALSE(pass);
    }
    ASSERT_NE(raw, nullptr);
    SDL_EndGPUCopyPass(raw);
    EXPECT_EQ(finish(commands), data_);
}

TEST_F(GPUCopyPassWithDeviceTest, TakesOverAPass) {
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    {
        GPUCopyPass pass;
        SDL_GPUCopyPass *raw = SDL_BeginGPUCopyPass(commands.get());
        ASSERT_NE(raw, nullptr) << SDL_GetError();
        pass.reset(raw);
        EXPECT_EQ(pass.get(), raw);
        pass.reset(raw); // the same pass: nothing happens
        EXPECT_EQ(pass.get(), raw);
        pass.uploadToBuffer(SDL_GPUTransferBufferLocation{upload_.get(), 0}, wholeBuffer(bufferA_), false);
        pass.downloadFromBuffer(wholeBuffer(bufferA_), SDL_GPUTransferBufferLocation{download_.get(), 0});
    }
    EXPECT_EQ(finish(commands), data_);
}

TEST_F(GPUCopyPassWithDeviceTest, SwapExchangesPasses) {
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    {
        GPUCopyPass a(commands);
        GPUCopyPass b;
        ASSERT_TRUE(a) << SDL_GetError();
        SDL_GPUCopyPass *raw = a.get();
        a.swap(b);
        EXPECT_EQ(a.get(), nullptr);
        EXPECT_EQ(b.get(), raw);
        using std::swap;
        swap(a, b);
        EXPECT_EQ(a.get(), raw);
        EXPECT_EQ(b.get(), nullptr);
        a.uploadToBuffer(SDL_GPUTransferBufferLocation{upload_.get(), 0}, wholeBuffer(bufferA_), false);
        a.downloadFromBuffer(wholeBuffer(bufferA_), SDL_GPUTransferBufferLocation{download_.get(), 0});
    }
    EXPECT_EQ(finish(commands), data_);
}

namespace {

class GPUPassLifetime : public ::testing::Test {
  protected:
    void SetUp() override {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        device_ = GPUDevice(ALL_FORMATS, false);
        if (!device_) {
            GTEST_SKIP() << "The GPU device could not be created: " << SDL_GetError();
        }
        commands_ = device_.acquireCommandBuffer();
        ASSERT_TRUE(commands_) << SDL_GetError();
    }

    void TearDown() override {
        // Each test ends with SDL fully quit, so the executable also passes as one process.
        commands_.reset();
        device_.reset();
        SDL_Quit();
    }

    GPUDevice device_;
    Sdlx::GPUCommandBuffer commands_;
};

} // namespace

TEST_F(GPUPassLifetime, CopyPassIsEmptyAfterCancel) {
    GPUCopyPass pass(commands_);
    ASSERT_TRUE(pass) << SDL_GetError();
    EXPECT_TRUE(commands_.cancel());
    EXPECT_FALSE(pass);
    EXPECT_EQ(pass.get(), nullptr);
    SDL_SetError("unchanged");
    pass.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(GPUPassLifetime, CopyPassMoveAssignmentKeepsTheTracking) {
    GPUCopyPass a(commands_);
    ASSERT_TRUE(a) << SDL_GetError();
    GPUCopyPass b;
    b = std::move(a);
    EXPECT_TRUE(b);
    EXPECT_FALSE(a); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    commands_.endPass();
    EXPECT_FALSE(b);
    EXPECT_TRUE(commands_.submit());
}

TEST_F(GPUPassLifetime, CopyPassOnAnEmptyBufferBeginsNothing) {
    Sdlx::GPUCommandBuffer none;
    GPUCopyPass p(none);
    EXPECT_FALSE(p);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'command_buffer' is invalid");
}

TEST_F(GPUPassLifetime, CopyPassIsEmptyOnceAnotherPassBegins) {
    GPUCopyPass pass(commands_);
    ASSERT_TRUE(pass) << SDL_GetError();
    GPUCopyPass next(commands_);
    ASSERT_TRUE(next) << SDL_GetError();
    EXPECT_FALSE(pass);
    EXPECT_EQ(pass.get(), nullptr);
    SDL_SetError("unchanged");
    pass.end();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
    next.end();
    EXPECT_TRUE(commands_.submit());
}

TEST_F(GPUPassLifetime, TakenOverCopyPassIsEmptyAfterQuit) {
    SDL_GPUCopyPass *raw = SDL_BeginGPUCopyPass(commands_.get());
    ASSERT_NE(raw, nullptr) << SDL_GetError();
    GPUCopyPass taken(raw);
    EXPECT_EQ(taken.get(), raw);
    GPUCopyPass pass(std::move(taken)); // the session moves with the pass
    EXPECT_EQ(pass.get(), raw);
    SDL_Quit();
    EXPECT_FALSE(pass);
    EXPECT_EQ(pass.get(), nullptr);
    EXPECT_EQ(pass.release(), nullptr);
    SDL_SetError("unchanged");
    pass.end();
    commands_.reset();
    device_.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(GPUPassLifetime, CopyPassTakenOverBeforeQuitIsNotEndedAfterIt) {
    SDL_GPUCopyPass *raw = SDL_BeginGPUCopyPass(commands_.get());
    ASSERT_NE(raw, nullptr) << SDL_GetError();
    {
        GPUCopyPass pass(raw);
        GPUCopyPass other;
        pass.swap(other); // the session is exchanged with the pass
        EXPECT_EQ(other.get(), raw);
        SDL_Quit();
        EXPECT_FALSE(other);
        SDL_SetError("unchanged");
    }
    commands_.reset();
    device_.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}
