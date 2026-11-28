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

VirtualJoystick::~VirtualJoystick()
{
    reset();
}

VirtualJoystick::VirtualJoystick(VirtualJoystick &&other) noexcept
    : id_(std::exchange(other.id_, 0)), joystick_(std::move(other.joystick_)), hold_(std::move(other.hold_))
{
}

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

void VirtualJoystick::swap(VirtualJoystick &other) noexcept
{
    std::swap(id_, other.id_);
    joystick_.swap(other.joystick_);
    hold_.swap(other.hold_);
}

SDL_JoystickID VirtualJoystick::release() noexcept
{
    SDL_JoystickID id = *this ? id_ : 0;
    id_ = 0;
    joystick_.reset();
    hold_.reset();
    return id;
}

SDL_JoystickID VirtualJoystick::getID() const noexcept
{
    return *this ? id_ : 0;
}

VirtualJoystick::operator bool() const noexcept
{
    return id_ != 0 && detail::heldFlags(hold_) != 0;
}

Joystick VirtualJoystick::getJoystick() const noexcept
{
    if (!*this)
    {
        return Joystick();
    }
    return Joystick::borrow(joystick_.get());
}

bool VirtualJoystick::setAxis(int axis, Sint16 value) noexcept
{
    SDL_Joystick *j = *this ? joystick_.get() : nullptr;
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_SetJoystickVirtualAxis(j, axis, value);
}

bool VirtualJoystick::setBall(int ball, Sint16 xrel, Sint16 yrel) noexcept
{
    SDL_Joystick *j = *this ? joystick_.get() : nullptr;
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_SetJoystickVirtualBall(j, ball, xrel, yrel);
}

bool VirtualJoystick::setButton(int button, bool down) noexcept
{
    SDL_Joystick *j = *this ? joystick_.get() : nullptr;
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_SetJoystickVirtualButton(j, button, down);
}

bool VirtualJoystick::setHat(int hat, Uint8 value) noexcept
{
    SDL_Joystick *j = *this ? joystick_.get() : nullptr;
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_SetJoystickVirtualHat(j, hat, value);
}

bool VirtualJoystick::setTouchpad(int touchpad, int finger, bool down, float x, float y, float pressure) noexcept
{
    SDL_Joystick *j = *this ? joystick_.get() : nullptr;
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_SetJoystickVirtualTouchpad(j, touchpad, finger, down, x, y, pressure);
}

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
