// A joystick opened for reading axes, balls, hats and buttons, with rumble, LED and device queries.

#pragma once

#include "Enums.h"
#include "Properties.h"

#include <SDL3/SDL.h>

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

namespace Sdlx {

namespace detail {
class ObjectState;
class SubsystemHold;
struct SubsystemHoldState;
} // namespace detail

//! An open joystick, for reading its axes, trackballs, hats and buttons.
//!
//! A joystick is an input device with numbered controls: axes, trackballs, hats and buttons. Get the instance IDs of
//! the attached joysticks with getAll, open one with open, and read its controls with getAxis, getButton and the like.
//! A joystick can also rumble, set its LED and report its battery state. The ForID functions describe a joystick
//! without opening it. Gamepad gives a joystick a standard layout of named controls, and Haptic::openFromJoystick opens
//! its force feedback.
//!
//! A Joystick is move-only. An owning Joystick (from open or the adopting constructor) holds one reference to the
//! joystick and closes it when it is destroyed. Opening a joystick that is already open gives another reference to the
//! same joystick, which is closed with its last reference. An owning Joystick keeps the joystick subsystem initialized
//! while it exists. A borrowed Joystick (from borrow, fromID, fromPlayerIndex, Gamepad::getJoystick or
//! VirtualJoystick::getJoystick) refers to a joystick that something else keeps open, and never closes it.
//!
//! When the joystick is closed, for example with its last reference or at SDL_Quit, every Joystick that refers to it
//! becomes empty: get returns nullptr and its functions fail. A default-constructed or moved-from Joystick is empty
//! too. A joystick that is unplugged stays open until it is closed; isConnected then returns false.
//!
//! Functions report failure with false, 0, -1, an empty string or another value named in their description; call
//! SDL_GetError for the reason.
//!
//! get returns the SDL_Joystick, for SDL functions that Joystick doesn't provide.
//!
//! @warning    The pointer that get or release returns does not become nullptr when the joystick is closed. Do not use
//!             it after that.
//! @see SDL_Joystick
class Joystick {
  public:
    //! The position of a joystick hat.
    //!
    //! @see SDL_HAT_CENTERED
    enum class Hat : std::uint8_t {
        //! The hat is centered.
        CENTERED = SDL_HAT_CENTERED,
        //! The hat is pushed up.
        UP = SDL_HAT_UP,
        //! The hat is pushed right.
        RIGHT = SDL_HAT_RIGHT,
        //! The hat is pushed down.
        DOWN = SDL_HAT_DOWN,
        //! The hat is pushed left.
        LEFT = SDL_HAT_LEFT,
        //! The hat is pushed right and up.
        RIGHT_UP = SDL_HAT_RIGHTUP,
        //! The hat is pushed right and down.
        RIGHT_DOWN = SDL_HAT_RIGHTDOWN,
        //! The hat is pushed left and up.
        LEFT_UP = SDL_HAT_LEFTUP,
        //! The hat is pushed left and down.
        LEFT_DOWN = SDL_HAT_LEFTDOWN,
    };

    //! How a joystick is connected.
    //!
    //! @see SDL_JoystickConnectionState
    enum class ConnectionState : std::underlying_type_t<SDL_JoystickConnectionState> {
        //! The state could not be read.
        INVALID = SDL_JOYSTICK_CONNECTION_INVALID,
        //! The connection is not known.
        UNKNOWN = SDL_JOYSTICK_CONNECTION_UNKNOWN,
        //! A wired connection.
        WIRED = SDL_JOYSTICK_CONNECTION_WIRED,
        //! A wireless connection.
        WIRELESS = SDL_JOYSTICK_CONNECTION_WIRELESS,
    };

    //! A type of joystick.
    //!
    //! @see SDL_JoystickType
    enum class Type : std::underlying_type_t<SDL_JoystickType> {
        //! The type is not known.
        UNKNOWN = SDL_JOYSTICK_TYPE_UNKNOWN,
        //! A gamepad.
        GAMEPAD = SDL_JOYSTICK_TYPE_GAMEPAD,
        //! A wheel.
        WHEEL = SDL_JOYSTICK_TYPE_WHEEL,
        //! An arcade stick.
        ARCADE_STICK = SDL_JOYSTICK_TYPE_ARCADE_STICK,
        //! A flight stick.
        FLIGHT_STICK = SDL_JOYSTICK_TYPE_FLIGHT_STICK,
        //! A dance pad.
        DANCE_PAD = SDL_JOYSTICK_TYPE_DANCE_PAD,
        //! A guitar.
        GUITAR = SDL_JOYSTICK_TYPE_GUITAR,
        //! A drum kit.
        DRUM_KIT = SDL_JOYSTICK_TYPE_DRUM_KIT,
        //! An arcade pad.
        ARCADE_PAD = SDL_JOYSTICK_TYPE_ARCADE_PAD,
        //! A throttle.
        THROTTLE = SDL_JOYSTICK_TYPE_THROTTLE,
        //! The number of joystick types.
        COUNT = SDL_JOYSTICK_TYPE_COUNT,
    };

    //! A scoped lock on the joysticks.
    //!
    //! The joystick functions can be called from any thread. A Lock lets a sequence of calls see one consistent state:
    //! while it exists, the list of joysticks doesn't change, joystick and gamepad events are not delivered, and
    //! joystick calls on other threads, including virtual joystick callbacks, wait.
    //!
    //! @code{.cpp}
    //! {
    //!     Joystick::Lock lock;
    //!     std::int16_t x = stick.getAxis(0);
    //!     std::int16_t y = stick.getAxis(1); // from the same state as x
    //! } // other threads can use the joysticks again
    //! @endcode
    //!
    //! Locks nest on one thread. A Lock works whether or not the joystick subsystem is initialized.
    //! A Lock can't be copied or moved.
    //!
    //! @warning    End a Lock on the thread that made it.
    //! @note       Keep the Lock in a named variable. A temporary Lock ends at the end of its statement.
    //! @see SDL_LockJoysticks, SDL_UnlockJoysticks
    class Lock {
      public:
        //! Locks the joysticks.
        //!
        //! @see SDL_LockJoysticks
        Lock() noexcept;

        Lock(Lock const &) = delete;

        //! Not allowed: a Lock is not copied.
        Lock &operator=(Lock const &) = delete;

        Lock(Lock &&) = delete;

        //! Not allowed: a Lock is not moved.
        Lock &operator=(Lock &&) = delete;

        //! Unlocks the joysticks.
        //!
        //! @see SDL_UnlockJoysticks
        ~Lock();
    };

    Joystick() noexcept = default;

    //! Takes ownership of an open joystick.
    explicit Joystick(SDL_Joystick *joystick) noexcept;

    //! Opens a joystick.
    //!
    //! @see SDL_OpenJoystick
    [[nodiscard]] static Joystick open(SDL_JoystickID id) noexcept;

    //! Makes a Joystick that refers to a joystick without owning it.
    [[nodiscard]] static Joystick borrow(SDL_Joystick *joystick) noexcept;

    //! Finds an open joystick by its instance ID.
    //!
    //! @see SDL_GetJoystickFromID
    [[nodiscard]] static Joystick fromID(SDL_JoystickID id) noexcept;

    //! Finds an open joystick by its player index.
    //!
    //! @see SDL_GetJoystickFromPlayerIndex
    [[nodiscard]] static Joystick fromPlayerIndex(int playerIndex) noexcept;

    //! Destroys the Joystick.
    //!
    //! @see SDL_CloseJoystick
    ~Joystick();

    Joystick(Joystick const &) = delete;

    //! Not allowed: a Joystick is move-only.
    Joystick &operator=(Joystick const &) = delete;

    //! Moves a Joystick.
    Joystick(Joystick &&other) noexcept;

    //! Move-assigns a Joystick.
    //!
    //! @see SDL_CloseJoystick
    Joystick &operator=(Joystick &&other) noexcept;

    //! Returns the joystick.
    SDL_Joystick *get() const noexcept;

    //! Tests whether the Joystick owns a reference to its joystick.
    //!
    //! An owning Joystick closes its reference when it is destroyed. A borrowed Joystick never closes the joystick.
    //!
    //! @return true if the Joystick owns a reference to an open joystick, false if it is empty or borrowed.
    bool owns() const noexcept { return owns_ && get() != nullptr; }

    //! Gives up the joystick without closing it, and returns it.
    SDL_Joystick *release() noexcept;

    //! Replaces the joystick with another, or with none.
    //!
    //! @see SDL_CloseJoystick
    void reset(SDL_Joystick *joystick = nullptr) noexcept;

    //! Exchanges the contents of two Joysticks.
    void swap(Joystick &other) noexcept;

    //! Exchanges the contents of two Joysticks.
    //!
    //! Each Joystick takes over the joystick of the other, owned or borrowed as it was. No joystick is closed.
    //!
    //! @param a,b The Joysticks to exchange
    friend void swap(Joystick &a, Joystick &b) noexcept { a.swap(b); }

    //! Tests whether the Joystick refers to a joystick.
    //!
    //! A Joystick is empty if it was default-constructed, moved from, reset or released, or if its joystick has been
    //! closed.
    //!
    //! @return true if get returns a joystick.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Tests whether any joystick is attached.
    //!
    //! @see SDL_HasJoystick
    static bool hasAny() noexcept;

    //! Returns the instance IDs of the attached joysticks.
    //!
    //! @see SDL_GetJoysticks
    static std::vector<SDL_JoystickID> getAll() noexcept;

    //! Returns the name of a joystick, by instance ID.
    //!
    //! @see SDL_GetJoystickNameForID
    static std::string getNameForID(SDL_JoystickID id) noexcept;

    //! Returns the path of a joystick, by instance ID.
    //!
    //! @see SDL_GetJoystickPathForID
    static std::string getPathForID(SDL_JoystickID id) noexcept;

    //! Returns the player index of a joystick, by instance ID.
    //!
    //! @see SDL_GetJoystickPlayerIndexForID
    static int getPlayerIndexForID(SDL_JoystickID id) noexcept;

    //! Returns the GUID of a joystick, by instance ID.
    //!
    //! @see SDL_GetJoystickGUIDForID
    static SDL_GUID getGUIDForID(SDL_JoystickID id) noexcept;

    //! Returns the USB vendor ID of a joystick, by instance ID.
    //!
    //! @see SDL_GetJoystickVendorForID
    static std::uint16_t getVendorForID(SDL_JoystickID id) noexcept;

    //! Returns the USB product ID of a joystick, by instance ID.
    //!
    //! @see SDL_GetJoystickProductForID
    static std::uint16_t getProductForID(SDL_JoystickID id) noexcept;

    //! Returns the product version of a joystick, by instance ID.
    //!
    //! @see SDL_GetJoystickProductVersionForID
    static std::uint16_t getProductVersionForID(SDL_JoystickID id) noexcept;

    //! Returns the type of a joystick, by instance ID.
    //!
    //! @see SDL_GetJoystickTypeForID
    static Type getTypeForID(SDL_JoystickID id) noexcept;

    //! Tests whether a joystick is virtual.
    //!
    //! @see SDL_IsJoystickVirtual
    static bool isVirtual(SDL_JoystickID id) noexcept;

    //! Decodes the vendor, product, version and CRC16 of a joystick from its GUID.
    //!
    //! @see SDL_GetJoystickGUIDInfo
    static void getGUIDInfo(SDL_GUID guid, std::uint16_t *vendor, std::uint16_t *product, std::uint16_t *version,
                            std::uint16_t *crc16) noexcept;

    //! Turns joystick events on or off.
    //!
    //! @see SDL_SetJoystickEventsEnabled
    static void setEventsEnabled(bool enabled) noexcept;

    //! Tests whether joystick events are on.
    //!
    //! @see SDL_JoystickEventsEnabled
    static bool eventsEnabled() noexcept;

    //! Updates the state of the open joysticks.
    //!
    //! @see SDL_UpdateJoysticks
    static void update() noexcept;

    //! Returns the properties of the joystick.
    //!
    //! @see SDL_GetJoystickProperties
    Properties getProperties() const noexcept;

    //! Returns the name of the joystick.
    //!
    //! @see SDL_GetJoystickName
    std::string getName() const noexcept;

    //! Returns the path of the joystick.
    //!
    //! @see SDL_GetJoystickPath
    std::string getPath() const noexcept;

    //! Returns the serial number of the joystick.
    //!
    //! @see SDL_GetJoystickSerial
    std::string getSerial() const noexcept;

    //! Returns the player index of the joystick.
    //!
    //! @see SDL_GetJoystickPlayerIndex
    int getPlayerIndex() const noexcept;

    //! Sets the player index of the joystick.
    //!
    //! @see SDL_SetJoystickPlayerIndex
    bool setPlayerIndex(int playerIndex) noexcept;

    //! Returns the GUID of the joystick.
    //!
    //! @see SDL_GetJoystickGUID
    SDL_GUID getGUID() const noexcept;

    //! Returns the USB vendor ID of the joystick.
    //!
    //! @see SDL_GetJoystickVendor
    std::uint16_t getVendor() const noexcept;

    //! Returns the USB product ID of the joystick.
    //!
    //! @see SDL_GetJoystickProduct
    std::uint16_t getProduct() const noexcept;

    //! Returns the product version of the joystick.
    //!
    //! @see SDL_GetJoystickProductVersion
    std::uint16_t getProductVersion() const noexcept;

    //! Returns the firmware version of the joystick.
    //!
    //! @see SDL_GetJoystickFirmwareVersion
    std::uint16_t getFirmwareVersion() const noexcept;

    //! Returns the type of the joystick.
    //!
    //! @see SDL_GetJoystickType
    Type getType() const noexcept;

    //! Tests whether the joystick is still connected.
    //!
    //! @see SDL_JoystickConnected
    bool isConnected() const noexcept;

    //! Returns the instance ID of the joystick.
    //!
    //! @see SDL_GetJoystickID
    SDL_JoystickID getID() const noexcept;

    //! Returns the number of axes.
    //!
    //! @see SDL_GetNumJoystickAxes
    int getNumAxes() const noexcept;

    //! Returns the number of trackballs.
    //!
    //! @see SDL_GetNumJoystickBalls
    int getNumBalls() const noexcept;

    //! Returns the number of hats.
    //!
    //! @see SDL_GetNumJoystickHats
    int getNumHats() const noexcept;

    //! Returns the number of buttons.
    //!
    //! @see SDL_GetNumJoystickButtons
    int getNumButtons() const noexcept;

    //! Returns the current position of an axis.
    //!
    //! @see SDL_GetJoystickAxis
    std::int16_t getAxis(int axis) const noexcept;

    //! Gets the position an axis had when the joystick was opened.
    //!
    //! @see SDL_GetJoystickAxisInitialState
    bool getAxisInitialState(int axis, std::int16_t *state) const noexcept;

    //! Gets the motion of a trackball since the last call.
    //!
    //! @see SDL_GetJoystickBall
    bool getBall(int ball, int *dx, int *dy) noexcept;

    //! Returns the position of a hat.
    //!
    //! @see SDL_GetJoystickHat
    Hat getHat(int hat) const noexcept;

    //! Tests whether a button is pressed.
    //!
    //! @see SDL_GetJoystickButton
    bool getButton(int button) const noexcept;

    //! Starts a rumble effect.
    //!
    //! @see SDL_RumbleJoystick
    bool rumble(std::uint16_t lowFrequency, std::uint16_t highFrequency, std::chrono::milliseconds duration) noexcept;

    //! Starts a rumble effect in the triggers.
    //!
    //! @see SDL_RumbleJoystickTriggers
    bool rumbleTriggers(std::uint16_t left, std::uint16_t right, std::chrono::milliseconds duration) noexcept;

    //! Sets the color of the LED.
    //!
    //! @see SDL_SetJoystickLED
    bool setLED(std::uint8_t red, std::uint8_t green, std::uint8_t blue) noexcept;

    //! Sends a device-specific effect packet.
    //!
    //! @see SDL_SendJoystickEffect
    bool sendEffect(void const *data, int size) noexcept;

    //! Returns how the joystick is connected.
    //!
    //! @see SDL_GetJoystickConnectionState
    ConnectionState getConnectionState() const noexcept;

    //! Returns the battery state of the joystick.
    //!
    //! @see SDL_GetJoystickPowerInfo
    PowerState getPowerInfo(int *percent = nullptr) const noexcept;

  private:
    // Closes the reference if owned and alive, then drops the observation and the hold.
    void destroy() noexcept;

    // Takes a joystick and observes it; becomes empty if the observation fails (an owner then closes the reference).
    void take(SDL_Joystick *joystick, bool owns, detail::SubsystemHold hold) noexcept;

    SDL_Joystick *joystick_ = nullptr;                 // The joystick, or nullptr.
    bool owns_ = false;                                // Whether this object closes the reference.
    std::shared_ptr<detail::ObjectState> state_;       // Observes the joystick.
    std::shared_ptr<detail::SubsystemHoldState> hold_; // Keeps the joystick subsystem up for an owner.
};

//! Lets Joystick::Hat values be combined with the bitwise operators.
template <> struct IsBitmask<Joystick::Hat> : std::true_type {};

} // namespace Sdlx
