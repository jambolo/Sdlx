// A registration of a callable that sees every event added to the event queue.
#pragma once

#include "Event.h"
#include "Memory.h"

#include <SDL3/SDL.h>

#include <functional>
#include <memory>

namespace Sdlx
{

//! A registration of a callable that sees every event added to the event queue, both the events pushed with
//! Event::push and SDL's own.
//!
//! The callable sees a copy of every event that the filter (if any) lets into the queue. It cannot drop events. It runs
//! on the thread that adds the event, while SDL holds its event-watch lock.
//!
//! The callable may end its own EventWatch (by reset or destruction). A callable that throws terminates the program.
//! The strings in some events belong to SDL (see Event). An EventWatch takes no subsystem hold.
//!
//! @note   The callable must not wait for another thread that adds events, as that thread may be blocked on SDL's
//!         event-watch lock.
//! @note   SDL drops every watch when the events subsystem quits. The EventWatch then stays true but is never called
//!         again, even if events are initialized again, and ending it is harmless.
class EventWatch
{
  public:
    //! The type of the callable. It runs on the thread that adds the event.
    using Function = std::function<void(Event const &event)>;

    //! Creates an empty EventWatch.
    EventWatch() noexcept = default;

    //! Registers a callable to see every event added to the queue. The result is empty on failure (an empty function,
    //! or out of memory); call SDL_GetError for the reason.
    //!
    //! @param	function	The callable, which runs on the thread that adds the event
    explicit EventWatch(Function function) noexcept;

    //! An EventWatch cannot be copied.
    EventWatch(EventWatch const &) = delete;

    //! An EventWatch cannot be copied.
    EventWatch &operator=(EventWatch const &) = delete;

    //! Moves the registration from another EventWatch, which becomes empty.
    EventWatch(EventWatch &&other) noexcept = default;

    //! Ends this registration, then moves the registration from another EventWatch, which becomes empty.
    EventWatch &operator=(EventWatch &&other) noexcept;

    //! Ends the registration, if any.
    ~EventWatch();

    //! Returns true if there is a registration.
    explicit operator bool() const noexcept { return static_cast<bool>(registration_); }

    //! Ends the registration, if any. It never waits, and is safe to call from inside the callable.
    void reset() noexcept;

  private:
    std::shared_ptr<void> registration_; //!< The registered callable's token: get() is its userdata; empty if none.
};

} // namespace Sdlx
