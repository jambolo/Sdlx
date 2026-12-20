// A virtual joystick: a device that the program attaches and feeds with input.

#pragma once

#include "Joystick.h"
#include "Sensor.h"

#include <SDL3/SDL.h>

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>

namespace Sdlx {

namespace detail {
struct SubsystemHoldState;
} // namespace detail

//! A joystick that the application attaches and feeds with input.
//!
//! A virtual joystick appears to the rest of the application like a real device: Joystick::getAll lists it, it sends
//! joystick events, and it can be opened as a Joystick, or as a Gamepad if its type is Joystick::Type::GAMEPAD.
//! Describe it with an SDL_VirtualJoystickDesc (its type and its numbers of axes, buttons, hats, trackballs,
//! touchpads and sensors), then set its controls with setAxis, setButton and the like. Callbacks receive what the
//! application asks of the device, such as rumble or a change of LED color.
//!
//! The constructor attaches the device and opens it, and the destructor detaches it. A VirtualJoystick is move-only.
//! It keeps the joystick subsystem initialized while the device is attached.
//!
//! A default-constructed or moved-from VirtualJoystick is empty, and so is every VirtualJoystick after SDL_Quit:
//! operator bool returns false, getID returns 0 and its functions fail.
//!
//! Functions report failure with false or an empty result; call SDL_GetError for the reason.
//!
//! @see SDL_AttachVirtualJoystick, SDL_DetachVirtualJoystick
class VirtualJoystick {
  public:
    //! The functions that a virtual joystick calls when the application asks something of it.
    //!
    //! Set the members for the requests the device handles, and pass the Callbacks to the constructor. A member left
    //! empty means that the device doesn't support the request: a request that returns a result then fails as
    //! unsupported, and the device's capability properties (such as SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN) report the
    //! feature as missing. Each function runs on the thread that makes the request, with the joysticks locked:
    //!
    //! @code{.cpp}
    //! SDL_VirtualJoystickDesc desc;
    //! SDL_INIT_INTERFACE(&desc);
    //! desc.naxes = 2;
    //! VirtualJoystick::Callbacks callbacks;
    //! callbacks.rumble = [](std::uint16_t low, std::uint16_t high) {
    //!     SDL_Log("rumble %d %d", low, high); // runs inside the rumble call below
    //!     return true;
    //! };
    //! VirtualJoystick device(desc, std::move(callbacks));
    //! device.getJoystick().rumble(0xFFFF, 0, std::chrono::milliseconds(100));
    //! @endcode
    //!
    //! The VirtualJoystick keeps the functions until the device is detached, so whatever they refer to must stay
    //! valid until then.
    //!
    //! @warning    A function that throws ends the program.
    //! @warning    A function must not wait for another thread that uses the joysticks: that thread waits for the lock
    //!             the function runs under.
    // It terminates because the trampolines are noexcept.
    struct Callbacks {
        //! Called when the joysticks are updated, while the device is open.
        //!
        //! It runs on the thread that updates the joysticks: the one that processes events, or that calls
        //! Joystick::update or Gamepad::update.
        std::function<void()> update;

        //! Called when the player index of the device changes.
        //!
        //! It runs on the thread that sets the index (Joystick::setPlayerIndex, Gamepad::setPlayerIndex), and on the
        //! constructor's thread when a device of a gamepad type is attached.
        std::function<void(int playerIndex)> setPlayerIndex;

        //! Called to start a rumble effect; returns true on success.
        //!
        //! It runs on the thread that calls Joystick::rumble or Gamepad::rumble. When the duration of the rumble ends,
        //! it is called with 0 and 0 to stop it, on the thread that updates the joysticks (or that closes the joystick,
        //! if that comes first).
        std::function<bool(std::uint16_t lowFrequency, std::uint16_t highFrequency)> rumble;

        //! Called to start a rumble effect in the triggers; returns true on success.
        //!
        //! It runs on the thread that calls Joystick::rumbleTriggers or Gamepad::rumbleTriggers. When the duration of
        //! the rumble ends, it is called with 0 and 0 to stop it, on the thread that updates the joysticks (or that
        //! closes the joystick, if that comes first).
        std::function<bool(std::uint16_t left, std::uint16_t right)> rumbleTriggers;

        //! Called to set the color of the LED; returns true on success.
        //!
        //! It runs on the thread that calls Joystick::setLED or Gamepad::setLED.
        std::function<bool(std::uint8_t red, std::uint8_t green, std::uint8_t blue)> setLED;

        //! Called with a device-specific effect packet; returns true on success.
        //!
        //! It runs on the thread that calls Joystick::sendEffect or Gamepad::sendEffect.
        std::function<bool(void const *data, int size)> sendEffect;

        //! Called to turn the sensors of the device on or off; returns true on success.
        //!
        //! It runs on the thread that calls Gamepad::setSensorEnabled.
        std::function<bool(bool enabled)> setSensorsEnabled;
    };

    VirtualJoystick() noexcept = default;

    //! Attaches a virtual joystick and opens it.
    //!
    //! @see SDL_AttachVirtualJoystick
    explicit VirtualJoystick(SDL_VirtualJoystickDesc const &desc, Callbacks callbacks = {}) noexcept;

    //! Destroys the VirtualJoystick.
    //!
    //! @see SDL_DetachVirtualJoystick
    ~VirtualJoystick();

    VirtualJoystick(VirtualJoystick const &) = delete;

    //! Not allowed: a VirtualJoystick is move-only.
    VirtualJoystick &operator=(VirtualJoystick const &) = delete;

    //! Moves a VirtualJoystick.
    VirtualJoystick(VirtualJoystick &&other) noexcept;

    //! Move-assigns a VirtualJoystick.
    //!
    //! @see SDL_DetachVirtualJoystick
    VirtualJoystick &operator=(VirtualJoystick &&other) noexcept;

    //! Detaches the device.
    //!
    //! @see SDL_DetachVirtualJoystick
    void reset() noexcept;

    //! Exchanges the contents of two VirtualJoysticks.
    void swap(VirtualJoystick &other) noexcept;

    //! Exchanges the contents of two VirtualJoysticks.
    //!
    //! Each VirtualJoystick takes over the device of the other. No device is detached.
    //!
    //! @param a,b The VirtualJoysticks to exchange
    friend void swap(VirtualJoystick &a, VirtualJoystick &b) noexcept { a.swap(b); }

    //! Gives up the device without detaching it, and returns its instance ID.
    SDL_JoystickID release() noexcept;

    //! Returns the instance ID of the device.
    SDL_JoystickID getID() const noexcept;

    //! Tests whether the VirtualJoystick holds an attached device.
    explicit operator bool() const noexcept;

    //! Returns the open joystick of the device.
    Joystick getJoystick() const noexcept;

    //! Sets the position of an axis.
    //!
    //! @see SDL_SetJoystickVirtualAxis
    bool setAxis(int axis, std::int16_t value) noexcept;

    //! Sets the motion of a trackball.
    //!
    //! @see SDL_SetJoystickVirtualBall
    bool setBall(int ball, std::int16_t xrel, std::int16_t yrel) noexcept;

    //! Sets the state of a button.
    //!
    //! @see SDL_SetJoystickVirtualButton
    bool setButton(int button, bool down) noexcept;

    //! Sets the position of a hat.
    //!
    //! @see SDL_SetJoystickVirtualHat
    bool setHat(int hat, Joystick::Hat value) noexcept;

    //! Sets the state of a finger on a touchpad.
    //!
    //! @see SDL_SetJoystickVirtualTouchpad
    bool setTouchpad(int touchpad, int finger, bool down, float x, float y, float pressure) noexcept;

    //! Sends a sample of sensor data.
    //!
    //! @see SDL_SendJoystickVirtualSensorData
    bool sendSensorData(Sensor::Type type, std::chrono::nanoseconds sensorTimestamp, float const *data,
                        int numValues) noexcept;

  private:
    SDL_JoystickID id_ = 0;
    Joystick joystick_;
    std::shared_ptr<detail::SubsystemHoldState> hold_;
};

} // namespace Sdlx
