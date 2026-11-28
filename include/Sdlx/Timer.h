// A move-only registration of a callable that SDL calls repeatedly from its timer thread.
#pragma once

#include "Memory.h"

#include <SDL3/SDL.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>

namespace Sdlx
{

//! A registration of a callable that SDL calls after an interval, on SDL's timer thread.
//!
//! The callable may run before the constructor returns. It receives the timer ID SDL assigned (equal to get() once
//! construction returned) and the current interval. It returns the next interval (milliseconds for Function,
//! nanoseconds for FunctionNS), or 0 to stop the timer. A callable that throws terminates the program.
//!
//! Ending a Timer (reset, destruction, move assignment) never waits for a call in progress; the callable stays alive
//! until that call returns and is then destroyed on SDL's timer thread. The callable may end its own Timer (reset or
//! destruction) from inside a call; the calls then stop.
//!
//! After the callable returned 0, the Timer still reads true until reset (SDL freed the timer; reset makes no SDL
//! call). After SDL_Quit, which frees every timer and waits for a call in progress, the Timer reads as empty (get()
//! returns 0) and ends without an SDL call; a callable must not wait for the thread that calls SDL_Quit.
//!
//! A Timer takes no subsystem hold.
//!
//! @warning    The Timer object itself is not synchronized; when the callable ends its own Timer, no other thread may
//!             use that Timer at the same time.
class Timer
{
  public:
    //! The type of the callable for a millisecond timer. It runs on SDL's timer thread.
    using Function = std::function<Uint32(SDL_TimerID timerID, Uint32 interval)>;

    //! The type of the callable for a nanosecond timer. It runs on SDL's timer thread.
    using FunctionNS = std::function<Uint64(SDL_TimerID timerID, Uint64 interval)>;

    //! Selects the constructor that uses nanoseconds.
    struct Nanoseconds
    {
        explicit Nanoseconds() = default;
    };
    static constexpr Nanoseconds NANOSECONDS{}; //!< The tag value: Timer t(Timer::NANOSECONDS, interval, function);

    //! Creates an empty Timer.
    Timer() noexcept = default;

    //! Starts a timer with an interval in milliseconds. The result is empty on failure (an empty function, out of
    //! memory, or an SDL failure); call SDL_GetError for the reason.
    //!
    //! @param	interval	The time before the first call, in milliseconds
    //! @param	function	The callable, which returns the next interval in milliseconds, or 0 to stop
    Timer(Uint32 interval, Function function) noexcept;

    //! Starts a timer with an interval in nanoseconds. The result is empty on failure (an empty function, out of
    //! memory, or an SDL failure); call SDL_GetError for the reason.
    //!
    //! @param	tag			Timer::NANOSECONDS
    //! @param	interval	The time before the first call, in nanoseconds
    //! @param	function	The callable, which returns the next interval in nanoseconds, or 0 to stop
    Timer(Nanoseconds tag, Uint64 interval, FunctionNS function) noexcept;

    //! A Timer cannot be copied.
    Timer(Timer const &) = delete;

    //! A Timer cannot be copied.
    Timer &operator=(Timer const &) = delete;

    //! Moves the timer from another Timer, which becomes empty.
    //!
    //! @param	other	The source
    Timer(Timer &&other) noexcept;

    //! Ends this timer, then moves the timer from another Timer, which becomes empty.
    //!
    //! @param	other	The source
    //! @return This.
    Timer &operator=(Timer &&other) noexcept;

    //! Ends the timer, if any. It never waits for a call in progress.
    ~Timer();

    //! Returns the timer ID, or 0 if the Timer is empty or SDL has quit since it was created.
    //!
    //! @return The timer ID, or 0.
    //! @warning    The raw ID is valid only while the Timer is; do not remove the timer through it.
    SDL_TimerID get() const noexcept;

    //! Returns true if get() is not 0.
    explicit operator bool() const noexcept;

    //! Ends the timer, if any. It never waits, and is safe to call from inside the callable.
    void reset() noexcept;

    //! Swaps this Timer with another.
    //!
    //! @param	other	The other Timer
    void swap(Timer &other) noexcept;

  private:
    SDL_TimerID id_ = 0;                                                       //!< The timer ID; 0 if empty.
    std::uint64_t session_ = 0;                                                //!< The SDL session at creation.
    std::shared_ptr<std::atomic<bool>> stopped_;                               //!< True once the callable returned 0.
    detail::CallbackRegistration<Uint32(SDL_TimerID, Uint32)> registration_;   //!< Millisecond callable; else empty.
    detail::CallbackRegistration<Uint64(SDL_TimerID, Uint64)> registrationNS_; //!< Nanosecond callable; else empty.
};

} // namespace Sdlx
