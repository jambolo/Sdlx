// A gamepad opened for reading standard axes and buttons, with rumble, LED, sensor and mapping support.

#pragma once

#include "Enums.h"
#include "Joystick.h"
#include "Properties.h"
#include "Sensor.h"

#include <SDL3/SDL.h>

#include <chrono>
#include <cstdint>
#include <iosfwd>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

namespace Sdlx {

namespace detail {
struct SubsystemHoldState;
} // namespace detail

//! An open gamepad, for reading its standard sticks, triggers and buttons.
//!
//! A gamepad is a joystick with a known layout, like a console controller: its controls have standard names
//! (Gamepad::Axis, Gamepad::Button) whatever the device. A mapping tells how the controls of the joystick make up
//! the gamepad; mappings for many devices are built in, and more can be added (addMapping). Get the instance IDs of the
//! attached gamepads with getAll, open one with open, and read its controls with getAxis and getButton. A gamepad can
//! also rumble, set its LED and report its touchpads, sensors and battery state. getJoystick gives its joystick.
//!
//! Copies of an owning Gamepad (from open, share or the adopting constructor) each hold their own reference to the same
//! gamepad, which is closed with its last reference. An owning Gamepad keeps the gamepad subsystem initialized while it
//! exists. A borrowed Gamepad (from borrow, fromID or fromPlayerIndex) refers to a gamepad that something else keeps
//! open, and never closes it; a copy of a borrowed Gamepad is borrowed too.
//!
//! A default-constructed or moved-from Gamepad is empty: get returns nullptr and its functions fail. After SDL_Quit,
//! every Gamepad is empty. A borrowed Gamepad does not become empty when its gamepad is closed: its functions then
//! fail, unless a new gamepad has been opened at the same address, so use a borrowed Gamepad only while its gamepad is
//! open.
//!
//! Functions report failure with false, 0, -1, an empty string or another value named in their description; call
//! SDL_GetError for the reason.
//!
//! get returns the SDL_Gamepad, for SDL functions that Gamepad doesn't provide.
//!
//! @warning    A gamepad closed with SDL_CloseGamepad on the pointer that get returns, or by quitting the gamepad
//!             subsystem with an SDL_QuitSubSystem that has no matching SDL_InitSubSystem, is not noticed: the
//!             Gamepads that refer to it go on using it.
//! @warning    The pointer that get or release returns does not become nullptr when the gamepad is closed. Do not use
//!             it after that.
//! @see SDL_Gamepad
class Gamepad {
  public:
    //! An axis of a gamepad.
    //!
    //! @see SDL_GamepadAxis
    enum class Axis : std::underlying_type_t<SDL_GamepadAxis> {
        //! No axis.
        INVALID = SDL_GAMEPAD_AXIS_INVALID,
        //! The horizontal axis of the left stick.
        LEFT_X = SDL_GAMEPAD_AXIS_LEFTX,
        //! The vertical axis of the left stick.
        LEFT_Y = SDL_GAMEPAD_AXIS_LEFTY,
        //! The horizontal axis of the right stick.
        RIGHT_X = SDL_GAMEPAD_AXIS_RIGHTX,
        //! The vertical axis of the right stick.
        RIGHT_Y = SDL_GAMEPAD_AXIS_RIGHTY,
        //! The left trigger.
        LEFT_TRIGGER = SDL_GAMEPAD_AXIS_LEFT_TRIGGER,
        //! The right trigger.
        RIGHT_TRIGGER = SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,
        //! The number of axes.
        COUNT = SDL_GAMEPAD_AXIS_COUNT,
    };

    //! A button on a gamepad.
    //!
    //! @see SDL_GamepadButton
    enum class Button : std::underlying_type_t<SDL_GamepadButton> {
        //! No button.
        INVALID = SDL_GAMEPAD_BUTTON_INVALID,
        //! Bottom face button (e.g. Xbox A button).
        SOUTH = SDL_GAMEPAD_BUTTON_SOUTH,
        //! Right face button (e.g. Xbox B button).
        EAST = SDL_GAMEPAD_BUTTON_EAST,
        //! Left face button (e.g. Xbox X button).
        WEST = SDL_GAMEPAD_BUTTON_WEST,
        //! Top face button (e.g. Xbox Y button).
        NORTH = SDL_GAMEPAD_BUTTON_NORTH,
        //! The back button.
        BACK = SDL_GAMEPAD_BUTTON_BACK,
        //! The guide button.
        GUIDE = SDL_GAMEPAD_BUTTON_GUIDE,
        //! The start button.
        START = SDL_GAMEPAD_BUTTON_START,
        //! The left stick button.
        LEFT_STICK = SDL_GAMEPAD_BUTTON_LEFT_STICK,
        //! The right stick button.
        RIGHT_STICK = SDL_GAMEPAD_BUTTON_RIGHT_STICK,
        //! The left shoulder button.
        LEFT_SHOULDER = SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,
        //! The right shoulder button.
        RIGHT_SHOULDER = SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
        //! The dpad up button.
        DPAD_UP = SDL_GAMEPAD_BUTTON_DPAD_UP,
        //! The dpad down button.
        DPAD_DOWN = SDL_GAMEPAD_BUTTON_DPAD_DOWN,
        //! The dpad left button.
        DPAD_LEFT = SDL_GAMEPAD_BUTTON_DPAD_LEFT,
        //! The dpad right button.
        DPAD_RIGHT = SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
        //! Additional button (e.g. Xbox Series X share button, PS5 microphone button, Nintendo Switch Pro capture
        //! button, Steam Controller QAM button, Amazon Luna microphone button, Google Stadia capture button).
        MISC_1 = SDL_GAMEPAD_BUTTON_MISC1,
        //! Upper or primary paddle, under your right hand (e.g. Xbox Elite paddle P1, DualSense Edge RB button, Right
        //! Joy-Con SR button, Steam Controller R4 button).
        RIGHT_PADDLE_1 = SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1,
        //! Upper or primary paddle, under your left hand (e.g. Xbox Elite paddle P3, DualSense Edge LB button, Left
        //! Joy-Con SL button, Steam Controller L4 button).
        LEFT_PADDLE_1 = SDL_GAMEPAD_BUTTON_LEFT_PADDLE1,
        //! Lower or secondary paddle, under your right hand (e.g. Xbox Elite paddle P2, DualSense Edge right Fn button,
        //! Right Joy-Con SL button, Steam Controller R5 button).
        RIGHT_PADDLE_2 = SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2,
        //! Lower or secondary paddle, under your left hand (e.g. Xbox Elite paddle P4, DualSense Edge left Fn button,
        //! Left Joy-Con SR button, Steam Controller L5 button).
        LEFT_PADDLE_2 = SDL_GAMEPAD_BUTTON_LEFT_PADDLE2,
        //! PS4/PS5 touchpad button.
        TOUCHPAD = SDL_GAMEPAD_BUTTON_TOUCHPAD,
        //! Additional button.
        MISC_2 = SDL_GAMEPAD_BUTTON_MISC2,
        //! Additional button (e.g. Nintendo GameCube left trigger click).
        MISC_3 = SDL_GAMEPAD_BUTTON_MISC3,
        //! Additional button (e.g. Nintendo GameCube right trigger click).
        MISC_4 = SDL_GAMEPAD_BUTTON_MISC4,
        //! Additional button.
        MISC_5 = SDL_GAMEPAD_BUTTON_MISC5,
        //! Additional button.
        MISC_6 = SDL_GAMEPAD_BUTTON_MISC6,
        //! The number of buttons.
        COUNT = SDL_GAMEPAD_BUTTON_COUNT,
    };

    //! The label on a gamepad face button.
    //!
    //! @see SDL_GamepadButtonLabel
    enum class ButtonLabel : std::underlying_type_t<SDL_GamepadButtonLabel> {
        //! The label is not known.
        UNKNOWN = SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN,
        //! The button labeled A.
        A = SDL_GAMEPAD_BUTTON_LABEL_A,
        //! The button labeled B.
        B = SDL_GAMEPAD_BUTTON_LABEL_B,
        //! The button labeled X.
        X = SDL_GAMEPAD_BUTTON_LABEL_X,
        //! The button labeled Y.
        Y = SDL_GAMEPAD_BUTTON_LABEL_Y,
        //! The button labeled Cross.
        CROSS = SDL_GAMEPAD_BUTTON_LABEL_CROSS,
        //! The button labeled Circle.
        CIRCLE = SDL_GAMEPAD_BUTTON_LABEL_CIRCLE,
        //! The button labeled Square.
        SQUARE = SDL_GAMEPAD_BUTTON_LABEL_SQUARE,
        //! The button labeled Triangle.
        TRIANGLE = SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE,
    };

    //! A type of gamepad.
    //!
    //! @see SDL_GamepadType
    enum class Type : std::underlying_type_t<SDL_GamepadType> {
        //! The type is not known.
        UNKNOWN = SDL_GAMEPAD_TYPE_UNKNOWN,
        //! A gamepad with the standard layout.
        STANDARD = SDL_GAMEPAD_TYPE_STANDARD,
        //! An Xbox 360 controller.
        XBOX_360 = SDL_GAMEPAD_TYPE_XBOX360,
        //! An Xbox One controller.
        XBOX_ONE = SDL_GAMEPAD_TYPE_XBOXONE,
        //! A PlayStation 3 controller.
        PS3 = SDL_GAMEPAD_TYPE_PS3,
        //! A PlayStation 4 controller.
        PS4 = SDL_GAMEPAD_TYPE_PS4,
        //! A PlayStation 5 controller.
        PS5 = SDL_GAMEPAD_TYPE_PS5,
        //! A Nintendo Switch Pro controller.
        NINTENDO_SWITCH_PRO = SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO,
        //! A left Nintendo Switch Joy-Con.
        NINTENDO_SWITCH_JOYCON_LEFT = SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT,
        //! A right Nintendo Switch Joy-Con.
        NINTENDO_SWITCH_JOYCON_RIGHT = SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT,
        //! A pair of Nintendo Switch Joy-Cons.
        NINTENDO_SWITCH_JOYCON_PAIR = SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR,
        //! A GameCube controller.
        GAMECUBE = SDL_GAMEPAD_TYPE_GAMECUBE,
        //! A Steam controller.
        STEAM = SDL_GAMEPAD_TYPE_STEAM,
        //! The number of gamepad types.
        COUNT = SDL_GAMEPAD_TYPE_COUNT,
    };

    Gamepad() noexcept = default;

    //! Takes ownership of an open gamepad.
    explicit Gamepad(SDL_Gamepad *gamepad) noexcept;

    //! Copies a Gamepad.
    //!
    //! @see SDL_OpenGamepad
    Gamepad(Gamepad const &other) noexcept;

    //! Assigns a copy of a Gamepad.
    //!
    //! @see SDL_OpenGamepad, SDL_CloseGamepad
    Gamepad &operator=(Gamepad const &other) noexcept;

    //! Moves a Gamepad.
    Gamepad(Gamepad &&other) noexcept;

    //! Move-assigns a Gamepad.
    //!
    //! @see SDL_CloseGamepad
    Gamepad &operator=(Gamepad &&other) noexcept;

    //! Destroys the Gamepad.
    //!
    //! @see SDL_CloseGamepad
    ~Gamepad();

    //! Opens a gamepad.
    //!
    //! @see SDL_OpenGamepad
    [[nodiscard]] static Gamepad open(SDL_JoystickID id) noexcept;

    //! Makes an owning Gamepad for a gamepad that something else has open.
    //!
    //! @see SDL_OpenGamepad
    [[nodiscard]] static Gamepad share(SDL_Gamepad *gamepad) noexcept;

    //! Makes a Gamepad that refers to a gamepad without owning it.
    [[nodiscard]] static Gamepad borrow(SDL_Gamepad *gamepad) noexcept;

    //! Finds an open gamepad by its instance ID.
    //!
    //! @see SDL_GetGamepadFromID
    [[nodiscard]] static Gamepad fromID(SDL_JoystickID id) noexcept;

    //! Finds an open gamepad by its player index.
    //!
    //! @see SDL_GetGamepadFromPlayerIndex
    [[nodiscard]] static Gamepad fromPlayerIndex(int playerIndex) noexcept;

    //! Returns the gamepad.
    SDL_Gamepad *get() const noexcept;

    //! Tests whether the Gamepad owns a reference to its gamepad.
    //!
    //! An owning Gamepad closes its reference when it is destroyed. A borrowed Gamepad never closes the gamepad.
    //!
    //! @return true if the Gamepad owns a reference to a gamepad, false if it is empty or borrowed.
    bool owns() const noexcept { return owns_ && get() != nullptr; }

    //! Gives up the gamepad without closing it, and returns it.
    SDL_Gamepad *release() noexcept;

    //! Replaces the gamepad with another, or with none.
    //!
    //! @see SDL_CloseGamepad
    void reset(SDL_Gamepad *gamepad = nullptr) noexcept;

    //! Exchanges the contents of two Gamepads.
    void swap(Gamepad &other) noexcept;

    //! Exchanges the contents of two Gamepads.
    //!
    //! Each Gamepad takes over the gamepad of the other, owned or borrowed as it was. No gamepad is closed.
    //!
    //! @param a,b The Gamepads to exchange
    friend void swap(Gamepad &a, Gamepad &b) noexcept { a.swap(b); }

    //! Tests whether the Gamepad refers to a gamepad.
    //!
    //! A Gamepad is empty if it was default-constructed, moved from, reset or released, or after SDL_Quit.
    //!
    //! @return true if get returns a gamepad.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Returns the joystick of the gamepad.
    //!
    //! @see SDL_GetGamepadJoystick
    Joystick getJoystick() const noexcept;

    //! Returns the properties of the gamepad.
    //!
    //! @see SDL_GetGamepadProperties
    Properties getProperties() const noexcept;

    //! Returns the instance ID of the gamepad.
    //!
    //! @see SDL_GetGamepadID
    SDL_JoystickID getID() const noexcept;

    //! Returns the name of the gamepad.
    //!
    //! @see SDL_GetGamepadName
    std::string getName() const noexcept;

    //! Returns the path of the gamepad.
    //!
    //! @see SDL_GetGamepadPath
    std::string getPath() const noexcept;

    //! Returns the serial number of the gamepad.
    //!
    //! @see SDL_GetGamepadSerial
    std::string getSerial() const noexcept;

    //! Returns the type of the gamepad.
    //!
    //! @see SDL_GetGamepadType
    Type getType() const noexcept;

    //! Returns the type of the gamepad, ignoring any type its mapping sets.
    //!
    //! @see SDL_GetRealGamepadType
    Type getRealType() const noexcept;

    //! Returns the player index of the gamepad.
    //!
    //! @see SDL_GetGamepadPlayerIndex
    int getPlayerIndex() const noexcept;

    //! Sets the player index of the gamepad.
    //!
    //! @see SDL_SetGamepadPlayerIndex
    bool setPlayerIndex(int playerIndex) noexcept;

    //! Returns the USB vendor ID of the gamepad.
    //!
    //! @see SDL_GetGamepadVendor
    std::uint16_t getVendor() const noexcept;

    //! Returns the USB product ID of the gamepad.
    //!
    //! @see SDL_GetGamepadProduct
    std::uint16_t getProduct() const noexcept;

    //! Returns the product version of the gamepad.
    //!
    //! @see SDL_GetGamepadProductVersion
    std::uint16_t getProductVersion() const noexcept;

    //! Returns the firmware version of the gamepad.
    //!
    //! @see SDL_GetGamepadFirmwareVersion
    std::uint16_t getFirmwareVersion() const noexcept;

    //! Returns the Steam Input handle of the gamepad.
    //!
    //! @see SDL_GetGamepadSteamHandle
    std::uint64_t getSteamHandle() const noexcept;

    //! Returns how the gamepad is connected.
    //!
    //! @see SDL_GetGamepadConnectionState
    Joystick::ConnectionState getConnectionState() const noexcept;

    //! Returns the battery state of the gamepad.
    //!
    //! @see SDL_GetGamepadPowerInfo
    PowerState getPowerInfo(int *percent = nullptr) const noexcept;

    //! Tests whether the gamepad is still connected.
    //!
    //! @see SDL_GamepadConnected
    bool isConnected() const noexcept;

    //! Returns the mapping of the gamepad.
    //!
    //! @see SDL_GetGamepadMapping
    std::string getMapping() const noexcept;

    //! Returns the bindings of the gamepad's controls to its joystick's controls.
    //!
    //! @see SDL_GetGamepadBindings
    std::vector<SDL_GamepadBinding> getBindings() const noexcept;

    //! Tests whether the gamepad has an axis.
    //!
    //! @see SDL_GamepadHasAxis
    bool hasAxis(Axis axis) const noexcept;

    //! Returns the position of an axis.
    //!
    //! @see SDL_GetGamepadAxis
    std::int16_t getAxis(Axis axis) const noexcept;

    //! Tests whether the gamepad has a button.
    //!
    //! @see SDL_GamepadHasButton
    bool hasButton(Button button) const noexcept;

    //! Tests whether a button is pressed.
    //!
    //! @see SDL_GetGamepadButton
    bool getButton(Button button) const noexcept;

    //! Returns the label on a button of the gamepad.
    //!
    //! @see SDL_GetGamepadButtonLabel
    ButtonLabel getButtonLabel(Button button) const noexcept;

    //! Returns the Apple SF Symbols name of a button.
    //!
    //! @see SDL_GetGamepadAppleSFSymbolsNameForButton
    std::string getAppleSFSymbolsNameForButton(Button button) const noexcept;

    //! Returns the Apple SF Symbols name of an axis.
    //!
    //! @see SDL_GetGamepadAppleSFSymbolsNameForAxis
    std::string getAppleSFSymbolsNameForAxis(Axis axis) const noexcept;

    //! Returns the number of touchpads.
    //!
    //! @see SDL_GetNumGamepadTouchpads
    int getNumTouchpads() const noexcept;

    //! Returns the number of fingers a touchpad can sense at once.
    //!
    //! @see SDL_GetNumGamepadTouchpadFingers
    int getNumTouchpadFingers(int touchpad) const noexcept;

    //! Gets the state of a finger on a touchpad.
    //!
    //! @see SDL_GetGamepadTouchpadFinger
    bool getTouchpadFinger(int touchpad, int finger, bool *down, float *x, float *y, float *pressure) const noexcept;

    //! Tests whether the gamepad has a sensor.
    //!
    //! @see SDL_GamepadHasSensor
    bool hasSensor(Sensor::Type type) const noexcept;

    //! Turns the data reports of a sensor on or off.
    //!
    //! @see SDL_SetGamepadSensorEnabled
    bool setSensorEnabled(Sensor::Type type, bool enabled) noexcept;

    //! Tests whether the data reports of a sensor are on.
    //!
    //! @see SDL_GamepadSensorEnabled
    bool isSensorEnabled(Sensor::Type type) const noexcept;

    //! Returns the data rate of a sensor.
    //!
    //! @see SDL_GetGamepadSensorDataRate
    float getSensorDataRate(Sensor::Type type) const noexcept;

    //! Gets the current data of a sensor.
    //!
    //! @see SDL_GetGamepadSensorData
    bool getSensorData(Sensor::Type type, float *data, int numValues) const noexcept;

    //! Starts a rumble effect.
    //!
    //! @see SDL_RumbleGamepad
    bool rumble(std::uint16_t lowFrequency, std::uint16_t highFrequency, std::chrono::milliseconds duration) noexcept;

    //! Starts a rumble effect in the triggers.
    //!
    //! @see SDL_RumbleGamepadTriggers
    bool rumbleTriggers(std::uint16_t left, std::uint16_t right, std::chrono::milliseconds duration) noexcept;

    //! Sets the color of the LED.
    //!
    //! @see SDL_SetGamepadLED
    bool setLED(std::uint8_t red, std::uint8_t green, std::uint8_t blue) noexcept;

    //! Sends a device-specific effect packet.
    //!
    //! @see SDL_SendGamepadEffect
    bool sendEffect(void const *data, int size) noexcept;

    //! Tests whether any gamepad is attached.
    //!
    //! @see SDL_HasGamepad
    static bool hasAny() noexcept;

    //! Returns the instance IDs of the attached gamepads.
    //!
    //! @see SDL_GetGamepads
    static std::vector<SDL_JoystickID> getAll() noexcept;

    //! Tests whether a joystick can be opened as a gamepad.
    //!
    //! @see SDL_IsGamepad
    static bool isGamepad(SDL_JoystickID id) noexcept;

    //! Returns the name of a gamepad, by instance ID.
    //!
    //! @see SDL_GetGamepadNameForID
    static std::string getNameForID(SDL_JoystickID id) noexcept;

    //! Returns the path of a gamepad, by instance ID.
    //!
    //! @see SDL_GetGamepadPathForID
    static std::string getPathForID(SDL_JoystickID id) noexcept;

    //! Returns the player index of a gamepad, by instance ID.
    //!
    //! @see SDL_GetGamepadPlayerIndexForID
    static int getPlayerIndexForID(SDL_JoystickID id) noexcept;

    //! Returns the GUID of a gamepad, by instance ID.
    //!
    //! @see SDL_GetGamepadGUIDForID
    static SDL_GUID getGUIDForID(SDL_JoystickID id) noexcept;

    //! Returns the USB vendor ID of a gamepad, by instance ID.
    //!
    //! @see SDL_GetGamepadVendorForID
    static std::uint16_t getVendorForID(SDL_JoystickID id) noexcept;

    //! Returns the USB product ID of a gamepad, by instance ID.
    //!
    //! @see SDL_GetGamepadProductForID
    static std::uint16_t getProductForID(SDL_JoystickID id) noexcept;

    //! Returns the product version of a gamepad, by instance ID.
    //!
    //! @see SDL_GetGamepadProductVersionForID
    static std::uint16_t getProductVersionForID(SDL_JoystickID id) noexcept;

    //! Returns the type of a gamepad, by instance ID.
    //!
    //! @see SDL_GetGamepadTypeForID
    static Type getTypeForID(SDL_JoystickID id) noexcept;

    //! Returns the type of a gamepad, by instance ID, ignoring any type its mapping sets.
    //!
    //! @see SDL_GetRealGamepadTypeForID
    static Type getRealTypeForID(SDL_JoystickID id) noexcept;

    //! Returns the mapping of a gamepad, by instance ID.
    //!
    //! @see SDL_GetGamepadMappingForID
    static std::string getMappingForID(SDL_JoystickID id) noexcept;

    //! Turns gamepad events on or off.
    //!
    //! @see SDL_SetGamepadEventsEnabled
    static void setEventsEnabled(bool enabled) noexcept;

    //! Tests whether gamepad events are on.
    //!
    //! @see SDL_GamepadEventsEnabled
    static bool eventsEnabled() noexcept;

    //! Updates the state of the open gamepads.
    //!
    //! @see SDL_UpdateGamepads
    static void update() noexcept;

    //! Returns the gamepad type that a name stands for.
    //!
    //! @see SDL_GetGamepadTypeFromString
    static Type getTypeFromString(char const *str) noexcept;

    //! Returns the name of a gamepad type.
    //!
    //! @see SDL_GetGamepadStringForType
    static std::string getStringForType(Type type) noexcept;

    //! Returns the gamepad axis that a name stands for.
    //!
    //! @see SDL_GetGamepadAxisFromString
    static Axis getAxisFromString(char const *str) noexcept;

    //! Returns the name of a gamepad axis.
    //!
    //! @see SDL_GetGamepadStringForAxis
    static std::string getStringForAxis(Axis axis) noexcept;

    //! Returns the gamepad button that a name stands for.
    //!
    //! @see SDL_GetGamepadButtonFromString
    static Button getButtonFromString(char const *str) noexcept;

    //! Returns the name of a gamepad button.
    //!
    //! @see SDL_GetGamepadStringForButton
    static std::string getStringForButton(Button button) noexcept;

    //! Returns the label on a button of a type of gamepad.
    //!
    //! @see SDL_GetGamepadButtonLabelForType
    static ButtonLabel getButtonLabelForType(Type type, Button button) noexcept;

    //! Adds a mapping, or replaces the one for the same device.
    //!
    //! @see SDL_AddGamepadMapping
    static int addMapping(char const *mapping) noexcept;

    //! Adds the mappings in a file.
    //!
    //! @see SDL_AddGamepadMappingsFromFile
    static int addMappingsFromFile(char const *file) noexcept;

    //! Adds the mappings in a stream.
    //!
    //! @see SDL_AddGamepadMappingsFromIO
    static int addMappingsFromIO(std::istream &src) noexcept;

    //! Puts the mappings back as they were at startup.
    //!
    //! @see SDL_ReloadGamepadMappings
    static bool reloadMappings() noexcept;

    //! Returns all the mappings.
    //!
    //! @see SDL_GetGamepadMappings
    static std::vector<std::string> getMappings() noexcept;

    //! Returns the mapping for a GUID.
    //!
    //! @see SDL_GetGamepadMappingForGUID
    static std::string getMappingForGUID(SDL_GUID guid) noexcept;

    //! Sets the mapping of a joystick.
    //!
    //! @see SDL_SetGamepadMapping
    static bool setMapping(SDL_JoystickID id, char const *mapping) noexcept;

  private:
    SDL_Gamepad *gamepad_ = nullptr;                   // The gamepad, or nullptr.
    std::uint64_t session_ = 0;                        // The session the gamepad was taken in; 0 if empty.
    bool owns_ = false;                                // Whether this object closes one reference.
    std::shared_ptr<detail::SubsystemHoldState> hold_; // Keeps the gamepad subsystem up for an owner.
};

} // namespace Sdlx
