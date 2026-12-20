// Tests Camera and Camera::Frame; runs headless with the dummy camera driver, and tests that need a camera skip.

#include <Sdlx/Camera.h>

#include <SDL3/SDL.h>

#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

static_assert(
    std::is_same_v<decltype(std::declval<Sdlx::Camera::Frame const &>().getTimestamp()), std::chrono::nanoseconds>,
    "A frame's capture time is a std::chrono duration");
static_assert(std::is_copy_constructible_v<Sdlx::Camera>);
static_assert(std::is_copy_assignable_v<Sdlx::Camera>);
static_assert(std::is_nothrow_move_constructible_v<Sdlx::Camera>);
static_assert(std::is_nothrow_move_assignable_v<Sdlx::Camera>);
static_assert(!std::is_convertible_v<Sdlx::Camera, bool>);

static_assert(!std::is_copy_constructible_v<Sdlx::Camera::Frame>);
static_assert(!std::is_copy_assignable_v<Sdlx::Camera::Frame>);
static_assert(std::is_nothrow_move_constructible_v<Sdlx::Camera::Frame>);
static_assert(std::is_nothrow_move_assignable_v<Sdlx::Camera::Frame>);
static_assert(!std::is_convertible_v<Sdlx::Camera::Frame, bool>);
static_assert(std::is_default_constructible_v<Sdlx::Camera::Frame>);

namespace {

// Forces the dummy camera driver, initializes the camera subsystem for each test and quits SDL afterwards.
class CameraFixture : public ::testing::Test {
  protected:
    void SetUp() override {
        SDL_SetHintWithPriority(SDL_HINT_CAMERA_DRIVER, "dummy", SDL_HINT_OVERRIDE);
        if (!SDL_InitSubSystem(SDL_INIT_CAMERA))
            GTEST_SKIP() << SDL_GetError();
        char const *driver = SDL_GetCurrentCameraDriver();
        if (driver == nullptr || std::string(driver) != "dummy")
            GTEST_SKIP() << "Camera driver is not dummy";
    }
    void TearDown() override { SDL_Quit(); }
    // Returns the first enumerated camera ID, or 0 when there is none.
    static SDL_CameraID firstCamera();
    // Waits up to 5 s for a frame; returns an empty Frame on timeout.
    static Sdlx::Camera::Frame waitForFrame(Sdlx::Camera const &camera);
};

SDL_CameraID CameraFixture::firstCamera() {
    int count = 0;
    SDL_CameraID *ids = SDL_GetCameras(&count);
    SDL_CameraID id = 0;
    if (ids != nullptr && count > 0)
        id = ids[0];
    SDL_free(ids);
    return id;
}

Sdlx::Camera::Frame CameraFixture::waitForFrame(Sdlx::Camera const &camera) {
    std::uint64_t const start = SDL_GetTicks();
    while (SDL_GetTicks() - start < 5000) {
        SDL_PumpEvents();
        Sdlx::Camera::Frame frame = camera.acquireFrame();
        if (frame)
            return frame;
        SDL_Delay(10);
    }
    return {};
}

class CameraTest : public CameraFixture {};

class CameraFrameTest : public CameraFixture {};

constexpr char const *invalidCamera = "Parameter 'camera' is invalid";
constexpr char const *invalidIndex = "Parameter 'index' is invalid";
constexpr char const *invalidFrame = "Parameter 'frame' is invalid";
constexpr char const *invalidDevice = "Invalid camera device instance ID";
constexpr char const *notInitialized = "Camera subsystem is not initialized";

} // namespace

TEST_F(CameraTest, EmptyObject) {
    Sdlx::Camera c;
    EXPECT_FALSE(c);
    EXPECT_EQ(c.get(), nullptr);
    EXPECT_EQ(c.release(), nullptr);

    c.reset();
    EXPECT_FALSE(c);

    Sdlx::Camera copy(c);
    EXPECT_FALSE(copy);
    Sdlx::Camera moved(std::move(c));
    EXPECT_FALSE(moved);
    copy = moved;
    EXPECT_FALSE(copy);
    copy = std::move(moved);
    EXPECT_FALSE(copy);
}

TEST_F(CameraTest, EmptyMembersFail) {
    Sdlx::Camera c;

    SDL_ClearError();
    EXPECT_EQ(c.getID(), 0u);
    EXPECT_STREQ(SDL_GetError(), invalidCamera);

    SDL_CameraSpec spec;
    std::memset(&spec, 0xAB, sizeof(spec));
    SDL_ClearError();
    EXPECT_FALSE(c.getFormat(spec));
    EXPECT_STREQ(SDL_GetError(), invalidCamera);
    EXPECT_EQ(spec.format, SDL_PIXELFORMAT_UNKNOWN);
    EXPECT_EQ(spec.colorspace, SDL_COLORSPACE_UNKNOWN);
    EXPECT_EQ(spec.width, 0);
    EXPECT_EQ(spec.height, 0);
    EXPECT_EQ(spec.framerate_numerator, 0);
    EXPECT_EQ(spec.framerate_denominator, 0);

    SDL_ClearError();
    EXPECT_EQ(c.getProperties().get(), 0u);
    EXPECT_STREQ(SDL_GetError(), invalidCamera);

    SDL_ClearError();
    EXPECT_EQ(c.getPermissionState(), Sdlx::Camera::PermissionState::DENIED);
    EXPECT_STREQ(SDL_GetError(), invalidCamera);

    SDL_ClearError();
    Sdlx::Camera::Frame frame = c.acquireFrame();
    EXPECT_FALSE(frame);
    EXPECT_STREQ(SDL_GetError(), invalidCamera);
}

TEST_F(CameraTest, Drivers) {
    int const n = Sdlx::Camera::getNumDrivers();
    EXPECT_GE(n, 1);
    bool foundDummy = false;
    for (int i = 0; i < n; ++i) {
        char const *name = Sdlx::Camera::getDriverName(i);
        ASSERT_NE(name, nullptr);
        if (std::string(name) == "dummy")
            foundDummy = true;
    }
    EXPECT_TRUE(foundDummy);

    char const *current = Sdlx::Camera::getCurrentDriver();
    ASSERT_NE(current, nullptr);
    EXPECT_STREQ(current, "dummy");

    SDL_ClearError();
    EXPECT_EQ(Sdlx::Camera::getDriverName(-1), nullptr);
    EXPECT_STREQ(SDL_GetError(), invalidIndex);

    SDL_ClearError();
    EXPECT_EQ(Sdlx::Camera::getDriverName(n), nullptr);
    EXPECT_STREQ(SDL_GetError(), invalidIndex);
}

TEST_F(CameraTest, GetAllMatchesSdl) {
    std::vector<SDL_CameraID> const all = Sdlx::Camera::getAll();

    int count = 0;
    SDL_CameraID *raw = SDL_GetCameras(&count);
    ASSERT_NE(raw, nullptr);
    ASSERT_EQ(all.size(), static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i)
        EXPECT_EQ(all[static_cast<std::size_t>(i)], raw[i]);
    SDL_free(raw);
}

TEST_F(CameraTest, InvalidID) {
    std::vector<SDL_CameraID> const all = Sdlx::Camera::getAll();
    SDL_CameraID unknown = 0x7fffffff;
    for (SDL_CameraID id : all) {
        if (id >= unknown)
            unknown = id + 1;
    }

    for (SDL_CameraID id : {SDL_CameraID{0}, unknown}) {
        SDL_ClearError();
        Sdlx::Camera c = Sdlx::Camera::open(id);
        EXPECT_FALSE(c);
        EXPECT_STREQ(SDL_GetError(), invalidDevice);

        SDL_ClearError();
        EXPECT_EQ(Sdlx::Camera::getNameForID(id), "");
        EXPECT_STREQ(SDL_GetError(), invalidDevice);

        SDL_ClearError();
        EXPECT_EQ(Sdlx::Camera::getPositionForID(id), Sdlx::Camera::Position::UNKNOWN);
        EXPECT_STREQ(SDL_GetError(), invalidDevice);

        SDL_ClearError();
        EXPECT_TRUE(Sdlx::Camera::getSupportedFormatsForID(id).empty());
        EXPECT_STREQ(SDL_GetError(), invalidDevice);
    }
}

TEST_F(CameraTest, NotInitialized) {
    SDL_Quit();
    EXPECT_TRUE(Sdlx::Camera::getAll().empty());
    EXPECT_EQ(Sdlx::Camera::getCurrentDriver(), nullptr);

    SDL_ClearError();
    EXPECT_EQ(Sdlx::Camera::getNameForID(1), "");
    EXPECT_STREQ(SDL_GetError(), notInitialized);
}

TEST_F(CameraTest, OpenReal) {
    SDL_CameraID const id = firstCamera();
    if (id == 0)
        GTEST_SKIP() << "No camera";

    Sdlx::Camera c = Sdlx::Camera::open(id);
    ASSERT_TRUE(c);
    EXPECT_EQ(c.getID(), id);
}

TEST_F(CameraTest, CopiesShareCamera) {
    SDL_CameraID const id = firstCamera();
    if (id == 0)
        GTEST_SKIP() << "No camera";

    Sdlx::Camera a = Sdlx::Camera::open(id);
    ASSERT_TRUE(a);
    Sdlx::Camera b = a;
    EXPECT_EQ(a.get(), b.get());
    a.reset();
    EXPECT_FALSE(a);
    EXPECT_TRUE(b);
}

TEST_F(CameraTest, ReleaseReal) {
    SDL_CameraID const id = firstCamera();
    if (id == 0)
        GTEST_SKIP() << "No camera";

    Sdlx::Camera a = Sdlx::Camera::open(id);
    ASSERT_TRUE(a);
    Sdlx::Camera b = a;
    SDL_Camera *raw = a.release();
    EXPECT_NE(raw, nullptr);
    EXPECT_FALSE(a);
    EXPECT_FALSE(b);
    SDL_CloseCamera(raw);
}

TEST_F(CameraTest, SupportedFormatsReal) {
    SDL_CameraID const id = firstCamera();
    if (id == 0)
        GTEST_SKIP() << "No camera";

    int count = 0;
    SDL_CameraSpec **specs = SDL_GetCameraSupportedFormats(id, &count);
    ASSERT_NE(specs, nullptr);
    EXPECT_EQ(Sdlx::Camera::getSupportedFormatsForID(id).size(), static_cast<std::size_t>(count));
    SDL_free(specs);
}

TEST_F(CameraTest, PermissionReal) {
    SDL_CameraID const id = firstCamera();
    if (id == 0)
        GTEST_SKIP() << "No camera";

    Sdlx::Camera c = Sdlx::Camera::open(id);
    ASSERT_TRUE(c);
    std::uint64_t const start = SDL_GetTicks();
    while (c.getPermissionState() == Sdlx::Camera::PermissionState::PENDING && SDL_GetTicks() - start < 5000) {
        SDL_PumpEvents();
        SDL_Delay(10);
    }
    Sdlx::Camera::PermissionState const state = c.getPermissionState();
    EXPECT_TRUE(state == Sdlx::Camera::PermissionState::APPROVED || state == Sdlx::Camera::PermissionState::DENIED);
}

TEST_F(CameraTest, SecondOpenFails) {
    SDL_CameraID const id = firstCamera();
    if (id == 0)
        GTEST_SKIP() << "No camera";

    Sdlx::Camera first = Sdlx::Camera::open(id);
    ASSERT_TRUE(first);
    SDL_ClearError();
    Sdlx::Camera second = Sdlx::Camera::open(id);
    EXPECT_FALSE(second);
    EXPECT_STREQ(SDL_GetError(), "Camera already opened");
}

TEST_F(CameraFrameTest, EmptyFrame) {
    Sdlx::Camera::Frame f;
    EXPECT_FALSE(f);
    EXPECT_FALSE(f.surface());
    EXPECT_EQ(f.getTimestamp(), std::chrono::nanoseconds::zero());

    SDL_ClearError();
    EXPECT_FALSE(f.copy());
    EXPECT_STREQ(SDL_GetError(), invalidFrame);

    f.reset();
    EXPECT_FALSE(f);

    Sdlx::Camera::Frame moved(std::move(f));
    EXPECT_FALSE(moved);
    f = std::move(moved);
    EXPECT_FALSE(f);
}

TEST_F(CameraFrameTest, AcquireAndRelease) {
    SDL_CameraID const id = firstCamera();
    if (id == 0)
        GTEST_SKIP() << "No camera";

    Sdlx::Camera c = Sdlx::Camera::open(id);
    ASSERT_TRUE(c);
    Sdlx::Camera::Frame frame = waitForFrame(c);
    ASSERT_TRUE(frame);
    EXPECT_NE(frame.surface().get(), nullptr);
    frame.reset();
    EXPECT_FALSE(frame);
}

TEST_F(CameraFrameTest, FrameSurfaceEmptiesAtEnd) {
    SDL_CameraID const id = firstCamera();
    if (id == 0)
        GTEST_SKIP() << "No camera";

    Sdlx::Camera c = Sdlx::Camera::open(id);
    ASSERT_TRUE(c);
    Sdlx::Camera::Frame frame = waitForFrame(c);
    ASSERT_TRUE(frame);
    Sdlx::Surface s = frame.surface();
    EXPECT_TRUE(s);
    frame.reset();
    EXPECT_FALSE(s);
}

TEST_F(CameraFrameTest, CopyOwnsPixels) {
    SDL_CameraID const id = firstCamera();
    if (id == 0)
        GTEST_SKIP() << "No camera";

    Sdlx::Camera c = Sdlx::Camera::open(id);
    ASSERT_TRUE(c);
    Sdlx::Camera::Frame frame = waitForFrame(c);
    ASSERT_TRUE(frame);
    int const w = frame.surface().get()->w;
    int const h = frame.surface().get()->h;
    Sdlx::Surface copy = frame.copy();
    ASSERT_TRUE(copy);
    frame.reset();
    ASSERT_TRUE(copy);
    EXPECT_EQ(copy.get()->w, w);
    EXPECT_EQ(copy.get()->h, h);
}

TEST_F(CameraFrameTest, NoFrameReadyLeavesNoError) {
    SDL_CameraID const id = firstCamera();
    if (id == 0)
        GTEST_SKIP() << "No camera";

    Sdlx::Camera c = Sdlx::Camera::open(id);
    ASSERT_TRUE(c);
    Sdlx::Camera::Frame frame = c.acquireFrame();
    if (!frame) {
        std::string const error = SDL_GetError();
        EXPECT_TRUE(error.empty() || error == "Camera permission has not been granted") << error;
    }
}
