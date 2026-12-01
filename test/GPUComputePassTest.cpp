// Tests for GPUComputePass, the RAII compute pass. These run headless: they create a GPU device without a window, run
// the shared fill shader (GPUTestShaders.h) to write a storage buffer, download it, and check it. A machine without a
// usable GPU driver (such as a CI runner with no GPU) can't create a device, and a device that accepts neither DXBC
// nor MSL (such as a Vulkan device) can't run the shader, so the tests that need them are skipped there.

#include <Sdlx/GPUBuffer.h>
#include <Sdlx/GPUCommandBuffer.h>
#include <Sdlx/GPUComputePass.h>
#include <Sdlx/GPUComputePipeline.h>
#include <Sdlx/GPUCopyPass.h>
#include <Sdlx/GPUDevice.h>
#include <Sdlx/GPUFence.h>
#include <Sdlx/GPUSampler.h>
#include <Sdlx/GPUTexture.h>
#include <Sdlx/GPUTransferBuffer.h>

#include <gtest/gtest.h>

#include "GPUTestShaders.h"

#include <cstring>
#include <type_traits>
#include <utility>
#include <vector>

using GPUTestShaders::FILL_THREAD_COUNT;
using GPUTestShaders::fillPipelineInfo;
using Sdlx::GPUBuffer;
using Sdlx::GPUComputePass;
using Sdlx::GPUComputePipeline;
using Sdlx::GPUCopyPass;
using Sdlx::GPUDevice;
using Sdlx::GPUTransferBuffer;

static_assert(!std::is_copy_constructible_v<GPUComputePass>, "GPUComputePass must not be copyable");
static_assert(!std::is_copy_assignable_v<GPUComputePass>, "GPUComputePass must not be copyable");
static_assert(std::is_nothrow_move_constructible_v<GPUComputePass>, "GPUComputePass must be nothrow movable");
static_assert(std::is_nothrow_move_assignable_v<GPUComputePass>, "GPUComputePass must be nothrow movable");
static_assert(std::is_nothrow_swappable_v<GPUComputePass>, "GPUComputePass must be nothrow swappable");
static_assert(!std::is_convertible_v<SDL_GPUComputePass *, GPUComputePass>, "Taking over a pass must be explicit");
static_assert(!std::is_convertible_v<GPUComputePass, bool>, "operator bool must be explicit");
static_assert(
    std::is_constructible_v<GPUComputePass, Sdlx::GPUCommandBuffer &, SDL_GPUStorageTextureReadWriteBinding const *,
                            Uint32, SDL_GPUStorageBufferReadWriteBinding const *, Uint32>,
    "A compute pass is begun from a GPUCommandBuffer");
static_assert(
    !std::is_constructible_v<GPUComputePass, SDL_GPUCommandBuffer *, SDL_GPUStorageTextureReadWriteBinding const *,
                             Uint32, SDL_GPUStorageBufferReadWriteBinding const *, Uint32>,
    "A compute pass is not begun from a raw command buffer");
static_assert(
    !std::is_constructible_v<GPUComputePass, Sdlx::GPUCommandBuffer, SDL_GPUStorageTextureReadWriteBinding const *,
                             Uint32, SDL_GPUStorageBufferReadWriteBinding const *, Uint32>,
    "A compute pass is not begun from a temporary buffer");

namespace {

constexpr SDL_GPUShaderFormat ALL_FORMATS = SDL_GPU_SHADERFORMAT_PRIVATE | SDL_GPU_SHADERFORMAT_SPIRV |
                                            SDL_GPU_SHADERFORMAT_DXBC | SDL_GPU_SHADERFORMAT_DXIL |
                                            SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_METALLIB;

constexpr Uint32 BYTE_COUNT = FILL_THREAD_COUNT * sizeof(Uint32); // The size of the output buffer

} // namespace

// These need no device.

TEST(GPUComputePassTest, DefaultHoldsNothing) {
    GPUComputePass p;
    EXPECT_EQ(p.get(), nullptr);
    EXPECT_FALSE(p);
    EXPECT_EQ(p.release(), nullptr);
    p.end(); // does nothing
}

TEST(GPUComputePassTest, BeginningWithoutACommandBufferFails) {
    Sdlx::GPUCommandBuffer none;
    GPUComputePass p(none, nullptr, 0, nullptr, 0);
    EXPECT_FALSE(p);
}

TEST(GPUComputePassTest, EndingNothingKeepsTheError) {
    SDL_SetError("unchanged");
    {
        GPUComputePass p;
        p.reset();
        p.end();
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

namespace {

// Creates a device, the fill pipeline, an output buffer and a download transfer buffer for each test, or skips the
// test if no driver works on this machine or the device accepts none of the fill shader's formats
class GPUComputePassWithDeviceTest : public ::testing::Test {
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
        SDL_GPUComputePipelineCreateInfo const info = fillPipelineInfo(device_.getShaderFormats());
        if (info.code == nullptr) {
            GTEST_SKIP() << "The device (" << device_.getDriver() << ") accepts none of the fill shader's formats";
        }
        pipeline_ = device_.createComputePipeline(info);
        output_ =
            device_.createBuffer(SDL_GPUBufferCreateInfo{SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE, BYTE_COUNT, 0});
        download_ = device_.createTransferBuffer(
            SDL_GPUTransferBufferCreateInfo{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, BYTE_COUNT, 0});
        ASSERT_TRUE(pipeline_ && output_ && download_) << SDL_GetError();
        binding_.buffer = output_.get();
    }

    // Everything the device created is released before it, and the device before the video subsystem quits
    void TearDown() override {
        download_.reset();
        output_.reset();
        pipeline_.reset();
        device_.reset();
        if (videoInitialized_) {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

    // Records a download of the output buffer, submits the command buffer, waits for it, and returns the buffer's
    // contents. Any pass must have ended.
    std::vector<Uint32> finish(Sdlx::GPUCommandBuffer &commands) {
        std::vector<Uint32> values;
        {
            GPUCopyPass copyPass(commands);
            copyPass.downloadFromBuffer(SDL_GPUBufferRegion{output_.get(), 0, BYTE_COUNT},
                                        SDL_GPUTransferBufferLocation{download_.get(), 0});
        }
        Sdlx::GPUFence fence = commands.submitAndAcquireFence();
        if (!fence) {
            ADD_FAILURE() << SDL_GetError();
            return values;
        }
        EXPECT_TRUE(fence.wait());
        auto map = download_.map(false);
        if (!map) {
            ADD_FAILURE() << SDL_GetError();
            return values;
        }
        values.resize(FILL_THREAD_COUNT);
        std::memcpy(values.data(), map.data(), BYTE_COUNT);
        return values;
    }

    // Expects the output buffer to hold what the fill shader writes
    static void expectFilled(std::vector<Uint32> const &values) {
        ASSERT_EQ(values.size(), FILL_THREAD_COUNT);
        for (Uint32 i = 0; i < FILL_THREAD_COUNT; ++i) {
            EXPECT_EQ(values[i], i * 3 + 1) << "element " << i;
        }
    }

    GPUDevice device_;
    GPUComputePipeline pipeline_;
    GPUBuffer output_;                               // Written by the fill shader
    GPUTransferBuffer download_;                     // Receives the output
    SDL_GPUStorageBufferReadWriteBinding binding_{}; // Binds the output buffer to a compute pass

  private:
    bool videoInitialized_ = false;
};

} // namespace

TEST_F(GPUComputePassWithDeviceTest, Dispatches) {
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    {
        GPUComputePass pass(commands, nullptr, 0, &binding_, 1);
        ASSERT_TRUE(pass) << SDL_GetError();
        pass.bindComputePipeline(pipeline_);
        pass.dispatch(1);
    } // ended by the destructor
    expectFilled(finish(commands));
}

TEST_F(GPUComputePassWithDeviceTest, DispatchesIndirectly) {
    SDL_GPUIndirectDispatchCommand const command{1, 1, 1};
    GPUBuffer indirect =
        device_.createBuffer(SDL_GPUBufferCreateInfo{SDL_GPU_BUFFERUSAGE_INDIRECT, Uint32(sizeof(command)), 0});
    GPUTransferBuffer upload = device_.createTransferBuffer(
        SDL_GPUTransferBufferCreateInfo{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, Uint32(sizeof(command)), 0});
    ASSERT_TRUE(indirect && upload) << SDL_GetError();
    {
        auto map = upload.map(false);
        ASSERT_TRUE(map) << SDL_GetError();
        std::memcpy(map.data(), &command, sizeof(command));
    }

    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    {
        GPUCopyPass copyPass(commands);
        copyPass.uploadToBuffer(SDL_GPUTransferBufferLocation{upload.get(), 0},
                                SDL_GPUBufferRegion{indirect.get(), 0, Uint32(sizeof(command))}, false);
    }
    {
        GPUComputePass pass(commands, nullptr, 0, &binding_, 1);
        ASSERT_TRUE(pass) << SDL_GetError();
        pass.bindComputePipeline(pipeline_);
        pass.dispatchIndirect(indirect, 0);
    }
    expectFilled(finish(commands));
}

TEST_F(GPUComputePassWithDeviceTest, EndLetsAnotherPassBegin) {
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    GPUComputePass first(commands, nullptr, 0, &binding_, 1);
    ASSERT_TRUE(first) << SDL_GetError();
    first.end();
    EXPECT_FALSE(first);

    GPUComputePass second(commands, nullptr, 0, &binding_, 1);
    ASSERT_TRUE(second) << SDL_GetError();
    second.bindComputePipeline(pipeline_);
    second.dispatch(1);
    second.end();
    expectFilled(finish(commands));
}

TEST_F(GPUComputePassWithDeviceTest, MoveConstructionTransfersTheDutyToEnd) {
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    {
        GPUComputePass a(commands, nullptr, 0, &binding_, 1);
        ASSERT_TRUE(a) << SDL_GetError();
        SDL_GPUComputePass *raw = a.get();
        GPUComputePass b(std::move(a));
        EXPECT_EQ(a.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        EXPECT_EQ(b.get(), raw);
        b.bindComputePipeline(pipeline_);
        b.dispatch(1);
    }
    expectFilled(finish(commands));
}

TEST_F(GPUComputePassWithDeviceTest, MoveAssignmentTransfersTheDutyToEnd) {
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    {
        GPUComputePass b;
        GPUComputePass a(commands, nullptr, 0, &binding_, 1);
        ASSERT_TRUE(a) << SDL_GetError();
        SDL_GPUComputePass *raw = a.get();
        b = std::move(a);
        EXPECT_EQ(a.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        EXPECT_EQ(b.get(), raw);
        GPUComputePass &alias = b;
        b = std::move(alias);
        EXPECT_EQ(b.get(), raw);
        b.bindComputePipeline(pipeline_);
        b.dispatch(1);
    }
    expectFilled(finish(commands));
}

TEST_F(GPUComputePassWithDeviceTest, ReleaseGivesUpTheDutyToEnd) {
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    SDL_GPUComputePass *raw = nullptr;
    {
        GPUComputePass pass(commands, nullptr, 0, &binding_, 1);
        ASSERT_TRUE(pass) << SDL_GetError();
        pass.bindComputePipeline(pipeline_);
        pass.dispatch(1);
        raw = pass.release();
        EXPECT_FALSE(pass);
    }
    ASSERT_NE(raw, nullptr);
    SDL_EndGPUComputePass(raw);
    expectFilled(finish(commands));
}

TEST_F(GPUComputePassWithDeviceTest, TakesOverAPass) {
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    {
        GPUComputePass pass;
        SDL_GPUComputePass *raw = SDL_BeginGPUComputePass(commands.get(), nullptr, 0, &binding_, 1);
        ASSERT_NE(raw, nullptr) << SDL_GetError();
        pass.reset(raw);
        EXPECT_EQ(pass.get(), raw);
        pass.reset(raw); // the same pass: nothing happens
        EXPECT_EQ(pass.get(), raw);
        pass.bindComputePipeline(pipeline_);
        pass.dispatch(1);
    }
    expectFilled(finish(commands));
}

TEST_F(GPUComputePassWithDeviceTest, SwapExchangesPasses) {
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    {
        GPUComputePass a(commands, nullptr, 0, &binding_, 1);
        GPUComputePass b;
        ASSERT_TRUE(a) << SDL_GetError();
        SDL_GPUComputePass *raw = a.get();
        a.swap(b);
        EXPECT_EQ(a.get(), nullptr);
        EXPECT_EQ(b.get(), raw);
        using std::swap;
        swap(a, b);
        EXPECT_EQ(a.get(), raw);
        EXPECT_EQ(b.get(), nullptr);
        a.bindComputePipeline(pipeline_);
        a.dispatch(1);
    }
    expectFilled(finish(commands));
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

TEST_F(GPUPassLifetime, ComputePassIsEmptyOnceAnotherPassBegins) {
    GPUComputePass pass(commands_, nullptr, 0, nullptr, 0);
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

TEST_F(GPUPassLifetime, ComputePassIsEmptyAfterSubmit) {
    GPUComputePass pass(commands_, nullptr, 0, nullptr, 0);
    ASSERT_TRUE(pass) << SDL_GetError();
    EXPECT_TRUE(commands_.submit());
    EXPECT_FALSE(pass);
    SDL_SetError("unchanged");
    pass.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(GPUPassLifetime, ComputePassOnAnEmptyBufferBeginsNothing) {
    Sdlx::GPUCommandBuffer none;
    GPUComputePass p(none, nullptr, 0, nullptr, 0);
    EXPECT_FALSE(p);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'command_buffer' is invalid");
}

TEST_F(GPUPassLifetime, ComputePassIsEmptyAfterQuit) {
    GPUComputePass pass(commands_, nullptr, 0, nullptr, 0);
    ASSERT_TRUE(pass) << SDL_GetError();
    SDL_Quit();
    EXPECT_FALSE(pass);
    SDL_SetError("unchanged");
    pass.reset();
    commands_.reset();
    device_.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(GPUComputePassWithDeviceTest, WrapperBindingsRefuseEmptyWrappers) {
    SDL_GPUTextureCreateInfo info{};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    info.width = 4;
    info.height = 4;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    Sdlx::GPUTexture texture = device_.createTexture(info);
    ASSERT_TRUE(texture) << SDL_GetError();
    Sdlx::GPUBuffer none;
    Sdlx::GPUTexture noTexture;
    Sdlx::GPUSampler noSampler;
    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();
    GPUComputePass pass(commands, nullptr, 0, &binding_, 1);
    ASSERT_TRUE(pass) << SDL_GetError();

    EXPECT_FALSE(pass.bindStorageBuffer(0, none));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'buffer' is invalid");
    EXPECT_FALSE(pass.bindStorageTexture(0, noTexture));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'texture' is invalid");
    EXPECT_FALSE(pass.bindSampler(0, texture, noSampler));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'sampler' is invalid");

    pass.end();
    EXPECT_FALSE(pass.bindStorageBuffer(0, output_));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'compute_pass' is invalid");
}
