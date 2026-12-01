// A sensor opened for reading its data, with enumeration and queries by ID.

#pragma once

#include "Properties.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace Sdlx
{

namespace detail
{
class ObjectState;
class SubsystemHold;
struct SubsystemHoldState;
} // namespace detail

//! A move-only owner of one SDL open reference to a sensor (SDL_Sensor), or a borrowed handle to a sensor someone
//! else keeps open.
//!
//! The owner holds the sensor subsystem for as long as it owns the reference. A Sensor reads as empty once SDL really
//! closes the sensor (the last reference closed, sensor quit or SDL_Quit) or after SDL_Quit; a dead owner makes no
//! close call.
//!
//! Sdlx makes the checks SDL makes only with CHECK_PARAM itself, with SDL messages. Failures return 0, false, an
//! empty string or the other SDL failure value, with the reason in SDL_GetError.
//!
//! @warning Real sensors exist only on some hosts (the Windows sensor driver); the Linux dummy driver has none.
class Sensor
{
  public:
    //! Makes an empty Sensor.
    Sensor() noexcept = default;

    //! Adopts one open reference to a sensor (from SDL_OpenSensor): this object closes it.
    explicit Sensor(SDL_Sensor *sensor) noexcept;

    //! Opens a sensor (wraps SDL_OpenSensor).
    [[nodiscard]] static Sensor open(SDL_SensorID id) noexcept;

    //! Wraps a sensor without owning it.
    [[nodiscard]] static Sensor borrow(SDL_Sensor *sensor) noexcept;

    //! Gets a borrowed handle to an open sensor by instance ID (wraps SDL_GetSensorFromID).
    [[nodiscard]] static Sensor fromID(SDL_SensorID id) noexcept;

    //! Closes the sensor reference if this object owns it and SDL has not closed it.
    ~Sensor();

    //! Not allowed: the reference has one owner.
    Sensor(Sensor const &) = delete;

    //! Not allowed: the reference has one owner.
    Sensor &operator=(Sensor const &) = delete;

    //! Takes the sensor of another Sensor, which is left empty.
    Sensor(Sensor &&other) noexcept;

    //! Closes the owned reference (wraps SDL_CloseSensor) and takes the sensor of another Sensor.
    Sensor &operator=(Sensor &&other) noexcept;

    //! Gets the sensor.
    SDL_Sensor *get() const noexcept;

    //! Tells whether this object owns an open reference.
    //!
    //! @return true for an owner of a live sensor.
    bool owns() const noexcept
    {
        return owns_ && get() != nullptr;
    }

    //! Gives up the sensor without closing it, and drops the observation and the subsystem hold.
    SDL_Sensor *release() noexcept;

    //! Closes the owned reference and adopts another, like the constructor (wraps SDL_CloseSensor).
    void reset(SDL_Sensor *sensor = nullptr) noexcept;

    //! Exchanges the sensors and ownership with another Sensor.
    void swap(Sensor &other) noexcept;

    //! Exchanges two Sensors.
    //!
    //! @param	a	The first Sensor.
    //! @param	b	The second Sensor.
    friend void swap(Sensor &a, Sensor &b) noexcept
    {
        a.swap(b);
    }

    //! Tells whether there is a sensor.
    //!
    //! @return true if get() is not nullptr.
    explicit operator bool() const noexcept
    {
        return get() != nullptr;
    }

    //! Gets the IDs of the attached sensors (wraps SDL_GetSensors).
    static std::vector<SDL_SensorID> getAll() noexcept;

    //! Gets the name of a sensor by ID (wraps SDL_GetSensorNameForID).
    static std::string getNameForID(SDL_SensorID id) noexcept;

    //! Gets the type of a sensor by ID (wraps SDL_GetSensorTypeForID).
    static SDL_SensorType getTypeForID(SDL_SensorID id) noexcept;

    //! Gets the platform-dependent type of a sensor by ID (wraps SDL_GetSensorNonPortableTypeForID).
    static int getNonPortableTypeForID(SDL_SensorID id) noexcept;

    //! Updates the open sensors (wraps SDL_UpdateSensors).
    static void update() noexcept;

    //! Gets the properties of the sensor (wraps SDL_GetSensorProperties).
    Properties getProperties() const noexcept;

    //! Gets the name of the sensor (wraps SDL_GetSensorName).
    std::string getName() const noexcept;

    //! Gets the type of the sensor (wraps SDL_GetSensorType).
    SDL_SensorType getType() const noexcept;

    //! Gets the platform-dependent type of the sensor (wraps SDL_GetSensorNonPortableType).
    int getNonPortableType() const noexcept;

    //! Gets the instance ID of the sensor (wraps SDL_GetSensorID).
    SDL_SensorID getID() const noexcept;

    //! Gets the current data of the sensor (wraps SDL_GetSensorData).
    bool getData(float *data, int numValues) const noexcept;

    //! Gets the current data of the sensor as a vector (wraps SDL_GetSensorData).
    std::vector<float> getData(int numValues) const noexcept;

  private:
    // Closes the owned reference if SDL has not, then clears every field.
    void destroy() noexcept;

    // Stores a sensor and its observation, or closes it when owned and the observation fails. hold is the subsystem
    // hold, empty for a borrowed handle.
    void take(SDL_Sensor *sensor, bool owns, detail::SubsystemHold hold) noexcept;

    SDL_Sensor *sensor_ = nullptr;                     // The sensor; nullptr if empty.
    bool owns_ = false;                                // Whether this object owns an open reference.
    std::uint64_t session_ = 0;                        // The session the sensor was taken in; 0 if empty.
    std::shared_ptr<detail::ObjectState> state_;       // Observes the destruction of the sensor properties.
    std::shared_ptr<detail::SubsystemHoldState> hold_; // The sensor subsystem hold of an owner.
};

} // namespace Sdlx
