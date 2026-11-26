// Tests for GPUShader, the owning SDL_GPUShader wrapper. These run headless: they create a GPU device without a
// window. A machine without a usable GPU driver (such as a CI runner with no GPU) can't create a device, so the tests
// that need one are skipped there.
//
// A shader needs compiled code in a format the device accepts. These tests carry the same trivial vertex shader as
// DXBC (accepted by every Direct3D 12 device) and as MSL source (for Metal). A device that accepts neither, such as a
// Vulkan device (SPIR-V only), skips the tests that create shaders.
//
// SDL can't tell whether a shader has been released, so the ownership tests check only which pointers each GPUShader
// holds.

#include <Sdlx/GPUDevice.h>
#include <Sdlx/GPUShader.h>

#include <gtest/gtest.h>

#include <cstring>
#include <type_traits>
#include <utility>

using Sdlx::GPUDevice;
using Sdlx::GPUShader;

static_assert(!std::is_copy_constructible_v<GPUShader>, "GPUShader must not be copyable");
static_assert(!std::is_copy_assignable_v<GPUShader>, "GPUShader must not be copyable");
static_assert(std::is_nothrow_move_constructible_v<GPUShader>, "GPUShader must be nothrow movable");
static_assert(std::is_nothrow_move_assignable_v<GPUShader>, "GPUShader must be nothrow movable");
static_assert(std::is_nothrow_swappable_v<GPUShader>, "GPUShader must be nothrow swappable");
static_assert(!std::is_convertible_v<GPUShader, bool>, "operator bool must be explicit");
static_assert(std::is_constructible_v<GPUShader, GPUDevice const &, SDL_GPUShaderCreateInfo const &>,
              "GPUShader must be created from a GPUDevice");
static_assert(!std::is_constructible_v<GPUShader, SDL_GPUDevice *, SDL_GPUShaderCreateInfo const &>,
              "GPUShader must not be created from a raw device");
static_assert(std::is_constructible_v<GPUShader, GPUDevice const &, SDL_GPUShader *>,
              "GPUShader must adopt a shader with a GPUDevice");
static_assert(!std::is_constructible_v<GPUShader, SDL_GPUDevice *, SDL_GPUShader *>,
              "GPUShader must not adopt a shader with a raw device");

namespace
{

constexpr SDL_GPUShaderFormat ALL_FORMATS = SDL_GPU_SHADERFORMAT_PRIVATE | SDL_GPU_SHADERFORMAT_SPIRV |
                                            SDL_GPU_SHADERFORMAT_DXBC | SDL_GPU_SHADERFORMAT_DXIL |
                                            SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_METALLIB;

// The test vertex shader, in HLSL:
//
//     float4 main(uint id : SV_VertexID) : SV_Position
//     {
//         return float4(float(id & 1u), float(id >> 1u), 0.0, 1.0);
//     }
//
// compiled with the Windows SDK's fxc: fxc -nologo -T vs_5_1 -E main -Fo test.dxbc test.hlsl
Uint8 const VERTEX_DXBC[] = {
    0x44, 0x58, 0x42, 0x43, 0xf4, 0x8e, 0xa8, 0xc5, 0x1a, 0x34, 0x20, 0xeb, 0xa5, 0x97, 0xed, 0x9f,
    0xa5, 0xaa, 0x38, 0xd5, 0x01, 0x00, 0x00, 0x00, 0x64, 0x02, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00,
    0x34, 0x00, 0x00, 0x00, 0xa0, 0x00, 0x00, 0x00, 0xd4, 0x00, 0x00, 0x00, 0x08, 0x01, 0x00, 0x00,
    0xc8, 0x01, 0x00, 0x00, 0x52, 0x44, 0x45, 0x46, 0x64, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3c, 0x00, 0x00, 0x00, 0x01, 0x05, 0xfe, 0xff,
    0x00, 0x05, 0x00, 0x00, 0x3c, 0x00, 0x00, 0x00, 0x13, 0x13, 0x44, 0x25, 0x3c, 0x00, 0x00, 0x00,
    0x18, 0x00, 0x00, 0x00, 0x28, 0x00, 0x00, 0x00, 0x28, 0x00, 0x00, 0x00, 0x24, 0x00, 0x00, 0x00,
    0x0c, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x4d, 0x69, 0x63, 0x72, 0x6f, 0x73, 0x6f, 0x66,
    0x74, 0x20, 0x28, 0x52, 0x29, 0x20, 0x48, 0x4c, 0x53, 0x4c, 0x20, 0x53, 0x68, 0x61, 0x64, 0x65,
    0x72, 0x20, 0x43, 0x6f, 0x6d, 0x70, 0x69, 0x6c, 0x65, 0x72, 0x20, 0x31, 0x30, 0x2e, 0x31, 0x00,
    0x49, 0x53, 0x47, 0x4e, 0x2c, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00,
    0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x06, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x01, 0x01, 0x00, 0x00, 0x53, 0x56, 0x5f, 0x56, 0x65, 0x72, 0x74, 0x65,
    0x78, 0x49, 0x44, 0x00, 0x4f, 0x53, 0x47, 0x4e, 0x2c, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
    0x08, 0x00, 0x00, 0x00, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
    0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0f, 0x00, 0x00, 0x00, 0x53, 0x56, 0x5f, 0x50,
    0x6f, 0x73, 0x69, 0x74, 0x69, 0x6f, 0x6e, 0x00, 0x53, 0x48, 0x45, 0x58, 0xb8, 0x00, 0x00, 0x00,
    0x51, 0x00, 0x01, 0x00, 0x2e, 0x00, 0x00, 0x00, 0x6a, 0x08, 0x00, 0x01, 0x60, 0x00, 0x00, 0x04,
    0x12, 0x10, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x06, 0x00, 0x00, 0x00, 0x67, 0x00, 0x00, 0x04,
    0xf2, 0x20, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x68, 0x00, 0x00, 0x02,
    0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x07, 0x12, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x0a, 0x10, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x40, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
    0x56, 0x00, 0x00, 0x05, 0x12, 0x20, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0a, 0x00, 0x10, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x55, 0x00, 0x00, 0x07, 0x12, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x0a, 0x10, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x40, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
    0x56, 0x00, 0x00, 0x05, 0x22, 0x20, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0a, 0x00, 0x10, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x36, 0x00, 0x00, 0x08, 0xc2, 0x20, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x02, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x80, 0x3f, 0x3e, 0x00, 0x00, 0x01, 0x53, 0x54, 0x41, 0x54, 0x94, 0x00, 0x00, 0x00,
    0x06, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00,
};

// The same shader in MSL. Metal reserves the name main, so the entry point is main0.
char const VERTEX_MSL[] = "#include <metal_stdlib>\n"
                          "using namespace metal;\n"
                          "vertex float4 main0(uint id [[vertex_id]])\n"
                          "{\n"
                          "    return float4(float(id & 1u), float(id >> 1u), 0.0, 1.0);\n"
                          "}\n";

// Returns the description of the test vertex shader in a format the device accepts, or one with a null code pointer
// if the device accepts neither format
SDL_GPUShaderCreateInfo vertexShaderInfo(SDL_GPUShaderFormat formats)
{
    SDL_GPUShaderCreateInfo info{};
    info.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    if (formats & SDL_GPU_SHADERFORMAT_DXBC)
    {
        info.format = SDL_GPU_SHADERFORMAT_DXBC;
        info.code = VERTEX_DXBC;
        info.code_size = sizeof(VERTEX_DXBC);
        info.entrypoint = "main";
    }
    else if (formats & SDL_GPU_SHADERFORMAT_MSL)
    {
        info.format = SDL_GPU_SHADERFORMAT_MSL;
        info.code = reinterpret_cast<Uint8 const *>(VERTEX_MSL);
        info.code_size = std::strlen(VERTEX_MSL);
        info.entrypoint = "main0";
    }
    return info;
}

} // namespace

// These need no device.

TEST(GPUShaderTest, DefaultOwnsNothing)
{
    GPUShader s;
    EXPECT_EQ(s.get(), nullptr);
    EXPECT_FALSE(s.getDevice());
    EXPECT_FALSE(s);
    EXPECT_EQ(s.getInfo().code_size, 0u);
    EXPECT_EQ(s.release(), nullptr);
}

TEST(GPUShaderTest, CreatingWithoutADeviceFails)
{
    GPUDevice none;
    GPUShader s(none, vertexShaderInfo(SDL_GPU_SHADERFORMAT_DXBC));
    EXPECT_FALSE(s);
    EXPECT_FALSE(s.getDevice());
    EXPECT_EQ(s.getInfo().code_size, 0u);
}

TEST(GPUShaderTest, TakingNothingOwnsNothing)
{
    GPUDevice none;
    GPUShader s(none, nullptr, vertexShaderInfo(SDL_GPU_SHADERFORMAT_DXBC));
    EXPECT_FALSE(s);
    EXPECT_FALSE(s.getDevice());
    EXPECT_EQ(s.getInfo().code_size, 0u);
}

TEST(GPUShaderTest, DestroyingNothingKeepsTheError)
{
    SDL_SetError("unchanged");
    {
        GPUShader s;
        s.reset();
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

namespace
{

// Creates a device for each test, or skips the test if no driver works on this machine or the device accepts none of
// the test shader's formats
class GPUShaderWithDeviceTest : public ::testing::Test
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
        info_ = vertexShaderInfo(device_.getShaderFormats());
        if (info_.code == nullptr)
        {
            GTEST_SKIP() << "The device (" << device_.getDriver() << ") accepts none of the test shader's formats";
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

    // Returns a new shader
    SDL_GPUShader *newShader() const { return SDL_CreateGPUShader(device_.get(), &info_); }

    GPUDevice device_;
    SDL_GPUShaderCreateInfo info_{}; // The test vertex shader, in a format the device accepts

  private:
    bool videoInitialized_ = false;
};

} // namespace

TEST_F(GPUShaderWithDeviceTest, CreatesAShader)
{
    SDL_GPUShaderCreateInfo info = info_;
    info.props = SDL_CreateProperties();
    GPUShader s(device_, info);
    SDL_DestroyProperties(info.props);
    ASSERT_TRUE(s) << SDL_GetError();
    EXPECT_EQ(s.getDevice().get(), device_.get());
    EXPECT_EQ(s.getInfo().stage, SDL_GPU_SHADERSTAGE_VERTEX);
    EXPECT_EQ(s.getInfo().format, info_.format);
    EXPECT_EQ(s.getInfo().code_size, info_.code_size);
    // The pointers may no longer be valid, so they aren't kept
    EXPECT_EQ(s.getInfo().code, nullptr);
    EXPECT_EQ(s.getInfo().entrypoint, nullptr);
    EXPECT_EQ(s.getInfo().props, 0u);
}

TEST_F(GPUShaderWithDeviceTest, DeviceCreatesAShader)
{
    GPUShader s = device_.createShader(info_);
    ASSERT_TRUE(s) << SDL_GetError();
    EXPECT_EQ(s.getDevice().get(), device_.get());
    EXPECT_EQ(s.getInfo().code_size, info_.code_size);
}

TEST_F(GPUShaderWithDeviceTest, CodeCanBeFreedAfterCreation)
{
    Uint8 *code = static_cast<Uint8 *>(SDL_malloc(info_.code_size));
    ASSERT_NE(code, nullptr);
    std::memcpy(code, info_.code, info_.code_size);
    SDL_GPUShaderCreateInfo info = info_;
    info.code = code;
    GPUShader s = device_.createShader(info);
    std::memset(code, 0, info_.code_size);
    SDL_free(code);
    ASSERT_TRUE(s) << SDL_GetError();
}

TEST_F(GPUShaderWithDeviceTest, TakesOwnership)
{
    SDL_GPUShader *raw = newShader();
    ASSERT_NE(raw, nullptr) << SDL_GetError();
    GPUShader s(device_, raw, info_);
    EXPECT_EQ(s.get(), raw);
    EXPECT_EQ(s.getDevice().get(), device_.get());
    EXPECT_EQ(s.getInfo().code_size, info_.code_size);
    EXPECT_EQ(s.getInfo().code, nullptr);

    SDL_GPUShader *unknown = newShader();
    ASSERT_NE(unknown, nullptr);
    GPUShader withoutInfo(device_, unknown);
    EXPECT_EQ(withoutInfo.getInfo().code_size, 0u);
}

TEST_F(GPUShaderWithDeviceTest, MoveConstructionTransfersOwnership)
{
    GPUShader a = device_.createShader(info_);
    ASSERT_TRUE(a);
    SDL_GPUShader *raw = a.get();
    GPUShader b(std::move(a));
    EXPECT_EQ(a.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_FALSE(a.getDevice());
    EXPECT_EQ(a.getInfo().code_size, 0u);
    EXPECT_EQ(b.get(), raw);
    EXPECT_EQ(b.getDevice().get(), device_.get());
    EXPECT_EQ(b.getInfo().code_size, info_.code_size);
}

TEST_F(GPUShaderWithDeviceTest, MoveAssignmentTransfersOwnership)
{
    GPUShader a = device_.createShader(info_);
    GPUShader b = device_.createShader(info_);
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    SDL_GPUShader *raw = b.get();
    a = std::move(b);
    EXPECT_EQ(a.get(), raw);
    EXPECT_EQ(b.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_FALSE(b.getDevice());
}

TEST_F(GPUShaderWithDeviceTest, SelfMoveAssignmentKeepsTheShader)
{
    GPUShader s = device_.createShader(info_);
    ASSERT_TRUE(s);
    SDL_GPUShader *raw = s.get();
    GPUShader &alias = s;
    s = std::move(alias);
    EXPECT_EQ(s.get(), raw);
    EXPECT_EQ(s.getDevice().get(), device_.get());
    EXPECT_EQ(s.getInfo().code_size, info_.code_size);
}

TEST_F(GPUShaderWithDeviceTest, ReleaseGivesUpOwnership)
{
    GPUShader s = device_.createShader(info_);
    ASSERT_TRUE(s);
    GPUDevice device = s.getDevice();
    SDL_GPUShader *raw = s.release();
    ASSERT_NE(raw, nullptr);
    EXPECT_FALSE(s);
    EXPECT_FALSE(s.getDevice());
    EXPECT_EQ(s.getInfo().code_size, 0u);
    SDL_ReleaseGPUShader(device.get(), raw);
}

TEST_F(GPUShaderWithDeviceTest, Reset)
{
    GPUShader s = device_.createShader(info_);
    ASSERT_TRUE(s);
    SDL_GPUShader *raw = newShader();
    ASSERT_NE(raw, nullptr);
    s.reset(device_, raw, info_);
    EXPECT_EQ(s.get(), raw);
    s.reset();
    EXPECT_FALSE(s);
    EXPECT_FALSE(s.getDevice());
    EXPECT_EQ(s.getInfo().code_size, 0u);
}

TEST_F(GPUShaderWithDeviceTest, ResetToTheSameShaderKeepsIt)
{
    GPUShader s = device_.createShader(info_);
    ASSERT_TRUE(s);
    SDL_GPUShader *raw = s.get();
    s.reset(device_, raw, info_);
    EXPECT_EQ(s.get(), raw);
    EXPECT_EQ(s.getDevice().get(), device_.get());
}

TEST_F(GPUShaderWithDeviceTest, SwapExchangesShaders)
{
    GPUShader a = device_.createShader(info_);
    GPUShader b;
    ASSERT_TRUE(a);
    SDL_GPUShader *raw = a.get();
    a.swap(b);
    EXPECT_EQ(a.get(), nullptr);
    EXPECT_EQ(b.get(), raw);
    EXPECT_EQ(b.getInfo().code_size, info_.code_size);
    using std::swap;
    swap(a, b);
    EXPECT_EQ(a.get(), raw);
    EXPECT_EQ(b.get(), nullptr);
}

namespace
{

// Each test ends with SDL fully quit, so the executable also passes as one process.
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
        info_ = vertexShaderInfo(device_.getShaderFormats());
        if (info_.code == nullptr)
        {
            GTEST_SKIP() << "The device (" << device_.getDriver() << ") accepts none of the test shader's formats";
        }
    }

    // Resources first, the device last; then SDL is fully quit.
    void TearDown() override
    {
        device_.reset();
        SDL_Quit();
    }

    GPUDevice device_;
    SDL_GPUShaderCreateInfo info_{}; // The test vertex shader, in a format the device accepts
};

} // namespace

TEST_F(GPUResourceLifetime, ShaderKeepsItsDeviceAlive)
{
    GPUShader v(device_, info_);
    ASSERT_TRUE(v) << SDL_GetError();
    GPUDevice observer = GPUDevice::borrow(device_.get());
    device_.reset();
    EXPECT_TRUE(observer);
    EXPECT_TRUE(v);
    EXPECT_EQ(v.getDevice().get(), observer.get());
    v.reset();
    EXPECT_FALSE(observer);
}

TEST_F(GPUResourceLifetime, ShaderIsEmptyAfterQuit)
{
    GPUShader v(device_, info_);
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

TEST_F(GPUResourceLifetime, ShaderGetDeviceSharesTheDevice)
{
    GPUShader v(device_, info_);
    ASSERT_TRUE(v) << SDL_GetError();
    GPUDevice d = v.getDevice();
    EXPECT_EQ(d.get(), device_.get());
    EXPECT_TRUE(d.owns());
    GPUShader empty;
    EXPECT_FALSE(empty.getDevice());
}
