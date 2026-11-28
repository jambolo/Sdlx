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

//! A move-only registration of one virtual joystick. The constructor attaches the device and opens it; the
//! destructor detaches it. The owner holds the joystick subsystem while the device is attached. A VirtualJoystick
//! reads as empty once SDL detached the device (SDL_Quit or joystick quit); an empty one makes no SDL call when it is
//! destroyed.
//!
//! The callables live in a registry keyed by the device and are freed by the cleanup SDL runs for the device, so a
//! callable is never deleted while SDL may still call it.
//!
//! Sdlx makes the checks SDL makes only with CHECK_PARAM itself. Failures return false or an empty object, with
//! the reason in SDL_GetError.
class VirtualJoystick
{
  public:
    //! The callbacks of a virtual joystick. An empty callable is not passed to SDL, so the capability properties
    //! and the "not supported" errors of SDL stay truthful. All callbacks run with the joystick lock held. A callable
    //! that throws terminates the program, because the trampolines are noexcept.
    struct Callbacks
    {
        //! Runs on the thread that calls SDL_UpdateJoysticks, while the joystick is open.
        std::function<void()> update;

        //! Runs on the thread that calls SDL_SetJoystickPlayerIndex, and during the attach of a gamepad-type device.
        std::function<void(int playerIndex)> setPlayerIndex;

        //! Runs on the thread that calls SDL_RumbleJoystick. Returns true on success.
        std::function<bool(Uint16 lowFrequency, Uint16 highFrequency)> rumble;

        //! Runs on the thread that calls SDL_RumbleJoystickTriggers. Returns true on success.
        std::function<bool(Uint16 left, Uint16 right)> rumbleTriggers;

        //! Runs on the thread that calls SDL_SetJoystickLED. Returns true on success.
        std::function<bool(Uint8 red, Uint8 green, Uint8 blue)> setLED;

        //! Runs on the thread that calls SDL_SendJoystickEffect. Returns true on success.
        std::function<bool(void const *data, int size)> sendEffect;

        //! Runs on the thread that calls SDL_SetGamepadSensorEnabled. Returns true on success.
        std::function<bool(bool enabled)> setSensorsEnabled;
    };

    //! Makes an empty VirtualJoystick.
    VirtualJoystick() noexcept = default;

    //! Attaches a virtual joystick and opens it. On failure the object is empty and the reason is in SDL_GetError.
    //! Sdlx sets the version, the userdata and the function pointers of the description.
    //!
    //! @param	desc		The description of the device.
    //! @param	callbacks	The callables SDL calls for the device.
    explicit VirtualJoystick(SDL_VirtualJoystickDesc const &desc, Callbacks callbacks = {}) noexcept;

    //! Detaches the device if this object is not empty.
    ~VirtualJoystick();

    //! Not allowed: the device has one owner.
    VirtualJoystick(VirtualJoystick const &) = delete;

    //! Not allowed: the device has one owner.
    VirtualJoystick &operator=(VirtualJoystick const &) = delete;

    //! Takes the device of another VirtualJoystick, which is left empty.
    //!
    //! @param	other	The VirtualJoystick to take from.
    VirtualJoystick(VirtualJoystick &&other) noexcept;

    //! Detaches the current device, then takes the device of another VirtualJoystick, which is left empty.
    //!
    //! @param	other	The VirtualJoystick to take from.
    //! @return This object.
    VirtualJoystick &operator=(VirtualJoystick &&other) noexcept;

    //! Detaches the device if this object is not empty, and becomes empty.
    void reset() noexcept;

    //! Exchanges the devices with another VirtualJoystick.
    //!
    //! @param	other	The VirtualJoystick to exchange with.
    void swap(VirtualJoystick &other) noexcept;

    //! Exchanges two VirtualJoysticks.
    //!
    //! @param	a	The first VirtualJoystick.
    //! @param	b	The second VirtualJoystick.
    friend void swap(VirtualJoystick &a, VirtualJoystick &b) noexcept { a.swap(b); }

    //! Gives up the duty to detach the device and drops the open joystick and the subsystem hold. The callables stay
    //! registered until SDL detaches the device and runs its cleanup.
    //!
    //! @warning Dropping the last joystick hold quits the subsystem, which detaches the device.
    //!
    //! @return The instance ID, or 0 if empty.
    SDL_JoystickID release() noexcept;

    //! Gets the instance ID of the device.
    //!
    //! @return The instance ID, or 0 if empty.
    SDL_JoystickID getID() const noexcept;

    //! Tells whether there is an attached device.
    //!
    //! @return true if the device is attached.
    explicit operator bool() const noexcept;

    //! Gets a borrowed handle to the open device.
    //!
    //! @return A borrowed handle; empty if this object is empty.
    Joystick getJoystick() const noexcept;

    //! Sets the value of an axis. The value reaches the joystick at the next Joystick::update().
    //!
    //! @param	axis	The axis index.
    //! @param	value	The new value.
    //! @return true on success.
    bool setAxis(int axis, Sint16 value) noexcept;

    //! Sets the relative motion of a ball. The value reaches the joystick at the next Joystick::update().
    //!
    //! @param	ball	The ball index.
    //! @param	xrel	The relative motion on the x axis.
    //! @param	yrel	The relative motion on the y axis.
    //! @return true on success.
    bool setBall(int ball, Sint16 xrel, Sint16 yrel) noexcept;

    //! Sets the state of a button. The value reaches the joystick at the next Joystick::update().
    //!
    //! @param	button	The button index.
    //! @param	down	true if the button is pressed.
    //! @return true on success.
    bool setButton(int button, bool down) noexcept;

    //! Sets the position of a hat. The value reaches the joystick at the next Joystick::update().
    //!
    //! @param	hat		The hat index.
    //! @param	value	One of the SDL_HAT_* values.
    //! @return true on success.
    bool setHat(int hat, Uint8 value) noexcept;

    //! Sets the state of a finger on a touchpad. The value reaches the joystick at the next Joystick::update().
    //!
    //! @param	touchpad	The touchpad index.
    //! @param	finger		The finger index.
    //! @param	down		true if the finger touches the pad.
    //! @param	x			The x position, 0 to 1.
    //! @param	y			The y position, 0 to 1.
    //! @param	pressure	The pressure, 0 to 1.
    //! @return true on success.
    bool setTouchpad(int touchpad, int finger, bool down, float x, float y, float pressure) noexcept;

    //! Sends sensor data. The data reaches the joystick at the next Joystick::update().
    //!
    //! @param	type				The sensor type.
    //! @param	sensorTimestamp		The timestamp of the sample in nanoseconds.
    //! @param	data				The values, at least numValues floats; may be nullptr only if numValues is 0.
    //! @param	numValues			The number of values; not negative.
    //! @return true on success.
    bool sendSensorData(SDL_SensorType type, Uint64 sensorTimestamp, float const *data, int numValues) noexcept;

  private:
    SDL_JoystickID id_ = 0;
    Joystick joystick_;
    std::shared_ptr<detail::SubsystemHoldState> hold_;
};

} // namespace Sdlx
