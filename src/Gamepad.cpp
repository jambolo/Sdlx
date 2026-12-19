#include "Gamepad.h"

#include "Durations.h"
#include "Lifetime.h"
#include "StdStreamIO.h"
#include "Take.h"

#include <chrono>
#include <cstdint>
#include <utility>

namespace Sdlx {

namespace {

std::string toString(char const *text) { return text != nullptr ? std::string(text) : std::string(); }

// SDL validates the gamepad only with CHECK_PARAM, so every member refuses an empty handle itself.
bool valid(SDL_Gamepad *gamepad) {
    if (gamepad == nullptr) {
        SDL_InvalidParamError("gamepad");
        return false;
    }
    return true;
}

bool isZero(SDL_GUID const &guid) {
    for (std::uint8_t byte : guid.data) {
        if (byte != 0) {
            return false;
        }
    }
    return true;
}

// Fails an open: keeps SDL's message while the hold is released, since releasing it may quit the subsystem and clear
// the error.
void releaseKeepingError(detail::SubsystemHold &hold) {
    char buffer[512];
    SDL_strlcpy(buffer, SDL_GetError(), sizeof(buffer));
    hold.reset();
    SDL_SetError("%s", buffer);
}

} // namespace

//! @details The Gamepad takes over one reference to the gamepad, as SDL_OpenGamepad returns it, and closes that
//! reference when it is destroyed. It keeps the gamepad subsystem initialized while it owns the reference. With
//! nullptr, the Gamepad is empty.
//!
//! On failure, for example when the gamepad subsystem cannot be initialized, the reference is closed and the Gamepad
//! is empty; call SDL_GetError for the reason.
//!
//! @param gamepad The gamepad, or nullptr for an empty Gamepad
//! @warning   Never give a reference that another Gamepad already owns; it would be closed twice. Copy that Gamepad
//!            instead.
Gamepad::Gamepad(SDL_Gamepad *gamepad) noexcept {
    if (gamepad == nullptr) {
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_GAMEPAD);
    std::uint64_t const session = hold ? detail::currentSession() : 0;
    if (!hold || session == 0) {
        SDL_CloseGamepad(gamepad); // Before the hold is dropped
        return;
    }
    gamepad_ = gamepad;
    session_ = session;
    owns_ = true;
    hold_ = std::move(hold);
}

//! @details A copy of an owning Gamepad opens a reference of its own to the same gamepad. If that fails, the copy is
//! empty; call SDL_GetError for the reason. A copy of a borrowed Gamepad is borrowed too.
//!
//! @param other The Gamepad to copy
Gamepad::Gamepad(Gamepad const &other) noexcept {
    SDL_Gamepad *raw = other.get();
    if (raw == nullptr) {
        return;
    }
    if (!other.owns_) {
        gamepad_ = raw;
        session_ = other.session_;
        return;
    }
    SDL_Gamepad *reopened = SDL_OpenGamepad(SDL_GetGamepadID(raw));
    if (reopened == nullptr) {
        return;
    }
    gamepad_ = reopened;
    session_ = other.session_;
    owns_ = true;
    hold_ = other.hold_;
}

//! @details This Gamepad closes the reference it owned, if any, and becomes a copy of other, as the copy constructor
//! makes it.
//!
//! @param other The Gamepad to copy
//! @return This Gamepad.
Gamepad &Gamepad::operator=(Gamepad const &other) noexcept {
    Gamepad copy(other);
    swap(copy);
    return *this;
}

//! @details The new Gamepad takes over the gamepad of other, owned or borrowed as it was, and other is left empty.
//!
//! @param other The Gamepad to move from
Gamepad::Gamepad(Gamepad &&other) noexcept
    : gamepad_(std::exchange(other.gamepad_, nullptr)), session_(std::exchange(other.session_, 0)),
      owns_(std::exchange(other.owns_, false)), hold_(std::move(other.hold_)) {}

//! @details This Gamepad closes the reference it owned, if any, then takes over the gamepad of other, owned or
//! borrowed as it was. other is left empty.
//!
//! @param other The Gamepad to move from
//! @return This Gamepad.
Gamepad &Gamepad::operator=(Gamepad &&other) noexcept {
    Gamepad moved(std::move(other));
    swap(moved);
    return *this;
}

//! @details An owning Gamepad closes its reference; the gamepad itself is closed with its last reference. A borrowed
//! Gamepad closes nothing.
Gamepad::~Gamepad() {
    if (owns_ && get() != nullptr) {
        SDL_CloseGamepad(gamepad_);
    }
    // The hold is dropped after the close
}

//! @details The gamepad subsystem is initialized if it isn't already, and stays initialized while the result exists.
//! If the gamepad is already open, the result refers to the same gamepad with another reference of its own.
//!
//! @param id The instance ID of the gamepad, as getAll returns it
//! @return The open gamepad, or an empty Gamepad on failure, for example when the device is not a connected gamepad;
//!         call SDL_GetError for the reason.
Gamepad Gamepad::open(SDL_JoystickID id) noexcept {
    detail::SubsystemHold hold(SDL_INIT_GAMEPAD);
    if (!hold) {
        return Gamepad();
    }
    std::uint64_t const session = detail::currentSession();
    if (session == 0) {
        return Gamepad();
    }
    SDL_Gamepad *raw = SDL_OpenGamepad(id);
    if (raw == nullptr) {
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

//! @details The result opens a reference of its own to the gamepad, as open does, so it can outlive whatever has the
//! gamepad open now: an SDL_Gamepad from SDL code, or the gamepad of a borrowed Gamepad.
//!
//! @param gamepad The open gamepad, or nullptr for an empty Gamepad
//! @return The owning Gamepad, or an empty Gamepad on failure; call SDL_GetError for the reason.
Gamepad Gamepad::share(SDL_Gamepad *gamepad) noexcept {
    if (gamepad == nullptr) {
        return Gamepad();
    }
    return open(SDL_GetGamepadID(gamepad));
}

//! @details Use it to call Gamepad functions on a gamepad that something else keeps open. The result never closes the
//! gamepad and does not keep the gamepad subsystem initialized. It becomes empty after SDL_Quit.
//!
//! @param gamepad The gamepad, or nullptr for an empty Gamepad
//! @return The borrowed Gamepad, or an empty Gamepad on failure.
//! @warning   The result does not become empty when the gamepad is closed. Its functions then fail, unless a new
//!            gamepad has been opened at the same address, in which case they act on that one.
Gamepad Gamepad::borrow(SDL_Gamepad *gamepad) noexcept {
    Gamepad result;
    if (gamepad == nullptr) {
        return result;
    }
    std::uint64_t const session = detail::currentSession();
    if (session == 0) {
        return result;
    }
    result.gamepad_ = gamepad;
    result.session_ = session;
    return result;
}

//! @details The result is borrowed, as from borrow: it never closes the gamepad, and does not become empty when the
//! gamepad is closed.
//!
//! @param id The instance ID of the gamepad
//! @return The borrowed Gamepad, or an empty Gamepad if no open gamepad has that ID.
Gamepad Gamepad::fromID(SDL_JoystickID id) noexcept { return borrow(SDL_GetGamepadFromID(id)); }

//! @details The result is borrowed, as from borrow: it never closes the gamepad, and does not become empty when the
//! gamepad is closed.
//!
//! @param playerIndex The player index
//! @return The borrowed Gamepad, or an empty Gamepad if no open gamepad has that player index.
Gamepad Gamepad::fromPlayerIndex(int playerIndex) noexcept {
    return borrow(SDL_GetGamepadFromPlayerIndex(playerIndex));
}

//! @details Use the pointer with SDL functions that Gamepad doesn't provide. It is nullptr for an empty Gamepad (see
//! operator bool).
//!
//! @return The gamepad, or nullptr if the Gamepad is empty.
//! @note   Do not call SDL_CloseGamepad on the returned pointer.
SDL_Gamepad *Gamepad::get() const noexcept {
    return gamepad_ != nullptr && detail::isCurrentSession(session_) ? gamepad_ : nullptr;
}

//! @details The Gamepad is left empty. If it owned a reference, the caller becomes responsible for closing it with
//! SDL_CloseGamepad.
//!
//! @return The gamepad, or nullptr if the Gamepad is empty.
//! @warning   The Gamepad no longer keeps the gamepad subsystem initialized. If nothing else does, the subsystem quits
//!            at once and closes the gamepad, so keep a Subsystem or another owning Gamepad.
SDL_Gamepad *Gamepad::release() noexcept {
    SDL_Gamepad *raw = get();
    gamepad_ = nullptr;
    session_ = 0;
    owns_ = false;
    hold_.reset();
    return raw;
}

//! @details The Gamepad closes the reference it owned, if any, and then takes over the new one, as the constructor
//! that takes an SDL_Gamepad does. If the Gamepad already owns the given gamepad, nothing changes. With nullptr, the
//! Gamepad is left empty.
//!
//! @param gamepad The new gamepad, as SDL_OpenGamepad returns it, or nullptr to become empty
//! @warning   Don't give the gamepad this Gamepad owns with a new reference of its own (from SDL_OpenGamepad); that
//!            reference is never closed.
void Gamepad::reset(SDL_Gamepad *gamepad) noexcept {
    // Adopting first and closing the old reference would release this Gamepad's only reference to the same pointer.
    if (gamepad != nullptr && owns() && gamepad == get()) {
        return;
    }
    Gamepad adopted(gamepad);
    adopted.swap(*this);
}

//! @details Each Gamepad takes over the gamepad of the other, owned or borrowed as it was. No gamepad is closed.
//!
//! @param other The Gamepad to exchange with
void Gamepad::swap(Gamepad &other) noexcept {
    std::swap(gamepad_, other.gamepad_);
    std::swap(session_, other.session_);
    std::swap(owns_, other.owns_);
    hold_.swap(other.hold_);
}

//! @details The result is a borrowed Joystick: it reads the raw controls of the device, by number, and never closes
//! it. The joystick stays open while the gamepad is open, so the result becomes empty when the last reference to the
//! gamepad is closed, unless the joystick is also open through a Joystick of its own.
//!
//! @code{.cpp}
//! Gamepad pad = Gamepad::open(id);
//! Joystick stick = pad.getJoystick();
//! SDL_Log("%d hats", stick.getNumHats());
//! pad.reset(); // closes the last reference to the gamepad, and with it the joystick
//! SDL_Log("%s", stick ? "open" : "empty"); // empty
//! @endcode
//!
//! @return The joystick, or an empty Joystick if the Gamepad is empty.
Joystick Gamepad::getJoystick() const noexcept {
    SDL_Gamepad *g = get();
    if (!valid(g)) {
        return Joystick();
    }
    return Joystick::borrow(SDL_GetGamepadJoystick(g));
}

//! @details The properties are those of the gamepad's joystick, and tell its capabilities (the
//! SDL_PROP_GAMEPAD_CAP_* names). The result is borrowed: it doesn't destroy them, and they are destroyed when the
//! joystick is closed.
//!
//! @return The properties, or an empty Properties if the Gamepad is empty.
Properties Gamepad::getProperties() const noexcept {
    SDL_Gamepad *g = get();
    if (!valid(g)) {
        return Properties();
    }
    return Properties::borrow(SDL_GetGamepadProperties(g));
}

//! @details This is the instance ID of the gamepad's joystick. It names the device while it stays connected, in
//! getAll, open, fromID and the gamepad events.
//!
//! @return The instance ID, or 0 on failure.
SDL_JoystickID Gamepad::getID() const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadID(g) : 0;
}

//! @details The name comes from the mapping of the gamepad, or else from the device.
//!
//! @return The name, or an empty string on failure.
std::string Gamepad::getName() const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) ? toString(SDL_GetGamepadName(g)) : std::string();
}

//! @details The path depends on the system.
//!
//! @return The path, or an empty string on failure.
std::string Gamepad::getPath() const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) ? toString(SDL_GetGamepadPath(g)) : std::string();
}

//! @details Many devices report no serial number.
//!
//! @return The serial number, or an empty string if there is none or on failure.
std::string Gamepad::getSerial() const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) ? toString(SDL_GetGamepadSerial(g)) : std::string();
}

//! @details The type tells which family of controllers the gamepad belongs to, such as Xbox or PlayStation. A mapping
//! can set it; getRealType ignores that.
//!
//! @return The type, or Gamepad::Type::UNKNOWN if it is not available or on failure.
Gamepad::Type Gamepad::getType() const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) ? static_cast<Gamepad::Type>(SDL_GetGamepadType(g)) : Gamepad::Type::UNKNOWN;
}

//! @details This is the type the device itself reports, even if the mapping of the gamepad sets another (see getType).
//!
//! @return The type, or Gamepad::Type::UNKNOWN if it is not available or on failure.
Gamepad::Type Gamepad::getRealType() const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) ? static_cast<Gamepad::Type>(SDL_GetRealGamepadType(g)) : Gamepad::Type::UNKNOWN;
}

//! @details For an XInput controller, this is its XInput user index. Many gamepads can't supply one.
//!
//! @return The player index, or -1 if it is not set or on failure.
int Gamepad::getPlayerIndex() const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadPlayerIndex(g) : -1;
}

//! @details A gamepad with player LEDs shows the index on them.
//!
//! @param playerIndex The player index, or -1 to clear it and turn off the player LEDs
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Gamepad::setPlayerIndex(int playerIndex) noexcept {
    SDL_Gamepad *g = get();
    return valid(g) && SDL_SetGamepadPlayerIndex(g, playerIndex);
}

//! @details Not every device reports one.
//!
//! @return The vendor ID, or 0 if it is not available.
std::uint16_t Gamepad::getVendor() const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadVendor(g) : std::uint16_t(0);
}

//! @details Not every device reports one.
//!
//! @return The product ID, or 0 if it is not available.
std::uint16_t Gamepad::getProduct() const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadProduct(g) : std::uint16_t(0);
}

//! @details Not every device reports one.
//!
//! @return The product version, or 0 if it is not available.
std::uint16_t Gamepad::getProductVersion() const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadProductVersion(g) : std::uint16_t(0);
}

//! @details Not every device reports one.
//!
//! @return The firmware version, or 0 if it is not available.
std::uint16_t Gamepad::getFirmwareVersion() const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadFirmwareVersion(g) : std::uint16_t(0);
}

//! @details The handle is an InputHandle_t for the Steam Input API, for a gamepad that Steam Input manages.
//!
//! @return The handle, or 0 if it is not available.
std::uint64_t Gamepad::getSteamHandle() const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadSteamHandle(g) : std::uint64_t(0);
}

//! @details The state tells whether the gamepad is wired or wireless, if that is known.
//!
//! @return The connection state, or Joystick::ConnectionState::INVALID on failure.
Joystick::ConnectionState Gamepad::getConnectionState() const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) ? static_cast<Joystick::ConnectionState>(SDL_GetGamepadConnectionState(g))
                    : Joystick::ConnectionState::INVALID;
}

//! @details The values are the device's own estimates; a failing battery can run out sooner than they say.
//!
//! @param percent Receives the charge left, from 0 to 100, or -1 if it is unknown or on failure; or nullptr
//! @return The battery state, or PowerState::ERROR_STATE on failure.
PowerState Gamepad::getPowerInfo(int *percent) const noexcept {
    SDL_Gamepad *g = get();
    if (!valid(g)) {
        if (percent != nullptr) {
            *percent = -1;
        }
        return PowerState::ERROR_STATE;
    }
    return static_cast<PowerState>(SDL_GetGamepadPowerInfo(g, percent));
}

//! @details An unplugged gamepad stays open, and the Gamepad stays usable, but this returns false.
//!
//! @return true if the gamepad is connected, false if it is not or on failure.
bool Gamepad::isConnected() const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) && SDL_GamepadConnected(g);
}

//! @details The mapping is in the format that addMapping takes.
//!
//! @return The mapping, or an empty string if there is none or on failure.
std::string Gamepad::getMapping() const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) ? detail::takeString(SDL_GetGamepadMapping(g)) : std::string();
}

//! @details Each binding ties a control of the gamepad to a button, axis or hat of its joystick, as the mapping says.
//!
//! @return The bindings, or an empty vector on failure.
std::vector<SDL_GamepadBinding> Gamepad::getBindings() const noexcept {
    SDL_Gamepad *g = get();
    if (!valid(g)) {
        return {};
    }
    int count = 0;
    return detail::takeArray(SDL_GetGamepadBindings(g, &count), count,
                             [](SDL_GamepadBinding *binding) { return *binding; });
}

//! @details This tells only whether the mapping of the gamepad defines the axis; nothing more is known about the
//! device.
//!
//! @param axis The axis
//! @return true if the gamepad has the axis.
bool Gamepad::hasAxis(Gamepad::Axis axis) const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) && SDL_GamepadHasAxis(g, static_cast<SDL_GamepadAxis>(axis));
}

//! @details A stick ranges from -32768 (up or left) to 32767 (down or right). A trigger ranges from 0 (released) to
//! 32767 (fully pressed).
//!
//! @param axis The axis
//! @return The position, or 0 on failure. 0 is also a normal position, such as a centered stick.
std::int16_t Gamepad::getAxis(Gamepad::Axis axis) const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadAxis(g, static_cast<SDL_GamepadAxis>(axis)) : std::int16_t(0);
}

//! @details This tells only whether the mapping of the gamepad defines the button; nothing more is known about the
//! device.
//!
//! @param button The button
//! @return true if the gamepad has the button.
bool Gamepad::hasButton(Gamepad::Button button) const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) && SDL_GamepadHasButton(g, static_cast<SDL_GamepadButton>(button));
}

//! @details The state is that of the last gamepad update.
//!
//! @param button The button
//! @return true if the button is pressed, false if it is not or on failure.
bool Gamepad::getButton(Gamepad::Button button) const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) && SDL_GetGamepadButton(g, static_cast<SDL_GamepadButton>(button));
}

//! @details The label tells what is printed on the button, such as A or Cross, which depends on the type of gamepad.
//!
//! @param button The button
//! @return The label, or Gamepad::ButtonLabel::UNKNOWN on failure.
Gamepad::ButtonLabel Gamepad::getButtonLabel(Gamepad::Button button) const noexcept {
    SDL_Gamepad *g = get();
    return valid(g)
               ? static_cast<Gamepad::ButtonLabel>(SDL_GetGamepadButtonLabel(g, static_cast<SDL_GamepadButton>(button)))
               : Gamepad::ButtonLabel::UNKNOWN;
}

//! @details The name is that of the SF Symbols image for the button, on Apple platforms.
//!
//! @param button The button
//! @return The name, or an empty string if there is none or on failure.
std::string Gamepad::getAppleSFSymbolsNameForButton(Gamepad::Button button) const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) ? toString(SDL_GetGamepadAppleSFSymbolsNameForButton(g, static_cast<SDL_GamepadButton>(button)))
                    : std::string();
}

//! @details The name is that of the SF Symbols image for the axis, on Apple platforms.
//!
//! @param axis The axis
//! @return The name, or an empty string if there is none or on failure.
std::string Gamepad::getAppleSFSymbolsNameForAxis(Gamepad::Axis axis) const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) ? toString(SDL_GetGamepadAppleSFSymbolsNameForAxis(g, static_cast<SDL_GamepadAxis>(axis)))
                    : std::string();
}

//! @details Touchpads are numbered from 0 to this count minus 1.
//!
//! @return The number of touchpads, or 0 on failure.
int Gamepad::getNumTouchpads() const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetNumGamepadTouchpads(g) : 0;
}

//! @details Fingers are numbered from 0 to this count minus 1.
//!
//! @param touchpad The index of the touchpad
//! @return The number of fingers, or 0 on failure.
int Gamepad::getNumTouchpadFingers(int touchpad) const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetNumGamepadTouchpadFingers(g, touchpad) : 0;
}

//! @details Positions are normalized from 0 to 1, with the origin at the top left of the touchpad.
//!
//! @param touchpad The index of the touchpad
//! @param finger The index of the finger
//! @param down Receives whether the finger touches the touchpad, or nullptr
//! @param x,y Receive the position of the finger, or nullptr
//! @param pressure Receives the pressure of the finger, or nullptr
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Gamepad::getTouchpadFinger(int touchpad, int finger, bool *down, float *x, float *y,
                                float *pressure) const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) && SDL_GetGamepadTouchpadFinger(g, touchpad, finger, down, x, y, pressure);
}

//! @details Gamepad sensors are typically an accelerometer and a gyroscope.
//!
//! @param type The type of sensor
//! @return true if the gamepad has the sensor.
bool Gamepad::hasSensor(Sensor::Type type) const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) && SDL_GamepadHasSensor(g, static_cast<SDL_SensorType>(type));
}

//! @details A sensor reports data, through getSensorData and sensor events, only while it is on.
//!
//! @param type The type of sensor
//! @param enabled true to turn the reports on, false to turn them off
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Gamepad::setSensorEnabled(Sensor::Type type, bool enabled) noexcept {
    SDL_Gamepad *g = get();
    return valid(g) && SDL_SetGamepadSensorEnabled(g, static_cast<SDL_SensorType>(type), enabled);
}

//! @details A sensor reports data only while it is on (see setSensorEnabled).
//!
//! @param type The type of sensor
//! @return true if the reports are on.
bool Gamepad::isSensorEnabled(Sensor::Type type) const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) && SDL_GamepadSensorEnabled(g, static_cast<SDL_SensorType>(type));
}

//! @details The rate is the number of reports per second.
//!
//! @param type The type of sensor
//! @return The rate, in reports per second, or 0 if it is not available or on failure.
float Gamepad::getSensorDataRate(Sensor::Type type) const noexcept {
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadSensorDataRate(g, static_cast<SDL_SensorType>(type)) : 0.0f;
}

//! @details The number of values and their meaning depend on the type of sensor (see Sensor::Type). The values are
//! updated only while the sensor is on (see setSensorEnabled).
//!
//! @param type The type of sensor
//! @param data Receives the values
//! @param numValues The number of values that data can hold; not negative
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Gamepad::getSensorData(Sensor::Type type, float *data, int numValues) const noexcept {
    SDL_Gamepad *g = get();
    if (!valid(g)) {
        return false;
    }
    if (numValues < 0) {
        return SDL_InvalidParamError("num_values");
    }
    if (data == nullptr) {
        return SDL_InvalidParamError("data");
    }
    return SDL_GetGamepadSensorData(g, static_cast<SDL_SensorType>(type), data, numValues);
}

//! @details Each call replaces the previous rumble effect, and intensities of 0 stop it. Process events or call update
//! while it runs, so that its state is kept up to date.
//!
//! @param lowFrequency The intensity of the low-frequency (left) motor, from 0 to 0xFFFF
//! @param highFrequency The intensity of the high-frequency (right) motor, from 0 to 0xFFFF
//! @param duration The duration, in whole milliseconds. A negative duration fails; one longer than SDL can time is
//!                 shortened to the longest that it can.
//! @return true on success, false if the gamepad can't rumble or on failure; call SDL_GetError for the reason.
bool Gamepad::rumble(std::uint16_t lowFrequency, std::uint16_t highFrequency,
                     std::chrono::milliseconds duration) noexcept {
    SDL_Gamepad *g = get();
    std::uint32_t durationMs = 0;
    return valid(g) && detail::toMilliseconds(duration, "duration", durationMs) &&
           SDL_RumbleGamepad(g, lowFrequency, highFrequency, durationMs);
}

//! @details This rumbles the triggers only, not the whole controller (see rumble), and few controllers support it.
//! Each call replaces the previous trigger rumble effect, and intensities of 0 stop it. Process events or call update
//! while it runs, so that its state is kept up to date.
//!
//! @param left The intensity of the left trigger motor, from 0 to 0xFFFF
//! @param right The intensity of the right trigger motor, from 0 to 0xFFFF
//! @param duration The duration, in whole milliseconds. A negative duration fails; one longer than SDL can time is
//!                 shortened to the longest that it can.
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Gamepad::rumbleTriggers(std::uint16_t left, std::uint16_t right, std::chrono::milliseconds duration) noexcept {
    SDL_Gamepad *g = get();
    std::uint32_t durationMs = 0;
    return valid(g) && detail::toMilliseconds(duration, "duration", durationMs) &&
           SDL_RumbleGamepadTriggers(g, left, right, durationMs);
}

//! @details For an LED of a single color, the largest of the three values sets its brightness.
//!
//! @param red,green,blue The intensities of the red, green and blue LEDs
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Gamepad::setLED(std::uint8_t red, std::uint8_t green, std::uint8_t blue) noexcept {
    SDL_Gamepad *g = get();
    return valid(g) && SDL_SetGamepadLED(g, red, green, blue);
}

//! @details The packet's format depends on the device.
//!
//! @param data The packet; it may be nullptr only when size is 0
//! @param size The size of the packet, in bytes; not negative
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Gamepad::sendEffect(void const *data, int size) noexcept {
    SDL_Gamepad *g = get();
    if (!valid(g)) {
        return false;
    }
    if (size < 0) {
        return SDL_InvalidParamError("size");
    }
    if (data == nullptr && size > 0) {
        return SDL_InvalidParamError("data");
    }
    return SDL_SendGamepadEffect(g, data, size);
}

//! @details The gamepad subsystem must be initialized.
//!
//! @return true if at least one gamepad is attached.
bool Gamepad::hasAny() noexcept { return SDL_HasGamepad(); }

//! @details The gamepad subsystem must be initialized. An instance ID names a device while it stays connected; a
//! device that is connected again gets a new one.
//!
//! @return The instance IDs, or an empty vector if none is attached or on failure.
std::vector<SDL_JoystickID> Gamepad::getAll() noexcept {
    int count = 0;
    return detail::takeArray(SDL_GetGamepads(&count), count);
}

//! @details A joystick is a gamepad if a mapping for it is known. The gamepad subsystem must be initialized.
//!
//! @param id The instance ID of the joystick
//! @return true if the joystick can be opened as a gamepad.
bool Gamepad::isGamepad(SDL_JoystickID id) noexcept { return SDL_IsGamepad(id); }

//! @details The gamepad subsystem must be initialized; the gamepad need not be open.
//!
//! @param id The instance ID of the gamepad
//! @return The name, or an empty string on failure.
std::string Gamepad::getNameForID(SDL_JoystickID id) noexcept { return toString(SDL_GetGamepadNameForID(id)); }

//! @details The path depends on the system. The gamepad subsystem must be initialized; the gamepad need not be open.
//!
//! @param id The instance ID of the gamepad
//! @return The path, or an empty string on failure.
std::string Gamepad::getPathForID(SDL_JoystickID id) noexcept { return toString(SDL_GetGamepadPathForID(id)); }

//! @details The gamepad subsystem must be initialized; the gamepad need not be open.
//!
//! @param id The instance ID of the gamepad
//! @return The player index, or -1 if it is not set or not available.
int Gamepad::getPlayerIndexForID(SDL_JoystickID id) noexcept { return SDL_GetGamepadPlayerIndexForID(id); }

//! @details The GUID identifies the kind of device; Joystick::getGUIDInfo decodes it. The gamepad subsystem must be
//! initialized; the gamepad need not be open.
//!
//! @param id The instance ID of the gamepad
//! @return The GUID, or an all-zero GUID on failure.
SDL_GUID Gamepad::getGUIDForID(SDL_JoystickID id) noexcept { return SDL_GetGamepadGUIDForID(id); }

//! @details The gamepad subsystem must be initialized; the gamepad need not be open.
//!
//! @param id The instance ID of the gamepad
//! @return The vendor ID, or 0 if it is not available.
std::uint16_t Gamepad::getVendorForID(SDL_JoystickID id) noexcept { return SDL_GetGamepadVendorForID(id); }

//! @details The gamepad subsystem must be initialized; the gamepad need not be open.
//!
//! @param id The instance ID of the gamepad
//! @return The product ID, or 0 if it is not available.
std::uint16_t Gamepad::getProductForID(SDL_JoystickID id) noexcept { return SDL_GetGamepadProductForID(id); }

//! @details The gamepad subsystem must be initialized; the gamepad need not be open.
//!
//! @param id The instance ID of the gamepad
//! @return The product version, or 0 if it is not available.
std::uint16_t Gamepad::getProductVersionForID(SDL_JoystickID id) noexcept {
    return SDL_GetGamepadProductVersionForID(id);
}

//! @details A mapping can set the type; getRealTypeForID ignores that. The gamepad subsystem must be initialized; the
//! gamepad need not be open.
//!
//! @param id The instance ID of the gamepad
//! @return The type, or Gamepad::Type::UNKNOWN on failure.
Gamepad::Type Gamepad::getTypeForID(SDL_JoystickID id) noexcept {
    return static_cast<Gamepad::Type>(SDL_GetGamepadTypeForID(id));
}

//! @details This is the type the device itself reports, even if its mapping sets another. The gamepad subsystem must
//! be initialized; the gamepad need not be open.
//!
//! @param id The instance ID of the gamepad
//! @return The type, or Gamepad::Type::UNKNOWN on failure.
Gamepad::Type Gamepad::getRealTypeForID(SDL_JoystickID id) noexcept {
    return static_cast<Gamepad::Type>(SDL_GetRealGamepadTypeForID(id));
}

//! @details The mapping is in the format that addMapping takes. The gamepad subsystem must be initialized; the gamepad
//! need not be open.
//!
//! @param id The instance ID of the gamepad
//! @return The mapping, or an empty string if there is none or on failure.
std::string Gamepad::getMappingForID(SDL_JoystickID id) noexcept {
    return detail::takeString(SDL_GetGamepadMappingForID(id));
}

//! @details While gamepad events are on, the event loop updates the gamepads. While they are off, call update before
//! reading the state of a gamepad. The gamepad subsystem must be initialized.
//!
//! @param enabled true to turn gamepad events on, false to turn them off
void Gamepad::setEventsEnabled(bool enabled) noexcept { SDL_SetGamepadEventsEnabled(enabled); }

//! @details While gamepad events are off, call update before reading the state of a gamepad. The gamepad subsystem
//! must be initialized.
//!
//! @return true if gamepad events are on.
bool Gamepad::eventsEnabled() noexcept { return SDL_GamepadEventsEnabled(); }

//! @details The event loop does this while gamepad events are on. Call it when they are off, before reading the state
//! of a gamepad. The gamepad subsystem must be initialized.
void Gamepad::update() noexcept { SDL_UpdateGamepads(); }

//! @details The name is in the form that mappings use; getStringForType gives it.
//!
//! @param str The name of the type
//! @return The type, or Gamepad::Type::UNKNOWN if the name is not recognized.
Gamepad::Type Gamepad::getTypeFromString(char const *str) noexcept {
    return static_cast<Gamepad::Type>(SDL_GetGamepadTypeFromString(str));
}

//! @details The name is in the form that mappings use.
//!
//! @param type The type
//! @return The name, or an empty string if the type is not valid.
std::string Gamepad::getStringForType(Gamepad::Type type) noexcept {
    return toString(SDL_GetGamepadStringForType(static_cast<SDL_GamepadType>(type)));
}

//! @details The name is in the form that mappings use, such as "leftx"; getStringForAxis gives it.
//!
//! @param str The name of the axis
//! @return The axis, or Gamepad::Axis::INVALID if the name is not recognized.
Gamepad::Axis Gamepad::getAxisFromString(char const *str) noexcept {
    return static_cast<Gamepad::Axis>(SDL_GetGamepadAxisFromString(str));
}

//! @details The name is in the form that mappings use, such as "leftx".
//!
//! @param axis The axis
//! @return The name, or an empty string if the axis is not valid.
std::string Gamepad::getStringForAxis(Gamepad::Axis axis) noexcept {
    return toString(SDL_GetGamepadStringForAxis(static_cast<SDL_GamepadAxis>(axis)));
}

//! @details The name is in the form that mappings use, such as "dpup"; getStringForButton gives it.
//!
//! @param str The name of the button
//! @return The button, or Gamepad::Button::INVALID if the name is not recognized.
Gamepad::Button Gamepad::getButtonFromString(char const *str) noexcept {
    return static_cast<Gamepad::Button>(SDL_GetGamepadButtonFromString(str));
}

//! @details The name is in the form that mappings use, such as "dpup".
//!
//! @param button The button
//! @return The name, or an empty string if the button is not valid.
std::string Gamepad::getStringForButton(Gamepad::Button button) noexcept {
    return toString(SDL_GetGamepadStringForButton(static_cast<SDL_GamepadButton>(button)));
}

//! @details The label tells what is printed on the button, such as A or Cross, on gamepads of that type. No gamepad
//! needs to be open.
//!
//! @param type The type of gamepad
//! @param button The button
//! @return The label, or Gamepad::ButtonLabel::UNKNOWN if it is not known.
Gamepad::ButtonLabel Gamepad::getButtonLabelForType(Gamepad::Type type, Gamepad::Button button) noexcept {
    return static_cast<Gamepad::ButtonLabel>(
        SDL_GetGamepadButtonLabelForType(static_cast<SDL_GamepadType>(type), static_cast<SDL_GamepadButton>(button)));
}

//! @details A mapping has the form "GUID,name,mapping": the GUID of the device as a string, a name for it, and a list
//! of the gamepad's controls with the joystick's button (bX), axis (aX) or hat (hX.Y) for each. A mapping replaces
//! the one for the same GUID. If a device with that GUID is connected, a gamepad-added event is sent. The gamepad
//! subsystem must be initialized.
//!
//! @param mapping The mapping
//! @return 1 if a mapping was added, 0 if an existing one was replaced, or -1 on failure; call SDL_GetError for the
//!         reason.
int Gamepad::addMapping(char const *mapping) noexcept {
    if (mapping == nullptr) {
        SDL_InvalidParamError("mappingString");
        return -1;
    }
    return SDL_AddGamepadMapping(mapping);
}

//! @details The file has one mapping per line, as addMapping takes them. Only the lines that name the current platform
//! (a "platform:" field) are used; a mapping replaces the one for the same GUID. The gamepad subsystem must be
//! initialized.
//!
//! @param file The path of the file
//! @return The number of mappings added, not counting the ones that replaced existing mappings, or -1 on failure; call
//!         SDL_GetError for the reason.
int Gamepad::addMappingsFromFile(char const *file) noexcept {
    if (file == nullptr || *file == '\0') {
        SDL_InvalidParamError("file");
        return -1;
    }
    return SDL_AddGamepadMappingsFromFile(file);
}

//! @details The stream holds the mappings as a file would (see addMappingsFromFile). The gamepad subsystem must be
//! initialized.
//!
//! @param src The stream, which must be seekable. It is read to its end and left open.
//! @return The number of mappings added, not counting the ones that replaced existing mappings, or -1 on failure; call
//!         SDL_GetError for the reason.
int Gamepad::addMappingsFromIO(std::istream &src) noexcept {
    detail::IOHandle io = detail::openInput(src);
    if (!io) {
        return -1;
    }
    return SDL_AddGamepadMappingsFromIO(io.get(), false);
}

//! @details The mappings added by the application are dropped, and the built-in mappings and those from the hints and
//! the environment are loaded again. Gamepad events are sent for the devices whose mappings change. The gamepad
//! subsystem must be initialized.
//!
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Gamepad::reloadMappings() noexcept { return SDL_ReloadGamepadMappings(); }

//! @details The mappings are in the format that addMapping takes. The gamepad subsystem must be initialized.
//!
//! @return The mappings, or an empty vector on failure.
std::vector<std::string> Gamepad::getMappings() noexcept {
    int count = 0;
    return detail::takeStrings(SDL_GetGamepadMappings(&count), count);
}

//! @details The mapping is in the format that addMapping takes. The gamepad subsystem must be initialized.
//!
//! @param guid The GUID of the device
//! @return The mapping, or an empty string if there is none or on failure.
std::string Gamepad::getMappingForGUID(SDL_GUID guid) noexcept {
    return detail::takeString(SDL_GetGamepadMappingForGUID(guid));
}

//! @details The mapping is stored for the GUID of the joystick, so it applies to every device of that kind. The gamepad
//! subsystem must be initialized.
//!
//! @param id The instance ID of the joystick
//! @param mapping The mapping, as addMapping takes it, or nullptr to clear it (a placeholder mapping is then set)
//! @return true on success, false on failure, for example for an unknown instance ID; call SDL_GetError for the
//!         reason.
bool Gamepad::setMapping(SDL_JoystickID id, char const *mapping) noexcept {
    if (isZero(SDL_GetJoystickGUIDForID(id))) {
        return SDL_InvalidParamError("instance_id");
    }
    return SDL_SetGamepadMapping(id, mapping);
}

} // namespace Sdlx
