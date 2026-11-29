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

bool Hints::set(std::string const &name, std::string const &value) noexcept
{
    if (name.empty())
    {
        SDL_InvalidParamError("name");
        return false;
    }
    return SDL_SetHint(name.c_str(), value.c_str());
}

bool Hints::set(std::string const &name, std::string const &value, SDL_HintPriority priority) noexcept
{
    if (name.empty())
    {
        SDL_InvalidParamError("name");
        return false;
    }
    return SDL_SetHintWithPriority(name.c_str(), value.c_str(), priority);
}

std::optional<std::string> Hints::get(std::string const &name)
{
    char const *value = SDL_GetHint(name.c_str());
    if (value == nullptr)
    {
        return std::nullopt;
    }
    return std::string(value);
}

bool Hints::getBoolean(std::string const &name, bool defaultValue) noexcept
{
    return SDL_GetHintBoolean(name.c_str(), defaultValue);
}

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

ScopedHint::ScopedHint(std::string const &name, std::string const &value) noexcept
    : ScopedHint(name, value, SDL_HINT_NORMAL)
{
}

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

ScopedHint::ScopedHint(ScopedHint &&other) noexcept
    : name_(std::move(other.name_)), previous_(std::move(other.previous_)), priority_(other.priority_),
      session_(other.session_), active_(other.active_)
{
    other.active_ = false;
    other.name_.clear();
    other.previous_.reset();
}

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

ScopedHint::~ScopedHint()
{
    reset();
}

ScopedHint::operator bool() const noexcept
{
    return active_ && detail::isCurrentSession(session_);
}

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

HintCallback::HintCallback(HintCallback &&other) noexcept
    : name_(std::move(other.name_)), session_(other.session_), registration_(std::move(other.registration_))
{
    other.name_.clear();
    other.session_ = 0;
}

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

HintCallback::~HintCallback()
{
    reset();
}

HintCallback::operator bool() const noexcept
{
    return registration_ && detail::isCurrentSession(session_);
}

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
