#include "Hints.h"

#include "Callbacks.h"
#include "ErrorSaver.h"
#include "Lifetime.h"

#include <new>
#include <utility>

namespace Sdlx {

namespace {

using Registration = detail::CallbackRegistration<void(char const *, char const *, char const *)>;

} // namespace

//! @details The value replaces the hint's current value, unless that was set with a higher priority. If the value
//! changes, the hint's HintCallbacks are called on this thread before set returns. If the hint's environment variable
//! is set, set fails; use Hints::Priority::OVERRIDE priority to set the hint anyway.
//!
//! An empty name fails with SDL_GetError set, and so does an environment variable that takes priority. When the hint
//! already has a value of higher priority, set returns false without setting an error.
//!
//! @param name The hint name
//! @param value The hint value
//! @return true if the hint was set, false if not.
bool Hints::set(std::string const &name, std::string const &value) noexcept {
    if (name.empty()) {
        SDL_InvalidParamError("name");
        return false;
    }
    return SDL_SetHint(name.c_str(), value.c_str());
}

//! @details The value replaces the hint's current value, unless that was set with a higher priority; the hint then
//! has this priority. If the value changes, the hint's HintCallbacks are called on this thread before set returns. If
//! the hint's environment variable is set, only Hints::Priority::OVERRIDE priority can set the hint.
//!
//! An empty name fails with SDL_GetError set, and so does an environment variable that takes priority. When the hint
//! already has a value of higher priority, set returns false without setting an error.
//!
//! @param name The hint name
//! @param value The hint value
//! @param priority The priority of the value
//! @return true if the hint was set, false if not.
bool Hints::set(std::string const &name, std::string const &value, Hints::Priority priority) noexcept {
    if (name.empty()) {
        SDL_InvalidParamError("name");
        return false;
    }
    return SDL_SetHintWithPriority(name.c_str(), value.c_str(), static_cast<SDL_HintPriority>(priority));
}

//! @details The value is copied, so it stays valid when the hint changes. If the hint's environment variable is set,
//! its value is returned, unless the hint was set with Hints::Priority::OVERRIDE priority.
//!
//! A hint with no value is not an error, so SDL_GetError is left as it was. If there is no memory to copy the value,
//! the result is also std::nullopt, and SDL_GetError says so.
//!
//! @param name The hint name
//! @return The value, which may be empty, or std::nullopt if the hint has no value or on failure.
std::optional<std::string> Hints::get(std::string const &name) noexcept {
    char const *value = SDL_GetHint(name.c_str());
    if (value == nullptr) {
        return std::nullopt;
    }
    try {
        return std::string(value);
    } catch (std::bad_alloc const &) {
        SDL_OutOfMemory();
        return std::nullopt;
    }
}

//! @details The value is the one get returns. A value that starts with "0", or is "false" in any case, is false; any
//! other value is true.
//!
//! @param name The hint name
//! @param defaultValue The result if the hint has no value or its value is empty
//! @return The value of the hint as a boolean, or defaultValue.
bool Hints::getBoolean(std::string const &name, bool defaultValue) noexcept {
    return SDL_GetHintBoolean(name.c_str(), defaultValue);
}

//! @details The hint's value is removed, so the hint has its environment variable's value, or none, and any priority
//! can set it again. If the value changes, the hint's HintCallbacks are called on this thread before reset returns.
//!
//! An empty name fails with SDL_GetError set. For a hint that was never set and has no HintCallback, reset returns
//! false without setting an error.
//!
//! @param name The hint name
//! @return true if the hint was reset, false if not.
bool Hints::reset(std::string const &name) noexcept {
    if (name.empty()) {
        SDL_InvalidParamError("name");
        return false;
    }
    return SDL_ResetHint(name.c_str());
}

//! @details Each hint is reset as Hints::reset does, and the HintCallbacks of the hints whose values change are called
//! on this thread. HintCallbacks stay registered.
void Hints::resetAll() noexcept { SDL_ResetHints(); }

//! @details The hint's value before, if it had one, is saved to be put back when the guard ends. If the hint's
//! environment variable is set, the constructor fails; use Hints::Priority::OVERRIDE priority to set the hint anyway.
//!
//! On failure, the guard is empty and the hint is unchanged; call SDL_GetError for the reason, if any. When the hint
//! already has a value of higher priority, no error is set.
//!
//! @param name The hint name
//! @param value The hint value
ScopedHint::ScopedHint(std::string const &name, std::string const &value) noexcept
    : ScopedHint(name, value, Hints::Priority::NORMAL) {}

//! @details The hint's value before, if it had one, is saved to be put back when the guard ends, with this priority.
//! If the hint's environment variable is set, only Hints::Priority::OVERRIDE priority can set the hint.
//!
//! On failure, the guard is empty and the hint is unchanged; call SDL_GetError for the reason, if any. When the hint
//! already has a value of higher priority, no error is set.
//!
//! @param name The hint name
//! @param value The hint value
//! @param priority The priority of the value
ScopedHint::ScopedHint(std::string const &name, std::string const &value, Hints::Priority priority) noexcept {
    if (name.empty()) {
        SDL_InvalidParamError("name");
        return;
    }

    std::uint64_t session = detail::currentSession();
    if (session == 0) {
        return;
    }

    try {
        name_ = name;
        char const *old = SDL_GetHint(name.c_str());
        if (old != nullptr) {
            previous_ = std::string(old);
        }
    } catch (std::bad_alloc const &) {
        name_.clear();
        previous_.reset();
        SDL_OutOfMemory();
        return;
    }

    if (!SDL_SetHintWithPriority(name.c_str(), value.c_str(), static_cast<SDL_HintPriority>(priority))) {
        name_.clear();
        previous_.reset();
        return;
    }

    priority_ = priority;
    session_ = session;
    active_ = true;
}

//! @details This ScopedHint now puts the previous value back when it ends; other becomes empty.
//!
//! @param other The ScopedHint to move from
ScopedHint::ScopedHint(ScopedHint &&other) noexcept
    : name_(std::move(other.name_)), previous_(std::move(other.previous_)), priority_(other.priority_),
      session_(other.session_), active_(other.active_) {
    other.active_ = false;
    other.name_.clear();
    other.previous_.reset();
}

//! @details This guard ends first, as with reset. Then this ScopedHint takes over the guard of other, which becomes
//! empty.
//!
//! @param other The ScopedHint to move from
//! @return This ScopedHint.
ScopedHint &ScopedHint::operator=(ScopedHint &&other) noexcept {
    if (this != &other) {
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

//! @details The guard ends, as with reset.
ScopedHint::~ScopedHint() { reset(); }

//! @details A guard is empty if it was default-constructed, moved from or reset, if its constructor failed, or if
//! SDL_Quit has run since it was made.
//!
//! @return true if the guard will put the previous value back when it ends.
ScopedHint::operator bool() const noexcept { return active_ && detail::isCurrentSession(session_); }

//! @details The hint gets its previous value back, with this guard's priority, or is reset if it had no value; the
//! HintCallbacks of the hint are called if its value changes. The ScopedHint becomes empty. It does nothing if the
//! guard is empty, and leaves SDL_GetError unchanged.
void ScopedHint::reset() noexcept {
    if (!active_) {
        return;
    }
    active_ = false;
    if (detail::isCurrentSession(session_)) {
        ErrorSaver saver;
        if (previous_.has_value()) {
            SDL_SetHintWithPriority(name_.c_str(), previous_->c_str(), static_cast<SDL_HintPriority>(priority_));
        } else {
            SDL_ResetHint(name_.c_str());
        }
    }
    name_.clear();
    previous_.reset();
}

HintCallback::HintCallback() noexcept = default;

//! @details The callable runs once, on this thread, before the constructor returns, with the hint's current value as
//! both the old and the new value. The hint need not have a value. After that it runs each time the hint's value
//! changes (see the class description).
//!
//! On failure (for example an empty name or function, or out of memory), the HintCallback is empty; call SDL_GetError
//! for the reason.
//!
//! @param name The hint name
//! @param function The callable, which runs on the thread that changes the hint
HintCallback::HintCallback(std::string name, Function function) noexcept {
    if (!function) {
        SDL_InvalidParamError("function");
        return;
    }
    if (name.empty()) {
        SDL_InvalidParamError("name");
        return;
    }

    std::uint64_t session = detail::currentSession();
    if (session == 0) {
        return;
    }

    try {
        name_ = std::move(name);
        registration_ = Registration(std::move(function));
    } catch (std::bad_alloc const &) {
        name_.clear();
        registration_.reset();
        SDL_OutOfMemory();
        return;
    }

    if (!registration_) {
        name_.clear();
        return;
    }

    session_ = session;
    if (!SDL_AddHintCallback(name_.c_str(), Registration::trampoline, registration_.get())) {
        registration_.reset(); // Unregisters the callable
        name_.clear();
        session_ = 0;
    }
}

//! @details The callable stays registered, and this HintCallback ends it; other becomes empty.
//!
//! @param other The HintCallback to move from
HintCallback::HintCallback(HintCallback &&other) noexcept
    : name_(std::move(other.name_)), session_(other.session_), registration_(std::move(other.registration_)) {
    other.name_.clear();
    other.session_ = 0;
}

//! @details This registration ends first, as with reset. Then this HintCallback takes over the registration of other,
//! which becomes empty.
//!
//! @param other The HintCallback to move from
//! @return This HintCallback.
HintCallback &HintCallback::operator=(HintCallback &&other) noexcept {
    if (this != &other) {
        reset();
        name_ = std::move(other.name_);
        session_ = other.session_;
        registration_ = std::move(other.registration_);
        other.name_.clear();
        other.session_ = 0;
    }
    return *this;
}

//! @details The registration ends, as with reset.
HintCallback::~HintCallback() { reset(); }

//! @details A HintCallback is empty if it was default-constructed, moved from or reset, if its constructor failed, or
//! if SDL_Quit has run since it was made.
//!
//! @return true if the callable is registered.
HintCallback::operator bool() const noexcept { return registration_ && detail::isCurrentSession(session_); }

//! @details The callable is not called again, and the HintCallback becomes empty. It may be called from inside the
//! callable. It does nothing if the HintCallback is empty.
void HintCallback::reset() noexcept {
    if (!registration_) {
        return;
    }
    if (detail::isCurrentSession(session_)) {
        SDL_RemoveHintCallback(name_.c_str(), Registration::trampoline, registration_.get());
    }
    registration_.reset(); // Unregisters the callable
    name_.clear();
    session_ = 0;
}

} // namespace Sdlx
