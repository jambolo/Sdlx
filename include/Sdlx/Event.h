#pragma once

#include "Window.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <string>

namespace Sdlx {

//! An event, such as a key press, a mouse motion or a change to a window.
//!
//! The event queue collects input and system events, and the application's own. Take events from it with poll, wait or
//! waitTimeout, usually in a loop that handles each event in turn, and read an event's fields with operator->
//! (`event->key.key`) after checking its type. To send an event of the application's own, make an Event of a type from
//! registerEvents and push it. The static functions work on the queue as a whole: gathering events (pump), looking at
//! and removing events (peep, has, flush), choosing which types are generated (setEnabled), and filters and watches.
//! EventFilter and EventWatch are scoped versions of setFilter and addWatch that take any callable.
//!
//! The queue functions need the events subsystem to be initialized; initializing the video subsystem (a Window does)
//! also initializes it.
//!
//! An Event holds its event by value and owns nothing: copies are independent, and nothing is freed when an Event is
//! destroyed. An Event never converts implicitly to SDL_Event; get returns a pointer to the SDL_Event, for SDL
//! functions.
//!
//! @warning    The strings in some events (text input and editing, and drag and drop) belong to the event queue, and
//!             are freed the next time events are pumped (pump, or poll, wait or waitTimeout on any Event). Copying an
//!             Event doesn't copy the strings. Copy any string you need to keep before getting the next event.
//! @see SDL_Event

class Event {
  public:
    //! Creates an event with every field 0.
    //!
    //! Its type is SDL_EVENT_FIRST, which is not a real event. Use it as the Event that poll, wait or waitTimeout
    //! fills.
    Event() noexcept : event_{} {}

    //! Creates an event of a type, with every other field 0.
    //!
    //! Set its fields with operator->, then send it with push.
    //!
    //! @param type The event type: an SDL_EventType, or a type from registerEvents
    explicit Event(std::uint32_t type) noexcept : event_{} { event_.type = type; }

    //! Creates a copy of an SDL_Event.
    //!
    //! Use it for an event that an SDL function or callback gives. The strings in the event are not copied (see the
    //! class warning).
    //!
    //! @param event The event to copy
    explicit Event(SDL_Event const &event) noexcept : event_(event) {}

    //! Returns a pointer to the event.
    //!
    //! Use it to pass the event to an SDL function. The pointer is valid while this Event exists.
    //!
    //! @return The event.
    SDL_Event *get() noexcept { return &event_; }

    //! Returns a pointer to the event.
    //!
    //! Use it to pass the event to an SDL function. The pointer is valid while this Event exists.
    //!
    //! @return The event.
    SDL_Event const *get() const noexcept { return &event_; }

    //! Gives access to the fields of the event.
    //!
    //! Which fields hold the event's data depends on its type: for example `event->key` for SDL_EVENT_KEY_DOWN and
    //! `event->user` for a type from registerEvents. Check type first.
    //!
    //! @return The event.
    SDL_Event *operator->() noexcept { return &event_; }

    //! Gives access to the fields of the event.
    //!
    //! Which fields hold the event's data depends on its type: for example `event->key` for SDL_EVENT_KEY_DOWN and
    //! `event->user` for a type from registerEvents. Check type first.
    //!
    //! @return The event.
    SDL_Event const *operator->() const noexcept { return &event_; }

    //! Returns the type of the event.
    //!
    //! The type tells what happened and which fields hold the event's data.
    //!
    //! @return An SDL_EventType, or a type from registerEvents.
    std::uint32_t type() const noexcept { return event_.type; }

    //! Returns the time the event happened.
    //!
    //! The time is on the clock of SDL_GetTicksNS, so it can be compared with that and with other events' times.
    //!
    //! @return The time, in nanoseconds since SDL was initialized.
    std::uint64_t timestamp() const noexcept { return event_.common.timestamp; }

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
    bool waitTimeout(std::int32_t timeoutMS);

    //! Adds a copy of the event to the queue.
    //!
    //! If the event's timestamp is 0, it is set to the current time first. The filter (setFilter or an EventFilter)
    //! and the watches (addWatch or an EventWatch) see the event before it is queued, on this thread, and the filter
    //! can drop it. push may be called from any thread.
    //!
    //! @return true on success; false if the filter dropped the event (SDL_GetError is then cleared), or on failure,
    //!         for example when the queue is full or the events subsystem isn't initialized; call SDL_GetError for the
    //!         reason.
    //! @note   The event queue copies the event, but not its strings, which must stay valid until it is taken.
    //! @see SDL_PushEvent
    bool push() { return SDL_PushEvent(&event_); }

    //! @}

    //! @name Information
    //! @{

    //! Returns the window the event is about.
    //!
    //! The returned Window does not own the window: it never destroys it, and becomes empty when the window is
    //! destroyed. It is empty if the event is not about a window or its window no longer exists. Calling this does not
    //! initialize the video subsystem.
    //!
    //! @return The window, or an empty Window.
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
    //! poll, wait and waitTimeout do this themselves. Call pump before peep, has or flush, which don't. Call it on the
    //! main thread.
    //!
    //! @note   This frees the strings of the last event returned (see the class warning).
    //! @see SDL_PumpEvents
    static void pump() { SDL_PumpEvents(); }

    //! Adds events to the queue, or peeks at or takes events of a range of types from it.
    //!
    //! With SDL_ADDEVENT, the events are added to the back of the queue; the filter and the watches don't see them.
    //! With SDL_PEEKEVENT, up to count events whose types are in the range are copied from the front of the queue and
    //! left there; with SDL_GETEVENT, they are also removed. Use SDL_EVENT_FIRST and SDL_EVENT_LAST as the range for
    //! every type. peep may be called from any thread.
    //!
    //! @param events The events to add, or an array to receive events. It may be nullptr to count events when peeking.
    //! @param count The number of events to add, or the size of the array
    //! @param action SDL_ADDEVENT, SDL_PEEKEVENT or SDL_GETEVENT
    //! @param minType The lowest type to peek at or take (ignored for SDL_ADDEVENT)
    //! @param maxType The highest type to peek at or take (ignored for SDL_ADDEVENT)
    //! @return The number of events added, peeked at or taken, or -1 on failure; call SDL_GetError for the reason.
    //! @note   This doesn't pump events. Call pump first to gather new events.
    //! @see SDL_PeepEvents
    static int peep(SDL_Event *events, int count, SDL_EventAction action, std::uint32_t minType,
                    std::uint32_t maxType) {
        return SDL_PeepEvents(events, count, action, minType, maxType);
    }

    //! Tests whether the queue holds an event of a type.
    //!
    //! The events stay in the queue. Events that haven't been gathered yet are not seen; call pump first to see those
    //! too.
    //!
    //! @param type The event type
    //! @return true if the queue holds such an event.
    //! @see SDL_HasEvent
    static bool has(std::uint32_t type) { return SDL_HasEvent(type); }

    //! Tests whether the queue holds an event of a range of types.
    //!
    //! The events stay in the queue. Events that haven't been gathered yet are not seen; call pump first to see those
    //! too.
    //!
    //! @param minType,maxType The lowest and highest types
    //! @return true if the queue holds such an event.
    //! @see SDL_HasEvents
    static bool has(std::uint32_t minType, std::uint32_t maxType) { return SDL_HasEvents(minType, maxType); }

    //! Removes the events of a type from the queue.
    //!
    //! Use it to drop events that are no longer wanted, for example the mouse events that piled up while the
    //! application was busy. It may be called from any thread.
    //!
    //! @param type The event type
    //! @note   This doesn't pump events, so events that haven't been gathered yet stay. Call pump first to remove
    //!         those too.
    //! @see SDL_FlushEvent
    static void flush(std::uint32_t type) { SDL_FlushEvent(type); }

    //! Removes the events of a range of types from the queue.
    //!
    //! It may be called from any thread.
    //!
    //! @param minType,maxType The lowest and highest types
    //! @note   This doesn't pump events, so events that haven't been gathered yet stay. Call pump first to remove
    //!         those too.
    //! @see SDL_FlushEvents
    static void flush(std::uint32_t minType, std::uint32_t maxType) { SDL_FlushEvents(minType, maxType); }

    //! Enables or disables a type of event.
    //!
    //! Disabling a type removes its events from the queue, and the events of that type that devices and the system
    //! would report are no longer generated. It may be called from any thread.
    //!
    //! @param type The event type
    //! @param enabled true to process events of the type
    //! @note   A disabled type only stops the events that are generated for the application. Events sent by push or
    //!         added by peep are still queued.
    //! @see SDL_SetEventEnabled
    static void setEnabled(std::uint32_t type, bool enabled) { SDL_SetEventEnabled(type, enabled); }

    //! Tests whether a type of event is enabled.
    //!
    //! See setEnabled.
    //!
    //! @param type The event type
    //! @return true if events of the type are processed.
    //! @see SDL_EventEnabled
    static bool isEnabled(std::uint32_t type) { return SDL_EventEnabled(type); }

    //! Allocates consecutive event types for the application's own events.
    //!
    //! The types run from the returned type to that type plus count minus 1, and differ from every other event type.
    //! Make an Event of one of them, put the data in its user fields, and push it.
    //!
    //! @param count The number of types
    //! @return The first type, or 0 if there aren't enough types left.
    //!
    //! @par Example
    //! @code{.cpp}
    //! std::uint32_t const myEventType = Event::registerEvents(1);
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
    static std::uint32_t registerEvents(int count) { return SDL_RegisterEvents(count); }

    //! @}

    //! @name Filters and watches
    //! These let a callback see events as they are added to the queue. A callback may be called on any thread.
    //! EventFilter and EventWatch do the same with any callable, for as long as they exist.
    //! @{

    //! Sets the callback that decides which events are added to the queue.
    //!
    //! The new filter replaces any existing one, including one set by an EventFilter. It runs at once, on this thread,
    //! over the events already in the queue, and the events it rejects are removed. Afterward it runs on each event
    //! before the event is added, on the thread that adds it, which may be another thread. The filter is removed when
    //! the events subsystem quits.
    //!
    //! @param filter The callback, which returns false to drop an event, or nullptr to remove the filter
    //! @param userdata The value passed to the callback
    //! @note   Events sent by push are filtered, but events added by peep aren't, and disabled events (see
    //!         setEnabled) never reach the filter.
    //! @see SDL_SetEventFilter
    static void setFilter(SDL_EventFilter filter, void *userdata) { SDL_SetEventFilter(filter, userdata); }

    //! Gets the current filter.
    //!
    //! The filter may have been set by setFilter or by an EventFilter.
    //!
    //! @param filter Receives the callback, or nullptr if there is no filter
    //! @param userdata Receives the value passed to the callback
    //! @return true if there is a filter, false if not.
    //! @see SDL_GetEventFilter
    static bool getFilter(SDL_EventFilter &filter, void *&userdata) { return SDL_GetEventFilter(&filter, &userdata); }

    //! Adds a callback that sees every event added to the queue.
    //!
    //! The callback sees each event that the filter (if any) lets into the queue, on the thread that adds the event.
    //! Its return value is ignored. Remove it with removeWatch; every watch is removed when the events subsystem quits.
    //!
    //! @param filter The callback
    //! @param userdata The value passed to the callback
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_AddEventWatch
    static bool addWatch(SDL_EventFilter filter, void *userdata) { return SDL_AddEventWatch(filter, userdata); }

    //! Removes a callback added by addWatch.
    //!
    //! The callback and the value must be the ones given to addWatch. It may be called from inside the callback. If
    //! another thread is delivering an event to the watches, it waits for that to finish.
    //!
    //! @param filter The callback
    //! @param userdata The value given to addWatch
    //! @see SDL_RemoveEventWatch
    static void removeWatch(SDL_EventFilter filter, void *userdata) { SDL_RemoveEventWatch(filter, userdata); }

    //! Removes the events in the queue that a callback rejects.
    //!
    //! The callback runs at once, on this thread, on each event in the queue, and the events for which it returns
    //! false are removed. The filter set by setFilter is not changed.
    //!
    //! @param filter The callback
    //! @param userdata The value passed to the callback
    //! @see SDL_FilterEvents
    static void filterQueue(SDL_EventFilter filter, void *userdata) { SDL_FilterEvents(filter, userdata); }

    //! @}

  private:
    SDL_Event event_; // The event
};

} // namespace Sdlx
