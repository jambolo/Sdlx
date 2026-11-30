// Tests Camera lifetime and the SDL camera behavior it relies on; runs headless with the dummy camera driver.

#include <Sdlx/Camera.h>
#include <Sdlx/Surface.h>

#include "Lifetime.h"

#include <SDL3/SDL.h>

#include <gtest/gtest.h>

#include <atomic>
#include <string>

namespace
{

std::atomic<int> g_cleanups{0};

void SDLCALL countCleanup(void *, void *)
{
    ++g_cleanups;
}

// Forces the dummy camera driver, initializes the camera subsystem for each test and quits SDL afterwards.
class CameraFixture : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        g_cleanups = 0;
        SDL_SetHintWithPriority(SDL_HINT_CAMERA_DRIVER, "dummy", SDL_HINT_OVERRIDE);
        if (!SDL_InitSubSystem(SDL_INIT_CAMERA))
            GTEST_SKIP() << SDL_GetError();
        char const *driver = SDL_GetCurrentCameraDriver();
        if (driver == nullptr || std::string(driver) != "dummy")
            GTEST_SKIP() << "Camera driver is not dummy";
    }
    void TearDown() override
    {
        SDL_Quit();
    }
    // Returns the first enumerated camera ID, or 0 when there is none.
    static SDL_CameraID firstCamera()
    {
        int count = 0;
        SDL_CameraID *ids = SDL_GetCameras(&count);
        SDL_CameraID id = 0;
        if (ids != nullptr && count > 0)
            id = ids[0];
        SDL_free(ids);
        return id;
    }
    // Waits up to 5 s for a frame; returns an empty Frame on timeout.
    static Sdlx::Camera::Frame waitForFrame(Sdlx::Camera const &camera)
    {
        Uint64 const start = SDL_GetTicks();
        while (SDL_GetTicks() - start < 5000)
        {
            SDL_PumpEvents();
            Sdlx::Camera::Frame frame = camera.acquireFrame();
            if (frame)
                return frame;
            SDL_Delay(10);
        }
        return {};
    }
    // Waits up to 5 s for a raw frame; returns nullptr on timeout.
    static SDL_Surface *waitForRawFrame(SDL_Camera *camera)
    {
        Uint64 const start = SDL_GetTicks();
        while (SDL_GetTicks() - start < 5000)
        {
            SDL_PumpEvents();
            Uint64 timestamp = 0;
            SDL_Surface *frame = SDL_AcquireCameraFrame(camera, &timestamp);
            if (frame != nullptr)
                return frame;
            SDL_Delay(10);
        }
        return nullptr;
    }
};

class CameraLifetime : public CameraFixture
{
};

class CameraLifetimeSdlBehavior : public CameraFixture
{
};

char const *const notInitialized = "Camera subsystem is not initialized";
char const *const invalidID = "Invalid camera device instance ID";

} // namespace

TEST_F(CameraLifetime, OpenWithoutSubsystemDropsHold)
{
    SDL_Quit();
    SDL_SetHintWithPriority(SDL_HINT_CAMERA_DRIVER, "dummy", SDL_HINT_OVERRIDE);
    Sdlx::Camera c = Sdlx::Camera::open(1);
    EXPECT_FALSE(c);
    EXPECT_EQ(SDL_WasInit(SDL_INIT_CAMERA), 0u);
}

TEST_F(CameraLifetime, EndObservationEmptiesBorrowedSurface)
{
    SDL_Surface *raw = SDL_CreateSurface(4, 4, SDL_PIXELFORMAT_RGBA32);
    ASSERT_NE(raw, nullptr);
    Sdlx::Surface owner(raw);
    Sdlx::Surface b = Sdlx::Surface::borrow(raw);
    EXPECT_TRUE(b);
    Sdlx::detail::endObservation(SDL_GetSurfaceProperties(raw));
    EXPECT_FALSE(b);
    EXPECT_TRUE(owner);
    Sdlx::Surface again = Sdlx::Surface::borrow(raw);
    EXPECT_TRUE(again);
    Sdlx::detail::endObservation(0);
}

TEST_F(CameraLifetime, OwnerHoldsSubsystem)
{
    SDL_CameraID const id = firstCamera();
    if (id == 0)
        GTEST_SKIP() << "No camera";

    Sdlx::Camera c = Sdlx::Camera::open(id);
    ASSERT_TRUE(c);
    SDL_QuitSubSystem(SDL_INIT_CAMERA);
    EXPECT_NE(SDL_WasInit(SDL_INIT_CAMERA), 0u);
    EXPECT_TRUE(c);
    c.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_CAMERA), 0u);
}

TEST_F(CameraLifetime, EmptyAfterQuit)
{
    SDL_CameraID const id = firstCamera();
    if (id == 0)
        GTEST_SKIP() << "No camera";

    Sdlx::Camera c = Sdlx::Camera::open(id);
    ASSERT_TRUE(c);
    Sdlx::Camera::Frame frame = waitForFrame(c);
    if (!frame)
        GTEST_SKIP() << "No frame";
    SDL_Quit();
    EXPECT_FALSE(c);
    EXPECT_FALSE(frame);
    frame.reset();
    c.reset();
}

TEST_F(CameraLifetime, FrameKeepsCameraOpen)
{
    SDL_CameraID const id = firstCamera();
    if (id == 0)
        GTEST_SKIP() << "No camera";

    Sdlx::Camera c = Sdlx::Camera::open(id);
    ASSERT_TRUE(c);
    Sdlx::Camera::Frame frame = waitForFrame(c);
    if (!frame)
        GTEST_SKIP() << "No frame";
    c.reset();
    EXPECT_TRUE(frame.surface());
    frame.reset();
    Sdlx::Camera again = Sdlx::Camera::open(id);
    EXPECT_TRUE(again);
}

TEST_F(CameraLifetimeSdlBehavior, DummyDriverHasNoDevices)
{
    int count = -1;
    SDL_CameraID *ids = SDL_GetCameras(&count);
    EXPECT_NE(ids, nullptr);
    EXPECT_EQ(count, 0);
    SDL_free(ids);
}

TEST_F(CameraLifetimeSdlBehavior, NotInitializedErrors)
{
    SDL_Quit();
    int count = -1;
    SDL_ClearError();
    EXPECT_EQ(SDL_GetCameras(&count), nullptr);
    EXPECT_EQ(count, 0);
    EXPECT_STREQ(SDL_GetError(), notInitialized);
    SDL_ClearError();
    EXPECT_EQ(SDL_OpenCamera(1, nullptr), nullptr);
    EXPECT_STREQ(SDL_GetError(), notInitialized);
    SDL_ClearError();
    EXPECT_EQ(SDL_GetCameraName(1), nullptr);
    EXPECT_STREQ(SDL_GetError(), notInitialized);
}

TEST_F(CameraLifetimeSdlBehavior, InvalidIDErrors)
{
    int n = 0;
    SDL_ClearError();
    EXPECT_EQ(SDL_OpenCamera(0, nullptr), nullptr);
    EXPECT_STREQ(SDL_GetError(), invalidID);
    SDL_ClearError();
    EXPECT_EQ(SDL_GetCameraName(0), nullptr);
    EXPECT_STREQ(SDL_GetError(), invalidID);
    SDL_ClearError();
    EXPECT_EQ(SDL_GetCameraSupportedFormats(0, &n), nullptr);
    EXPECT_STREQ(SDL_GetError(), invalidID);
    SDL_ClearError();
    EXPECT_EQ(SDL_GetCameraPosition(0), SDL_CAMERA_POSITION_UNKNOWN);
    EXPECT_STREQ(SDL_GetError(), invalidID);
}

TEST_F(CameraLifetimeSdlBehavior, CloseNullIsSilent)
{
    SDL_SetError("before");
    SDL_CloseCamera(nullptr);
    EXPECT_STREQ(SDL_GetError(), "before");
}

TEST_F(CameraLifetimeSdlBehavior, ReleaseFrameNullIsSilent)
{
    SDL_SetError("before");
    SDL_ReleaseCameraFrame(nullptr, nullptr);
    EXPECT_STREQ(SDL_GetError(), "before");
}

TEST_F(CameraLifetimeSdlBehavior, ClearPropertyRunsCleanup)
{
    int value = 0;
    SDL_PropertiesID const props = SDL_CreateProperties();
    ASSERT_NE(props, 0u);
    ASSERT_TRUE(SDL_SetPointerPropertyWithCleanup(props, "probe", &value, countCleanup, nullptr));
    EXPECT_EQ(g_cleanups, 0);
    EXPECT_TRUE(SDL_ClearProperty(props, "probe"));
    EXPECT_EQ(g_cleanups, 1);
    SDL_DestroyProperties(props);
}

TEST_F(CameraLifetimeSdlBehavior, CloseDestroysFrameSurfaces)
{
    SDL_CameraID const id = firstCamera();
    if (id == 0)
        GTEST_SKIP() << "No camera";

    SDL_Camera *camera = SDL_OpenCamera(id, nullptr);
    ASSERT_NE(camera, nullptr);
    SDL_Surface *frame = waitForRawFrame(camera);
    if (frame == nullptr)
    {
        SDL_CloseCamera(camera);
        GTEST_SKIP() << "No frame";
    }
    int value = 0;
    ASSERT_TRUE(
        SDL_SetPointerPropertyWithCleanup(SDL_GetSurfaceProperties(frame), "probe", &value, countCleanup, nullptr));
    SDL_CloseCamera(camera);
    EXPECT_EQ(g_cleanups, 1);
}

TEST_F(CameraLifetimeSdlBehavior, ReopenReturnsSamePointer)
{
    SDL_CameraID const id = firstCamera();
    if (id == 0)
        GTEST_SKIP() << "No camera";

    SDL_Camera *a = SDL_OpenCamera(id, nullptr);
    ASSERT_NE(a, nullptr);
    SDL_CloseCamera(a);
    SDL_Camera *b = SDL_OpenCamera(id, nullptr);
    EXPECT_EQ(a, b);
    SDL_CloseCamera(b);
}

TEST_F(CameraLifetimeSdlBehavior, PropertiesIDStaleAfterReopen)
{
    SDL_CameraID const id = firstCamera();
    if (id == 0)
        GTEST_SKIP() << "No camera";

    SDL_Camera *a = SDL_OpenCamera(id, nullptr);
    ASSERT_NE(a, nullptr);
    SDL_PropertiesID const id1 = SDL_GetCameraProperties(a);
    SDL_CloseCamera(a);
    SDL_Camera *b = SDL_OpenCamera(id, nullptr);
    ASSERT_NE(b, nullptr);
    EXPECT_EQ(SDL_GetCameraProperties(b), id1);
    EXPECT_FALSE(SDL_SetBooleanProperty(id1, "x", true));
    SDL_CloseCamera(b);
}

TEST_F(CameraLifetimeSdlBehavior, QuitClosesCameras)
{
    SDL_CameraID const id = firstCamera();
    if (id == 0)
        GTEST_SKIP() << "No camera";

    SDL_Camera *camera = SDL_OpenCamera(id, nullptr);
    ASSERT_NE(camera, nullptr);
    int value = 0;
    ASSERT_TRUE(
        SDL_SetPointerPropertyWithCleanup(SDL_GetCameraProperties(camera), "probe", &value, countCleanup, nullptr));
    SDL_Quit();
    EXPECT_EQ(g_cleanups, 1);
}
