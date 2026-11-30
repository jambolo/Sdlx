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

//! A move-only owner of one SDL open reference to a sensor, or a borrowed handle to a sensor someone else keeps open.
//! The owner holds the sensor subsystem for as long as it owns the reference. A Sensor reads as empty once SDL really
//! closes the sensor (the last reference closed, sensor quit or SDL_Quit) or after SDL_Quit (session check); a dead
//! owner makes no close call.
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

    //! Adopts one open reference to a sensor: this object closes it. It takes the sensor subsystem hold and observes
    //! the sensor; if either fails the reference is closed and the Sensor is empty.
    //!
    //! @param	sensor	The sensor, or nullptr for an empty Sensor.
    explicit Sensor(SDL_Sensor *sensor) noexcept;

    //! Opens a sensor. If the ID is already open SDL returns the same sensor and counts another reference. If the
    //! subsystem cannot be initialized, the sensor is not found or SDL fails, the result is empty and the reason is
    //! in SDL_GetError.
    //!
    //! @param	id	The sensor instance ID.
    //! @return The sensor, or an empty Sensor on failure.
    [[nodiscard]] static Sensor open(SDL_SensorID id) noexcept;

    //! Wraps a sensor without owning it. The handle observes the sensor and reads as empty once SDL closes it.
    //!
    //! @warning The handle holds nothing and never closes.
    //!
    //! @param	sensor	The sensor, or nullptr for an empty handle.
    //! @return A borrowed handle; empty if the observation cannot be set up.
    [[nodiscard]] static Sensor borrow(SDL_Sensor *sensor) noexcept;

    //! Gets a borrowed handle to an open sensor by instance ID.
    //!
    //! @warning The handle holds nothing and never closes.
    //!
    //! @param	id	The sensor instance ID.
    //! @return A borrowed handle; empty if the sensor is not open.
    [[nodiscard]] static Sensor fromID(SDL_SensorID id) noexcept;

    //! Closes the sensor reference if this object owns it and SDL has not closed it.
    ~Sensor();

    //! Not allowed: the reference has one owner.
    Sensor(Sensor const &) = delete;

    //! Not allowed: the reference has one owner.
    Sensor &operator=(Sensor const &) = delete;

    //! Takes the sensor of another Sensor, which is left empty.
    //!
    //! @param	other	The Sensor to take from.
    Sensor(Sensor &&other) noexcept;

    //! Closes the owned reference, then takes the sensor of another Sensor, which is left empty.
    //!
    //! @param	other	The Sensor to take from.
    //! @return This object.
    Sensor &operator=(Sensor &&other) noexcept;

    //! Gets the sensor.
    //!
    //! @return The sensor, or nullptr if empty or if SDL closed it.
    SDL_Sensor *get() const noexcept;

    //! Tells whether this object owns an open reference.
    //!
    //! @return true for an owner of a live sensor.
    bool owns() const noexcept
    {
        return owns_ && get() != nullptr;
    }

    //! Gives up the sensor without closing it, and drops the observation and the subsystem hold.
    //!
    //! @warning Releasing the last sensor hold quits the subsystem, which force-closes the released sensor.
    //!
    //! @return The sensor, or nullptr if empty. The caller owns the reference.
    SDL_Sensor *release() noexcept;

    //! Closes the owned reference and adopts another, like the constructor.
    //!
    //! @param	sensor	The new sensor, or nullptr to become empty.
    void reset(SDL_Sensor *sensor = nullptr) noexcept;

    //! Exchanges the sensors and ownership with another Sensor.
    //!
    //! @param	other	The Sensor to exchange with.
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

    //! Gets the IDs of the attached sensors. Needs the subsystem initialized.
    //!
    //! @return The IDs; empty on failure.
    static std::vector<SDL_SensorID> getAll() noexcept;

    //! Gets the name of a sensor by ID. Needs the subsystem initialized.
    //!
    //! @param	id	The sensor instance ID.
    //! @return The name; empty on failure.
    static std::string getNameForID(SDL_SensorID id) noexcept;

    //! Gets the type of a sensor by ID. Needs the subsystem initialized.
    //!
    //! @param	id	The sensor instance ID.
    //! @return The type, or SDL_SENSOR_INVALID on failure.
    static SDL_SensorType getTypeForID(SDL_SensorID id) noexcept;

    //! Gets the platform-dependent type of a sensor by ID. Needs the subsystem initialized.
    //!
    //! @param	id	The sensor instance ID.
    //! @return The platform-dependent type, or -1 on failure.
    static int getNonPortableTypeForID(SDL_SensorID id) noexcept;

    //! Updates the open sensors. Does nothing when the subsystem is down.
    static void update() noexcept;

    //! Gets the properties of the sensor. The result borrows SDL's properties and does not destroy them.
    //!
    //! @return The properties; empty on failure.
    Properties getProperties() const noexcept;

    //! Gets the name of the sensor.
    //!
    //! @return The name; empty on failure.
    std::string getName() const noexcept;

    //! Gets the type of the sensor.
    //!
    //! @return The type, or SDL_SENSOR_INVALID on failure.
    SDL_SensorType getType() const noexcept;

    //! Gets the platform-dependent type of the sensor.
    //!
    //! @return The platform-dependent type, or -1 on failure.
    int getNonPortableType() const noexcept;

    //! Gets the instance ID of the sensor.
    //!
    //! @return The ID, or 0 on failure.
    SDL_SensorID getID() const noexcept;

    //! Gets the current data of the sensor. SDL writes at most 16 values and leaves the rest untouched.
    //!
    //! @param	data	The buffer for the values.
    //! @param	numValues	The number of values to read.
    //! @return true on success, false on failure.
    bool getData(float *data, int numValues) const noexcept;

    //! Gets the current data of the sensor. SDL writes at most 16 values; entries past 16 stay 0.
    //!
    //! @param	numValues	The number of values to read, and the size of the result.
    //! @return The values; empty on failure.
    std::vector<float> getData(int numValues) const noexcept;

  private:
    //! Closes the owned reference if SDL has not, then clears every field.
    void destroy() noexcept;

    //! Stores a sensor and its observation, or closes it when owned and the observation fails.
    //!
    //! @param	sensor	The sensor.
    //! @param	owns	Whether this object owns an open reference.
    //! @param	hold	The subsystem hold, empty for a borrowed handle.
    void take(SDL_Sensor *sensor, bool owns, detail::SubsystemHold hold) noexcept;

    SDL_Sensor *sensor_ = nullptr;                     //!< The sensor; nullptr if empty.
    bool owns_ = false;                                //!< Whether this object owns an open reference.
    std::uint64_t session_ = 0;                        //!< The session the sensor was taken in; 0 if empty.
    std::shared_ptr<detail::ObjectState> state_;       //!< Observes the destruction of the sensor properties.
    std::shared_ptr<detail::SubsystemHoldState> hold_; //!< The sensor subsystem hold of an owner.
};

} // namespace Sdlx
