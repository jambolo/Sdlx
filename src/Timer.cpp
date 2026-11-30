#include "Timer.h"

#include "Callbacks.h"
#include "Lifetime.h"

#include <new>
#include <utility>

namespace Sdlx
{

namespace
{

using Registration = detail::CallbackRegistration<Uint32(SDL_TimerID, Uint32)>;
using RegistrationNS = detail::CallbackRegistration<Uint64(SDL_TimerID, Uint64)>;

} // namespace

//! @details Wraps SDL_AddTimer. The callable may run before the constructor returns. The result is empty on failure
//! (an empty function, out of memory, or an SDL failure); call SDL_GetError for the reason.
//!
//! @param	interval	The time before the first call, in milliseconds
//! @param	function	The callable, which returns the next interval in milliseconds, or 0 to stop
Timer::Timer(Uint32 interval, Function function) noexcept
{
    if (!function)
    {
        SDL_InvalidParamError("function");
        return;
    }

    std::uint64_t session = detail::currentSession();
    if (session == 0)
    {
        return;
    }

    std::shared_ptr<std::atomic<bool>> stopped;
    Registration registration;
    try
    {
        stopped = std::make_shared<std::atomic<bool>>(false);
        registration = Registration([function = std::move(function), stopped](SDL_TimerID timerID, Uint32 current) {
            Uint32 result = function(timerID, current);
            if (result == 0)
            {
                stopped->store(true);
            }
            return result;
        });
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return;
    }

    if (!registration)
    {
        return;
    }

    SDL_TimerID id = SDL_AddTimer(interval, Registration::trampoline, registration.userdata());
    if (id == 0)
    {
        registration.unregister();
        return;
    }

    id_ = id;
    session_ = session;
    stopped_ = std::move(stopped);
    registration_ = std::move(registration);
}

//! @details Wraps SDL_AddTimerNS. The callable may run before the constructor returns. The result is empty on
//! failure (an empty function, out of memory, or an SDL failure); call SDL_GetError for the reason.
//!
//! @param	tag			Timer::NANOSECONDS
//! @param	interval	The time before the first call, in nanoseconds
//! @param	function	The callable, which returns the next interval in nanoseconds, or 0 to stop
Timer::Timer(Nanoseconds, Uint64 interval, FunctionNS function) noexcept
{
    if (!function)
    {
        SDL_InvalidParamError("function");
        return;
    }

    std::uint64_t session = detail::currentSession();
    if (session == 0)
    {
        return;
    }

    std::shared_ptr<std::atomic<bool>> stopped;
    RegistrationNS registration;
    try
    {
        stopped = std::make_shared<std::atomic<bool>>(false);
        registration = RegistrationNS([function = std::move(function), stopped](SDL_TimerID timerID, Uint64 current) {
            Uint64 result = function(timerID, current);
            if (result == 0)
            {
                stopped->store(true);
            }
            return result;
        });
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return;
    }

    if (!registration)
    {
        return;
    }

    SDL_TimerID id = SDL_AddTimerNS(interval, RegistrationNS::trampoline, registration.userdata());
    if (id == 0)
    {
        registration.unregister();
        return;
    }

    id_ = id;
    session_ = session;
    stopped_ = std::move(stopped);
    registrationNS_ = std::move(registration);
}

//! @param	other	The source
Timer::Timer(Timer &&other) noexcept
    : id_(std::exchange(other.id_, 0)), session_(std::exchange(other.session_, 0)),
      stopped_(std::move(other.stopped_)), registration_(std::move(other.registration_)),
      registrationNS_(std::move(other.registrationNS_))
{
}

//! @details Wraps SDL_RemoveTimer for this Timer's timer, if any.
//!
//! @param	other	The source
//! @return This Timer.
Timer &Timer::operator=(Timer &&other) noexcept
{
    if (this != &other)
    {
        reset();
        id_ = std::exchange(other.id_, 0);
        session_ = std::exchange(other.session_, 0);
        stopped_ = std::move(other.stopped_);
        registration_ = std::move(other.registration_);
        registrationNS_ = std::move(other.registrationNS_);
    }
    return *this;
}

//! @details Wraps SDL_RemoveTimer. It never waits for a call in progress; the callable stays alive until that call
//! returns and is then destroyed on SDL's timer thread.
Timer::~Timer()
{
    reset();
}

//! @return The timer ID, or 0.
//! @warning    The raw ID is valid only while the Timer is; do not remove the timer through it.
SDL_TimerID Timer::get() const noexcept
{
    return (id_ != 0 && detail::isCurrentSession(session_)) ? id_ : 0;
}

//! @return true if get() is not 0.
Timer::operator bool() const noexcept
{
    return get() != 0;
}

//! @details Wraps SDL_RemoveTimer. It never waits for a call in progress, and is safe to call from inside the
//! callable. After the callable returned 0, the Timer still reads true until reset (SDL freed the timer; reset makes
//! no SDL call).
void Timer::reset() noexcept
{
    SDL_TimerID id = std::exchange(id_, 0);
    std::uint64_t session = std::exchange(session_, 0);
    std::shared_ptr<std::atomic<bool>> stopped = std::move(stopped_);
    Registration registration(std::move(registration_));
    RegistrationNS registrationNS(std::move(registrationNS_));

    if (id != 0 && detail::isCurrentSession(session) && stopped && !stopped->load())
    {
        SDL_RemoveTimer(id);
    }
    registration.unregister();
    registrationNS.unregister();
}

//! @param	other	The other Timer
void Timer::swap(Timer &other) noexcept
{
    std::swap(id_, other.id_);
    std::swap(session_, other.session_);
    stopped_.swap(other.stopped_);
    std::swap(registration_, other.registration_);
    std::swap(registrationNS_, other.registrationNS_);
}

} // namespace Sdlx
