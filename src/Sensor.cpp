#include "Sensor.h"

#include "Lifetime.h"
#include "Take.h"

#include <new>
#include <utility>

namespace Sdlx
{

namespace
{

std::string toString(char const *text)
{
    if (text == nullptr)
    {
        return std::string();
    }
    try
    {
        return std::string(text);
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return std::string();
    }
}

} // namespace

void Sensor::take(SDL_Sensor *sensor, bool owns, detail::SubsystemHold hold) noexcept
{
    if (sensor == nullptr)
    {
        return;
    }
    std::uint64_t const session = detail::currentSession();
    std::shared_ptr<detail::ObjectState> state = detail::getObjectState(SDL_GetSensorProperties(sensor));
    if (session == 0 || !state)
    {
        if (owns)
        {
            SDL_CloseSensor(sensor);
        }
        return; // hold is dropped after the close
    }
    sensor_ = sensor;
    owns_ = owns;
    session_ = session;
    state_ = std::move(state);
    hold_ = std::move(hold);
}

Sensor::Sensor(SDL_Sensor *sensor) noexcept
{
    if (sensor == nullptr)
    {
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_SENSOR);
    if (!hold)
    {
        SDL_CloseSensor(sensor);
        return;
    }
    take(sensor, true, std::move(hold));
}

Sensor Sensor::open(SDL_SensorID id) noexcept
{
    detail::SubsystemHold hold(SDL_INIT_SENSOR);
    if (!hold)
    {
        return Sensor();
    }
    SDL_Sensor *raw = SDL_OpenSensor(id);
    if (raw == nullptr)
    {
        return Sensor();
    }
    Sensor result;
    result.take(raw, true, std::move(hold));
    return result;
}

Sensor Sensor::borrow(SDL_Sensor *sensor) noexcept
{
    Sensor result;
    result.take(sensor, false, detail::SubsystemHold());
    return result;
}

Sensor Sensor::fromID(SDL_SensorID id) noexcept
{
    return borrow(SDL_GetSensorFromID(id));
}

Sensor::~Sensor()
{
    destroy();
}

Sensor::Sensor(Sensor &&other) noexcept
    : sensor_(std::exchange(other.sensor_, nullptr)), owns_(std::exchange(other.owns_, false)),
      session_(std::exchange(other.session_, 0)), state_(std::move(other.state_)), hold_(std::move(other.hold_))
{
}

Sensor &Sensor::operator=(Sensor &&other) noexcept
{
    if (this != &other)
    {
        destroy();
        sensor_ = std::exchange(other.sensor_, nullptr);
        owns_ = std::exchange(other.owns_, false);
        session_ = std::exchange(other.session_, 0);
        state_ = std::move(other.state_);
        hold_ = std::move(other.hold_);
    }
    return *this;
}

void Sensor::destroy() noexcept
{
    SDL_Sensor *raw = get();
    if (owns_ && raw != nullptr)
    {
        SDL_CloseSensor(raw);
    }
    sensor_ = nullptr;
    owns_ = false;
    session_ = 0;
    state_.reset();
    hold_.reset(); // Last: it may quit the subsystem
}

SDL_Sensor *Sensor::get() const noexcept
{
    return (state_ && state_->alive() && detail::isCurrentSession(session_)) ? sensor_ : nullptr;
}

SDL_Sensor *Sensor::release() noexcept
{
    SDL_Sensor *raw = get();
    sensor_ = nullptr;
    owns_ = false;
    session_ = 0;
    state_.reset();
    hold_.reset();
    return raw;
}

void Sensor::reset(SDL_Sensor *sensor) noexcept
{
    destroy();
    if (sensor == nullptr)
    {
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_SENSOR);
    if (!hold)
    {
        SDL_CloseSensor(sensor);
        return;
    }
    take(sensor, true, std::move(hold));
}

void Sensor::swap(Sensor &other) noexcept
{
    std::swap(sensor_, other.sensor_);
    std::swap(owns_, other.owns_);
    std::swap(session_, other.session_);
    state_.swap(other.state_);
    hold_.swap(other.hold_);
}

std::vector<SDL_SensorID> Sensor::getAll() noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetSensors(&count), count);
}

std::string Sensor::getNameForID(SDL_SensorID id) noexcept
{
    return toString(SDL_GetSensorNameForID(id));
}

SDL_SensorType Sensor::getTypeForID(SDL_SensorID id) noexcept
{
    return SDL_GetSensorTypeForID(id);
}

int Sensor::getNonPortableTypeForID(SDL_SensorID id) noexcept
{
    return SDL_GetSensorNonPortableTypeForID(id);
}

void Sensor::update() noexcept
{
    SDL_UpdateSensors();
}

Properties Sensor::getProperties() const noexcept
{
    SDL_Sensor *s = get();
    if (s == nullptr)
    {
        SDL_InvalidParamError("sensor");
        return Properties();
    }
    return Properties::borrow(SDL_GetSensorProperties(s));
}

std::string Sensor::getName() const noexcept
{
    SDL_Sensor *s = get();
    if (s == nullptr)
    {
        SDL_InvalidParamError("sensor");
        return std::string();
    }
    return toString(SDL_GetSensorName(s));
}

SDL_SensorType Sensor::getType() const noexcept
{
    SDL_Sensor *s = get();
    if (s == nullptr)
    {
        SDL_InvalidParamError("sensor");
        return SDL_SENSOR_INVALID;
    }
    return SDL_GetSensorType(s);
}

int Sensor::getNonPortableType() const noexcept
{
    SDL_Sensor *s = get();
    if (s == nullptr)
    {
        SDL_InvalidParamError("sensor");
        return -1;
    }
    return SDL_GetSensorNonPortableType(s);
}

SDL_SensorID Sensor::getID() const noexcept
{
    SDL_Sensor *s = get();
    if (s == nullptr)
    {
        SDL_InvalidParamError("sensor");
        return 0;
    }
    return SDL_GetSensorID(s);
}

bool Sensor::getData(float *data, int numValues) const noexcept
{
    SDL_Sensor *s = get();
    if (s == nullptr)
    {
        return SDL_InvalidParamError("sensor");
    }
    if (numValues < 0)
    {
        return SDL_InvalidParamError("num_values");
    }
    if (data == nullptr)
    {
        return SDL_InvalidParamError("data");
    }
    return SDL_GetSensorData(s, data, numValues);
}

std::vector<float> Sensor::getData(int numValues) const noexcept
{
    SDL_Sensor *s = get();
    if (s == nullptr)
    {
        SDL_InvalidParamError("sensor");
        return {};
    }
    if (numValues < 0)
    {
        SDL_InvalidParamError("num_values");
        return {};
    }
    std::vector<float> values;
    try
    {
        values.assign(static_cast<std::size_t>(numValues), 0.0f);
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return {};
    }
    if (!SDL_GetSensorData(s, values.data(), numValues))
    {
        return {};
    }
    return values;
}

} // namespace Sdlx
