/*
 * This example code reports the currently selected locales.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/Memory.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Window.h>

#include <cstdio>
#include <cstring>
#include <memory>

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
};

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    Sdlx::Session::setAppMetadata("Example Misc Locale", "1.0", "com.example.misc-locale");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/misc/locale", 640, 480, SDL_WINDOW_RESIZABLE, state->window,
                                          state->renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    state->renderer.setLogicalPresentation(640, 480, SDL_LOGICAL_PRESENTATION_LETTERBOX);

    *appstate = state.release();
    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs when a new event (mouse input, keypresses, etc) occurs. */
SDL_AppResult SDL_AppEvent(void *, SDL_Event *event)
{
    if (event->type == SDL_EVENT_QUIT) {
        return SDL_APP_SUCCESS; /* end the program, reporting success to the OS. */
    }
    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once per frame, and is the heart of the program. */
SDL_AppResult SDL_AppIterate(void *appstate)
{
    auto &renderer = static_cast<AppState *>(appstate)->renderer;
    constexpr float CHAR_SIZE = SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE;
    const SDL_FRect frame = {0, 0, 640, 480};
    char msg[128] = {};

    renderer.setDrawColor(0, 0, 0, 255);
    renderer.clear();

    int count = 0;
    /* SDL_GetPreferredLocales returns one allocation that the caller frees. */
    Sdlx::SdlPtr<SDL_Locale *> locales(SDL_GetPreferredLocales(&count));
    if (!locales) {
        float const x = frame.x + ((frame.w - (CHAR_SIZE * static_cast<float>(std::strlen(msg)))) / 2.0f);
        float const y = frame.y;
        renderer.setDrawColor(255, 255, 255, 255);
        renderer.drawDebugText(x, y, msg);
    } else {
        std::snprintf(msg, sizeof(msg), "Locales, in order of preference (%d total):", count);

        float x = frame.x + ((frame.w - (CHAR_SIZE * static_cast<float>(std::strlen(msg)))) / 2.0f);
        float y = frame.y;
        renderer.setDrawColor(255, 255, 255, 255);
        renderer.drawDebugText(x, y, msg);

        for (int i = 0; locales.get()[i]; ++i) {
            SDL_Locale const *l = locales.get()[i];
            char const *c = l->country;

            std::snprintf(msg, sizeof(msg), " - %s%s%s", l->language, c ? "_" : "", c ? c : "");

            x = frame.x + ((frame.w - (CHAR_SIZE * static_cast<float>(std::strlen(msg)))) / 2.0f);
            y = frame.y + ((CHAR_SIZE * 2) * static_cast<float>(i + 1));
            renderer.setDrawColor(255, 255, 255, 255);
            renderer.drawDebugText(x, y, msg);
        }
    }

    /* put the new rendering on the screen. */
    renderer.present();

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate);
}
