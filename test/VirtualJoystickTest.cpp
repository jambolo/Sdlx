// Tests VirtualJoystick; runs headless.

#include <Sdlx/Joystick.h>
#include <Sdlx/VirtualJoystick.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

static_assert(!std::is_copy_constructible_v<Sdlx::VirtualJoystick>);
static_assert(!std::is_copy_assignable_v<Sdlx::VirtualJoystick>);
static_assert(std::is_nothrow_move_constructible_v<Sdlx::VirtualJoystick>);
static_assert(std::is_nothrow_move_assignable_v<Sdlx::VirtualJoystick>);
static_assert(!std::is_convertible_v<Sdlx::VirtualJoystick, bool>);

namespace {

char const *const g_invalidJoystick = "Parameter 'joystick' is invalid";
char const *const g_unsupported = "That operation is not supported";

// A plain joystick description with a few of each input.
SDL_VirtualJoystickDesc makeDesc(char const *name = "Sdlx Test Pad") {
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_UNKNOWN;
    desc.naxes = 4;
    desc.nbuttons = 6;
    desc.nballs = 1;
    desc.nhats = 1;
    desc.name = name;
    desc.vendor_id = 0x1234;
    desc.product_id = 0x5678;
    return desc;
}

bool contains(std::vector<SDL_JoystickID> const &ids, SDL_JoystickID id) {
    return std::find(ids.begin(), ids.end(), id) != ids.end();
}

// Records what the callbacks of a virtual joystick received.
struct Record {
    int updates = 0;
    std::vector<int> playerIndexes;
    std::vector<std::pair<std::uint16_t, std::uint16_t>> rumbles;
    std::vector<std::pair<std::uint16_t, std::uint16_t>> triggerRumbles;
    std::vector<std::vector<std::uint8_t>> leds;
    std::vector<std::vector<std::uint8_t>> effects;
    std::vector<bool> sensors;
};

Sdlx::VirtualJoystick::Callbacks recordingCallbacks(Record &record) {
    Sdlx::VirtualJoystick::Callbacks callbacks;
    callbacks.update = [&record] { ++record.updates; };
    callbacks.setPlayerIndex = [&record](int index) { record.playerIndexes.push_back(index); };
    callbacks.rumble = [&record](std::uint16_t low, std::uint16_t high) {
        record.rumbles.emplace_back(low, high);
        return true;
    };
    callbacks.rumbleTriggers = [&record](std::uint16_t left, std::uint16_t right) {
        record.triggerRumbles.emplace_back(left, right);
        return true;
    };
    callbacks.setLED = [&record](std::uint8_t r, std::uint8_t g, std::uint8_t b) {
        record.leds.push_back({r, g, b});
        return true;
    };
    callbacks.sendEffect = [&record](void const *data, int size) {
        auto const *bytes = static_cast<std::uint8_t const *>(data);
        record.effects.emplace_back(bytes, bytes + size);
        return true;
    };
    callbacks.setSensorsEnabled = [&record](bool enabled) {
        record.sensors.push_back(enabled);
        return true;
    };
    return callbacks;
}

} // namespace

class VirtualJoystickTest : public ::testing::Test {
  protected:
    void SetUp() override {
        if (!SDL_InitSubSystem(SDL_INIT_JOYSTICK)) {
            GTEST_SKIP() << SDL_GetError();
        }
    }

    void TearDown() override { SDL_Quit(); }
};

class VirtualJoystickLifetime : public ::testing::Test {
  protected:
    void SetUp() override {
        if (!SDL_InitSubSystem(SDL_INIT_JOYSTICK)) {
            GTEST_SKIP() << SDL_GetError();
        }
    }

    void TearDown() override { SDL_Quit(); }
};

TEST_F(VirtualJoystickTest, AttachMakesAnOpenVirtualDevice) {
    SDL_VirtualJoystickDesc desc = makeDesc();
    desc.type = SDL_JOYSTICK_TYPE_WHEEL;
    Sdlx::VirtualJoystick vj(desc);
    ASSERT_TRUE(vj) << SDL_GetError();
    SDL_JoystickID id = vj.getID();
    EXPECT_NE(id, 0u);
    EXPECT_TRUE(Sdlx::Joystick::isVirtual(id));
    EXPECT_EQ(Sdlx::Joystick::getNameForID(id), "Sdlx Test Pad");
    EXPECT_EQ(Sdlx::Joystick::getTypeForID(id), Sdlx::Joystick::Type::WHEEL);
    std::uint16_t vendor = 0;
    std::uint16_t product = 0;
    Sdlx::Joystick::getGUIDInfo(Sdlx::Joystick::getGUIDForID(id), &vendor, &product, nullptr, nullptr);
    EXPECT_EQ(vendor, 0x1234);
    EXPECT_EQ(product, 0x5678);
    EXPECT_TRUE(contains(Sdlx::Joystick::getAll(), id));

    Sdlx::Joystick joystick = vj.getJoystick();
    ASSERT_TRUE(joystick);
    EXPECT_EQ(joystick.getID(), id);
    EXPECT_EQ(joystick.getNumAxes(), 4);
    EXPECT_EQ(joystick.getNumButtons(), 6);
    // SDL 3.4.20 never copies nballs of a virtual joystick into the open joystick, so getNumBalls() is 0.
    EXPECT_EQ(joystick.getNumHats(), 1);
    EXPECT_TRUE(joystick.isConnected());
}

TEST_F(VirtualJoystickTest, NullNameGetsTheDefaultName) {
    SDL_VirtualJoystickDesc desc = makeDesc(nullptr);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    Sdlx::VirtualJoystick vj(desc);
    ASSERT_TRUE(vj) << SDL_GetError();
    EXPECT_EQ(Sdlx::Joystick::getNameForID(vj.getID()), "Virtual Controller");
}

TEST_F(VirtualJoystickTest, EmptyObject) {
    Sdlx::VirtualJoystick vj;
    EXPECT_FALSE(vj);
    EXPECT_EQ(vj.getID(), 0u);
    EXPECT_FALSE(vj.getJoystick());
    EXPECT_EQ(vj.release(), 0u);
    vj.reset();
    EXPECT_FALSE(vj);
}

TEST_F(VirtualJoystickTest, MoveConstructionTransfersTheDevice) {
    Sdlx::VirtualJoystick a(makeDesc());
    ASSERT_TRUE(a);
    SDL_JoystickID id = a.getID();
    Sdlx::VirtualJoystick b(std::move(a));
    EXPECT_FALSE(a); // NOLINT(bugprone-use-after-move)
    EXPECT_EQ(a.getID(), 0u);
    EXPECT_TRUE(b);
    EXPECT_EQ(b.getID(), id);
    EXPECT_TRUE(contains(Sdlx::Joystick::getAll(), id));
}

TEST_F(VirtualJoystickTest, MoveAssignmentDetachesTheOldDevice) {
    Sdlx::VirtualJoystick a(makeDesc("A"));
    Sdlx::VirtualJoystick b(makeDesc("B"));
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    SDL_JoystickID idA = a.getID();
    SDL_JoystickID idB = b.getID();
    b = std::move(a);
    EXPECT_FALSE(a); // NOLINT(bugprone-use-after-move)
    EXPECT_EQ(b.getID(), idA);
    auto all = Sdlx::Joystick::getAll();
    EXPECT_TRUE(contains(all, idA));
    EXPECT_FALSE(contains(all, idB));
}

TEST_F(VirtualJoystickTest, SwapExchangesTheDevices) {
    Sdlx::VirtualJoystick a(makeDesc("A"));
    Sdlx::VirtualJoystick b;
    SDL_JoystickID idA = a.getID();
    swap(a, b);
    EXPECT_FALSE(a);
    EXPECT_EQ(b.getID(), idA);
    a.swap(b);
    EXPECT_EQ(a.getID(), idA);
    EXPECT_FALSE(b);
}

TEST_F(VirtualJoystickTest, ReleaseKeepsTheDeviceAttached) {
    Sdlx::VirtualJoystick vj(makeDesc());
    ASSERT_TRUE(vj);
    SDL_JoystickID id = vj.getID();
    EXPECT_EQ(vj.release(), id);
    EXPECT_FALSE(vj);
    EXPECT_EQ(vj.getID(), 0u);
    EXPECT_TRUE(contains(Sdlx::Joystick::getAll(), id));
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id)) << SDL_GetError();
    EXPECT_FALSE(contains(Sdlx::Joystick::getAll(), id));
}

TEST_F(VirtualJoystickTest, ResetDetachesTheDevice) {
    Sdlx::VirtualJoystick vj(makeDesc());
    ASSERT_TRUE(vj);
    SDL_JoystickID id = vj.getID();
    vj.reset();
    EXPECT_FALSE(vj);
    EXPECT_EQ(vj.getID(), 0u);
    EXPECT_FALSE(contains(Sdlx::Joystick::getAll(), id));
}

TEST_F(VirtualJoystickTest, SettersReachTheJoystickAtUpdate) {
    Sdlx::VirtualJoystick vj(makeDesc());
    ASSERT_TRUE(vj);
    Sdlx::Joystick joystick = vj.getJoystick();
    ASSERT_TRUE(joystick);
    EXPECT_TRUE(vj.setAxis(2, 1234)) << SDL_GetError();
    EXPECT_TRUE(vj.setBall(0, 5, -7)) << SDL_GetError();
    EXPECT_TRUE(vj.setButton(3, true)) << SDL_GetError();
    EXPECT_TRUE(vj.setHat(0, Sdlx::Joystick::Hat::UP)) << SDL_GetError();
    Sdlx::Joystick::update();
    EXPECT_EQ(joystick.getAxis(2), 1234);
    // Balls are not read back: SDL leaves the open virtual joystick with no balls (see AttachMakesAnOpenVirtualDevice).
    EXPECT_TRUE(joystick.getButton(3));
    EXPECT_EQ(joystick.getHat(0), Sdlx::Joystick::Hat::UP);

    EXPECT_TRUE(vj.setAxis(2, -4321));
    EXPECT_TRUE(vj.setButton(3, false));
    EXPECT_TRUE(vj.setHat(0, Sdlx::Joystick::Hat::LEFT_DOWN));
    Sdlx::Joystick::update();
    EXPECT_EQ(joystick.getAxis(2), -4321);
    EXPECT_FALSE(joystick.getButton(3));
    EXPECT_EQ(joystick.getHat(0), Sdlx::Joystick::Hat::LEFT_DOWN);
}

TEST_F(VirtualJoystickTest, TouchpadAndSensorDataSucceed) {
    SDL_VirtualJoystickTouchpadDesc touchpad = {};
    touchpad.nfingers = 2;
    SDL_VirtualJoystickSensorDesc sensor = {};
    sensor.type = SDL_SENSOR_ACCEL;
    sensor.rate = 100.0f;
    SDL_VirtualJoystickDesc desc = makeDesc();
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.ntouchpads = 1;
    desc.touchpads = &touchpad;
    desc.nsensors = 1;
    desc.sensors = &sensor;
    Sdlx::VirtualJoystick vj(desc);
    ASSERT_TRUE(vj) << SDL_GetError();
    EXPECT_TRUE(vj.setTouchpad(0, 1, true, 0.25f, 0.75f, 0.5f)) << SDL_GetError();
    float values[3] = {0.0f, 9.8f, 0.0f};
    EXPECT_TRUE(vj.sendSensorData(Sdlx::Sensor::Type::ACCEL, std::chrono::nanoseconds(1000), values, 3))
        << SDL_GetError();
    EXPECT_TRUE(vj.sendSensorData(Sdlx::Sensor::Type::ACCEL, std::chrono::nanoseconds(2000), nullptr, 0))
        << SDL_GetError();
    Sdlx::Joystick::update();
    EXPECT_FALSE(vj.setTouchpad(1, 0, true, 0.0f, 0.0f, 0.0f));
    EXPECT_STREQ(SDL_GetError(), "Invalid touchpad index");
    EXPECT_FALSE(vj.setTouchpad(0, 2, true, 0.0f, 0.0f, 0.0f));
    EXPECT_STREQ(SDL_GetError(), "Invalid finger index");
    EXPECT_FALSE(vj.setTouchpad(-1, 0, true, 0.0f, 0.0f, 0.0f));
}

TEST_F(VirtualJoystickTest, SettersReportIndexErrors) {
    Sdlx::VirtualJoystick vj(makeDesc());
    ASSERT_TRUE(vj);
    EXPECT_FALSE(vj.setAxis(4, 1));
    EXPECT_STREQ(SDL_GetError(), "Invalid axis index");
    EXPECT_FALSE(vj.setAxis(-1, 1));
    EXPECT_STREQ(SDL_GetError(), "Invalid axis index");
    EXPECT_FALSE(vj.setBall(1, 1, 1));
    EXPECT_STREQ(SDL_GetError(), "Invalid ball index");
    EXPECT_FALSE(vj.setButton(6, true));
    EXPECT_STREQ(SDL_GetError(), "Invalid button index");
    EXPECT_FALSE(vj.setHat(1, Sdlx::Joystick::Hat::UP));
    EXPECT_STREQ(SDL_GetError(), "Invalid hat index");
}

TEST_F(VirtualJoystickTest, EmptyObjectSettersFail) {
    Sdlx::VirtualJoystick vj;
    float values[1] = {0.0f};
    EXPECT_FALSE(vj.setAxis(0, 1));
    EXPECT_STREQ(SDL_GetError(), g_invalidJoystick);
    SDL_ClearError();
    EXPECT_FALSE(vj.setBall(0, 1, 1));
    EXPECT_STREQ(SDL_GetError(), g_invalidJoystick);
    SDL_ClearError();
    EXPECT_FALSE(vj.setButton(0, true));
    EXPECT_STREQ(SDL_GetError(), g_invalidJoystick);
    SDL_ClearError();
    EXPECT_FALSE(vj.setHat(0, Sdlx::Joystick::Hat::UP));
    EXPECT_STREQ(SDL_GetError(), g_invalidJoystick);
    SDL_ClearError();
    EXPECT_FALSE(vj.setTouchpad(0, 0, true, 0.0f, 0.0f, 0.0f));
    EXPECT_STREQ(SDL_GetError(), g_invalidJoystick);
    SDL_ClearError();
    EXPECT_FALSE(vj.sendSensorData(Sdlx::Sensor::Type::ACCEL, std::chrono::nanoseconds(0), values, 1));
    EXPECT_STREQ(SDL_GetError(), g_invalidJoystick);
}

TEST_F(VirtualJoystickTest, SendSensorDataChecksArguments) {
    SDL_VirtualJoystickSensorDesc sensor = {};
    sensor.type = SDL_SENSOR_ACCEL;
    SDL_VirtualJoystickDesc desc = makeDesc();
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.nsensors = 1;
    desc.sensors = &sensor;
    Sdlx::VirtualJoystick vj(desc);
    ASSERT_TRUE(vj) << SDL_GetError();
    float values[3] = {1.0f, 2.0f, 3.0f};
    EXPECT_FALSE(vj.sendSensorData(Sdlx::Sensor::Type::ACCEL, std::chrono::nanoseconds(0), values, -1));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'num_values' is invalid");
    EXPECT_FALSE(vj.sendSensorData(Sdlx::Sensor::Type::ACCEL, std::chrono::nanoseconds(0), nullptr, 3));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'data' is invalid");
    EXPECT_FALSE(vj.sendSensorData(Sdlx::Sensor::Type::ACCEL, std::chrono::nanoseconds(-1), values, 3));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'sensor_timestamp' is invalid");
    EXPECT_TRUE(vj.sendSensorData(Sdlx::Sensor::Type::ACCEL, std::chrono::milliseconds(5), values, 3))
        << SDL_GetError();
}

TEST_F(VirtualJoystickTest, CallbacksReceiveSdlArguments) {
    Record record;
    SDL_VirtualJoystickDesc desc = makeDesc();
    Sdlx::VirtualJoystick vj(desc, recordingCallbacks(record));
    ASSERT_TRUE(vj) << SDL_GetError();
    Sdlx::Joystick joystick = vj.getJoystick();
    ASSERT_TRUE(joystick);

    int before = record.updates;
    Sdlx::Joystick::update();
    EXPECT_GT(record.updates, before);

    EXPECT_TRUE(joystick.setPlayerIndex(2)) << SDL_GetError();
    EXPECT_TRUE(joystick.setPlayerIndex(3)) << SDL_GetError();
    ASSERT_GE(record.playerIndexes.size(), 2u);
    EXPECT_EQ(record.playerIndexes[record.playerIndexes.size() - 2], 2);
    EXPECT_EQ(record.playerIndexes.back(), 3);

    EXPECT_TRUE(joystick.rumble(100, 200, std::chrono::milliseconds(10))) << SDL_GetError();
    EXPECT_TRUE(joystick.rumble(300, 400, std::chrono::milliseconds(10))) << SDL_GetError();
    ASSERT_EQ(record.rumbles.size(), 2u);
    EXPECT_EQ(record.rumbles[0], std::make_pair(std::uint16_t(100), std::uint16_t(200)));
    EXPECT_EQ(record.rumbles[1], std::make_pair(std::uint16_t(300), std::uint16_t(400)));

    EXPECT_TRUE(joystick.rumbleTriggers(500, 600, std::chrono::milliseconds(10))) << SDL_GetError();
    EXPECT_TRUE(joystick.rumbleTriggers(700, 800, std::chrono::milliseconds(10))) << SDL_GetError();
    ASSERT_EQ(record.triggerRumbles.size(), 2u);
    EXPECT_EQ(record.triggerRumbles[0], std::make_pair(std::uint16_t(500), std::uint16_t(600)));
    EXPECT_EQ(record.triggerRumbles[1], std::make_pair(std::uint16_t(700), std::uint16_t(800)));

    EXPECT_TRUE(joystick.setLED(1, 2, 3)) << SDL_GetError();
    EXPECT_TRUE(joystick.setLED(10, 20, 30)) << SDL_GetError();
    ASSERT_EQ(record.leds.size(), 2u);
    EXPECT_EQ(record.leds[0], (std::vector<std::uint8_t>{1, 2, 3}));
    EXPECT_EQ(record.leds[1], (std::vector<std::uint8_t>{10, 20, 30}));

    std::uint8_t first[3] = {9, 8, 7};
    std::uint8_t second[2] = {6, 5};
    EXPECT_TRUE(joystick.sendEffect(first, 3)) << SDL_GetError();
    EXPECT_TRUE(joystick.sendEffect(second, 2)) << SDL_GetError();
    ASSERT_EQ(record.effects.size(), 2u);
    EXPECT_EQ(record.effects[0], (std::vector<std::uint8_t>{9, 8, 7}));
    EXPECT_EQ(record.effects[1], (std::vector<std::uint8_t>{6, 5}));
}

TEST_F(VirtualJoystickTest, SetSensorsEnabledCallbackRuns) {
    Record record;
    SDL_VirtualJoystickSensorDesc sensor = {};
    sensor.type = SDL_SENSOR_ACCEL;
    sensor.rate = 100.0f;
    SDL_VirtualJoystickDesc desc = makeDesc();
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = 6;
    desc.nbuttons = 15;
    desc.nballs = 0;
    desc.nhats = 1;
    desc.nsensors = 1;
    desc.sensors = &sensor;
    Sdlx::VirtualJoystick vj(desc, recordingCallbacks(record));
    ASSERT_TRUE(vj) << SDL_GetError();
    SDL_Gamepad *gamepad = SDL_OpenGamepad(vj.getID());
    ASSERT_NE(gamepad, nullptr) << SDL_GetError();
    EXPECT_TRUE(SDL_SetGamepadSensorEnabled(gamepad, SDL_SENSOR_ACCEL, true)) << SDL_GetError();
    EXPECT_TRUE(SDL_SetGamepadSensorEnabled(gamepad, SDL_SENSOR_ACCEL, false)) << SDL_GetError();
    SDL_CloseGamepad(gamepad);
    ASSERT_EQ(record.sensors.size(), 2u);
    EXPECT_TRUE(record.sensors[0]);
    EXPECT_FALSE(record.sensors[1]);
}

TEST_F(VirtualJoystickTest, AbsentCallablesAreNotSupported) {
    Sdlx::VirtualJoystick vj(makeDesc());
    ASSERT_TRUE(vj);
    Sdlx::Joystick joystick = vj.getJoystick();
    ASSERT_TRUE(joystick);
    std::uint8_t bytes[1] = {1};
    EXPECT_FALSE(joystick.rumble(1, 2, std::chrono::milliseconds(10)));
    EXPECT_STREQ(SDL_GetError(), g_unsupported);
    SDL_ClearError();
    EXPECT_FALSE(joystick.rumbleTriggers(1, 2, std::chrono::milliseconds(10)));
    EXPECT_STREQ(SDL_GetError(), g_unsupported);
    SDL_ClearError();
    EXPECT_FALSE(joystick.setLED(1, 2, 3));
    EXPECT_STREQ(SDL_GetError(), g_unsupported);
    SDL_ClearError();
    EXPECT_FALSE(joystick.sendEffect(bytes, 1));
    EXPECT_STREQ(SDL_GetError(), g_unsupported);
}

TEST_F(VirtualJoystickTest, CapabilitiesFollowThePresentCallables) {
    {
        Sdlx::VirtualJoystick none(makeDesc());
        ASSERT_TRUE(none);
        Sdlx::Properties props = none.getJoystick().getProperties();
        EXPECT_FALSE(props.getBoolean(SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN, false));
        EXPECT_FALSE(props.getBoolean(SDL_PROP_JOYSTICK_CAP_TRIGGER_RUMBLE_BOOLEAN, false));
        EXPECT_FALSE(props.getBoolean(SDL_PROP_JOYSTICK_CAP_RGB_LED_BOOLEAN, false));
    }
    {
        Sdlx::VirtualJoystick::Callbacks callbacks;
        callbacks.rumble = [](std::uint16_t, std::uint16_t) { return true; };
        Sdlx::VirtualJoystick vj(makeDesc(), std::move(callbacks));
        ASSERT_TRUE(vj);
        Sdlx::Properties props = vj.getJoystick().getProperties();
        EXPECT_TRUE(props.getBoolean(SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN, false));
        EXPECT_FALSE(props.getBoolean(SDL_PROP_JOYSTICK_CAP_TRIGGER_RUMBLE_BOOLEAN, false));
        EXPECT_FALSE(props.getBoolean(SDL_PROP_JOYSTICK_CAP_RGB_LED_BOOLEAN, false));
    }
    {
        Sdlx::VirtualJoystick::Callbacks callbacks;
        callbacks.rumbleTriggers = [](std::uint16_t, std::uint16_t) { return true; };
        callbacks.setLED = [](std::uint8_t, std::uint8_t, std::uint8_t) { return true; };
        Sdlx::VirtualJoystick vj(makeDesc(), std::move(callbacks));
        ASSERT_TRUE(vj);
        Sdlx::Properties props = vj.getJoystick().getProperties();
        EXPECT_FALSE(props.getBoolean(SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN, false));
        EXPECT_TRUE(props.getBoolean(SDL_PROP_JOYSTICK_CAP_TRIGGER_RUMBLE_BOOLEAN, false));
        EXPECT_TRUE(props.getBoolean(SDL_PROP_JOYSTICK_CAP_RGB_LED_BOOLEAN, false));
    }
}

TEST_F(VirtualJoystickLifetime, DestructorDetachesAndFreesTheCallables) {
    auto tracker = std::make_shared<int>(0);
    SDL_JoystickID id = 0;
    Sdlx::Joystick owner;
    {
        Sdlx::VirtualJoystick::Callbacks callbacks;
        callbacks.update = [tracker] { ++*tracker; };
        Sdlx::VirtualJoystick vj(makeDesc(), std::move(callbacks));
        ASSERT_TRUE(vj) << SDL_GetError();
        id = vj.getID();
        owner = Sdlx::Joystick::open(id);
        ASSERT_TRUE(owner);
        EXPECT_TRUE(owner.isConnected());
        EXPECT_EQ(tracker.use_count(), 2);
    }
    EXPECT_FALSE(contains(Sdlx::Joystick::getAll(), id));
    EXPECT_TRUE(owner);
    EXPECT_FALSE(owner.isConnected());
    EXPECT_EQ(tracker.use_count(), 1);
}

TEST_F(VirtualJoystickLifetime, SdlQuitEmptiesTheObjectAndFreesTheCallables) {
    auto tracker = std::make_shared<int>(0);
    Sdlx::VirtualJoystick::Callbacks callbacks;
    callbacks.update = [tracker] { ++*tracker; };
    Sdlx::VirtualJoystick vj(makeDesc(), std::move(callbacks));
    ASSERT_TRUE(vj) << SDL_GetError();
    EXPECT_EQ(tracker.use_count(), 2);
    SDL_Quit();
    EXPECT_FALSE(vj);
    EXPECT_EQ(vj.getID(), 0u);
    EXPECT_EQ(tracker.use_count(), 1);
    vj.reset();
    EXPECT_FALSE(vj);
}

TEST_F(VirtualJoystickLifetime, ReleasedDeviceFreesTheCallablesWhenDetachedRaw) {
    auto tracker = std::make_shared<int>(0);
    SDL_JoystickID id = 0;
    {
        Sdlx::VirtualJoystick::Callbacks callbacks;
        callbacks.update = [tracker] { ++*tracker; };
        Sdlx::VirtualJoystick vj(makeDesc(), std::move(callbacks));
        ASSERT_TRUE(vj) << SDL_GetError();
        id = vj.release();
    }
    EXPECT_NE(id, 0u);
    EXPECT_EQ(tracker.use_count(), 2);
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id)) << SDL_GetError();
    EXPECT_EQ(tracker.use_count(), 1);
}

TEST_F(VirtualJoystickLifetime, AttachFailureAfterTheCopyFreesTheCallables) {
    auto tracker = std::make_shared<int>(0);
    SDL_VirtualJoystickDesc desc = makeDesc();
    desc.ntouchpads = 1;
    desc.touchpads = nullptr;
    Sdlx::VirtualJoystick::Callbacks callbacks;
    callbacks.update = [tracker] { ++*tracker; };
    Sdlx::VirtualJoystick vj(desc, std::move(callbacks));
    EXPECT_FALSE(vj);
    EXPECT_EQ(vj.getID(), 0u);
    EXPECT_EQ(tracker.use_count(), 1);
}
