// Tests for GPUComputePipeline::load, which creates a compute pipeline from shader files on disk or from code in
// memory. These run headless: they create a GPU device without a window. A machine without a usable GPU driver cannot
// create a device, so the tests that need one are skipped there.

#include <Sdlx/GPUBuffer.h>
#include <Sdlx/GPUCommandBuffer.h>
#include <Sdlx/GPUComputePipeline.h>
#include <Sdlx/GPUDevice.h>
#include <Sdlx/GPUFence.h>
#include <Sdlx/GPUShader.h>
#include <Sdlx/GPUTransferBuffer.h>
#include <Sdlx/IOStream.h>

#include <gtest/gtest.h>

#include "GPUTestShaders.h"

#include <cstring>
#include <filesystem>
#include <string>
#include <system_error>

using Sdlx::GPUComputePipeline;
using Sdlx::GPUDevice;
using GPUTestShaders::FILL_DXIL;
using GPUTestShaders::FILL_MSL;
using GPUTestShaders::FILL_THREAD_COUNT;
using GPUTestShaders::fillBlobs;

namespace
{

constexpr SDL_GPUShaderFormat ALL_FORMATS = SDL_GPU_SHADERFORMAT_PRIVATE | SDL_GPU_SHADERFORMAT_SPIRV |
                                            SDL_GPU_SHADERFORMAT_DXBC | SDL_GPU_SHADERFORMAT_DXIL |
                                            SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_METALLIB;

// The description of the fill pipeline, without its code
SDL_GPUComputePipelineCreateInfo makeInfo()
{
    SDL_GPUComputePipelineCreateInfo info{};
    info.num_readwrite_storage_buffers = 1;
    info.threadcount_x = FILL_THREAD_COUNT;
    info.threadcount_y = 1;
    info.threadcount_z = 1;
    return info;
}

} // namespace

// These need no device.

TEST(GPUComputePipelineLoadTest, DiskLoadWithoutADeviceFails)
{
    GPUDevice none;
    SDL_ClearError();
    GPUComputePipeline p = GPUComputePipeline::load(none, "dir", "fill", makeInfo());
    EXPECT_FALSE(p);
    EXPECT_STREQ(SDL_GetError(), "Invalid GPU device");
}

TEST(GPUComputePipelineLoadTest, MemoryLoadWithoutADeviceFails)
{
    GPUDevice none;
    SDL_ClearError();
    GPUComputePipeline p = GPUComputePipeline::load(none, fillBlobs(), makeInfo());
    EXPECT_FALSE(p);
    EXPECT_STREQ(SDL_GetError(), "Invalid GPU device");
}

namespace
{

// Creates a device and a directory of shader files for each test
class GPUComputePipelineLoadWithDeviceTest : public ::testing::Test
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
        formats_ = device_.getShaderFormats();
        dir_ = std::filesystem::temp_directory_path() /
               (std::string("Sdlx-GPUComputePipelineLoad-") +
                ::testing::UnitTest::GetInstance()->current_test_info()->name());
        std::error_code ec;
        std::filesystem::create_directories(dir_, ec);
    }

    void TearDown() override
    {
        device_.reset();
        std::error_code ec;
        std::filesystem::remove_all(dir_, ec);
        if (videoInitialized_)
        {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

    // Returns true if no shader file can be written for the device (SPIR-V is not embedded)
    bool diskUnavailable() const
    {
        return (formats_ & SDL_GPU_SHADERFORMAT_SPIRV) ||
               !(formats_ & (SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_MSL));
    }

    // Returns true if the device accepts none of the in-memory formats
    bool memoryUnavailable() const
    {
        return !(formats_ & (SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_DXBC));
    }

    // Writes fill.dxil and fill.msl to the directory
    void writeFiles() const
    {
        EXPECT_TRUE(Sdlx::IOStream::saveFile((dir_ / "fill.dxil").u8string().c_str(), FILL_DXIL, sizeof(FILL_DXIL)))
            << SDL_GetError();
        EXPECT_TRUE(Sdlx::IOStream::saveFile((dir_ / "fill.msl").u8string().c_str(), FILL_MSL, std::strlen(FILL_MSL)))
            << SDL_GetError();
    }

    // The format and code size of the in-memory blob the device chooses
    void expectedMemory(SDL_GPUShaderFormat &format, std::size_t &size) const
    {
        if (formats_ & SDL_GPU_SHADERFORMAT_DXIL)
        {
            format = SDL_GPU_SHADERFORMAT_DXIL;
            size = sizeof(FILL_DXIL);
        }
        else if (formats_ & SDL_GPU_SHADERFORMAT_MSL)
        {
            format = SDL_GPU_SHADERFORMAT_MSL;
            size = std::strlen(FILL_MSL);
        }
        else
        {
            format = SDL_GPU_SHADERFORMAT_DXBC;
            size = sizeof(GPUTestShaders::FILL_DXBC);
        }
    }

    GPUDevice device_;
    SDL_GPUShaderFormat formats_ = 0;
    std::filesystem::path dir_;

  private:
    bool videoInitialized_ = false;
};

} // namespace

TEST_F(GPUComputePipelineLoadWithDeviceTest, DiskLoadKeepsTheDescription)
{
    if (diskUnavailable())
    {
        GTEST_SKIP() << "The device (" << device_.getDriver() << ") has no disk-loadable shader format";
    }
    writeFiles();
    GPUComputePipeline p = GPUComputePipeline::load(device_, dir_.u8string(), "fill", makeInfo());
    ASSERT_TRUE(p) << SDL_GetError();
    SDL_GPUComputePipelineCreateInfo const &info = p.getInfo();
    EXPECT_EQ(info.num_samplers, 0u);
    EXPECT_EQ(info.num_readonly_storage_textures, 0u);
    EXPECT_EQ(info.num_readonly_storage_buffers, 0u);
    EXPECT_EQ(info.num_readwrite_storage_textures, 0u);
    EXPECT_EQ(info.num_readwrite_storage_buffers, 1u);
    EXPECT_EQ(info.num_uniform_buffers, 0u);
    EXPECT_EQ(info.threadcount_x, FILL_THREAD_COUNT);
    EXPECT_EQ(info.threadcount_y, 1u);
    EXPECT_EQ(info.threadcount_z, 1u);
    EXPECT_EQ(info.code, nullptr);
    EXPECT_EQ(info.entrypoint, nullptr);
    if (formats_ & SDL_GPU_SHADERFORMAT_DXIL)
    {
        EXPECT_EQ(info.format, SDL_GPU_SHADERFORMAT_DXIL);
        EXPECT_EQ(info.code_size, sizeof(FILL_DXIL));
    }
    else
    {
        EXPECT_EQ(info.format, SDL_GPU_SHADERFORMAT_MSL);
        EXPECT_EQ(info.code_size, std::strlen(FILL_MSL));
    }
}

TEST_F(GPUComputePipelineLoadWithDeviceTest, DiskLoadedPipelineDispatches)
{
    if (diskUnavailable())
    {
        GTEST_SKIP() << "The device (" << device_.getDriver() << ") has no disk-loadable shader format";
    }
    writeFiles();
    GPUComputePipeline pipeline = GPUComputePipeline::load(device_, dir_.u8string(), "fill", makeInfo());
    ASSERT_TRUE(pipeline) << SDL_GetError();

    Uint32 const byteCount = FILL_THREAD_COUNT * sizeof(Uint32);
    Sdlx::GPUBuffer output =
        device_.createBuffer(SDL_GPUBufferCreateInfo{SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE, byteCount, 0});
    Sdlx::GPUTransferBuffer download = device_.createTransferBuffer(
        SDL_GPUTransferBufferCreateInfo{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, byteCount, 0});
    ASSERT_TRUE(output) << SDL_GetError();
    ASSERT_TRUE(download) << SDL_GetError();

    Sdlx::GPUCommandBuffer commands = device_.acquireCommandBuffer();
    ASSERT_TRUE(commands) << SDL_GetError();

    SDL_GPUStorageBufferReadWriteBinding binding{};
    binding.buffer = output.get();
    SDL_GPUComputePass *computePass = SDL_BeginGPUComputePass(commands.get(), nullptr, 0, &binding, 1);
    ASSERT_NE(computePass, nullptr) << SDL_GetError();
    SDL_BindGPUComputePipeline(computePass, pipeline.get());
    SDL_DispatchGPUCompute(computePass, 1, 1, 1);
    SDL_EndGPUComputePass(computePass);

    SDL_GPUCopyPass *copyPass = SDL_BeginGPUCopyPass(commands.get());
    SDL_GPUBufferRegion region{output.get(), 0, byteCount};
    SDL_GPUTransferBufferLocation destination{download.get(), 0};
    SDL_DownloadFromGPUBuffer(copyPass, &region, &destination);
    SDL_EndGPUCopyPass(copyPass);

    Sdlx::GPUFence fence = commands.submitAndAcquireFence();
    ASSERT_TRUE(fence) << SDL_GetError();
    EXPECT_TRUE(fence.wait());

    auto map = download.map(false);
    ASSERT_TRUE(map) << SDL_GetError();
    Uint32 values[FILL_THREAD_COUNT];
    std::memcpy(values, map.data(), byteCount);
    for (Uint32 i = 0; i < FILL_THREAD_COUNT; ++i)
    {
        EXPECT_EQ(values[i], i * 3 + 1) << "element " << i;
    }
}

TEST_F(GPUComputePipelineLoadWithDeviceTest, MemoryLoadChoosesTheFirstAcceptedFormat)
{
    if (memoryUnavailable())
    {
        GTEST_SKIP() << "The device (" << device_.getDriver() << ") accepts none of the test shader's formats";
    }
    SDL_GPUShaderFormat format = 0;
    std::size_t size = 0;
    expectedMemory(format, size);
    GPUComputePipeline p = GPUComputePipeline::load(device_, fillBlobs(), makeInfo());
    ASSERT_TRUE(p) << SDL_GetError();
    EXPECT_EQ(p.getInfo().format, format);
    EXPECT_EQ(p.getInfo().code_size, size);
    EXPECT_EQ(p.getInfo().threadcount_x, FILL_THREAD_COUNT);
}

TEST_F(GPUComputePipelineLoadWithDeviceTest, LoadIgnoresTheCodeFieldsOfTheInfo)
{
    if (memoryUnavailable())
    {
        GTEST_SKIP() << "The device (" << device_.getDriver() << ") accepts none of the test shader's formats";
    }
    SDL_GPUShaderFormat format = 0;
    std::size_t size = 0;
    expectedMemory(format, size);
    SDL_GPUComputePipelineCreateInfo info = makeInfo();
    info.code = reinterpret_cast<Uint8 const *>("garbage");
    info.code_size = 7;
    info.entrypoint = "nope";
    info.format = SDL_GPU_SHADERFORMAT_PRIVATE;
    GPUComputePipeline p = GPUComputePipeline::load(device_, fillBlobs(), info);
    ASSERT_TRUE(p) << SDL_GetError();
    EXPECT_EQ(p.getInfo().format, format);
    EXPECT_EQ(p.getInfo().code_size, size);
}

TEST_F(GPUComputePipelineLoadWithDeviceTest, DiskLoadOfAMissingFileFails)
{
    if (diskUnavailable())
    {
        GTEST_SKIP() << "The device (" << device_.getDriver() << ") has no disk-loadable shader format";
    }
    SDL_ClearError();
    GPUComputePipeline p = GPUComputePipeline::load(device_, dir_.u8string(), "missing", makeInfo());
    EXPECT_FALSE(p);
    EXPECT_STRNE(SDL_GetError(), "");
}
