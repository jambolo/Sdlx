// Tests Gamepad; runs headless with virtual gamepads.

#include <Sdlx/Gamepad.h>
#include <Sdlx/Joystick.h>
#include <Sdlx/VirtualJoystick.h>

#include <SDL3/SDL.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

// Attaches a virtual gamepad with six axes and four buttons.
SDL_JoystickID attachVirtualGamepad() {
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = 6;
    desc.nbuttons = 4;
    desc.name = "Sdlx test gamepad";
    return SDL_AttachVirtualJoystick(&desc);
}

// Attaches a virtual joystick that is not a gamepad: two axes, two buttons.
SDL_JoystickID attachVirtualJoystick() {
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_UNKNOWN;
    desc.naxes = 2;
    desc.nbuttons = 2;
    desc.name = "Sdlx test plain joystick";
    return SDL_AttachVirtualJoystick(&desc);
}

// Describes a virtual gamepad like attachVirtualGamepad, for the Sdlx::VirtualJoystick constructor.
SDL_VirtualJoystickDesc gamepadDesc() {
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = 6;
    desc.nbuttons = 4;
    desc.name = "Sdlx test gamepad";
    return desc;
}

// Counts the output calls a virtual gamepad receives.
struct GamepadCalls {
    int rumble = 0;
    int triggers = 0;
    int led = 0;
    int effect = 0;
    std::uint16_t lastLow = 0;
    std::uint16_t lastHigh = 0;
    std::uint16_t lastLeft = 0;
    std::uint16_t lastRight = 0;
    std::uint8_t lastRed = 0;
    int lastEffectSize = 0;
};

Sdlx::VirtualJoystick::Callbacks gamepadCallbacks(GamepadCalls *calls) {
    Sdlx::VirtualJoystick::Callbacks callbacks;
    callbacks.rumble = [calls](std::uint16_t low, std::uint16_t high) {
        ++calls->rumble;
        calls->lastLow = low;
        calls->lastHigh = high;
        return true;
    };
    callbacks.rumbleTriggers = [calls](std::uint16_t left, std::uint16_t right) {
        ++calls->triggers;
        calls->lastLeft = left;
        calls->lastRight = right;
        return true;
    };
    callbacks.setLED = [calls](std::uint8_t red, std::uint8_t, std::uint8_t) {
        ++calls->led;
        calls->lastRed = red;
        return true;
    };
    callbacks.sendEffect = [calls](void const *, int size) {
        ++calls->effect;
        calls->lastEffectSize = size;
        return true;
    };
    return callbacks;
}

bool contains(std::string const &text, char const *part) { return text.find(part) != std::string::npos; }

} // namespace

static_assert(std::is_copy_constructible_v<Sdlx::Gamepad>);
static_assert(std::is_copy_assignable_v<Sdlx::Gamepad>);
static_assert(std::is_nothrow_move_constructible_v<Sdlx::Gamepad>);
static_assert(std::is_nothrow_move_assignable_v<Sdlx::Gamepad>);
static_assert(!std::is_convertible_v<Sdlx::Gamepad, bool>);

class GamepadLifetimeSdlBehavior : public ::testing::Test {
  protected:
    void SetUp() override {
        if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
            GTEST_SKIP() << SDL_GetError();
        }
    }

    void TearDown() override { SDL_Quit(); }
};

// Reopening returns the same open gamepad, even after the device is detached.
TEST_F(GamepadLifetimeSdlBehavior, SameOpenGamepadReturnedOnReopenEvenAfterDetach) {
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    SDL_Gamepad *g = SDL_OpenGamepad(id);
    ASSERT_NE(g, nullptr) << SDL_GetError();
    SDL_Gamepad *second = SDL_OpenGamepad(SDL_GetGamepadID(g));
    EXPECT_EQ(second, g);
    SDL_DetachVirtualJoystick(id);
    EXPECT_FALSE(SDL_GamepadConnected(g));
    SDL_Gamepad *third = SDL_OpenGamepad(id);
    EXPECT_EQ(third, g);
    SDL_CloseGamepad(third);
    SDL_CloseGamepad(second);
    SDL_CloseGamepad(g);
}

// Each open adds a reference; only the last close frees the gamepad.
TEST_F(GamepadLifetimeSdlBehavior, CloseDecrementsAndLastCloseFrees) {
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    SDL_Gamepad *g = SDL_OpenGamepad(id);
    ASSERT_NE(g, nullptr) << SDL_GetError();
    SDL_Gamepad *second = SDL_OpenGamepad(id);
    ASSERT_EQ(second, g);
    SDL_CloseGamepad(g);
    EXPECT_EQ(SDL_GetGamepadFromID(id), g);
    SDL_CloseGamepad(second);
    EXPECT_EQ(SDL_GetGamepadFromID(id), nullptr);
    SDL_DetachVirtualJoystick(id);
}

// Quitting the gamepad subsystem force-closes open gamepads while the joystick subsystem stays up.
TEST_F(GamepadLifetimeSdlBehavior, GamepadQuitForceClosesWhileJoystickStaysUp) {
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_JOYSTICK)) << SDL_GetError();
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    SDL_Gamepad *g = SDL_OpenGamepad(id);
    ASSERT_NE(g, nullptr) << SDL_GetError();
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
    EXPECT_EQ(SDL_WasInit(SDL_INIT_GAMEPAD) & SDL_INIT_GAMEPAD, 0u);
    EXPECT_NE(SDL_WasInit(SDL_INIT_JOYSTICK), 0u);
    EXPECT_EQ(SDL_GetGamepadFromID(id), nullptr);
    SDL_DetachVirtualJoystick(id);
}

// A gamepad's properties are those of its underlying joystick.
TEST_F(GamepadLifetimeSdlBehavior, GamepadPropertiesAreItsJoysticks) {
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    SDL_Gamepad *g = SDL_OpenGamepad(id);
    ASSERT_NE(g, nullptr) << SDL_GetError();
    SDL_PropertiesID props = SDL_GetGamepadProperties(g);
    EXPECT_NE(props, 0u);
    EXPECT_EQ(props, SDL_GetJoystickProperties(SDL_GetGamepadJoystick(g)));
    SDL_CloseGamepad(g);
    SDL_DetachVirtualJoystick(id);
}

// The gamepad's joystick is shared with SDL_OpenJoystick and survives the gamepad when separately opened.
TEST_F(GamepadLifetimeSdlBehavior, GamepadJoystickIsSharedAndOutlivesGamepadWithOwnReference) {
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    SDL_Gamepad *g = SDL_OpenGamepad(id);
    ASSERT_NE(g, nullptr) << SDL_GetError();
    SDL_Joystick *j = SDL_OpenJoystick(id);
    ASSERT_NE(j, nullptr) << SDL_GetError();
    EXPECT_EQ(j, SDL_GetGamepadJoystick(g));
    SDL_PropertiesID props = SDL_GetJoystickProperties(j);
    EXPECT_TRUE(SDL_SetNumberProperty(props, "sdlx.test", 42));
    SDL_CloseGamepad(g);
    EXPECT_EQ(SDL_GetJoystickFromID(id), j);
    EXPECT_EQ(SDL_GetNumberProperty(props, "sdlx.test", 0), 42);
    SDL_CloseJoystick(j);
    SDL_DetachVirtualJoystick(id);
}

// An added mapping does not survive SDL_Quit.
TEST_F(GamepadLifetimeSdlBehavior, AddedMappingIsGoneAfterQuit) {
    char const *mapping = "03000000efbe0000adde000000000000,Sdlx test mapping,a:b0,b:b1,x:b2,y:b3,";
    ASSERT_EQ(SDL_AddGamepadMapping(mapping), 1) << SDL_GetError();
    char *text = SDL_GetGamepadMappingForGUID(SDL_StringToGUID("03000000efbe0000adde000000000000"));
    ASSERT_NE(text, nullptr) << SDL_GetError();
    EXPECT_NE(std::string(text).find("Sdlx test mapping"), std::string::npos);
    SDL_free(text);
    SDL_Quit();
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_GAMEPAD)) << SDL_GetError();
    char *after = SDL_GetGamepadMappingForGUID(SDL_StringToGUID("03000000efbe0000adde000000000000"));
    EXPECT_EQ(after, nullptr);
    SDL_free(after);
}

// A virtual joystick of gamepad type has a mapping and opens as a gamepad.
TEST_F(GamepadLifetimeSdlBehavior, VirtualGamepadTypeHasMapping) {
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    EXPECT_TRUE(SDL_IsGamepad(id));
    SDL_Gamepad *g = SDL_OpenGamepad(id);
    EXPECT_NE(g, nullptr) << SDL_GetError();
    SDL_CloseGamepad(g);
    SDL_DetachVirtualJoystick(id);
}

class GamepadTest : public ::testing::Test {
  protected:
    void SetUp() override {
        if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
            GTEST_SKIP() << SDL_GetError();
        }
    }

    void TearDown() override { SDL_Quit(); }
};

class GamepadLifetime : public ::testing::Test {
  protected:
    void SetUp() override {
        if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
            GTEST_SKIP() << SDL_GetError();
        }
    }

    void TearDown() override { SDL_Quit(); }
};

TEST_F(GamepadTest, OpenCreatesOwner) {
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    {
        Sdlx::Gamepad g = Sdlx::Gamepad::open(id);
        EXPECT_TRUE(g);
        EXPECT_TRUE(g.owns());
        EXPECT_EQ(g.get(), SDL_GetGamepadFromID(id));
        EXPECT_EQ(g.getID(), id);
    }
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(GamepadTest, OpenFailsForUnknownId) {
    SDL_ClearError();
    Sdlx::Gamepad g = Sdlx::Gamepad::open(0x7fffffff);
    EXPECT_FALSE(g);
    EXPECT_EQ(g.get(), nullptr);
    EXPECT_STRNE(SDL_GetError(), "");
}

TEST_F(GamepadTest, OpenFailsForNonGamepadJoystick) {
    SDL_JoystickID id = attachVirtualJoystick();
    ASSERT_NE(id, 0u) << SDL_GetError();
    SDL_ClearError();
    Sdlx::Gamepad g = Sdlx::Gamepad::open(id);
    EXPECT_FALSE(g);
    EXPECT_STRNE(SDL_GetError(), "");
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(GamepadTest, EmptyObject) {
    Sdlx::Gamepad g;
    EXPECT_FALSE(g);
    EXPECT_FALSE(g.owns());
    EXPECT_EQ(g.get(), nullptr);

    char const *message = "Parameter 'gamepad' is invalid";
    auto expectMessage = [&]() {
        EXPECT_STREQ(SDL_GetError(), message);
        SDL_ClearError();
    };
    SDL_ClearError();

    EXPECT_FALSE(g.getJoystick());
    expectMessage();
    EXPECT_EQ(g.getProperties().get(), 0u);
    expectMessage();
    EXPECT_EQ(g.getID(), 0u);
    expectMessage();
    EXPECT_EQ(g.getName(), "");
    expectMessage();
    EXPECT_EQ(g.getPath(), "");
    expectMessage();
    EXPECT_EQ(g.getSerial(), "");
    expectMessage();
    EXPECT_EQ(g.getType(), Sdlx::Gamepad::Type::UNKNOWN);
    expectMessage();
    EXPECT_EQ(g.getRealType(), Sdlx::Gamepad::Type::UNKNOWN);
    expectMessage();
    EXPECT_EQ(g.getPlayerIndex(), -1);
    expectMessage();
    EXPECT_FALSE(g.setPlayerIndex(1));
    expectMessage();
    EXPECT_EQ(g.getVendor(), 0);
    expectMessage();
    EXPECT_EQ(g.getProduct(), 0);
    expectMessage();
    EXPECT_EQ(g.getProductVersion(), 0);
    expectMessage();
    EXPECT_EQ(g.getFirmwareVersion(), 0);
    expectMessage();
    EXPECT_EQ(g.getSteamHandle(), 0u);
    expectMessage();
    EXPECT_EQ(g.getConnectionState(), Sdlx::Joystick::ConnectionState::INVALID);
    expectMessage();
    int percent = 5;
    EXPECT_EQ(g.getPowerInfo(&percent), Sdlx::PowerState::ERROR_STATE);
    EXPECT_EQ(percent, -1);
    expectMessage();
    EXPECT_FALSE(g.isConnected());
    expectMessage();
    EXPECT_EQ(g.getMapping(), "");
    expectMessage();
    EXPECT_TRUE(g.getBindings().empty());
    expectMessage();
    EXPECT_FALSE(g.hasAxis(Sdlx::Gamepad::Axis::LEFT_X));
    expectMessage();
    EXPECT_EQ(g.getAxis(Sdlx::Gamepad::Axis::LEFT_X), 0);
    expectMessage();
    EXPECT_FALSE(g.hasButton(Sdlx::Gamepad::Button::SOUTH));
    expectMessage();
    EXPECT_FALSE(g.getButton(Sdlx::Gamepad::Button::SOUTH));
    expectMessage();
    EXPECT_EQ(g.getButtonLabel(Sdlx::Gamepad::Button::SOUTH), Sdlx::Gamepad::ButtonLabel::UNKNOWN);
    expectMessage();
    EXPECT_EQ(g.getAppleSFSymbolsNameForButton(Sdlx::Gamepad::Button::SOUTH), "");
    expectMessage();
    EXPECT_EQ(g.getAppleSFSymbolsNameForAxis(Sdlx::Gamepad::Axis::LEFT_X), "");
    expectMessage();
    EXPECT_EQ(g.getNumTouchpads(), 0);
    expectMessage();
    EXPECT_EQ(g.getNumTouchpadFingers(0), 0);
    expectMessage();
    EXPECT_FALSE(g.getTouchpadFinger(0, 0, nullptr, nullptr, nullptr, nullptr));
    expectMessage();
    EXPECT_FALSE(g.hasSensor(Sdlx::Sensor::Type::ACCEL));
    expectMessage();
    EXPECT_FALSE(g.setSensorEnabled(Sdlx::Sensor::Type::ACCEL, true));
    expectMessage();
    EXPECT_FALSE(g.isSensorEnabled(Sdlx::Sensor::Type::ACCEL));
    expectMessage();
    EXPECT_EQ(g.getSensorDataRate(Sdlx::Sensor::Type::ACCEL), 0.0f);
    expectMessage();
    float data[3] = {};
    EXPECT_FALSE(g.getSensorData(Sdlx::Sensor::Type::ACCEL, data, 3));
    expectMessage();
    EXPECT_FALSE(g.rumble(1, 2, std::chrono::milliseconds(3)));
    expectMessage();
    EXPECT_FALSE(g.rumbleTriggers(1, 2, std::chrono::milliseconds(3)));
    expectMessage();
    EXPECT_FALSE(g.setLED(1, 2, 3));
    expectMessage();
    EXPECT_FALSE(g.sendEffect("ab", 2));
    expectMessage();
}

TEST_F(GamepadTest, CopyConstructionAndAssignment) {
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Gamepad a = Sdlx::Gamepad::open(id);
    ASSERT_TRUE(a);

    Sdlx::Gamepad b(a);
    EXPECT_EQ(b.get(), a.get());
    EXPECT_TRUE(b.owns());

    Sdlx::Gamepad c;
    c = a;
    EXPECT_EQ(c.get(), a.get());
    EXPECT_TRUE(c.owns());

    Sdlx::Gamepad &alias = c;
    c = alias;
    EXPECT_EQ(c.get(), a.get());
    EXPECT_TRUE(c.owns());

    Sdlx::Gamepad borrowed = Sdlx::Gamepad::borrow(a.get());
    ASSERT_TRUE(borrowed);
    Sdlx::Gamepad borrowedCopy(borrowed);
    EXPECT_EQ(borrowedCopy.get(), a.get());
    EXPECT_FALSE(borrowedCopy.owns());

    Sdlx::Gamepad empty;
    Sdlx::Gamepad emptyCopy(empty);
    EXPECT_FALSE(emptyCopy);
    EXPECT_FALSE(emptyCopy.owns());

    b = Sdlx::Gamepad();
    c = Sdlx::Gamepad();
    a = Sdlx::Gamepad();
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(GamepadTest, MoveConstructionAndAssignment) {
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Gamepad a = Sdlx::Gamepad::open(id);
    SDL_Gamepad *raw = a.get();
    ASSERT_NE(raw, nullptr);

    Sdlx::Gamepad b(std::move(a));
    EXPECT_EQ(b.get(), raw);
    EXPECT_FALSE(a);
    EXPECT_TRUE(b.owns());

    Sdlx::Gamepad c;
    c = std::move(b);
    EXPECT_EQ(c.get(), raw);
    EXPECT_FALSE(b);

    Sdlx::Gamepad d = Sdlx::Gamepad::open(id);
    d = std::move(c);
    EXPECT_EQ(d.get(), raw);
    EXPECT_FALSE(c);
    EXPECT_TRUE(d.owns());

    d.reset();
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(GamepadTest, Swap) {
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Gamepad a = Sdlx::Gamepad::open(id);
    SDL_Gamepad *raw = a.get();
    ASSERT_NE(raw, nullptr);
    Sdlx::Gamepad b;

    swap(a, b);
    EXPECT_FALSE(a);
    EXPECT_EQ(b.get(), raw);
    EXPECT_TRUE(b.owns());

    b.swap(a);
    EXPECT_EQ(a.get(), raw);
    EXPECT_FALSE(b);

    a.reset();
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(GamepadTest, Borrow) {
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Gamepad owner = Sdlx::Gamepad::open(id);
    ASSERT_TRUE(owner);
    {
        Sdlx::Gamepad borrowed = Sdlx::Gamepad::borrow(owner.get());
        EXPECT_TRUE(borrowed);
        EXPECT_FALSE(borrowed.owns());
        EXPECT_EQ(borrowed.get(), owner.get());
    }
    EXPECT_NE(SDL_GetGamepadFromID(id), nullptr);
    owner.reset();
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(GamepadTest, BorrowNullIsEmpty) {
    Sdlx::Gamepad g = Sdlx::Gamepad::borrow(nullptr);
    EXPECT_FALSE(g);
    EXPECT_FALSE(g.owns());
    EXPECT_EQ(g.get(), nullptr);
}

TEST_F(GamepadTest, Share) {
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Gamepad opened = Sdlx::Gamepad::open(id);
    ASSERT_TRUE(opened);
    SDL_Gamepad *raw = opened.get();

    Sdlx::Gamepad shared = Sdlx::Gamepad::share(raw);
    EXPECT_TRUE(shared.owns());
    EXPECT_EQ(shared.get(), raw);

    opened = Sdlx::Gamepad();
    EXPECT_TRUE(shared);
    EXPECT_EQ(shared.get(), raw);
    EXPECT_EQ(SDL_GetGamepadFromID(id), raw);

    EXPECT_FALSE(Sdlx::Gamepad::share(nullptr));
    shared.reset();
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(GamepadTest, FromIDAndFromPlayerIndex) {
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    EXPECT_FALSE(Sdlx::Gamepad::fromID(id));

    Sdlx::Gamepad owner = Sdlx::Gamepad::open(id);
    ASSERT_TRUE(owner);

    Sdlx::Gamepad byId = Sdlx::Gamepad::fromID(id);
    EXPECT_EQ(byId.get(), owner.get());
    EXPECT_FALSE(byId.owns());

    ASSERT_TRUE(owner.setPlayerIndex(7)) << SDL_GetError();
    Sdlx::Gamepad byPlayer = Sdlx::Gamepad::fromPlayerIndex(7);
    EXPECT_EQ(byPlayer.get(), owner.get());
    EXPECT_FALSE(byPlayer.owns());

    byId = Sdlx::Gamepad();
    byPlayer = Sdlx::Gamepad();
    owner = Sdlx::Gamepad();
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(GamepadTest, ReleaseAndReset) {
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Gamepad g = Sdlx::Gamepad::open(id);
    SDL_Gamepad *raw = g.get();
    ASSERT_NE(raw, nullptr);

    EXPECT_EQ(g.release(), raw);
    EXPECT_FALSE(g);
    EXPECT_FALSE(g.owns());
    EXPECT_EQ(SDL_GetGamepadFromID(id), raw);
    SDL_CloseGamepad(raw);
    EXPECT_EQ(SDL_GetGamepadFromID(id), nullptr);

    g.reset(SDL_OpenGamepad(id));
    EXPECT_TRUE(g);
    EXPECT_TRUE(g.owns());
    EXPECT_NE(SDL_GetGamepadFromID(id), nullptr);

    g.reset();
    EXPECT_FALSE(g);
    EXPECT_EQ(SDL_GetGamepadFromID(id), nullptr);
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(GamepadTest, ResetToOwnGamepadKeepsIt) {
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Gamepad g = Sdlx::Gamepad::open(id);
    SDL_Gamepad *raw = g.get();
    ASSERT_NE(raw, nullptr);

    g.reset(raw);
    EXPECT_EQ(g.get(), raw);
    EXPECT_TRUE(g.owns());
    EXPECT_EQ(SDL_GetGamepadFromID(id), raw);
    EXPECT_TRUE(SDL_GamepadConnected(raw));

    g.reset();
    EXPECT_FALSE(g);
    EXPECT_EQ(SDL_GetGamepadFromID(id), nullptr);
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(GamepadLifetime, CopiesShareOnePointerAndEachHoldsAReference) {
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Gamepad copy;
    {
        Sdlx::Gamepad original = Sdlx::Gamepad::open(id);
        ASSERT_TRUE(original);
        copy = original;
        EXPECT_EQ(copy.get(), original.get());
    }
    EXPECT_TRUE(copy);
    EXPECT_NE(SDL_GetGamepadFromID(id), nullptr);
    copy = Sdlx::Gamepad();
    EXPECT_EQ(SDL_GetGamepadFromID(id), nullptr);
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(GamepadLifetime, CopyAfterDetachSucceeds) {
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Gamepad owner = Sdlx::Gamepad::open(id);
    ASSERT_TRUE(owner);
    ASSERT_TRUE(SDL_DetachVirtualJoystick(id)) << SDL_GetError();

    Sdlx::Gamepad copy(owner);
    EXPECT_TRUE(copy);
    EXPECT_TRUE(copy.owns());
    EXPECT_EQ(copy.get(), owner.get());
    EXPECT_FALSE(copy.isConnected());
}

TEST_F(GamepadLifetime, QuitMakesOwnerCopyAndBorrowEmpty) {
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Gamepad owner = Sdlx::Gamepad::open(id);
    ASSERT_TRUE(owner);
    Sdlx::Gamepad copy(owner);
    Sdlx::Gamepad borrowed = Sdlx::Gamepad::borrow(owner.get());
    ASSERT_TRUE(copy);
    ASSERT_TRUE(borrowed);

    SDL_Quit();
    EXPECT_FALSE(owner);
    EXPECT_FALSE(copy);
    EXPECT_FALSE(borrowed);
    EXPECT_EQ(owner.get(), nullptr);
    EXPECT_EQ(copy.get(), nullptr);
    EXPECT_EQ(borrowed.get(), nullptr);
    EXPECT_FALSE(owner.owns());

    owner = Sdlx::Gamepad();
    copy = Sdlx::Gamepad();
    borrowed = Sdlx::Gamepad();
}

TEST_F(GamepadLifetime, GetJoystickIsBorrowed) {
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Joystick joystick;
    {
        Sdlx::Gamepad owner = Sdlx::Gamepad::open(id);
        ASSERT_TRUE(owner);
        joystick = owner.getJoystick();
        EXPECT_TRUE(joystick);
        EXPECT_FALSE(joystick.owns());
        EXPECT_EQ(joystick.get(), SDL_GetGamepadJoystick(owner.get()));
    }
    EXPECT_FALSE(joystick);
    EXPECT_EQ(joystick.get(), nullptr);
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(GamepadLifetime, GetJoystickStaysValidWithJoystickOwner) {
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Joystick owner = Sdlx::Joystick::open(id);
    ASSERT_TRUE(owner);
    Sdlx::Joystick borrowed;
    {
        Sdlx::Gamepad gamepad = Sdlx::Gamepad::open(id);
        ASSERT_TRUE(gamepad);
        borrowed = gamepad.getJoystick();
        EXPECT_TRUE(borrowed);
        EXPECT_EQ(borrowed.get(), owner.get());
    }
    EXPECT_TRUE(borrowed);
    EXPECT_EQ(borrowed.get(), owner.get());
    owner.reset();
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(GamepadLifetime, OwnerHoldsSubsystem) {
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Gamepad owner = Sdlx::Gamepad::open(id);
    ASSERT_TRUE(owner);

    // Drops the fixture's own count; the owner's hold keeps the subsystem up.
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
    EXPECT_NE(SDL_WasInit(SDL_INIT_GAMEPAD), 0u);
    EXPECT_TRUE(owner);
    EXPECT_TRUE(owner.isConnected());

    owner = Sdlx::Gamepad();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_GAMEPAD) & SDL_INIT_GAMEPAD, 0u);
}

TEST_F(GamepadLifetime, DestroyingBorrowedDoesNotClose) {
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Gamepad owner = Sdlx::Gamepad::open(id);
    ASSERT_TRUE(owner);
    {
        Sdlx::Gamepad borrowed = Sdlx::Gamepad::fromID(id);
        ASSERT_TRUE(borrowed);
        Sdlx::Gamepad copy(borrowed);
        EXPECT_FALSE(copy.owns());
    }
    EXPECT_TRUE(owner);
    EXPECT_EQ(SDL_GetGamepadFromID(id), owner.get());
    owner.reset();
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(GamepadTest, StaticsByIDMatchMembersAndSdl) {
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Gamepad owner = Sdlx::Gamepad::open(id);
    ASSERT_TRUE(owner);

    EXPECT_TRUE(Sdlx::Gamepad::isGamepad(id));
    std::vector<SDL_JoystickID> all = Sdlx::Gamepad::getAll();
    EXPECT_NE(std::find(all.begin(), all.end(), id), all.end());
    EXPECT_TRUE(Sdlx::Gamepad::hasAny());
    EXPECT_EQ(Sdlx::Gamepad::getNameForID(id), "Sdlx test gamepad");
    EXPECT_EQ(Sdlx::Gamepad::getNameForID(id), owner.getName());
    EXPECT_EQ(Sdlx::Gamepad::getPathForID(id), owner.getPath());
    EXPECT_EQ(Sdlx::Gamepad::getPlayerIndexForID(id), owner.getPlayerIndex());
    SDL_GUID guid = Sdlx::Gamepad::getGUIDForID(id);
    SDL_GUID sdlGuid = SDL_GetGamepadGUIDForID(id);
    EXPECT_EQ(std::memcmp(guid.data, sdlGuid.data, sizeof(guid.data)), 0);
    EXPECT_EQ(Sdlx::Gamepad::getVendorForID(id), owner.getVendor());
    EXPECT_EQ(Sdlx::Gamepad::getProductForID(id), owner.getProduct());
    EXPECT_EQ(Sdlx::Gamepad::getProductVersionForID(id), owner.getProductVersion());
    EXPECT_EQ(Sdlx::Gamepad::getTypeForID(id), static_cast<Sdlx::Gamepad::Type>(SDL_GetGamepadTypeForID(id)));
    EXPECT_EQ(Sdlx::Gamepad::getRealTypeForID(id), static_cast<Sdlx::Gamepad::Type>(SDL_GetRealGamepadTypeForID(id)));
    EXPECT_EQ(Sdlx::Gamepad::getRealTypeForID(id), owner.getRealType());
    char *mapping = SDL_GetGamepadMappingForID(id);
    ASSERT_NE(mapping, nullptr) << SDL_GetError();
    EXPECT_EQ(Sdlx::Gamepad::getMappingForID(id), mapping);
    SDL_free(mapping);

    owner.reset();
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(GamepadTest, StaticsFailForUnknownID) {
    EXPECT_EQ(Sdlx::Gamepad::getNameForID(0x7fffffff), "");
    EXPECT_FALSE(Sdlx::Gamepad::isGamepad(0x7fffffff));
}

TEST_F(GamepadTest, MembersReportDeviceValues) {
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Gamepad g = Sdlx::Gamepad::open(id);
    ASSERT_TRUE(g);

    EXPECT_EQ(g.getID(), id);
    EXPECT_EQ(g.getName(), "Sdlx test gamepad");
    EXPECT_EQ(g.getType(), Sdlx::Gamepad::getTypeForID(id));
    EXPECT_NE(g.getConnectionState(), Sdlx::Joystick::ConnectionState::INVALID);
    EXPECT_TRUE(g.isConnected());
    int percent = 0;
    EXPECT_NE(g.getPowerInfo(&percent), Sdlx::PowerState::ERROR_STATE);
    EXPECT_FALSE(g.getMapping().empty());
    EXPECT_FALSE(g.getBindings().empty());
    EXPECT_TRUE(g.getJoystick());
    EXPECT_NE(g.getProperties().get(), 0u);
    ASSERT_TRUE(g.setPlayerIndex(5)) << SDL_GetError();
    EXPECT_EQ(g.getPlayerIndex(), 5);

    g.reset();
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(GamepadTest, EventsEnabledRoundTrip) {
    Sdlx::Gamepad::setEventsEnabled(false);
    EXPECT_FALSE(Sdlx::Gamepad::eventsEnabled());
    Sdlx::Gamepad::setEventsEnabled(true);
    EXPECT_TRUE(Sdlx::Gamepad::eventsEnabled());
}

TEST_F(GamepadTest, AxesAndButtonsAfterUpdate) {
    Sdlx::VirtualJoystick virtualJoystick(gamepadDesc());
    ASSERT_TRUE(virtualJoystick) << SDL_GetError();
    Sdlx::Gamepad g = Sdlx::Gamepad::open(virtualJoystick.getID());
    ASSERT_TRUE(g);

    EXPECT_TRUE(g.hasAxis(Sdlx::Gamepad::Axis::LEFT_X));
    EXPECT_TRUE(g.hasButton(Sdlx::Gamepad::Button::SOUTH));
    EXPECT_TRUE(virtualJoystick.setAxis(0, 1000));
    EXPECT_TRUE(virtualJoystick.setAxis(4, 32767));
    EXPECT_TRUE(virtualJoystick.setButton(0, true));
    Sdlx::Gamepad::update();
    EXPECT_EQ(g.getAxis(Sdlx::Gamepad::Axis::LEFT_X), 1000);
    EXPECT_EQ(g.getAxis(Sdlx::Gamepad::Axis::LEFT_TRIGGER), 32767);
    EXPECT_TRUE(g.getButton(Sdlx::Gamepad::Button::SOUTH));
    EXPECT_FALSE(g.getButton(Sdlx::Gamepad::Button::EAST));
    EXPECT_EQ(g.getButtonLabel(Sdlx::Gamepad::Button::SOUTH),
              Sdlx::Gamepad::getButtonLabelForType(g.getType(), Sdlx::Gamepad::Button::SOUTH));
}

TEST_F(GamepadTest, Touchpads) {
    SDL_VirtualJoystickDesc desc = gamepadDesc();
    SDL_VirtualJoystickTouchpadDesc touchpad{};
    touchpad.nfingers = 2;
    desc.ntouchpads = 1;
    desc.touchpads = &touchpad;
    Sdlx::VirtualJoystick virtualJoystick(desc);
    ASSERT_TRUE(virtualJoystick) << SDL_GetError();
    Sdlx::Gamepad g = Sdlx::Gamepad::open(virtualJoystick.getID());
    ASSERT_TRUE(g);

    EXPECT_EQ(g.getNumTouchpads(), 1);
    EXPECT_EQ(g.getNumTouchpadFingers(0), 2);
    EXPECT_EQ(g.getNumTouchpadFingers(5), 0);

    EXPECT_TRUE(virtualJoystick.setTouchpad(0, 0, true, 0.25f, 0.5f, 1.0f));
    Sdlx::Gamepad::update();
    bool down = false;
    float x = 0.0f;
    float y = 0.0f;
    float pressure = 0.0f;
    EXPECT_TRUE(g.getTouchpadFinger(0, 0, &down, &x, &y, &pressure)) << SDL_GetError();
    EXPECT_TRUE(down);
    EXPECT_EQ(x, 0.25f);
    EXPECT_EQ(y, 0.5f);
    EXPECT_EQ(pressure, 1.0f);
    EXPECT_TRUE(g.getTouchpadFinger(0, 0, nullptr, nullptr, nullptr, nullptr)) << SDL_GetError();

    SDL_ClearError();
    EXPECT_FALSE(g.getTouchpadFinger(1, 0, &down, &x, &y, &pressure));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'touchpad' is invalid");
    SDL_ClearError();
    EXPECT_FALSE(g.getTouchpadFinger(0, 2, &down, &x, &y, &pressure));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'finger' is invalid");
}

TEST_F(GamepadTest, Sensors) {
    SDL_VirtualJoystickDesc desc = gamepadDesc();
    SDL_VirtualJoystickSensorDesc sensor{};
    sensor.type = SDL_SENSOR_ACCEL;
    sensor.rate = 100.0f;
    desc.nsensors = 1;
    desc.sensors = &sensor;
    Sdlx::VirtualJoystick virtualJoystick(desc);
    ASSERT_TRUE(virtualJoystick) << SDL_GetError();
    Sdlx::Gamepad g = Sdlx::Gamepad::open(virtualJoystick.getID());
    ASSERT_TRUE(g);

    EXPECT_TRUE(g.hasSensor(Sdlx::Sensor::Type::ACCEL));
    EXPECT_FALSE(g.hasSensor(Sdlx::Sensor::Type::GYRO));
    EXPECT_EQ(g.getSensorDataRate(Sdlx::Sensor::Type::ACCEL), 100.0f);
    EXPECT_TRUE(g.setSensorEnabled(Sdlx::Sensor::Type::ACCEL, true)) << SDL_GetError();
    EXPECT_TRUE(g.isSensorEnabled(Sdlx::Sensor::Type::ACCEL));

    float const values[3] = {1.0f, 2.0f, 3.0f};
    EXPECT_TRUE(virtualJoystick.sendSensorData(Sdlx::Sensor::Type::ACCEL, std::chrono::nanoseconds(1), values, 3));
    Sdlx::Gamepad::update();
    float out[3] = {};
    EXPECT_TRUE(g.getSensorData(Sdlx::Sensor::Type::ACCEL, out, 3)) << SDL_GetError();
    EXPECT_EQ(out[0], 1.0f);
    EXPECT_EQ(out[1], 2.0f);
    EXPECT_EQ(out[2], 3.0f);

    SDL_ClearError();
    EXPECT_FALSE(g.getSensorData(Sdlx::Sensor::Type::GYRO, out, 3));
    EXPECT_STREQ(SDL_GetError(), "That operation is not supported");
}

TEST_F(GamepadTest, OutputsSucceedWithCallbacks) {
    GamepadCalls calls;
    Sdlx::VirtualJoystick virtualJoystick(gamepadDesc(), gamepadCallbacks(&calls));
    ASSERT_TRUE(virtualJoystick) << SDL_GetError();
    Sdlx::Gamepad g = Sdlx::Gamepad::open(virtualJoystick.getID());
    ASSERT_TRUE(g);

    EXPECT_TRUE(g.rumble(100, 200, std::chrono::milliseconds(10))) << SDL_GetError();
    EXPECT_EQ(calls.rumble, 1);
    EXPECT_EQ(calls.lastLow, 100);
    EXPECT_EQ(calls.lastHigh, 200);
    EXPECT_TRUE(g.rumbleTriggers(300, 400, std::chrono::milliseconds(10))) << SDL_GetError();
    EXPECT_EQ(calls.triggers, 1);
    EXPECT_EQ(calls.lastLeft, 300);
    EXPECT_EQ(calls.lastRight, 400);
    EXPECT_TRUE(g.setLED(1, 2, 3)) << SDL_GetError();
    EXPECT_EQ(calls.led, 1);
    EXPECT_EQ(calls.lastRed, 1);
    unsigned char packet[4] = {1, 2, 3, 4};
    EXPECT_TRUE(g.sendEffect(packet, 4)) << SDL_GetError();
    EXPECT_EQ(calls.effect, 1);
    EXPECT_EQ(calls.lastEffectSize, 4);

    // A negative duration is refused before the device is asked; one too long to time is shortened, not refused
    SDL_ClearError();
    EXPECT_FALSE(g.rumble(100, 200, std::chrono::milliseconds(-1)));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'duration' is invalid");
    EXPECT_EQ(calls.rumble, 1);
    SDL_ClearError();
    EXPECT_FALSE(g.rumbleTriggers(300, 400, std::chrono::milliseconds(-1)));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'duration' is invalid");
    EXPECT_EQ(calls.triggers, 1);
    EXPECT_TRUE(g.rumble(101, 201, std::chrono::hours(24 * 365))) << SDL_GetError();
    EXPECT_EQ(calls.rumble, 2);
    EXPECT_TRUE(g.rumbleTriggers(301, 401, std::chrono::hours(24 * 365))) << SDL_GetError();
    EXPECT_EQ(calls.triggers, 2);
}

TEST_F(GamepadTest, OutputsFailWithoutCallbacks) {
    Sdlx::VirtualJoystick virtualJoystick(gamepadDesc());
    ASSERT_TRUE(virtualJoystick) << SDL_GetError();
    Sdlx::Gamepad g = Sdlx::Gamepad::open(virtualJoystick.getID());
    ASSERT_TRUE(g);
    unsigned char packet[4] = {1, 2, 3, 4};

    EXPECT_FALSE(g.rumble(10, 20, std::chrono::milliseconds(10)));
    EXPECT_STREQ(SDL_GetError(), "That operation is not supported");
    SDL_ClearError();
    EXPECT_FALSE(g.rumbleTriggers(10, 20, std::chrono::milliseconds(10)));
    EXPECT_STREQ(SDL_GetError(), "That operation is not supported");
    SDL_ClearError();
    EXPECT_FALSE(g.setLED(9, 8, 7));
    EXPECT_STREQ(SDL_GetError(), "That operation is not supported");
    SDL_ClearError();
    EXPECT_FALSE(g.sendEffect(packet, 4));
    EXPECT_STREQ(SDL_GetError(), "That operation is not supported");
}

TEST_F(GamepadTest, ArgumentMessages) {
    GamepadCalls calls;
    Sdlx::VirtualJoystick virtualJoystick(gamepadDesc(), gamepadCallbacks(&calls));
    ASSERT_TRUE(virtualJoystick) << SDL_GetError();
    Sdlx::Gamepad g = Sdlx::Gamepad::open(virtualJoystick.getID());
    ASSERT_TRUE(g);
    float out[3] = {};

    SDL_ClearError();
    EXPECT_FALSE(g.getSensorData(Sdlx::Sensor::Type::ACCEL, out, -1));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'num_values' is invalid");
    SDL_ClearError();
    EXPECT_FALSE(g.getSensorData(Sdlx::Sensor::Type::ACCEL, nullptr, 3));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'data' is invalid");
    SDL_ClearError();
    EXPECT_FALSE(g.sendEffect("ab", -1));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'size' is invalid");
    SDL_ClearError();
    EXPECT_FALSE(g.sendEffect(nullptr, 2));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'data' is invalid");
    EXPECT_EQ(calls.effect, 0);
}

TEST_F(GamepadTest, StringAndLabelStatics) {
    EXPECT_EQ(Sdlx::Gamepad::getStringForAxis(Sdlx::Gamepad::Axis::LEFT_X), "leftx");
    EXPECT_EQ(Sdlx::Gamepad::getAxisFromString("leftx"), Sdlx::Gamepad::Axis::LEFT_X);
    EXPECT_EQ(Sdlx::Gamepad::getStringForButton(Sdlx::Gamepad::Button::SOUTH), "a");
    EXPECT_EQ(Sdlx::Gamepad::getButtonFromString("a"), Sdlx::Gamepad::Button::SOUTH);
    EXPECT_EQ(Sdlx::Gamepad::getTypeFromString(Sdlx::Gamepad::getStringForType(Sdlx::Gamepad::Type::XBOX_360).c_str()),
              Sdlx::Gamepad::Type::XBOX_360);
    EXPECT_EQ(Sdlx::Gamepad::getStringForType(static_cast<Sdlx::Gamepad::Type>(-5)), "");
    EXPECT_EQ(Sdlx::Gamepad::getStringForAxis(Sdlx::Gamepad::Axis::INVALID), "");
    EXPECT_EQ(Sdlx::Gamepad::getStringForButton(Sdlx::Gamepad::Button::INVALID), "");
    EXPECT_EQ(Sdlx::Gamepad::getTypeFromString(nullptr), Sdlx::Gamepad::Type::UNKNOWN);
    EXPECT_EQ(Sdlx::Gamepad::getAxisFromString(nullptr), Sdlx::Gamepad::Axis::INVALID);
    EXPECT_EQ(Sdlx::Gamepad::getButtonFromString(nullptr), Sdlx::Gamepad::Button::INVALID);
    EXPECT_EQ(Sdlx::Gamepad::getButtonLabelForType(Sdlx::Gamepad::Type::XBOX_360, Sdlx::Gamepad::Button::SOUTH),
              Sdlx::Gamepad::ButtonLabel::A);

    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Gamepad g = Sdlx::Gamepad::open(id);
    ASSERT_TRUE(g);
#ifndef __APPLE__
    EXPECT_EQ(g.getAppleSFSymbolsNameForButton(Sdlx::Gamepad::Button::SOUTH), "");
    EXPECT_EQ(g.getAppleSFSymbolsNameForAxis(Sdlx::Gamepad::Axis::LEFT_X), "");
#endif
    g.reset();
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}

TEST_F(GamepadTest, Mappings) {
    char const *guidA = "03000000efbe0000adde000000000000";
    char const *guidB = "03000000efbe0000adde000001000000";
    char const *guidC = "03000000efbe0000adde000002000000";
    std::string platform = SDL_GetPlatform();

    std::size_t before = Sdlx::Gamepad::getMappings().size();
    std::string lineA = std::string(guidA) + ",Sdlx added mapping,a:b0,b:b1,";
    EXPECT_EQ(Sdlx::Gamepad::addMapping(lineA.c_str()), 1) << SDL_GetError();
    EXPECT_EQ(Sdlx::Gamepad::addMapping(lineA.c_str()), 0) << SDL_GetError();
    EXPECT_EQ(Sdlx::Gamepad::getMappings().size(), before + 1);
    EXPECT_TRUE(contains(Sdlx::Gamepad::getMappingForGUID(SDL_StringToGUID(guidA)), "Sdlx added mapping"));

    SDL_ClearError();
    EXPECT_EQ(Sdlx::Gamepad::addMapping(nullptr), -1);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'mappingString' is invalid");

    std::string textB = std::string(guidB) + ",Sdlx io mapping,a:b0,b:b1,platform:" + platform + ",\n";
    std::istringstream streamB(textB);
    EXPECT_EQ(Sdlx::Gamepad::addMappingsFromIO(streamB), 1) << SDL_GetError();
    EXPECT_FALSE(streamB.bad());
    EXPECT_TRUE(contains(Sdlx::Gamepad::getMappingForGUID(SDL_StringToGUID(guidB)), "Sdlx io mapping"));

    std::string textC = std::string(guidC) + ",Sdlx ref mapping,a:b0,b:b1,platform:" + platform + ",\n";
    std::istringstream streamC(textC);
    streamC.seekg(0);
    EXPECT_EQ(Sdlx::Gamepad::addMappingsFromIO(streamC), 1) << SDL_GetError();
    EXPECT_TRUE(contains(Sdlx::Gamepad::getMappingForGUID(SDL_StringToGUID(guidC)), "Sdlx ref mapping"));

    // A stream with no mappings adds none.
    std::istringstream emptyStream;
    EXPECT_EQ(Sdlx::Gamepad::addMappingsFromIO(emptyStream), 0) << SDL_GetError();

    // With the stream function under its own name, a null path needs no cast to pick the file function
    SDL_ClearError();
    EXPECT_EQ(Sdlx::Gamepad::addMappingsFromFile(nullptr), -1);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'file' is invalid");
    SDL_ClearError();
    EXPECT_EQ(Sdlx::Gamepad::addMappingsFromFile(""), -1);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'file' is invalid");

    EXPECT_TRUE(Sdlx::Gamepad::reloadMappings()) << SDL_GetError();
}

TEST_F(GamepadTest, SetMappingChangesMappingAndRefusesUnknownID) {
    SDL_JoystickID id = attachVirtualGamepad();
    ASSERT_NE(id, 0u) << SDL_GetError();
    Sdlx::Gamepad g = Sdlx::Gamepad::open(id);
    ASSERT_TRUE(g);

    EXPECT_TRUE(Sdlx::Gamepad::setMapping(id, "*,Sdlx set mapping,a:b0,b:b1,")) << SDL_GetError();
    EXPECT_TRUE(contains(g.getMapping(), "Sdlx set mapping"));

    SDL_ClearError();
    EXPECT_FALSE(Sdlx::Gamepad::setMapping(0x7fffffff, "*,Sdlx set mapping,a:b0,b:b1,"));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'instance_id' is invalid");

    g.reset();
    EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
}
