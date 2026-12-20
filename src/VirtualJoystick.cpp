#include "VirtualJoystick.h"

#include "Callbacks.h"
#include "Durations.h"
#include "Lifetime.h"

#include <chrono>
#include <cstdint>
#include <new>
#include <utility>

namespace Sdlx {

namespace {

using Callbacks = VirtualJoystick::Callbacks;

void s_update(void *userdata) noexcept {
    std::shared_ptr<void> record = detail::findCallback(userdata);
    if (record) {
        auto const &fn = static_cast<Callbacks *>(record.get())->update;
        if (fn) {
            fn();
        }
    }
}

void s_setPlayerIndex(void *userdata, int playerIndex) noexcept {
    std::shared_ptr<void> record = detail::findCallback(userdata);
    if (record) {
        auto const &fn = static_cast<Callbacks *>(record.get())->setPlayerIndex;
        if (fn) {
            fn(playerIndex);
        }
    }
}

bool s_rumble(void *userdata, std::uint16_t low, std::uint16_t high) noexcept {
    std::shared_ptr<void> record = detail::findCallback(userdata);
    if (record) {
        auto const &fn = static_cast<Callbacks *>(record.get())->rumble;
        if (fn) {
            return fn(low, high);
        }
    }
    return false;
}

bool s_rumbleTriggers(void *userdata, std::uint16_t left, std::uint16_t right) noexcept {
    std::shared_ptr<void> record = detail::findCallback(userdata);
    if (record) {
        auto const &fn = static_cast<Callbacks *>(record.get())->rumbleTriggers;
        if (fn) {
            return fn(left, right);
        }
    }
    return false;
}

bool s_setLED(void *userdata, std::uint8_t red, std::uint8_t green, std::uint8_t blue) noexcept {
    std::shared_ptr<void> record = detail::findCallback(userdata);
    if (record) {
        auto const &fn = static_cast<Callbacks *>(record.get())->setLED;
        if (fn) {
            return fn(red, green, blue);
        }
    }
    return false;
}

bool s_sendEffect(void *userdata, void const *data, int size) noexcept {
    std::shared_ptr<void> record = detail::findCallback(userdata);
    if (record) {
        auto const &fn = static_cast<Callbacks *>(record.get())->sendEffect;
        if (fn) {
            return fn(data, size);
        }
    }
    return false;
}

bool s_setSensorsEnabled(void *userdata, bool enabled) noexcept {
    std::shared_ptr<void> record = detail::findCallback(userdata);
    if (record) {
        auto const &fn = static_cast<Callbacks *>(record.get())->setSensorsEnabled;
        if (fn) {
            return fn(enabled);
        }
    }
    return false;
}

void s_cleanup(void *userdata) noexcept { (void)detail::unregisterCallback(userdata); }

} // namespace

//! @details The device is attached as desc describes it, and opened, so that it can be fed with input at once. The
//! joystick subsystem is initialized if it isn't already, and stays initialized while the device is attached.
//!
//! The callbacks come only from callbacks: the version, function and userdata fields of desc are ignored, and the
//! version is set for you.
//!
//! On failure, the VirtualJoystick is empty and no device is attached; call SDL_GetError for the reason.
//!
//! @param desc The description of the device: its type, name, and numbers of axes, buttons, hats, trackballs,
//!             touchpads and sensors
//! @param callbacks The functions that handle the requests made of the device (see Callbacks)
VirtualJoystick::VirtualJoystick(SDL_VirtualJoystickDesc const &desc, Callbacks callbacks) noexcept {
    detail::SubsystemHold hold{SDL_INIT_JOYSTICK};
    if (!hold) {
        return;
    }
    SDL_VirtualJoystickDesc copy = desc;
    copy.version = sizeof(SDL_VirtualJoystickDesc);
    copy.Update = callbacks.update ? s_update : nullptr;
    copy.SetPlayerIndex = callbacks.setPlayerIndex ? s_setPlayerIndex : nullptr;
    copy.Rumble = callbacks.rumble ? s_rumble : nullptr;
    copy.RumbleTriggers = callbacks.rumbleTriggers ? s_rumbleTriggers : nullptr;
    copy.SetLED = callbacks.setLED ? s_setLED : nullptr;
    copy.SendEffect = callbacks.sendEffect ? s_sendEffect : nullptr;
    copy.SetSensorsEnabled = callbacks.setSensorsEnabled ? s_setSensorsEnabled : nullptr;
    copy.Cleanup = s_cleanup;

    std::shared_ptr<Callbacks> record;
    try {
        record = std::make_shared<Callbacks>(std::move(callbacks));
    } catch (std::bad_alloc const &) {
        SDL_OutOfMemory();
        return;
    }
    void *key = detail::registerCallback(std::move(record));
    if (key == nullptr) {
        return;
    }
    copy.userdata = key;
    SDL_JoystickID id = SDL_AttachVirtualJoystick(&copy);
    if (id == 0) {
        (void)detail::unregisterCallback(key);
        return;
    }
    Joystick opened = Joystick::open(id);
    if (!opened) {
        (void)SDL_DetachVirtualJoystick(id);
        return;
    }
    id_ = id;
    joystick_ = std::move(opened);
    hold_ = std::move(hold);
}

//! @details The device is detached, unless the VirtualJoystick is empty. The callbacks are not called after that.
VirtualJoystick::~VirtualJoystick() { reset(); }

//! @details The new VirtualJoystick takes over the device of other, and other is left empty.
//!
//! @param other The VirtualJoystick to move from
VirtualJoystick::VirtualJoystick(VirtualJoystick &&other) noexcept
    : id_(std::exchange(other.id_, 0)), joystick_(std::move(other.joystick_)), hold_(std::move(other.hold_)) {}

//! @details This VirtualJoystick detaches the device it held, if any, then takes over the device of other. other is
//! left empty.
//!
//! @param other The VirtualJoystick to move from
//! @return This VirtualJoystick.
VirtualJoystick &VirtualJoystick::operator=(VirtualJoystick &&other) noexcept {
    if (this != &other) {
        reset();
        id_ = std::exchange(other.id_, 0);
        joystick_ = std::move(other.joystick_);
        hold_ = std::move(other.hold_);
    }
    return *this;
}

//! @details The device is detached, unless the VirtualJoystick is empty, and the VirtualJoystick is left empty.
void VirtualJoystick::reset() noexcept {
    if (*this) {
        (void)SDL_DetachVirtualJoystick(id_);
    }
    joystick_.reset();
    hold_.reset();
    id_ = 0;
}

//! @details Each VirtualJoystick takes over the device of the other. No device is detached.
//!
//! @param other The VirtualJoystick to exchange with
void VirtualJoystick::swap(VirtualJoystick &other) noexcept {
    std::swap(id_, other.id_);
    joystick_.swap(other.joystick_);
    hold_.swap(other.hold_);
}

//! @details The VirtualJoystick is left empty, and the device stays attached: the caller detaches it with
//! SDL_DetachVirtualJoystick. The callbacks stay usable until then. The joystick that the VirtualJoystick had open
//! is closed, unless something else has it open.
//!
//! @return The instance ID of the device, or 0 if the VirtualJoystick is empty.
//! @warning   The VirtualJoystick no longer keeps the joystick subsystem initialized. If nothing else does, the
//!            subsystem quits at once and detaches the device, so keep a Subsystem or an owning Joystick.
SDL_JoystickID VirtualJoystick::release() noexcept {
    SDL_JoystickID id = *this ? id_ : 0;
    id_ = 0;
    joystick_.reset();
    hold_.reset();
    return id;
}

//! @details Use it to open the device as a Joystick or a Gamepad, or to recognize its events.
//!
//! @return The instance ID, or 0 if the VirtualJoystick is empty.
SDL_JoystickID VirtualJoystick::getID() const noexcept { return *this ? id_ : 0; }

//! @details A VirtualJoystick is empty if it was default-constructed, moved from, reset or released, or after
//! SDL_Quit.
//!
//! @return true if the VirtualJoystick holds an attached device.
VirtualJoystick::operator bool() const noexcept { return id_ != 0 && detail::heldFlags(hold_) != 0; }

//! @details The result is a borrowed Joystick of the device, as from Joystick::borrow. It becomes empty when the
//! VirtualJoystick is destroyed, reset or released, unless the joystick is also open elsewhere.
//!
//! @return The joystick, or an empty Joystick if the VirtualJoystick is empty.
Joystick VirtualJoystick::getJoystick() const noexcept {
    if (!*this) {
        return Joystick();
    }
    return Joystick::borrow(joystick_.get());
}

//! @details The new position takes effect at the next joystick update: when events are processed, or when
//! Joystick::update is called.
//!
//! @param axis The index of the axis
//! @param value The position, from -32768 to 32767
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool VirtualJoystick::setAxis(int axis, std::int16_t value) noexcept {
    SDL_Joystick *j = *this ? joystick_.get() : nullptr;
    if (j == nullptr) {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_SetJoystickVirtualAxis(j, axis, value);
}

//! @details The motion adds to what was set since the last joystick update, and takes effect at the next one: when
//! events are processed, or when Joystick::update is called.
//!
//! @param ball The index of the trackball
//! @param xrel,yrel The relative motion on the x and y axes
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool VirtualJoystick::setBall(int ball, std::int16_t xrel, std::int16_t yrel) noexcept {
    SDL_Joystick *j = *this ? joystick_.get() : nullptr;
    if (j == nullptr) {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_SetJoystickVirtualBall(j, ball, xrel, yrel);
}

//! @details The new state takes effect at the next joystick update: when events are processed, or when
//! Joystick::update is called.
//!
//! @param button The index of the button
//! @param down true if the button is pressed
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool VirtualJoystick::setButton(int button, bool down) noexcept {
    SDL_Joystick *j = *this ? joystick_.get() : nullptr;
    if (j == nullptr) {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_SetJoystickVirtualButton(j, button, down);
}

//! @details The new position takes effect at the next joystick update: when events are processed, or when
//! Joystick::update is called.
//!
//! @param hat The index of the hat
//! @param value The position, one of the Joystick::Hat values
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool VirtualJoystick::setHat(int hat, Joystick::Hat value) noexcept {
    SDL_Joystick *j = *this ? joystick_.get() : nullptr;
    if (j == nullptr) {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_SetJoystickVirtualHat(j, hat, static_cast<std::uint8_t>(value));
}

//! @details The new state takes effect at the next joystick update: when events are processed, or when
//! Joystick::update is called.
//!
//! @param touchpad The index of the touchpad
//! @param finger The index of the finger
//! @param down true if the finger touches the touchpad
//! @param x,y The position of the finger, from 0 to 1, with the origin at the top left
//! @param pressure The pressure of the finger, from 0 to 1
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool VirtualJoystick::setTouchpad(int touchpad, int finger, bool down, float x, float y, float pressure) noexcept {
    SDL_Joystick *j = *this ? joystick_.get() : nullptr;
    if (j == nullptr) {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_SetJoystickVirtualTouchpad(j, touchpad, finger, down, x, y, pressure);
}

//! @details The sample takes effect at the next joystick update: when events are processed, or when Joystick::update
//! is called.
//!
//! @param type The type of sensor
//! @param sensorTimestamp The time of the sample; not negative
//! @param data The values; it may be nullptr only when numValues is 0
//! @param numValues The number of values; not negative
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool VirtualJoystick::sendSensorData(Sensor::Type type, std::chrono::nanoseconds sensorTimestamp, float const *data,
                                     int numValues) noexcept {
    SDL_Joystick *j = *this ? joystick_.get() : nullptr;
    if (j == nullptr) {
        return SDL_InvalidParamError("joystick");
    }
    std::uint64_t timestampNs = 0;
    if (!detail::toNanoseconds(sensorTimestamp, "sensor_timestamp", timestampNs)) {
        return false;
    }
    if (numValues < 0) {
        return SDL_InvalidParamError("num_values");
    }
    if (data == nullptr && numValues > 0) {
        return SDL_InvalidParamError("data");
    }
    return SDL_SendJoystickVirtualSensorData(j, static_cast<SDL_SensorType>(type), timestampNs, data, numValues);
}

} // namespace Sdlx
