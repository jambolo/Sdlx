// A sensor opened for reading its data, with enumeration and queries by ID.

#pragma once

#include "Properties.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

namespace Sdlx {

namespace detail {
class ObjectState;
class SubsystemHold;
struct SubsystemHoldState;
} // namespace detail

//! An open sensor, such as an accelerometer or a gyroscope.
//!
//! Open a sensor with open, using an ID from getAll, then read its latest values with getData; getType tells what the
//! values mean. The values are updated when events are pumped, or by update. The static functions list the sensors and
//! describe a sensor by its ID before it is opened.
//!
//! A sensor stays open while anything has it open: opening a sensor that is already open gives the same sensor, which
//! is closed when the last of them closes it. A Sensor is move-only. One that opened its sensor, or was given it, keeps
//! it open and keeps the sensor subsystem initialized (initializing it if needed) until it is destroyed. A Sensor from
//! borrow or fromID uses a sensor that something else keeps open: it neither keeps the sensor open nor keeps the
//! subsystem initialized.
//!
//! When the sensor is closed, or after SDL_Quit, every Sensor that refers to it is empty: get returns nullptr and its
//! functions fail. A default-constructed, moved-from or released Sensor, or one whose sensor failed to open, is empty
//! too.
//!
//! Functions report failure with false, 0, -1, Sensor::Type::INVALID, or an empty string or vector; call SDL_GetError
//! for the reason.
//!
//! get returns the SDL_Sensor, for SDL functions that Sensor doesn't provide.
//!
//! @warning Do not call SDL_CloseSensor on the pointer that get returns.
//! @note Sensors exist only on some systems, such as phones and Windows PCs that have them. On Linux, which has no
//! sensor driver, getAll finds none.
//! @see SDL_Sensor
class Sensor {
  public:
    //! A type of sensor.
    //!
    //! @see SDL_SensorType
    enum class Type : std::underlying_type_t<SDL_SensorType> {
        //! Returned for an invalid sensor.
        INVALID = SDL_SENSOR_INVALID,
        //! Unknown sensor type.
        UNKNOWN = SDL_SENSOR_UNKNOWN,
        //! Accelerometer.
        ACCEL = SDL_SENSOR_ACCEL,
        //! Gyroscope.
        GYRO = SDL_SENSOR_GYRO,
        //! Accelerometer for left Joy-Con controller and Wii nunchuk.
        ACCEL_L = SDL_SENSOR_ACCEL_L,
        //! Gyroscope for left Joy-Con controller.
        GYRO_L = SDL_SENSOR_GYRO_L,
        //! Accelerometer for right Joy-Con controller.
        ACCEL_R = SDL_SENSOR_ACCEL_R,
        //! Gyroscope for right Joy-Con controller.
        GYRO_R = SDL_SENSOR_GYRO_R,
        //! The number of sensor types.
        COUNT = SDL_SENSOR_COUNT,
    };

    Sensor() noexcept = default;

    //! Takes ownership of an open sensor.
    //!
    //! @see SDL_CloseSensor
    explicit Sensor(SDL_Sensor *sensor) noexcept;

    //! Opens a sensor.
    //!
    //! @see SDL_OpenSensor
    [[nodiscard]] static Sensor open(SDL_SensorID id) noexcept;

    //! Makes a Sensor that uses a sensor without owning it.
    [[nodiscard]] static Sensor borrow(SDL_Sensor *sensor) noexcept;

    //! Makes a Sensor that uses an open sensor, found by its ID, without owning it.
    //!
    //! @see SDL_GetSensorFromID
    [[nodiscard]] static Sensor fromID(SDL_SensorID id) noexcept;

    //! Destroys the Sensor.
    //!
    //! @see SDL_CloseSensor
    ~Sensor();

    Sensor(Sensor const &) = delete;

    //! Not allowed: a Sensor is move-only.
    Sensor &operator=(Sensor const &) = delete;

    //! Moves a sensor from another Sensor.
    Sensor(Sensor &&other) noexcept;

    //! Replaces the sensor with one moved from another Sensor.
    //!
    //! @see SDL_CloseSensor
    Sensor &operator=(Sensor &&other) noexcept;

    //! Returns the sensor.
    SDL_Sensor *get() const noexcept;

    //! Tells whether the Sensor owns its sensor.
    //!
    //! A Sensor owns the sensor it opened or was given, and keeps it open until it is destroyed; one from borrow or
    //! fromID does not.
    //!
    //! @return true if the Sensor owns its sensor and is not empty.
    bool owns() const noexcept { return owns_ && get() != nullptr; }

    //! Gives up the sensor without closing it.
    SDL_Sensor *release() noexcept;

    //! Replaces the sensor with another.
    //!
    //! @see SDL_CloseSensor
    void reset(SDL_Sensor *sensor = nullptr) noexcept;

    //! Exchanges sensors with another Sensor.
    void swap(Sensor &other) noexcept;

    //! Exchanges two Sensors.
    //!
    //! It does what a.swap(b) does. It is found by argument-dependent lookup, so call it unqualified.
    //!
    //! @param a,b The Sensors to exchange
    friend void swap(Sensor &a, Sensor &b) noexcept { a.swap(b); }

    //! Tests whether the Sensor holds a sensor.
    //!
    //! A Sensor is empty if it was default-constructed, moved from, released or reset to nullptr, if its sensor failed
    //! to open, if the sensor has been closed, or after SDL_Quit.
    //!
    //! @return true if the Sensor holds a sensor.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Returns the IDs of the connected sensors.
    //!
    //! @see SDL_GetSensors
    static std::vector<SDL_SensorID> getAll() noexcept;

    //! Returns the name of a sensor.
    //!
    //! @see SDL_GetSensorNameForID
    static std::string getNameForID(SDL_SensorID id) noexcept;

    //! Returns the type of a sensor.
    //!
    //! @see SDL_GetSensorTypeForID
    static Type getTypeForID(SDL_SensorID id) noexcept;

    //! Returns the platform-dependent type of a sensor.
    //!
    //! @see SDL_GetSensorNonPortableTypeForID
    static int getNonPortableTypeForID(SDL_SensorID id) noexcept;

    //! Updates the values of the open sensors.
    //!
    //! @see SDL_UpdateSensors
    static void update() noexcept;

    //! Returns the sensor's properties.
    //!
    //! @see SDL_GetSensorProperties
    Properties getProperties() const noexcept;

    //! Returns the name of the sensor.
    //!
    //! @see SDL_GetSensorName
    std::string getName() const noexcept;

    //! Returns the type of the sensor.
    //!
    //! @see SDL_GetSensorType
    Type getType() const noexcept;

    //! Returns the platform-dependent type of the sensor.
    //!
    //! @see SDL_GetSensorNonPortableType
    int getNonPortableType() const noexcept;

    //! Returns the ID of the sensor.
    //!
    //! @see SDL_GetSensorID
    SDL_SensorID getID() const noexcept;

    //! Gets the latest values of the sensor.
    //!
    //! @see SDL_GetSensorData
    bool getData(float *data, int numValues) const noexcept;

    //! Returns the latest values of the sensor.
    //!
    //! @see SDL_GetSensorData
    std::vector<float> getData(int numValues) const noexcept;

  private:
    // Closes the owned reference if the sensor has not already been closed, then clears every field.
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
