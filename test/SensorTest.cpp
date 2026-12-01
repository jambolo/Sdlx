// Tests Sensor; runs headless, and tests that need a real sensor skip without one.

#include <Sdlx/Sensor.h>

#include "Lifetime.h"

#include <SDL3/SDL.h>

#include <gtest/gtest.h>

#include <string>
#include <type_traits>
#include <utility>
#include <vector>

static_assert(!std::is_copy_constructible_v<Sdlx::Sensor>);
static_assert(!std::is_copy_assignable_v<Sdlx::Sensor>);
static_assert(std::is_nothrow_move_constructible_v<Sdlx::Sensor>);
static_assert(std::is_nothrow_move_assignable_v<Sdlx::Sensor>);
static_assert(!std::is_convertible_v<Sdlx::Sensor, bool>);

namespace
{

// Initializes the sensor subsystem for each test and quits SDL afterwards.
class SensorFixture : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        if (!SDL_InitSubSystem(SDL_INIT_SENSOR))
            GTEST_SKIP() << SDL_GetError();
    }
    void TearDown() override
    {
        SDL_Quit();
    }
    // Returns the first enumerated sensor ID, or 0 when there is none.
    static SDL_SensorID firstSensor();
};

SDL_SensorID SensorFixture::firstSensor()
{
    int count = 0;
    SDL_SensorID *ids = SDL_GetSensors(&count);
    SDL_SensorID id = 0;
    if (ids != nullptr && count > 0)
        id = ids[0];
    SDL_free(ids);
    return id;
}

class SensorTest : public SensorFixture
{
};

class SensorLifetime : public SensorFixture
{
};

class SensorLifetimeSdlBehavior : public SensorFixture
{
};

// Property cleanup probe: records that the property was destroyed.
void SDLCALL probeCleanup(void *userdata, void * /*value*/)
{
    *static_cast<bool *>(userdata) = true;
}

constexpr char const *invalidSensor = "Parameter 'sensor' is invalid";
constexpr char const *notFound = "Sensor 0 not found";

} // namespace

TEST_F(SensorTest, EmptyObject)
{
    Sdlx::Sensor s;
    EXPECT_FALSE(s);
    EXPECT_EQ(s.get(), nullptr);
    EXPECT_FALSE(s.owns());
    EXPECT_EQ(s.release(), nullptr);

    s.reset();
    EXPECT_FALSE(s);

    Sdlx::Sensor a;
    Sdlx::Sensor b;
    swap(a, b);
    a.swap(b);
    EXPECT_FALSE(a);
    EXPECT_FALSE(b);

    Sdlx::Sensor c(std::move(a));
    EXPECT_FALSE(c);
    b = std::move(c);
    EXPECT_FALSE(b);
    EXPECT_FALSE(b.owns());
}

TEST_F(SensorTest, EmptyMembersFail)
{
    Sdlx::Sensor s;
    float buf[3] = {};

    SDL_ClearError();
    EXPECT_FALSE(s.getProperties());
    EXPECT_STREQ(SDL_GetError(), invalidSensor);

    SDL_ClearError();
    EXPECT_EQ(s.getName(), "");
    EXPECT_STREQ(SDL_GetError(), invalidSensor);

    SDL_ClearError();
    EXPECT_EQ(s.getType(), SDL_SENSOR_INVALID);
    EXPECT_STREQ(SDL_GetError(), invalidSensor);

    SDL_ClearError();
    EXPECT_EQ(s.getNonPortableType(), -1);
    EXPECT_STREQ(SDL_GetError(), invalidSensor);

    SDL_ClearError();
    EXPECT_EQ(s.getID(), 0u);
    EXPECT_STREQ(SDL_GetError(), invalidSensor);

    SDL_ClearError();
    EXPECT_FALSE(s.getData(buf, 3));
    EXPECT_STREQ(SDL_GetError(), invalidSensor);

    SDL_ClearError();
    EXPECT_TRUE(s.getData(3).empty());
    EXPECT_STREQ(SDL_GetError(), invalidSensor);
}

TEST_F(SensorTest, InvalidID)
{
    SDL_ClearError();
    Sdlx::Sensor s = Sdlx::Sensor::open(0);
    EXPECT_FALSE(s);
    EXPECT_STREQ(SDL_GetError(), notFound);

    SDL_ClearError();
    EXPECT_EQ(Sdlx::Sensor::getNameForID(0), "");
    EXPECT_STREQ(SDL_GetError(), notFound);

    SDL_ClearError();
    EXPECT_EQ(Sdlx::Sensor::getTypeForID(0), SDL_SENSOR_INVALID);
    EXPECT_STREQ(SDL_GetError(), notFound);

    SDL_ClearError();
    EXPECT_EQ(Sdlx::Sensor::getNonPortableTypeForID(0), -1);
    EXPECT_STREQ(SDL_GetError(), notFound);

    Sdlx::Sensor f = Sdlx::Sensor::fromID(0);
    EXPECT_FALSE(f);

    Sdlx::Sensor b = Sdlx::Sensor::borrow(nullptr);
    EXPECT_FALSE(b);
    EXPECT_FALSE(b.owns());
}

TEST_F(SensorTest, GetAllMatchesSdl)
{
    std::vector<SDL_SensorID> const all = Sdlx::Sensor::getAll();

    int count = 0;
    SDL_SensorID *raw = SDL_GetSensors(&count);
    ASSERT_EQ(all.size(), static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i)
        EXPECT_EQ(all[static_cast<std::size_t>(i)], raw[i]);
    SDL_free(raw);

    for (SDL_SensorID id : all)
    {
        EXPECT_NE(id, 0u);
        EXPECT_NE(Sdlx::Sensor::getTypeForID(id), SDL_SENSOR_INVALID);
    }
}

TEST_F(SensorTest, UpdateIsSafe)
{
    Sdlx::Sensor::update();
    SDL_Quit();
    Sdlx::Sensor::update();
}

TEST_F(SensorTest, OpenReal)
{
    SDL_SensorID const id = firstSensor();
    if (id == 0)
        GTEST_SKIP() << "No sensor";

    Sdlx::Sensor s = Sdlx::Sensor::open(id);
    ASSERT_TRUE(s);
    EXPECT_TRUE(s.owns());
    EXPECT_EQ(s.getID(), id);
    EXPECT_EQ(s.getName(), Sdlx::Sensor::getNameForID(id));
    EXPECT_EQ(s.getType(), Sdlx::Sensor::getTypeForID(id));
    EXPECT_EQ(s.getNonPortableType(), Sdlx::Sensor::getNonPortableTypeForID(id));
    auto props = s.getProperties();
    EXPECT_TRUE(props);
    EXPECT_FALSE(props.owns());
}

TEST_F(SensorTest, GetDataReal)
{
    SDL_SensorID const id = firstSensor();
    if (id == 0)
        GTEST_SKIP() << "No sensor";

    Sdlx::Sensor s = Sdlx::Sensor::open(id);
    ASSERT_TRUE(s);

    float buf[3] = {};
    EXPECT_TRUE(s.getData(buf, 3));
    EXPECT_EQ(s.getData(3).size(), 3u);

    SDL_ClearError();
    EXPECT_FALSE(s.getData(buf, -1));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'num_values' is invalid");

    SDL_ClearError();
    EXPECT_FALSE(s.getData(nullptr, 3));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'data' is invalid");

    SDL_ClearError();
    EXPECT_TRUE(s.getData(-1).empty());
    EXPECT_STREQ(SDL_GetError(), "Parameter 'num_values' is invalid");
}

TEST_F(SensorTest, MoveReal)
{
    SDL_SensorID const id = firstSensor();
    if (id == 0)
        GTEST_SKIP() << "No sensor";

    Sdlx::Sensor a = Sdlx::Sensor::open(id);
    ASSERT_TRUE(a);
    SDL_Sensor *const raw = a.get();

    Sdlx::Sensor b(std::move(a));
    EXPECT_FALSE(a);
    EXPECT_TRUE(b.owns());
    EXPECT_EQ(b.get(), raw);

    Sdlx::Sensor c;
    c = std::move(b);
    EXPECT_FALSE(b);
    EXPECT_TRUE(c.owns());
    EXPECT_EQ(c.get(), raw);

    Sdlx::Sensor d;
    swap(c, d);
    EXPECT_FALSE(c);
    EXPECT_EQ(d.get(), raw);
    c.swap(d);
    EXPECT_EQ(c.get(), raw);
    EXPECT_FALSE(d);
}

TEST_F(SensorTest, ResetToOwnSensorKeepsItReal)
{
    SDL_SensorID const id = firstSensor();
    if (id == 0)
        GTEST_SKIP() << "No sensor";

    Sdlx::Sensor s = Sdlx::Sensor::open(id);
    ASSERT_TRUE(s);
    SDL_Sensor *raw = s.get();

    s.reset(raw);
    EXPECT_EQ(s.get(), raw);
    EXPECT_TRUE(s.owns());
    EXPECT_EQ(SDL_GetSensorFromID(id), raw);
    EXPECT_EQ(s.getID(), id);

    s.reset();
    EXPECT_FALSE(s);
    EXPECT_EQ(SDL_GetSensorFromID(id), nullptr);
}

TEST_F(SensorTest, ReleaseReal)
{
    SDL_SensorID const id = firstSensor();
    if (id == 0)
        GTEST_SKIP() << "No sensor";

    Sdlx::Sensor s = Sdlx::Sensor::open(id);
    ASSERT_TRUE(s);
    SDL_Sensor *raw = s.release();
    EXPECT_NE(raw, nullptr);
    EXPECT_FALSE(s);
    SDL_CloseSensor(raw);
}

TEST_F(SensorTest, BorrowReal)
{
    SDL_SensorID const id = firstSensor();
    if (id == 0)
        GTEST_SKIP() << "No sensor";

    Sdlx::Sensor owner = Sdlx::Sensor::open(id);
    ASSERT_TRUE(owner);

    Sdlx::Sensor byId = Sdlx::Sensor::fromID(id);
    Sdlx::Sensor byPtr = Sdlx::Sensor::borrow(owner.get());
    EXPECT_TRUE(byId);
    EXPECT_TRUE(byPtr);
    EXPECT_FALSE(byId.owns());
    EXPECT_FALSE(byPtr.owns());
    EXPECT_EQ(byId.get(), owner.get());
    EXPECT_EQ(byPtr.get(), owner.get());

    owner.reset();
    EXPECT_EQ(Sdlx::Sensor::fromID(id).get(), nullptr);
}

TEST_F(SensorTest, TwoOwnersReal)
{
    SDL_SensorID const id = firstSensor();
    if (id == 0)
        GTEST_SKIP() << "No sensor";

    Sdlx::Sensor a = Sdlx::Sensor::open(id);
    Sdlx::Sensor b = Sdlx::Sensor::open(id);
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    EXPECT_EQ(a.get(), b.get());
    a.reset();
    EXPECT_TRUE(b);
    EXPECT_EQ(b.getID(), id);
}

TEST_F(SensorLifetime, OpenWithoutSubsystemDropsHold)
{
    SDL_Quit();
    Sdlx::Sensor s = Sdlx::Sensor::open(0);
    EXPECT_FALSE(s);
    EXPECT_EQ(SDL_WasInit(SDL_INIT_SENSOR), 0u);
}

TEST_F(SensorLifetime, OwnerHoldsSubsystem)
{
    SDL_SensorID const id = firstSensor();
    if (id == 0)
        GTEST_SKIP() << "No sensor";

    Sdlx::Sensor s = Sdlx::Sensor::open(id);
    ASSERT_TRUE(s);
    SDL_QuitSubSystem(SDL_INIT_SENSOR);
    EXPECT_NE(SDL_WasInit(SDL_INIT_SENSOR), 0u);
    EXPECT_TRUE(s);
    EXPECT_EQ(s.getID(), id);
    s.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_SENSOR), 0u);
}

TEST_F(SensorLifetime, EmptyAfterQuit)
{
    SDL_SensorID const id = firstSensor();
    if (id == 0)
        GTEST_SKIP() << "No sensor";

    Sdlx::Sensor s = Sdlx::Sensor::open(id);
    ASSERT_TRUE(s);
    Sdlx::Sensor b = Sdlx::Sensor::borrow(s.get());
    SDL_Quit();
    EXPECT_FALSE(s);
    EXPECT_FALSE(b);
    EXPECT_EQ(s.get(), nullptr);
    EXPECT_EQ(b.get(), nullptr);
    EXPECT_FALSE(s.owns());
    s.reset();
    b.reset();
}

TEST_F(SensorLifetime, BorrowEmptyAfterSubsystemQuit)
{
    SDL_SensorID const id = firstSensor();
    if (id == 0)
        GTEST_SKIP() << "No sensor";

    SDL_Sensor *raw = SDL_OpenSensor(id);
    ASSERT_NE(raw, nullptr);
    Sdlx::Sensor b = Sdlx::Sensor::borrow(raw);
    EXPECT_TRUE(b);
    SDL_QuitSubSystem(SDL_INIT_SENSOR);
    EXPECT_FALSE(b);
}

TEST_F(SensorLifetimeSdlBehavior, OpenInvalidID)
{
    SDL_ClearError();
    EXPECT_EQ(SDL_OpenSensor(0), nullptr);
    EXPECT_STREQ(SDL_GetError(), notFound);
    EXPECT_EQ(SDL_GetSensorFromID(0), nullptr);
}

TEST_F(SensorLifetimeSdlBehavior, ReopenReturnsSamePointer)
{
    SDL_SensorID const id = firstSensor();
    if (id == 0)
        GTEST_SKIP() << "No sensor";

    SDL_Sensor *a = SDL_OpenSensor(id);
    SDL_Sensor *b = SDL_OpenSensor(id);
    EXPECT_NE(a, nullptr);
    EXPECT_EQ(a, b);
    SDL_CloseSensor(a);
    SDL_CloseSensor(b);
}

TEST_F(SensorLifetimeSdlBehavior, PropertiesDestroyedAtLastClose)
{
    SDL_SensorID const id = firstSensor();
    if (id == 0)
        GTEST_SKIP() << "No sensor";

    SDL_Sensor *a = SDL_OpenSensor(id);
    SDL_Sensor *b = SDL_OpenSensor(id);
    ASSERT_NE(a, nullptr);
    ASSERT_NE(b, nullptr);
    bool flag = false;
    SDL_PropertiesID const props = SDL_GetSensorProperties(a);
    ASSERT_NE(props, 0u);
    ASSERT_TRUE(SDL_SetPointerPropertyWithCleanup(props, "Sdlx.test.probe", &flag, probeCleanup, &flag));
    SDL_CloseSensor(a);
    EXPECT_FALSE(flag);
    SDL_CloseSensor(b);
    EXPECT_TRUE(flag);
}

TEST_F(SensorLifetimeSdlBehavior, SubsystemQuitForceCloses)
{
    SDL_SensorID const id = firstSensor();
    if (id == 0)
        GTEST_SKIP() << "No sensor";

    SDL_Sensor *a = SDL_OpenSensor(id);
    ASSERT_NE(a, nullptr);
    bool flag = false;
    SDL_PropertiesID const props = SDL_GetSensorProperties(a);
    ASSERT_NE(props, 0u);
    ASSERT_TRUE(SDL_SetPointerPropertyWithCleanup(props, "Sdlx.test.probe", &flag, probeCleanup, &flag));
    SDL_QuitSubSystem(SDL_INIT_SENSOR);
    EXPECT_TRUE(flag);
    EXPECT_EQ(SDL_GetSensorFromID(id), nullptr);
}
