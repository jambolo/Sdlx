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

//! @details The sensor subsystem is held while the reference is owned, and the sensor is observed. If either fails the
//! reference is closed and the Sensor is empty.
//! @param	sensor	The sensor, or nullptr for an empty Sensor.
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

//! @details If the ID is already open the same sensor is returned and another reference is counted. If the subsystem
//! cannot be initialized, the sensor is not found or the open fails, the result is empty and the reason is in
//! SDL_GetError.
//! @param	id	The sensor instance ID.
//! @return The sensor, or an empty Sensor on failure.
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

//! @details The handle observes the sensor and reads as empty once the sensor is closed.
//! @param	sensor	The sensor, or nullptr for an empty handle.
//! @return A borrowed handle; empty if the observation cannot be set up.
//! @warning The handle holds nothing and never closes.
Sensor Sensor::borrow(SDL_Sensor *sensor) noexcept
{
    Sensor result;
    result.take(sensor, false, detail::SubsystemHold());
    return result;
}

//! @param	id	The sensor instance ID.
//! @return A borrowed handle; empty if the sensor is not open.
//! @warning The handle holds nothing and never closes.
Sensor Sensor::fromID(SDL_SensorID id) noexcept
{
    return borrow(SDL_GetSensorFromID(id));
}

//! @see SDL_CloseSensor
Sensor::~Sensor()
{
    destroy();
}

//! @param	other	The Sensor to take from.
Sensor::Sensor(Sensor &&other) noexcept
    : sensor_(std::exchange(other.sensor_, nullptr)), owns_(std::exchange(other.owns_, false)),
      session_(std::exchange(other.session_, 0)), state_(std::move(other.state_)), hold_(std::move(other.hold_))
{
}

//! @param	other	The Sensor to take from; it is left empty.
//! @return This object.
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

//! @return The sensor, or nullptr if empty or if the sensor was closed.
SDL_Sensor *Sensor::get() const noexcept
{
    return (state_ && state_->alive() && detail::isCurrentSession(session_)) ? sensor_ : nullptr;
}

//! @return The sensor, or nullptr if empty. The caller owns the reference.
//! @warning Releasing the last sensor hold quits the subsystem, which force-closes the released sensor.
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

//! @details Does nothing if this is an owner of the sensor already.
//! @param	sensor	The new sensor, or nullptr to become empty.
//! @warning   Don't pass the sensor this Sensor owns with a reference of its own (from SDL_OpenSensor); that
//!            reference is never closed.
void Sensor::reset(SDL_Sensor *sensor) noexcept
{
    // Closing first would release this Sensor's only reference and leave it adopting a freed pointer.
    if (sensor != nullptr && owns_ && sensor == get())
    {
        return;
    }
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

//! @param	other	The Sensor to exchange with.
void Sensor::swap(Sensor &other) noexcept
{
    std::swap(sensor_, other.sensor_);
    std::swap(owns_, other.owns_);
    std::swap(session_, other.session_);
    state_.swap(other.state_);
    hold_.swap(other.hold_);
}

//! @details Needs the subsystem initialized.
//! @return The IDs; empty on failure.
std::vector<SDL_SensorID> Sensor::getAll() noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetSensors(&count), count);
}

//! @details Needs the subsystem initialized.
//! @param	id	The sensor instance ID.
//! @return The name; empty on failure.
std::string Sensor::getNameForID(SDL_SensorID id) noexcept
{
    return toString(SDL_GetSensorNameForID(id));
}

//! @details Needs the subsystem initialized.
//! @param	id	The sensor instance ID.
//! @return The type, or SDL_SENSOR_INVALID on failure.
SDL_SensorType Sensor::getTypeForID(SDL_SensorID id) noexcept
{
    return SDL_GetSensorTypeForID(id);
}

//! @details Needs the subsystem initialized.
//! @param	id	The sensor instance ID.
//! @return The platform-dependent type, or -1 on failure.
int Sensor::getNonPortableTypeForID(SDL_SensorID id) noexcept
{
    return SDL_GetSensorNonPortableTypeForID(id);
}

//! @details Does nothing when the subsystem is down.
void Sensor::update() noexcept
{
    SDL_UpdateSensors();
}

//! @details The result borrows the sensor's properties and does not destroy them.
//! @return The properties; empty on failure.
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

//! @return The name; empty on failure.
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

//! @return The type, or SDL_SENSOR_INVALID on failure.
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

//! @return The platform-dependent type, or -1 on failure.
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

//! @return The ID, or 0 on failure.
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

//! @details At most 16 values are written and the rest are left untouched.
//! @param	data	The buffer for the values.
//! @param	numValues	The number of values to read.
//! @return true on success, false on failure.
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

//! @details At most 16 values are written; entries past 16 stay 0.
//! @param	numValues	The number of values to read, and the size of the result.
//! @return The values; empty on failure.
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
