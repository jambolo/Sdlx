// A registration of a callable that sees every event added to the event queue.
#pragma once

#include "Event.h"
#include "Memory.h"

#include <SDL3/SDL.h>

#include <functional>
#include <memory>

namespace Sdlx {

//! A callable that sees every event added to the event queue.
//!
//! An EventWatch calls its callable on each event that enters the queue, from its construction until it is reset or
//! destroyed: the events sent by Event::push and those generated for the application, after the filter (if any) has
//! let them in. The callable sees a copy of the event and cannot drop it. Use it to react to an event at the moment it
//! is reported, or to see events without changing the application's event loop. Several EventWatches can exist at
//! once.
//!
//! The callable runs on the thread that adds the event, which may be another thread than the one that made the
//! EventWatch, so what it uses must be safe to use there:
//!
//! @code{.cpp}
//! std::atomic<int> keyPresses{0};
//! EventWatch watch([&keyPresses](Event const &event) {
//!     if (event.type() == Event::Type::KEY_DOWN)
//!     {
//!         ++keyPresses; // may run on another thread, so keyPresses is atomic
//!     }
//! });
//! // watch is destroyed first, so the callable never uses keyPresses after it is gone
//! @endcode
//!
//! While the callable runs, other threads that add events wait. The callable may end its own EventWatch (with reset
//! or by destroying it). A callable that throws terminates the program. The strings in some events are freed soon
//! after the event (see Event).
//!
//! An EventWatch is move-only. A default-constructed or moved-from EventWatch is empty, and so is one whose
//! constructor failed; call SDL_GetError for the reason. An EventWatch does not keep the events subsystem initialized.
//! When the events subsystem quits, every watch is removed: the EventWatch still tests true, but its callable is never
//! called again, even if the events subsystem is initialized again, and ending it is harmless.
//!
//! @warning    The callable must not wait for another thread that adds events: that thread may be waiting for the
//!             callable to return.
//! @warning    End the EventWatch before anything its callable uses is destroyed.
//! @see SDL_AddEventWatch, SDL_RemoveEventWatch
class EventWatch {
  public:
    //! The type of the callable.
    //!
    //! It receives each event added to the queue, and runs on the thread that adds the event.
    using Function = std::function<void(Event const &event)>;

    EventWatch() noexcept = default;

    //! Registers a callable to see every event added to the queue.
    //!
    //! @see SDL_AddEventWatch
    explicit EventWatch(Function function) noexcept;

    EventWatch(EventWatch const &) = delete;

    //! Not allowed: an EventWatch cannot be copied.
    EventWatch &operator=(EventWatch const &) = delete;

    //! Moves an EventWatch; the moved-from EventWatch is empty.
    EventWatch(EventWatch &&other) noexcept = default;

    //! Ends this registration and takes the registration of another EventWatch.
    EventWatch &operator=(EventWatch &&other) noexcept;

    //! Destroys the EventWatch.
    ~EventWatch();

    //! Tests whether the EventWatch holds a registration.
    //!
    //! An EventWatch is empty if it was default-constructed, moved from or reset, or if its constructor failed. It
    //! still tests true after the events subsystem has quit.
    //!
    //! @return true if the EventWatch holds a registration.
    explicit operator bool() const noexcept { return static_cast<bool>(registration_); }

    //! Ends the registration.
    //!
    //! @see SDL_RemoveEventWatch
    void reset() noexcept;

  private:
    std::shared_ptr<void> registration_; // The registered callable's token: get() is its userdata; empty if none.
};

} // namespace Sdlx
