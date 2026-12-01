#include "Joystick.h"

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

// SDL checks the index only against the count, never for a negative value.
bool badIndex(int index, int count, char const *what)
{
    if (index < 0)
    {
        SDL_SetError("Joystick only has %d %s", count, what);
        return true;
    }
    return false;
}

} // namespace

Joystick::Lock::Lock() noexcept
{
    SDL_LockJoysticks();
}

//! @see SDL_UnlockJoysticks
Joystick::Lock::~Lock()
{
    SDL_UnlockJoysticks();
}

void Joystick::take(SDL_Joystick *joystick, bool owns, detail::SubsystemHold hold) noexcept
{
    if (joystick == nullptr)
    {
        return;
    }
    std::shared_ptr<detail::ObjectState> state = detail::getObjectState(SDL_GetJoystickProperties(joystick));
    if (!state)
    {
        if (owns)
        {
            SDL_CloseJoystick(joystick);
        }
        return; // hold is dropped after the close
    }
    joystick_ = joystick;
    owns_ = owns;
    state_ = std::move(state);
    hold_ = std::move(hold);
}

//! @details The joystick subsystem is held while the reference is owned. If that fails the reference is closed and the
//! Joystick is empty.
//! @param	joystick	The joystick, or nullptr for an empty Joystick.
Joystick::Joystick(SDL_Joystick *joystick) noexcept
{
    if (joystick == nullptr)
    {
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_JOYSTICK);
    if (!hold)
    {
        SDL_CloseJoystick(joystick);
        return;
    }
    take(joystick, true, std::move(hold));
}

//! @details If the ID is already open the same joystick is returned and another reference is counted. If the subsystem
//! cannot be initialized, the device is not connected or the open fails, the result is empty and the reason is in
//! SDL_GetError.
//! @param	id	The joystick instance ID.
//! @return The joystick, or an empty Joystick on failure.
Joystick Joystick::open(SDL_JoystickID id) noexcept
{
    detail::SubsystemHold hold(SDL_INIT_JOYSTICK);
    if (!hold)
    {
        return Joystick();
    }
    SDL_Joystick *raw = SDL_OpenJoystick(id);
    if (raw == nullptr)
    {
        return Joystick();
    }
    Joystick result;
    result.take(raw, true, std::move(hold));
    return result;
}

//! @details The handle reads as empty once the joystick is closed.
//! @param	joystick	The joystick, or nullptr for an empty handle.
//! @return A borrowed handle; empty if the observation cannot be set up.
Joystick Joystick::borrow(SDL_Joystick *joystick) noexcept
{
    Joystick result;
    result.take(joystick, false, detail::SubsystemHold());
    return result;
}

//! @param	id	The joystick instance ID.
//! @return A borrowed handle; empty if the joystick is not open.
Joystick Joystick::fromID(SDL_JoystickID id) noexcept
{
    return borrow(SDL_GetJoystickFromID(id));
}

//! @param	playerIndex	The player index.
//! @return A borrowed handle; empty if no open joystick has that index.
Joystick Joystick::fromPlayerIndex(int playerIndex) noexcept
{
    return borrow(SDL_GetJoystickFromPlayerIndex(playerIndex));
}

//! @see SDL_CloseJoystick
Joystick::~Joystick()
{
    destroy();
}

//! @param	other	The Joystick to take from.
Joystick::Joystick(Joystick &&other) noexcept
    : joystick_(std::exchange(other.joystick_, nullptr)), owns_(std::exchange(other.owns_, false)),
      state_(std::move(other.state_)), hold_(std::move(other.hold_))
{
}

//! @param	other	The Joystick to take from.
//! @return This object.
Joystick &Joystick::operator=(Joystick &&other) noexcept
{
    if (this != &other)
    {
        destroy();
        joystick_ = std::exchange(other.joystick_, nullptr);
        owns_ = std::exchange(other.owns_, false);
        state_ = std::move(other.state_);
        hold_ = std::move(other.hold_);
    }
    return *this;
}

void Joystick::destroy() noexcept
{
    SDL_Joystick *raw = get();
    if (owns_ && raw != nullptr)
    {
        SDL_CloseJoystick(raw);
    }
    joystick_ = nullptr;
    owns_ = false;
    state_.reset();
    hold_.reset(); // Last: it may quit the subsystem
}

//! @return The joystick, or nullptr if empty or if the joystick was closed.
SDL_Joystick *Joystick::get() const noexcept
{
    return (state_ && state_->alive()) ? joystick_ : nullptr;
}

//! @warning Releasing the last joystick hold quits the subsystem, which force-closes the released joystick.
//! @return The joystick, or nullptr if empty.
SDL_Joystick *Joystick::release() noexcept
{
    SDL_Joystick *raw = get();
    joystick_ = nullptr;
    owns_ = false;
    state_.reset();
    hold_.reset();
    return raw;
}

//! @details Does nothing if this is an owner of the joystick already.
//! @param	joystick	The new joystick, or nullptr to become empty.
//! @warning   Don't pass the joystick this Joystick owns with a reference of its own (from SDL_OpenJoystick); that
//!            reference is never closed.
void Joystick::reset(SDL_Joystick *joystick) noexcept
{
    // Closing first would release this Joystick's only reference and leave it adopting a freed pointer.
    if (joystick != nullptr && owns_ && joystick == get())
    {
        return;
    }
    destroy();
    if (joystick == nullptr)
    {
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_JOYSTICK);
    if (!hold)
    {
        SDL_CloseJoystick(joystick);
        return;
    }
    take(joystick, true, std::move(hold));
}

//! @param	other	The Joystick to exchange with.
void Joystick::swap(Joystick &other) noexcept
{
    std::swap(joystick_, other.joystick_);
    std::swap(owns_, other.owns_);
    state_.swap(other.state_);
    hold_.swap(other.hold_);
}

//! @details Needs the subsystem initialized.
//! @return true if a joystick is attached.
bool Joystick::hasAny() noexcept
{
    return SDL_HasJoystick();
}

//! @details Needs the subsystem initialized.
//! @return The IDs; empty on failure.
std::vector<SDL_JoystickID> Joystick::getAll() noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetJoysticks(&count), count);
}

//! @details Needs the subsystem initialized.
//! @param	id	The joystick instance ID.
//! @return The name; empty on failure.
std::string Joystick::getNameForID(SDL_JoystickID id) noexcept
{
    return toString(SDL_GetJoystickNameForID(id));
}

//! @details Needs the subsystem initialized.
//! @param	id	The joystick instance ID.
//! @return The path; empty on failure.
std::string Joystick::getPathForID(SDL_JoystickID id) noexcept
{
    return toString(SDL_GetJoystickPathForID(id));
}

//! @details Needs the subsystem initialized.
//! @param	id	The joystick instance ID.
//! @return The player index, or -1 if unset.
int Joystick::getPlayerIndexForID(SDL_JoystickID id) noexcept
{
    return SDL_GetJoystickPlayerIndexForID(id);
}

//! @details Needs the subsystem initialized.
//! @param	id	The joystick instance ID.
//! @return The GUID; zeroed on failure.
SDL_GUID Joystick::getGUIDForID(SDL_JoystickID id) noexcept
{
    return SDL_GetJoystickGUIDForID(id);
}

//! @details Needs the subsystem initialized.
//! @param	id	The joystick instance ID.
//! @return The vendor ID, or 0 if unavailable.
Uint16 Joystick::getVendorForID(SDL_JoystickID id) noexcept
{
    return SDL_GetJoystickVendorForID(id);
}

//! @details Needs the subsystem initialized.
//! @param	id	The joystick instance ID.
//! @return The product ID, or 0 if unavailable.
Uint16 Joystick::getProductForID(SDL_JoystickID id) noexcept
{
    return SDL_GetJoystickProductForID(id);
}

//! @details Needs the subsystem initialized.
//! @param	id	The joystick instance ID.
//! @return The product version, or 0 if unavailable.
Uint16 Joystick::getProductVersionForID(SDL_JoystickID id) noexcept
{
    return SDL_GetJoystickProductVersionForID(id);
}

//! @details Needs the subsystem initialized.
//! @param	id	The joystick instance ID.
//! @return The type; SDL_JOYSTICK_TYPE_UNKNOWN on failure.
SDL_JoystickType Joystick::getTypeForID(SDL_JoystickID id) noexcept
{
    return SDL_GetJoystickTypeForID(id);
}

//! @details Needs the subsystem initialized.
//! @param	id	The joystick instance ID.
//! @return true if virtual.
bool Joystick::isVirtual(SDL_JoystickID id) noexcept
{
    return SDL_IsJoystickVirtual(id);
}

//! @param	guid	The GUID.
//! @param	vendor	Receives the vendor ID, or nullptr.
//! @param	product	Receives the product ID, or nullptr.
//! @param	version	Receives the version, or nullptr.
//! @param	crc16	Receives the CRC16, or nullptr.
void Joystick::getGUIDInfo(SDL_GUID guid, Uint16 *vendor, Uint16 *product, Uint16 *version, Uint16 *crc16) noexcept
{
    SDL_GetJoystickGUIDInfo(guid, vendor, product, version, crc16);
}

//! @param	enabled	true to enable.
void Joystick::setEventsEnabled(bool enabled) noexcept
{
    SDL_SetJoystickEventsEnabled(enabled);
}

//! @return true if enabled.
bool Joystick::eventsEnabled() noexcept
{
    return SDL_JoystickEventsEnabled();
}

void Joystick::update() noexcept
{
    SDL_UpdateJoysticks();
}

//! @details The joystick owns it.
//! @return A borrowed Properties; empty if this Joystick is empty.
Properties Joystick::getProperties() const noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        SDL_InvalidParamError("joystick");
        return Properties();
    }
    return Properties::borrow(SDL_GetJoystickProperties(j));
}

//! @return The name; empty on failure.
std::string Joystick::getName() const noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        SDL_InvalidParamError("joystick");
        return std::string();
    }
    return toString(SDL_GetJoystickName(j));
}

//! @return The path; empty on failure.
std::string Joystick::getPath() const noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        SDL_InvalidParamError("joystick");
        return std::string();
    }
    return toString(SDL_GetJoystickPath(j));
}

//! @return The serial; empty if none or on failure.
std::string Joystick::getSerial() const noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        SDL_InvalidParamError("joystick");
        return std::string();
    }
    return toString(SDL_GetJoystickSerial(j));
}

//! @return The player index, or -1 if unset or on failure.
int Joystick::getPlayerIndex() const noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        SDL_InvalidParamError("joystick");
        return -1;
    }
    return SDL_GetJoystickPlayerIndex(j);
}

//! @param	playerIndex	The player index, or -1 to clear.
//! @return true on success.
bool Joystick::setPlayerIndex(int playerIndex) noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_SetJoystickPlayerIndex(j, playerIndex);
}

//! @return The GUID; zeroed on failure.
SDL_GUID Joystick::getGUID() const noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        SDL_InvalidParamError("joystick");
        return SDL_GUID{};
    }
    return SDL_GetJoystickGUID(j);
}

//! @return The vendor ID, or 0 if unavailable.
Uint16 Joystick::getVendor() const noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        SDL_InvalidParamError("joystick");
        return 0;
    }
    return SDL_GetJoystickVendor(j);
}

//! @return The product ID, or 0 if unavailable.
Uint16 Joystick::getProduct() const noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        SDL_InvalidParamError("joystick");
        return 0;
    }
    return SDL_GetJoystickProduct(j);
}

//! @return The product version, or 0 if unavailable.
Uint16 Joystick::getProductVersion() const noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        SDL_InvalidParamError("joystick");
        return 0;
    }
    return SDL_GetJoystickProductVersion(j);
}

//! @return The firmware version, or 0 if unavailable.
Uint16 Joystick::getFirmwareVersion() const noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        SDL_InvalidParamError("joystick");
        return 0;
    }
    return SDL_GetJoystickFirmwareVersion(j);
}

//! @return The type; SDL_JOYSTICK_TYPE_UNKNOWN on failure.
SDL_JoystickType Joystick::getType() const noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        SDL_InvalidParamError("joystick");
        return SDL_JOYSTICK_TYPE_UNKNOWN;
    }
    return SDL_GetJoystickType(j);
}

//! @return true if connected.
bool Joystick::isConnected() const noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_JoystickConnected(j);
}

//! @return The ID, or 0 on failure.
SDL_JoystickID Joystick::getID() const noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        SDL_InvalidParamError("joystick");
        return 0;
    }
    return SDL_GetJoystickID(j);
}

//! @return The count, or 0 on failure.
int Joystick::getNumAxes() const noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        SDL_InvalidParamError("joystick");
        return 0;
    }
    return SDL_GetNumJoystickAxes(j);
}

//! @return The count, or 0 on failure.
int Joystick::getNumBalls() const noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        SDL_InvalidParamError("joystick");
        return 0;
    }
    return SDL_GetNumJoystickBalls(j);
}

//! @return The count, or 0 on failure.
int Joystick::getNumHats() const noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        SDL_InvalidParamError("joystick");
        return 0;
    }
    return SDL_GetNumJoystickHats(j);
}

//! @return The count, or 0 on failure.
int Joystick::getNumButtons() const noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        SDL_InvalidParamError("joystick");
        return 0;
    }
    return SDL_GetNumJoystickButtons(j);
}

//! @param	axis	The axis index.
//! @return The position, or 0 on failure.
Sint16 Joystick::getAxis(int axis) const noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        SDL_InvalidParamError("joystick");
        return 0;
    }
    if (badIndex(axis, getNumAxes(), "axes"))
    {
        return 0;
    }
    return SDL_GetJoystickAxis(j, axis);
}

//! @param	axis	The axis index.
//! @param	state	Receives the initial position, or nullptr.
//! @return true if the axis has an initial position.
bool Joystick::getAxisInitialState(int axis, Sint16 *state) const noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    if (badIndex(axis, getNumAxes(), "axes"))
    {
        return false;
    }
    return SDL_GetJoystickAxisInitialState(j, axis, state);
}

//! @details The deltas are reset on each call.
//! @param	ball	The ball index.
//! @param	dx	Receives the x change, or nullptr.
//! @param	dy	Receives the y change, or nullptr.
//! @return true on success.
bool Joystick::getBall(int ball, int *dx, int *dy) noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    if (badIndex(ball, getNumBalls(), "balls"))
    {
        return false;
    }
    return SDL_GetJoystickBall(j, ball, dx, dy);
}

//! @param	hat	The hat index.
//! @return The SDL_HAT_* bits, or 0 on failure.
Uint8 Joystick::getHat(int hat) const noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        SDL_InvalidParamError("joystick");
        return 0;
    }
    if (badIndex(hat, getNumHats(), "hats"))
    {
        return 0;
    }
    return SDL_GetJoystickHat(j, hat);
}

//! @param	button	The button index.
//! @return true if pressed.
bool Joystick::getButton(int button) const noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    if (badIndex(button, getNumButtons(), "buttons"))
    {
        return false;
    }
    return SDL_GetJoystickButton(j, button);
}

//! @param	lowFrequency	The intensity of the low frequency motor.
//! @param	highFrequency	The intensity of the high frequency motor.
//! @param	durationMs	The duration in milliseconds.
//! @return true on success.
bool Joystick::rumble(Uint16 lowFrequency, Uint16 highFrequency, Uint32 durationMs) noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_RumbleJoystick(j, lowFrequency, highFrequency, durationMs);
}

//! @param	left	The intensity of the left trigger motor.
//! @param	right	The intensity of the right trigger motor.
//! @param	durationMs	The duration in milliseconds.
//! @return true on success.
bool Joystick::rumbleTriggers(Uint16 left, Uint16 right, Uint32 durationMs) noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_RumbleJoystickTriggers(j, left, right, durationMs);
}

//! @param	red	The red value.
//! @param	green	The green value.
//! @param	blue	The blue value.
//! @return true on success.
bool Joystick::setLED(Uint8 red, Uint8 green, Uint8 blue) noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_SetJoystickLED(j, red, green, blue);
}

//! @param	data	The data; may be nullptr only when size is 0.
//! @param	size	The size in bytes.
//! @return true on success.
bool Joystick::sendEffect(void const *data, int size) noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    if (size < 0)
    {
        return SDL_InvalidParamError("size");
    }
    if (data == nullptr && size > 0)
    {
        return SDL_InvalidParamError("data");
    }
    return SDL_SendJoystickEffect(j, data, size);
}

//! @return The state; SDL_JOYSTICK_CONNECTION_INVALID on failure.
SDL_JoystickConnectionState Joystick::getConnectionState() const noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        SDL_InvalidParamError("joystick");
        return SDL_JOYSTICK_CONNECTION_INVALID;
    }
    return SDL_GetJoystickConnectionState(j);
}

//! @param	percent	Receives the percentage (-1 if unknown or on failure), or nullptr.
//! @return The power state; SDL_POWERSTATE_ERROR on failure.
SDL_PowerState Joystick::getPowerInfo(int *percent) const noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        SDL_InvalidParamError("joystick");
        if (percent != nullptr)
        {
            *percent = -1;
        }
        return SDL_POWERSTATE_ERROR;
    }
    return SDL_GetJoystickPowerInfo(j, percent);
}

} // namespace Sdlx
