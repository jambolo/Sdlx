// A gamepad opened for reading standard axes and buttons, with rumble, LED, sensor and mapping support.

#pragma once

#include "Joystick.h"
#include "Properties.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <iosfwd>
#include <memory>
#include <string>
#include <vector>

namespace Sdlx {

namespace detail {
struct SubsystemHoldState;
} // namespace detail

//! An open gamepad, for reading its standard sticks, triggers and buttons.
//!
//! A gamepad is a joystick with a known layout, like a console controller: its controls have standard names
//! (SDL_GamepadAxis, SDL_GamepadButton) whatever the device. A mapping tells how the controls of the joystick make up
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
    Gamepad() noexcept = default;

    //! Takes ownership of an open gamepad.
    explicit Gamepad(SDL_Gamepad *gamepad) noexcept;

    //! Copies a Gamepad.
    //!
    //! @see SDL_OpenGamepad
    Gamepad(Gamepad const &other) noexcept;

    //! Assigns a copy of a Gamepad.
    Gamepad &operator=(Gamepad const &other) noexcept;

    //! Moves a Gamepad.
    Gamepad(Gamepad &&other) noexcept;

    //! Move-assigns a Gamepad.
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
    SDL_GamepadType getType() const noexcept;

    //! Returns the type of the gamepad, ignoring any type its mapping sets.
    //!
    //! @see SDL_GetRealGamepadType
    SDL_GamepadType getRealType() const noexcept;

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
    SDL_JoystickConnectionState getConnectionState() const noexcept;

    //! Returns the battery state of the gamepad.
    //!
    //! @see SDL_GetGamepadPowerInfo
    SDL_PowerState getPowerInfo(int *percent = nullptr) const noexcept;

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
    bool hasAxis(SDL_GamepadAxis axis) const noexcept;

    //! Returns the position of an axis.
    //!
    //! @see SDL_GetGamepadAxis
    std::int16_t getAxis(SDL_GamepadAxis axis) const noexcept;

    //! Tests whether the gamepad has a button.
    //!
    //! @see SDL_GamepadHasButton
    bool hasButton(SDL_GamepadButton button) const noexcept;

    //! Tests whether a button is pressed.
    //!
    //! @see SDL_GetGamepadButton
    bool getButton(SDL_GamepadButton button) const noexcept;

    //! Returns the label on a button of the gamepad.
    //!
    //! @see SDL_GetGamepadButtonLabel
    SDL_GamepadButtonLabel getButtonLabel(SDL_GamepadButton button) const noexcept;

    //! Returns the Apple SF Symbols name of a button.
    //!
    //! @see SDL_GetGamepadAppleSFSymbolsNameForButton
    std::string getAppleSFSymbolsNameForButton(SDL_GamepadButton button) const noexcept;

    //! Returns the Apple SF Symbols name of an axis.
    //!
    //! @see SDL_GetGamepadAppleSFSymbolsNameForAxis
    std::string getAppleSFSymbolsNameForAxis(SDL_GamepadAxis axis) const noexcept;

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
    bool hasSensor(SDL_SensorType type) const noexcept;

    //! Turns the data reports of a sensor on or off.
    //!
    //! @see SDL_SetGamepadSensorEnabled
    bool setSensorEnabled(SDL_SensorType type, bool enabled) noexcept;

    //! Tests whether the data reports of a sensor are on.
    //!
    //! @see SDL_GamepadSensorEnabled
    bool isSensorEnabled(SDL_SensorType type) const noexcept;

    //! Returns the data rate of a sensor.
    //!
    //! @see SDL_GetGamepadSensorDataRate
    float getSensorDataRate(SDL_SensorType type) const noexcept;

    //! Gets the current data of a sensor.
    //!
    //! @see SDL_GetGamepadSensorData
    bool getSensorData(SDL_SensorType type, float *data, int numValues) const noexcept;

    //! Starts a rumble effect.
    //!
    //! @see SDL_RumbleGamepad
    bool rumble(std::uint16_t lowFrequency, std::uint16_t highFrequency, std::uint32_t durationMs) noexcept;

    //! Starts a rumble effect in the triggers.
    //!
    //! @see SDL_RumbleGamepadTriggers
    bool rumbleTriggers(std::uint16_t left, std::uint16_t right, std::uint32_t durationMs) noexcept;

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
    static SDL_GamepadType getTypeForID(SDL_JoystickID id) noexcept;

    //! Returns the type of a gamepad, by instance ID, ignoring any type its mapping sets.
    //!
    //! @see SDL_GetRealGamepadTypeForID
    static SDL_GamepadType getRealTypeForID(SDL_JoystickID id) noexcept;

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
    static SDL_GamepadType getTypeFromString(char const *str) noexcept;

    //! Returns the name of a gamepad type.
    //!
    //! @see SDL_GetGamepadStringForType
    static std::string getStringForType(SDL_GamepadType type) noexcept;

    //! Returns the gamepad axis that a name stands for.
    //!
    //! @see SDL_GetGamepadAxisFromString
    static SDL_GamepadAxis getAxisFromString(char const *str) noexcept;

    //! Returns the name of a gamepad axis.
    //!
    //! @see SDL_GetGamepadStringForAxis
    static std::string getStringForAxis(SDL_GamepadAxis axis) noexcept;

    //! Returns the gamepad button that a name stands for.
    //!
    //! @see SDL_GetGamepadButtonFromString
    static SDL_GamepadButton getButtonFromString(char const *str) noexcept;

    //! Returns the name of a gamepad button.
    //!
    //! @see SDL_GetGamepadStringForButton
    static std::string getStringForButton(SDL_GamepadButton button) noexcept;

    //! Returns the label on a button of a type of gamepad.
    //!
    //! @see SDL_GetGamepadButtonLabelForType
    static SDL_GamepadButtonLabel getButtonLabelForType(SDL_GamepadType type, SDL_GamepadButton button) noexcept;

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
    static int addMappingsFromFile(std::istream &src) noexcept;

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
