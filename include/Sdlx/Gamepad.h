// A gamepad opened for reading standard axes and buttons, with rumble, LED, sensor and mapping support.

#pragma once

#include "IOStream.h"
#include "Joystick.h"
#include "Properties.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace Sdlx
{

namespace detail
{
struct SubsystemHoldState;
} // namespace detail

//! A copyable owner of one open reference to a gamepad, or a borrowed handle to a gamepad someone else keeps open.
//!
//! Each copy of an owner holds its own open reference (the references are counted), and an owner holds the gamepad
//! subsystem for as long as it owns a reference. Every gamepad is force-closed when the subsystem quits, so a Gamepad
//! reads as empty after SDL_Quit (or after the subsystem quits); a Gamepad from an earlier session makes no close call.
//! Failures return 0, false, an empty string or another failure value, with the reason in SDL_GetError.
//!
//! @warning A raw pointer from get() or release() is not tracked.
//! @warning Destruction that bypasses Sdlx (a raw SDL_CloseGamepad on get(), a raw SDL_QuitSubSystem) is not detected.
//! @see SDL_Gamepad
class Gamepad
{
  public:
    //! Makes an empty Gamepad.
    Gamepad() noexcept = default;

    //! Adopts one open reference to a gamepad (from SDL_OpenGamepad): this object closes it.
    explicit Gamepad(SDL_Gamepad *gamepad) noexcept;

    //! Copies a Gamepad.
    //!
    //! @see SDL_OpenGamepad
    Gamepad(Gamepad const &other) noexcept;

    //! Closes the owned reference, then copies another Gamepad like the copy constructor.
    Gamepad &operator=(Gamepad const &other) noexcept;

    //! Takes the gamepad of another Gamepad, which is left empty.
    Gamepad(Gamepad &&other) noexcept;

    //! Closes the owned reference, then takes the gamepad of another Gamepad, which is left empty.
    Gamepad &operator=(Gamepad &&other) noexcept;

    //! Closes the gamepad reference if this object owns it and SDL has not quit since.
    ~Gamepad();

    //! Opens a gamepad.
    //!
    //! @see SDL_OpenGamepad
    [[nodiscard]] static Gamepad open(SDL_JoystickID id) noexcept;

    //! Adds an open reference to a gamepad someone else holds, and owns it.
    //!
    //! @see SDL_OpenGamepad
    [[nodiscard]] static Gamepad share(SDL_Gamepad *gamepad) noexcept;

    //! Returns a handle that borrows a gamepad without owning it.
    [[nodiscard]] static Gamepad borrow(SDL_Gamepad *gamepad) noexcept;

    //! Gets a borrowed handle to an open gamepad by instance ID.
    //!
    //! @see SDL_GetGamepadFromID
    [[nodiscard]] static Gamepad fromID(SDL_JoystickID id) noexcept;

    //! Gets a borrowed handle to an open gamepad by player index.
    //!
    //! @see SDL_GetGamepadFromPlayerIndex
    [[nodiscard]] static Gamepad fromPlayerIndex(int playerIndex) noexcept;

    //! Gets the gamepad.
    SDL_Gamepad *get() const noexcept;

    //! Tells whether this object owns an open reference.
    //!
    //! @return true for an owner of a live gamepad.
    bool owns() const noexcept { return owns_ && get() != nullptr; }

    //! Gives up the gamepad without closing it, and drops the subsystem hold.
    SDL_Gamepad *release() noexcept;

    //! Closes the owned reference and adopts another, like the constructor.
    void reset(SDL_Gamepad *gamepad = nullptr) noexcept;

    //! Exchanges the gamepads and ownership with another Gamepad.
    void swap(Gamepad &other) noexcept;

    //! Exchanges two Gamepads.
    //!
    //! @param	a	The first Gamepad.
    //! @param	b	The second Gamepad.
    friend void swap(Gamepad &a, Gamepad &b) noexcept { a.swap(b); }

    //! Tells whether there is a gamepad.
    //!
    //! @return true if get() is not nullptr.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Gets the joystick of the gamepad.
    //!
    //! @see SDL_GetGamepadJoystick
    Joystick getJoystick() const noexcept;

    //! Gets the property set of the gamepad (its joystick's).
    //!
    //! @see SDL_GetGamepadProperties
    Properties getProperties() const noexcept;

    //! Gets the instance ID.
    //!
    //! @see SDL_GetGamepadID
    SDL_JoystickID getID() const noexcept;

    //! Gets the name.
    //!
    //! @see SDL_GetGamepadName
    std::string getName() const noexcept;

    //! Gets the path.
    //!
    //! @see SDL_GetGamepadPath
    std::string getPath() const noexcept;

    //! Gets the serial number.
    //!
    //! @see SDL_GetGamepadSerial
    std::string getSerial() const noexcept;

    //! Gets the type, possibly mapped to a standard type.
    //!
    //! @see SDL_GetGamepadType
    SDL_GamepadType getType() const noexcept;

    //! Gets the real type, ignoring mapping tweaks.
    //!
    //! @see SDL_GetRealGamepadType
    SDL_GamepadType getRealType() const noexcept;

    //! Gets the player index.
    //!
    //! @see SDL_GetGamepadPlayerIndex
    int getPlayerIndex() const noexcept;

    //! Sets the player index.
    //!
    //! @see SDL_SetGamepadPlayerIndex
    bool setPlayerIndex(int playerIndex) noexcept;

    //! Gets the USB vendor ID.
    //!
    //! @see SDL_GetGamepadVendor
    Uint16 getVendor() const noexcept;

    //! Gets the USB product ID.
    //!
    //! @see SDL_GetGamepadProduct
    Uint16 getProduct() const noexcept;

    //! Gets the product version.
    //!
    //! @see SDL_GetGamepadProductVersion
    Uint16 getProductVersion() const noexcept;

    //! Gets the firmware version.
    //!
    //! @see SDL_GetGamepadFirmwareVersion
    Uint16 getFirmwareVersion() const noexcept;

    //! Gets the Steam Input handle.
    //!
    //! @see SDL_GetGamepadSteamHandle
    Uint64 getSteamHandle() const noexcept;

    //! Gets the connection state.
    //!
    //! @see SDL_GetGamepadConnectionState
    SDL_JoystickConnectionState getConnectionState() const noexcept;

    //! Gets the battery state.
    //!
    //! @see SDL_GetGamepadPowerInfo
    SDL_PowerState getPowerInfo(int *percent = nullptr) const noexcept;

    //! Tells whether the gamepad is still connected.
    //!
    //! @see SDL_GamepadConnected
    bool isConnected() const noexcept;

    //! Gets the mapping string of the gamepad.
    //!
    //! @see SDL_GetGamepadMapping
    std::string getMapping() const noexcept;

    //! Gets the bindings of the gamepad.
    //!
    //! @see SDL_GetGamepadBindings
    std::vector<SDL_GamepadBinding> getBindings() const noexcept;

    //! Tells whether the gamepad has an axis.
    //!
    //! @see SDL_GamepadHasAxis
    bool hasAxis(SDL_GamepadAxis axis) const noexcept;

    //! Gets the position of an axis.
    //!
    //! @see SDL_GetGamepadAxis
    Sint16 getAxis(SDL_GamepadAxis axis) const noexcept;

    //! Tells whether the gamepad has a button.
    //!
    //! @see SDL_GamepadHasButton
    bool hasButton(SDL_GamepadButton button) const noexcept;

    //! Gets the state of a button.
    //!
    //! @see SDL_GetGamepadButton
    bool getButton(SDL_GamepadButton button) const noexcept;

    //! Gets the label of a button on this gamepad.
    //!
    //! @see SDL_GetGamepadButtonLabel
    SDL_GamepadButtonLabel getButtonLabel(SDL_GamepadButton button) const noexcept;

    //! Gets the Apple SF Symbols name of a button.
    //!
    //! @see SDL_GetGamepadAppleSFSymbolsNameForButton
    std::string getAppleSFSymbolsNameForButton(SDL_GamepadButton button) const noexcept;

    //! Gets the Apple SF Symbols name of an axis.
    //!
    //! @see SDL_GetGamepadAppleSFSymbolsNameForAxis
    std::string getAppleSFSymbolsNameForAxis(SDL_GamepadAxis axis) const noexcept;

    //! Gets the number of touchpads.
    //!
    //! @see SDL_GetNumGamepadTouchpads
    int getNumTouchpads() const noexcept;

    //! Gets the number of supported simultaneous fingers on a touchpad.
    //!
    //! @see SDL_GetNumGamepadTouchpadFingers
    int getNumTouchpadFingers(int touchpad) const noexcept;

    //! Gets the state of a finger on a touchpad.
    //!
    //! @see SDL_GetGamepadTouchpadFinger
    bool getTouchpadFinger(int touchpad, int finger, bool *down, float *x, float *y, float *pressure) const noexcept;

    //! Tells whether the gamepad has a sensor.
    //!
    //! @see SDL_GamepadHasSensor
    bool hasSensor(SDL_SensorType type) const noexcept;

    //! Enables or disables a sensor.
    //!
    //! @see SDL_SetGamepadSensorEnabled
    bool setSensorEnabled(SDL_SensorType type, bool enabled) noexcept;

    //! Tells whether a sensor is enabled.
    //!
    //! @see SDL_GamepadSensorEnabled
    bool isSensorEnabled(SDL_SensorType type) const noexcept;

    //! Gets the data rate of a sensor.
    //!
    //! @see SDL_GetGamepadSensorDataRate
    float getSensorDataRate(SDL_SensorType type) const noexcept;

    //! Gets the current data of a sensor.
    //!
    //! @see SDL_GetGamepadSensorData
    bool getSensorData(SDL_SensorType type, float *data, int numValues) const noexcept;

    //! Rumbles the gamepad.
    //!
    //! @see SDL_RumbleGamepad
    bool rumble(Uint16 lowFrequency, Uint16 highFrequency, Uint32 durationMs) noexcept;

    //! Rumbles the triggers.
    //!
    //! @see SDL_RumbleGamepadTriggers
    bool rumbleTriggers(Uint16 left, Uint16 right, Uint32 durationMs) noexcept;

    //! Sets the LED color.
    //!
    //! @see SDL_SetGamepadLED
    bool setLED(Uint8 red, Uint8 green, Uint8 blue) noexcept;

    //! Sends a device-specific effect packet.
    //!
    //! @see SDL_SendGamepadEffect
    bool sendEffect(void const *data, int size) noexcept;

    //! Tells whether any gamepad is attached.
    //!
    //! @see SDL_HasGamepad
    static bool hasAny() noexcept;

    //! Gets the IDs of the attached gamepads.
    //!
    //! @see SDL_GetGamepads
    static std::vector<SDL_JoystickID> getAll() noexcept;

    //! Tells whether a joystick is supported by the gamepad interface.
    //!
    //! @see SDL_IsGamepad
    static bool isGamepad(SDL_JoystickID id) noexcept;

    //! Gets the name of a gamepad by ID.
    //!
    //! @see SDL_GetGamepadNameForID
    static std::string getNameForID(SDL_JoystickID id) noexcept;

    //! Gets the path of a gamepad by ID.
    //!
    //! @see SDL_GetGamepadPathForID
    static std::string getPathForID(SDL_JoystickID id) noexcept;

    //! Gets the player index of a gamepad by ID.
    //!
    //! @see SDL_GetGamepadPlayerIndexForID
    static int getPlayerIndexForID(SDL_JoystickID id) noexcept;

    //! Gets the GUID of a gamepad by ID.
    //!
    //! @see SDL_GetGamepadGUIDForID
    static SDL_GUID getGUIDForID(SDL_JoystickID id) noexcept;

    //! Gets the USB vendor ID of a gamepad by ID.
    //!
    //! @see SDL_GetGamepadVendorForID
    static Uint16 getVendorForID(SDL_JoystickID id) noexcept;

    //! Gets the USB product ID of a gamepad by ID.
    //!
    //! @see SDL_GetGamepadProductForID
    static Uint16 getProductForID(SDL_JoystickID id) noexcept;

    //! Gets the product version of a gamepad by ID.
    //!
    //! @see SDL_GetGamepadProductVersionForID
    static Uint16 getProductVersionForID(SDL_JoystickID id) noexcept;

    //! Gets the type of a gamepad by ID.
    //!
    //! @see SDL_GetGamepadTypeForID
    static SDL_GamepadType getTypeForID(SDL_JoystickID id) noexcept;

    //! Gets the real type of a gamepad by ID.
    //!
    //! @see SDL_GetRealGamepadTypeForID
    static SDL_GamepadType getRealTypeForID(SDL_JoystickID id) noexcept;

    //! Gets the mapping string of a gamepad by ID.
    //!
    //! @see SDL_GetGamepadMappingForID
    static std::string getMappingForID(SDL_JoystickID id) noexcept;

    //! Enables or disables gamepad events.
    //!
    //! @see SDL_SetGamepadEventsEnabled
    static void setEventsEnabled(bool enabled) noexcept;

    //! Tells whether gamepad events are enabled.
    //!
    //! @see SDL_GamepadEventsEnabled
    static bool eventsEnabled() noexcept;

    //! Updates the gamepad state when events are disabled.
    //!
    //! @see SDL_UpdateGamepads
    static void update() noexcept;

    //! Parses a gamepad type name.
    //!
    //! @see SDL_GetGamepadTypeFromString
    static SDL_GamepadType getTypeFromString(char const *str) noexcept;

    //! Gets the name of a gamepad type.
    //!
    //! @see SDL_GetGamepadStringForType
    static std::string getStringForType(SDL_GamepadType type) noexcept;

    //! Parses a gamepad axis name.
    //!
    //! @see SDL_GetGamepadAxisFromString
    static SDL_GamepadAxis getAxisFromString(char const *str) noexcept;

    //! Gets the name of a gamepad axis.
    //!
    //! @see SDL_GetGamepadStringForAxis
    static std::string getStringForAxis(SDL_GamepadAxis axis) noexcept;

    //! Parses a gamepad button name.
    //!
    //! @see SDL_GetGamepadButtonFromString
    static SDL_GamepadButton getButtonFromString(char const *str) noexcept;

    //! Gets the name of a gamepad button.
    //!
    //! @see SDL_GetGamepadStringForButton
    static std::string getStringForButton(SDL_GamepadButton button) noexcept;

    //! Gets the label of a button on a gamepad type.
    //!
    //! @see SDL_GetGamepadButtonLabelForType
    static SDL_GamepadButtonLabel getButtonLabelForType(SDL_GamepadType type, SDL_GamepadButton button) noexcept;

    //! Adds a mapping string.
    //!
    //! @see SDL_AddGamepadMapping
    static int addMapping(char const *mapping) noexcept;

    //! Adds mappings from a file.
    //!
    //! @see SDL_AddGamepadMappingsFromFile
    static int addMappingsFromFile(char const *file) noexcept;

    //! Adds mappings from a stream, which is left open.
    //!
    //! @see SDL_AddGamepadMappingsFromIO
    static int addMappingsFromFile(IOStream &src) noexcept;

    //! Adds mappings from a stream and closes it, on success or failure.
    //!
    //! @see SDL_AddGamepadMappingsFromIO
    static int addMappingsFromFile(IOStream &&src) noexcept;

    //! Reloads the mappings from the built-in tables, the hint and the environment.
    //!
    //! @see SDL_ReloadGamepadMappings
    static bool reloadMappings() noexcept;

    //! Gets all mapping strings.
    //!
    //! @see SDL_GetGamepadMappings
    static std::vector<std::string> getMappings() noexcept;

    //! Gets the mapping string for a GUID.
    //!
    //! @see SDL_GetGamepadMappingForGUID
    static std::string getMappingForGUID(SDL_GUID guid) noexcept;

    //! Sets the mapping of a joystick.
    //!
    //! @see SDL_SetGamepadMapping
    static bool setMapping(SDL_JoystickID id, char const *mapping) noexcept;

  private:
    SDL_Gamepad *gamepad_ = nullptr; // The gamepad, or nullptr.
    std::uint64_t session_ = 0;      // The session the gamepad was taken in; 0 if empty.
    bool owns_ = false;              // Whether this object closes one reference.
    std::shared_ptr<detail::SubsystemHoldState> hold_; // Keeps the gamepad subsystem up for an owner.
};

} // namespace Sdlx
