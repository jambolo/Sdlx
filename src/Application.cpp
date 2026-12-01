#include "Application.h"

#include "Hints.h"
#include "Lifetime.h"

#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>

#include <cmath>
#include <locale>
#include <sstream>

namespace Sdlx
{

namespace
{

SDL_AppResult toSdl(Application::Result result) noexcept
{
    switch (result)
    {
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

SDL_AppResult SDLCALL initCallback(void **appstate, int argc, char *argv[]) noexcept
{
    return Application::appInit(appstate, argc, argv, g_factory);
}

SDL_AppResult SDLCALL iterateCallback(void *appstate) noexcept
{
    return Application::appIterate(appstate);
}

SDL_AppResult SDLCALL eventCallback(void *appstate, SDL_Event *event) noexcept
{
    return Application::appEvent(appstate, event);
}

void SDLCALL quitCallback(void *appstate, SDL_AppResult result) noexcept
{
    Application::appQuit(appstate, result);
    g_running = false;
    g_factory = nullptr;
}

} // namespace

Application::Application() noexcept = default;

Application::~Application() = default;

Application::Result Application::init(std::vector<std::string> const &)
{
    return Result::CONTINUE;
}

Application::Result Application::event(Event const &event)
{
    return event.type() == SDL_EVENT_QUIT ? Result::SUCCESS : Result::CONTINUE;
}

void Application::quit(Result)
{
}

int Application::run(int argc, char *argv[], Factory factory) noexcept
{
    if (factory == nullptr)
    {
        SDL_InvalidParamError("factory");
        return 1;
    }
    if (g_running)
    {
        SDL_SetError("An Application is already running");
        return 1;
    }
    g_factory = factory;
    g_running = true;
    int const rc = SDL_EnterAppMainCallbacks(argc, argv, initCallback, iterateCallback, eventCallback, quitCallback);
    detail::runDeferredReleases();
    return rc;
}

bool Application::setIterationRate(double hertz) noexcept
{
    if (!std::isfinite(hertz) || hertz < 0)
    {
        SDL_InvalidParamError("hertz");
        return false;
    }
    try
    {
        std::ostringstream text;
        text.imbue(std::locale::classic());
        text << hertz;
        return Hints::set(SDL_HINT_MAIN_CALLBACK_RATE, text.str());
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return false;
    }
}

bool Application::setIterateOnEvent() noexcept
{
    return Hints::set(SDL_HINT_MAIN_CALLBACK_RATE, "waitevent");
}

SDL_AppResult Application::appInit(void **appstate, int argc, char *argv[], Factory factory) noexcept
{
    if (factory == nullptr)
    {
        SDL_InvalidParamError("factory");
        return SDL_APP_FAILURE;
    }
    std::unique_ptr<Application> made = factory();
    if (made == nullptr)
    {
        SDL_OutOfMemory();
        return SDL_APP_FAILURE;
    }
    Application *app = made.release();
    *appstate = app;
    std::vector<std::string> args;
    try
    {
        if (argv != nullptr)
        {
            for (int i = 0; i < argc && argv[i] != nullptr; ++i)
            {
                args.emplace_back(argv[i]);
            }
        }
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return SDL_APP_FAILURE;
    }
    return toSdl(app->init(args));
}

SDL_AppResult Application::appIterate(void *appstate) noexcept
{
    if (appstate == nullptr)
    {
        return SDL_APP_FAILURE;
    }
    return toSdl(static_cast<Application *>(appstate)->iterate());
}

SDL_AppResult Application::appEvent(void *appstate, SDL_Event *event) noexcept
{
    if (appstate == nullptr || event == nullptr)
    {
        return SDL_APP_FAILURE;
    }
    return toSdl(static_cast<Application *>(appstate)->event(Event(*event)));
}

void Application::appQuit(void *appstate, SDL_AppResult result) noexcept
{
    if (appstate != nullptr)
    {
        Application *app = static_cast<Application *>(appstate);
        app->quit(result == SDL_APP_FAILURE ? Result::FAILURE : Result::SUCCESS);
        delete app;
    }
    detail::runPendingPreDestroySteps();
}

} // namespace Sdlx
