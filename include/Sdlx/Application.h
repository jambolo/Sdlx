// An application whose main loop is run for it: init, iterate, event and quit.

#pragma once

#include <SDL3/SDL.h>

#include "Event.h"

#include <memory>
#include <new>
#include <string>
#include <type_traits>
#include <vector>

namespace Sdlx {

//! The base class of a program whose main loop is run for it.
//!
//! An Application is the non-blocking alternative to eventLoop, which Emscripten, iOS and Android need. Derive from it,
//! override iterate (and init, event and quit if needed), and start it with run from the program's own main, or with
//! SDLX_APPLICATION_MAIN from `<Sdlx/ApplicationMain.h>` where SDL provides main. The object is constructed, init is
//! called, then iterate is called repeatedly and event for each event until one of the three returns something other
//! than CONTINUE, then quit is called and the object is destroyed, and then SDL_Quit is called. If init returns
//! something other than CONTINUE, iterate and event are never called, and quit and the destruction still happen once.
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
//! Keep the objects the app uses in its members: the app is destroyed before SDL quits, so they free their resources in
//! time. A subsystem quits when the last object that needs it is destroyed (video with the last window), so keep the
//! subsystems the app uses initialized with a Subsystem member. Do not keep a Session:
//!
//! @code{.cpp}
//! class Game : public Application
//! {
//!   public:
//!     Result init(std::vector<std::string> const &) override
//!     {
//!         video_ = Subsystem(SDL_INIT_VIDEO); // Video stays initialized until the app is destroyed.
//!         return video_ ? Result::CONTINUE : Result::FAILURE;
//!     }
//!     // ...
//!
//!   private:
//!     Subsystem video_;
//!     // Session session_; // Wrong: SDL would quit when session_ is destroyed, before video_ is destroyed.
//! };
//! @endcode
//!
//! An Application can be neither copied nor moved.
//!
//! @warning An Application takes the place of a Session: do not keep a Session in one. SDL would quit when the Session
//! is destroyed, and some resources of the members destroyed after it would leak.
//!
//! @warning SDL_EVENT_TERMINATING, SDL_EVENT_LOW_MEMORY and the four background and foreground events are passed to
//! event as soon as they are sent, on the thread that sends them (on Android, not the main thread), possibly while
//! iterate runs.
//!
//! @warning Do not call eventLoop, Event::wait or Event::poll from the app: the application takes the events from the
//! queue itself.
//!
//! @warning An override that throws terminates the program.
//! @see SDL_AppInit, SDL_AppIterate, SDL_AppEvent, SDL_AppQuit
class Application {
  public:
    //! The outcome of init, iterate or event.
    //!
    //! @see SDL_AppResult, SDL_APP_CONTINUE, SDL_APP_SUCCESS, SDL_APP_FAILURE
    enum class Result {
        CONTINUE, //!< Keep running.
        SUCCESS,  //!< End the app with exit code 0.
        FAILURE   //!< End the app with exit code 1.
    };

    //! A function that makes an application.
    //!
    //! It returns the new application, or nullptr on failure.
    using Factory = std::unique_ptr<Application> (*)();

    //! Destroys the application.
    virtual ~Application();

    Application(Application const &) = delete;

    //! Not allowed: an Application cannot be copied.
    //!
    //! @return *this.
    Application &operator=(Application const &) = delete;

    Application(Application &&) = delete;

    //! Not allowed: an Application cannot be moved.
    //!
    //! @return *this.
    Application &operator=(Application &&) = delete;

    //! Sets the application up.
    //!
    //! @see SDL_AppInit
    virtual Result init(std::vector<std::string> const &args);

    //! Runs one iteration of the application.
    //!
    //! It is called repeatedly on the main thread: as fast as possible by default, at the rate set by setIterationRate,
    //! or after each event with setIterateOnEvent. It is not called if init ends the app.
    //!
    //! @return CONTINUE to keep running, or SUCCESS or FAILURE to end.
    //! @see SDL_AppIterate
    virtual Result iterate() = 0;

    //! Handles an event.
    //!
    //! @see SDL_AppEvent
    virtual Result event(Event const &event);

    //! Cleans the application up.
    //!
    //! @see SDL_AppQuit
    virtual void quit(Result result);

    //! Runs an application of a given type until it ends.
    //!
    //! T must derive from Application and be default-constructible; it is constructed immediately before init. The
    //! rules of run(int, char *[], Factory) apply.
    //!
    //! @param argc The argument count from main
    //! @param argv The arguments from main
    //! @return 0 if the app ended with SUCCESS, 1 if it ended with FAILURE or could not start; call SDL_GetError for
    //!         the reason it could not start.
    //! @see SDL_EnterAppMainCallbacks
    template <typename T> static int run(int argc, char *argv[]) noexcept {
        static_assert(std::is_base_of_v<Application, T>, "T must derive from Sdlx::Application");
        return run(argc, argv, &create<T>);
    }

    //! Runs an application made by a factory until it ends.
    //!
    //! @see SDL_EnterAppMainCallbacks
    static int run(int argc, char *argv[], Factory factory) noexcept;

    //! Makes an application of a given type.
    //!
    //! It uses the default constructor of T. It is the Factory that run and SDLX_APPLICATION_MAIN use for a type.
    //!
    //! @return The application, or nullptr if memory ran out.
    template <typename T> static std::unique_ptr<Application> create() noexcept {
        static_assert(std::is_base_of_v<Application, T>, "T must derive from Sdlx::Application");
        return std::unique_ptr<Application>(new (std::nothrow) T());
    }

    //! Sets how often iterate is called.
    //!
    //! @see SDL_HINT_MAIN_CALLBACK_RATE
    static bool setIterationRate(double hertz) noexcept;

    //! Makes iterate run only after events arrive.
    //!
    //! @see SDL_HINT_MAIN_CALLBACK_RATE
    static bool setIterateOnEvent() noexcept;

    //! Starts the application, for SDLX_APPLICATION_MAIN.
    //!
    //! @see SDL_AppInit_func
    static SDL_AppResult appInit(void **appstate, int argc, char *argv[], Factory factory) noexcept;

    //! Runs one iteration of the application, for SDLX_APPLICATION_MAIN.
    //!
    //! @see SDL_AppIterate_func
    static SDL_AppResult appIterate(void *appstate) noexcept;

    //! Passes an event to the application, for SDLX_APPLICATION_MAIN.
    //!
    //! @see SDL_AppEvent_func
    static SDL_AppResult appEvent(void *appstate, SDL_Event *event) noexcept;

    //! Ends the application, for SDLX_APPLICATION_MAIN.
    //!
    //! @see SDL_AppQuit_func
    static void appQuit(void *appstate, SDL_AppResult result) noexcept;

  protected:
    //! Creates the application.
    Application() noexcept;
};

} // namespace Sdlx
