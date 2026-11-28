// A gamepad opened for reading standard axes and buttons, with rumble, LED, sensor and mapping support.

#pragma once

#include "IOStream.h"
#include "Joystick.h"
#include "Lifetime.h"
#include "Properties.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <string>
#include <vector>

namespace Sdlx
{

//! A copyable owner of one SDL open reference to a gamepad, or a borrowed handle to a gamepad someone else keeps open.
//! Each copy of an owner holds its own SDL open reference (SDL counts them), and an owner holds the gamepad subsystem
//! for as long as it owns a reference. SDL force-closes every gamepad when the subsystem quits, so a Gamepad reads as
//! empty after SDL_Quit (or after the subsystem quits); a Gamepad from an earlier session makes no close call.
//!
//! Sdlx makes the checks SDL makes only with CHECK_PARAM itself, with SDL messages. Failures return 0, false, an
//! empty string or the other SDL failure value, with the reason in SDL_GetError.
//!
//! @warning A raw pointer from get() or release() is not tracked.
//! @warning Destruction that bypasses Sdlx (a raw SDL_CloseGamepad on get(), a raw SDL_QuitSubSystem) is not detected.
class Gamepad
{
  public:
    //! Makes an empty Gamepad.
    Gamepad() noexcept = default;

    //! Adopts one open reference to a gamepad: this object closes it. It takes the gamepad subsystem hold; if that or
    //! the session lookup fails, the reference is closed and the Gamepad is empty.
    //!
    //! @param	gamepad	The gamepad, or nullptr for an empty Gamepad.
    explicit Gamepad(SDL_Gamepad *gamepad) noexcept;

    //! Copies a Gamepad. A copy of an owner opens its own reference to the same gamepad; if that fails the copy is
    //! empty. A copy of a borrowed handle is a borrowed handle.
    //!
    //! @param	other	The Gamepad to copy.
    Gamepad(Gamepad const &other) noexcept;

    //! Closes the owned reference, then copies another Gamepad like the copy constructor.
    //!
    //! @param	other	The Gamepad to copy.
    //! @return This object.
    Gamepad &operator=(Gamepad const &other) noexcept;

    //! Takes the gamepad of another Gamepad, which is left empty.
    //!
    //! @param	other	The Gamepad to take from.
    Gamepad(Gamepad &&other) noexcept;

    //! Closes the owned reference, then takes the gamepad of another Gamepad, which is left empty.
    //!
    //! @param	other	The Gamepad to take from.
    //! @return This object.
    Gamepad &operator=(Gamepad &&other) noexcept;

    //! Closes the gamepad reference if this object owns it and SDL has not quit since.
    ~Gamepad();

    //! Opens a gamepad. If the ID is already open SDL returns the same gamepad and counts another reference. If the
    //! subsystem cannot be initialized, the device is not a connected gamepad or SDL fails, the result is empty and
    //! the reason is in SDL_GetError.
    //!
    //! @param	id	The joystick instance ID.
    //! @return The gamepad, or an empty Gamepad on failure.
    [[nodiscard]] static Gamepad open(SDL_JoystickID id) noexcept;

    //! Adds an open reference to a gamepad someone else holds, and owns it.
    //!
    //! @param	gamepad	The gamepad, or nullptr for an empty Gamepad.
    //! @return An owner; empty on failure.
    [[nodiscard]] static Gamepad share(SDL_Gamepad *gamepad) noexcept;

    //! Wraps a gamepad without owning it. The handle never closes the gamepad and holds no subsystem. It is not told
    //! when the owners close the gamepad; SDL validates gamepad pointers, so a stale one is rejected unless a new
    //! gamepad reuses the address. It reads as empty after SDL_Quit.
    //!
    //! @param	gamepad	The gamepad, or nullptr for an empty handle.
    //! @return A borrowed handle; empty if SDL has no session.
    [[nodiscard]] static Gamepad borrow(SDL_Gamepad *gamepad) noexcept;

    //! Gets a borrowed handle to an open gamepad by instance ID.
    //!
    //! @param	id	The joystick instance ID.
    //! @return A borrowed handle; empty if the gamepad is not open.
    [[nodiscard]] static Gamepad fromID(SDL_JoystickID id) noexcept;

    //! Gets a borrowed handle to an open gamepad by player index.
    //!
    //! @param	playerIndex	The player index.
    //! @return A borrowed handle; empty if no open gamepad has that index.
    [[nodiscard]] static Gamepad fromPlayerIndex(int playerIndex) noexcept;

    //! Gets the gamepad.
    //!
    //! @return The gamepad, or nullptr if empty or if SDL has quit since it was taken.
    SDL_Gamepad *get() const noexcept
    {
        return gamepad_ != nullptr && detail::isCurrentSession(session_) ? gamepad_ : nullptr;
    }

    //! Tells whether this object owns an open reference.
    //!
    //! @return true for an owner of a live gamepad.
    bool owns() const noexcept { return owns_ && get() != nullptr; }

    //! Gives up the gamepad without closing it, and drops the subsystem hold.
    //!
    //! @warning If this was the last gamepad subsystem hold, the subsystem quits and force-closes the released
    //!          gamepad. The caller must SDL_CloseGamepad the returned pointer.
    //!
    //! @return The gamepad, or nullptr if empty.
    SDL_Gamepad *release() noexcept;

    //! Closes the owned reference and adopts another, like the constructor. The new hold is taken before the old one
    //! is dropped.
    //!
    //! @param	gamepad	The new gamepad, or nullptr to become empty.
    void reset(SDL_Gamepad *gamepad = nullptr) noexcept;

    //! Exchanges the gamepads and ownership with another Gamepad.
    //!
    //! @param	other	The Gamepad to exchange with.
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

    //! Gets the joystick of the gamepad. SDL owns it.
    //!
    //! @return A borrowed Joystick; empty if this Gamepad is empty.
    Joystick getJoystick() const noexcept;

    //! Gets the property set of the gamepad (its joystick's). SDL owns it.
    //!
    //! @return A borrowed Properties; empty if this Gamepad is empty.
    Properties getProperties() const noexcept;

    //! Gets the instance ID.
    //!
    //! @return The ID, or 0 on failure.
    SDL_JoystickID getID() const noexcept;

    //! Gets the name.
    //!
    //! @return The name; empty on failure.
    std::string getName() const noexcept;

    //! Gets the path.
    //!
    //! @return The path; empty on failure.
    std::string getPath() const noexcept;

    //! Gets the serial number.
    //!
    //! @return The serial; empty if none or on failure.
    std::string getSerial() const noexcept;

    //! Gets the type, possibly mapped to a standard type.
    //!
    //! @return The type; SDL_GAMEPAD_TYPE_UNKNOWN on failure.
    SDL_GamepadType getType() const noexcept;

    //! Gets the real type, ignoring mapping tweaks.
    //!
    //! @return The type; SDL_GAMEPAD_TYPE_UNKNOWN on failure.
    SDL_GamepadType getRealType() const noexcept;

    //! Gets the player index.
    //!
    //! @return The player index, or -1 if unset or on failure.
    int getPlayerIndex() const noexcept;

    //! Sets the player index.
    //!
    //! @param	playerIndex	The player index, or -1 to clear.
    //! @return true on success.
    bool setPlayerIndex(int playerIndex) noexcept;

    //! Gets the USB vendor ID.
    //!
    //! @return The vendor ID, or 0 if unavailable.
    Uint16 getVendor() const noexcept;

    //! Gets the USB product ID.
    //!
    //! @return The product ID, or 0 if unavailable.
    Uint16 getProduct() const noexcept;

    //! Gets the product version.
    //!
    //! @return The product version, or 0 if unavailable.
    Uint16 getProductVersion() const noexcept;

    //! Gets the firmware version.
    //!
    //! @return The firmware version, or 0 if unavailable.
    Uint16 getFirmwareVersion() const noexcept;

    //! Gets the Steam Input handle.
    //!
    //! @return The handle, or 0 if unavailable.
    Uint64 getSteamHandle() const noexcept;

    //! Gets the connection state.
    //!
    //! @return The state; SDL_JOYSTICK_CONNECTION_INVALID on failure.
    SDL_JoystickConnectionState getConnectionState() const noexcept;

    //! Gets the battery state.
    //!
    //! @param	percent	Receives the percentage (-1 if unknown or on failure), or nullptr.
    //! @return The power state; SDL_POWERSTATE_ERROR on failure.
    SDL_PowerState getPowerInfo(int *percent = nullptr) const noexcept;

    //! Tells whether the gamepad is still connected.
    //!
    //! @return true if connected.
    bool isConnected() const noexcept;

    //! Gets the mapping string of the gamepad.
    //!
    //! @return The mapping; empty if none or on failure.
    std::string getMapping() const noexcept;

    //! Gets the bindings of the gamepad.
    //!
    //! @return The bindings; empty on failure.
    std::vector<SDL_GamepadBinding> getBindings() const noexcept;

    //! Tells whether the gamepad has an axis.
    //!
    //! @param	axis	The axis.
    //! @return true if present.
    bool hasAxis(SDL_GamepadAxis axis) const noexcept;

    //! Gets the position of an axis.
    //!
    //! @param	axis	The axis.
    //! @return The position, or 0 on failure.
    Sint16 getAxis(SDL_GamepadAxis axis) const noexcept;

    //! Tells whether the gamepad has a button.
    //!
    //! @param	button	The button.
    //! @return true if present.
    bool hasButton(SDL_GamepadButton button) const noexcept;

    //! Gets the state of a button.
    //!
    //! @param	button	The button.
    //! @return true if pressed.
    bool getButton(SDL_GamepadButton button) const noexcept;

    //! Gets the label of a button on this gamepad.
    //!
    //! @param	button	The button.
    //! @return The label; SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN on failure.
    SDL_GamepadButtonLabel getButtonLabel(SDL_GamepadButton button) const noexcept;

    //! Gets the Apple SF Symbols name of a button.
    //!
    //! @param	button	The button.
    //! @return The name; empty if none or on failure.
    std::string getAppleSFSymbolsNameForButton(SDL_GamepadButton button) const noexcept;

    //! Gets the Apple SF Symbols name of an axis.
    //!
    //! @param	axis	The axis.
    //! @return The name; empty if none or on failure.
    std::string getAppleSFSymbolsNameForAxis(SDL_GamepadAxis axis) const noexcept;

    //! Gets the number of touchpads.
    //!
    //! @return The count, or 0 on failure.
    int getNumTouchpads() const noexcept;

    //! Gets the number of supported simultaneous fingers on a touchpad.
    //!
    //! @param	touchpad	The touchpad index.
    //! @return The count, or 0 on failure.
    int getNumTouchpadFingers(int touchpad) const noexcept;

    //! Gets the state of a finger on a touchpad.
    //!
    //! @param	touchpad	The touchpad index.
    //! @param	finger	The finger index.
    //! @param	down	Receives whether the finger is down, or nullptr.
    //! @param	x	Receives the x position, or nullptr.
    //! @param	y	Receives the y position, or nullptr.
    //! @param	pressure	Receives the pressure, or nullptr.
    //! @return true on success.
    bool getTouchpadFinger(int touchpad, int finger, bool *down, float *x, float *y, float *pressure) const noexcept;

    //! Tells whether the gamepad has a sensor.
    //!
    //! @param	type	The sensor type.
    //! @return true if present.
    bool hasSensor(SDL_SensorType type) const noexcept;

    //! Enables or disables a sensor.
    //!
    //! @param	type	The sensor type.
    //! @param	enabled	true to enable.
    //! @return true on success.
    bool setSensorEnabled(SDL_SensorType type, bool enabled) noexcept;

    //! Tells whether a sensor is enabled.
    //!
    //! @param	type	The sensor type.
    //! @return true if enabled.
    bool isSensorEnabled(SDL_SensorType type) const noexcept;

    //! Gets the data rate of a sensor.
    //!
    //! @param	type	The sensor type.
    //! @return The rate in Hz, or 0 on failure.
    float getSensorDataRate(SDL_SensorType type) const noexcept;

    //! Gets the current data of a sensor.
    //!
    //! @param	type	The sensor type.
    //! @param	data	Receives the values.
    //! @param	numValues	The number of values data can hold.
    //! @return true on success.
    bool getSensorData(SDL_SensorType type, float *data, int numValues) const noexcept;

    //! Rumbles the gamepad.
    //!
    //! @param	lowFrequency	The intensity of the low frequency motor.
    //! @param	highFrequency	The intensity of the high frequency motor.
    //! @param	durationMs	The duration in milliseconds.
    //! @return true on success.
    bool rumble(Uint16 lowFrequency, Uint16 highFrequency, Uint32 durationMs) noexcept;

    //! Rumbles the triggers.
    //!
    //! @param	left	The intensity of the left trigger motor.
    //! @param	right	The intensity of the right trigger motor.
    //! @param	durationMs	The duration in milliseconds.
    //! @return true on success.
    bool rumbleTriggers(Uint16 left, Uint16 right, Uint32 durationMs) noexcept;

    //! Sets the LED color.
    //!
    //! @param	red	The red value.
    //! @param	green	The green value.
    //! @param	blue	The blue value.
    //! @return true on success.
    bool setLED(Uint8 red, Uint8 green, Uint8 blue) noexcept;

    //! Sends a device-specific effect packet.
    //!
    //! @param	data	The data; may be nullptr only when size is 0.
    //! @param	size	The size in bytes.
    //! @return true on success.
    bool sendEffect(void const *data, int size) noexcept;

    //! Tells whether any gamepad is attached. Needs the gamepad subsystem initialized.
    //!
    //! @return true if a gamepad is attached.
    static bool hasAny() noexcept;

    //! Gets the IDs of the attached gamepads. Needs the gamepad subsystem initialized.
    //!
    //! @return The IDs; empty on failure.
    static std::vector<SDL_JoystickID> getAll() noexcept;

    //! Tells whether a joystick is supported by the gamepad interface. Needs the gamepad subsystem initialized.
    //!
    //! @param	id	The joystick instance ID.
    //! @return true if it is a gamepad.
    static bool isGamepad(SDL_JoystickID id) noexcept;

    //! Gets the name of a gamepad by ID. Needs the gamepad subsystem initialized.
    //!
    //! @param	id	The joystick instance ID.
    //! @return The name; empty on failure.
    static std::string getNameForID(SDL_JoystickID id) noexcept;

    //! Gets the path of a gamepad by ID. Needs the gamepad subsystem initialized.
    //!
    //! @param	id	The joystick instance ID.
    //! @return The path; empty on failure.
    static std::string getPathForID(SDL_JoystickID id) noexcept;

    //! Gets the player index of a gamepad by ID. Needs the gamepad subsystem initialized.
    //!
    //! @param	id	The joystick instance ID.
    //! @return The player index, or -1 if unset.
    static int getPlayerIndexForID(SDL_JoystickID id) noexcept;

    //! Gets the GUID of a gamepad by ID. Needs the gamepad subsystem initialized.
    //!
    //! @param	id	The joystick instance ID.
    //! @return The GUID; zeroed on failure.
    static SDL_GUID getGUIDForID(SDL_JoystickID id) noexcept;

    //! Gets the USB vendor ID of a gamepad by ID. Needs the gamepad subsystem initialized.
    //!
    //! @param	id	The joystick instance ID.
    //! @return The vendor ID, or 0 if unavailable.
    static Uint16 getVendorForID(SDL_JoystickID id) noexcept;

    //! Gets the USB product ID of a gamepad by ID. Needs the gamepad subsystem initialized.
    //!
    //! @param	id	The joystick instance ID.
    //! @return The product ID, or 0 if unavailable.
    static Uint16 getProductForID(SDL_JoystickID id) noexcept;

    //! Gets the product version of a gamepad by ID. Needs the gamepad subsystem initialized.
    //!
    //! @param	id	The joystick instance ID.
    //! @return The product version, or 0 if unavailable.
    static Uint16 getProductVersionForID(SDL_JoystickID id) noexcept;

    //! Gets the type of a gamepad by ID. Needs the gamepad subsystem initialized.
    //!
    //! @param	id	The joystick instance ID.
    //! @return The type; SDL_GAMEPAD_TYPE_UNKNOWN on failure.
    static SDL_GamepadType getTypeForID(SDL_JoystickID id) noexcept;

    //! Gets the real type of a gamepad by ID. Needs the gamepad subsystem initialized.
    //!
    //! @param	id	The joystick instance ID.
    //! @return The type; SDL_GAMEPAD_TYPE_UNKNOWN on failure.
    static SDL_GamepadType getRealTypeForID(SDL_JoystickID id) noexcept;

    //! Gets the mapping string of a gamepad by ID. Needs the gamepad subsystem initialized.
    //!
    //! @param	id	The joystick instance ID.
    //! @return The mapping; empty if none or on failure.
    static std::string getMappingForID(SDL_JoystickID id) noexcept;

    //! Enables or disables gamepad events. Needs the gamepad subsystem initialized.
    //!
    //! @param	enabled	true to enable.
    static void setEventsEnabled(bool enabled) noexcept;

    //! Tells whether gamepad events are enabled. Needs the gamepad subsystem initialized.
    //!
    //! @return true if enabled.
    static bool eventsEnabled() noexcept;

    //! Updates the gamepad state when events are disabled. Needs the gamepad subsystem initialized.
    static void update() noexcept;

    //! Parses a gamepad type name.
    //!
    //! @param	str	The name.
    //! @return The type; SDL_GAMEPAD_TYPE_UNKNOWN if not recognized.
    static SDL_GamepadType getTypeFromString(char const *str) noexcept;

    //! Gets the name of a gamepad type.
    //!
    //! @param	type	The type.
    //! @return The name; empty if invalid.
    static std::string getStringForType(SDL_GamepadType type) noexcept;

    //! Parses a gamepad axis name.
    //!
    //! @param	str	The name.
    //! @return The axis; SDL_GAMEPAD_AXIS_INVALID if not recognized.
    static SDL_GamepadAxis getAxisFromString(char const *str) noexcept;

    //! Gets the name of a gamepad axis.
    //!
    //! @param	axis	The axis.
    //! @return The name; empty if invalid.
    static std::string getStringForAxis(SDL_GamepadAxis axis) noexcept;

    //! Parses a gamepad button name.
    //!
    //! @param	str	The name.
    //! @return The button; SDL_GAMEPAD_BUTTON_INVALID if not recognized.
    static SDL_GamepadButton getButtonFromString(char const *str) noexcept;

    //! Gets the name of a gamepad button.
    //!
    //! @param	button	The button.
    //! @return The name; empty if invalid.
    static std::string getStringForButton(SDL_GamepadButton button) noexcept;

    //! Gets the label of a button on a gamepad type.
    //!
    //! @param	type	The gamepad type.
    //! @param	button	The button.
    //! @return The label; SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN if unknown.
    static SDL_GamepadButtonLabel getButtonLabelForType(SDL_GamepadType type, SDL_GamepadButton button) noexcept;

    //! Adds a mapping string. Needs the gamepad subsystem initialized.
    //!
    //! @param	mapping	The mapping string.
    //! @return 1 if a new mapping was added, 0 if an existing one was updated, -1 on failure.
    static int addMapping(char const *mapping) noexcept;

    //! Adds mappings from a file. Needs the gamepad subsystem initialized.
    //!
    //! @param	file	The path of the file.
    //! @return The number of mappings added or updated, or -1 on failure.
    static int addMappingsFromFile(char const *file) noexcept;

    //! Adds mappings from a stream, which is left open. Needs the gamepad subsystem initialized.
    //!
    //! @param	src	The stream.
    //! @return The number of mappings added or updated, or -1 on failure.
    static int addMappingsFromFile(IOStream &src) noexcept;

    //! Adds mappings from a stream and closes it, on success or failure. Needs the gamepad subsystem initialized.
    //!
    //! @param	src	The stream.
    //! @return The number of mappings added or updated, or -1 on failure.
    static int addMappingsFromFile(IOStream &&src) noexcept;

    //! Reloads the mappings from the built-in tables, the hint and the environment. Needs the gamepad subsystem
    //! initialized.
    //!
    //! @return true on success.
    static bool reloadMappings() noexcept;

    //! Gets all mapping strings. Needs the gamepad subsystem initialized.
    //!
    //! @return The mappings; empty on failure.
    static std::vector<std::string> getMappings() noexcept;

    //! Gets the mapping string for a GUID. Needs the gamepad subsystem initialized.
    //!
    //! @param	guid	The GUID.
    //! @return The mapping; empty if none or on failure.
    static std::string getMappingForGUID(SDL_GUID guid) noexcept;

    //! Sets the mapping of a joystick. Needs the gamepad subsystem initialized.
    //!
    //! @param	id	The joystick instance ID.
    //! @param	mapping	The mapping string, or nullptr to clear it (SDL then sets a placeholder mapping).
    //! @return true on success.
    static bool setMapping(SDL_JoystickID id, char const *mapping) noexcept;

  private:
    SDL_Gamepad *gamepad_ = nullptr; //!< The gamepad, or nullptr.
    std::uint64_t session_ = 0;      //!< The session the gamepad was taken in; 0 if empty.
    bool owns_ = false;              //!< Whether this object closes one reference.
    detail::SubsystemHold hold_;     //!< Keeps the gamepad subsystem up for an owner.
};

} // namespace Sdlx
