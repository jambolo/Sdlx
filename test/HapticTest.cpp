// Tests Haptic; runs headless and never opens a real haptic device.

#include <Sdlx/Haptic.h>
#include <Sdlx/Joystick.h>

#include <SDL3/SDL.h>

#include <gtest/gtest.h>

#include <chrono>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

static_assert(
    std::is_invocable_r_v<bool, decltype(&Sdlx::Haptic::playRumble), Sdlx::Haptic &, float, std::chrono::milliseconds>,
    "A rumble's length is a std::chrono duration");
static_assert(!std::is_invocable_v<decltype(&Sdlx::Haptic::playRumble), Sdlx::Haptic &, float, int>,
              "A bare number is not a rumble length");
static_assert(!std::is_copy_constructible_v<Sdlx::Haptic>);
static_assert(!std::is_copy_assignable_v<Sdlx::Haptic>);
static_assert(std::is_nothrow_move_constructible_v<Sdlx::Haptic>);
static_assert(std::is_nothrow_move_assignable_v<Sdlx::Haptic>);
static_assert(!std::is_convertible_v<Sdlx::Haptic, bool>);

namespace {

constexpr char const *invalidHaptic = "Parameter 'haptic' is invalid";
constexpr char const *notFound = "Haptic device 0 not found";
constexpr char const *mouseNotHaptic = "Haptic: Mouse isn't a haptic device.";
constexpr char const *joystickNotHaptic = "Haptic: Joystick isn't a haptic device.";

// Initializes the haptic subsystem for each test and quits SDL afterwards.
class HapticFixture : public ::testing::Test {
  protected:
    void SetUp() override {
        if (!SDL_InitSubSystem(SDL_INIT_HAPTIC))
            GTEST_SKIP() << SDL_GetError();
    }
    void TearDown() override { SDL_Quit(); }
};

bool initJoystick() { return SDL_InitSubSystem(SDL_INIT_JOYSTICK); }

// Attaches a virtual joystick, which is never haptic.
SDL_JoystickID attachVirtual() {
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_UNKNOWN;
    desc.naxes = 2;
    desc.nbuttons = 2;
    desc.name = "Sdlx haptic test joystick";
    return SDL_AttachVirtualJoystick(&desc);
}

class HapticTest : public HapticFixture {};

class HapticLifetime : public HapticFixture {};

// These assert SDL facts Haptic relies on; re-run them when the SDL pin moves.
class HapticLifetimeSdlBehavior : public HapticFixture {};

} // namespace

TEST_F(HapticTest, EmptyObject) {
    Sdlx::Haptic h;
    EXPECT_EQ(h.get(), nullptr);
    EXPECT_FALSE(h.owns());
    EXPECT_FALSE(static_cast<bool>(h));

    Sdlx::Haptic moved(std::move(h));
    EXPECT_EQ(moved.get(), nullptr);
    Sdlx::Haptic assigned;
    assigned = std::move(moved);
    EXPECT_EQ(assigned.get(), nullptr);
    Sdlx::Haptic other;
    assigned.swap(other);
    EXPECT_EQ(assigned.get(), nullptr);
    EXPECT_EQ(other.get(), nullptr);
    EXPECT_EQ(other.release(), nullptr);
    other.reset();
    EXPECT_EQ(other.get(), nullptr);
    EXPECT_FALSE(other.owns());
}

TEST_F(HapticTest, EmptyMembersFail) {
    Sdlx::Haptic h;
    SDL_HapticEffect effect;
    SDL_zero(effect);
    effect.type = SDL_HAPTIC_CONSTANT;

    auto expectError = [] {
        EXPECT_STREQ(SDL_GetError(), invalidHaptic);
        SDL_ClearError();
    };
    SDL_ClearError();
    EXPECT_EQ(h.getID(), 0u);
    expectError();
    EXPECT_EQ(h.getName(), "");
    expectError();
    EXPECT_EQ(h.getFeatures(), Sdlx::Haptic::Features{});
    expectError();
    EXPECT_EQ(h.getMaxEffects(), -1);
    expectError();
    EXPECT_EQ(h.getMaxEffectsPlaying(), -1);
    expectError();
    EXPECT_EQ(h.getNumAxes(), -1);
    expectError();
    EXPECT_FALSE(h.isEffectSupported(effect));
    expectError();
    EXPECT_FALSE(h.setGain(50));
    expectError();
    EXPECT_FALSE(h.setAutocenter(50));
    expectError();
    EXPECT_FALSE(h.pause());
    expectError();
    EXPECT_FALSE(h.resume());
    expectError();
    EXPECT_FALSE(h.stopEffects());
    expectError();
    EXPECT_FALSE(h.isRumbleSupported());
    expectError();
    EXPECT_FALSE(h.initRumble());
    expectError();
    EXPECT_FALSE(h.playRumble(0.5f, std::chrono::milliseconds(100)));
    expectError();
    EXPECT_FALSE(h.stopRumble());
    expectError();
}

TEST_F(HapticTest, GetAllMatchesSdl) {
    int count = 0;
    SDL_HapticID *ids = SDL_GetHaptics(&count);
    std::vector<SDL_HapticID> expected;
    if (ids != nullptr)
        expected.assign(ids, ids + count);
    SDL_free(ids);
    EXPECT_EQ(Sdlx::Haptic::getAll(), expected);
}

TEST_F(HapticTest, NameForIDMatchesSdl) {
    for (SDL_HapticID id : Sdlx::Haptic::getAll()) {
        char const *name = SDL_GetHapticNameForID(id);
        EXPECT_EQ(Sdlx::Haptic::getNameForID(id), std::string(name != nullptr ? name : ""));
    }
}

TEST_F(HapticTest, InvalidID) {
    SDL_ClearError();
    EXPECT_EQ(Sdlx::Haptic::getNameForID(0), "");
    EXPECT_STREQ(SDL_GetError(), notFound);
    SDL_ClearError();
    Sdlx::Haptic opened = Sdlx::Haptic::open(0);
    EXPECT_EQ(opened.get(), nullptr);
    EXPECT_STREQ(SDL_GetError(), notFound);
    Sdlx::Haptic fromId = Sdlx::Haptic::fromID(0);
    EXPECT_EQ(fromId.get(), nullptr);
    Sdlx::Haptic borrowed = Sdlx::Haptic::borrow(nullptr);
    EXPECT_EQ(borrowed.get(), nullptr);
}

TEST_F(HapticTest, MouseHapticMatchesSdl) { EXPECT_EQ(Sdlx::Haptic::isMouseHaptic(), SDL_IsMouseHaptic()); }

TEST_F(HapticTest, OpenFromMouseFails) {
    if (SDL_IsMouseHaptic())
        GTEST_SKIP() << "mouse is haptic";
    SDL_ClearError();
    Sdlx::Haptic h = Sdlx::Haptic::openFromMouse();
    EXPECT_EQ(h.get(), nullptr);
    EXPECT_STREQ(SDL_GetError(), mouseNotHaptic);
}

TEST_F(HapticTest, JoystickNotHaptic) {
    if (!initJoystick())
        GTEST_SKIP() << SDL_GetError();
    SDL_JoystickID id = attachVirtual();
    ASSERT_NE(id, 0u);
    Sdlx::Joystick j = Sdlx::Joystick::open(id);
    ASSERT_TRUE(static_cast<bool>(j));
    EXPECT_FALSE(Sdlx::Haptic::isJoystickHaptic(j));
    EXPECT_FALSE(Sdlx::Haptic::isJoystickHaptic(Sdlx::Joystick()));
}

TEST_F(HapticTest, OpenFromVirtualJoystickFails) {
    if (!initJoystick())
        GTEST_SKIP() << SDL_GetError();
    SDL_JoystickID id = attachVirtual();
    ASSERT_NE(id, 0u);
    Sdlx::Joystick j = Sdlx::Joystick::open(id);
    ASSERT_TRUE(static_cast<bool>(j));
    SDL_ClearError();
    Sdlx::Haptic h = Sdlx::Haptic::openFromJoystick(j);
    EXPECT_EQ(h.get(), nullptr);
    EXPECT_STREQ(SDL_GetError(), joystickNotHaptic);
    EXPECT_TRUE(static_cast<bool>(j));
}

TEST_F(HapticTest, OpenFromEmptyJoystickFails) {
    SDL_ClearError();
    Sdlx::Haptic h = Sdlx::Haptic::openFromJoystick(Sdlx::Joystick());
    EXPECT_EQ(h.get(), nullptr);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'joystick' is invalid");
}

TEST_F(HapticLifetime, OpenAfterQuitDropsHold) {
    SDL_Quit();
    Sdlx::Haptic h = Sdlx::Haptic::open(0);
    EXPECT_EQ(h.get(), nullptr);
    EXPECT_EQ(SDL_WasInit(SDL_INIT_HAPTIC), 0u);
}

TEST_F(HapticLifetime, OpenFromJoystickFailureReleasesAll) {
    SDL_Quit();
    if (!SDL_InitSubSystem(SDL_INIT_JOYSTICK))
        GTEST_SKIP() << SDL_GetError();
    SDL_JoystickID id = attachVirtual();
    ASSERT_NE(id, 0u);
    Sdlx::Joystick j = Sdlx::Joystick::open(id);
    ASSERT_TRUE(static_cast<bool>(j));
    Sdlx::Haptic h = Sdlx::Haptic::openFromJoystick(j);
    EXPECT_EQ(h.get(), nullptr);
    EXPECT_EQ(SDL_WasInit(SDL_INIT_HAPTIC), 0u);
    j.reset();
    EXPECT_EQ(SDL_GetJoystickFromID(id), nullptr);
}

TEST_F(HapticLifetime, BorrowReadsEmptyAfterQuit) {
    int local = 0;
    SDL_Haptic *fake = reinterpret_cast<SDL_Haptic *>(&local);
    Sdlx::Haptic b = Sdlx::Haptic::borrow(fake);
    EXPECT_EQ(b.get(), fake);
    EXPECT_FALSE(b.owns());
    EXPECT_TRUE(static_cast<bool>(b));
    SDL_Quit();
    EXPECT_EQ(b.get(), nullptr);
    EXPECT_FALSE(static_cast<bool>(b));
}

TEST_F(HapticLifetimeSdlBehavior, InitHapticAloneInitsNothingElse) {
    SDL_Quit();
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_HAPTIC));
    EXPECT_EQ(SDL_WasInit(SDL_INIT_JOYSTICK | SDL_INIT_EVENTS), 0u);
}

TEST_F(HapticLifetimeSdlBehavior, OpenUnknownIDFails) {
    SDL_ClearError();
    EXPECT_EQ(SDL_OpenHaptic(0), nullptr);
    EXPECT_STREQ(SDL_GetError(), notFound);
    EXPECT_EQ(SDL_GetHapticFromID(0), nullptr);
}

TEST_F(HapticLifetimeSdlBehavior, NoDevicesWithoutSubsystem) {
    SDL_Quit();
    int count = -1;
    SDL_HapticID *ids = SDL_GetHaptics(&count);
    EXPECT_EQ(count, 0);
    SDL_free(ids);
}

TEST_F(HapticLifetimeSdlBehavior, VirtualJoystickNotHaptic) {
    if (!initJoystick())
        GTEST_SKIP() << SDL_GetError();
    SDL_JoystickID id = attachVirtual();
    ASSERT_NE(id, 0u);
    SDL_Joystick *js = SDL_OpenJoystick(id);
    ASSERT_NE(js, nullptr);
    EXPECT_FALSE(SDL_IsJoystickHaptic(js));
    SDL_ClearError();
    EXPECT_EQ(SDL_OpenHapticFromJoystick(js), nullptr);
    EXPECT_STREQ(SDL_GetError(), joystickNotHaptic);
    SDL_CloseJoystick(js);
}

TEST_F(HapticLifetimeSdlBehavior, MouseNotHapticFails) {
    if (SDL_IsMouseHaptic())
        GTEST_SKIP() << "mouse is haptic";
    SDL_ClearError();
    EXPECT_EQ(SDL_OpenHapticFromMouse(), nullptr);
    EXPECT_STREQ(SDL_GetError(), mouseNotHaptic);
}
