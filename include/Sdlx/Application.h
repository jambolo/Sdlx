// An application driven by SDL's main callbacks: init, iterate, event and quit.

#pragma once

#include <SDL3/SDL.h>

#include "Event.h"

#include <memory>
#include <new>
#include <string>
#include <type_traits>
#include <vector>

namespace Sdlx
{

//! An application run through SDL's main callbacks.
//
//! Derive from it, override iterate (and init, event and quit if needed), and start it with run, or with
//! SDLX_APPLICATION_MAIN from <Sdlx/ApplicationMain.h>. SDL constructs the object in its init callback, calls init,
//! then iterate and event until one returns something other than CONTINUE, then quit, then destroys the object.
//!
//! @warning An Application replaces Session: SDL calls SDL_Quit after quit returns and the app object is destroyed. A
//! Session held by the app ends inside the quit callback, so its SDL_Quit runs first: members destroyed after it read
//! as empty and skip their destroy calls (some leak), and SDL then calls SDL_Quit a second time, a no-op on a quit
//! SDL. A Session in main around run quits nothing.
//!
//! @warning Queued events reach event on the main thread, between iterations (an event pushed during iterate arrives
//! before the next iterate). SDL_EVENT_TERMINATING, SDL_EVENT_LOW_MEMORY and the four
//! WILL/DID_ENTER_BACKGROUND/FOREGROUND events are dispatched at once from inside SDL's event watch, on the thread
//! that sends them (on Android, not the main thread), possibly while iterate runs. After any of init, iterate or event
//! returns something other than CONTINUE, no more events arrive and iterate is not called again; TERMINATING ends the
//! app with SUCCESS.
//!
//! @warning SDL initializes the events subsystem itself after init returns CONTINUE (outside Sdlx's SubsystemHold;
//! SDL_Quit clears it), so events are not available during init unless the app initialized them (for example a Window
//! or Subsystem). Do not call eventLoop, Event::wait or Event::poll from the app.
//!
//! @warning Shutdown order: quit(result), then the app object is destroyed (its wrappers free their SDL objects in the
//! current session), then Sdlx runs pending pre-destroy steps, then SDL calls SDL_Quit. With run, Sdlx releases
//! deferred references after SDL_EnterAppMainCallbacks returns; with SDLX_APPLICATION_MAIN Sdlx gets no control after
//! SDL_Quit, so they are released by the next session's first currentSession() call (any Sdlx wrapper creation) or
//! never, at process exit (the OS reclaims the memory).
//!
//! @warning If init fails, iterate and event are never called; quit(FAILURE) and the destruction still happen exactly
//! once. T must be default-constructible; it is constructed inside SDL's init callback, before init.
//!
//! @warning Every override or callable that throws terminates the program (all entry points are noexcept).
class Application
{
  public:
    //! The outcome of a callback, matching SDL_AppResult.
    enum class Result
    {
        CONTINUE, //!< Keep running (SDL_APP_CONTINUE).
        SUCCESS,  //!< End the app with exit code 0 (SDL_APP_SUCCESS).
        FAILURE   //!< End the app with exit code 1 (SDL_APP_FAILURE).
    };

    //! A function that makes the application, or returns nullptr on failure.
    using Factory = std::unique_ptr<Application> (*)();

    //! Destroys the application.
    virtual ~Application();

    //! An Application cannot be copied.
    Application(Application const &) = delete;

    //! An Application cannot be copy-assigned.
    //!
    //! @return *this.
    Application &operator=(Application const &) = delete;

    //! An Application cannot be moved.
    Application(Application &&) = delete;

    //! An Application cannot be move-assigned.
    //!
    //! @return *this.
    Application &operator=(Application &&) = delete;

    //! Called once, first, after the object is constructed. The default does nothing.
    //!
    //! @param	args	The command-line arguments, including the program name.
    //! @return CONTINUE to run, or SUCCESS or FAILURE to end at once (quit is still called).
    virtual Result init(std::vector<std::string> const &args);

    //! Called repeatedly, on the main thread, to run one iteration of the app. At the rate set by setIterationRate, or
    //! after each event with setIterateOnEvent.
    //!
    //! @return CONTINUE to keep running, or SUCCESS or FAILURE to end.
    virtual Result iterate() = 0;

    //! Called for each event. The default returns SUCCESS for SDL_EVENT_QUIT and CONTINUE for anything else.
    //!
    //! @param	event	The event.
    //! @return CONTINUE to keep running, or SUCCESS or FAILURE to end.
    virtual Result event(Event const &event);

    //! Called once at the end, before the object is destroyed. The default does nothing.
    //!
    //! @param	result	SUCCESS or FAILURE: how the app ended.
    virtual void quit(Result result);

    //! Runs an application of type T until it ends.
    //!
    //! @param	argc	The argument count from main.
    //! @param	argv	The arguments from main.
    //! @return 0 if the app ended with SUCCESS, 1 on FAILURE or if it could not start (see SDL_GetError).
    template <typename T> static int run(int argc, char *argv[]) noexcept
    {
        static_assert(std::is_base_of_v<Application, T>, "T must derive from Sdlx::Application");
        return run(argc, argv, &create<T>);
    }

    //! Runs an application made by a factory until it ends. Meant for platforms where the program's own main is the
    //! entry point (Windows, Linux, macOS); on iOS and other SDL_MAIN_NEEDED platforms use SDLX_APPLICATION_MAIN from
    //! <Sdlx/ApplicationMain.h>. Call it once at a time, on the main thread (a nested call returns 1).
    //!
    //! @warning On Emscripten and iOS SDL_EnterAppMainCallbacks returns 0 at once while the app keeps running and SDL
    //! calls exit() when it ends, so run returns before the app ends. On Windows SDL may call iterate from inside event
    //! pumping during a live window resize.
    //!
    //! @param	argc	The argument count from main.
    //! @param	argv	The arguments from main.
    //! @param	factory	Makes the application; nullptr gives an invalid-parameter error.
    //! @return 0 if the app ended with SUCCESS, 1 on FAILURE or if it could not start (see SDL_GetError).
    static int run(int argc, char *argv[], Factory factory) noexcept;

    //! Makes an application of type T with its default constructor.
    //!
    //! @return The application, or nullptr if memory ran out.
    template <typename T> static std::unique_ptr<Application> create() noexcept
    {
        static_assert(std::is_base_of_v<Application, T>, "T must derive from Sdlx::Application");
        return std::unique_ptr<Application>(new (std::nothrow) T());
    }

    //! Sets how often SDL calls iterate, with SDL_HINT_MAIN_CALLBACK_RATE at normal priority (false without an error
    //! if an environment variable holds it). SDL_Quit erases hints, so set it before run or in init, every session. 0
    //! means as fast as possible.
    //!
    //! @param	hertz	The calls per second; negative or not finite gives an invalid-parameter error.
    //! @return true on success, false on failure (see SDL_GetError).
    static bool setIterationRate(double hertz) noexcept;

    //! Makes SDL call iterate only after an event, with SDL_HINT_MAIN_CALLBACK_RATE at normal priority (false without
    //! an error if an environment variable holds it). SDL_Quit erases hints, so set it before run or in init, every
    //! session.
    //!
    //! @return true on success, false on failure (see SDL_GetError).
    static bool setIterateOnEvent() noexcept;

    //! The init entry point for SDLX_APPLICATION_MAIN, not for direct calls. Makes the app, stores it in appstate and
    //! calls init.
    //!
    //! @param	appstate	Receives the application.
    //! @param	argc		The argument count.
    //! @param	argv		The arguments.
    //! @param	factory		Makes the application; nullptr gives an invalid-parameter error.
    //! @return The result of init, or SDL_APP_FAILURE if the app could not be made.
    static SDL_AppResult appInit(void **appstate, int argc, char *argv[], Factory factory) noexcept;

    //! The iterate entry point for SDLX_APPLICATION_MAIN, not for direct calls.
    //!
    //! @param	appstate	The application from appInit.
    //! @return The result of iterate, or SDL_APP_FAILURE if appstate is null.
    static SDL_AppResult appIterate(void *appstate) noexcept;

    //! The event entry point for SDLX_APPLICATION_MAIN, not for direct calls.
    //!
    //! @param	appstate	The application from appInit.
    //! @param	event		The event.
    //! @return The result of event, or SDL_APP_FAILURE if appstate or event is null.
    static SDL_AppResult appEvent(void *appstate, SDL_Event *event) noexcept;

    //! The quit entry point for SDLX_APPLICATION_MAIN, not for direct calls. Calls quit, destroys the application and
    //! runs the pending pre-destroy steps.
    //!
    //! @param	appstate	The application from appInit, or nullptr.
    //! @param	result		How the app ended.
    static void appQuit(void *appstate, SDL_AppResult result) noexcept;

  protected:
    //! Creates the application. Only a derived class can.
    Application() noexcept;
};

} // namespace Sdlx
