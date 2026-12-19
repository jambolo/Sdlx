#pragma once

#include "Window.h"

#include <SDL3/SDL.h>

#include <chrono>
#include <cstdint>
#include <string>
#include <type_traits>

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
    //! What a peek at the event queue does.
    //!
    //! @see SDL_EventAction
    enum class Action : std::underlying_type_t<SDL_EventAction> {
        //! Add events to the back of the queue.
        ADD_EVENT = SDL_ADDEVENT,
        //! Check but don't remove events from the queue front.
        PEEK_EVENT = SDL_PEEKEVENT,
        //! Retrieve/remove events from the front of the queue.
        GET_EVENT = SDL_GETEVENT,
    };

    //! A type of event.
    //!
    //! @see SDL_EventType
    enum class Type : std::underlying_type_t<SDL_EventType> {
        //! Not an event: the lowest value, for the start of a range of every type.
        FIRST = SDL_EVENT_FIRST,
        //! User-requested quit.
        QUIT = SDL_EVENT_QUIT,
        //! The operating system is terminating the application. Handle it with an EventWatch, because it can arrive
        //! before the event queue is read. On iOS it comes from applicationWillTerminate, and on Android from
        //! onDestroy.
        TERMINATING = SDL_EVENT_TERMINATING,
        //! The application is low on memory and should free memory if it can. Handle it with an EventWatch, because it
        //! can arrive before the event queue is read. On iOS it comes from applicationDidReceiveMemoryWarning, and on
        //! Android from onTrimMemory.
        LOW_MEMORY = SDL_EVENT_LOW_MEMORY,
        //! The application is about to enter the background. Handle it with an EventWatch, because it can arrive before
        //! the event queue is read. On iOS it comes from applicationWillResignActive, and on Android from onPause.
        WILL_ENTER_BACKGROUND = SDL_EVENT_WILL_ENTER_BACKGROUND,
        //! The application entered the background and may get no CPU time for a while. Handle it with an EventWatch,
        //! because it can arrive before the event queue is read. On iOS it comes from applicationDidEnterBackground,
        //! and on Android from onPause.
        DID_ENTER_BACKGROUND = SDL_EVENT_DID_ENTER_BACKGROUND,
        //! The application is about to enter the foreground. Handle it with an EventWatch, because it can arrive before
        //! the event queue is read. On iOS it comes from applicationWillEnterForeground, and on Android from onResume.
        WILL_ENTER_FOREGROUND = SDL_EVENT_WILL_ENTER_FOREGROUND,
        //! The application is now interactive. Handle it with an EventWatch, because it can arrive before the event
        //! queue is read. On iOS it comes from applicationDidBecomeActive, and on Android from onResume.
        DID_ENTER_FOREGROUND = SDL_EVENT_DID_ENTER_FOREGROUND,
        //! The user's locale preferences have changed.
        LOCALE_CHANGED = SDL_EVENT_LOCALE_CHANGED,
        //! The system theme changed.
        SYSTEM_THEME_CHANGED = SDL_EVENT_SYSTEM_THEME_CHANGED,
        //! Display orientation has changed to data1.
        DISPLAY_ORIENTATION = SDL_EVENT_DISPLAY_ORIENTATION,
        //! Display has been added to the system.
        DISPLAY_ADDED = SDL_EVENT_DISPLAY_ADDED,
        //! Display has been removed from the system.
        DISPLAY_REMOVED = SDL_EVENT_DISPLAY_REMOVED,
        //! Display has changed position.
        DISPLAY_MOVED = SDL_EVENT_DISPLAY_MOVED,
        //! Display has changed desktop mode.
        DISPLAY_DESKTOP_MODE_CHANGED = SDL_EVENT_DISPLAY_DESKTOP_MODE_CHANGED,
        //! Display has changed current mode.
        DISPLAY_CURRENT_MODE_CHANGED = SDL_EVENT_DISPLAY_CURRENT_MODE_CHANGED,
        //! Display has changed content scale.
        DISPLAY_CONTENT_SCALE_CHANGED = SDL_EVENT_DISPLAY_CONTENT_SCALE_CHANGED,
        //! Display has changed usable bounds.
        DISPLAY_USABLE_BOUNDS_CHANGED = SDL_EVENT_DISPLAY_USABLE_BOUNDS_CHANGED,
        //! The first display event.
        DISPLAY_FIRST = SDL_EVENT_DISPLAY_FIRST,
        //! The last display event.
        DISPLAY_LAST = SDL_EVENT_DISPLAY_LAST,
        //! Window has been shown.
        WINDOW_SHOWN = SDL_EVENT_WINDOW_SHOWN,
        //! Window has been hidden.
        WINDOW_HIDDEN = SDL_EVENT_WINDOW_HIDDEN,
        //! Window has been exposed and should be redrawn, and can be redrawn directly from event watchers for this
        //! event. data1 is 1 for live-resize expose events, 0 otherwise.
        WINDOW_EXPOSED = SDL_EVENT_WINDOW_EXPOSED,
        //! Window has been moved to data1, data2.
        WINDOW_MOVED = SDL_EVENT_WINDOW_MOVED,
        //! Window has been resized to data1xdata2.
        WINDOW_RESIZED = SDL_EVENT_WINDOW_RESIZED,
        //! The pixel size of the window has changed to data1xdata2.
        WINDOW_PIXEL_SIZE_CHANGED = SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED,
        //! The pixel size of a Metal view associated with the window has changed.
        WINDOW_METAL_VIEW_RESIZED = SDL_EVENT_WINDOW_METAL_VIEW_RESIZED,
        //! Window has been minimized.
        WINDOW_MINIMIZED = SDL_EVENT_WINDOW_MINIMIZED,
        //! Window has been maximized.
        WINDOW_MAXIMIZED = SDL_EVENT_WINDOW_MAXIMIZED,
        //! Window has been restored to normal size and position.
        WINDOW_RESTORED = SDL_EVENT_WINDOW_RESTORED,
        //! Window has gained mouse focus.
        WINDOW_MOUSE_ENTER = SDL_EVENT_WINDOW_MOUSE_ENTER,
        //! Window has lost mouse focus.
        WINDOW_MOUSE_LEAVE = SDL_EVENT_WINDOW_MOUSE_LEAVE,
        //! Window has gained keyboard focus.
        WINDOW_FOCUS_GAINED = SDL_EVENT_WINDOW_FOCUS_GAINED,
        //! Window has lost keyboard focus.
        WINDOW_FOCUS_LOST = SDL_EVENT_WINDOW_FOCUS_LOST,
        //! The window manager requests that the window be closed.
        WINDOW_CLOSE_REQUESTED = SDL_EVENT_WINDOW_CLOSE_REQUESTED,
        //! A hit test on the window returned a result other than Window::HitTestResult::NORMAL.
        WINDOW_HIT_TEST = SDL_EVENT_WINDOW_HIT_TEST,
        //! The ICC profile of the window's display has changed.
        WINDOW_ICC_PROFILE_CHANGED = SDL_EVENT_WINDOW_ICCPROF_CHANGED,
        //! Window has been moved to display data1.
        WINDOW_DISPLAY_CHANGED = SDL_EVENT_WINDOW_DISPLAY_CHANGED,
        //! Window display scale has been changed.
        WINDOW_DISPLAY_SCALE_CHANGED = SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED,
        //! The window safe area has been changed.
        WINDOW_SAFE_AREA_CHANGED = SDL_EVENT_WINDOW_SAFE_AREA_CHANGED,
        //! The window has been occluded.
        WINDOW_OCCLUDED = SDL_EVENT_WINDOW_OCCLUDED,
        //! The window has entered fullscreen mode.
        WINDOW_ENTER_FULLSCREEN = SDL_EVENT_WINDOW_ENTER_FULLSCREEN,
        //! The window has left fullscreen mode.
        WINDOW_LEAVE_FULLSCREEN = SDL_EVENT_WINDOW_LEAVE_FULLSCREEN,
        //! The window with the associated ID is being or has been destroyed. If this event is being handled in an
        //! EventWatch, the window still exists and its properties can still be read. Otherwise, the window has already
        //! been destroyed and everything associated with it is invalid.
        WINDOW_DESTROYED = SDL_EVENT_WINDOW_DESTROYED,
        //! Window HDR properties have changed.
        WINDOW_HDR_STATE_CHANGED = SDL_EVENT_WINDOW_HDR_STATE_CHANGED,
        //! The first window event.
        WINDOW_FIRST = SDL_EVENT_WINDOW_FIRST,
        //! The last window event.
        WINDOW_LAST = SDL_EVENT_WINDOW_LAST,
        //! Key pressed.
        KEY_DOWN = SDL_EVENT_KEY_DOWN,
        //! Key released.
        KEY_UP = SDL_EVENT_KEY_UP,
        //! Keyboard text editing (composition).
        TEXT_EDITING = SDL_EVENT_TEXT_EDITING,
        //! Keyboard text input.
        TEXT_INPUT = SDL_EVENT_TEXT_INPUT,
        //! Keymap changed due to a system event such as an input language or keyboard layout change.
        KEYMAP_CHANGED = SDL_EVENT_KEYMAP_CHANGED,
        //! A new keyboard has been inserted into the system.
        KEYBOARD_ADDED = SDL_EVENT_KEYBOARD_ADDED,
        //! A keyboard has been removed.
        KEYBOARD_REMOVED = SDL_EVENT_KEYBOARD_REMOVED,
        //! Keyboard text editing candidates.
        TEXT_EDITING_CANDIDATES = SDL_EVENT_TEXT_EDITING_CANDIDATES,
        //! The on-screen keyboard has been shown.
        SCREEN_KEYBOARD_SHOWN = SDL_EVENT_SCREEN_KEYBOARD_SHOWN,
        //! The on-screen keyboard has been hidden.
        SCREEN_KEYBOARD_HIDDEN = SDL_EVENT_SCREEN_KEYBOARD_HIDDEN,
        //! Mouse moved.
        MOUSE_MOTION = SDL_EVENT_MOUSE_MOTION,
        //! Mouse button pressed.
        MOUSE_BUTTON_DOWN = SDL_EVENT_MOUSE_BUTTON_DOWN,
        //! Mouse button released.
        MOUSE_BUTTON_UP = SDL_EVENT_MOUSE_BUTTON_UP,
        //! Mouse wheel motion.
        MOUSE_WHEEL = SDL_EVENT_MOUSE_WHEEL,
        //! A new mouse has been inserted into the system.
        MOUSE_ADDED = SDL_EVENT_MOUSE_ADDED,
        //! A mouse has been removed.
        MOUSE_REMOVED = SDL_EVENT_MOUSE_REMOVED,
        //! Joystick axis motion.
        JOYSTICK_AXIS_MOTION = SDL_EVENT_JOYSTICK_AXIS_MOTION,
        //! Joystick trackball motion.
        JOYSTICK_BALL_MOTION = SDL_EVENT_JOYSTICK_BALL_MOTION,
        //! Joystick hat position change.
        JOYSTICK_HAT_MOTION = SDL_EVENT_JOYSTICK_HAT_MOTION,
        //! Joystick button pressed.
        JOYSTICK_BUTTON_DOWN = SDL_EVENT_JOYSTICK_BUTTON_DOWN,
        //! Joystick button released.
        JOYSTICK_BUTTON_UP = SDL_EVENT_JOYSTICK_BUTTON_UP,
        //! A new joystick has been inserted into the system.
        JOYSTICK_ADDED = SDL_EVENT_JOYSTICK_ADDED,
        //! An opened joystick has been removed.
        JOYSTICK_REMOVED = SDL_EVENT_JOYSTICK_REMOVED,
        //! Joystick battery level change.
        JOYSTICK_BATTERY_UPDATED = SDL_EVENT_JOYSTICK_BATTERY_UPDATED,
        //! Joystick update is complete.
        JOYSTICK_UPDATE_COMPLETE = SDL_EVENT_JOYSTICK_UPDATE_COMPLETE,
        //! Gamepad axis motion.
        GAMEPAD_AXIS_MOTION = SDL_EVENT_GAMEPAD_AXIS_MOTION,
        //! Gamepad button pressed.
        GAMEPAD_BUTTON_DOWN = SDL_EVENT_GAMEPAD_BUTTON_DOWN,
        //! Gamepad button released.
        GAMEPAD_BUTTON_UP = SDL_EVENT_GAMEPAD_BUTTON_UP,
        //! A new gamepad has been inserted into the system.
        GAMEPAD_ADDED = SDL_EVENT_GAMEPAD_ADDED,
        //! A gamepad has been removed.
        GAMEPAD_REMOVED = SDL_EVENT_GAMEPAD_REMOVED,
        //! The gamepad mapping was updated.
        GAMEPAD_REMAPPED = SDL_EVENT_GAMEPAD_REMAPPED,
        //! Gamepad touchpad was touched.
        GAMEPAD_TOUCHPAD_DOWN = SDL_EVENT_GAMEPAD_TOUCHPAD_DOWN,
        //! Gamepad touchpad finger was moved.
        GAMEPAD_TOUCHPAD_MOTION = SDL_EVENT_GAMEPAD_TOUCHPAD_MOTION,
        //! Gamepad touchpad finger was lifted.
        GAMEPAD_TOUCHPAD_UP = SDL_EVENT_GAMEPAD_TOUCHPAD_UP,
        //! Gamepad sensor was updated.
        GAMEPAD_SENSOR_UPDATE = SDL_EVENT_GAMEPAD_SENSOR_UPDATE,
        //! Gamepad update is complete.
        GAMEPAD_UPDATE_COMPLETE = SDL_EVENT_GAMEPAD_UPDATE_COMPLETE,
        //! Gamepad Steam handle has changed.
        GAMEPAD_STEAM_HANDLE_UPDATED = SDL_EVENT_GAMEPAD_STEAM_HANDLE_UPDATED,
        //! A finger down event.
        FINGER_DOWN = SDL_EVENT_FINGER_DOWN,
        //! A finger up event.
        FINGER_UP = SDL_EVENT_FINGER_UP,
        //! A finger motion event.
        FINGER_MOTION = SDL_EVENT_FINGER_MOTION,
        //! A finger canceled event.
        FINGER_CANCELED = SDL_EVENT_FINGER_CANCELED,
        //! Pinch gesture started.
        PINCH_BEGIN = SDL_EVENT_PINCH_BEGIN,
        //! Pinch gesture updated.
        PINCH_UPDATE = SDL_EVENT_PINCH_UPDATE,
        //! Pinch gesture ended.
        PINCH_END = SDL_EVENT_PINCH_END,
        //! The clipboard changed.
        CLIPBOARD_UPDATE = SDL_EVENT_CLIPBOARD_UPDATE,
        //! The system requests a file open.
        DROP_FILE = SDL_EVENT_DROP_FILE,
        //! Text/plain drag-and-drop event.
        DROP_TEXT = SDL_EVENT_DROP_TEXT,
        //! A new set of drops is beginning (NULL filename).
        DROP_BEGIN = SDL_EVENT_DROP_BEGIN,
        //! Current set of drops is now complete (NULL filename).
        DROP_COMPLETE = SDL_EVENT_DROP_COMPLETE,
        //! Position while moving over the window.
        DROP_POSITION = SDL_EVENT_DROP_POSITION,
        //! A new audio device is available.
        AUDIO_DEVICE_ADDED = SDL_EVENT_AUDIO_DEVICE_ADDED,
        //! An audio device has been removed.
        AUDIO_DEVICE_REMOVED = SDL_EVENT_AUDIO_DEVICE_REMOVED,
        //! An audio device's format has been changed by the system.
        AUDIO_DEVICE_FORMAT_CHANGED = SDL_EVENT_AUDIO_DEVICE_FORMAT_CHANGED,
        //! A sensor was updated.
        SENSOR_UPDATE = SDL_EVENT_SENSOR_UPDATE,
        //! Pressure-sensitive pen has become available.
        PEN_PROXIMITY_IN = SDL_EVENT_PEN_PROXIMITY_IN,
        //! Pressure-sensitive pen has become unavailable.
        PEN_PROXIMITY_OUT = SDL_EVENT_PEN_PROXIMITY_OUT,
        //! Pressure-sensitive pen touched drawing surface.
        PEN_DOWN = SDL_EVENT_PEN_DOWN,
        //! Pressure-sensitive pen stopped touching drawing surface.
        PEN_UP = SDL_EVENT_PEN_UP,
        //! Pressure-sensitive pen button pressed.
        PEN_BUTTON_DOWN = SDL_EVENT_PEN_BUTTON_DOWN,
        //! Pressure-sensitive pen button released.
        PEN_BUTTON_UP = SDL_EVENT_PEN_BUTTON_UP,
        //! Pressure-sensitive pen is moving on the tablet.
        PEN_MOTION = SDL_EVENT_PEN_MOTION,
        //! Pressure-sensitive pen angle/pressure/etc changed.
        PEN_AXIS = SDL_EVENT_PEN_AXIS,
        //! A new camera device is available.
        CAMERA_DEVICE_ADDED = SDL_EVENT_CAMERA_DEVICE_ADDED,
        //! A camera device has been removed.
        CAMERA_DEVICE_REMOVED = SDL_EVENT_CAMERA_DEVICE_REMOVED,
        //! A camera device has been approved for use by the user.
        CAMERA_DEVICE_APPROVED = SDL_EVENT_CAMERA_DEVICE_APPROVED,
        //! A camera device has been denied for use by the user.
        CAMERA_DEVICE_DENIED = SDL_EVENT_CAMERA_DEVICE_DENIED,
        //! The render targets have been reset and their contents need to be updated.
        RENDER_TARGETS_RESET = SDL_EVENT_RENDER_TARGETS_RESET,
        //! The device has been reset and all textures need to be recreated.
        RENDER_DEVICE_RESET = SDL_EVENT_RENDER_DEVICE_RESET,
        //! The device has been lost and can't be recovered.
        RENDER_DEVICE_LOST = SDL_EVENT_RENDER_DEVICE_LOST,
        //! A private0 event. The private events are reserved for private platforms.
        PRIVATE_0 = SDL_EVENT_PRIVATE0,
        //! A private1 event.
        PRIVATE_1 = SDL_EVENT_PRIVATE1,
        //! A private2 event.
        PRIVATE_2 = SDL_EVENT_PRIVATE2,
        //! A private3 event.
        PRIVATE_3 = SDL_EVENT_PRIVATE3,
        //! Signals the end of an event poll cycle.
        POLL_SENTINEL = SDL_EVENT_POLL_SENTINEL,
        //! The first type for application events. Types from USER to LAST are for the application, which allocates them
        //! with Event::registerEvents.
        USER = SDL_EVENT_USER,
        //! This last event is only for bounding internal arrays.
        LAST = SDL_EVENT_LAST,
    };

    //! Creates an event with every field 0.
    //!
    //! Its type is Event::Type::FIRST, which is not a real event. Use it as the Event that poll, wait or waitTimeout
    //! fills.
    Event() noexcept : event_{} {}

    //! Creates an event of a type, with every other field 0.
    //!
    //! Set its fields with operator->, then send it with push.
    //!
    //! @param type The event type: a named Event::Type, or a type from registerEvents
    explicit Event(Type type) noexcept : event_{} { event_.type = static_cast<std::uint32_t>(type); }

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
    //! Which fields hold the event's data depends on its type: for example `event->key` for Event::Type::KEY_DOWN and
    //! `event->user` for a type from registerEvents. Check type first.
    //!
    //! @return The event.
    SDL_Event *operator->() noexcept { return &event_; }

    //! Gives access to the fields of the event.
    //!
    //! Which fields hold the event's data depends on its type: for example `event->key` for Event::Type::KEY_DOWN and
    //! `event->user` for a type from registerEvents. Check type first.
    //!
    //! @return The event.
    SDL_Event const *operator->() const noexcept { return &event_; }

    //! Returns the type of the event.
    //!
    //! The type tells what happened and which fields hold the event's data.
    //!
    //! @return A named Event::Type, or a type from registerEvents.
    Type type() const noexcept { return static_cast<Type>(event_.type); }

    //! Returns the time the event happened.
    //!
    //! The time is on the clock of SDL_GetTicksNS, so it can be compared with that and with other events' times.
    //!
    //! @return The time, as the time since SDL was initialized.
    std::chrono::nanoseconds timestamp() const noexcept {
        return std::chrono::nanoseconds(static_cast<std::chrono::nanoseconds::rep>(event_.common.timestamp));
    }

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
    bool waitTimeout(std::chrono::milliseconds timeout);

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
    std::string getDescription() const noexcept;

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
    //! With Event::Action::ADD_EVENT, the events are added to the back of the queue; the filter and the watches don't
    //! see them. With Event::Action::PEEK_EVENT, up to count events whose types are in the range are copied from the
    //! front of the queue and left there; with Event::Action::GET_EVENT, they are also removed. Use Event::Type::FIRST
    //! and Event::Type::LAST as the range for every type. peep may be called from any thread.
    //!
    //! @param events The events to add, or an array to receive events. It may be nullptr to count events when peeking.
    //! @param count The number of events to add, or the size of the array
    //! @param action What to do with the events
    //! @param minType The lowest type to peek at or take (ignored for Event::Action::ADD_EVENT)
    //! @param maxType The highest type to peek at or take (ignored for Event::Action::ADD_EVENT)
    //! @return The number of events added, peeked at or taken, or -1 on failure; call SDL_GetError for the reason.
    //! @note   This doesn't pump events. Call pump first to gather new events.
    //! @see SDL_PeepEvents
    static int peep(SDL_Event *events, int count, Action action, Type minType, Type maxType) {
        return SDL_PeepEvents(events, count, static_cast<SDL_EventAction>(action), static_cast<std::uint32_t>(minType),
                              static_cast<std::uint32_t>(maxType));
    }

    //! Tests whether the queue holds an event of a type.
    //!
    //! The events stay in the queue. Events that haven't been gathered yet are not seen; call pump first to see those
    //! too.
    //!
    //! @param type The event type
    //! @return true if the queue holds such an event.
    //! @see SDL_HasEvent
    static bool has(Type type) { return SDL_HasEvent(static_cast<std::uint32_t>(type)); }

    //! Tests whether the queue holds an event of a range of types.
    //!
    //! The events stay in the queue. Events that haven't been gathered yet are not seen; call pump first to see those
    //! too.
    //!
    //! @param minType,maxType The lowest and highest types
    //! @return true if the queue holds such an event.
    //! @see SDL_HasEvents
    static bool has(Type minType, Type maxType) {
        return SDL_HasEvents(static_cast<std::uint32_t>(minType), static_cast<std::uint32_t>(maxType));
    }

    //! Removes the events of a type from the queue.
    //!
    //! Use it to drop events that are no longer wanted, for example the mouse events that piled up while the
    //! application was busy. It may be called from any thread.
    //!
    //! @param type The event type
    //! @note   This doesn't pump events, so events that haven't been gathered yet stay. Call pump first to remove
    //!         those too.
    //! @see SDL_FlushEvent
    static void flush(Type type) { SDL_FlushEvent(static_cast<std::uint32_t>(type)); }

    //! Removes the events of a range of types from the queue.
    //!
    //! It may be called from any thread.
    //!
    //! @param minType,maxType The lowest and highest types
    //! @note   This doesn't pump events, so events that haven't been gathered yet stay. Call pump first to remove
    //!         those too.
    //! @see SDL_FlushEvents
    static void flush(Type minType, Type maxType) {
        SDL_FlushEvents(static_cast<std::uint32_t>(minType), static_cast<std::uint32_t>(maxType));
    }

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
    static void setEnabled(Type type, bool enabled) { SDL_SetEventEnabled(static_cast<std::uint32_t>(type), enabled); }

    //! Tests whether a type of event is enabled.
    //!
    //! See setEnabled.
    //!
    //! @param type The event type
    //! @return true if events of the type are processed.
    //! @see SDL_EventEnabled
    static bool isEnabled(Type type) { return SDL_EventEnabled(static_cast<std::uint32_t>(type)); }

    //! Allocates consecutive event types for the application's own events.
    //!
    //! The types run from the returned type to that type plus count minus 1, and differ from every other event type.
    //! Make an Event of one of them, put the data in its user fields, and push it.
    //!
    //! @param count The number of types
    //! @return The first type, or Event::Type::FIRST (0) if there aren't enough types left.
    //!
    //! @par Example
    //! @code{.cpp}
    //! Event::Type const myEventType = Event::registerEvents(1);
    //! if (myEventType != Event::Type::FIRST)
    //! {
    //!     Event event(myEventType);
    //!     event->user.code = myEventCode;
    //!     event->user.data1 = significantData;
    //!     event->user.data2 = someOtherData;
    //!     event.push();
    //! }
    //! @endcode
    //! @see SDL_RegisterEvents
    static Type registerEvents(int count) { return static_cast<Type>(SDL_RegisterEvents(count)); }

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
