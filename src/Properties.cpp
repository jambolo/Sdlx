#include "Properties.h"

#include "Callbacks.h"

#include <cstdio>
#include <new>
#include <utility>

namespace Sdlx
{

namespace
{

// Collects names for Properties::names.
struct NameCollector
{
    std::vector<std::string> names;
    bool failed = false;
};

void SDLCALL collectName(void *userdata, SDL_PropertiesID, char const *name) noexcept
{
    auto *collector = static_cast<NameCollector *>(userdata);
    if (collector->failed || name == nullptr)
    {
        return;
    }
    try
    {
        collector->names.emplace_back(name);
    }
    catch (std::bad_alloc const &)
    {
        collector->failed = true;
    }
}

} // namespace

//! @details Wraps SDL_LockProperties. If the Properties is empty (SDL_InvalidParamError), allocation fails
//! (SDL_OutOfMemory) or SDL refuses, the Lock is invalid.
//!
//! @param	properties	The set to lock; only an lvalue is accepted.
Properties::Lock::Lock(Properties const &properties) noexcept
{
    if (properties.props_ == 0)
    {
        SDL_InvalidParamError("props");
        return;
    }
    std::shared_ptr<LockState> state = properties.locks_;
    if (!state)
    {
        try
        {
            state = std::make_shared<LockState>();
        }
        catch (std::bad_alloc const &)
        {
            SDL_OutOfMemory();
            return;
        }
        state->props = properties.props_;
    }
    if (!SDL_LockProperties(properties.props_))
    {
        return;
    }
    properties.locks_ = state;
    ++state->count;
    state_ = std::move(state);
}

//! @details Wraps SDL_UnlockProperties.
Properties::Lock::~Lock()
{
    if (state_ && state_->props != 0)
    {
        --state_->count;
        SDL_UnlockProperties(state_->props);
    }
}

//! @return true if the set is locked and the Lock was not ended.
Properties::Lock::operator bool() const noexcept
{
    return state_ && state_->props != 0;
}

//! @warning Never adopt the global set or a set an SDL object owns (use borrow()). A raw ID is not tracked.
//!
//! @param	props	The set, or 0 for an empty Properties.
Properties::Properties(SDL_PropertiesID props) noexcept : props_(props), owns_(props != 0)
{
}

//! @details Wraps SDL_CreateProperties.
//!
//! @return The set; empty on failure (the reason stays in SDL_GetError).
Properties Properties::create() noexcept
{
    return Properties(SDL_CreateProperties());
}

//! @param	props	The set, or 0 for an empty Properties.
//! @return A borrowed handle.
Properties Properties::borrow(SDL_PropertiesID props) noexcept
{
    Properties result;
    result.props_ = props;
    return result;
}

//! @details Wraps SDL_GetGlobalProperties.
//!
//! @return A borrowed handle; empty on failure.
Properties Properties::global() noexcept
{
    return borrow(SDL_GetGlobalProperties());
}

//! @param	other	The source.
Properties::Properties(Properties &&other) noexcept
    : props_(std::exchange(other.props_, 0)), owns_(std::exchange(other.owns_, false)), locks_(std::move(other.locks_))
{
    other.locks_.reset();
}

//! @details A self-move changes nothing.
//!
//! @param	other	The source.
//! @return This.
Properties &Properties::operator=(Properties &&other) noexcept
{
    if (this != &other)
    {
        reset();
        props_ = std::exchange(other.props_, 0);
        owns_ = std::exchange(other.owns_, false);
        locks_ = std::move(other.locks_);
        other.locks_.reset();
    }
    return *this;
}

//! @details Wraps SDL_DestroyProperties if the set is owned.
Properties::~Properties()
{
    reset();
}

//! @warning A raw ID from get() is not tracked; do not destroy it while this object owns it.
//!
//! @return The ID; 0 if empty.
SDL_PropertiesID Properties::get() const noexcept
{
    return props_;
}

//! @return true only for an owning, non-empty handle.
bool Properties::owns() const noexcept
{
    return owns_ && props_ != 0;
}

//! @warning The raw ID is not tracked; the caller becomes responsible for it.
//!
//! @return The ID; 0 if empty.
SDL_PropertiesID Properties::release() noexcept
{
    locks_.reset();
    owns_ = false;
    return std::exchange(props_, 0);
}

//! @details Wraps SDL_DestroyProperties if the set is owned. Does nothing if this is an owner of the set already.
//!
//! @warning Never adopt the global set or a set an SDL object owns (use borrow()). A raw ID is not tracked.
//!
//! @param	props	The set to adopt (owning), or 0 to become empty.
void Properties::reset(SDL_PropertiesID props) noexcept
{
    // Destroying first would leave this Properties owning a destroyed ID.
    if (props != 0 && owns_ && props == props_)
    {
        return;
    }
    if (locks_)
    {
        if (owns_)
        {
            for (int i = 0; i < locks_->count; ++i)
            {
                SDL_UnlockProperties(props_);
            }
            locks_->count = 0;
            locks_->props = 0;
        }
        locks_.reset();
    }
    if (owns_ && props_ != 0)
    {
        SDL_DestroyProperties(props_);
    }
    props_ = props;
    owns_ = props != 0;
}

//! @param	other	The Properties to exchange with.
void Properties::swap(Properties &other) noexcept
{
    std::swap(props_, other.props_);
    std::swap(owns_, other.owns_);
    locks_.swap(other.locks_);
}

//! @details A set SDL already destroyed still counts.
//!
//! @return true if get() != 0.
Properties::operator bool() const noexcept
{
    return props_ != 0;
}

//! @details Wraps SDL_SetPointerProperty. A NULL value clears the property.
//!
//! @param	name	The name; NULL or empty fails.
//! @param	value	The pointer.
//! @return true on success.
bool Properties::setPointer(char const *name, void *value) noexcept
{
    if (props_ == 0)
    {
        return SDL_InvalidParamError("props");
    }
    if (name == nullptr || *name == '\0')
    {
        return SDL_InvalidParamError("name");
    }
    return SDL_SetPointerProperty(props_, name, value);
}

//! @details Wraps SDL_SetPointerPropertyWithCleanup. The cleanup runs once with the value, on the thread that
//! replaces or clears the property or destroys the set (reset, an SDL object's destroy, SDL_Quit's final sweep), or
//! during this call if it fails or value is NULL. It is not run if memory for it cannot be allocated: then the
//! callable is destroyed uncalled. copyTo() skips properties with a cleanup.
//!
//! @warning The cleanup must make no SDL call (it may run inside SDL_Quit) and must not destroy the last share of
//!          an Sdlx object. A throwing callable terminates the program.
//!
//! @param	name	The name; NULL or empty fails.
//! @param	value	The pointer.
//! @param	cleanup	The cleanup; if empty this behaves as the overload without cleanup.
//! @return true on success.
bool Properties::setPointer(char const *name, void *value, std::function<void(void *)> cleanup) noexcept
{
    if (!cleanup)
    {
        return setPointer(name, value);
    }
    if (props_ == 0)
    {
        cleanup(value);
        return SDL_InvalidParamError("props");
    }
    if (name == nullptr || *name == '\0')
    {
        cleanup(value);
        return SDL_InvalidParamError("name");
    }
    detail::OneShotCallback<void(void *)> record(std::move(cleanup));
    if (!record)
    {
        return false;
    }
    void *userdata = record.release();
    return SDL_SetPointerPropertyWithCleanup(props_, name, value, detail::OneShotCallback<void(void *)>::trampoline,
                                             userdata);
}

//! @details Wraps SDL_SetStringProperty. The string is copied. A NULL value clears the property.
//!
//! @param	name	The name; NULL or empty fails.
//! @param	value	The string.
//! @return true on success.
bool Properties::setString(char const *name, char const *value) noexcept
{
    if (props_ == 0)
    {
        return SDL_InvalidParamError("props");
    }
    if (name == nullptr || *name == '\0')
    {
        return SDL_InvalidParamError("name");
    }
    return SDL_SetStringProperty(props_, name, value);
}

//! @details Wraps SDL_SetNumberProperty.
//!
//! @param	name	The name; NULL or empty fails.
//! @param	value	The number.
//! @return true on success.
bool Properties::setNumber(char const *name, Sint64 value) noexcept
{
    if (props_ == 0)
    {
        return SDL_InvalidParamError("props");
    }
    if (name == nullptr || *name == '\0')
    {
        return SDL_InvalidParamError("name");
    }
    return SDL_SetNumberProperty(props_, name, value);
}

//! @details Wraps SDL_SetFloatProperty.
//!
//! @param	name	The name; NULL or empty fails.
//! @param	value	The number.
//! @return true on success.
bool Properties::setFloat(char const *name, float value) noexcept
{
    if (props_ == 0)
    {
        return SDL_InvalidParamError("props");
    }
    if (name == nullptr || *name == '\0')
    {
        return SDL_InvalidParamError("name");
    }
    return SDL_SetFloatProperty(props_, name, value);
}

//! @details Wraps SDL_SetBooleanProperty.
//!
//! @param	name	The name; NULL or empty fails.
//! @param	value	The value.
//! @return true on success.
bool Properties::setBoolean(char const *name, bool value) noexcept
{
    if (props_ == 0)
    {
        return SDL_InvalidParamError("props");
    }
    if (name == nullptr || *name == '\0')
    {
        return SDL_InvalidParamError("name");
    }
    return SDL_SetBooleanProperty(props_, name, value);
}

//! @details Wraps SDL_HasProperty. It sets no error.
//!
//! @param	name	The name.
//! @return true if it exists; false if not, or if this is empty or name is NULL.
bool Properties::has(char const *name) const noexcept
{
    if (props_ == 0 || name == nullptr)
    {
        return false;
    }
    return SDL_HasProperty(props_, name);
}

//! @details Wraps SDL_GetPropertyType. It sets no error.
//!
//! @param	name	The name.
//! @return The type; SDL_PROPERTY_TYPE_INVALID if missing, if this is empty or name is NULL.
SDL_PropertyType Properties::getType(char const *name) const noexcept
{
    if (props_ == 0 || name == nullptr)
    {
        return SDL_PROPERTY_TYPE_INVALID;
    }
    return SDL_GetPropertyType(props_, name);
}

//! @details Wraps SDL_GetPointerProperty.
//!
//! @param	name			The name.
//! @param	defaultValue	The value to return if the property is missing or not a pointer.
//! @return The pointer, or defaultValue.
void *Properties::getPointer(char const *name, void *defaultValue) const noexcept
{
    if (props_ == 0 || name == nullptr)
    {
        return defaultValue;
    }
    return SDL_GetPointerProperty(props_, name, defaultValue);
}

//! @details Wraps SDL_GetStringProperty for a string or boolean property, whose text is copied. A number is written
//! in decimal and a float with "%f" (for example "1.500000").
//!
//! @param	name			The name.
//! @param	defaultValue	The text to return if the property is missing or of another type; NULL means "".
//! @return The text, or defaultValue; empty on allocation failure (SDL_OutOfMemory was called).
std::string Properties::getString(char const *name, char const *defaultValue) const noexcept
{
    char const *fallbackText = defaultValue != nullptr ? defaultValue : "";
    try
    {
        std::string fallback(fallbackText);
        if (props_ == 0 || name == nullptr || *name == '\0')
        {
            return fallback;
        }
        if (!SDL_LockProperties(props_))
        {
            return fallback;
        }
        std::string result;
        try
        {
            switch (SDL_GetPropertyType(props_, name))
            {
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
        }
        catch (std::bad_alloc const &)
        {
            SDL_UnlockProperties(props_);
            SDL_OutOfMemory();
            return std::string();
        }
        SDL_UnlockProperties(props_);
        return result;
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return std::string();
    }
}

//! @details Wraps SDL_GetNumberProperty.
//!
//! @param	name			The name.
//! @param	defaultValue	The value to return if the property is missing.
//! @return The number, or defaultValue.
Sint64 Properties::getNumber(char const *name, Sint64 defaultValue) const noexcept
{
    if (props_ == 0 || name == nullptr)
    {
        return defaultValue;
    }
    return SDL_GetNumberProperty(props_, name, defaultValue);
}

//! @details Wraps SDL_GetFloatProperty.
//!
//! @param	name			The name.
//! @param	defaultValue	The value to return if the property is missing.
//! @return The number, or defaultValue.
float Properties::getFloat(char const *name, float defaultValue) const noexcept
{
    if (props_ == 0 || name == nullptr)
    {
        return defaultValue;
    }
    return SDL_GetFloatProperty(props_, name, defaultValue);
}

//! @details Wraps SDL_GetBooleanProperty.
//!
//! @param	name			The name.
//! @param	defaultValue	The value to return if the property is missing.
//! @return The value, or defaultValue.
bool Properties::getBoolean(char const *name, bool defaultValue) const noexcept
{
    if (props_ == 0 || name == nullptr)
    {
        return defaultValue;
    }
    return SDL_GetBooleanProperty(props_, name, defaultValue);
}

//! @details Wraps SDL_ClearProperty. Removing a missing property succeeds.
//!
//! @param	name	The name; NULL or empty fails.
//! @return true on success.
bool Properties::clear(char const *name) noexcept
{
    if (props_ == 0)
    {
        return SDL_InvalidParamError("props");
    }
    if (name == nullptr || *name == '\0')
    {
        return SDL_InvalidParamError("name");
    }
    return SDL_ClearProperty(props_, name);
}

//! @details Wraps SDL_CopyProperties. Properties with a cleanup are skipped. Copying a set onto itself does nothing
//! and succeeds.
//!
//! @param	destination	The destination set.
//! @return true on success.
bool Properties::copyTo(Properties const &destination) const noexcept
{
    if (props_ == 0)
    {
        return SDL_InvalidParamError("src");
    }
    if (destination.get() == 0)
    {
        return SDL_InvalidParamError("dst");
    }
    if (destination.get() == props_)
    {
        return true;
    }
    return SDL_CopyProperties(props_, destination.get());
}

//! @details Wraps SDL_EnumerateProperties. The list includes the properties SDL and Sdlx set (`Sdlx.lifetime.*`),
//! which must not be changed. The order is unspecified.
//!
//! @return The names; empty if this is empty or on failure.
//!
//! @par Example
//! @code{.cpp}
//! Subsystem video(SDL_INIT_VIDEO);
//! for (Display const &display : Display::getAll())
//! {
//!     Properties props = display.getProperties();
//!     for (std::string const &name : props.names())
//!     {
//!         char const *n = name.c_str();
//!         switch (props.getType(n))
//!         {
//!         case SDL_PROPERTY_TYPE_STRING:
//!             SDL_Log("%s is a string property with value %s", n, props.getString(n).c_str());
//!             break;
//!         case SDL_PROPERTY_TYPE_NUMBER:
//!             SDL_Log("%s is a number property with value %" SDL_PRIs64, n, props.getNumber(n));
//!             break;
//!         case SDL_PROPERTY_TYPE_FLOAT:
//!             SDL_Log("%s is a float property with value %f", n, props.getFloat(n));
//!             break;
//!         case SDL_PROPERTY_TYPE_BOOLEAN:
//!             SDL_Log("%s is a boolean property with value %d", n, props.getBoolean(n));
//!             break;
//!         case SDL_PROPERTY_TYPE_POINTER:
//!             SDL_Log("%s is a pointer property", n);
//!             break;
//!         default:
//!             SDL_Log("%s is an invalid property", n);
//!             break;
//!         }
//!     }
//! }
//! @endcode
std::vector<std::string> Properties::names() const noexcept
{
    if (props_ == 0)
    {
        SDL_InvalidParamError("props");
        return {};
    }
    NameCollector collector;
    if (!SDL_EnumerateProperties(props_, collectName, &collector))
    {
        return {};
    }
    if (collector.failed)
    {
        SDL_OutOfMemory();
        return {};
    }
    return collector.names;
}

} // namespace Sdlx
