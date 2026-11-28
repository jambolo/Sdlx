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

Properties::Lock::~Lock()
{
    if (state_ && state_->props != 0)
    {
        --state_->count;
        SDL_UnlockProperties(state_->props);
    }
}

Properties::Lock::operator bool() const noexcept
{
    return state_ && state_->props != 0;
}

Properties::Properties(SDL_PropertiesID props) noexcept : props_(props), owns_(props != 0)
{
}

Properties Properties::create() noexcept
{
    return Properties(SDL_CreateProperties());
}

Properties Properties::borrow(SDL_PropertiesID props) noexcept
{
    Properties result;
    result.props_ = props;
    return result;
}

Properties Properties::global() noexcept
{
    return borrow(SDL_GetGlobalProperties());
}

Properties::Properties(Properties &&other) noexcept
    : props_(std::exchange(other.props_, 0)), owns_(std::exchange(other.owns_, false)), locks_(std::move(other.locks_))
{
    other.locks_.reset();
}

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

Properties::~Properties()
{
    reset();
}

SDL_PropertiesID Properties::get() const noexcept
{
    return props_;
}

bool Properties::owns() const noexcept
{
    return owns_ && props_ != 0;
}

SDL_PropertiesID Properties::release() noexcept
{
    locks_.reset();
    owns_ = false;
    return std::exchange(props_, 0);
}

void Properties::reset(SDL_PropertiesID props) noexcept
{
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

void Properties::swap(Properties &other) noexcept
{
    std::swap(props_, other.props_);
    std::swap(owns_, other.owns_);
    locks_.swap(other.locks_);
}

Properties::operator bool() const noexcept
{
    return props_ != 0;
}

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

bool Properties::has(char const *name) const noexcept
{
    if (props_ == 0 || name == nullptr)
    {
        return false;
    }
    return SDL_HasProperty(props_, name);
}

SDL_PropertyType Properties::getType(char const *name) const noexcept
{
    if (props_ == 0 || name == nullptr)
    {
        return SDL_PROPERTY_TYPE_INVALID;
    }
    return SDL_GetPropertyType(props_, name);
}

void *Properties::getPointer(char const *name, void *defaultValue) const noexcept
{
    if (props_ == 0 || name == nullptr)
    {
        return defaultValue;
    }
    return SDL_GetPointerProperty(props_, name, defaultValue);
}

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

Sint64 Properties::getNumber(char const *name, Sint64 defaultValue) const noexcept
{
    if (props_ == 0 || name == nullptr)
    {
        return defaultValue;
    }
    return SDL_GetNumberProperty(props_, name, defaultValue);
}

float Properties::getFloat(char const *name, float defaultValue) const noexcept
{
    if (props_ == 0 || name == nullptr)
    {
        return defaultValue;
    }
    return SDL_GetFloatProperty(props_, name, defaultValue);
}

bool Properties::getBoolean(char const *name, bool defaultValue) const noexcept
{
    if (props_ == 0 || name == nullptr)
    {
        return defaultValue;
    }
    return SDL_GetBooleanProperty(props_, name, defaultValue);
}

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
