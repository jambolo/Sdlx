#include "VirtualJoystick.h"

#include "Callbacks.h"
#include "Lifetime.h"

#include <new>
#include <utility>

namespace Sdlx
{

namespace
{

using Callbacks = VirtualJoystick::Callbacks;

void s_update(void *userdata) noexcept
{
    std::shared_ptr<void> record = detail::findCallback(userdata);
    if (record)
    {
        auto const &fn = static_cast<Callbacks *>(record.get())->update;
        if (fn)
        {
            fn();
        }
    }
}

void s_setPlayerIndex(void *userdata, int playerIndex) noexcept
{
    std::shared_ptr<void> record = detail::findCallback(userdata);
    if (record)
    {
        auto const &fn = static_cast<Callbacks *>(record.get())->setPlayerIndex;
        if (fn)
        {
            fn(playerIndex);
        }
    }
}

bool s_rumble(void *userdata, Uint16 low, Uint16 high) noexcept
{
    std::shared_ptr<void> record = detail::findCallback(userdata);
    if (record)
    {
        auto const &fn = static_cast<Callbacks *>(record.get())->rumble;
        if (fn)
        {
            return fn(low, high);
        }
    }
    return false;
}

bool s_rumbleTriggers(void *userdata, Uint16 left, Uint16 right) noexcept
{
    std::shared_ptr<void> record = detail::findCallback(userdata);
    if (record)
    {
        auto const &fn = static_cast<Callbacks *>(record.get())->rumbleTriggers;
        if (fn)
        {
            return fn(left, right);
        }
    }
    return false;
}

bool s_setLED(void *userdata, Uint8 red, Uint8 green, Uint8 blue) noexcept
{
    std::shared_ptr<void> record = detail::findCallback(userdata);
    if (record)
    {
        auto const &fn = static_cast<Callbacks *>(record.get())->setLED;
        if (fn)
        {
            return fn(red, green, blue);
        }
    }
    return false;
}

bool s_sendEffect(void *userdata, void const *data, int size) noexcept
{
    std::shared_ptr<void> record = detail::findCallback(userdata);
    if (record)
    {
        auto const &fn = static_cast<Callbacks *>(record.get())->sendEffect;
        if (fn)
        {
            return fn(data, size);
        }
    }
    return false;
}

bool s_setSensorsEnabled(void *userdata, bool enabled) noexcept
{
    std::shared_ptr<void> record = detail::findCallback(userdata);
    if (record)
    {
        auto const &fn = static_cast<Callbacks *>(record.get())->setSensorsEnabled;
        if (fn)
        {
            return fn(enabled);
        }
    }
    return false;
}

void s_cleanup(void *userdata) noexcept
{
    (void)detail::unregisterCallback(userdata);
}

} // namespace

//! @details On failure the object is empty and the reason is in SDL_GetError.
//! @param	desc		The description of the device.
//! @param	callbacks	The callables SDL calls for the device.
VirtualJoystick::VirtualJoystick(SDL_VirtualJoystickDesc const &desc, Callbacks callbacks) noexcept
{
    detail::SubsystemHold hold{SDL_INIT_JOYSTICK};
    if (!hold)
    {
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
    try
    {
        record = std::make_shared<Callbacks>(std::move(callbacks));
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return;
    }
    void *key = detail::registerCallback(std::move(record));
    if (key == nullptr)
    {
        return;
    }
    copy.userdata = key;
    SDL_JoystickID id = SDL_AttachVirtualJoystick(&copy);
    if (id == 0)
    {
        (void)detail::unregisterCallback(key);
        return;
    }
    Joystick opened = Joystick::open(id);
    if (!opened)
    {
        (void)SDL_DetachVirtualJoystick(id);
        return;
    }
    id_ = id;
    joystick_ = std::move(opened);
    hold_ = std::move(hold);
}

//! @details Wraps SDL_DetachVirtualJoystick.
VirtualJoystick::~VirtualJoystick()
{
    reset();
}

//! @param	other	The VirtualJoystick to take from.
VirtualJoystick::VirtualJoystick(VirtualJoystick &&other) noexcept
    : id_(std::exchange(other.id_, 0)), joystick_(std::move(other.joystick_)), hold_(std::move(other.hold_))
{
}

//! @param	other	The VirtualJoystick to take from.
//! @return This object.
VirtualJoystick &VirtualJoystick::operator=(VirtualJoystick &&other) noexcept
{
    if (this != &other)
    {
        reset();
        id_ = std::exchange(other.id_, 0);
        joystick_ = std::move(other.joystick_);
        hold_ = std::move(other.hold_);
    }
    return *this;
}

//! @details Wraps SDL_DetachVirtualJoystick.
void VirtualJoystick::reset() noexcept
{
    if (*this)
    {
        (void)SDL_DetachVirtualJoystick(id_);
    }
    joystick_.reset();
    hold_.reset();
    id_ = 0;
}

//! @param	other	The VirtualJoystick to exchange with.
void VirtualJoystick::swap(VirtualJoystick &other) noexcept
{
    std::swap(id_, other.id_);
    joystick_.swap(other.joystick_);
    hold_.swap(other.hold_);
}

//! @details The callbacks stay usable until SDL detaches the device.
//! @warning Dropping the last joystick hold quits the subsystem, which detaches the device.
//! @return The instance ID, or 0 if empty.
SDL_JoystickID VirtualJoystick::release() noexcept
{
    SDL_JoystickID id = *this ? id_ : 0;
    id_ = 0;
    joystick_.reset();
    hold_.reset();
    return id;
}

//! @return The instance ID, or 0 if empty.
SDL_JoystickID VirtualJoystick::getID() const noexcept
{
    return *this ? id_ : 0;
}

//! @return true if the device is attached.
VirtualJoystick::operator bool() const noexcept
{
    return id_ != 0 && detail::heldFlags(hold_) != 0;
}

//! @return A borrowed handle; empty if this object is empty.
Joystick VirtualJoystick::getJoystick() const noexcept
{
    if (!*this)
    {
        return Joystick();
    }
    return Joystick::borrow(joystick_.get());
}

//! @details The value reaches the joystick at the next Joystick::update().
//! @param	axis	The axis index.
//! @param	value	The new value.
//! @return true on success.
bool VirtualJoystick::setAxis(int axis, Sint16 value) noexcept
{
    SDL_Joystick *j = *this ? joystick_.get() : nullptr;
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_SetJoystickVirtualAxis(j, axis, value);
}

//! @details The value reaches the joystick at the next Joystick::update().
//! @param	ball	The ball index.
//! @param	xrel	The relative motion on the x axis.
//! @param	yrel	The relative motion on the y axis.
//! @return true on success.
bool VirtualJoystick::setBall(int ball, Sint16 xrel, Sint16 yrel) noexcept
{
    SDL_Joystick *j = *this ? joystick_.get() : nullptr;
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_SetJoystickVirtualBall(j, ball, xrel, yrel);
}

//! @details The value reaches the joystick at the next Joystick::update().
//! @param	button	The button index.
//! @param	down	true if the button is pressed.
//! @return true on success.
bool VirtualJoystick::setButton(int button, bool down) noexcept
{
    SDL_Joystick *j = *this ? joystick_.get() : nullptr;
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_SetJoystickVirtualButton(j, button, down);
}

//! @details The value reaches the joystick at the next Joystick::update().
//! @param	hat		The hat index.
//! @param	value	One of the SDL_HAT_* values.
//! @return true on success.
bool VirtualJoystick::setHat(int hat, Uint8 value) noexcept
{
    SDL_Joystick *j = *this ? joystick_.get() : nullptr;
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_SetJoystickVirtualHat(j, hat, value);
}

//! @details The value reaches the joystick at the next Joystick::update().
//! @param	touchpad	The touchpad index.
//! @param	finger		The finger index.
//! @param	down		true if the finger touches the pad.
//! @param	x			The x position, 0 to 1.
//! @param	y			The y position, 0 to 1.
//! @param	pressure	The pressure, 0 to 1.
//! @return true on success.
bool VirtualJoystick::setTouchpad(int touchpad, int finger, bool down, float x, float y, float pressure) noexcept
{
    SDL_Joystick *j = *this ? joystick_.get() : nullptr;
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_SetJoystickVirtualTouchpad(j, touchpad, finger, down, x, y, pressure);
}

//! @details The data reaches the joystick at the next Joystick::update().
//! @param	type				The sensor type.
//! @param	sensorTimestamp		The timestamp of the sample in nanoseconds.
//! @param	data				The values, at least numValues floats; may be nullptr only if numValues is 0.
//! @param	numValues			The number of values; not negative.
//! @return true on success.
bool VirtualJoystick::sendSensorData(SDL_SensorType type, Uint64 sensorTimestamp, float const *data,
                                     int numValues) noexcept
{
    SDL_Joystick *j = *this ? joystick_.get() : nullptr;
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    if (numValues < 0)
    {
        return SDL_InvalidParamError("num_values");
    }
    if (data == nullptr && numValues > 0)
    {
        return SDL_InvalidParamError("data");
    }
    return SDL_SendJoystickVirtualSensorData(j, type, sensorTimestamp, data, numValues);
}

} // namespace Sdlx
