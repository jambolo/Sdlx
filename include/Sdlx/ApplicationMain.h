// The SDL_MAIN_USE_CALLBACKS entry point for an Application: SDL provides main and calls the app through its callbacks.

#pragma once

//! Defined so that SDL_main.h provides SDL's main and expects the four SDL_App* callbacks, which
//! SDLX_APPLICATION_MAIN defines.
#ifndef SDL_MAIN_USE_CALLBACKS
#define SDL_MAIN_USE_CALLBACKS 1
#endif

#include <SDL3/SDL_main.h>

#include "Application.h"

//! Defines SDL's four main callbacks (SDL_AppInit, SDL_AppIterate, SDL_AppEvent, SDL_AppQuit) for an Application.
//
//! Use it once, at global scope, in the one translation unit of the program that includes this header. That unit
//! must not define main (SDL_main.h defines it, and WinMain on Windows) and must not include <SDL3/SDL_main.h>
//! itself. SDL constructs T inside its init callback, before Application::init, and destroys it after
//! Application::quit, before SDL_Quit.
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
