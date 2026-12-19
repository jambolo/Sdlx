// A scoped event filter: a callable that decides which events are added to the event queue.
#pragma once

#include "Event.h"
#include "Memory.h"

#include <SDL3/SDL.h>

#include <functional>
#include <memory>

namespace Sdlx {

//! A callable that decides which events are added to the event queue.
//!
//! An EventFilter installs its callable as the event filter, from its construction until it is reset or destroyed.
//! The callable runs on each event before the event is added to the queue, and returns false to drop it. Use it to
//! keep unwanted events out of the queue, or to handle an event at the moment it is reported. Events sent by
//! Event::push are filtered too: push returns false for an event the filter drops, with SDL_GetError cleared. Events
//! added by Event::peep are not filtered.
//!
//! There is one filter at a time. An EventFilter replaces the current filter (set by Event::setFilter or another
//! EventFilter), and when it ends it puts that filter back if it is still the current one: no filter if what it
//! replaced was an EventFilter that has ended, and nothing if another filter has replaced it since. Installing a
//! filter, or putting one back, runs it at once, on this thread, over the events already in the queue, and removes
//! the events it rejects.
//!
//! The callable runs on the thread that adds the event, which may be another thread than the one that made the
//! EventFilter, so what it uses must be safe to use there. A callable that throws terminates the program.
//!
//! An EventFilter is move-only. A default-constructed or moved-from EventFilter is empty, and so is one whose
//! constructor failed; call SDL_GetError for the reason. An EventFilter does not keep the events subsystem
//! initialized. When the events subsystem quits, the filter is removed and its callable is not called again; the
//! EventFilter still tests true, and ending it is harmless.
//!
//! @warning    Nested EventFilters must end in the reverse of the order they were made.
//! @warning    Create and end EventFilters on one thread: replacing and putting back the filter are not atomic.
//! @warning    End the EventFilter before anything its callable uses is destroyed.
//! @see SDL_SetEventFilter, SDL_GetEventFilter, SDL_EventFilter
class EventFilter {
  public:
    //! The type of the callable.
    //!
    //! It receives each event before it is added to the queue, and returns false to drop it. It runs on the thread
    //! that adds the event.
    using Function = std::function<bool(Event const &event)>;

    EventFilter() noexcept = default;

    //! Installs a callable as the event filter.
    //!
    //! @see SDL_GetEventFilter, SDL_SetEventFilter
    explicit EventFilter(Function function) noexcept;

    EventFilter(EventFilter const &) = delete;

    //! Not allowed: an EventFilter cannot be copied.
    EventFilter &operator=(EventFilter const &) = delete;

    //! Moves the filter from another EventFilter.
    EventFilter(EventFilter &&other) noexcept;

    //! Ends this filter and takes the filter of another EventFilter.
    EventFilter &operator=(EventFilter &&other) noexcept;

    //! Destroys the EventFilter.
    ~EventFilter();

    //! Tests whether the EventFilter holds a filter.
    //!
    //! An EventFilter is empty if it was default-constructed, moved from or reset, or if its constructor failed. It
    //! still tests true after the events subsystem has quit.
    //!
    //! @return true if the EventFilter holds a filter.
    explicit operator bool() const noexcept { return static_cast<bool>(registration_); }

    //! Ends the filter.
    //!
    //! @see SDL_GetEventFilter, SDL_SetEventFilter
    void reset() noexcept;

  private:
    // The filter SDL calls; it looks up the callable and lets the event through if the callable is gone.
    static bool SDLCALL trampoline(void *userdata, SDL_Event *event) noexcept;

    std::shared_ptr<void> registration_;       // The registered callable's token: get() is its userdata; empty if none.
    SDL_EventFilter previousFilter_ = nullptr; // The filter this one replaced.
    void *previousUserdata_ = nullptr;         // The userdata of the filter this one replaced.
};

} // namespace Sdlx
