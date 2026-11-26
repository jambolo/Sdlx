// Tests for GPUCommandBuffer, the owning SDL_GPUCommandBuffer wrapper. These run headless: they create a GPU device
// without a window, and move data through buffers and textures to see which commands ran. A machine without a usable
// GPU driver (such as a CI runner with no GPU) can't create a device, so the tests that need one are skipped there.
//
// To tell whether a buffer's commands ran, a test writes pattern A to a GPU buffer and submits it, records an upload
// of pattern B in the buffer under test, finishes that buffer one way or another, and then downloads the GPU buffer:
// it holds B if the commands ran, and A if they didn't.

#include <Sdlx/GPUBuffer.h>
#include <Sdlx/GPUCommandBuffer.h>
#include <Sdlx/GPUComputePass.h>
#include <Sdlx/GPUCopyPass.h>
#include <Sdlx/GPUDevice.h>
#include <Sdlx/GPUFence.h>
#include <Sdlx/GPUTexture.h>
#include <Sdlx/GPUTransferBuffer.h>
#include <Sdlx/Window.h>

#include <gtest/gtest.h>

#include <cstring>
#include <type_traits>
#include <utility>
#include <vector>

using Sdlx::GPUBuffer;
using Sdlx::GPUCommandBuffer;
using Sdlx::GPUDevice;
using Sdlx::GPUTexture;
using Sdlx::GPUTransferBuffer;
using Sdlx::Window;

static_assert(!std::is_copy_constructible_v<GPUCommandBuffer>, "GPUCommandBuffer must not be copyable");
static_assert(!std::is_copy_assignable_v<GPUCommandBuffer>, "GPUCommandBuffer must not be copyable");
static_assert(std::is_nothrow_move_constructible_v<GPUCommandBuffer>, "GPUCommandBuffer must be nothrow movable");
static_assert(std::is_nothrow_move_assignable_v<GPUCommandBuffer>, "GPUCommandBuffer must be nothrow movable");
static_assert(std::is_nothrow_swappable_v<GPUCommandBuffer>, "GPUCommandBuffer must be nothrow swappable");
static_assert(!std::is_convertible_v<SDL_GPUCommandBuffer *, GPUCommandBuffer>, "Taking over must be explicit");
static_assert(!std::is_convertible_v<SDL_GPUDevice *, GPUCommandBuffer>, "Acquiring must be explicit");
static_assert(!std::is_convertible_v<GPUDevice, GPUCommandBuffer>, "Acquiring must be explicit");
static_assert(std::is_constructible_v<GPUCommandBuffer, GPUDevice const &>, "Acquiring takes a GPUDevice");
static_assert(!std::is_constructible_v<GPUCommandBuffer, SDL_GPUDevice *>, "A raw device is not accepted");
static_assert(std::is_constructible_v<GPUCommandBuffer, GPUDevice const &, SDL_GPUCommandBuffer *>,
              "Taking over takes a GPUDevice");
static_assert(!std::is_constructible_v<GPUCommandBuffer, SDL_GPUDevice *, SDL_GPUCommandBuffer *>,
              "A raw device is not accepted");
static_assert(!std::is_convertible_v<GPUCommandBuffer, bool>, "operator bool must be explicit");

namespace
{

constexpr SDL_GPUShaderFormat ALL_FORMATS = SDL_GPU_SHADERFORMAT_PRIVATE | SDL_GPU_SHADERFORMAT_SPIRV |
                                            SDL_GPU_SHADERFORMAT_DXBC | SDL_GPU_SHADERFORMAT_DXIL |
                                            SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_METALLIB;

constexpr Uint32 SIZE = 4;                     // The width and height of the textures
constexpr Uint32 BYTE_COUNT = SIZE * SIZE * 4; // The size of the buffers, and of an RGBA texture's data

} // namespace

// These need no device.

TEST(GPUCommandBufferTest, DefaultHoldsNothing)
{
    GPUCommandBuffer c;
    EXPECT_EQ(c.get(), nullptr);
    EXPECT_FALSE(c);
    EXPECT_EQ(c.release(), nullptr);
}

TEST(GPUCommandBufferTest, AcquiringWithoutADeviceFails)
{
    GPUDevice none;
    GPUCommandBuffer c(none);
    EXPECT_FALSE(c);
}

TEST(GPUCommandBufferTest, FinishingNothingFails)
{
    GPUCommandBuffer c;
    EXPECT_FALSE(c.submit());
    EXPECT_FALSE(c.submitAndAcquireFence());
    EXPECT_FALSE(c.cancel());
}

TEST(GPUCommandBufferTest, DestroyingNothingKeepsTheError)
{
    SDL_SetError("unchanged");
    {
        GPUCommandBuffer c;
        c.reset();
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

namespace
{

// Creates a device, a GPU buffer holding pattern A, and transfer buffers holding patterns A and B for each test, or
// skips the test if no driver works on this machine
class GPUCommandBufferWithDeviceTest : public ::testing::Test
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

        SDL_GPUTransferBufferCreateInfo const uploadInfo{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, BYTE_COUNT, 0};
        uploadA_ = device_.createTransferBuffer(uploadInfo);
        uploadB_ = device_.createTransferBuffer(uploadInfo);
        download_ = device_.createTransferBuffer(
            SDL_GPUTransferBufferCreateInfo{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, BYTE_COUNT, 0});
        buffer_ = device_.createBuffer(SDL_GPUBufferCreateInfo{SDL_GPU_BUFFERUSAGE_VERTEX, BYTE_COUNT, 0});
        ASSERT_TRUE(uploadA_ && uploadB_ && download_ && buffer_) << SDL_GetError();

        patternA_.resize(BYTE_COUNT);
        patternB_.resize(BYTE_COUNT);
        for (Uint32 i = 0; i < BYTE_COUNT; ++i)
        {
            patternA_[i] = static_cast<Uint8>(i);
            patternB_[i] = static_cast<Uint8>(255 - i);
        }
        fill(uploadA_, patternA_);
        fill(uploadB_, patternB_);

        // The GPU buffer starts with pattern A
        GPUCommandBuffer commands = device_.acquireCommandBuffer();
        ASSERT_TRUE(commands) << SDL_GetError();
        recordUpload(commands, uploadA_);
        ASSERT_TRUE(commands.submit()) << SDL_GetError();
    }

    // Everything the device created is released before it, and the device before the video subsystem quits
    void TearDown() override
    {
        buffer_.reset();
        download_.reset();
        uploadB_.reset();
        uploadA_.reset();
        device_.reset();
        if (videoInitialized_)
        {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

    // Writes data to a transfer buffer
    static void fill(GPUTransferBuffer &transferBuffer, std::vector<Uint8> const &data)
    {
        auto map = transferBuffer.map(false);
        ASSERT_TRUE(map) << SDL_GetError();
        std::memcpy(map.data(), data.data(), data.size());
    }

    // Records an upload from a transfer buffer to the whole GPU buffer
    void recordUpload(GPUCommandBuffer &commands, GPUTransferBuffer const &source)
    {
        auto pass = commands.beginCopyPass();
        ASSERT_TRUE(pass) << SDL_GetError();
        pass.uploadToBuffer(SDL_GPUTransferBufferLocation{source.get(), 0},
                            SDL_GPUBufferRegion{buffer_.get(), 0, BYTE_COUNT}, false);
    }

    // Downloads the GPU buffer, in a command buffer of its own, and returns its contents
    std::vector<Uint8> contents()
    {
        std::vector<Uint8> bytes;
        GPUCommandBuffer commands = device_.acquireCommandBuffer();
        if (!commands)
        {
            ADD_FAILURE() << SDL_GetError();
            return bytes;
        }
        {
            auto pass = commands.beginCopyPass();
            pass.downloadFromBuffer(SDL_GPUBufferRegion{buffer_.get(), 0, BYTE_COUNT},
                                    SDL_GPUTransferBufferLocation{download_.get(), 0});
        }
        return wait(commands.submitAndAcquireFence());
    }

    // Waits for a fence, and returns the contents of the download transfer buffer
    std::vector<Uint8> wait(Sdlx::GPUFence fence)
    {
        std::vector<Uint8> bytes;
        if (!fence)
        {
            ADD_FAILURE() << SDL_GetError();
            return bytes;
        }
        EXPECT_TRUE(fence.wait());
        auto map = download_.map(false);
        if (!map)
        {
            ADD_FAILURE() << SDL_GetError();
            return bytes;
        }
        Uint8 const *data = static_cast<Uint8 const *>(map.data());
        bytes.assign(data, data + BYTE_COUNT);
        return bytes;
    }

    GPUDevice device_;
    GPUTransferBuffer uploadA_;  // Holds pattern A
    GPUTransferBuffer uploadB_;  // Holds pattern B
    GPUTransferBuffer download_; // Receives the downloads
    GPUBuffer buffer_;           // Holds pattern A, unless a test's commands ran
    std::vector<Uint8> patternA_;
    std::vector<Uint8> patternB_;

  private:
    bool videoInitialized_ = false;
};

} // namespace

TEST_F(GPUCommandBufferWithDeviceTest, SubmitRunsTheCommands)
{
    GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    recordUpload(commands, uploadB_);
    EXPECT_TRUE(commands.submit()) << SDL_GetError();
    EXPECT_FALSE(commands);
    EXPECT_EQ(contents(), patternB_);
}

TEST_F(GPUCommandBufferWithDeviceTest, SubmitAndAcquireFence)
{
    GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    recordUpload(commands, uploadB_);
    {
        auto pass = commands.beginCopyPass();
        pass.downloadFromBuffer(SDL_GPUBufferRegion{buffer_.get(), 0, BYTE_COUNT},
                                SDL_GPUTransferBufferLocation{download_.get(), 0});
    }
    Sdlx::GPUFence fence = commands.submitAndAcquireFence();
    EXPECT_FALSE(commands);
    EXPECT_EQ(wait(std::move(fence)), patternB_);
}

TEST_F(GPUCommandBufferWithDeviceTest, CancelDiscardsTheCommands)
{
    GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    recordUpload(commands, uploadB_);
    EXPECT_TRUE(commands.cancel()) << SDL_GetError();
    EXPECT_FALSE(commands);
    EXPECT_EQ(contents(), patternA_);
}

TEST_F(GPUCommandBufferWithDeviceTest, DestructorCancelsAPendingBuffer)
{
    {
        GPUCommandBuffer commands = device_.acquireCommandBuffer();
        ASSERT_TRUE(commands) << SDL_GetError();
        recordUpload(commands, uploadB_);
    }
    EXPECT_EQ(contents(), patternA_);
}

TEST_F(GPUCommandBufferWithDeviceTest, ResetCancelsTheOldBuffer)
{
    GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    recordUpload(commands, uploadB_);
    SDL_GPUCommandBuffer *other = SDL_AcquireGPUCommandBuffer(device_.get());
    ASSERT_NE(other, nullptr) << SDL_GetError();
    commands.reset(device_, other);
    EXPECT_EQ(commands.get(), other);
    commands.reset(device_, other); // the same buffer: nothing happens
    EXPECT_EQ(commands.get(), other);
    EXPECT_TRUE(commands.submit());
    EXPECT_EQ(contents(), patternA_);
}

TEST_F(GPUCommandBufferWithDeviceTest, MoveConstructionTransfersTheBuffer)
{
    GPUCommandBuffer a = device_.acquireCommandBuffer();
    ASSERT_TRUE(a) << SDL_GetError();
    SDL_GPUCommandBuffer *raw = a.get();
    recordUpload(a, uploadB_);
    GPUCommandBuffer b(std::move(a));
    EXPECT_EQ(a.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_EQ(b.get(), raw);
    EXPECT_TRUE(b.submit());
    EXPECT_EQ(contents(), patternB_);
}

TEST_F(GPUCommandBufferWithDeviceTest, MoveAssignmentCancelsTheOldBuffer)
{
    GPUCommandBuffer a = device_.acquireCommandBuffer();
    GPUCommandBuffer b = device_.acquireCommandBuffer();
    ASSERT_TRUE(a && b) << SDL_GetError();
    recordUpload(a, uploadB_);
    SDL_GPUCommandBuffer *raw = b.get();
    a = std::move(b); // cancels the upload of pattern B
    EXPECT_EQ(a.get(), raw);
    EXPECT_EQ(b.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    GPUCommandBuffer &alias = a;
    a = std::move(alias);
    EXPECT_EQ(a.get(), raw);
    EXPECT_TRUE(a.submit());
    EXPECT_EQ(contents(), patternA_);
}

TEST_F(GPUCommandBufferWithDeviceTest, ReleaseGivesUpTheDutyToFinish)
{
    SDL_GPUCommandBuffer *raw = nullptr;
    {
        GPUCommandBuffer commands = device_.acquireCommandBuffer();
        ASSERT_TRUE(commands) << SDL_GetError();
        recordUpload(commands, uploadB_);
        raw = commands.release();
        EXPECT_FALSE(commands);
    }
    ASSERT_NE(raw, nullptr);
    EXPECT_TRUE(SDL_SubmitGPUCommandBuffer(raw)); // still pending, so its commands run
    EXPECT_EQ(contents(), patternB_);
}

TEST_F(GPUCommandBufferWithDeviceTest, SwapExchangesBuffers)
{
    GPUCommandBuffer a = device_.acquireCommandBuffer();
    GPUCommandBuffer b;
    ASSERT_TRUE(a) << SDL_GetError();
    SDL_GPUCommandBuffer *raw = a.get();
    a.swap(b);
    EXPECT_EQ(a.get(), nullptr);
    EXPECT_EQ(b.get(), raw);
    using std::swap;
    swap(a, b);
    EXPECT_EQ(a.get(), raw);
    EXPECT_EQ(b.get(), nullptr);
}

TEST_F(GPUCommandBufferWithDeviceTest, BeginsARenderPass)
{
    SDL_GPUTextureCreateInfo targetInfo{};
    targetInfo.type = SDL_GPU_TEXTURETYPE_2D;
    targetInfo.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    targetInfo.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    targetInfo.width = SIZE;
    targetInfo.height = SIZE;
    targetInfo.layer_count_or_depth = 1;
    targetInfo.num_levels = 1;
    GPUTexture target = device_.createTexture(targetInfo);
    ASSERT_TRUE(target) << SDL_GetError();

    GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUColorTargetInfo colorTarget{};
    colorTarget.texture = target.get();
    colorTarget.clear_color = SDL_FColor{0.0f, 1.0f, 0.0f, 1.0f};
    colorTarget.load_op = SDL_GPU_LOADOP_CLEAR;
    colorTarget.store_op = SDL_GPU_STOREOP_STORE;
    {
        auto pass = commands.beginRenderPass(&colorTarget, 1);
        EXPECT_TRUE(pass) << SDL_GetError();
    }
    {
        auto pass = commands.beginCopyPass();
        SDL_GPUTextureRegion region{};
        region.texture = target.get();
        region.w = SIZE;
        region.h = SIZE;
        region.d = 1;
        pass.downloadFromTexture(region, SDL_GPUTextureTransferInfo{download_.get(), 0, SIZE, SIZE});
    }
    std::vector<Uint8> const pixels = wait(commands.submitAndAcquireFence());
    ASSERT_EQ(pixels.size(), BYTE_COUNT);
    for (Uint32 i = 0; i < SIZE * SIZE; ++i)
    {
        EXPECT_EQ(pixels[i * 4 + 0], 0);
        EXPECT_EQ(pixels[i * 4 + 1], 255);
    }
}

TEST_F(GPUCommandBufferWithDeviceTest, BeginsAComputePass)
{
    GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    {
        auto pass = commands.beginComputePass(nullptr, 0, nullptr, 0);
        EXPECT_TRUE(pass) << SDL_GetError();
    }
    EXPECT_TRUE(commands.submit());
}

TEST_F(GPUCommandBufferWithDeviceTest, Blits)
{
    SDL_GPUTextureCreateInfo textureInfo{};
    textureInfo.type = SDL_GPU_TEXTURETYPE_2D;
    textureInfo.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    textureInfo.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    textureInfo.width = SIZE;
    textureInfo.height = SIZE;
    textureInfo.layer_count_or_depth = 1;
    textureInfo.num_levels = 1;
    GPUTexture source = device_.createTexture(textureInfo);
    GPUTexture destination = device_.createTexture(textureInfo);
    ASSERT_TRUE(source && destination) << SDL_GetError();

    GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUTextureRegion sourceRegion{};
    sourceRegion.texture = source.get();
    sourceRegion.w = SIZE;
    sourceRegion.h = SIZE;
    sourceRegion.d = 1;
    {
        auto pass = commands.beginCopyPass();
        pass.uploadToTexture(SDL_GPUTextureTransferInfo{uploadB_.get(), 0, SIZE, SIZE}, sourceRegion, false);
    }
    SDL_GPUBlitInfo blit{};
    blit.source = SDL_GPUBlitRegion{source.get(), 0, 0, 0, 0, SIZE, SIZE};
    blit.destination = SDL_GPUBlitRegion{destination.get(), 0, 0, 0, 0, SIZE, SIZE};
    blit.load_op = SDL_GPU_LOADOP_DONT_CARE;
    blit.filter = SDL_GPU_FILTER_NEAREST;
    commands.blit(blit);
    {
        auto pass = commands.beginCopyPass();
        SDL_GPUTextureRegion destinationRegion = sourceRegion;
        destinationRegion.texture = destination.get();
        pass.downloadFromTexture(destinationRegion, SDL_GPUTextureTransferInfo{download_.get(), 0, SIZE, SIZE});
    }
    EXPECT_EQ(wait(commands.submitAndAcquireFence()), patternB_);
}

TEST_F(GPUCommandBufferWithDeviceTest, UniformDataAndDebugGroups)
{
    GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    float const values[4] = {1.0f, 2.0f, 3.0f, 4.0f};
    commands.pushDebugGroup("test group");
    commands.insertDebugLabel("test label");
    commands.pushVertexUniformData(0, values, sizeof(values));
    commands.pushFragmentUniformData(0, values, sizeof(values));
    commands.pushComputeUniformData(0, values, sizeof(values));
    recordUpload(commands, uploadB_);
    commands.popDebugGroup();
    EXPECT_TRUE(commands.submit()) << SDL_GetError();
    EXPECT_EQ(contents(), patternB_);
}

TEST_F(GPUCommandBufferWithDeviceTest, NoSwapchainWithoutAWindow)
{
    GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    GPUTexture texture;
    EXPECT_FALSE(commands.acquireSwapchainTexture(Window(), texture));
    EXPECT_FALSE(texture);
    EXPECT_FALSE(commands.waitAndAcquireSwapchainTexture(Window(), texture));
    EXPECT_FALSE(texture);
    // No texture was acquired, so the destructor can still cancel the buffer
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
        device_.reset();
        SDL_Quit();
    }

    GPUDevice device_;
};

} // namespace

TEST_F(GPUResourceLifetime, CommandBufferKeepsItsDeviceAlive)
{
    GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    GPUDevice observer = GPUDevice::borrow(device_.get());
    device_.reset();
    EXPECT_TRUE(observer);
    EXPECT_TRUE(commands);
    EXPECT_EQ(commands.getDevice().get(), observer.get());
    EXPECT_TRUE(commands.cancel());
    EXPECT_FALSE(observer);
}

TEST_F(GPUResourceLifetime, CommandBufferIsEmptyAfterQuit)
{
    GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_Quit();
    EXPECT_FALSE(commands);
    EXPECT_EQ(commands.get(), nullptr);
    EXPECT_FALSE(commands.getDevice());
    SDL_SetError("unchanged");
    commands.reset();
    device_.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(GPUResourceLifetime, CommandBufferGetDeviceSharesTheDevice)
{
    GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    GPUDevice d = commands.getDevice();
    EXPECT_EQ(d.get(), device_.get());
    EXPECT_TRUE(d.owns());
    GPUCommandBuffer empty;
    EXPECT_FALSE(empty.getDevice());
    EXPECT_TRUE(commands.cancel());
}

TEST_F(GPUResourceLifetime, CommandBufferSubmitKeepsTheDeviceForTheCall)
{
    GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    GPUDevice observer = GPUDevice::borrow(device_.get());
    device_.reset();
    EXPECT_TRUE(commands.submit());
    EXPECT_FALSE(observer);
}

namespace
{

class GPUCommandBufferLifetime : public ::testing::Test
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
        commands_ = device_.acquireCommandBuffer();
        ASSERT_TRUE(commands_) << SDL_GetError();
    }

    void TearDown() override
    {
        // Each test ends with SDL fully quit, so the executable also passes as one process.
        commands_.reset();
        window_.reset();
        device_.reset();
        SDL_Quit();
    }

    GPUTexture makeTexture(SDL_GPUTextureUsageFlags usage, Uint32 levels)
    {
        SDL_GPUTextureCreateInfo info{};
        info.type = SDL_GPU_TEXTURETYPE_2D;
        info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        info.usage = usage;
        info.width = SIZE;
        info.height = SIZE;
        info.layer_count_or_depth = 1;
        info.num_levels = levels;
        return device_.createTexture(info);
    }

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
    GPUCommandBuffer commands_;
};

} // namespace

TEST_F(GPUCommandBufferLifetime, BeginningAPassEndsTheOpenPass)
{
    Sdlx::GPUCopyPass first(commands_);
    ASSERT_TRUE(first) << SDL_GetError();
    Sdlx::GPUComputePass second(commands_, nullptr, 0, nullptr, 0);
    ASSERT_TRUE(second) << SDL_GetError();
    EXPECT_FALSE(first);
    EXPECT_EQ(first.get(), nullptr);
    SDL_SetError("unchanged");
    first.end();
    first.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
    second.end();
    EXPECT_TRUE(commands_.submit());
}

TEST_F(GPUCommandBufferLifetime, SubmitEndsTheOpenPass)
{
    Sdlx::GPUCopyPass pass(commands_);
    ASSERT_TRUE(pass) << SDL_GetError();
    EXPECT_TRUE(commands_.submit());
    EXPECT_FALSE(pass);
    SDL_SetError("unchanged");
    pass.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(GPUCommandBufferLifetime, CancelEndsTheOpenPass)
{
    Sdlx::GPUCopyPass pass(commands_);
    ASSERT_TRUE(pass) << SDL_GetError();
    EXPECT_TRUE(commands_.cancel());
    EXPECT_FALSE(pass);
    SDL_SetError("unchanged");
    pass.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(GPUCommandBufferLifetime, DestroyingTheBufferEndsTheOpenPass)
{
    Sdlx::GPUCopyPass pass;
    {
        GPUCommandBuffer c = device_.acquireCommandBuffer();
        ASSERT_TRUE(c) << SDL_GetError();
        pass = Sdlx::GPUCopyPass(c);
        ASSERT_TRUE(pass) << SDL_GetError();
    }
    EXPECT_FALSE(pass);
    SDL_SetError("unchanged");
    pass.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(GPUCommandBufferLifetime, ReleaseEndsTheOpenPass)
{
    Sdlx::GPUCopyPass pass(commands_);
    ASSERT_TRUE(pass) << SDL_GetError();
    SDL_GPUCommandBuffer *raw = commands_.release();
    ASSERT_NE(raw, nullptr);
    EXPECT_FALSE(pass);
    EXPECT_TRUE(SDL_SubmitGPUCommandBuffer(raw)) << SDL_GetError();
}

TEST_F(GPUCommandBufferLifetime, EndPassEndsTheOpenPass)
{
    Sdlx::GPUCopyPass pass(commands_);
    ASSERT_TRUE(pass) << SDL_GetError();
    commands_.endPass();
    EXPECT_FALSE(pass);
    SDL_SetError("unchanged");
    commands_.endPass();
    pass.end();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
    Sdlx::GPUCopyPass again(commands_);
    EXPECT_TRUE(again) << SDL_GetError();
    again.end();
    EXPECT_TRUE(commands_.submit());
}

TEST_F(GPUCommandBufferLifetime, BlitEndsTheOpenPass)
{
    GPUTexture source = makeTexture(SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, 1);
    GPUTexture destination = makeTexture(SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, 1);
    ASSERT_TRUE(source && destination) << SDL_GetError();
    Sdlx::GPUCopyPass pass(commands_);
    ASSERT_TRUE(pass) << SDL_GetError();
    SDL_GPUBlitInfo info{};
    info.source = SDL_GPUBlitRegion{source.get(), 0, 0, 0, 0, SIZE, SIZE};
    info.destination = SDL_GPUBlitRegion{destination.get(), 0, 0, 0, 0, SIZE, SIZE};
    info.load_op = SDL_GPU_LOADOP_DONT_CARE;
    info.filter = SDL_GPU_FILTER_NEAREST;
    commands_.blit(info);
    EXPECT_FALSE(pass);
    EXPECT_TRUE(commands_.submit());
}

TEST_F(GPUCommandBufferLifetime, GenerateMipmapsEndsTheOpenPass)
{
    GPUTexture texture = makeTexture(SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, 2);
    ASSERT_TRUE(texture) << SDL_GetError();
    Sdlx::GPUCopyPass pass(commands_);
    ASSERT_TRUE(pass) << SDL_GetError();
    texture.generateMipmaps(commands_);
    EXPECT_FALSE(pass);
    EXPECT_TRUE(commands_.submit());
}

TEST_F(GPUCommandBufferLifetime, MovingTheBufferKeepsThePassTracked)
{
    Sdlx::GPUCopyPass pass(commands_);
    ASSERT_TRUE(pass) << SDL_GetError();
    GPUCommandBuffer moved(std::move(commands_));
    EXPECT_TRUE(pass);
    EXPECT_TRUE(moved.submit());
    EXPECT_FALSE(pass);
}

TEST_F(GPUCommandBufferLifetime, IsEmptyAfterQuitWithAnOpenPass)
{
    Sdlx::GPUCopyPass pass(commands_);
    ASSERT_TRUE(pass) << SDL_GetError();
    SDL_Quit();
    EXPECT_FALSE(pass);
    EXPECT_FALSE(commands_);
    SDL_SetError("unchanged");
    pass.reset();
    commands_.reset();
    device_.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(GPUCommandBufferLifetime, SwapchainTextureIsBorrowed)
{
    claimWindowOrSkip();
    if (IsSkipped() || HasFatalFailure())
    {
        return;
    }
    GPUTexture texture;
    ASSERT_TRUE(commands_.acquireSwapchainTexture(window_, texture)) << SDL_GetError();
    if (!texture)
    {
        GTEST_SKIP() << "No swapchain texture is available";
    }
    EXPECT_FALSE(texture.owns());
    EXPECT_EQ(texture.getDevice().get(), device_.get());
    GPUTexture owned = makeTexture(SDL_GPU_TEXTUREUSAGE_SAMPLER, 1);
    ASSERT_TRUE(owned) << SDL_GetError();
    EXPECT_TRUE(owned.owns());
    EXPECT_TRUE(commands_.submit());
}

TEST_F(GPUCommandBufferLifetime, SwapchainTextureIsEmptyAfterSubmit)
{
    claimWindowOrSkip();
    if (IsSkipped() || HasFatalFailure())
    {
        return;
    }
    GPUTexture texture;
    ASSERT_TRUE(commands_.acquireSwapchainTexture(window_, texture)) << SDL_GetError();
    if (!texture)
    {
        GTEST_SKIP() << "No swapchain texture is available";
    }
    EXPECT_TRUE(commands_.submit());
    EXPECT_FALSE(texture);
    EXPECT_EQ(texture.get(), nullptr);
    SDL_SetError("unchanged");
    texture.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(GPUCommandBufferLifetime, SwapchainTextureIsEmptyAfterTheBufferIsDestroyed)
{
    claimWindowOrSkip();
    if (IsSkipped() || HasFatalFailure())
    {
        return;
    }
    GPUTexture texture;
    {
        GPUCommandBuffer c = device_.acquireCommandBuffer();
        ASSERT_TRUE(c) << SDL_GetError();
        ASSERT_TRUE(c.acquireSwapchainTexture(window_, texture)) << SDL_GetError();
        if (!texture)
        {
            GTEST_SKIP() << "No swapchain texture is available";
        }
    }
    EXPECT_FALSE(texture);
}

TEST_F(GPUCommandBufferLifetime, SwapchainAcquisitionEndsTheOpenPass)
{
    claimWindowOrSkip();
    if (IsSkipped() || HasFatalFailure())
    {
        return;
    }
    Sdlx::GPUCopyPass pass(commands_);
    ASSERT_TRUE(pass) << SDL_GetError();
    GPUTexture texture;
    EXPECT_TRUE(commands_.acquireSwapchainTexture(window_, texture)) << SDL_GetError();
    EXPECT_FALSE(pass);
    EXPECT_TRUE(commands_.submit());
}

TEST_F(GPUCommandBufferLifetime, WaitedSwapchainTextureIsEmptyAfterSubmit)
{
    claimWindowOrSkip();
    if (IsSkipped() || HasFatalFailure())
    {
        return;
    }
    GPUTexture texture;
    ASSERT_TRUE(commands_.waitAndAcquireSwapchainTexture(window_, texture)) << SDL_GetError();
    if (!texture)
    {
        GTEST_SKIP() << "No swapchain texture is available";
    }
    EXPECT_TRUE(commands_.submit());
    EXPECT_FALSE(texture);
    EXPECT_EQ(texture.get(), nullptr);
    SDL_SetError("unchanged");
    texture.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}
