// An application whose main loop is run for it: init, iterate, event and quit.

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

//! An application whose main loop is run for it: init, iterate, event and quit are called at the right times.
//!
//! It is the non-blocking alternative to eventLoop, which Emscripten, iOS and Android need. Derive from it, override
//! iterate (and init, event and quit if needed), and start it with run from the program's own main, or with
//! SDLX_APPLICATION_MAIN from <Sdlx/ApplicationMain.h> where SDL provides main. The object is constructed, init is
//! called, then iterate is called repeatedly and event for each event until one of the three returns something other
//! than CONTINUE, then quit is called and the object is destroyed, then SDL_Quit is called. Because the object is
//! destroyed before SDL_Quit, the objects it owns free their resources in time. If init returns something other than
//! CONTINUE, iterate and event are never called, and quit and the destruction still happen once.
//!
//! Queued events reach event on the main thread, between calls to iterate. The events subsystem is initialized after
//! init returns CONTINUE, so events are not available during init unless the app initialized them itself (with a Window
//! or a Subsystem, for example). SDL_EVENT_TERMINATING ends the app with SUCCESS.
//!
//! @code{.cpp}
//! class HelloApp : public Application
//! {
//!   public:
//!     Result init(std::vector<std::string> const &) override
//!     {
//!         if (!Renderer::createWithWindow("Hello", 640, 480, SDL_WINDOW_RESIZABLE, window_, renderer_))
//!         {
//!             SDL_Log("Couldn't create the window and renderer: %s", SDL_GetError());
//!             return Result::FAILURE;
//!         }
//!         return Result::CONTINUE;
//!     }
//!
//!     Result iterate() override
//!     {
//!         renderer_.setDrawColor(0x20, 0x40, 0x80, 0xFF);
//!         renderer_.clear();
//!         renderer_.present();
//!         return Result::CONTINUE;
//!     }
//!
//!     // The default event ends the app with SUCCESS when the window is closed (SDL_EVENT_QUIT).
//!
//!   private:
//!     Window window_; // Destroyed after renderer_, because members are destroyed in reverse order.
//!     Renderer renderer_;
//! };
//!
//! int main(int argc, char *argv[])
//! {
//!     return Application::run<HelloApp>(argc, argv);
//! }
//! @endcode
//!
//! @warning An Application takes the place of a Session: do not hold a Session in one. The Session's SDL_Quit would
//! run when the Session is destroyed, and the members destroyed after it would skip their destroy calls (some leak).
//!
//! @warning SDL_EVENT_TERMINATING, SDL_EVENT_LOW_MEMORY and the four background and foreground events are dispatched as
//! soon as they are sent, on the thread that sends them (on Android, not the main thread), possibly while iterate runs.
//!
//! @warning Do not call eventLoop, Event::wait or Event::poll from the app: the events are taken from the queue for it.
//!
//! @warning An override that throws terminates the program.
//! @see SDL_AppInit, SDL_AppIterate, SDL_AppEvent, SDL_AppQuit
class Application
{
  public:
    //! The outcome of init, iterate or event.
    //!
    //! @see SDL_AppResult, SDL_APP_CONTINUE, SDL_APP_SUCCESS, SDL_APP_FAILURE
    enum class Result
    {
        CONTINUE, //!< Keep running.
        SUCCESS,  //!< End the app with exit code 0.
        FAILURE   //!< End the app with exit code 1.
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

    //! Sets the application up, once, before the first iteration.
    //!
    //! @see SDL_AppInit
    virtual Result init(std::vector<std::string> const &args);

    //! Runs one iteration of the application.
    //!
    //! It is called repeatedly on the main thread, at the rate set by setIterationRate, or after each event with
    //! setIterateOnEvent.
    //!
    //! @return CONTINUE to keep running, or SUCCESS or FAILURE to end.
    //! @see SDL_AppIterate
    virtual Result iterate() = 0;

    //! Handles an event.
    //!
    //! @see SDL_AppEvent
    virtual Result event(Event const &event);

    //! Cleans the application up, once, at the end, before it is destroyed.
    //!
    //! @see SDL_AppQuit
    virtual void quit(Result result);

    //! Runs an application of type T from the program's own main until it ends.
    //!
    //! T must derive from Application and be default-constructible; it is constructed immediately before init. See
    //! run(int, char *[], Factory) for the rules.
    //!
    //! @param	argc	The argument count from main.
    //! @param	argv	The arguments from main.
    //! @return 0 if the app ended with SUCCESS, 1 if it ended with FAILURE or could not start (see SDL_GetError).
    //! @see SDL_EnterAppMainCallbacks
    template <typename T> static int run(int argc, char *argv[]) noexcept
    {
        static_assert(std::is_base_of_v<Application, T>, "T must derive from Sdlx::Application");
        return run(argc, argv, &create<T>);
    }

    //! Runs an application made by a factory from the program's own main until it ends.
    //!
    //! @see SDL_EnterAppMainCallbacks
    static int run(int argc, char *argv[], Factory factory) noexcept;

    //! Makes an application of type T with its default constructor.
    //!
    //! @return The application, or nullptr if memory ran out.
    template <typename T> static std::unique_ptr<Application> create() noexcept
    {
        static_assert(std::is_base_of_v<Application, T>, "T must derive from Sdlx::Application");
        return std::unique_ptr<Application>(new (std::nothrow) T());
    }

    //! Sets how often iterate is called (sets SDL_HINT_MAIN_CALLBACK_RATE).
    static bool setIterationRate(double hertz) noexcept;

    //! Makes iterate run only after an event (sets SDL_HINT_MAIN_CALLBACK_RATE).
    static bool setIterateOnEvent() noexcept;

    //! The init entry point for SDLX_APPLICATION_MAIN, not for direct calls.
    //!
    //! @see SDL_AppInit_func
    static SDL_AppResult appInit(void **appstate, int argc, char *argv[], Factory factory) noexcept;

    //! The iterate entry point for SDLX_APPLICATION_MAIN, not for direct calls.
    //!
    //! @see SDL_AppIterate_func
    static SDL_AppResult appIterate(void *appstate) noexcept;

    //! The event entry point for SDLX_APPLICATION_MAIN, not for direct calls.
    //!
    //! @see SDL_AppEvent_func
    static SDL_AppResult appEvent(void *appstate, SDL_Event *event) noexcept;

    //! The quit entry point for SDLX_APPLICATION_MAIN, not for direct calls.
    //!
    //! @see SDL_AppQuit_func
    static void appQuit(void *appstate, SDL_AppResult result) noexcept;

  protected:
    //! Creates the application, for a derived class.
    Application() noexcept;
};

} // namespace Sdlx
