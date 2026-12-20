// Tests Joystick and Joystick::Lock; runs headless with virtual joysticks.

#include <Sdlx/Joystick.h>

#include "Lifetime.h"

#include <SDL3/SDL.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

static_assert(!std::is_copy_constructible_v<Sdlx::Joystick>);
static_assert(!std::is_copy_assignable_v<Sdlx::Joystick>);
static_assert(std::is_nothrow_move_constructible_v<Sdlx::Joystick>);
static_assert(std::is_nothrow_move_assignable_v<Sdlx::Joystick>);
static_assert(!std::is_convertible_v<Sdlx::Joystick, bool>);
static_assert(!std::is_copy_constructible_v<Sdlx::Joystick::Lock>);
static_assert(!std::is_move_constructible_v<Sdlx::Joystick::Lock>);

namespace {

// Attaches a virtual joystick with two axes and two buttons.
SDL_JoystickID attachVirtual(void(SDLCALL *cleanup)(void *) = nullptr, void *userdata = nullptr) {
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_UNKNOWN;
    desc.naxes = 2;
    desc.nbuttons = 2;
    desc.name = "Sdlx test joystick";
    desc.vendor_id = 0x1234;
    desc.product_id = 0x5678;
    desc.userdata = userdata;
    desc.Cleanup = cleanup;
    return SDL_AttachVirtualJoystick(&desc);
}

void SDLCALL countCleanup(void *userdata) { ++*static_cast<int *>(userdata); }

// Records the calls a virtual device receives.
struct Calls {
    int rumble = 0;
    int triggers = 0;
    int led = 0;
    int effect = 0;
    std::uint16_t lastLow = 0;
    int lastEffectSize = 0;
};

bool SDLCALL onRumble(void *userdata, std::uint16_t low, std::uint16_t) {
    auto *calls = static_cast<Calls *>(userdata);
    ++calls->rumble;
    calls->lastLow = low;
    return true;
}

bool SDLCALL onTriggers(void *userdata, std::uint16_t, std::uint16_t) {
    ++static_cast<Calls *>(userdata)->triggers;
    return true;
}

bool SDLCALL onLED(void *userdata, std::uint8_t, std::uint8_t, std::uint8_t) {
    ++static_cast<Calls *>(userdata)->led;
    return true;
}

bool SDLCALL onEffect(void *userdata, const void *, int size) {
    auto *calls = static_cast<Calls *>(userdata);
    ++calls->effect;
    calls->lastEffectSize = size;
    return true;
}

// Attaches a wheel-type virtual joystick with 3 axes, 2 balls, 1 hat and 4 buttons; callbacks if calls is given.
SDL_JoystickID attachFull(Calls *calls = nullptr) {
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_WHEEL;
    desc.naxes = 3;
    desc.nballs = 2;
    desc.nhats = 1;
    desc.nbuttons = 4;
    desc.name = "Sdlx full joystick";
    desc.vendor_id = 0x1234;
    desc.product_id = 0x5678;
    if (calls != nullptr) {
        desc.userdata = calls;
        desc.Rumble = onRumble;
        desc.RumbleTriggers = onTriggers;
        desc.SetLED = onLED;
        desc.SendEffect = onEffect;
    }
    return SDL_AttachVirtualJoystick(&desc);
}

} // namespace

class JoystickLifetimeSdlBehavior : public ::testing::Test {
  protected:
    void SetUp() override {
        if (!SDL_InitSubSystem(SDL_INIT_JOYSTICK)) {
            GTEST_SKIP() << SDL_GetError();
        }
    }

    void TearDown() override { SDL_Quit(); }
};

// F1: opening a disconnected device fails; opening an open device returns the same pointer.
TEST_F(JoystickLifetimeSdlBehavior, OpenFailsWhenDisconnectedAndReturnsSamePointerWhenOpen) {
    SDL_JoystickID id = attachVirtual();
    ASSERT_NE(id, 0u) << SDL_GetError();

    SDL_Joystick *first = SDL_OpenJoystick(id);
    ASSERT_NE(first, nullptr) << SDL_GetError();
    SDL_Joystick *second = SDL_OpenJoystick(id);
    EXPECT_EQ(second, first);
    SDL_CloseJoystick(second);
    SDL_CloseJoystick(first);

    ASSERT_TRUE(SDL_DetachVirtualJoystick(id)) << SDL_GetError();
    EXPECT_EQ(SDL_OpenJoystick(id), nullptr);
}

// F2: properties are destroyed only at the last close.
TEST_F(JoystickLifetimeSdlBehavior, PropertiesDestroyedAtLastClose) {
    SDL_JoystickID id = attachVirtual();
    ASSERT_NE(id, 0u) << SDL_GetError();
    SDL_Joystick *first = SDL_OpenJoystick(id);
    ASSERT_NE(first, nullptr) << SDL_GetError();
    SDL_Joystick *second = SDL_OpenJoystick(id);
    ASSERT_EQ(second, first);

    auto state = Sdlx::detail::getObjectState(SDL_GetJoystickProperties(first));
    ASSERT_NE(state, nullptr) << SDL_GetError();
    EXPECT_TRUE(state->alive());

    SDL_CloseJoystick(first);
    EXPECT_TRUE(state->alive());
    SDL_CloseJoystick(second);
    EXPECT_FALSE(state->alive());

    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

// F3: joystick quit force-closes every open joystick.
TEST_F(JoystickLifetimeSdlBehavior, QuitForceClosesOpenJoysticks) {
    SDL_JoystickID id = attachVirtual();
    ASSERT_NE(id, 0u) << SDL_GetError();
    SDL_Joystick *joystick = SDL_OpenJoystick(id);
    ASSERT_NE(joystick, nullptr) << SDL_GetError();

    auto state = Sdlx::detail::getObjectState(SDL_GetJoystickProperties(joystick));
    ASSERT_NE(state, nullptr) << SDL_GetError();
    EXPECT_TRUE(state->alive());

    // Balances the fixture's own initialization; the joystick is still open when the subsystem quits.
    SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
    EXPECT_FALSE(state->alive());
}

// F5: a detached joystick stays open and valid until it is closed.
TEST_F(JoystickLifetimeSdlBehavior, DetachedJoystickStaysOpenUntilClosed) {
    SDL_JoystickID id = attachVirtual();
    ASSERT_NE(id, 0u) << SDL_GetError();
    SDL_Joystick *joystick = SDL_OpenJoystick(id);
    ASSERT_NE(joystick, nullptr) << SDL_GetError();
    EXPECT_TRUE(SDL_JoystickConnected(joystick));

    ASSERT_TRUE(SDL_DetachVirtualJoystick(id)) << SDL_GetError();

    EXPECT_FALSE(SDL_JoystickConnected(joystick));
    EXPECT_NE(SDL_GetJoystickName(joystick), nullptr);
    EXPECT_FALSE(SDL_SetJoystickVirtualAxis(joystick, 0, 100));
    EXPECT_STREQ(SDL_GetError(), "Invalid joystick");

    SDL_CloseJoystick(joystick);
}

// F11: the virtual descriptor's Cleanup runs at detach.
TEST_F(JoystickLifetimeSdlBehavior, CleanupRunsAtDetach) {
    int calls = 0;
    SDL_JoystickID id = attachVirtual(countCleanup, &calls);
    ASSERT_NE(id, 0u) << SDL_GetError();
    EXPECT_EQ(calls, 0);

    ASSERT_TRUE(SDL_DetachVirtualJoystick(id)) << SDL_GetError();
    EXPECT_EQ(calls, 1);
}

// F11: Cleanup runs when the joystick subsystem quits with the device still attached.
TEST_F(JoystickLifetimeSdlBehavior, CleanupRunsAtSubsystemQuit) {
    int calls = 0;
    SDL_JoystickID id = attachVirtual(countCleanup, &calls);
    ASSERT_NE(id, 0u) << SDL_GetError();
    EXPECT_EQ(calls, 0);

    SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
    EXPECT_EQ(calls, 1);
}

// F11: Cleanup runs when SDL_Quit runs with the device still attached.
TEST_F(JoystickLifetimeSdlBehavior, CleanupRunsAtQuit) {
    int calls = 0;
    SDL_JoystickID id = attachVirtual(countCleanup, &calls);
    ASSERT_NE(id, 0u) << SDL_GetError();
    EXPECT_EQ(calls, 0);

    SDL_Quit();
    EXPECT_EQ(calls, 1);
}

// F11: Cleanup runs once when attaching fails after the descriptor was copied.
TEST_F(JoystickLifetimeSdlBehavior, CleanupRunsOnAttachFailure) {
    int calls = 0;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_UNKNOWN;
    desc.naxes = 1;
    desc.name = "Sdlx failing joystick";
    desc.ntouchpads = 1;
    desc.touchpads = nullptr;
    desc.userdata = &calls;
    desc.Cleanup = countCleanup;

    EXPECT_EQ(SDL_AttachVirtualJoystick(&desc), 0u);
    EXPECT_EQ(calls, 1);
}

// F14: instance IDs are never reused, even across SDL_Quit.
TEST_F(JoystickLifetimeSdlBehavior, InstanceIdsAreNeverReused) {
    SDL_JoystickID oldId = attachVirtual();
    ASSERT_NE(oldId, 0u) << SDL_GetError();
    ASSERT_TRUE(SDL_DetachVirtualJoystick(oldId)) << SDL_GetError();

    SDL_Quit();
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_JOYSTICK)) << SDL_GetError();

    SDL_JoystickID newId = attachVirtual();
    ASSERT_NE(newId, 0u) << SDL_GetError();
    EXPECT_NE(newId, oldId);

    EXPECT_FALSE(SDL_DetachVirtualJoystick(oldId));
    EXPECT_STREQ(SDL_GetError(), "Virtual joystick data not found");

    EXPECT_TRUE(SDL_DetachVirtualJoystick(newId));
}

class JoystickTest : public ::testing::Test {
  protected:
    void SetUp() override {
        if (!SDL_InitSubSystem(SDL_INIT_JOYSTICK)) {
            GTEST_SKIP() << SDL_GetError();
        }
    }

    void TearDown() override { SDL_Quit(); }
};

class JoystickLifetime : public ::testing::Test {
  protected:
    void SetUp() override {
        if (!SDL_InitSubSystem(SDL_INIT_JOYSTICK)) {
            GTEST_SKIP() << SDL_GetError();
        }
    }

    void TearDown() override { SDL_Quit(); }
};

TEST_F(JoystickTest, OpenCreatesOwner) {
    SDL_JoystickID id = attachFull();
    ASSERT_NE(id, 0u) << SDL_GetError();
    {
        Sdlx::Joystick j = Sdlx::Joystick::open(id);
        EXPECT_TRUE(j);
        EXPECT_TRUE(j.owns());
        EXPECT_NE(j.get(), nullptr);
        EXPECT_EQ(j.getID(), id);
    }
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(JoystickTest, OpenFailsForUnknownId) {
    Sdlx::Joystick j = Sdlx::Joystick::open(0);
    EXPECT_FALSE(j);
    EXPECT_EQ(j.get(), nullptr);
    Sdlx::Joystick k = Sdlx::Joystick::open(0x7ffffff0u);
    EXPECT_FALSE(k);
}

TEST_F(JoystickTest, OpenFailsAfterQuit) {
    SDL_JoystickID id = attachFull();
    ASSERT_NE(id, 0u) << SDL_GetError();
    SDL_Quit();
    Sdlx::Joystick j = Sdlx::Joystick::open(id);
    EXPECT_FALSE(j);
    SDL_Quit();
}

TEST_F(JoystickTest, EmptyObject) {
    Sdlx::Joystick j;
    EXPECT_EQ(j.get(), nullptr);
    EXPECT_FALSE(j);
    EXPECT_FALSE(j.owns());
    EXPECT_EQ(j.release(), nullptr);
}

TEST_F(JoystickTest, MoveConstructionAndAssignment) {
    SDL_JoystickID id = attachFull();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Joystick a = Sdlx::Joystick::open(id);
    SDL_Joystick *raw = a.get();
    ASSERT_NE(raw, nullptr);

    Sdlx::Joystick b(std::move(a));
    EXPECT_EQ(b.get(), raw);
    EXPECT_FALSE(a);
    EXPECT_TRUE(b.owns());

    Sdlx::Joystick c;
    c = std::move(b);
    EXPECT_EQ(c.get(), raw);
    EXPECT_FALSE(b);

    auto &self = c;
    c = std::move(self);
    EXPECT_EQ(c.get(), raw);

    Sdlx::Joystick d = Sdlx::Joystick::open(id);
    d = std::move(c);
    EXPECT_EQ(d.get(), raw);
    EXPECT_TRUE(SDL_JoystickConnected(raw));

    swap(c, d);
    EXPECT_EQ(c.get(), raw);
    EXPECT_FALSE(d);
    c.reset();
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(JoystickTest, BorrowFromIdAndFromPlayerIndex) {
    SDL_JoystickID id = attachFull();
    ASSERT_NE(id, 0u) << SDL_GetError();
    EXPECT_FALSE(Sdlx::Joystick::fromID(id));

    Sdlx::Joystick owner = Sdlx::Joystick::open(id);
    ASSERT_TRUE(owner);

    Sdlx::Joystick byId = Sdlx::Joystick::fromID(id);
    EXPECT_EQ(byId.get(), owner.get());
    EXPECT_FALSE(byId.owns());

    Sdlx::Joystick raw = Sdlx::Joystick::borrow(owner.get());
    EXPECT_EQ(raw.get(), owner.get());
    EXPECT_FALSE(raw.owns());
    EXPECT_FALSE(Sdlx::Joystick::borrow(nullptr));

    ASSERT_TRUE(owner.setPlayerIndex(3));
    Sdlx::Joystick byPlayer = Sdlx::Joystick::fromPlayerIndex(3);
    EXPECT_EQ(byPlayer.get(), owner.get());
    EXPECT_FALSE(byPlayer.owns());
    EXPECT_FALSE(Sdlx::Joystick::fromPlayerIndex(7));

    byId = Sdlx::Joystick();
    raw = Sdlx::Joystick();
    byPlayer = Sdlx::Joystick();
    owner = Sdlx::Joystick();
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(JoystickTest, ReleaseAndReset) {
    SDL_JoystickID id = attachFull();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Joystick j = Sdlx::Joystick::open(id);
    SDL_Joystick *raw = j.get();
    ASSERT_NE(raw, nullptr);

    // Keep the subsystem up while the released reference is alive.
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_JOYSTICK));
    EXPECT_EQ(j.release(), raw);
    EXPECT_FALSE(j);
    EXPECT_FALSE(j.owns());
    EXPECT_TRUE(SDL_JoystickConnected(raw));

    j.reset(raw);
    EXPECT_EQ(j.get(), raw);
    EXPECT_TRUE(j.owns());

    j.reset();
    EXPECT_FALSE(j);
    SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(JoystickTest, ResetToOwnJoystickKeepsIt) {
    SDL_JoystickID id = attachFull();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Joystick j = Sdlx::Joystick::open(id);
    SDL_Joystick *raw = j.get();
    ASSERT_NE(raw, nullptr);

    j.reset(raw);
    EXPECT_EQ(j.get(), raw);
    EXPECT_TRUE(j.owns());
    EXPECT_EQ(SDL_GetJoystickFromID(id), raw);
    EXPECT_TRUE(SDL_JoystickConnected(raw));

    j.reset();
    EXPECT_FALSE(j);
    EXPECT_EQ(SDL_GetJoystickFromID(id), nullptr);
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(JoystickTest, ReleaseThenCloseByCaller) {
    SDL_JoystickID id = attachFull();
    ASSERT_NE(id, 0u) << SDL_GetError();
    SDL_Joystick *raw = nullptr;
    {
        Sdlx::Joystick j = Sdlx::Joystick::open(id);
        ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_JOYSTICK));
        raw = j.release();
    }
    ASSERT_NE(raw, nullptr);
    SDL_CloseJoystick(raw);
    SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(JoystickTest, StaticsByID) {
    SDL_JoystickID id = attachFull();
    ASSERT_NE(id, 0u) << SDL_GetError();

    EXPECT_TRUE(Sdlx::Joystick::hasAny());
    std::vector<SDL_JoystickID> all = Sdlx::Joystick::getAll();
    EXPECT_NE(std::find(all.begin(), all.end(), id), all.end());

    EXPECT_EQ(Sdlx::Joystick::getNameForID(id), "Sdlx full joystick");
    EXPECT_EQ(Sdlx::Joystick::getPathForID(id), "");
    EXPECT_EQ(Sdlx::Joystick::getPlayerIndexForID(id), -1);
    EXPECT_EQ(Sdlx::Joystick::getVendorForID(id), 0x1234);
    EXPECT_EQ(Sdlx::Joystick::getProductForID(id), 0x5678);
    EXPECT_EQ(Sdlx::Joystick::getTypeForID(id), Sdlx::Joystick::Type::WHEEL);
    EXPECT_TRUE(Sdlx::Joystick::isVirtual(id));

    SDL_GUID guid = Sdlx::Joystick::getGUIDForID(id);
    std::uint16_t vendor = 0;
    std::uint16_t product = 0;
    std::uint16_t version = 0;
    std::uint16_t crc = 0;
    Sdlx::Joystick::getGUIDInfo(guid, &vendor, &product, &version, &crc);
    EXPECT_EQ(vendor, 0x1234);
    EXPECT_EQ(product, 0x5678);
    EXPECT_EQ(version, Sdlx::Joystick::getProductVersionForID(id));
    Sdlx::Joystick::getGUIDInfo(guid, nullptr, nullptr, nullptr, nullptr);

    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(JoystickTest, StaticsFailForUnknownID) {
    EXPECT_EQ(Sdlx::Joystick::getNameForID(0), "");
    EXPECT_EQ(Sdlx::Joystick::getPlayerIndexForID(0), -1);
    EXPECT_EQ(Sdlx::Joystick::getVendorForID(0), 0);
    EXPECT_EQ(Sdlx::Joystick::getTypeForID(0), Sdlx::Joystick::Type::UNKNOWN);
    EXPECT_FALSE(Sdlx::Joystick::isVirtual(0));
}

TEST_F(JoystickTest, MembersReportDeviceValues) {
    SDL_JoystickID id = attachFull();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Joystick j = Sdlx::Joystick::open(id);
    ASSERT_TRUE(j);

    EXPECT_NE(j.getProperties().get(), 0u);
    EXPECT_EQ(j.getName(), "Sdlx full joystick");
    EXPECT_EQ(j.getPath(), "");
    EXPECT_EQ(j.getSerial(), "");
    EXPECT_EQ(j.getPlayerIndex(), -1);
    EXPECT_EQ(j.getVendor(), 0x1234);
    EXPECT_EQ(j.getProduct(), 0x5678);
    (void)j.getProductVersion();
    (void)j.getFirmwareVersion();
    EXPECT_EQ(j.getType(), Sdlx::Joystick::Type::WHEEL);
    EXPECT_TRUE(j.isConnected());
    EXPECT_EQ(j.getID(), id);
    EXPECT_EQ(j.getNumAxes(), 3);
    EXPECT_EQ(j.getNumBalls(), 0);
    EXPECT_EQ(j.getNumHats(), 1);
    EXPECT_EQ(j.getNumButtons(), 4);

    SDL_GUID guid = j.getGUID();
    std::uint16_t vendor = 0;
    Sdlx::Joystick::getGUIDInfo(guid, &vendor, nullptr, nullptr, nullptr);
    EXPECT_EQ(vendor, 0x1234);

    EXPECT_NE(j.getConnectionState(), Sdlx::Joystick::ConnectionState::INVALID);
    int percent = -5;
    EXPECT_NE(j.getPowerInfo(&percent), Sdlx::PowerState::ERROR_STATE);
    EXPECT_LE(percent, 100);
    EXPECT_NE(j.getPowerInfo(), Sdlx::PowerState::ERROR_STATE);

    EXPECT_TRUE(j.setPlayerIndex(2));
    EXPECT_EQ(j.getPlayerIndex(), 2);
    EXPECT_EQ(Sdlx::Joystick::getPlayerIndexForID(id), 2);
    EXPECT_TRUE(j.setPlayerIndex(-1));
    EXPECT_EQ(j.getPlayerIndex(), -1);

    j.reset();
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(JoystickTest, InputsAfterUpdate) {
    SDL_JoystickID id = attachFull();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Joystick j = Sdlx::Joystick::open(id);
    ASSERT_TRUE(j);

    Sdlx::Joystick::setEventsEnabled(false);
    EXPECT_FALSE(Sdlx::Joystick::eventsEnabled());

    ASSERT_TRUE(SDL_SetJoystickVirtualAxis(j.get(), 1, 1234)) << SDL_GetError();
    ASSERT_TRUE(SDL_SetJoystickVirtualButton(j.get(), 2, true)) << SDL_GetError();
    ASSERT_TRUE(SDL_SetJoystickVirtualHat(j.get(), 0, SDL_HAT_UP)) << SDL_GetError();
    ASSERT_TRUE(SDL_SetJoystickVirtualBall(j.get(), 1, 5, -7)) << SDL_GetError();
    Sdlx::Joystick::update();

    EXPECT_EQ(j.getAxis(1), 1234);
    EXPECT_EQ(j.getAxis(0), 0);
    EXPECT_TRUE(j.getButton(2));
    EXPECT_FALSE(j.getButton(3));
    EXPECT_EQ(j.getHat(0), Sdlx::Joystick::Hat::UP);
    int dx = 0;
    int dy = 0;
    // FINDING: SDL 3.4.20 virtual joysticks never copy desc.nballs to the open joystick, so no ball is readable.
    EXPECT_FALSE(j.getBall(1, &dx, &dy));
    EXPECT_STREQ(SDL_GetError(), "Joystick only has 0 balls");
    EXPECT_EQ(dx, 0);
    EXPECT_EQ(dy, 0);

    std::int16_t state = 77;
    (void)j.getAxisInitialState(1, &state);
    EXPECT_FALSE(j.getAxisInitialState(9, &state));

    Sdlx::Joystick::setEventsEnabled(true);
    EXPECT_TRUE(Sdlx::Joystick::eventsEnabled());

    j.reset();
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(JoystickTest, OutputsSucceedWithCallbacks) {
    Calls calls;
    SDL_JoystickID id = attachFull(&calls);
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Joystick j = Sdlx::Joystick::open(id);
    ASSERT_TRUE(j);

    EXPECT_TRUE(j.rumble(100, 200, std::chrono::milliseconds(10))) << SDL_GetError();
    EXPECT_EQ(calls.rumble, 1);
    EXPECT_EQ(calls.lastLow, 100);
    EXPECT_TRUE(j.rumbleTriggers(300, 400, std::chrono::milliseconds(10))) << SDL_GetError();
    EXPECT_EQ(calls.triggers, 1);
    EXPECT_TRUE(j.setLED(1, 2, 3)) << SDL_GetError();
    EXPECT_EQ(calls.led, 1);
    unsigned char packet[4] = {1, 2, 3, 4};
    EXPECT_TRUE(j.sendEffect(packet, 4)) << SDL_GetError();
    EXPECT_EQ(calls.effect, 1);
    EXPECT_EQ(calls.lastEffectSize, 4);

    // A negative duration is refused before the device is asked; one too long to time is shortened, not refused
    SDL_ClearError();
    EXPECT_FALSE(j.rumble(100, 200, std::chrono::milliseconds(-1)));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'duration' is invalid");
    EXPECT_EQ(calls.rumble, 1);
    SDL_ClearError();
    EXPECT_FALSE(j.rumbleTriggers(300, 400, std::chrono::milliseconds(-1)));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'duration' is invalid");
    EXPECT_EQ(calls.triggers, 1);
    EXPECT_TRUE(j.rumble(101, 201, std::chrono::hours(24 * 365))) << SDL_GetError();
    EXPECT_EQ(calls.rumble, 2);
    EXPECT_TRUE(j.rumbleTriggers(301, 401, std::chrono::hours(24 * 365))) << SDL_GetError();
    EXPECT_EQ(calls.triggers, 2);

    j.reset();
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(JoystickTest, OutputsFailWithoutCallbacks) {
    SDL_JoystickID id = attachFull();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Joystick j = Sdlx::Joystick::open(id);
    ASSERT_TRUE(j);
    unsigned char packet[4] = {1, 2, 3, 4};

    EXPECT_FALSE(j.rumble(10, 20, std::chrono::milliseconds(10)));
    EXPECT_STREQ(SDL_GetError(), "That operation is not supported");
    SDL_ClearError();
    EXPECT_FALSE(j.rumbleTriggers(10, 20, std::chrono::milliseconds(10)));
    EXPECT_STREQ(SDL_GetError(), "That operation is not supported");
    SDL_ClearError();
    EXPECT_FALSE(j.setLED(9, 8, 7));
    EXPECT_STREQ(SDL_GetError(), "That operation is not supported");
    SDL_ClearError();
    EXPECT_FALSE(j.sendEffect(packet, 4));
    EXPECT_STREQ(SDL_GetError(), "That operation is not supported");

    j.reset();
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(JoystickTest, EmptyHandleMembersFail) {
    Sdlx::Joystick j;
    char const *message = "Parameter 'joystick' is invalid";
    auto expectMessage = [&]() {
        EXPECT_STREQ(SDL_GetError(), message);
        SDL_ClearError();
    };

    EXPECT_EQ(j.getProperties().get(), 0u);
    expectMessage();
    EXPECT_EQ(j.getName(), "");
    expectMessage();
    EXPECT_EQ(j.getPath(), "");
    expectMessage();
    EXPECT_EQ(j.getSerial(), "");
    expectMessage();
    EXPECT_EQ(j.getPlayerIndex(), -1);
    expectMessage();
    EXPECT_FALSE(j.setPlayerIndex(1));
    expectMessage();
    SDL_GUID guid = j.getGUID();
    for (std::uint8_t byte : guid.data) {
        EXPECT_EQ(byte, 0);
    }
    expectMessage();
    EXPECT_EQ(j.getVendor(), 0);
    expectMessage();
    EXPECT_EQ(j.getProduct(), 0);
    expectMessage();
    EXPECT_EQ(j.getProductVersion(), 0);
    expectMessage();
    EXPECT_EQ(j.getFirmwareVersion(), 0);
    expectMessage();
    EXPECT_EQ(j.getType(), Sdlx::Joystick::Type::UNKNOWN);
    expectMessage();
    EXPECT_FALSE(j.isConnected());
    expectMessage();
    EXPECT_EQ(j.getID(), 0u);
    expectMessage();
    EXPECT_EQ(j.getNumAxes(), 0);
    expectMessage();
    EXPECT_EQ(j.getNumBalls(), 0);
    expectMessage();
    EXPECT_EQ(j.getNumHats(), 0);
    expectMessage();
    EXPECT_EQ(j.getNumButtons(), 0);
    expectMessage();
    EXPECT_EQ(j.getAxis(0), 0);
    expectMessage();
    std::int16_t state = 0;
    EXPECT_FALSE(j.getAxisInitialState(0, &state));
    expectMessage();
    int dx = 0;
    int dy = 0;
    EXPECT_FALSE(j.getBall(0, &dx, &dy));
    expectMessage();
    EXPECT_EQ(j.getHat(0), Sdlx::Joystick::Hat::CENTERED);
    expectMessage();
    EXPECT_FALSE(j.getButton(0));
    expectMessage();
    EXPECT_FALSE(j.rumble(1, 2, std::chrono::milliseconds(3)));
    expectMessage();
    EXPECT_FALSE(j.rumbleTriggers(1, 2, std::chrono::milliseconds(3)));
    expectMessage();
    EXPECT_FALSE(j.setLED(1, 2, 3));
    expectMessage();
    EXPECT_FALSE(j.sendEffect("ab", 2));
    expectMessage();
    EXPECT_EQ(j.getConnectionState(), Sdlx::Joystick::ConnectionState::INVALID);
    expectMessage();
    int percent = 5;
    EXPECT_EQ(j.getPowerInfo(&percent), Sdlx::PowerState::ERROR_STATE);
    EXPECT_EQ(percent, -1);
    expectMessage();
}

TEST_F(JoystickTest, NegativeIndexAndEffectArgumentMessages) {
    Calls calls;
    SDL_JoystickID id = attachFull(&calls);
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Joystick j = Sdlx::Joystick::open(id);
    ASSERT_TRUE(j);

    EXPECT_EQ(j.getAxis(-1), 0);
    EXPECT_STREQ(SDL_GetError(), "Joystick only has 3 axes");
    std::int16_t state = 0;
    EXPECT_FALSE(j.getAxisInitialState(-1, &state));
    EXPECT_STREQ(SDL_GetError(), "Joystick only has 3 axes");
    int dx = 0;
    int dy = 0;
    EXPECT_FALSE(j.getBall(-1, &dx, &dy));
    EXPECT_STREQ(SDL_GetError(), "Joystick only has 0 balls");
    EXPECT_EQ(j.getHat(-1), Sdlx::Joystick::Hat::CENTERED);
    EXPECT_STREQ(SDL_GetError(), "Joystick only has 1 hats");
    EXPECT_FALSE(j.getButton(-1));
    EXPECT_STREQ(SDL_GetError(), "Joystick only has 4 buttons");

    EXPECT_FALSE(j.getButton(4));
    EXPECT_STREQ(SDL_GetError(), "Joystick only has 4 buttons");

    EXPECT_FALSE(j.sendEffect("ab", -1));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'size' is invalid");
    EXPECT_FALSE(j.sendEffect(nullptr, 4));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'data' is invalid");
    EXPECT_EQ(calls.effect, 0);

    j.reset();
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(JoystickTest, LockNestsAndAllowsCalls) {
    SDL_JoystickID id = attachFull();
    ASSERT_NE(id, 0u) << SDL_GetError();
    {
        Sdlx::Joystick::Lock outer;
        Sdlx::Joystick::Lock inner;
        EXPECT_TRUE(Sdlx::Joystick::hasAny());
        EXPECT_EQ(Sdlx::Joystick::getNameForID(id), "Sdlx full joystick");
        Sdlx::Joystick j = Sdlx::Joystick::open(id);
        EXPECT_TRUE(j);
        EXPECT_EQ(j.getNumButtons(), 4);
    }
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(JoystickLifetime, TwoOwnersShareOnePointer) {
    SDL_JoystickID id = attachFull();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Joystick a = Sdlx::Joystick::open(id);
    ASSERT_TRUE(a);
    {
        Sdlx::Joystick b = Sdlx::Joystick::open(id);
        ASSERT_TRUE(b);
        EXPECT_EQ(a.get(), b.get());
    }
    EXPECT_TRUE(a);
    EXPECT_EQ(a.getName(), "Sdlx full joystick");
    a.reset();
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(JoystickLifetime, DetachedOwnerStaysValid) {
    SDL_JoystickID id = attachFull();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Joystick j = Sdlx::Joystick::open(id);
    ASSERT_TRUE(j);
    ASSERT_TRUE(SDL_DetachVirtualJoystick(id)) << SDL_GetError();

    EXPECT_TRUE(j);
    EXPECT_FALSE(j.isConnected());
    EXPECT_EQ(j.getName(), "Sdlx full joystick");
    EXPECT_FALSE(Sdlx::Joystick::open(id));
}

TEST_F(JoystickLifetime, QuitMakesOwnerAndBorrowEmpty) {
    SDL_JoystickID id = attachFull();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Joystick owner = Sdlx::Joystick::open(id);
    ASSERT_TRUE(owner);
    Sdlx::Joystick borrowed = Sdlx::Joystick::borrow(owner.get());
    ASSERT_TRUE(borrowed);

    SDL_Quit();
    EXPECT_EQ(owner.get(), nullptr);
    EXPECT_EQ(borrowed.get(), nullptr);
    EXPECT_FALSE(owner.owns());
    owner = Sdlx::Joystick();
}

TEST_F(JoystickLifetime, BorrowedReadsEmptyAfterOwnerDestroyed) {
    SDL_JoystickID id = attachFull();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Joystick borrowed;
    {
        Sdlx::Joystick owner = Sdlx::Joystick::open(id);
        ASSERT_TRUE(owner);
        borrowed = Sdlx::Joystick::borrow(owner.get());
        EXPECT_TRUE(borrowed);
    }
    EXPECT_EQ(borrowed.get(), nullptr);
    EXPECT_FALSE(borrowed);
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(JoystickLifetime, OwnerHoldsSubsystem) {
    SDL_JoystickID id = attachFull();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Joystick owner = Sdlx::Joystick::open(id);
    ASSERT_TRUE(owner);

    // Drops the fixture's own count; the owner's hold keeps the subsystem up.
    SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
    EXPECT_NE(SDL_WasInit(SDL_INIT_JOYSTICK), 0u);
    EXPECT_TRUE(owner);
    EXPECT_TRUE(owner.isConnected());

    owner = Sdlx::Joystick();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_JOYSTICK) & SDL_INIT_JOYSTICK, 0u);
}
