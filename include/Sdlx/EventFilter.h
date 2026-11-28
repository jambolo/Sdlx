// A scoped event filter: a callable that decides which events are added to the event queue.
#pragma once

#include "Event.h"
#include "Memory.h"

#include <SDL3/SDL.h>

#include <functional>
#include <memory>

namespace Sdlx
{

//! A scoped event filter: a callable that decides which events are added to the event queue. The callable returns
//! false to drop an event.
//!
//! The callable runs on the thread that adds the event. A rejected Event::push returns false with SDL_GetError()
//! cleared. An EventFilter replaces the current filter, and when it ends it restores the filter it replaced if it is
//! still the current one: no filter if what it replaced was an EventFilter that has ended, and nothing if another
//! filter replaced it. End EventFilters in reverse order of creation. Once its callable is gone, its trampoline lets
//! events through.
//!
//! A callable that throws terminates the program. An EventFilter takes no subsystem hold.
//!
//! @note   SDL runs the filter at once, on this thread, over the events already queued when the filter is installed
//!         or restored, and removes the events it rejects.
//! @note   SDL clears the filter when the events subsystem quits.
//! @warning    Create and end EventFilters on one thread: replacing and restoring the filter are not atomic.
class EventFilter
{
  public:
    //! The type of the callable. It returns false to drop the event, and runs on the thread that adds the event.
    using Function = std::function<bool(Event const &event)>;

    //! Creates an empty EventFilter.
    EventFilter() noexcept = default;

    //! Installs a callable as the event filter. The result is empty on failure (an empty function, or out of memory);
    //! call SDL_GetError for the reason.
    //!
    //! @param	function	The callable, which returns false to drop an event
    explicit EventFilter(Function function) noexcept;

    //! An EventFilter cannot be copied.
    EventFilter(EventFilter const &) = delete;

    //! An EventFilter cannot be copied.
    EventFilter &operator=(EventFilter const &) = delete;

    //! Moves the filter from another EventFilter, which becomes empty.
    EventFilter(EventFilter &&other) noexcept;

    //! Ends this filter, then moves the filter from another EventFilter, which becomes empty.
    EventFilter &operator=(EventFilter &&other) noexcept;

    //! Ends the filter, if any.
    ~EventFilter();

    //! Returns true if there is a filter.
    explicit operator bool() const noexcept { return static_cast<bool>(registration_); }

    //! Ends the filter, if any, restoring the filter it replaced if it is still the current one.
    void reset() noexcept;

  private:
    //! The filter SDL calls; it looks up the callable and lets the event through if the callable is gone.
    //!
    //! @param	userdata	The registration key
    //! @param	event	The event being added
    static bool SDLCALL trampoline(void *userdata, SDL_Event *event) noexcept;

    std::shared_ptr<void> registration_; //!< The registered callable's token: get() is its userdata; empty if none.
    SDL_EventFilter previousFilter_ = nullptr;                     //!< The filter this one replaced.
    void *previousUserdata_ = nullptr;                             //!< The userdata of the filter this one replaced.
};

} // namespace Sdlx
