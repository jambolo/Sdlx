#pragma once

#include "Window.h"

#include <SDL3/SDL.h>

#include <string>

namespace Sdlx
{

//! A wrapper for an SDL_Event.
//!
//! Unlike the other wrappers, an Event owns no resource: it holds an SDL_Event by value, and copies are independent.
//! It adds member functions that wrap SDL's functions for one event (poll, wait, push and so on), and static functions
//! that wrap the functions for the event queue.
//!
//! The wrapper never converts implicitly to SDL_Event. Use operator-> to read the event's fields (`event->key.key`),
//! and get to pass it to an SDL function.
//!
//! @warning    The strings in some events (text input and editing, and drag and drop) belong to SDL, which frees them
//!             the next time it pumps events (pump, or poll, wait or waitTimeout on any Event). Copying an Event
//!             doesn't copy the strings. Copy any string you need to keep before getting the next event.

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
    //! These wrap the SDL functions that move an event between this Event and the event queue. The events subsystem
    //! must be initialized.
    //! @{

    //! Takes the next event from the queue, if there is one (wraps SDL_PollEvent).
    bool poll();

    //! Takes the next event from the queue, waiting for one if necessary (wraps SDL_WaitEvent).
    bool wait();

    //! Takes the next event from the queue, waiting up to a time for one if necessary (wraps SDL_WaitEventTimeout).
    bool waitTimeout(Sint32 timeoutMS);

    //! Adds a copy of the event to the queue (wraps SDL_PushEvent).
    //!
    //! If the event's timestamp is 0, it is set to the current time first.
    //!
    //! @return false if the event was filtered out (and SDL_GetError is cleared), or on failure (for example, when the
    //!         queue is full or the events subsystem isn't initialized); call SDL_GetError for the reason.
    //! @note   The event queue copies the event, but not its strings, which must stay valid until it is taken.
    bool push() { return SDL_PushEvent(&event_); }

    //! @}

    //! @name Information
    //! @{

    //! Returns the window the event is about, as a borrowed Window (wraps SDL_GetWindowFromEvent).
    //!
    //! The Window never destroys the window, and reads as empty once SDL destroys it. It is empty if the event has no
    //! window or the window was destroyed. This never initializes video.
    //!
    //! @return The window.
    Window getWindow() const { return Window::borrow(SDL_GetWindowFromEvent(&event_)); }

    //! Returns a description of the event, for logging (wraps SDL_GetEventDescription).
    std::string getDescription() const;

    //! @}

    //! @name The event queue
    //! These wrap the SDL functions for the event queue as a whole. The events subsystem must be initialized.
    //! @{

    //! Gathers events from the devices into the queue (wraps SDL_PumpEvents).
    //!
    //! poll, wait and waitTimeout do this themselves.
    //!
    //! @note   This frees the strings of the last event SDL returned (see the class warning).
    static void pump() { SDL_PumpEvents(); }

    //! Adds events to the queue, or peeks at or takes events of a range of types from it (wraps SDL_PeepEvents).
    //!
    //! @param	events		The events to add, or an array to receive events. It may be nullptr to count events
    //!						when peeking.
    //! @param	count		The number of events to add, or the size of the array
    //! @param	action		SDL_ADDEVENT, SDL_PEEKEVENT or SDL_GETEVENT
    //! @param	minType		The lowest type to peek at or take (ignored for SDL_ADDEVENT)
    //! @param	maxType		The highest type to peek at or take (ignored for SDL_ADDEVENT)
    //! @return The number of events added, peeked at or taken, or -1 on failure; call SDL_GetError for the reason.
    //! @note   This doesn't pump events. Call pump first to gather new events.
    static int peep(SDL_Event *events, int count, SDL_EventAction action, Uint32 minType, Uint32 maxType)
    {
        return SDL_PeepEvents(events, count, action, minType, maxType);
    }

    //! Returns true if the queue holds an event of a type (wraps SDL_HasEvent).
    //!
    //! @param	type	The event type
    //! @return Whether the queue holds such an event.
    static bool has(Uint32 type) { return SDL_HasEvent(type); }

    //! Returns true if the queue holds an event of a range of types (wraps SDL_HasEvents).
    //!
    //! @param	minType,maxType		The lowest and highest types
    //! @return Whether the queue holds such an event.
    static bool has(Uint32 minType, Uint32 maxType) { return SDL_HasEvents(minType, maxType); }

    //! Removes the events of a type from the queue (wraps SDL_FlushEvent).
    //!
    //! @param	type	The event type
    //! @note   This doesn't pump events, so events that haven't been gathered yet stay. Call pump first to remove
    //!         those too.
    static void flush(Uint32 type) { SDL_FlushEvent(type); }

    //! Removes the events of a range of types from the queue (wraps SDL_FlushEvents).
    //!
    //! @param	minType,maxType		The lowest and highest types
    //! @note   This doesn't pump events, so events that haven't been gathered yet stay. Call pump first to remove
    //!         those too.
    static void flush(Uint32 minType, Uint32 maxType) { SDL_FlushEvents(minType, maxType); }

    //! Enables or disables the processing of a type of event (wraps SDL_SetEventEnabled).
    //!
    //! Disabling a type removes its events from the queue, and SDL stops generating them.
    //!
    //! @param	type		The event type
    //! @param	enabled		true to process events of the type
    //! @note   A disabled type only stops SDL's own events. Events sent by push or added by peep are still queued.
    static void setEnabled(Uint32 type, bool enabled) { SDL_SetEventEnabled(type, enabled); }

    //! Returns true if events of a type are processed (wraps SDL_EventEnabled).
    //!
    //! @param	type	The event type
    //! @return Whether events of the type are processed.
    static bool isEnabled(Uint32 type) { return SDL_EventEnabled(type); }

    //! Allocates consecutive event types for the application's own events (wraps SDL_RegisterEvents).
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
    static Uint32 registerEvents(int count) { return SDL_RegisterEvents(count); }

    //! @}

    //! @name Filters and watches
    //! These wrap the SDL functions that let a callback see events as they are added to the queue. A callback may be
    //! called on any thread.
    //! @{

    //! Sets the callback that decides which events are added to the queue, replacing any existing one (wraps
    //! SDL_SetEventFilter).
    //!
    //! @param	filter		The callback, which returns false to drop an event, or nullptr to remove the filter
    //! @param	userdata	The value passed to the callback
    //! @note   Events sent by push are filtered, but events added by peep aren't, and disabled events (see
    //!         setEnabled) never reach the filter. The events already in the queue aren't filtered; use filterQueue
    //!         for those.
    static void setFilter(SDL_EventFilter filter, void *userdata) { SDL_SetEventFilter(filter, userdata); }

    //! Gets the callback set by setFilter (wraps SDL_GetEventFilter).
    //!
    //! @param	filter		Receives the callback
    //! @param	userdata	Receives the value passed to the callback
    //! @return false if there is no filter.
    static bool getFilter(SDL_EventFilter &filter, void *&userdata) { return SDL_GetEventFilter(&filter, &userdata); }

    //! Adds a callback that sees every event added to the queue, after the filter (wraps SDL_AddEventWatch).
    //!
    //! The callback's return value is ignored.
    //!
    //! @param	filter		The callback
    //! @param	userdata	The value passed to the callback
    //! @return false on failure; call SDL_GetError for the reason.
    static bool addWatch(SDL_EventFilter filter, void *userdata) { return SDL_AddEventWatch(filter, userdata); }

    //! Removes a callback added by addWatch (wraps SDL_RemoveEventWatch).
    //!
    //! @param	filter		The callback
    //! @param	userdata	The value given to addWatch
    static void removeWatch(SDL_EventFilter filter, void *userdata) { SDL_RemoveEventWatch(filter, userdata); }

    //! Calls a callback on each event in the queue, and removes the events for which it returns false (wraps
    //! SDL_FilterEvents).
    //!
    //! @param	filter		The callback
    //! @param	userdata	The value passed to the callback
    static void filterQueue(SDL_EventFilter filter, void *userdata) { SDL_FilterEvents(filter, userdata); }

    //! @}

  private:
    SDL_Event event_; // The event
};

} // namespace Sdlx
