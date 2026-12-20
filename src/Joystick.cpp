#include "Joystick.h"

#include "Durations.h"
#include "Lifetime.h"
#include "Take.h"

#include <chrono>
#include <cstdint>
#include <utility>

namespace Sdlx {

namespace {

std::string toString(char const *text) { return text != nullptr ? std::string(text) : std::string(); }

// SDL checks the index only against the count, never for a negative value.
bool badIndex(int index, int count, char const *what) {
    if (index < 0) {
        SDL_SetError("Joystick only has %d %s", count, what);
        return true;
    }
    return false;
}

} // namespace

//! @details Waits while another thread holds the lock. A thread that already holds it locks again at once; each Lock
//! then unlocks once.
Joystick::Lock::Lock() noexcept { SDL_LockJoysticks(); }

//! @details Other threads can use the joysticks again once every Lock on this thread has ended.
Joystick::Lock::~Lock() { SDL_UnlockJoysticks(); }

void Joystick::take(SDL_Joystick *joystick, bool owns, detail::SubsystemHold hold) noexcept {
    if (joystick == nullptr) {
        return;
    }
    std::shared_ptr<detail::ObjectState> state = detail::getObjectState(SDL_GetJoystickProperties(joystick));
    if (!state) {
        if (owns) {
            SDL_CloseJoystick(joystick);
        }
        return; // hold is dropped after the close
    }
    joystick_ = joystick;
    owns_ = owns;
    state_ = std::move(state);
    hold_ = std::move(hold);
}

//! @details The Joystick takes over one reference to the joystick, as SDL_OpenJoystick returns it, and closes that
//! reference when it is destroyed. It keeps the joystick subsystem initialized while it owns the reference. With
//! nullptr, the Joystick is empty.
//!
//! On failure, for example when the joystick subsystem cannot be initialized, the reference is closed and the Joystick
//! is empty; call SDL_GetError for the reason.
//!
//! @param joystick The joystick, or nullptr for an empty Joystick
//! @warning   Never give a reference that another Joystick already owns; it would be closed twice.
Joystick::Joystick(SDL_Joystick *joystick) noexcept {
    if (joystick == nullptr) {
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_JOYSTICK);
    if (!hold) {
        SDL_CloseJoystick(joystick);
        return;
    }
    take(joystick, true, std::move(hold));
}

//! @details The joystick subsystem is initialized if it isn't already, and stays initialized while the result exists.
//! If the joystick is already open, the result refers to the same joystick with another reference of its own.
//!
//! @param id The instance ID of the joystick, as getAll returns it
//! @return The open joystick, or an empty Joystick on failure, for example when the joystick is not connected; call
//!         SDL_GetError for the reason.
Joystick Joystick::open(SDL_JoystickID id) noexcept {
    detail::SubsystemHold hold(SDL_INIT_JOYSTICK);
    if (!hold) {
        return Joystick();
    }
    SDL_Joystick *raw = SDL_OpenJoystick(id);
    if (raw == nullptr) {
        return Joystick();
    }
    Joystick result;
    result.take(raw, true, std::move(hold));
    return result;
}

//! @details Use it to call Joystick functions on a joystick that something else keeps open. The result never closes
//! the joystick and does not keep the joystick subsystem initialized. It becomes empty when the joystick is closed.
//!
//! @param joystick The joystick, or nullptr for an empty Joystick
//! @return The borrowed Joystick, or an empty Joystick on failure.
Joystick Joystick::borrow(SDL_Joystick *joystick) noexcept {
    Joystick result;
    result.take(joystick, false, detail::SubsystemHold());
    return result;
}

//! @details The result is borrowed, as from borrow: it never closes the joystick, and becomes empty when the joystick
//! is closed.
//!
//! @param id The instance ID of the joystick
//! @return The borrowed Joystick, or an empty Joystick if no open joystick has that ID.
Joystick Joystick::fromID(SDL_JoystickID id) noexcept { return borrow(SDL_GetJoystickFromID(id)); }

//! @details The result is borrowed, as from borrow: it never closes the joystick, and becomes empty when the joystick
//! is closed.
//!
//! @param playerIndex The player index
//! @return The borrowed Joystick, or an empty Joystick if no open joystick has that player index.
Joystick Joystick::fromPlayerIndex(int playerIndex) noexcept {
    return borrow(SDL_GetJoystickFromPlayerIndex(playerIndex));
}

//! @details An owning Joystick closes its reference; the joystick itself is closed with its last reference. A borrowed
//! Joystick closes nothing.
Joystick::~Joystick() { destroy(); }

//! @details The new Joystick takes over the joystick of other, owned or borrowed as it was, and other is left empty.
//!
//! @param other The Joystick to move from
Joystick::Joystick(Joystick &&other) noexcept
    : joystick_(std::exchange(other.joystick_, nullptr)), owns_(std::exchange(other.owns_, false)),
      state_(std::move(other.state_)), hold_(std::move(other.hold_)) {}

//! @details This Joystick closes the reference it owned, if any, then takes over the joystick of other, owned or
//! borrowed as it was. other is left empty.
//!
//! @param other The Joystick to move from
//! @return This Joystick.
Joystick &Joystick::operator=(Joystick &&other) noexcept {
    if (this != &other) {
        destroy();
        joystick_ = std::exchange(other.joystick_, nullptr);
        owns_ = std::exchange(other.owns_, false);
        state_ = std::move(other.state_);
        hold_ = std::move(other.hold_);
    }
    return *this;
}

void Joystick::destroy() noexcept {
    SDL_Joystick *raw = get();
    if (owns_ && raw != nullptr) {
        SDL_CloseJoystick(raw);
    }
    joystick_ = nullptr;
    owns_ = false;
    state_.reset();
    hold_.reset(); // Last: it may quit the subsystem
}

//! @details Use the pointer with SDL functions that Joystick doesn't provide. It is nullptr for an empty Joystick (see
//! operator bool).
//!
//! @return The joystick, or nullptr if the Joystick is empty.
//! @note   Do not call SDL_CloseJoystick on the returned pointer.
SDL_Joystick *Joystick::get() const noexcept { return (state_ && state_->alive()) ? joystick_ : nullptr; }

//! @details The Joystick is left empty. If it owned a reference, the caller becomes responsible for closing it with
//! SDL_CloseJoystick.
//!
//! @return The joystick, or nullptr if the Joystick is empty.
//! @warning   The Joystick no longer keeps the joystick subsystem initialized. If nothing else does, the subsystem
//!            quits at once and closes the joystick, so keep a Subsystem or another owning Joystick.
SDL_Joystick *Joystick::release() noexcept {
    SDL_Joystick *raw = get();
    joystick_ = nullptr;
    owns_ = false;
    state_.reset();
    hold_.reset();
    return raw;
}

//! @details The Joystick closes the reference it owned, if any, and then takes over the new one, as the constructor
//! that takes an SDL_Joystick does. If the Joystick already owns the given joystick, nothing changes. With nullptr, the
//! Joystick is left empty.
//!
//! @param joystick The new joystick, as SDL_OpenJoystick returns it, or nullptr to become empty
//! @warning   Don't give the joystick this Joystick owns with a new reference of its own (from SDL_OpenJoystick);
//!            that reference is never closed.
void Joystick::reset(SDL_Joystick *joystick) noexcept {
    // Closing first would release this Joystick's only reference and leave it adopting a freed pointer.
    if (joystick != nullptr && owns_ && joystick == get()) {
        return;
    }
    destroy();
    if (joystick == nullptr) {
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_JOYSTICK);
    if (!hold) {
        SDL_CloseJoystick(joystick);
        return;
    }
    take(joystick, true, std::move(hold));
}

//! @details Each Joystick takes over the joystick of the other, owned or borrowed as it was. No joystick is closed.
//!
//! @param other The Joystick to exchange with
void Joystick::swap(Joystick &other) noexcept {
    std::swap(joystick_, other.joystick_);
    std::swap(owns_, other.owns_);
    state_.swap(other.state_);
    hold_.swap(other.hold_);
}

//! @details The joystick subsystem must be initialized.
//!
//! @return true if at least one joystick is attached.
bool Joystick::hasAny() noexcept { return SDL_HasJoystick(); }

//! @details The joystick subsystem must be initialized. An instance ID names a device while it stays connected; a
//! device that is connected again gets a new one.
//!
//! @return The instance IDs, or an empty vector if none is attached or on failure.
std::vector<SDL_JoystickID> Joystick::getAll() noexcept {
    int count = 0;
    return detail::takeArray(SDL_GetJoysticks(&count), count);
}

//! @details The joystick subsystem must be initialized; the joystick need not be open.
//!
//! @param id The instance ID of the joystick
//! @return The name, or an empty string on failure.
std::string Joystick::getNameForID(SDL_JoystickID id) noexcept { return toString(SDL_GetJoystickNameForID(id)); }

//! @details The path depends on the system. The joystick subsystem must be initialized; the joystick need not be open.
//!
//! @param id The instance ID of the joystick
//! @return The path, or an empty string on failure.
std::string Joystick::getPathForID(SDL_JoystickID id) noexcept { return toString(SDL_GetJoystickPathForID(id)); }

//! @details The joystick subsystem must be initialized; the joystick need not be open.
//!
//! @param id The instance ID of the joystick
//! @return The player index, or -1 if it is not set or not available.
int Joystick::getPlayerIndexForID(SDL_JoystickID id) noexcept { return SDL_GetJoystickPlayerIndexForID(id); }

//! @details The GUID identifies the kind of device; getGUIDInfo decodes it. The joystick subsystem must be initialized;
//! the joystick need not be open.
//!
//! @param id The instance ID of the joystick
//! @return The GUID, or an all-zero GUID on failure.
SDL_GUID Joystick::getGUIDForID(SDL_JoystickID id) noexcept { return SDL_GetJoystickGUIDForID(id); }

//! @details The joystick subsystem must be initialized; the joystick need not be open.
//!
//! @param id The instance ID of the joystick
//! @return The vendor ID, or 0 if it is not available.
std::uint16_t Joystick::getVendorForID(SDL_JoystickID id) noexcept { return SDL_GetJoystickVendorForID(id); }

//! @details The joystick subsystem must be initialized; the joystick need not be open.
//!
//! @param id The instance ID of the joystick
//! @return The product ID, or 0 if it is not available.
std::uint16_t Joystick::getProductForID(SDL_JoystickID id) noexcept { return SDL_GetJoystickProductForID(id); }

//! @details The joystick subsystem must be initialized; the joystick need not be open.
//!
//! @param id The instance ID of the joystick
//! @return The product version, or 0 if it is not available.
std::uint16_t Joystick::getProductVersionForID(SDL_JoystickID id) noexcept {
    return SDL_GetJoystickProductVersionForID(id);
}

//! @details The joystick subsystem must be initialized; the joystick need not be open.
//!
//! @param id The instance ID of the joystick
//! @return The type, or Joystick::Type::UNKNOWN on failure.
Joystick::Type Joystick::getTypeForID(SDL_JoystickID id) noexcept {
    return static_cast<Joystick::Type>(SDL_GetJoystickTypeForID(id));
}

//! @details A virtual joystick is one that a program attached, such as with VirtualJoystick. The joystick subsystem
//! must be initialized.
//!
//! @param id The instance ID of the joystick
//! @return true if the joystick is virtual.
bool Joystick::isVirtual(SDL_JoystickID id) noexcept { return SDL_IsJoystickVirtual(id); }

//! @details Each value the GUID doesn't contain is set to 0. No joystick needs to be open.
//!
//! @param guid The GUID, from getGUID or getGUIDForID
//! @param vendor Receives the USB vendor ID, or nullptr
//! @param product Receives the USB product ID, or nullptr
//! @param version Receives the product version, or nullptr
//! @param crc16 Receives a CRC that tells apart products with the same vendor and product IDs, or nullptr
void Joystick::getGUIDInfo(SDL_GUID guid, std::uint16_t *vendor, std::uint16_t *product, std::uint16_t *version,
                           std::uint16_t *crc16) noexcept {
    SDL_GetJoystickGUIDInfo(guid, vendor, product, version, crc16);
}

//! @details While joystick events are on, the event loop updates the joysticks. While they are off, call update before
//! reading the state of a joystick.
//!
//! @param enabled true to turn joystick events on, false to turn them off
void Joystick::setEventsEnabled(bool enabled) noexcept { SDL_SetJoystickEventsEnabled(enabled); }

//! @details While joystick events are off, call update before reading the state of a joystick.
//!
//! @return true if joystick events are on.
bool Joystick::eventsEnabled() noexcept { return SDL_JoystickEventsEnabled(); }

//! @details The event loop does this while joystick events are on. Call it when they are off, before reading the state
//! of a joystick.
void Joystick::update() noexcept { SDL_UpdateJoysticks(); }

//! @details The properties belong to the joystick and tell its capabilities (the SDL_PROP_JOYSTICK_CAP_* names). The
//! result is borrowed: it doesn't destroy them, and they are destroyed when the joystick is closed.
//!
//! @return The properties, or an empty Properties if the Joystick is empty.
Properties Joystick::getProperties() const noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        SDL_InvalidParamError("joystick");
        return Properties();
    }
    return Properties::borrow(SDL_GetJoystickProperties(j));
}

//! @details The name depends on the system and the device.
//!
//! @return The name, or an empty string on failure.
std::string Joystick::getName() const noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        SDL_InvalidParamError("joystick");
        return std::string();
    }
    return toString(SDL_GetJoystickName(j));
}

//! @details The path depends on the system.
//!
//! @return The path, or an empty string on failure.
std::string Joystick::getPath() const noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        SDL_InvalidParamError("joystick");
        return std::string();
    }
    return toString(SDL_GetJoystickPath(j));
}

//! @details Many devices report no serial number.
//!
//! @return The serial number, or an empty string if there is none or on failure.
std::string Joystick::getSerial() const noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        SDL_InvalidParamError("joystick");
        return std::string();
    }
    return toString(SDL_GetJoystickSerial(j));
}

//! @details For an XInput controller, this is its XInput user index. Many joysticks can't supply one.
//!
//! @return The player index, or -1 if it is not set or on failure.
int Joystick::getPlayerIndex() const noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        SDL_InvalidParamError("joystick");
        return -1;
    }
    return SDL_GetJoystickPlayerIndex(j);
}

//! @details A joystick with player LEDs shows the index on them.
//!
//! @param playerIndex The player index, or -1 to clear it and turn off the player LEDs
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Joystick::setPlayerIndex(int playerIndex) noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_SetJoystickPlayerIndex(j, playerIndex);
}

//! @details The GUID identifies the kind of device; getGUIDInfo decodes it.
//!
//! @return The GUID, or an all-zero GUID on failure.
SDL_GUID Joystick::getGUID() const noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        SDL_InvalidParamError("joystick");
        return SDL_GUID{};
    }
    return SDL_GetJoystickGUID(j);
}

//! @details Not every device reports one.
//!
//! @return The vendor ID, or 0 if it is not available.
std::uint16_t Joystick::getVendor() const noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        SDL_InvalidParamError("joystick");
        return 0;
    }
    return SDL_GetJoystickVendor(j);
}

//! @details Not every device reports one.
//!
//! @return The product ID, or 0 if it is not available.
std::uint16_t Joystick::getProduct() const noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        SDL_InvalidParamError("joystick");
        return 0;
    }
    return SDL_GetJoystickProduct(j);
}

//! @details Not every device reports one.
//!
//! @return The product version, or 0 if it is not available.
std::uint16_t Joystick::getProductVersion() const noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        SDL_InvalidParamError("joystick");
        return 0;
    }
    return SDL_GetJoystickProductVersion(j);
}

//! @details Not every device reports one.
//!
//! @return The firmware version, or 0 if it is not available.
std::uint16_t Joystick::getFirmwareVersion() const noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        SDL_InvalidParamError("joystick");
        return 0;
    }
    return SDL_GetJoystickFirmwareVersion(j);
}

//! @details The type tells what kind of controller the joystick is, such as a gamepad, a wheel or a flight stick.
//!
//! @return The type, or Joystick::Type::UNKNOWN on failure.
Joystick::Type Joystick::getType() const noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        SDL_InvalidParamError("joystick");
        return Joystick::Type::UNKNOWN;
    }
    return static_cast<Joystick::Type>(SDL_GetJoystickType(j));
}

//! @details An unplugged joystick stays open, and the Joystick stays usable, but this returns false.
//!
//! @return true if the joystick is connected, false if it is not or on failure.
bool Joystick::isConnected() const noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_JoystickConnected(j);
}

//! @details The instance ID names the device while it stays connected, in getAll, open, fromID and the joystick
//! events.
//!
//! @return The instance ID, or 0 on failure.
SDL_JoystickID Joystick::getID() const noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        SDL_InvalidParamError("joystick");
        return 0;
    }
    return SDL_GetJoystickID(j);
}

//! @details Axes are numbered from 0 to this count minus 1.
//!
//! @return The number of axes, or 0 on failure.
int Joystick::getNumAxes() const noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        SDL_InvalidParamError("joystick");
        return 0;
    }
    return SDL_GetNumJoystickAxes(j);
}

//! @details Trackballs are numbered from 0 to this count minus 1. Most joysticks have none.
//!
//! @return The number of trackballs, or 0 on failure.
int Joystick::getNumBalls() const noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        SDL_InvalidParamError("joystick");
        return 0;
    }
    return SDL_GetNumJoystickBalls(j);
}

//! @details Hats are numbered from 0 to this count minus 1.
//!
//! @return The number of hats, or 0 on failure.
int Joystick::getNumHats() const noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        SDL_InvalidParamError("joystick");
        return 0;
    }
    return SDL_GetNumJoystickHats(j);
}

//! @details Buttons are numbered from 0 to this count minus 1.
//!
//! @return The number of buttons, or 0 on failure.
int Joystick::getNumButtons() const noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        SDL_InvalidParamError("joystick");
        return 0;
    }
    return SDL_GetNumJoystickButtons(j);
}

//! @details The position ranges from -32768 to 32767. Which part of the device an axis belongs to depends on the
//! device; Gamepad gives the axes standard names. The value may jitter, so allow a small tolerance.
//!
//! @param axis The index of the axis, from 0 to getNumAxes minus 1
//! @return The position, or 0 on failure.
std::int16_t Joystick::getAxis(int axis) const noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        SDL_InvalidParamError("joystick");
        return 0;
    }
    if (badIndex(axis, getNumAxes(), "axes")) {
        return 0;
    }
    return SDL_GetJoystickAxis(j, axis);
}

//! @details The position ranges from -32768 to 32767. Not every axis reports one.
//!
//! @param axis The index of the axis, from 0 to getNumAxes minus 1
//! @param state Receives the initial position, or nullptr
//! @return true if the axis has an initial position, false if it has none or on failure.
bool Joystick::getAxisInitialState(int axis, std::int16_t *state) const noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        return SDL_InvalidParamError("joystick");
    }
    if (badIndex(axis, getNumAxes(), "axes")) {
        return false;
    }
    return SDL_GetJoystickAxisInitialState(j, axis, state);
}

//! @details A trackball reports only relative motion. Each call returns the motion since the previous call, and starts
//! counting again from 0.
//!
//! @param ball The index of the trackball, from 0 to getNumBalls minus 1
//! @param dx,dy Receive the motion on the x and y axes, or nullptr
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Joystick::getBall(int ball, int *dx, int *dy) noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        return SDL_InvalidParamError("joystick");
    }
    if (badIndex(ball, getNumBalls(), "balls")) {
        return false;
    }
    return SDL_GetJoystickBall(j, ball, dx, dy);
}

//! @details The position is one of the Joystick::Hat values, such as Joystick::Hat::UP or Joystick::Hat::RIGHT_DOWN.
//!
//! @param hat The index of the hat, from 0 to getNumHats minus 1
//! @return The position, or Joystick::Hat::CENTERED on failure.
Joystick::Hat Joystick::getHat(int hat) const noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        SDL_InvalidParamError("joystick");
        return Hat::CENTERED;
    }
    if (badIndex(hat, getNumHats(), "hats")) {
        return Hat::CENTERED;
    }
    return static_cast<Joystick::Hat>(SDL_GetJoystickHat(j, hat));
}

//! @details The state is that of the last joystick update.
//!
//! @param button The index of the button, from 0 to getNumButtons minus 1
//! @return true if the button is pressed, false if it is not or on failure.
bool Joystick::getButton(int button) const noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        return SDL_InvalidParamError("joystick");
    }
    if (badIndex(button, getNumButtons(), "buttons")) {
        return false;
    }
    return SDL_GetJoystickButton(j, button);
}

//! @details Each call replaces the previous rumble effect, and intensities of 0 stop it. Process events or call update
//! while it runs, so that its state is kept up to date.
//!
//! @param lowFrequency The intensity of the low-frequency (left) motor, from 0 to 0xFFFF
//! @param highFrequency The intensity of the high-frequency (right) motor, from 0 to 0xFFFF
//! @param duration The duration, in whole milliseconds. A negative duration fails; one longer than SDL can time is
//!                 shortened to the longest that it can.
//! @return true on success, false if the joystick can't rumble or on failure; call SDL_GetError for the reason.
bool Joystick::rumble(std::uint16_t lowFrequency, std::uint16_t highFrequency,
                      std::chrono::milliseconds duration) noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        return SDL_InvalidParamError("joystick");
    }
    std::uint32_t durationMs = 0;
    if (!detail::toMilliseconds(duration, "duration", durationMs)) {
        return false;
    }
    return SDL_RumbleJoystick(j, lowFrequency, highFrequency, durationMs);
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
bool Joystick::rumbleTriggers(std::uint16_t left, std::uint16_t right, std::chrono::milliseconds duration) noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        return SDL_InvalidParamError("joystick");
    }
    std::uint32_t durationMs = 0;
    if (!detail::toMilliseconds(duration, "duration", durationMs)) {
        return false;
    }
    return SDL_RumbleJoystickTriggers(j, left, right, durationMs);
}

//! @details For an LED of a single color, the largest of the three values sets its brightness.
//!
//! @param red,green,blue The intensities of the red, green and blue LEDs
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Joystick::setLED(std::uint8_t red, std::uint8_t green, std::uint8_t blue) noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_SetJoystickLED(j, red, green, blue);
}

//! @details The packet's format depends on the device.
//!
//! @param data The packet; it may be nullptr only when size is 0
//! @param size The size of the packet, in bytes; not negative
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Joystick::sendEffect(void const *data, int size) noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        return SDL_InvalidParamError("joystick");
    }
    if (size < 0) {
        return SDL_InvalidParamError("size");
    }
    if (data == nullptr && size > 0) {
        return SDL_InvalidParamError("data");
    }
    return SDL_SendJoystickEffect(j, data, size);
}

//! @details The state tells whether the joystick is wired or wireless, if that is known.
//!
//! @return The connection state, or Joystick::ConnectionState::INVALID on failure.
Joystick::ConnectionState Joystick::getConnectionState() const noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        SDL_InvalidParamError("joystick");
        return Joystick::ConnectionState::INVALID;
    }
    return static_cast<Joystick::ConnectionState>(SDL_GetJoystickConnectionState(j));
}

//! @details The values are the device's own estimates; a failing battery can run out sooner than they say.
//!
//! @param percent Receives the charge left, from 0 to 100, or -1 if it is unknown or on failure; or nullptr
//! @return The battery state, or PowerState::ERROR_STATE on failure.
PowerState Joystick::getPowerInfo(int *percent) const noexcept {
    SDL_Joystick *j = get();
    if (j == nullptr) {
        SDL_InvalidParamError("joystick");
        if (percent != nullptr) {
            *percent = -1;
        }
        return PowerState::ERROR_STATE;
    }
    return static_cast<PowerState>(SDL_GetJoystickPowerInfo(j, percent));
}

} // namespace Sdlx
