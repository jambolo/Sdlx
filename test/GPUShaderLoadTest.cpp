// Tests for GPUShader::load, which creates a shader from files on disk or from code in memory, in a format the device
// accepts. The tests run headless, without a window. A machine without a usable GPU driver can't create a device, so
// the tests that need one are skipped there.
//
// The disk tests write the test shaders (see GPUTestShaders.h) as .dxil and .msl files in a temporary directory.

#include <Sdlx/GPUDevice.h>
#include <Sdlx/GPUGraphicsPipeline.h>
#include <Sdlx/GPUShader.h>

#include <gtest/gtest.h>

#include "GPUTestShaders.h"

#include <cstring>
#include <filesystem>
#include <string>
#include <system_error>

using Sdlx::GPUDevice;
using Sdlx::GPUGraphicsPipeline;
using Sdlx::GPUShader;
using Sdlx::GPUShaderBlobs;

namespace {

constexpr Sdlx::GPUDevice::ShaderFormat ALL_FORMATS =
    Sdlx::GPUDevice::ShaderFormat::PRIVATE | Sdlx::GPUDevice::ShaderFormat::SPIRV |
    Sdlx::GPUDevice::ShaderFormat::DXBC | Sdlx::GPUDevice::ShaderFormat::DXIL | Sdlx::GPUDevice::ShaderFormat::MSL |
    Sdlx::GPUDevice::ShaderFormat::METALLIB;

constexpr SDL_GPUTextureFormat TARGET_FORMAT = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;

} // namespace

// These need no device.

TEST(GPUShaderLoadTest, DiskLoadWithoutADeviceFails) {
    GPUDevice none;
    SDL_ClearError();
    GPUShader shader = GPUShader::load(none, "dir", "name", Sdlx::GPUShader::Stage::VERTEX);
    EXPECT_FALSE(shader);
    EXPECT_STREQ(SDL_GetError(), "Invalid GPU device");
}

TEST(GPUShaderLoadTest, MemoryLoadWithoutADeviceFails) {
    GPUDevice none;
    SDL_ClearError();
    GPUShader shader = GPUShader::load(none, GPUTestShaders::fullscreenBlobs(), Sdlx::GPUShader::Stage::VERTEX);
    EXPECT_FALSE(shader);
    EXPECT_STREQ(SDL_GetError(), "Invalid GPU device");
}

namespace {

// Creates a device and a temporary directory for each test, or skips the test if no driver works on this machine
class GPUShaderLoadWithDeviceTest : public ::testing::Test {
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
        dir_ = std::filesystem::temp_directory_path() /
               ("Sdlx-GPUShaderLoad-" + std::string(::testing::UnitTest::GetInstance()->current_test_info()->name()));
        std::error_code ec;
        std::filesystem::remove_all(dir_, ec);
        std::filesystem::create_directories(dir_, ec);
        dirCreated_ = true;
    }

    void TearDown() override {
        vertexShader_.reset();
        fragmentShader_.reset();
        pipeline_.reset();
        device_.reset();
        if (dirCreated_) {
            std::error_code ec;
            std::filesystem::remove_all(dir_, ec);
        }
        if (videoInitialized_) {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

    // Skips the test unless the shader files written by writeFiles suit this device
    bool diskSupported() const {
        Sdlx::GPUDevice::ShaderFormat const formats = device_.getShaderFormats();
        return !Sdlx::hasAny(formats, Sdlx::GPUDevice::ShaderFormat::SPIRV) &&
               Sdlx::hasAny(formats, Sdlx::GPUDevice::ShaderFormat::DXIL | Sdlx::GPUDevice::ShaderFormat::MSL);
    }

    // Skips the test unless the device accepts one of the in-memory test shaders
    bool memorySupported() const {
        return Sdlx::hasAny(device_.getShaderFormats(), Sdlx::GPUDevice::ShaderFormat::DXIL |
                                                            Sdlx::GPUDevice::ShaderFormat::MSL |
                                                            Sdlx::GPUDevice::ShaderFormat::DXBC);
    }

    void writeFiles() {
        namespace S = GPUTestShaders;
        auto const save = [this](char const *file, void const *data, std::size_t size) {
            ASSERT_TRUE(GPUTestShaders::saveFile(dir_ / file, data, size)) << SDL_GetError();
        };
        save("fullscreen.dxil", S::FULLSCREEN_DXIL, sizeof(S::FULLSCREEN_DXIL));
        save("fullscreen.msl", S::FULLSCREEN_MSL, std::strlen(S::FULLSCREEN_MSL));
        save("red.dxil", S::RED_DXIL, sizeof(S::RED_DXIL));
        save("red.msl", S::RED_MSL, std::strlen(S::RED_MSL));
    }

    // The expected format and code size of the red shader loaded from disk
    void expectRedFromDisk(GPUShader const &shader) const {
        ASSERT_TRUE(shader) << SDL_GetError();
        if (Sdlx::hasAny(device_.getShaderFormats(), Sdlx::GPUDevice::ShaderFormat::DXIL)) {
            EXPECT_EQ(shader.getInfo().format, SDL_GPU_SHADERFORMAT_DXIL);
            EXPECT_EQ(shader.getInfo().code_size, sizeof(GPUTestShaders::RED_DXIL));
        } else {
            EXPECT_EQ(shader.getInfo().format, SDL_GPU_SHADERFORMAT_MSL);
            EXPECT_EQ(shader.getInfo().code_size, std::strlen(GPUTestShaders::RED_MSL));
        }
    }

    GPUDevice device_;
    GPUShader vertexShader_;
    GPUShader fragmentShader_;
    GPUGraphicsPipeline pipeline_;
    std::filesystem::path dir_;

  private:
    bool videoInitialized_ = false;
    bool dirCreated_ = false;
};

} // namespace

TEST_F(GPUShaderLoadWithDeviceTest, MissingFileFails) {
    if (!diskSupported()) {
        GTEST_SKIP() << "The device does not suit the disk tests";
    }
    SDL_ClearError();
    GPUShader shader = GPUShader::load(device_, dir_.u8string(), "missing", Sdlx::GPUShader::Stage::VERTEX);
    EXPECT_FALSE(shader);
    EXPECT_STRNE(SDL_GetError(), "");
}

TEST_F(GPUShaderLoadWithDeviceTest, DiskLoadCreatesAShader) {
    if (!diskSupported()) {
        GTEST_SKIP() << "The device does not suit the disk tests";
    }
    writeFiles();
    GPUShader shader = GPUShader::load(device_, dir_.u8string(), "red", Sdlx::GPUShader::Stage::FRAGMENT, 0, 0, 0, 1);
    expectRedFromDisk(shader);
    EXPECT_EQ(shader.getInfo().stage, SDL_GPU_SHADERSTAGE_FRAGMENT);
    EXPECT_EQ(shader.getInfo().num_samplers, 0u);
    EXPECT_EQ(shader.getInfo().num_storage_textures, 0u);
    EXPECT_EQ(shader.getInfo().num_storage_buffers, 0u);
    EXPECT_EQ(shader.getInfo().num_uniform_buffers, 1u);
    EXPECT_EQ(shader.getInfo().entrypoint, nullptr);
    EXPECT_EQ(shader.getInfo().code, nullptr);
}

TEST_F(GPUShaderLoadWithDeviceTest, DiskLoadAcceptsATrailingSlash) {
    if (!diskSupported()) {
        GTEST_SKIP() << "The device does not suit the disk tests";
    }
    writeFiles();
    GPUShader shader =
        GPUShader::load(device_, dir_.u8string() + "/", "red", Sdlx::GPUShader::Stage::FRAGMENT, 0, 0, 0, 1);
    expectRedFromDisk(shader);
}

TEST_F(GPUShaderLoadWithDeviceTest, MemoryLoadPicksTheFirstAcceptedFormat) {
    if (!memorySupported()) {
        GTEST_SKIP() << "The device accepts none of DXIL, MSL and DXBC";
    }
    GPUShaderBlobs const blobs = GPUTestShaders::fullscreenBlobs();
    GPUShader shader = GPUShader::load(device_, blobs, Sdlx::GPUShader::Stage::VERTEX);
    ASSERT_TRUE(shader) << SDL_GetError();
    Sdlx::GPUDevice::ShaderFormat const formats = device_.getShaderFormats();
    if (Sdlx::hasAny(formats, Sdlx::GPUDevice::ShaderFormat::DXIL)) {
        EXPECT_EQ(shader.getInfo().format, SDL_GPU_SHADERFORMAT_DXIL);
        EXPECT_EQ(shader.getInfo().code_size, blobs.dxil.size);
    } else if (Sdlx::hasAny(formats, Sdlx::GPUDevice::ShaderFormat::MSL)) {
        EXPECT_EQ(shader.getInfo().format, SDL_GPU_SHADERFORMAT_MSL);
        EXPECT_EQ(shader.getInfo().code_size, blobs.msl.size);
    } else {
        EXPECT_EQ(shader.getInfo().format, SDL_GPU_SHADERFORMAT_DXBC);
        EXPECT_EQ(shader.getInfo().code_size, blobs.dxbc.size);
    }
}

TEST_F(GPUShaderLoadWithDeviceTest, MemoryLoadWithOnlyDxbc) {
    if (!memorySupported()) {
        GTEST_SKIP() << "The device accepts none of DXIL, MSL and DXBC";
    }
    GPUShaderBlobs blobs;
    blobs.dxbc = GPUTestShaders::fullscreenBlobs().dxbc;
    SDL_ClearError();
    GPUShader shader = GPUShader::load(device_, blobs, Sdlx::GPUShader::Stage::VERTEX);
    if (Sdlx::hasAny(device_.getShaderFormats(), Sdlx::GPUDevice::ShaderFormat::DXBC)) {
        ASSERT_TRUE(shader) << SDL_GetError();
        EXPECT_EQ(shader.getInfo().format, SDL_GPU_SHADERFORMAT_DXBC);
    } else {
        EXPECT_FALSE(shader);
        EXPECT_STREQ(SDL_GetError(), "The device accepts none of the given shader formats");
    }
}

TEST_F(GPUShaderLoadWithDeviceTest, MemoryLoadWithOnlyMsl) {
    if (!memorySupported()) {
        GTEST_SKIP() << "The device accepts none of DXIL, MSL and DXBC";
    }
    GPUShaderBlobs blobs;
    blobs.msl = GPUTestShaders::fullscreenBlobs().msl;
    SDL_ClearError();
    GPUShader shader = GPUShader::load(device_, blobs, Sdlx::GPUShader::Stage::VERTEX);
    if (Sdlx::hasAny(device_.getShaderFormats(), Sdlx::GPUDevice::ShaderFormat::MSL)) {
        ASSERT_TRUE(shader) << SDL_GetError();
        EXPECT_EQ(shader.getInfo().format, SDL_GPU_SHADERFORMAT_MSL);
    } else {
        EXPECT_FALSE(shader);
        EXPECT_STREQ(SDL_GetError(), "The device accepts none of the given shader formats");
    }
}

TEST_F(GPUShaderLoadWithDeviceTest, MemoryLoadWithNoBlobsFails) {
    GPUShaderBlobs const blobs;
    SDL_ClearError();
    GPUShader shader = GPUShader::load(device_, blobs, Sdlx::GPUShader::Stage::VERTEX);
    EXPECT_FALSE(shader);
    EXPECT_STREQ(SDL_GetError(), "The device accepts none of the given shader formats");
}

TEST_F(GPUShaderLoadWithDeviceTest, LoadedShadersCreateAPipeline) {
    if (!diskSupported()) {
        GTEST_SKIP() << "The device does not suit the disk tests";
    }
    writeFiles();
    vertexShader_ = GPUShader::load(device_, dir_.u8string(), "fullscreen", Sdlx::GPUShader::Stage::VERTEX);
    fragmentShader_ = GPUShader::load(device_, dir_.u8string(), "red", Sdlx::GPUShader::Stage::FRAGMENT);
    ASSERT_TRUE(vertexShader_) << SDL_GetError();
    ASSERT_TRUE(fragmentShader_) << SDL_GetError();

    SDL_GPUColorTargetDescription colorTarget{};
    colorTarget.format = TARGET_FORMAT;
    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_shader = vertexShader_.get();
    info.fragment_shader = fragmentShader_.get();
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    info.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
    info.target_info.color_target_descriptions = &colorTarget;
    info.target_info.num_color_targets = 1;
    pipeline_ = GPUGraphicsPipeline(device_, info);
    EXPECT_TRUE(pipeline_) << SDL_GetError();
    pipeline_.reset();
}
