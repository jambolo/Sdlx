#include "Sensor.h"

#include "Lifetime.h"
#include "Take.h"

#include <new>
#include <utility>

namespace Sdlx {

namespace {

std::string toString(char const *text) {
    if (text == nullptr) {
        return std::string();
    }
    try {
        return std::string(text);
    } catch (std::bad_alloc const &) {
        SDL_OutOfMemory();
        return std::string();
    }
}

} // namespace

void Sensor::take(SDL_Sensor *sensor, bool owns, detail::SubsystemHold hold) noexcept {
    if (sensor == nullptr) {
        return;
    }
    std::uint64_t const session = detail::currentSession();
    std::shared_ptr<detail::ObjectState> state = detail::getObjectState(SDL_GetSensorProperties(sensor));
    if (session == 0 || !state) {
        if (owns) {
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

//! @details The Sensor takes over one opening of the sensor, from SDL_OpenSensor, and closes it when it is destroyed;
//! the sensor stays open while anything else has it open too. The Sensor keeps the sensor subsystem initialized until
//! then. With nullptr, the Sensor is empty.
//!
//! On failure (when the sensor subsystem cannot be kept initialized, for example), the sensor is closed once and the
//! Sensor is empty; call SDL_GetError for the reason.
//!
//! @param sensor The sensor, or nullptr for an empty Sensor
//! @warning Do not close the sensor with SDL_CloseSensor afterward; the Sensor closes it.
Sensor::Sensor(SDL_Sensor *sensor) noexcept {
    if (sensor == nullptr) {
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_SENSOR);
    if (!hold) {
        SDL_CloseSensor(sensor);
        return;
    }
    take(sensor, true, std::move(hold));
}

//! @details If the sensor is already open, the result uses the same sensor, which then stays open until every Sensor
//! that opened it is gone. The sensor subsystem is initialized if it isn't already, and stays initialized while the
//! Sensor exists.
//!
//! If the subsystem cannot be initialized, the sensor is not found or opening it fails, the result is empty; call
//! SDL_GetError for the reason.
//!
//! @param id The ID of the sensor, from getAll
//! @return The sensor, or an empty Sensor on failure.
Sensor Sensor::open(SDL_SensorID id) noexcept {
    detail::SubsystemHold hold(SDL_INIT_SENSOR);
    if (!hold) {
        return Sensor();
    }
    SDL_Sensor *raw = SDL_OpenSensor(id);
    if (raw == nullptr) {
        return Sensor();
    }
    Sensor result;
    result.take(raw, true, std::move(hold));
    return result;
}

//! @details Use it to call Sensor functions on a sensor that something else keeps open. The result never closes the
//! sensor and does not keep the sensor subsystem initialized. It becomes empty when the sensor is closed.
//!
//! @param sensor The open sensor, or nullptr for an empty Sensor
//! @return The Sensor that uses the sensor, or an empty Sensor on failure (when memory runs out, for example); call
//!         SDL_GetError for the reason.
Sensor Sensor::borrow(SDL_Sensor *sensor) noexcept {
    Sensor result;
    result.take(sensor, false, detail::SubsystemHold());
    return result;
}

//! @details It finds a sensor that is already open, as borrow does for a pointer: the result never closes the sensor,
//! does not keep the sensor subsystem initialized, and becomes empty when the sensor is closed.
//!
//! @param id The ID of the sensor
//! @return The Sensor that uses the sensor, or an empty Sensor if the sensor is not open or on failure.
Sensor Sensor::fromID(SDL_SensorID id) noexcept { return borrow(SDL_GetSensorFromID(id)); }

//! @details If the Sensor owns its sensor, it closes its opening of the sensor; the sensor itself closes when nothing
//! else has it open. Then the Sensor stops keeping the sensor subsystem initialized. An empty Sensor, or one from
//! borrow or fromID, does nothing.
Sensor::~Sensor() { destroy(); }

//! @details The new Sensor takes over the sensor of other, with its ownership, and other is left empty.
//!
//! @param other The Sensor to move from
Sensor::Sensor(Sensor &&other) noexcept
    : sensor_(std::exchange(other.sensor_, nullptr)), owns_(std::exchange(other.owns_, false)),
      session_(std::exchange(other.session_, 0)), state_(std::move(other.state_)), hold_(std::move(other.hold_)) {}

//! @details The sensor this Sensor had is closed first if it owned it, as the destructor does. Then this Sensor takes
//! over the sensor of other, with its ownership, and other is left empty.
//!
//! @param other The Sensor to move from
//! @return This Sensor.
Sensor &Sensor::operator=(Sensor &&other) noexcept {
    if (this != &other) {
        destroy();
        sensor_ = std::exchange(other.sensor_, nullptr);
        owns_ = std::exchange(other.owns_, false);
        session_ = std::exchange(other.session_, 0);
        state_ = std::move(other.state_);
        hold_ = std::move(other.hold_);
    }
    return *this;
}

void Sensor::destroy() noexcept {
    SDL_Sensor *raw = get();
    if (owns_ && raw != nullptr) {
        SDL_CloseSensor(raw);
    }
    sensor_ = nullptr;
    owns_ = false;
    session_ = 0;
    state_.reset();
    hold_.reset(); // Last: it may quit the subsystem
}

//! @details Use the pointer for SDL functions that Sensor doesn't provide. It stays owned by the Sensor.
//!
//! @return The sensor, or nullptr if the Sensor is empty.
//! @warning Do not call SDL_CloseSensor on the pointer.
SDL_Sensor *Sensor::get() const noexcept {
    return (state_ && state_->alive() && detail::isCurrentSession(session_)) ? sensor_ : nullptr;
}

//! @details The Sensor is left empty. If it owned the sensor, the caller becomes responsible for closing its opening
//! with SDL_CloseSensor, and the Sensor stops keeping the sensor subsystem initialized: if nothing else keeps it
//! initialized, it quits at once, which closes the released sensor.
//!
//! @return The sensor, or nullptr if the Sensor was empty.
//! @warning Keep the sensor subsystem initialized (with a Subsystem, for example) while the released sensor is used.
SDL_Sensor *Sensor::release() noexcept {
    SDL_Sensor *raw = get();
    sensor_ = nullptr;
    owns_ = false;
    session_ = 0;
    state_.reset();
    hold_.reset();
    return raw;
}

//! @details The sensor this Sensor had is closed first if it owned it, as the destructor does. Then the Sensor takes
//! over one opening of the new sensor, as the constructor that takes a sensor does; a Sensor from borrow or fromID
//! becomes an owner. Resetting a Sensor to the sensor it already owns does nothing.
//!
//! @param sensor The new sensor, or nullptr to make the Sensor empty
//! @warning   Do not reset a Sensor to the sensor it already owns with a second opening (from SDL_OpenSensor): that
//!            opening is never closed.
void Sensor::reset(SDL_Sensor *sensor) noexcept {
    // Closing first would release this Sensor's only reference and leave it adopting a freed pointer.
    if (sensor != nullptr && owns_ && sensor == get()) {
        return;
    }
    destroy();
    if (sensor == nullptr) {
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_SENSOR);
    if (!hold) {
        SDL_CloseSensor(sensor);
        return;
    }
    take(sensor, true, std::move(hold));
}

//! @details The two Sensors exchange their sensors, with their ownership.
//!
//! @param other The Sensor to exchange with
void Sensor::swap(Sensor &other) noexcept {
    std::swap(sensor_, other.sensor_);
    std::swap(owns_, other.owns_);
    std::swap(session_, other.session_);
    state_.swap(other.state_);
    hold_.swap(other.hold_);
}

//! @details Pass an ID to open, or to the functions that describe a sensor by its ID. It needs the sensor subsystem to
//! be initialized, and does not initialize it.
//!
//! @return The IDs; empty if there are none, or on failure.
std::vector<SDL_SensorID> Sensor::getAll() noexcept {
    int count = 0;
    return detail::takeArray(SDL_GetSensors(&count), count);
}

//! @details It needs the sensor subsystem to be initialized, and does not initialize it.
//!
//! @param id The ID of the sensor
//! @return The name; empty on failure.
std::string Sensor::getNameForID(SDL_SensorID id) noexcept { return toString(SDL_GetSensorNameForID(id)); }

//! @details The type tells what the sensor measures, and so what its values mean. It needs the sensor subsystem to be
//! initialized, and does not initialize it.
//!
//! @param id The ID of the sensor
//! @return The type, or Sensor::Type::INVALID on failure.
Sensor::Type Sensor::getTypeForID(SDL_SensorID id) noexcept {
    return static_cast<Sensor::Type>(SDL_GetSensorTypeForID(id));
}

//! @details The value is the platform's own code for the sensor's type, and its meaning depends on the platform. It
//! needs the sensor subsystem to be initialized, and does not initialize it.
//!
//! @param id The ID of the sensor
//! @return The platform-dependent type, or -1 on failure.
int Sensor::getNonPortableTypeForID(SDL_SensorID id) noexcept { return SDL_GetSensorNonPortableTypeForID(id); }

//! @details It reads new values from every open sensor, for getData. Pumping events does this already, unless
//! SDL_HINT_AUTO_UPDATE_SENSORS is set to false, so call it only in a program that doesn't pump events or has set that
//! hint. Call it on the thread that initialized the sensor subsystem. It does nothing while the sensor subsystem is not
//! initialized.
void Sensor::update() noexcept { SDL_UpdateSensors(); }

//! @details The properties belong to the sensor; the returned Properties does not destroy them.
//!
//! @return The properties, or an empty Properties on failure (the Sensor is empty, for example); call SDL_GetError
//!         for the reason.
Properties Sensor::getProperties() const noexcept {
    SDL_Sensor *s = get();
    if (s == nullptr) {
        SDL_InvalidParamError("sensor");
        return Properties();
    }
    return Properties::borrow(SDL_GetSensorProperties(s));
}

//! @details The name is suitable to show to the user.
//!
//! @return The name; empty on failure.
std::string Sensor::getName() const noexcept {
    SDL_Sensor *s = get();
    if (s == nullptr) {
        SDL_InvalidParamError("sensor");
        return std::string();
    }
    return toString(SDL_GetSensorName(s));
}

//! @details The type tells what the sensor measures, and so what the values from getData mean.
//!
//! @return The type, or Sensor::Type::INVALID on failure.
Sensor::Type Sensor::getType() const noexcept {
    SDL_Sensor *s = get();
    if (s == nullptr) {
        SDL_InvalidParamError("sensor");
        return Sensor::Type::INVALID;
    }
    return static_cast<Sensor::Type>(SDL_GetSensorType(s));
}

//! @details The value is the platform's own code for the sensor's type, and its meaning depends on the platform.
//!
//! @return The platform-dependent type, or -1 on failure.
int Sensor::getNonPortableType() const noexcept {
    SDL_Sensor *s = get();
    if (s == nullptr) {
        SDL_InvalidParamError("sensor");
        return -1;
    }
    return SDL_GetSensorNonPortableType(s);
}

//! @details It is the ID that open was given, which fromID and the functions that describe a sensor by its ID accept.
//!
//! @return The ID, or 0 on failure.
SDL_SensorID Sensor::getID() const noexcept {
    SDL_Sensor *s = get();
    if (s == nullptr) {
        SDL_InvalidParamError("sensor");
        return 0;
    }
    return SDL_GetSensorID(s);
}

//! @details The number and meaning of the values depend on the sensor's type (see getType); an accelerometer, for
//! example, gives three. The values are those of the last update (see update). At most 16 values are written, and the
//! rest of data is left unchanged.
//!
//! @param data The buffer for the values
//! @param numValues The number of values to read
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Sensor::getData(float *data, int numValues) const noexcept {
    SDL_Sensor *s = get();
    if (s == nullptr) {
        return SDL_InvalidParamError("sensor");
    }
    if (numValues < 0) {
        return SDL_InvalidParamError("num_values");
    }
    if (data == nullptr) {
        return SDL_InvalidParamError("data");
    }
    return SDL_GetSensorData(s, data, numValues);
}

//! @details The number and meaning of the values depend on the sensor's type (see getType); an accelerometer, for
//! example, gives three. The values are those of the last update (see update). At most 16 values are read; entries
//! past 16 are 0.
//!
//! @param numValues The number of values to read, and the size of the result
//! @return The values; empty on failure, with the reason in SDL_GetError.
std::vector<float> Sensor::getData(int numValues) const noexcept {
    SDL_Sensor *s = get();
    if (s == nullptr) {
        SDL_InvalidParamError("sensor");
        return {};
    }
    if (numValues < 0) {
        SDL_InvalidParamError("num_values");
        return {};
    }
    std::vector<float> values;
    try {
        values.assign(static_cast<std::size_t>(numValues), 0.0f);
    } catch (std::bad_alloc const &) {
        SDL_OutOfMemory();
        return {};
    }
    if (!SDL_GetSensorData(s, values.data(), numValues)) {
        return {};
    }
    return values;
}

} // namespace Sdlx
