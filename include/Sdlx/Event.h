#pragma once

#include "Window.h"

#include <SDL3/SDL.h>

#include <string>

namespace Sdlx
{

//! An event.
//!
//! Unlike the other Sdlx classes, an Event owns no resource: it holds an SDL_Event by value, and copies are
//! independent. It has member functions for one event (poll, wait, push and so on), and static functions for the event
//! queue.
//!
//! An Event never converts implicitly to SDL_Event. Use operator-> to read the event's fields (`event->key.key`), and
//! get for a pointer to it.
//!
//! @warning    The strings in some events (text input and editing, and drag and drop) belong to SDL, and are freed the
//!             next time events are pumped (pump, or poll, wait or waitTimeout on any Event). Copying an Event doesn't
//!             copy the strings. Copy any string you need to keep before getting the next event.
//! @see SDL_Event

class Event
{
  public:
    //! Creates an event with every field 0.
    //!
    //! Its type is SDL_EVENT_FIRST, which is not a real event.
    Event() noexcept : event_{} {}

    //! Creates an event of a type, with every other field 0.
    //!
    //! @param	type	The event type: an SDL_EventType, or a type from registerEvents
    explicit Event(Uint32 type) noexcept : event_{} { event_.type = type; }

    //! Creates a copy of an SDL_Event.
    //!
    //! @param	event	The event to copy
    explicit Event(SDL_Event const &event) noexcept : event_(event) {}

    //! Returns the event, to pass to an SDL function.
    //!
    //! @return The event.
    SDL_Event *get() noexcept { return &event_; }

    //! Returns the event, to pass to an SDL function.
    //!
    //! @return The event.
    SDL_Event const *get() const noexcept { return &event_; }

    //! Accesses the members of the event.
    //!
    //! @return The event.
    SDL_Event *operator->() noexcept { return &event_; }

    //! Accesses the members of the event.
    //!
    //! @return The event.
    SDL_Event const *operator->() const noexcept { return &event_; }

    //! Returns the event type.
    //!
    //! @return An SDL_EventType, or a type from registerEvents.
    Uint32 type() const noexcept { return event_.type; }

    //! Returns the time the event happened.
    //!
    //! @return The time, in nanoseconds since SDL was initialized.
    Uint64 timestamp() const noexcept { return event_.common.timestamp; }

    //! @name Getting and sending events
    //! These move an event between this Event and the event queue. The events subsystem must be initialized.
    //! @{

    //! Takes the next event from the queue, if there is one.
    //!
    //! @see SDL_PollEvent
    bool poll();

    //! Takes the next event from the queue, waiting for one if necessary.
    //!
    //! @see SDL_WaitEvent
    bool wait();

    //! Takes the next event from the queue, waiting up to a time for one if necessary.
    //!
    //! @see SDL_WaitEventTimeout
    bool waitTimeout(Sint32 timeoutMS);

    //! Adds a copy of the event to the queue.
    //!
    //! If the event's timestamp is 0, it is set to the current time first.
    //!
    //! @return false if the event was filtered out (and SDL_GetError is cleared), or on failure (for example, when the
    //!         queue is full or the events subsystem isn't initialized); call SDL_GetError for the reason.
    //! @note   The event queue copies the event, but not its strings, which must stay valid until it is taken.
    //! @see SDL_PushEvent
    bool push() { return SDL_PushEvent(&event_); }

    //! @}

    //! @name Information
    //! @{

    //! Returns the window the event is about, as a borrowed Window.
    //!
    //! The Window never destroys the window, and reads as empty once the window is destroyed. It is empty if the event
    //! has no window or the window was destroyed. This never initializes video.
    //!
    //! @return The window.
    //! @see SDL_GetWindowFromEvent
    Window getWindow() const { return Window::borrow(SDL_GetWindowFromEvent(&event_)); }

    //! Returns a description of the event, for logging.
    //!
    //! @see SDL_GetEventDescription
    std::string getDescription() const;

    //! @}

    //! @name The event queue
    //! These are the functions for the event queue as a whole. The events subsystem must be initialized.
    //! @{

    //! Gathers events from the devices into the queue.
    //!
    //! poll, wait and waitTimeout do this themselves.
    //!
    //! @note   This frees the strings of the last event returned (see the class warning).
    //! @see SDL_PumpEvents
    static void pump() { SDL_PumpEvents(); }

    //! Adds events to the queue, or peeks at or takes events of a range of types from it.
    //!
    //! @param	events		The events to add, or an array to receive events. It may be nullptr to count events
    //!						when peeking.
    //! @param	count		The number of events to add, or the size of the array
    //! @param	action		SDL_ADDEVENT, SDL_PEEKEVENT or SDL_GETEVENT
    //! @param	minType		The lowest type to peek at or take (ignored for SDL_ADDEVENT)
    //! @param	maxType		The highest type to peek at or take (ignored for SDL_ADDEVENT)
    //! @return The number of events added, peeked at or taken, or -1 on failure; call SDL_GetError for the reason.
    //! @note   This doesn't pump events. Call pump first to gather new events.
    //! @see SDL_PeepEvents
    static int peep(SDL_Event *events, int count, SDL_EventAction action, Uint32 minType, Uint32 maxType)
    {
        return SDL_PeepEvents(events, count, action, minType, maxType);
    }

    //! Returns true if the queue holds an event of a type.
    //!
    //! @param	type	The event type
    //! @return Whether the queue holds such an event.
    //! @see SDL_HasEvent
    static bool has(Uint32 type) { return SDL_HasEvent(type); }

    //! Returns true if the queue holds an event of a range of types.
    //!
    //! @param	minType,maxType		The lowest and highest types
    //! @return Whether the queue holds such an event.
    //! @see SDL_HasEvents
    static bool has(Uint32 minType, Uint32 maxType) { return SDL_HasEvents(minType, maxType); }

    //! Removes the events of a type from the queue.
    //!
    //! @param	type	The event type
    //! @note   This doesn't pump events, so events that haven't been gathered yet stay. Call pump first to remove
    //!         those too.
    //! @see SDL_FlushEvent
    static void flush(Uint32 type) { SDL_FlushEvent(type); }

    //! Removes the events of a range of types from the queue.
    //!
    //! @param	minType,maxType		The lowest and highest types
    //! @note   This doesn't pump events, so events that haven't been gathered yet stay. Call pump first to remove
    //!         those too.
    //! @see SDL_FlushEvents
    static void flush(Uint32 minType, Uint32 maxType) { SDL_FlushEvents(minType, maxType); }

    //! Enables or disables the processing of a type of event.
    //!
    //! Disabling a type removes its events from the queue, and SDL stops generating them.
    //!
    //! @param	type		The event type
    //! @param	enabled		true to process events of the type
    //! @note   A disabled type only stops SDL's own events. Events sent by push or added by peep are still queued.
    //! @see SDL_SetEventEnabled
    static void setEnabled(Uint32 type, bool enabled) { SDL_SetEventEnabled(type, enabled); }

    //! Returns true if events of a type are processed.
    //!
    //! @param	type	The event type
    //! @return Whether events of the type are processed.
    //! @see SDL_EventEnabled
    static bool isEnabled(Uint32 type) { return SDL_EventEnabled(type); }

    //! Allocates consecutive event types for the application's own events.
    //!
    //! @param	count	The number of types
    //! @return The first type, or 0 if there aren't enough types left.
    //!
    //! @par Example
    //! @code{.cpp}
    //! Uint32 const myEventType = Event::registerEvents(1);
    //! if (myEventType != 0)
    //! {
    //!     Event event(myEventType);
    //!     event->user.code = myEventCode;
    //!     event->user.data1 = significantData;
    //!     event->user.data2 = someOtherData;
    //!     event.push();
    //! }
    //! @endcode
    //! @see SDL_RegisterEvents
    static Uint32 registerEvents(int count) { return SDL_RegisterEvents(count); }

    //! @}

    //! @name Filters and watches
    //! These let a callback see events as they are added to the queue. A callback may be called on any thread.
    //! @{

    //! Sets the callback that decides which events are added to the queue, replacing any existing one.
    //!
    //! @param	filter		The callback, which returns false to drop an event, or nullptr to remove the filter
    //! @param	userdata	The value passed to the callback
    //! @note   Events sent by push are filtered, but events added by peep aren't, and disabled events (see
    //!         setEnabled) never reach the filter. The events already in the queue aren't filtered; use filterQueue
    //!         for those.
    //! @see SDL_SetEventFilter
    static void setFilter(SDL_EventFilter filter, void *userdata) { SDL_SetEventFilter(filter, userdata); }

    //! Gets the callback set by setFilter.
    //!
    //! @param	filter		Receives the callback
    //! @param	userdata	Receives the value passed to the callback
    //! @return false if there is no filter.
    //! @see SDL_GetEventFilter
    static bool getFilter(SDL_EventFilter &filter, void *&userdata) { return SDL_GetEventFilter(&filter, &userdata); }

    //! Adds a callback that sees every event added to the queue, after the filter.
    //!
    //! The callback's return value is ignored.
    //!
    //! @param	filter		The callback
    //! @param	userdata	The value passed to the callback
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_AddEventWatch
    static bool addWatch(SDL_EventFilter filter, void *userdata) { return SDL_AddEventWatch(filter, userdata); }

    //! Removes a callback added by addWatch.
    //!
    //! @param	filter		The callback
    //! @param	userdata	The value given to addWatch
    //! @see SDL_RemoveEventWatch
    static void removeWatch(SDL_EventFilter filter, void *userdata) { SDL_RemoveEventWatch(filter, userdata); }

    //! Calls a callback on each event in the queue, and removes the events for which it returns false.
    //!
    //! @param	filter		The callback
    //! @param	userdata	The value passed to the callback
    //! @see SDL_FilterEvents
    static void filterQueue(SDL_EventFilter filter, void *userdata) { SDL_FilterEvents(filter, userdata); }

    //! @}

  private:
    SDL_Event event_; // The event
};

} // namespace Sdlx
