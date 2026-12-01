#include "Hints.h"

#include "Callbacks.h"
#include "ErrorSaver.h"
#include "Lifetime.h"

#include <new>
#include <utility>

namespace Sdlx
{

namespace
{

using Registration = detail::CallbackRegistration<void(char const *, char const *, char const *)>;

} // namespace

//! @details An empty name is refused with SDL_GetError() set. Returns false without setting an error when the hint
//! already holds a higher priority.
//!
//! @param	name	The hint name
//! @param	value	The hint value
//! @return	True if the hint was set
bool Hints::set(std::string const &name, std::string const &value) noexcept
{
    if (name.empty())
    {
        SDL_InvalidParamError("name");
        return false;
    }
    return SDL_SetHint(name.c_str(), value.c_str());
}

//! @details An empty name is refused with SDL_GetError() set. Returns false without setting an error when the hint
//! already holds a higher priority.
//!
//! @param	name	The hint name
//! @param	value	The hint value
//! @param	priority	The priority of the value
//! @return	True if the hint was set
bool Hints::set(std::string const &name, std::string const &value, SDL_HintPriority priority) noexcept
{
    if (name.empty())
    {
        SDL_InvalidParamError("name");
        return false;
    }
    return SDL_SetHintWithPriority(name.c_str(), value.c_str(), priority);
}

//! @param	name	The hint name
//! @return	The value, which may be empty, or std::nullopt if the hint is unset
std::optional<std::string> Hints::get(std::string const &name)
{
    char const *value = SDL_GetHint(name.c_str());
    if (value == nullptr)
    {
        return std::nullopt;
    }
    return std::string(value);
}

//! @param	name	The hint name
//! @param	defaultValue	The result if the hint is unset or empty
//! @return	The boolean value of the hint
bool Hints::getBoolean(std::string const &name, bool defaultValue) noexcept
{
    return SDL_GetHintBoolean(name.c_str(), defaultValue);
}

//! @details An empty name is refused with SDL_GetError() set. Returns false without an error for a hint never set.
//!
//! @param	name	The hint name
//! @return	True if the hint was reset
bool Hints::reset(std::string const &name) noexcept
{
    if (name.empty())
    {
        SDL_InvalidParamError("name");
        return false;
    }
    return SDL_ResetHint(name.c_str());
}

void Hints::resetAll() noexcept
{
    SDL_ResetHints();
}

//! @details The result is empty on failure; call SDL_GetError for the reason, if any.
//!
//! @param	name	The hint name
//! @param	value	The hint value
ScopedHint::ScopedHint(std::string const &name, std::string const &value) noexcept
    : ScopedHint(name, value, SDL_HINT_NORMAL)
{
}

//! @details The result is empty on failure; call SDL_GetError for the reason, if any.
//!
//! @param	name	The hint name
//! @param	value	The hint value
//! @param	priority	The priority of the value
ScopedHint::ScopedHint(std::string const &name, std::string const &value, SDL_HintPriority priority) noexcept
{
    if (name.empty())
    {
        SDL_InvalidParamError("name");
        return;
    }

    std::uint64_t session = detail::currentSession();
    if (session == 0)
    {
        return;
    }

    try
    {
        name_ = name;
        char const *old = SDL_GetHint(name.c_str());
        if (old != nullptr)
        {
            previous_ = std::string(old);
        }
    }
    catch (std::bad_alloc const &)
    {
        name_.clear();
        previous_.reset();
        SDL_OutOfMemory();
        return;
    }

    if (!SDL_SetHintWithPriority(name.c_str(), value.c_str(), priority))
    {
        name_.clear();
        previous_.reset();
        return;
    }

    priority_ = priority;
    session_ = session;
    active_ = true;
}

//! @param	other	The ScopedHint to take from
ScopedHint::ScopedHint(ScopedHint &&other) noexcept
    : name_(std::move(other.name_)), previous_(std::move(other.previous_)), priority_(other.priority_),
      session_(other.session_), active_(other.active_)
{
    other.active_ = false;
    other.name_.clear();
    other.previous_.reset();
}

//! @details Ending this guard restores the previous value with SDL_SetHintWithPriority, or resets the hint with
//! SDL_ResetHint if it was unset.
//!
//! @param	other	The ScopedHint to take from
//! @return	This ScopedHint
ScopedHint &ScopedHint::operator=(ScopedHint &&other) noexcept
{
    if (this != &other)
    {
        reset();
        name_ = std::move(other.name_);
        previous_ = std::move(other.previous_);
        priority_ = other.priority_;
        session_ = other.session_;
        active_ = other.active_;
        other.active_ = false;
        other.name_.clear();
        other.previous_.reset();
    }
    return *this;
}

//! @details Restores the previous value with SDL_SetHintWithPriority, or resets the hint with SDL_ResetHint if it was
//! unset.
ScopedHint::~ScopedHint()
{
    reset();
}

//! @return	True if the guard is active and SDL has not quit since it was made
ScopedHint::operator bool() const noexcept
{
    return active_ && detail::isCurrentSession(session_);
}

//! @details Restores the previous value with SDL_SetHintWithPriority, or resets the hint with SDL_ResetHint if it was
//! unset. It does nothing if the guard is empty.
void ScopedHint::reset() noexcept
{
    if (!active_)
    {
        return;
    }
    active_ = false;
    if (detail::isCurrentSession(session_))
    {
        ErrorSaver saver;
        if (previous_.has_value())
        {
            SDL_SetHintWithPriority(name_.c_str(), previous_->c_str(), priority_);
        }
        else
        {
            SDL_ResetHint(name_.c_str());
        }
    }
    name_.clear();
    previous_.reset();
}

HintCallback::HintCallback() noexcept = default;

//! @details The callable runs once before this returns. The result is empty on failure (an empty name or function,
//! no SDL session, or out of memory); call SDL_GetError for the reason.
//!
//! @param	name	The hint name
//! @param	function	The callable, which runs on the thread that changes the hint
HintCallback::HintCallback(std::string name, Function function) noexcept
{
    if (!function)
    {
        SDL_InvalidParamError("function");
        return;
    }
    if (name.empty())
    {
        SDL_InvalidParamError("name");
        return;
    }

    std::uint64_t session = detail::currentSession();
    if (session == 0)
    {
        return;
    }

    try
    {
        name_ = std::move(name);
        registration_ = Registration(std::move(function));
    }
    catch (std::bad_alloc const &)
    {
        name_.clear();
        registration_.reset();
        SDL_OutOfMemory();
        return;
    }

    if (!registration_)
    {
        name_.clear();
        return;
    }

    session_ = session;
    if (!SDL_AddHintCallback(name_.c_str(), Registration::trampoline, registration_.get()))
    {
        registration_.reset(); // Unregisters the callable
        name_.clear();
        session_ = 0;
    }
}

//! @param	other	The HintCallback to take from
HintCallback::HintCallback(HintCallback &&other) noexcept
    : name_(std::move(other.name_)), session_(other.session_), registration_(std::move(other.registration_))
{
    other.name_.clear();
    other.session_ = 0;
}

//! @details Ending this registration wraps SDL_RemoveHintCallback.
//!
//! @param	other	The HintCallback to take from
//! @return	This HintCallback
HintCallback &HintCallback::operator=(HintCallback &&other) noexcept
{
    if (this != &other)
    {
        reset();
        name_ = std::move(other.name_);
        session_ = other.session_;
        registration_ = std::move(other.registration_);
        other.name_.clear();
        other.session_ = 0;
    }
    return *this;
}

//! @details Wraps SDL_RemoveHintCallback.
HintCallback::~HintCallback()
{
    reset();
}

//! @return	True if there is a registration and SDL has not quit since it was made
HintCallback::operator bool() const noexcept
{
    return registration_ && detail::isCurrentSession(session_);
}

//! @details Wraps SDL_RemoveHintCallback. It is safe to call from inside the callable.
void HintCallback::reset() noexcept
{
    if (!registration_)
    {
        return;
    }
    if (detail::isCurrentSession(session_))
    {
        SDL_RemoveHintCallback(name_.c_str(), Registration::trampoline, registration_.get());
    }
    registration_.reset(); // Unregisters the callable
    name_.clear();
    session_ = 0;
}

} // namespace Sdlx
