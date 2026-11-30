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
//! A Timer wraps an SDL_TimerID made with SDL_AddTimer or SDL_AddTimerNS and removed with SDL_RemoveTimer. It takes
//! no subsystem hold.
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
        //! Creates the tag.
        explicit Nanoseconds() = default;
    };

    //! The tag value, as in Timer t(Timer::NANOSECONDS, interval, function).
    static constexpr Nanoseconds NANOSECONDS{};

    //! Creates an empty Timer.
    Timer() noexcept = default;

    //! Starts a timer with an interval in milliseconds.
    Timer(Uint32 interval, Function function) noexcept;

    //! Starts a timer with an interval in nanoseconds.
    Timer(Nanoseconds tag, Uint64 interval, FunctionNS function) noexcept;

    //! A Timer cannot be copied.
    Timer(Timer const &) = delete;

    //! A Timer cannot be copied.
    Timer &operator=(Timer const &) = delete;

    //! Moves the timer from another Timer, which becomes empty.
    Timer(Timer &&other) noexcept;

    //! Ends this timer, then moves the timer from another Timer, which becomes empty.
    Timer &operator=(Timer &&other) noexcept;

    //! Ends the timer, if any.
    ~Timer();

    //! Returns the timer ID, or 0 if the Timer is empty or SDL has quit since it was created.
    SDL_TimerID get() const noexcept;

    //! Returns true if get() is not 0.
    explicit operator bool() const noexcept;

    //! Ends the timer, if any.
    void reset() noexcept;

    //! Swaps this Timer with another.
    void swap(Timer &other) noexcept;

  private:
    SDL_TimerID id_ = 0;                                                       // The timer ID; 0 if empty.
    std::uint64_t session_ = 0;                                                // The SDL session at creation.
    std::shared_ptr<std::atomic<bool>> stopped_;                               // True once the callable returned 0.
    std::shared_ptr<void> registration_;   // The millisecond callable's registration token; else empty.
    std::shared_ptr<void> registrationNS_; // The nanosecond callable's registration token; else empty.
};

} // namespace Sdlx
