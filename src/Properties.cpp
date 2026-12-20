#include "Properties.h"

#include "Callbacks.h"

#include <cstdint>
#include <cstdio>
#include <new>
#include <utility>

namespace Sdlx {

namespace {

// Collects names for Properties::names.
struct NameCollector {
    std::vector<std::string> names;
    bool failed = false;
};

void SDLCALL collectName(void *userdata, SDL_PropertiesID, char const *name) noexcept {
    auto *collector = static_cast<NameCollector *>(userdata);
    if (collector->failed || name == nullptr) {
        return;
    }
    try {
        collector->names.emplace_back(name);
    } catch (std::bad_alloc const &) {
        collector->failed = true;
    }
}

} // namespace

//! @details If another thread is using the set or holds a Lock on it, this waits until it is done. The set stays
//! locked until the Lock is destroyed, or until the Properties that owns the set ends it (see Lock).
//!
//! On failure (an empty Properties, a set that has been destroyed, or out of memory), the Lock tests false and locks
//! nothing; call SDL_GetError for the reason.
//!
//! @param properties The set to lock. It must not be a temporary.
Properties::Lock::Lock(Properties const &properties) noexcept {
    if (properties.props_ == 0) {
        SDL_InvalidParamError("props");
        return;
    }
    std::shared_ptr<LockState> state = properties.locks_;
    if (!state) {
        try {
            state = std::make_shared<LockState>();
        } catch (std::bad_alloc const &) {
            SDL_OutOfMemory();
            return;
        }
        state->props = properties.props_;
    }
    if (!SDL_LockProperties(properties.props_)) {
        return;
    }
    properties.locks_ = state;
    ++state->count;
    state_ = std::move(state);
}

//! @details It does nothing if the Lock is not in effect.
Properties::Lock::~Lock() {
    if (state_ && state_->props != 0) {
        --state_->count;
        SDL_UnlockProperties(state_->props);
    }
}

//! @details A Lock is not in effect if locking failed, or if the Properties that owns the set has been destroyed or
//! reset since.
//!
//! @return true if the set is locked by this Lock.
Properties::Lock::operator bool() const noexcept { return state_ && state_->props != 0; }

//! @details The Properties destroys the set when it is destroyed or reset. With 0, the Properties is empty.
//!
//! @warning Do not give it the global set or a set that something else destroys, such as the set of another object;
//!          use borrow for those.
//!
//! @param props The set, or 0 for an empty Properties
Properties::Properties(SDL_PropertiesID props) noexcept : props_(props), owns_(props != 0) {}

//! @details The set is empty at first, and the returned Properties owns it.
//!
//! @return The Properties that owns the new set, or an empty Properties on failure; call SDL_GetError for the reason.
Properties Properties::create() noexcept { return Properties(SDL_CreateProperties()); }

//! @details The result never destroys the set. Use it for a set that something else owns and destroys, such as one
//! whose ID an SDL function returned. It does not keep the set alive: once the set is destroyed, the result's functions
//! fail or return their defaults.
//!
//! @param props The set, or 0 for an empty Properties
//! @return A Properties that does not own the set.
Properties Properties::borrow(SDL_PropertiesID props) noexcept {
    Properties result;
    result.props_ = props;
    return result;
}

//! @details The global set is shared by the whole program. It is created when it is first needed, and destroyed by
//! SDL_Quit. The returned Properties does not own it.
//!
//! @return A Properties that does not own the set, or an empty Properties on failure.
Properties Properties::global() noexcept { return borrow(SDL_GetGlobalProperties()); }

//! @details This Properties takes over the set of other, its ownership and the Locks made through other; other becomes
//! empty.
//!
//! @param other The Properties to move from
Properties::Properties(Properties &&other) noexcept
    : props_(std::exchange(other.props_, 0)), owns_(std::exchange(other.owns_, false)),
      locks_(std::move(other.locks_)) {
    other.locks_.reset();
}

//! @details This Properties is reset first, which destroys its set if it owns one (see reset). Then it takes over the
//! set of other, its ownership and its Locks; other becomes empty. A self-move changes nothing.
//!
//! @param other The Properties to move from
//! @return This Properties.
Properties &Properties::operator=(Properties &&other) noexcept {
    if (this != &other) {
        reset();
        props_ = std::exchange(other.props_, 0);
        owns_ = std::exchange(other.owns_, false);
        locks_ = std::move(other.locks_);
        other.locks_.reset();
    }
    return *this;
}

//! @details If this Properties owns its set, the Locks made through it end and the set is destroyed, as with reset.
Properties::~Properties() { reset(); }

//! @details Use the ID with SDL functions that take an SDL_PropertiesID.
//!
//! @warning Do not destroy the set through the ID while this Properties owns it.
//!
//! @return The ID, or 0 if the Properties is empty.
SDL_PropertiesID Properties::get() const noexcept { return props_; }

//! @details It is false for an empty Properties, and for one that uses a set without owning it (from borrow or
//! global, for example).
//!
//! @return true if this Properties owns its set.
bool Properties::owns() const noexcept { return owns_ && props_ != 0; }

//! @details The Properties becomes empty, and the caller becomes responsible for the set: destroy it with
//! SDL_DestroyProperties if this Properties owned it. Locks made through this Properties stay in effect until they
//! are destroyed.
//!
//! @return The ID, or 0 if the Properties was empty.
SDL_PropertiesID Properties::release() noexcept {
    locks_.reset();
    owns_ = false;
    return std::exchange(props_, 0);
}

//! @details If this Properties owns its set, the Locks made through it end (they test false from then on) and the set
//! is destroyed. If it does not own its set, its Locks stay in effect until they are destroyed. Then the Properties
//! owns props, or is empty for 0. If props is the set this Properties already owns, nothing happens.
//!
//! @warning Do not give it the global set or a set that something else destroys, such as the set of another object;
//!          use borrow for those.
//!
//! @param props The set to take ownership of, or 0 to become empty
void Properties::reset(SDL_PropertiesID props) noexcept {
    // Destroying first would leave this Properties owning a destroyed ID.
    if (props != 0 && owns_ && props == props_) {
        return;
    }
    if (locks_) {
        if (owns_) {
            for (int i = 0; i < locks_->count; ++i) {
                SDL_UnlockProperties(props_);
            }
            locks_->count = 0;
            locks_->props = 0;
        }
        locks_.reset();
    }
    if (owns_ && props_ != 0) {
        SDL_DestroyProperties(props_);
    }
    props_ = props;
    owns_ = props != 0;
}

//! @details The sets, their ownership and their Locks are exchanged.
//!
//! @param other The Properties to exchange with
void Properties::swap(Properties &other) noexcept {
    std::swap(props_, other.props_);
    std::swap(owns_, other.owns_);
    locks_.swap(other.locks_);
}

//! @details It is true even if the set has been destroyed since; the functions then fail or return their defaults.
//!
//! @return true if get returns a nonzero ID.
Properties::operator bool() const noexcept { return props_ != 0; }

//! @details The pointer is stored as it is: the set does not own what it points to, and the program must keep that
//! alive while the property may be read. A property of another type with the same name is replaced.
//!
//! @param name The name; nullptr or an empty name fails
//! @param value The pointer, or nullptr to clear the property
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Properties::setPointer(char const *name, void *value) noexcept {
    if (props_ == 0) {
        return SDL_InvalidParamError("props");
    }
    if (name == nullptr || *name == '\0') {
        return SDL_InvalidParamError("name");
    }
    return SDL_SetPointerProperty(props_, name, value);
}

//! @details The cleanup is called once with the value when the property no longer needs it: when the property is
//! replaced or cleared, or when the set is destroyed (with its owner, its object, or by SDL_Quit). It runs on the
//! thread that does that. It is also called during this call if the call fails or value is nullptr. Use it to free
//! what the pointer points to. If memory for the cleanup cannot be allocated, the call fails and the cleanup is
//! destroyed without being called. copyTo skips properties with a cleanup.
//!
//! @warning The cleanup must not call SDL functions, directly or by destroying the last copy of an Sdlx object,
//!          because it may run inside SDL_Quit. A cleanup that throws terminates the program.
//!
//! @param name The name; nullptr or an empty name fails
//! @param value The pointer, or nullptr to clear the property
//! @param cleanup The cleanup; if it is empty, this is the same as the overload without a cleanup
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Properties::setPointer(char const *name, void *value, std::function<void(void *)> cleanup) noexcept {
    if (!cleanup) {
        return setPointer(name, value);
    }
    if (props_ == 0) {
        cleanup(value);
        return SDL_InvalidParamError("props");
    }
    if (name == nullptr || *name == '\0') {
        cleanup(value);
        return SDL_InvalidParamError("name");
    }
    detail::OneShotCallback<void(void *)> record(std::move(cleanup));
    if (!record) {
        return false;
    }
    void *userdata = record.release();
    return SDL_SetPointerPropertyWithCleanup(props_, name, value, detail::OneShotCallback<void(void *)>::trampoline,
                                             userdata);
}

//! @details The string is copied, so it can be freed afterward. A property of another type with the same name is
//! replaced.
//!
//! @param name The name; nullptr or an empty name fails
//! @param value The string, or nullptr to clear the property
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Properties::setString(char const *name, char const *value) noexcept {
    if (props_ == 0) {
        return SDL_InvalidParamError("props");
    }
    if (name == nullptr || *name == '\0') {
        return SDL_InvalidParamError("name");
    }
    return SDL_SetStringProperty(props_, name, value);
}

//! @details A property of another type with the same name is replaced.
//!
//! @param name The name; nullptr or an empty name fails
//! @param value The number
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Properties::setNumber(char const *name, std::int64_t value) noexcept {
    if (props_ == 0) {
        return SDL_InvalidParamError("props");
    }
    if (name == nullptr || *name == '\0') {
        return SDL_InvalidParamError("name");
    }
    return SDL_SetNumberProperty(props_, name, value);
}

//! @details A property of another type with the same name is replaced.
//!
//! @param name The name; nullptr or an empty name fails
//! @param value The number
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Properties::setFloat(char const *name, float value) noexcept {
    if (props_ == 0) {
        return SDL_InvalidParamError("props");
    }
    if (name == nullptr || *name == '\0') {
        return SDL_InvalidParamError("name");
    }
    return SDL_SetFloatProperty(props_, name, value);
}

//! @details A property of another type with the same name is replaced.
//!
//! @param name The name; nullptr or an empty name fails
//! @param value The value
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Properties::setBoolean(char const *name, bool value) noexcept {
    if (props_ == 0) {
        return SDL_InvalidParamError("props");
    }
    if (name == nullptr || *name == '\0') {
        return SDL_InvalidParamError("name");
    }
    return SDL_SetBooleanProperty(props_, name, value);
}

//! @details It sets no error.
//!
//! @param name The name
//! @return true if the property exists; false if not, or if the Properties is empty or name is nullptr.
bool Properties::has(char const *name) const noexcept {
    if (props_ == 0 || name == nullptr) {
        return false;
    }
    return SDL_HasProperty(props_, name);
}

//! @details Use it to choose the function that reads the property. It sets no error.
//!
//! @param name The name
//! @return The type; Properties::Type::INVALID if the property is missing, the Properties is empty or name is nullptr.
Properties::Type Properties::getType(char const *name) const noexcept {
    if (props_ == 0 || name == nullptr) {
        return Properties::Type::INVALID;
    }
    return static_cast<Properties::Type>(SDL_GetPropertyType(props_, name));
}

//! @details Another thread may replace or clear the property and free what the pointer points to at any time, unless
//! this thread holds a Lock on the set (see Lock).
//!
//! @param name The name
//! @param defaultValue The value to return if the property is missing or not a pointer
//! @return The pointer, or defaultValue.
void *Properties::getPointer(char const *name, void *defaultValue) const noexcept {
    if (props_ == 0 || name == nullptr) {
        return defaultValue;
    }
    return SDL_GetPointerProperty(props_, name, defaultValue);
}

//! @details The text is copied, so it stays valid when the property changes. A string property gives its text, a
//! boolean "true" or "false", a number its decimal digits, and a float six digits after the point (for example
//! "1.500000"). A pointer property gives defaultValue.
//!
//! @param name The name
//! @param defaultValue The text to return if the property is missing or a pointer; nullptr means ""
//! @return The text, or defaultValue; an empty string if memory runs out, with SDL_GetError set.
std::string Properties::getString(char const *name, char const *defaultValue) const noexcept {
    char const *fallbackText = defaultValue != nullptr ? defaultValue : "";
    try {
        std::string fallback(fallbackText);
        if (props_ == 0 || name == nullptr || *name == '\0') {
            return fallback;
        }
        if (!SDL_LockProperties(props_)) {
            return fallback;
        }
        std::string result;
        try {
            switch (SDL_GetPropertyType(props_, name)) {
            case SDL_PROPERTY_TYPE_NUMBER:
                result = std::to_string(static_cast<long long>(SDL_GetNumberProperty(props_, name, 0)));
                break;
            case SDL_PROPERTY_TYPE_FLOAT: {
                char buffer[64];
                std::snprintf(buffer, sizeof(buffer), "%f",
                              static_cast<double>(SDL_GetFloatProperty(props_, name, 0.0f)));
                result = buffer;
                break;
            }
            case SDL_PROPERTY_TYPE_STRING:
            case SDL_PROPERTY_TYPE_BOOLEAN: {
                char const *text = SDL_GetStringProperty(props_, name, nullptr);
                result = text != nullptr ? std::string(text) : std::move(fallback);
                break;
            }
            default:
                result = std::move(fallback);
                break;
            }
        } catch (std::bad_alloc const &) {
            SDL_UnlockProperties(props_);
            SDL_OutOfMemory();
            return std::string();
        }
        SDL_UnlockProperties(props_);
        return result;
    } catch (std::bad_alloc const &) {
        SDL_OutOfMemory();
        return std::string();
    }
}

//! @details A property of another type is converted: a string is parsed as an integer, a float is rounded, and a
//! boolean gives 0 or 1. A pointer property gives defaultValue.
//!
//! @param name The name
//! @param defaultValue The value to return if the property is missing or a pointer
//! @return The number, or defaultValue.
std::int64_t Properties::getNumber(char const *name, std::int64_t defaultValue) const noexcept {
    if (props_ == 0 || name == nullptr) {
        return defaultValue;
    }
    return SDL_GetNumberProperty(props_, name, defaultValue);
}

//! @details A property of another type is converted: a string is parsed as a number, a number is converted, and a
//! boolean gives 0 or 1. A pointer property gives defaultValue.
//!
//! @param name The name
//! @param defaultValue The value to return if the property is missing or a pointer
//! @return The number, or defaultValue.
float Properties::getFloat(char const *name, float defaultValue) const noexcept {
    if (props_ == 0 || name == nullptr) {
        return defaultValue;
    }
    return SDL_GetFloatProperty(props_, name, defaultValue);
}

//! @details A property of another type is converted: a number or float is true if it is not 0, and a string is false
//! if it starts with "0" or is "false" in any case, true otherwise (an empty string gives defaultValue). A pointer
//! property gives defaultValue.
//!
//! @param name The name
//! @param defaultValue The value to return if the property is missing or a pointer
//! @return The value, or defaultValue.
bool Properties::getBoolean(char const *name, bool defaultValue) const noexcept {
    if (props_ == 0 || name == nullptr) {
        return defaultValue;
    }
    return SDL_GetBooleanProperty(props_, name, defaultValue);
}

//! @details The cleanup of a pointer property, if it has one, is called on this thread. Removing a missing property
//! succeeds.
//!
//! @param name The name; nullptr or an empty name fails
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Properties::clear(char const *name) noexcept {
    if (props_ == 0) {
        return SDL_InvalidParamError("props");
    }
    if (name == nullptr || *name == '\0') {
        return SDL_InvalidParamError("name");
    }
    return SDL_ClearProperty(props_, name);
}

//! @details Each property is copied into destination, replacing a property of the same name there; strings are
//! copied, pointers are copied as they are. Pointer properties with a cleanup are skipped. Copying a set onto itself
//! does nothing and succeeds.
//!
//! @param destination The set to copy into
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Properties::copyTo(Properties const &destination) const noexcept {
    if (props_ == 0) {
        return SDL_InvalidParamError("src");
    }
    if (destination.get() == 0) {
        return SDL_InvalidParamError("dst");
    }
    if (destination.get() == props_) {
        return true;
    }
    return SDL_CopyProperties(props_, destination.get());
}

//! @details The list includes the properties that the library sets for its own use, such as those whose names start
//! with `Sdlx.lifetime.`; do not change those. The order is unspecified.
//!
//! @return The names; an empty vector if the Properties is empty or on failure; call SDL_GetError for the reason.
//!
//! @par Example
//! @code{.cpp}
//! Subsystem video(InitFlags::VIDEO);
//! for (Display const &display : Display::getAll())
//! {
//!     Properties props = display.getProperties();
//!     for (std::string const &name : props.names())
//!     {
//!         char const *n = name.c_str();
//!         switch (props.getType(n))
//!         {
//!         case Properties::Type::STRING:
//!             SDL_Log("%s is a string property with value %s", n, props.getString(n).c_str());
//!             break;
//!         case Properties::Type::NUMBER:
//!             SDL_Log("%s is a number property with value %" SDL_PRIs64, n, props.getNumber(n));
//!             break;
//!         case Properties::Type::FLOAT:
//!             SDL_Log("%s is a float property with value %f", n, props.getFloat(n));
//!             break;
//!         case Properties::Type::BOOLEAN:
//!             SDL_Log("%s is a boolean property with value %d", n, props.getBoolean(n));
//!             break;
//!         case Properties::Type::POINTER:
//!             SDL_Log("%s is a pointer property", n);
//!             break;
//!         default:
//!             SDL_Log("%s is an invalid property", n);
//!             break;
//!         }
//!     }
//! }
//! @endcode
std::vector<std::string> Properties::names() const noexcept {
    if (props_ == 0) {
        SDL_InvalidParamError("props");
        return {};
    }
    NameCollector collector;
    if (!SDL_EnumerateProperties(props_, collectName, &collector)) {
        return {};
    }
    if (collector.failed) {
        SDL_OutOfMemory();
        return {};
    }
    return collector.names;
}

} // namespace Sdlx
