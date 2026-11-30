#include "Gamepad.h"

#include "Lifetime.h"
#include "Take.h"

#include <utility>

namespace Sdlx
{

namespace
{

std::string toString(char const *text)
{
    return text != nullptr ? std::string(text) : std::string();
}

// SDL validates the gamepad only with CHECK_PARAM, so every member refuses an empty handle itself.
bool valid(SDL_Gamepad *gamepad)
{
    if (gamepad == nullptr)
    {
        SDL_InvalidParamError("gamepad");
        return false;
    }
    return true;
}

bool isZero(SDL_GUID const &guid)
{
    for (Uint8 byte : guid.data)
    {
        if (byte != 0)
        {
            return false;
        }
    }
    return true;
}

// Fails an open: keeps SDL's message while the hold is released, since releasing it may quit the subsystem and clear
// the error.
void releaseKeepingError(detail::SubsystemHold &hold)
{
    char buffer[512];
    SDL_strlcpy(buffer, SDL_GetError(), sizeof(buffer));
    hold.reset();
    SDL_SetError("%s", buffer);
}

} // namespace

//! @details The gamepad subsystem is held while the reference is owned. If that fails, the reference is closed and the
//! Gamepad is empty.
//! @param	gamepad	The gamepad, or nullptr for an empty Gamepad.
Gamepad::Gamepad(SDL_Gamepad *gamepad) noexcept
{
    if (gamepad == nullptr)
    {
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_GAMEPAD);
    std::uint64_t const session = hold ? detail::currentSession() : 0;
    if (!hold || session == 0)
    {
        SDL_CloseGamepad(gamepad); // Before the hold is dropped
        return;
    }
    gamepad_ = gamepad;
    session_ = session;
    owns_ = true;
    hold_ = std::move(hold);
}

//! @details A copy of an owner opens its own reference to the same gamepad; if that fails the copy is empty. A copy of
//! a borrowed handle is a borrowed handle.
//! @param	other	The Gamepad to copy.
Gamepad::Gamepad(Gamepad const &other) noexcept
{
    SDL_Gamepad *raw = other.get();
    if (raw == nullptr)
    {
        return;
    }
    if (!other.owns_)
    {
        gamepad_ = raw;
        session_ = other.session_;
        return;
    }
    SDL_Gamepad *reopened = SDL_OpenGamepad(SDL_GetGamepadID(raw));
    if (reopened == nullptr)
    {
        return;
    }
    gamepad_ = reopened;
    session_ = other.session_;
    owns_ = true;
    hold_ = other.hold_;
}

//! @param	other	The Gamepad to copy.
//! @return This object.
Gamepad &Gamepad::operator=(Gamepad const &other) noexcept
{
    Gamepad copy(other);
    swap(copy);
    return *this;
}

//! @param	other	The Gamepad to take from.
Gamepad::Gamepad(Gamepad &&other) noexcept
    : gamepad_(std::exchange(other.gamepad_, nullptr)), session_(std::exchange(other.session_, 0)),
      owns_(std::exchange(other.owns_, false)), hold_(std::move(other.hold_))
{
}

//! @param	other	The Gamepad to take from.
//! @return This object.
Gamepad &Gamepad::operator=(Gamepad &&other) noexcept
{
    Gamepad moved(std::move(other));
    swap(moved);
    return *this;
}

//! @details Wraps SDL_CloseGamepad.
Gamepad::~Gamepad()
{
    if (owns_ && get() != nullptr)
    {
        SDL_CloseGamepad(gamepad_);
    }
    // The hold is dropped after the close
}

//! @details If the ID is already open SDL returns the same gamepad and counts another reference. If the subsystem
//! cannot be initialized, the device is not a connected gamepad or SDL fails, the result is empty and the
//! reason is in SDL_GetError.
//! @param	id	The joystick instance ID.
//! @return The gamepad, or an empty Gamepad on failure.
Gamepad Gamepad::open(SDL_JoystickID id) noexcept
{
    detail::SubsystemHold hold(SDL_INIT_GAMEPAD);
    if (!hold)
    {
        return Gamepad();
    }
    std::uint64_t const session = detail::currentSession();
    if (session == 0)
    {
        return Gamepad();
    }
    SDL_Gamepad *raw = SDL_OpenGamepad(id);
    if (raw == nullptr)
    {
        releaseKeepingError(hold);
        return Gamepad();
    }
    Gamepad result;
    result.gamepad_ = raw;
    result.session_ = session;
    result.owns_ = true;
    result.hold_ = std::move(hold);
    return result;
}

//! @param	gamepad	The gamepad, or nullptr for an empty Gamepad.
//! @return An owner; empty on failure.
Gamepad Gamepad::share(SDL_Gamepad *gamepad) noexcept
{
    if (gamepad == nullptr)
    {
        return Gamepad();
    }
    return open(SDL_GetGamepadID(gamepad));
}

//! @details The handle never closes the gamepad and holds no subsystem. It is not told when the owners close the
//! gamepad, so a stale handle is rejected by SDL unless a new gamepad reuses the address. It reads as empty after
//! SDL_Quit.
//! @param	gamepad	The gamepad, or nullptr for an empty handle.
//! @return A borrowed handle; empty if SDL has no session.
Gamepad Gamepad::borrow(SDL_Gamepad *gamepad) noexcept
{
    Gamepad result;
    if (gamepad == nullptr)
    {
        return result;
    }
    std::uint64_t const session = detail::currentSession();
    if (session == 0)
    {
        return result;
    }
    result.gamepad_ = gamepad;
    result.session_ = session;
    return result;
}

//! @param	id	The joystick instance ID.
//! @return A borrowed handle; empty if the gamepad is not open.
Gamepad Gamepad::fromID(SDL_JoystickID id) noexcept
{
    return borrow(SDL_GetGamepadFromID(id));
}

//! @param	playerIndex	The player index.
//! @return A borrowed handle; empty if no open gamepad has that index.
Gamepad Gamepad::fromPlayerIndex(int playerIndex) noexcept
{
    return borrow(SDL_GetGamepadFromPlayerIndex(playerIndex));
}

//! @return The gamepad, or nullptr if empty or if SDL has quit since it was taken.
SDL_Gamepad *Gamepad::get() const noexcept
{
    return gamepad_ != nullptr && detail::isCurrentSession(session_) ? gamepad_ : nullptr;
}

//! @warning If this was the last gamepad subsystem hold, the subsystem quits and force-closes the released
//!        gamepad. The caller must SDL_CloseGamepad the returned pointer.
//! @return The gamepad, or nullptr if empty.
SDL_Gamepad *Gamepad::release() noexcept
{
    SDL_Gamepad *raw = get();
    gamepad_ = nullptr;
    session_ = 0;
    owns_ = false;
    hold_.reset();
    return raw;
}

//! @details Wraps SDL_CloseGamepad for the old reference. Does nothing if this is an owner of the gamepad already.
//! @param	gamepad	The new gamepad, or nullptr to become empty.
//! @warning   Don't pass the gamepad this Gamepad owns with a reference of its own (from SDL_OpenGamepad); that
//!            reference is never closed.
void Gamepad::reset(SDL_Gamepad *gamepad) noexcept
{
    // Adopting first and closing the old reference would release this Gamepad's only reference to the same pointer.
    if (gamepad != nullptr && owns() && gamepad == get())
    {
        return;
    }
    Gamepad adopted(gamepad);
    adopted.swap(*this);
}

//! @param	other	The Gamepad to exchange with.
void Gamepad::swap(Gamepad &other) noexcept
{
    std::swap(gamepad_, other.gamepad_);
    std::swap(session_, other.session_);
    std::swap(owns_, other.owns_);
    hold_.swap(other.hold_);
}

//! @details SDL owns it.
//! @return A borrowed Joystick; empty if this Gamepad is empty.
Joystick Gamepad::getJoystick() const noexcept
{
    SDL_Gamepad *g = get();
    if (!valid(g))
    {
        return Joystick();
    }
    return Joystick::borrow(SDL_GetGamepadJoystick(g));
}

//! @details SDL owns it.
//! @return A borrowed Properties; empty if this Gamepad is empty.
Properties Gamepad::getProperties() const noexcept
{
    SDL_Gamepad *g = get();
    if (!valid(g))
    {
        return Properties();
    }
    return Properties::borrow(SDL_GetGamepadProperties(g));
}

//! @return The ID, or 0 on failure.
SDL_JoystickID Gamepad::getID() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadID(g) : 0;
}

//! @return The name; empty on failure.
std::string Gamepad::getName() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? toString(SDL_GetGamepadName(g)) : std::string();
}

//! @return The path; empty on failure.
std::string Gamepad::getPath() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? toString(SDL_GetGamepadPath(g)) : std::string();
}

//! @return The serial; empty if none or on failure.
std::string Gamepad::getSerial() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? toString(SDL_GetGamepadSerial(g)) : std::string();
}

//! @return The type; SDL_GAMEPAD_TYPE_UNKNOWN on failure.
SDL_GamepadType Gamepad::getType() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadType(g) : SDL_GAMEPAD_TYPE_UNKNOWN;
}

//! @return The type; SDL_GAMEPAD_TYPE_UNKNOWN on failure.
SDL_GamepadType Gamepad::getRealType() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetRealGamepadType(g) : SDL_GAMEPAD_TYPE_UNKNOWN;
}

//! @return The player index, or -1 if unset or on failure.
int Gamepad::getPlayerIndex() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadPlayerIndex(g) : -1;
}

//! @param	playerIndex	The player index, or -1 to clear.
//! @return true on success.
bool Gamepad::setPlayerIndex(int playerIndex) noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) && SDL_SetGamepadPlayerIndex(g, playerIndex);
}

//! @return The vendor ID, or 0 if unavailable.
Uint16 Gamepad::getVendor() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadVendor(g) : Uint16(0);
}

//! @return The product ID, or 0 if unavailable.
Uint16 Gamepad::getProduct() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadProduct(g) : Uint16(0);
}

//! @return The product version, or 0 if unavailable.
Uint16 Gamepad::getProductVersion() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadProductVersion(g) : Uint16(0);
}

//! @return The firmware version, or 0 if unavailable.
Uint16 Gamepad::getFirmwareVersion() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadFirmwareVersion(g) : Uint16(0);
}

//! @return The handle, or 0 if unavailable.
Uint64 Gamepad::getSteamHandle() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadSteamHandle(g) : Uint64(0);
}

//! @return The state; SDL_JOYSTICK_CONNECTION_INVALID on failure.
SDL_JoystickConnectionState Gamepad::getConnectionState() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadConnectionState(g) : SDL_JOYSTICK_CONNECTION_INVALID;
}

//! @param	percent	Receives the percentage (-1 if unknown or on failure), or nullptr.
//! @return The power state; SDL_POWERSTATE_ERROR on failure.
SDL_PowerState Gamepad::getPowerInfo(int *percent) const noexcept
{
    SDL_Gamepad *g = get();
    if (!valid(g))
    {
        if (percent != nullptr)
        {
            *percent = -1;
        }
        return SDL_POWERSTATE_ERROR;
    }
    return SDL_GetGamepadPowerInfo(g, percent);
}

//! @return true if connected.
bool Gamepad::isConnected() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) && SDL_GamepadConnected(g);
}

//! @return The mapping; empty if none or on failure.
std::string Gamepad::getMapping() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? detail::takeString(SDL_GetGamepadMapping(g)) : std::string();
}

//! @return The bindings; empty on failure.
std::vector<SDL_GamepadBinding> Gamepad::getBindings() const noexcept
{
    SDL_Gamepad *g = get();
    if (!valid(g))
    {
        return {};
    }
    int count = 0;
    return detail::takeArray(SDL_GetGamepadBindings(g, &count), count,
                             [](SDL_GamepadBinding *binding) { return *binding; });
}

//! @param	axis	The axis.
//! @return true if present.
bool Gamepad::hasAxis(SDL_GamepadAxis axis) const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) && SDL_GamepadHasAxis(g, axis);
}

//! @param	axis	The axis.
//! @return The position, or 0 on failure.
Sint16 Gamepad::getAxis(SDL_GamepadAxis axis) const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadAxis(g, axis) : Sint16(0);
}

//! @param	button	The button.
//! @return true if present.
bool Gamepad::hasButton(SDL_GamepadButton button) const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) && SDL_GamepadHasButton(g, button);
}

//! @param	button	The button.
//! @return true if pressed.
bool Gamepad::getButton(SDL_GamepadButton button) const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) && SDL_GetGamepadButton(g, button);
}

//! @param	button	The button.
//! @return The label; SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN on failure.
SDL_GamepadButtonLabel Gamepad::getButtonLabel(SDL_GamepadButton button) const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadButtonLabel(g, button) : SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN;
}

//! @param	button	The button.
//! @return The name; empty if none or on failure.
std::string Gamepad::getAppleSFSymbolsNameForButton(SDL_GamepadButton button) const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? toString(SDL_GetGamepadAppleSFSymbolsNameForButton(g, button)) : std::string();
}

//! @param	axis	The axis.
//! @return The name; empty if none or on failure.
std::string Gamepad::getAppleSFSymbolsNameForAxis(SDL_GamepadAxis axis) const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? toString(SDL_GetGamepadAppleSFSymbolsNameForAxis(g, axis)) : std::string();
}

//! @return The count, or 0 on failure.
int Gamepad::getNumTouchpads() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetNumGamepadTouchpads(g) : 0;
}

//! @param	touchpad	The touchpad index.
//! @return The count, or 0 on failure.
int Gamepad::getNumTouchpadFingers(int touchpad) const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetNumGamepadTouchpadFingers(g, touchpad) : 0;
}

//! @param	touchpad	The touchpad index.
//! @param	finger	The finger index.
//! @param	down	Receives whether the finger is down, or nullptr.
//! @param	x	Receives the x position, or nullptr.
//! @param	y	Receives the y position, or nullptr.
//! @param	pressure	Receives the pressure, or nullptr.
//! @return true on success.
bool Gamepad::getTouchpadFinger(int touchpad, int finger, bool *down, float *x, float *y, float *pressure) const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) && SDL_GetGamepadTouchpadFinger(g, touchpad, finger, down, x, y, pressure);
}

//! @param	type	The sensor type.
//! @return true if present.
bool Gamepad::hasSensor(SDL_SensorType type) const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) && SDL_GamepadHasSensor(g, type);
}

//! @param	type	The sensor type.
//! @param	enabled	true to enable.
//! @return true on success.
bool Gamepad::setSensorEnabled(SDL_SensorType type, bool enabled) noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) && SDL_SetGamepadSensorEnabled(g, type, enabled);
}

//! @param	type	The sensor type.
//! @return true if enabled.
bool Gamepad::isSensorEnabled(SDL_SensorType type) const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) && SDL_GamepadSensorEnabled(g, type);
}

//! @param	type	The sensor type.
//! @return The rate in Hz, or 0 on failure.
float Gamepad::getSensorDataRate(SDL_SensorType type) const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadSensorDataRate(g, type) : 0.0f;
}

//! @param	type	The sensor type.
//! @param	data	Receives the values.
//! @param	numValues	The number of values data can hold.
//! @return true on success.
bool Gamepad::getSensorData(SDL_SensorType type, float *data, int numValues) const noexcept
{
    SDL_Gamepad *g = get();
    if (!valid(g))
    {
        return false;
    }
    if (numValues < 0)
    {
        return SDL_InvalidParamError("num_values");
    }
    if (data == nullptr)
    {
        return SDL_InvalidParamError("data");
    }
    return SDL_GetGamepadSensorData(g, type, data, numValues);
}

//! @param	lowFrequency	The intensity of the low frequency motor.
//! @param	highFrequency	The intensity of the high frequency motor.
//! @param	durationMs	The duration in milliseconds.
//! @return true on success.
bool Gamepad::rumble(Uint16 lowFrequency, Uint16 highFrequency, Uint32 durationMs) noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) && SDL_RumbleGamepad(g, lowFrequency, highFrequency, durationMs);
}

//! @param	left	The intensity of the left trigger motor.
//! @param	right	The intensity of the right trigger motor.
//! @param	durationMs	The duration in milliseconds.
//! @return true on success.
bool Gamepad::rumbleTriggers(Uint16 left, Uint16 right, Uint32 durationMs) noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) && SDL_RumbleGamepadTriggers(g, left, right, durationMs);
}

//! @param	red	The red value.
//! @param	green	The green value.
//! @param	blue	The blue value.
//! @return true on success.
bool Gamepad::setLED(Uint8 red, Uint8 green, Uint8 blue) noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) && SDL_SetGamepadLED(g, red, green, blue);
}

//! @param	data	The data; may be nullptr only when size is 0.
//! @param	size	The size in bytes.
//! @return true on success.
bool Gamepad::sendEffect(void const *data, int size) noexcept
{
    SDL_Gamepad *g = get();
    if (!valid(g))
    {
        return false;
    }
    if (size < 0)
    {
        return SDL_InvalidParamError("size");
    }
    if (data == nullptr && size > 0)
    {
        return SDL_InvalidParamError("data");
    }
    return SDL_SendGamepadEffect(g, data, size);
}

//! @details Needs the gamepad subsystem initialized.
//! @return true if a gamepad is attached.
bool Gamepad::hasAny() noexcept
{
    return SDL_HasGamepad();
}

//! @details Needs the gamepad subsystem initialized.
//! @return The IDs; empty on failure.
std::vector<SDL_JoystickID> Gamepad::getAll() noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetGamepads(&count), count);
}

//! @details Needs the gamepad subsystem initialized.
//! @param	id	The joystick instance ID.
//! @return true if it is a gamepad.
bool Gamepad::isGamepad(SDL_JoystickID id) noexcept
{
    return SDL_IsGamepad(id);
}

//! @details Needs the gamepad subsystem initialized.
//! @param	id	The joystick instance ID.
//! @return The name; empty on failure.
std::string Gamepad::getNameForID(SDL_JoystickID id) noexcept
{
    return toString(SDL_GetGamepadNameForID(id));
}

//! @details Needs the gamepad subsystem initialized.
//! @param	id	The joystick instance ID.
//! @return The path; empty on failure.
std::string Gamepad::getPathForID(SDL_JoystickID id) noexcept
{
    return toString(SDL_GetGamepadPathForID(id));
}

//! @details Needs the gamepad subsystem initialized.
//! @param	id	The joystick instance ID.
//! @return The player index, or -1 if unset.
int Gamepad::getPlayerIndexForID(SDL_JoystickID id) noexcept
{
    return SDL_GetGamepadPlayerIndexForID(id);
}

//! @details Needs the gamepad subsystem initialized.
//! @param	id	The joystick instance ID.
//! @return The GUID; zeroed on failure.
SDL_GUID Gamepad::getGUIDForID(SDL_JoystickID id) noexcept
{
    return SDL_GetGamepadGUIDForID(id);
}

//! @details Needs the gamepad subsystem initialized.
//! @param	id	The joystick instance ID.
//! @return The vendor ID, or 0 if unavailable.
Uint16 Gamepad::getVendorForID(SDL_JoystickID id) noexcept
{
    return SDL_GetGamepadVendorForID(id);
}

//! @details Needs the gamepad subsystem initialized.
//! @param	id	The joystick instance ID.
//! @return The product ID, or 0 if unavailable.
Uint16 Gamepad::getProductForID(SDL_JoystickID id) noexcept
{
    return SDL_GetGamepadProductForID(id);
}

//! @details Needs the gamepad subsystem initialized.
//! @param	id	The joystick instance ID.
//! @return The product version, or 0 if unavailable.
Uint16 Gamepad::getProductVersionForID(SDL_JoystickID id) noexcept
{
    return SDL_GetGamepadProductVersionForID(id);
}

//! @details Needs the gamepad subsystem initialized.
//! @param	id	The joystick instance ID.
//! @return The type; SDL_GAMEPAD_TYPE_UNKNOWN on failure.
SDL_GamepadType Gamepad::getTypeForID(SDL_JoystickID id) noexcept
{
    return SDL_GetGamepadTypeForID(id);
}

//! @details Needs the gamepad subsystem initialized.
//! @param	id	The joystick instance ID.
//! @return The type; SDL_GAMEPAD_TYPE_UNKNOWN on failure.
SDL_GamepadType Gamepad::getRealTypeForID(SDL_JoystickID id) noexcept
{
    return SDL_GetRealGamepadTypeForID(id);
}

//! @details Needs the gamepad subsystem initialized.
//! @param	id	The joystick instance ID.
//! @return The mapping; empty if none or on failure.
std::string Gamepad::getMappingForID(SDL_JoystickID id) noexcept
{
    return detail::takeString(SDL_GetGamepadMappingForID(id));
}

//! @details Needs the gamepad subsystem initialized.
//! @param	enabled	true to enable.
void Gamepad::setEventsEnabled(bool enabled) noexcept
{
    SDL_SetGamepadEventsEnabled(enabled);
}

//! @details Needs the gamepad subsystem initialized.
//! @return true if enabled.
bool Gamepad::eventsEnabled() noexcept
{
    return SDL_GamepadEventsEnabled();
}

//! @details Needs the gamepad subsystem initialized.
void Gamepad::update() noexcept
{
    SDL_UpdateGamepads();
}

//! @param	str	The name.
//! @return The type; SDL_GAMEPAD_TYPE_UNKNOWN if not recognized.
SDL_GamepadType Gamepad::getTypeFromString(char const *str) noexcept
{
    return SDL_GetGamepadTypeFromString(str);
}

//! @param	type	The type.
//! @return The name; empty if invalid.
std::string Gamepad::getStringForType(SDL_GamepadType type) noexcept
{
    return toString(SDL_GetGamepadStringForType(type));
}

//! @param	str	The name.
//! @return The axis; SDL_GAMEPAD_AXIS_INVALID if not recognized.
SDL_GamepadAxis Gamepad::getAxisFromString(char const *str) noexcept
{
    return SDL_GetGamepadAxisFromString(str);
}

//! @param	axis	The axis.
//! @return The name; empty if invalid.
std::string Gamepad::getStringForAxis(SDL_GamepadAxis axis) noexcept
{
    return toString(SDL_GetGamepadStringForAxis(axis));
}

//! @param	str	The name.
//! @return The button; SDL_GAMEPAD_BUTTON_INVALID if not recognized.
SDL_GamepadButton Gamepad::getButtonFromString(char const *str) noexcept
{
    return SDL_GetGamepadButtonFromString(str);
}

//! @param	button	The button.
//! @return The name; empty if invalid.
std::string Gamepad::getStringForButton(SDL_GamepadButton button) noexcept
{
    return toString(SDL_GetGamepadStringForButton(button));
}

//! @param	type	The gamepad type.
//! @param	button	The button.
//! @return The label; SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN if unknown.
SDL_GamepadButtonLabel Gamepad::getButtonLabelForType(SDL_GamepadType type, SDL_GamepadButton button) noexcept
{
    return SDL_GetGamepadButtonLabelForType(type, button);
}

//! @details Needs the gamepad subsystem initialized.
//! @param	mapping	The mapping string.
//! @return 1 if a new mapping was added, 0 if an existing one was updated, -1 on failure.
int Gamepad::addMapping(char const *mapping) noexcept
{
    if (mapping == nullptr)
    {
        SDL_InvalidParamError("mappingString");
        return -1;
    }
    return SDL_AddGamepadMapping(mapping);
}

//! @details Needs the gamepad subsystem initialized.
//! @param	file	The path of the file.
//! @return The number of mappings added or updated, or -1 on failure.
int Gamepad::addMappingsFromFile(char const *file) noexcept
{
    if (file == nullptr || *file == '\0')
    {
        SDL_InvalidParamError("file");
        return -1;
    }
    return SDL_AddGamepadMappingsFromFile(file);
}

//! @details Needs the gamepad subsystem initialized.
//! @param	src	The stream.
//! @return The number of mappings added or updated, or -1 on failure.
int Gamepad::addMappingsFromFile(IOStream &src) noexcept
{
    SDL_IOStream *raw = src.get();
    if (raw == nullptr)
    {
        SDL_InvalidParamError("src");
        return -1;
    }
    return SDL_AddGamepadMappingsFromIO(raw, false);
}

//! @details Needs the gamepad subsystem initialized.
//! @param	src	The stream.
//! @return The number of mappings added or updated, or -1 on failure.
int Gamepad::addMappingsFromFile(IOStream &&src) noexcept
{
    IOStream stream(std::move(src));
    int result = addMappingsFromFile(stream);
    stream.close();
    return result;
}

//! @details Needs the gamepad subsystem initialized.
//! @return true on success.
bool Gamepad::reloadMappings() noexcept
{
    return SDL_ReloadGamepadMappings();
}

//! @details Needs the gamepad subsystem initialized.
//! @return The mappings; empty on failure.
std::vector<std::string> Gamepad::getMappings() noexcept
{
    int count = 0;
    return detail::takeStrings(SDL_GetGamepadMappings(&count), count);
}

//! @details Needs the gamepad subsystem initialized.
//! @param	guid	The GUID.
//! @return The mapping; empty if none or on failure.
std::string Gamepad::getMappingForGUID(SDL_GUID guid) noexcept
{
    return detail::takeString(SDL_GetGamepadMappingForGUID(guid));
}

//! @details Needs the gamepad subsystem initialized.
//! @param	id	The joystick instance ID.
//! @param	mapping	The mapping string, or nullptr to clear it (SDL then sets a placeholder mapping).
//! @return true on success.
bool Gamepad::setMapping(SDL_JoystickID id, char const *mapping) noexcept
{
    if (isZero(SDL_GetJoystickGUIDForID(id)))
    {
        return SDL_InvalidParamError("instance_id");
    }
    return SDL_SetGamepadMapping(id, mapping);
}

} // namespace Sdlx
