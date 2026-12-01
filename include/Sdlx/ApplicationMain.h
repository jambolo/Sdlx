// The entry point for an Application where SDL provides main (SDL_MAIN_USE_CALLBACKS).

#pragma once

//! Defined so that SDL_main.h provides SDL's main and expects the four SDL_App* callbacks, which
//! SDLX_APPLICATION_MAIN defines.
#ifndef SDL_MAIN_USE_CALLBACKS
#define SDL_MAIN_USE_CALLBACKS 1
#endif

#include <SDL3/SDL_main.h>

#include "Application.h"

//! Defines the program's entry points (SDL_AppInit, SDL_AppIterate, SDL_AppEvent and SDL_AppQuit) for an Application.
//!
//! Use it where SDL must provide main (iOS, Emscripten and the other SDL_MAIN_NEEDED platforms), or anywhere a program
//! leaves main to SDL. Use it once, at global scope, in the one translation unit of the program that includes this
//! header. That unit must not define main (SDL_main.h defines it, and WinMain on Windows) and must not include
//! <SDL3/SDL_main.h> itself. T is constructed immediately before Application::init, and destroyed after
//! Application::quit, before SDL_Quit.
//!
//! @code{.cpp}
//! #include <Sdlx/ApplicationMain.h>
//!
//! class MyApp : public Sdlx::Application
//! {
//!   public:
//!     Result iterate() override
//!     {
//!         // ... one frame ...
//!         return Result::CONTINUE;
//!     }
//! };
//!
//! SDLX_APPLICATION_MAIN(MyApp)
//! @endcode
//!
//! @param	T	The application class: derived from Sdlx::Application and default-constructible.
#define SDLX_APPLICATION_MAIN(T)                                                                                    \
    SDL_AppResult SDLCALL SDL_AppInit(void **appstate, int argc, char *argv[])                                       \
    {                                                                                                                \
        return ::Sdlx::Application::appInit(appstate, argc, argv, &::Sdlx::Application::create<T>);                  \
    }                                                                                                                \
    SDL_AppResult SDLCALL SDL_AppIterate(void *appstate)                                                             \
    {                                                                                                                \
        return ::Sdlx::Application::appIterate(appstate);                                                            \
    }                                                                                                                \
    SDL_AppResult SDLCALL SDL_AppEvent(void *appstate, SDL_Event *event)                                             \
    {                                                                                                                \
        return ::Sdlx::Application::appEvent(appstate, event);                                                       \
    }                                                                                                                \
    void SDLCALL SDL_AppQuit(void *appstate, SDL_AppResult result)                                                   \
    {                                                                                                                \
        ::Sdlx::Application::appQuit(appstate, result);                                                              \
    }
