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

Joystick Joystick::borrow(SDL_Joystick *joystick) noexcept
{
    Joystick result;
    result.take(joystick, false, detail::SubsystemHold());
    return result;
}

Joystick Joystick::fromID(SDL_JoystickID id) noexcept
{
    return borrow(SDL_GetJoystickFromID(id));
}

Joystick Joystick::fromPlayerIndex(int playerIndex) noexcept
{
    return borrow(SDL_GetJoystickFromPlayerIndex(playerIndex));
}

Joystick::~Joystick()
{
    destroy();
}

Joystick::Joystick(Joystick &&other) noexcept
    : joystick_(std::exchange(other.joystick_, nullptr)), owns_(std::exchange(other.owns_, false)),
      state_(std::move(other.state_)), hold_(std::move(other.hold_))
{
}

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

SDL_Joystick *Joystick::get() const noexcept
{
    return (state_ && state_->alive()) ? joystick_ : nullptr;
}

SDL_Joystick *Joystick::release() noexcept
{
    SDL_Joystick *raw = get();
    joystick_ = nullptr;
    owns_ = false;
    state_.reset();
    hold_.reset();
    return raw;
}

void Joystick::reset(SDL_Joystick *joystick) noexcept
{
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

void Joystick::swap(Joystick &other) noexcept
{
    std::swap(joystick_, other.joystick_);
    std::swap(owns_, other.owns_);
    state_.swap(other.state_);
    hold_.swap(other.hold_);
}

bool Joystick::hasAny() noexcept
{
    return SDL_HasJoystick();
}

std::vector<SDL_JoystickID> Joystick::getAll() noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetJoysticks(&count), count);
}

std::string Joystick::getNameForID(SDL_JoystickID id) noexcept
{
    return toString(SDL_GetJoystickNameForID(id));
}

std::string Joystick::getPathForID(SDL_JoystickID id) noexcept
{
    return toString(SDL_GetJoystickPathForID(id));
}

int Joystick::getPlayerIndexForID(SDL_JoystickID id) noexcept
{
    return SDL_GetJoystickPlayerIndexForID(id);
}

SDL_GUID Joystick::getGUIDForID(SDL_JoystickID id) noexcept
{
    return SDL_GetJoystickGUIDForID(id);
}

Uint16 Joystick::getVendorForID(SDL_JoystickID id) noexcept
{
    return SDL_GetJoystickVendorForID(id);
}

Uint16 Joystick::getProductForID(SDL_JoystickID id) noexcept
{
    return SDL_GetJoystickProductForID(id);
}

Uint16 Joystick::getProductVersionForID(SDL_JoystickID id) noexcept
{
    return SDL_GetJoystickProductVersionForID(id);
}

SDL_JoystickType Joystick::getTypeForID(SDL_JoystickID id) noexcept
{
    return SDL_GetJoystickTypeForID(id);
}

bool Joystick::isVirtual(SDL_JoystickID id) noexcept
{
    return SDL_IsJoystickVirtual(id);
}

void Joystick::getGUIDInfo(SDL_GUID guid, Uint16 *vendor, Uint16 *product, Uint16 *version, Uint16 *crc16) noexcept
{
    SDL_GetJoystickGUIDInfo(guid, vendor, product, version, crc16);
}

void Joystick::setEventsEnabled(bool enabled) noexcept
{
    SDL_SetJoystickEventsEnabled(enabled);
}

bool Joystick::eventsEnabled() noexcept
{
    return SDL_JoystickEventsEnabled();
}

void Joystick::update() noexcept
{
    SDL_UpdateJoysticks();
}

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

bool Joystick::setPlayerIndex(int playerIndex) noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_SetJoystickPlayerIndex(j, playerIndex);
}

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

bool Joystick::isConnected() const noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_JoystickConnected(j);
}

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

bool Joystick::rumble(Uint16 lowFrequency, Uint16 highFrequency, Uint32 durationMs) noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_RumbleJoystick(j, lowFrequency, highFrequency, durationMs);
}

bool Joystick::rumbleTriggers(Uint16 left, Uint16 right, Uint32 durationMs) noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_RumbleJoystickTriggers(j, left, right, durationMs);
}

bool Joystick::setLED(Uint8 red, Uint8 green, Uint8 blue) noexcept
{
    SDL_Joystick *j = get();
    if (j == nullptr)
    {
        return SDL_InvalidParamError("joystick");
    }
    return SDL_SetJoystickLED(j, red, green, blue);
}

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
