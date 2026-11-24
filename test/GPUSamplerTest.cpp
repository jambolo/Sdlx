// Tests for GPUSampler, the owning SDL_GPUSampler wrapper. These run headless: they create a GPU device without a
// window. A machine without a usable GPU driver (such as a CI runner with no GPU) can't create a device, so the tests
// that need one are skipped there.
//
// SDL can't tell whether a sampler has been released, so the ownership tests check only which pointers each
// GPUSampler holds. Using a sampler needs a shader and a pipeline, so these tests don't sample a texture.

#include <Sdlx/GPUDevice.h>
#include <Sdlx/GPUSampler.h>

#include <gtest/gtest.h>

#include <type_traits>
#include <utility>

using Sdlx::GPUDevice;
using Sdlx::GPUSampler;

static_assert(!std::is_copy_constructible_v<GPUSampler>, "GPUSampler must not be copyable");
static_assert(!std::is_copy_assignable_v<GPUSampler>, "GPUSampler must not be copyable");
static_assert(std::is_nothrow_move_constructible_v<GPUSampler>, "GPUSampler must be nothrow movable");
static_assert(std::is_nothrow_move_assignable_v<GPUSampler>, "GPUSampler must be nothrow movable");
static_assert(std::is_nothrow_swappable_v<GPUSampler>, "GPUSampler must be nothrow swappable");
static_assert(!std::is_convertible_v<GPUSampler, bool>, "operator bool must be explicit");

namespace
{

constexpr SDL_GPUShaderFormat ALL_FORMATS = SDL_GPU_SHADERFORMAT_PRIVATE | SDL_GPU_SHADERFORMAT_SPIRV |
                                            SDL_GPU_SHADERFORMAT_DXBC | SDL_GPU_SHADERFORMAT_DXIL |
                                            SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_METALLIB;

// Returns the description of a sampler with a filter and address mode
SDL_GPUSamplerCreateInfo samplerInfo(SDL_GPUFilter filter = SDL_GPU_FILTER_LINEAR,
                                     SDL_GPUSamplerAddressMode addressMode = SDL_GPU_SAMPLERADDRESSMODE_REPEAT)
{
    SDL_GPUSamplerCreateInfo info{};
    info.min_filter = filter;
    info.mag_filter = filter;
    info.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    info.address_mode_u = addressMode;
    info.address_mode_v = addressMode;
    info.address_mode_w = addressMode;
    info.max_lod = 1000.0f;
    return info;
}

} // namespace

// These need no device.

TEST(GPUSamplerTest, DefaultOwnsNothing)
{
    GPUSampler s;
    EXPECT_EQ(s.get(), nullptr);
    EXPECT_EQ(s.getDevice(), nullptr);
    EXPECT_FALSE(s);
    EXPECT_EQ(s.getInfo().max_lod, 0.0f);
    EXPECT_EQ(s.release(), nullptr);
}

TEST(GPUSamplerTest, CreatingWithoutADeviceFails)
{
    GPUSampler s(nullptr, samplerInfo());
    EXPECT_FALSE(s);
    EXPECT_EQ(s.getDevice(), nullptr);
    EXPECT_EQ(s.getInfo().max_lod, 0.0f);
}

TEST(GPUSamplerTest, TakingNothingOwnsNothing)
{
    GPUSampler s(reinterpret_cast<SDL_GPUDevice *>(1), nullptr, samplerInfo());
    EXPECT_FALSE(s);
    EXPECT_EQ(s.getDevice(), nullptr);
    EXPECT_EQ(s.getInfo().max_lod, 0.0f);
}

TEST(GPUSamplerTest, DestroyingNothingKeepsTheError)
{
    SDL_SetError("unchanged");
    {
        GPUSampler s;
        s.reset();
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

namespace
{

// Creates a device for each test, or skips the test if no driver works on this machine
class GPUSamplerWithDeviceTest : public ::testing::Test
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

    // Returns a new sampler
    SDL_GPUSampler *newSampler() const
    {
        SDL_GPUSamplerCreateInfo const info = samplerInfo();
        return SDL_CreateGPUSampler(device_.get(), &info);
    }

    GPUDevice device_;

  private:
    bool videoInitialized_ = false;
};

} // namespace

TEST_F(GPUSamplerWithDeviceTest, CreatesASampler)
{
    SDL_GPUSamplerCreateInfo info = samplerInfo(SDL_GPU_FILTER_NEAREST, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE);
    info.props = SDL_CreateProperties();
    GPUSampler s(device_.get(), info);
    SDL_DestroyProperties(info.props);
    ASSERT_TRUE(s) << SDL_GetError();
    EXPECT_EQ(s.getDevice(), device_.get());
    EXPECT_EQ(s.getInfo().min_filter, SDL_GPU_FILTER_NEAREST);
    EXPECT_EQ(s.getInfo().address_mode_u, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE);
    EXPECT_EQ(s.getInfo().max_lod, 1000.0f);
    EXPECT_EQ(s.getInfo().props, 0u); // the properties may no longer exist
}

TEST_F(GPUSamplerWithDeviceTest, DeviceCreatesASampler)
{
    GPUSampler s = device_.createSampler(samplerInfo());
    ASSERT_TRUE(s) << SDL_GetError();
    EXPECT_EQ(s.getDevice(), device_.get());
    EXPECT_EQ(s.getInfo().min_filter, SDL_GPU_FILTER_LINEAR);
}

TEST_F(GPUSamplerWithDeviceTest, CreatesAComparisonSampler)
{
    SDL_GPUSamplerCreateInfo info = samplerInfo(SDL_GPU_FILTER_LINEAR, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE);
    info.enable_compare = true;
    info.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    GPUSampler s = device_.createSampler(info);
    ASSERT_TRUE(s) << SDL_GetError();
    EXPECT_TRUE(s.getInfo().enable_compare);
    EXPECT_EQ(s.getInfo().compare_op, SDL_GPU_COMPAREOP_LESS_OR_EQUAL);
}

TEST_F(GPUSamplerWithDeviceTest, TakesOwnership)
{
    SDL_GPUSampler *raw = newSampler();
    ASSERT_NE(raw, nullptr);
    GPUSampler s(device_.get(), raw, samplerInfo());
    EXPECT_EQ(s.get(), raw);
    EXPECT_EQ(s.getDevice(), device_.get());
    EXPECT_EQ(s.getInfo().max_lod, 1000.0f);

    SDL_GPUSampler *unknown = newSampler();
    ASSERT_NE(unknown, nullptr);
    GPUSampler withoutInfo(device_.get(), unknown);
    EXPECT_EQ(withoutInfo.getInfo().max_lod, 0.0f);
}

TEST_F(GPUSamplerWithDeviceTest, MoveConstructionTransfersOwnership)
{
    GPUSampler a = device_.createSampler(samplerInfo());
    ASSERT_TRUE(a);
    SDL_GPUSampler *raw = a.get();
    GPUSampler b(std::move(a));
    EXPECT_EQ(a.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_EQ(a.getDevice(), nullptr);
    EXPECT_EQ(a.getInfo().max_lod, 0.0f);
    EXPECT_EQ(b.get(), raw);
    EXPECT_EQ(b.getDevice(), device_.get());
    EXPECT_EQ(b.getInfo().max_lod, 1000.0f);
}

TEST_F(GPUSamplerWithDeviceTest, MoveAssignmentTransfersOwnership)
{
    GPUSampler a = device_.createSampler(samplerInfo());
    GPUSampler b = device_.createSampler(samplerInfo(SDL_GPU_FILTER_NEAREST));
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    SDL_GPUSampler *raw = b.get();
    a = std::move(b);
    EXPECT_EQ(a.get(), raw);
    EXPECT_EQ(a.getInfo().min_filter, SDL_GPU_FILTER_NEAREST);
    EXPECT_EQ(b.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_EQ(b.getDevice(), nullptr);
}

TEST_F(GPUSamplerWithDeviceTest, SelfMoveAssignmentKeepsTheSampler)
{
    GPUSampler s = device_.createSampler(samplerInfo());
    ASSERT_TRUE(s);
    SDL_GPUSampler *raw = s.get();
    GPUSampler &alias = s;
    s = std::move(alias);
    EXPECT_EQ(s.get(), raw);
    EXPECT_EQ(s.getDevice(), device_.get());
    EXPECT_EQ(s.getInfo().max_lod, 1000.0f);
}

TEST_F(GPUSamplerWithDeviceTest, ReleaseGivesUpOwnership)
{
    GPUSampler s = device_.createSampler(samplerInfo());
    ASSERT_TRUE(s);
    SDL_GPUDevice *device = s.getDevice();
    SDL_GPUSampler *raw = s.release();
    ASSERT_NE(raw, nullptr);
    EXPECT_FALSE(s);
    EXPECT_EQ(s.getDevice(), nullptr);
    EXPECT_EQ(s.getInfo().max_lod, 0.0f);
    SDL_ReleaseGPUSampler(device, raw);
}

TEST_F(GPUSamplerWithDeviceTest, Reset)
{
    GPUSampler s = device_.createSampler(samplerInfo());
    ASSERT_TRUE(s);
    SDL_GPUSampler *raw = newSampler();
    ASSERT_NE(raw, nullptr);
    s.reset(device_.get(), raw, samplerInfo(SDL_GPU_FILTER_NEAREST));
    EXPECT_EQ(s.get(), raw);
    EXPECT_EQ(s.getInfo().min_filter, SDL_GPU_FILTER_NEAREST);
    s.reset();
    EXPECT_FALSE(s);
    EXPECT_EQ(s.getDevice(), nullptr);
    EXPECT_EQ(s.getInfo().max_lod, 0.0f);
}

TEST_F(GPUSamplerWithDeviceTest, ResetToTheSameSamplerKeepsIt)
{
    GPUSampler s = device_.createSampler(samplerInfo());
    ASSERT_TRUE(s);
    SDL_GPUSampler *raw = s.get();
    s.reset(device_.get(), raw, samplerInfo());
    EXPECT_EQ(s.get(), raw);
    EXPECT_EQ(s.getDevice(), device_.get());
}

TEST_F(GPUSamplerWithDeviceTest, SwapExchangesSamplers)
{
    GPUSampler a = device_.createSampler(samplerInfo());
    GPUSampler b = device_.createSampler(samplerInfo(SDL_GPU_FILTER_NEAREST));
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    SDL_GPUSampler *first = a.get();
    SDL_GPUSampler *second = b.get();
    a.swap(b);
    EXPECT_EQ(a.get(), second);
    EXPECT_EQ(a.getInfo().min_filter, SDL_GPU_FILTER_NEAREST);
    EXPECT_EQ(b.get(), first);
    using std::swap;
    swap(a, b);
    EXPECT_EQ(a.get(), first);
    EXPECT_EQ(a.getInfo().min_filter, SDL_GPU_FILTER_LINEAR);
}
