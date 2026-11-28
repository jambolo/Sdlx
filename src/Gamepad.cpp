#include "Gamepad.h"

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

// SDL validates the gamepad only with CHECK_PARAM, so every member refuses an empty handle itself.
bool valid(SDL_Gamepad *gamepad)
{
    if (gamepad == nullptr)
    {
        SDL_InvalidParamError("gamepad");
        return false;
    }
    return true;
}

bool isZero(SDL_GUID const &guid)
{
    for (Uint8 byte : guid.data)
    {
        if (byte != 0)
        {
            return false;
        }
    }
    return true;
}

// Fails an open: keeps SDL's message while the hold is released, since releasing it may quit the subsystem and clear
// the error.
void releaseKeepingError(detail::SubsystemHold &hold)
{
    char buffer[512];
    SDL_strlcpy(buffer, SDL_GetError(), sizeof(buffer));
    hold.reset();
    SDL_SetError("%s", buffer);
}

} // namespace

Gamepad::Gamepad(SDL_Gamepad *gamepad) noexcept
{
    if (gamepad == nullptr)
    {
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_GAMEPAD);
    std::uint64_t const session = hold ? detail::currentSession() : 0;
    if (!hold || session == 0)
    {
        SDL_CloseGamepad(gamepad); // Before the hold is dropped
        return;
    }
    gamepad_ = gamepad;
    session_ = session;
    owns_ = true;
    hold_ = std::move(hold);
}

Gamepad::Gamepad(Gamepad const &other) noexcept
{
    SDL_Gamepad *raw = other.get();
    if (raw == nullptr)
    {
        return;
    }
    if (!other.owns_)
    {
        gamepad_ = raw;
        session_ = other.session_;
        return;
    }
    SDL_Gamepad *reopened = SDL_OpenGamepad(SDL_GetGamepadID(raw));
    if (reopened == nullptr)
    {
        return;
    }
    gamepad_ = reopened;
    session_ = other.session_;
    owns_ = true;
    hold_ = other.hold_;
}

Gamepad &Gamepad::operator=(Gamepad const &other) noexcept
{
    Gamepad copy(other);
    swap(copy);
    return *this;
}

Gamepad::Gamepad(Gamepad &&other) noexcept
    : gamepad_(std::exchange(other.gamepad_, nullptr)), session_(std::exchange(other.session_, 0)),
      owns_(std::exchange(other.owns_, false)), hold_(std::move(other.hold_))
{
}

Gamepad &Gamepad::operator=(Gamepad &&other) noexcept
{
    Gamepad moved(std::move(other));
    swap(moved);
    return *this;
}

Gamepad::~Gamepad()
{
    if (owns_ && get() != nullptr)
    {
        SDL_CloseGamepad(gamepad_);
    }
    // The hold is dropped after the close
}

Gamepad Gamepad::open(SDL_JoystickID id) noexcept
{
    detail::SubsystemHold hold(SDL_INIT_GAMEPAD);
    if (!hold)
    {
        return Gamepad();
    }
    std::uint64_t const session = detail::currentSession();
    if (session == 0)
    {
        return Gamepad();
    }
    SDL_Gamepad *raw = SDL_OpenGamepad(id);
    if (raw == nullptr)
    {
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

Gamepad Gamepad::share(SDL_Gamepad *gamepad) noexcept
{
    if (gamepad == nullptr)
    {
        return Gamepad();
    }
    return open(SDL_GetGamepadID(gamepad));
}

Gamepad Gamepad::borrow(SDL_Gamepad *gamepad) noexcept
{
    Gamepad result;
    if (gamepad == nullptr)
    {
        return result;
    }
    std::uint64_t const session = detail::currentSession();
    if (session == 0)
    {
        return result;
    }
    result.gamepad_ = gamepad;
    result.session_ = session;
    return result;
}

Gamepad Gamepad::fromID(SDL_JoystickID id) noexcept
{
    return borrow(SDL_GetGamepadFromID(id));
}

Gamepad Gamepad::fromPlayerIndex(int playerIndex) noexcept
{
    return borrow(SDL_GetGamepadFromPlayerIndex(playerIndex));
}

SDL_Gamepad *Gamepad::get() const noexcept
{
    return gamepad_ != nullptr && detail::isCurrentSession(session_) ? gamepad_ : nullptr;
}

SDL_Gamepad *Gamepad::release() noexcept
{
    SDL_Gamepad *raw = get();
    gamepad_ = nullptr;
    session_ = 0;
    owns_ = false;
    hold_.reset();
    return raw;
}

void Gamepad::reset(SDL_Gamepad *gamepad) noexcept
{
    Gamepad adopted(gamepad);
    adopted.swap(*this);
}

void Gamepad::swap(Gamepad &other) noexcept
{
    std::swap(gamepad_, other.gamepad_);
    std::swap(session_, other.session_);
    std::swap(owns_, other.owns_);
    hold_.swap(other.hold_);
}

Joystick Gamepad::getJoystick() const noexcept
{
    SDL_Gamepad *g = get();
    if (!valid(g))
    {
        return Joystick();
    }
    return Joystick::borrow(SDL_GetGamepadJoystick(g));
}

Properties Gamepad::getProperties() const noexcept
{
    SDL_Gamepad *g = get();
    if (!valid(g))
    {
        return Properties();
    }
    return Properties::borrow(SDL_GetGamepadProperties(g));
}

SDL_JoystickID Gamepad::getID() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadID(g) : 0;
}

std::string Gamepad::getName() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? toString(SDL_GetGamepadName(g)) : std::string();
}

std::string Gamepad::getPath() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? toString(SDL_GetGamepadPath(g)) : std::string();
}

std::string Gamepad::getSerial() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? toString(SDL_GetGamepadSerial(g)) : std::string();
}

SDL_GamepadType Gamepad::getType() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadType(g) : SDL_GAMEPAD_TYPE_UNKNOWN;
}

SDL_GamepadType Gamepad::getRealType() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetRealGamepadType(g) : SDL_GAMEPAD_TYPE_UNKNOWN;
}

int Gamepad::getPlayerIndex() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadPlayerIndex(g) : -1;
}

bool Gamepad::setPlayerIndex(int playerIndex) noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) && SDL_SetGamepadPlayerIndex(g, playerIndex);
}

Uint16 Gamepad::getVendor() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadVendor(g) : Uint16(0);
}

Uint16 Gamepad::getProduct() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadProduct(g) : Uint16(0);
}

Uint16 Gamepad::getProductVersion() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadProductVersion(g) : Uint16(0);
}

Uint16 Gamepad::getFirmwareVersion() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadFirmwareVersion(g) : Uint16(0);
}

Uint64 Gamepad::getSteamHandle() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadSteamHandle(g) : Uint64(0);
}

SDL_JoystickConnectionState Gamepad::getConnectionState() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadConnectionState(g) : SDL_JOYSTICK_CONNECTION_INVALID;
}

SDL_PowerState Gamepad::getPowerInfo(int *percent) const noexcept
{
    SDL_Gamepad *g = get();
    if (!valid(g))
    {
        if (percent != nullptr)
        {
            *percent = -1;
        }
        return SDL_POWERSTATE_ERROR;
    }
    return SDL_GetGamepadPowerInfo(g, percent);
}

bool Gamepad::isConnected() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) && SDL_GamepadConnected(g);
}

std::string Gamepad::getMapping() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? detail::takeString(SDL_GetGamepadMapping(g)) : std::string();
}

std::vector<SDL_GamepadBinding> Gamepad::getBindings() const noexcept
{
    SDL_Gamepad *g = get();
    if (!valid(g))
    {
        return {};
    }
    int count = 0;
    return detail::takeArray(SDL_GetGamepadBindings(g, &count), count,
                             [](SDL_GamepadBinding *binding) { return *binding; });
}

bool Gamepad::hasAxis(SDL_GamepadAxis axis) const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) && SDL_GamepadHasAxis(g, axis);
}

Sint16 Gamepad::getAxis(SDL_GamepadAxis axis) const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadAxis(g, axis) : Sint16(0);
}

bool Gamepad::hasButton(SDL_GamepadButton button) const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) && SDL_GamepadHasButton(g, button);
}

bool Gamepad::getButton(SDL_GamepadButton button) const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) && SDL_GetGamepadButton(g, button);
}

SDL_GamepadButtonLabel Gamepad::getButtonLabel(SDL_GamepadButton button) const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadButtonLabel(g, button) : SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN;
}

std::string Gamepad::getAppleSFSymbolsNameForButton(SDL_GamepadButton button) const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? toString(SDL_GetGamepadAppleSFSymbolsNameForButton(g, button)) : std::string();
}

std::string Gamepad::getAppleSFSymbolsNameForAxis(SDL_GamepadAxis axis) const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? toString(SDL_GetGamepadAppleSFSymbolsNameForAxis(g, axis)) : std::string();
}

int Gamepad::getNumTouchpads() const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetNumGamepadTouchpads(g) : 0;
}

int Gamepad::getNumTouchpadFingers(int touchpad) const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetNumGamepadTouchpadFingers(g, touchpad) : 0;
}

bool Gamepad::getTouchpadFinger(int touchpad, int finger, bool *down, float *x, float *y, float *pressure) const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) && SDL_GetGamepadTouchpadFinger(g, touchpad, finger, down, x, y, pressure);
}

bool Gamepad::hasSensor(SDL_SensorType type) const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) && SDL_GamepadHasSensor(g, type);
}

bool Gamepad::setSensorEnabled(SDL_SensorType type, bool enabled) noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) && SDL_SetGamepadSensorEnabled(g, type, enabled);
}

bool Gamepad::isSensorEnabled(SDL_SensorType type) const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) && SDL_GamepadSensorEnabled(g, type);
}

float Gamepad::getSensorDataRate(SDL_SensorType type) const noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) ? SDL_GetGamepadSensorDataRate(g, type) : 0.0f;
}

bool Gamepad::getSensorData(SDL_SensorType type, float *data, int numValues) const noexcept
{
    SDL_Gamepad *g = get();
    if (!valid(g))
    {
        return false;
    }
    if (numValues < 0)
    {
        return SDL_InvalidParamError("num_values");
    }
    if (data == nullptr)
    {
        return SDL_InvalidParamError("data");
    }
    return SDL_GetGamepadSensorData(g, type, data, numValues);
}

bool Gamepad::rumble(Uint16 lowFrequency, Uint16 highFrequency, Uint32 durationMs) noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) && SDL_RumbleGamepad(g, lowFrequency, highFrequency, durationMs);
}

bool Gamepad::rumbleTriggers(Uint16 left, Uint16 right, Uint32 durationMs) noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) && SDL_RumbleGamepadTriggers(g, left, right, durationMs);
}

bool Gamepad::setLED(Uint8 red, Uint8 green, Uint8 blue) noexcept
{
    SDL_Gamepad *g = get();
    return valid(g) && SDL_SetGamepadLED(g, red, green, blue);
}

bool Gamepad::sendEffect(void const *data, int size) noexcept
{
    SDL_Gamepad *g = get();
    if (!valid(g))
    {
        return false;
    }
    if (size < 0)
    {
        return SDL_InvalidParamError("size");
    }
    if (data == nullptr && size > 0)
    {
        return SDL_InvalidParamError("data");
    }
    return SDL_SendGamepadEffect(g, data, size);
}

bool Gamepad::hasAny() noexcept
{
    return SDL_HasGamepad();
}

std::vector<SDL_JoystickID> Gamepad::getAll() noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetGamepads(&count), count);
}

bool Gamepad::isGamepad(SDL_JoystickID id) noexcept
{
    return SDL_IsGamepad(id);
}

std::string Gamepad::getNameForID(SDL_JoystickID id) noexcept
{
    return toString(SDL_GetGamepadNameForID(id));
}

std::string Gamepad::getPathForID(SDL_JoystickID id) noexcept
{
    return toString(SDL_GetGamepadPathForID(id));
}

int Gamepad::getPlayerIndexForID(SDL_JoystickID id) noexcept
{
    return SDL_GetGamepadPlayerIndexForID(id);
}

SDL_GUID Gamepad::getGUIDForID(SDL_JoystickID id) noexcept
{
    return SDL_GetGamepadGUIDForID(id);
}

Uint16 Gamepad::getVendorForID(SDL_JoystickID id) noexcept
{
    return SDL_GetGamepadVendorForID(id);
}

Uint16 Gamepad::getProductForID(SDL_JoystickID id) noexcept
{
    return SDL_GetGamepadProductForID(id);
}

Uint16 Gamepad::getProductVersionForID(SDL_JoystickID id) noexcept
{
    return SDL_GetGamepadProductVersionForID(id);
}

SDL_GamepadType Gamepad::getTypeForID(SDL_JoystickID id) noexcept
{
    return SDL_GetGamepadTypeForID(id);
}

SDL_GamepadType Gamepad::getRealTypeForID(SDL_JoystickID id) noexcept
{
    return SDL_GetRealGamepadTypeForID(id);
}

std::string Gamepad::getMappingForID(SDL_JoystickID id) noexcept
{
    return detail::takeString(SDL_GetGamepadMappingForID(id));
}

void Gamepad::setEventsEnabled(bool enabled) noexcept
{
    SDL_SetGamepadEventsEnabled(enabled);
}

bool Gamepad::eventsEnabled() noexcept
{
    return SDL_GamepadEventsEnabled();
}

void Gamepad::update() noexcept
{
    SDL_UpdateGamepads();
}

SDL_GamepadType Gamepad::getTypeFromString(char const *str) noexcept
{
    return SDL_GetGamepadTypeFromString(str);
}

std::string Gamepad::getStringForType(SDL_GamepadType type) noexcept
{
    return toString(SDL_GetGamepadStringForType(type));
}

SDL_GamepadAxis Gamepad::getAxisFromString(char const *str) noexcept
{
    return SDL_GetGamepadAxisFromString(str);
}

std::string Gamepad::getStringForAxis(SDL_GamepadAxis axis) noexcept
{
    return toString(SDL_GetGamepadStringForAxis(axis));
}

SDL_GamepadButton Gamepad::getButtonFromString(char const *str) noexcept
{
    return SDL_GetGamepadButtonFromString(str);
}

std::string Gamepad::getStringForButton(SDL_GamepadButton button) noexcept
{
    return toString(SDL_GetGamepadStringForButton(button));
}

SDL_GamepadButtonLabel Gamepad::getButtonLabelForType(SDL_GamepadType type, SDL_GamepadButton button) noexcept
{
    return SDL_GetGamepadButtonLabelForType(type, button);
}

int Gamepad::addMapping(char const *mapping) noexcept
{
    if (mapping == nullptr)
    {
        SDL_InvalidParamError("mappingString");
        return -1;
    }
    return SDL_AddGamepadMapping(mapping);
}

int Gamepad::addMappingsFromFile(char const *file) noexcept
{
    if (file == nullptr || *file == '\0')
    {
        SDL_InvalidParamError("file");
        return -1;
    }
    return SDL_AddGamepadMappingsFromFile(file);
}

int Gamepad::addMappingsFromFile(IOStream &src) noexcept
{
    SDL_IOStream *raw = src.get();
    if (raw == nullptr)
    {
        SDL_InvalidParamError("src");
        return -1;
    }
    return SDL_AddGamepadMappingsFromIO(raw, false);
}

int Gamepad::addMappingsFromFile(IOStream &&src) noexcept
{
    IOStream stream(std::move(src));
    int result = addMappingsFromFile(stream);
    stream.close();
    return result;
}

bool Gamepad::reloadMappings() noexcept
{
    return SDL_ReloadGamepadMappings();
}

std::vector<std::string> Gamepad::getMappings() noexcept
{
    int count = 0;
    return detail::takeStrings(SDL_GetGamepadMappings(&count), count);
}

std::string Gamepad::getMappingForGUID(SDL_GUID guid) noexcept
{
    return detail::takeString(SDL_GetGamepadMappingForGUID(guid));
}

bool Gamepad::setMapping(SDL_JoystickID id, char const *mapping) noexcept
{
    if (isZero(SDL_GetJoystickGUIDForID(id)))
    {
        return SDL_InvalidParamError("instance_id");
    }
    return SDL_SetGamepadMapping(id, mapping);
}

} // namespace Sdlx
