// A virtual joystick: a device that the program attaches to SDL and feeds with input.

#pragma once

#include "Joystick.h"

#include <SDL3/SDL.h>

#include <functional>
#include <memory>

namespace Sdlx
{

namespace detail
{
struct SubsystemHoldState;
} // namespace detail

//! A move-only registration of one virtual joystick, a device the program attaches to SDL and feeds with input.
//!
//! The constructor attaches the device (SDL_AttachVirtualJoystick) and opens it; the destructor detaches it
//! (SDL_DetachVirtualJoystick). The owner holds the joystick subsystem while the device is attached. A
//! VirtualJoystick reads as empty once SDL detached the device (SDL_Quit or joystick quit); an empty one makes no
//! SDL call when it is destroyed. Failures return false or an empty object, with the reason in SDL_GetError.
class VirtualJoystick
{
  public:
    //! The callbacks of a virtual joystick.
    //!
    //! An empty callable is not passed to SDL, so the capability properties and the "not supported" errors of SDL
    //! stay truthful. All callbacks run with the joystick lock held. A callable that throws terminates the program.
    // It terminates because the trampolines are noexcept.
    struct Callbacks
    {
        //! Runs on the thread that calls SDL_UpdateJoysticks, while the joystick is open.
        std::function<void()> update;

        //! Runs on the thread that calls SDL_SetJoystickPlayerIndex, and during the attach of a gamepad-type device.
        std::function<void(int playerIndex)> setPlayerIndex;

        //! Runs on the thread that calls SDL_RumbleJoystick, and returns true on success.
        std::function<bool(Uint16 lowFrequency, Uint16 highFrequency)> rumble;

        //! Runs on the thread that calls SDL_RumbleJoystickTriggers, and returns true on success.
        std::function<bool(Uint16 left, Uint16 right)> rumbleTriggers;

        //! Runs on the thread that calls SDL_SetJoystickLED, and returns true on success.
        std::function<bool(Uint8 red, Uint8 green, Uint8 blue)> setLED;

        //! Runs on the thread that calls SDL_SendJoystickEffect, and returns true on success.
        std::function<bool(void const *data, int size)> sendEffect;

        //! Runs on the thread that calls SDL_SetGamepadSensorEnabled, and returns true on success.
        std::function<bool(bool enabled)> setSensorsEnabled;
    };

    //! Makes an empty VirtualJoystick.
    VirtualJoystick() noexcept = default;

    //! Attaches a virtual joystick and opens it (wraps SDL_AttachVirtualJoystick).
    explicit VirtualJoystick(SDL_VirtualJoystickDesc const &desc, Callbacks callbacks = {}) noexcept;

    //! Detaches the device if this object is not empty.
    ~VirtualJoystick();

    //! Not allowed: the device has one owner.
    VirtualJoystick(VirtualJoystick const &) = delete;

    //! Not allowed: the device has one owner.
    VirtualJoystick &operator=(VirtualJoystick const &) = delete;

    //! Takes the device of another VirtualJoystick, which is left empty.
    VirtualJoystick(VirtualJoystick &&other) noexcept;

    //! Detaches the current device, then takes the device of another VirtualJoystick, which is left empty.
    VirtualJoystick &operator=(VirtualJoystick &&other) noexcept;

    //! Detaches the device if this object is not empty, and becomes empty.
    void reset() noexcept;

    //! Exchanges the devices with another VirtualJoystick.
    void swap(VirtualJoystick &other) noexcept;

    //! Exchanges two VirtualJoysticks.
    //!
    //! @param	a	The first VirtualJoystick.
    //! @param	b	The second VirtualJoystick.
    friend void swap(VirtualJoystick &a, VirtualJoystick &b) noexcept { a.swap(b); }

    //! Gives up the duty to detach the device and drops the open joystick and the subsystem hold.
    SDL_JoystickID release() noexcept;

    //! Gets the instance ID of the device.
    SDL_JoystickID getID() const noexcept;

    //! Tells whether there is an attached device.
    explicit operator bool() const noexcept;

    //! Gets a borrowed handle to the open device.
    Joystick getJoystick() const noexcept;

    //! Sets the value of an axis (wraps SDL_SetJoystickVirtualAxis).
    bool setAxis(int axis, Sint16 value) noexcept;

    //! Sets the relative motion of a ball (wraps SDL_SetJoystickVirtualBall).
    bool setBall(int ball, Sint16 xrel, Sint16 yrel) noexcept;

    //! Sets the state of a button (wraps SDL_SetJoystickVirtualButton).
    bool setButton(int button, bool down) noexcept;

    //! Sets the position of a hat (wraps SDL_SetJoystickVirtualHat).
    bool setHat(int hat, Uint8 value) noexcept;

    //! Sets the state of a finger on a touchpad (wraps SDL_SetJoystickVirtualTouchpad).
    bool setTouchpad(int touchpad, int finger, bool down, float x, float y, float pressure) noexcept;

    //! Sends sensor data (wraps SDL_SendJoystickVirtualSensorData).
    bool sendSensorData(SDL_SensorType type, Uint64 sensorTimestamp, float const *data, int numValues) noexcept;

  private:
    SDL_JoystickID id_ = 0;
    Joystick joystick_;
    std::shared_ptr<detail::SubsystemHoldState> hold_;
};

} // namespace Sdlx
