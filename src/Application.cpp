#include "Application.h"

#include "Hints.h"
#include "Lifetime.h"

#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>

#include <cmath>
#include <locale>
#include <sstream>

namespace Sdlx {

namespace {

SDL_AppResult toSdl(Application::Result result) noexcept {
    switch (result) {
    case Application::Result::CONTINUE:
        return SDL_APP_CONTINUE;
    case Application::Result::SUCCESS:
        return SDL_APP_SUCCESS;
    case Application::Result::FAILURE:
        return SDL_APP_FAILURE;
    }
    return SDL_APP_FAILURE;
}

bool g_running = false;
Application::Factory g_factory = nullptr;

SDL_AppResult SDLCALL initCallback(void **appstate, int argc, char *argv[]) noexcept {
    return Application::appInit(appstate, argc, argv, g_factory);
}

SDL_AppResult SDLCALL iterateCallback(void *appstate) noexcept { return Application::appIterate(appstate); }

SDL_AppResult SDLCALL eventCallback(void *appstate, SDL_Event *event) noexcept {
    return Application::appEvent(appstate, event);
}

void SDLCALL quitCallback(void *appstate, SDL_AppResult result) noexcept {
    Application::appQuit(appstate, result);
    g_running = false;
    g_factory = nullptr;
}

} // namespace

Application::Application() noexcept = default;

//! @details It runs after quit and before SDL_Quit, so the objects the application owns free their resources in time.
Application::~Application() = default;

//! @details It is called once, on the main thread, after the application is constructed and before the first call to
//! iterate. The events subsystem is not initialized yet, unless the app initialized it itself. The default does
//! nothing.
//! @param args The command-line arguments, including the program name
//! @return CONTINUE to run, or SUCCESS or FAILURE to end at once (quit is still called).
Application::Result Application::init(std::vector<std::string> const &) { return Result::CONTINUE; }

//! @details Most events arrive on the main thread, between calls to iterate. A few, such as SDL_EVENT_TERMINATING,
//! arrive as soon as they are sent, on the thread that sends them (see Application). No more events arrive after init,
//! iterate or event returns something other than CONTINUE. The default ends the app with SUCCESS on SDL_EVENT_QUIT and
//! continues on anything else.
//! @param event The event
//! @return CONTINUE to keep running, or SUCCESS or FAILURE to end.
Application::Result Application::event(Event const &event) {
    return event.type() == SDL_EVENT_QUIT ? Result::SUCCESS : Result::CONTINUE;
}

//! @details It is called once, on the main thread, when the app ends, also when init ended it. No call to iterate or
//! event follows. The application is destroyed right after it returns, and then SDL quits. The default does nothing.
//! @param result How the app ended: SUCCESS or FAILURE
void Application::quit(Result) {}

//! @details Use it where the program's own main is the entry point (Windows, Linux, macOS). Where SDL must provide main
//! (iOS and the other SDL_MAIN_NEEDED platforms), use SDLX_APPLICATION_MAIN from `<Sdlx/ApplicationMain.h>` instead.
//!
//! Call it on the main thread, one application at a time: a call while an application is running fails. It returns
//! after the application has been destroyed and SDL has quit.
//! @param argc The argument count from main
//! @param argv The arguments from main
//! @param factory Makes the application
//! @return 0 if the app ended with SUCCESS, 1 if it ended with FAILURE or could not start; call SDL_GetError for the
//!         reason it could not start.
//! @warning On Emscripten and iOS run returns 0 at once while the app keeps running, and exit() is called when the app
//! ends. On Windows iterate may be called from inside event handling while a window is being resized.
int Application::run(int argc, char *argv[], Factory factory) noexcept {
    if (factory == nullptr) {
        SDL_InvalidParamError("factory");
        return 1;
    }
    if (g_running) {
        SDL_SetError("An Application is already running");
        return 1;
    }
    g_factory = factory;
    g_running = true;
    int const rc = SDL_EnterAppMainCallbacks(argc, argv, initCallback, iterateCallback, eventCallback, quitCallback);
    detail::runDeferredReleases();
    return rc;
}

//! @details It fails, without setting an error, when the SDL_MAIN_CALLBACK_RATE environment variable is set. The
//! setting is erased when SDL quits, so set it before run or in init, every time an application runs. The rate can be
//! changed while the application runs. On some platforms it is ignored.
//! @param hertz The calls per second, finite and not negative; 0 is as fast as possible, the default
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Application::setIterationRate(double hertz) noexcept {
    if (!std::isfinite(hertz) || hertz < 0) {
        SDL_InvalidParamError("hertz");
        return false;
    }
    try {
        std::ostringstream text;
        text.imbue(std::locale::classic());
        text << hertz;
        return Hints::set(SDL_HINT_MAIN_CALLBACK_RATE, text.str());
    } catch (std::bad_alloc const &) {
        SDL_OutOfMemory();
        return false;
    }
}

//! @details iterate is then not called until new events have arrived and been passed to event. It fails, without
//! setting an error, when the SDL_MAIN_CALLBACK_RATE environment variable is set. The setting is erased when SDL quits,
//! so set it before run or in init, every time an application runs. setIterationRate undoes it.
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Application::setIterateOnEvent() noexcept { return Hints::set(SDL_HINT_MAIN_CALLBACK_RATE, "waitevent"); }

//! @details It makes the application with the factory, stores it in appstate and calls init. It is meant for
//! SDLX_APPLICATION_MAIN; a program does not call it directly.
//! @param appstate Receives the application
//! @param argc The argument count
//! @param argv The arguments
//! @param factory Makes the application
//! @return The result of init, or SDL_APP_FAILURE if the application could not be made; call SDL_GetError for the
//!         reason.
SDL_AppResult Application::appInit(void **appstate, int argc, char *argv[], Factory factory) noexcept {
    if (factory == nullptr) {
        SDL_InvalidParamError("factory");
        return SDL_APP_FAILURE;
    }
    std::unique_ptr<Application> made = factory();
    if (made == nullptr) {
        SDL_OutOfMemory();
        return SDL_APP_FAILURE;
    }
    Application *app = made.release();
    *appstate = app;
    std::vector<std::string> args;
    try {
        if (argv != nullptr) {
            for (int i = 0; i < argc && argv[i] != nullptr; ++i) {
                args.emplace_back(argv[i]);
            }
        }
    } catch (std::bad_alloc const &) {
        SDL_OutOfMemory();
        return SDL_APP_FAILURE;
    }
    return toSdl(app->init(args));
}

//! @details It calls iterate. It is meant for SDLX_APPLICATION_MAIN; a program does not call it directly.
//! @param appstate The application from appInit
//! @return The result of iterate, or SDL_APP_FAILURE if appstate is nullptr.
SDL_AppResult Application::appIterate(void *appstate) noexcept {
    if (appstate == nullptr) {
        return SDL_APP_FAILURE;
    }
    return toSdl(static_cast<Application *>(appstate)->iterate());
}

//! @details It calls event. It is meant for SDLX_APPLICATION_MAIN; a program does not call it directly.
//! @param appstate The application from appInit
//! @param event The event
//! @return The result of event, or SDL_APP_FAILURE if appstate or event is nullptr.
SDL_AppResult Application::appEvent(void *appstate, SDL_Event *event) noexcept {
    if (appstate == nullptr || event == nullptr) {
        return SDL_APP_FAILURE;
    }
    return toSdl(static_cast<Application *>(appstate)->event(Event(*event)));
}

//! @details It calls quit, with FAILURE if result is SDL_APP_FAILURE and SUCCESS otherwise, and destroys the
//! application, so that the objects it owns free their resources before SDL_Quit is called. It is meant for
//! SDLX_APPLICATION_MAIN; a program does not call it directly.
//! @param appstate The application from appInit, or nullptr
//! @param result How the app ended
void Application::appQuit(void *appstate, SDL_AppResult result) noexcept {
    if (appstate != nullptr) {
        Application *app = static_cast<Application *>(appstate);
        app->quit(result == SDL_APP_FAILURE ? Result::FAILURE : Result::SUCCESS);
        delete app;
    }
    detail::runPendingPreDestroySteps();
}

} // namespace Sdlx
