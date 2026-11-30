/*
 * This example creates a window and a renderer, and then draws some textures
 * with different color modulations to it every frame.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Surface.h>
#include <Sdlx/Texture.h>
#include <Sdlx/Window.h>

#include <cmath>
#include <memory>
#include <string>

constexpr int WINDOW_WIDTH = 640;
constexpr int WINDOW_HEIGHT = 480;

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
    Sdlx::Texture texture;
    int textureWidth = 0;
    int textureHeight = 0;
};

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    Sdlx::Session::setAppMetadata("Example Renderer Color Mods", "1.0", "com.example.renderer-color-mods");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/renderer/color-mods", WINDOW_WIDTH, WINDOW_HEIGHT, SDL_WINDOW_RESIZABLE, state->window,
                                          state->renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    state->renderer.setLogicalPresentation(WINDOW_WIDTH, WINDOW_HEIGHT, SDL_LOGICAL_PRESENTATION_LETTERBOX);

    /* Textures are pixel data that we upload to the video hardware for fast drawing. Lots of 2D
       engines refer to these as "sprites." We'll do a static texture (upload once, draw many
       times) with data from a bitmap file. */
    char const *basePath = SDL_GetBasePath();
    std::string pngPath = std::string(basePath ? basePath : "") + "sample.png";
    Sdlx::Surface surface = Sdlx::Surface::load(pngPath.c_str());
    if (!surface) {
        SDL_Log("Couldn't load bitmap: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    state->textureWidth = surface.get()->w;
    state->textureHeight = surface.get()->h;

    state->texture = Sdlx::Texture(state->renderer, surface); /* the surface is done with once the texture exists. */
    if (!state->texture) {
        SDL_Log("Couldn't create static texture: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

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
    auto &state = *static_cast<AppState *>(appstate);
    auto &renderer = state.renderer;
    auto &texture = state.texture;
    const float w = static_cast<float>(state.textureWidth);
    const float h = static_cast<float>(state.textureHeight);
    const double now = static_cast<double>(SDL_GetTicks()) / 1000.0; /* convert from milliseconds to seconds. */

    /* choose the modulation values for the center texture. The sine wave trick makes it fade between colors smoothly. */
    const float red = static_cast<float>(0.5 + 0.5 * std::sin(now));
    const float green = static_cast<float>(0.5 + 0.5 * std::sin(now + SDL_PI_D * 2 / 3));
    const float blue = static_cast<float>(0.5 + 0.5 * std::sin(now + SDL_PI_D * 4 / 3));

    /* as you can see from this, rendering draws over whatever was drawn before it. */
    renderer.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE); /* black, full alpha */
    renderer.clear();                                 /* start with a blank canvas. */

    /* Just draw the static texture a few times. You can think of it like a
       stamp, there isn't a limit to the number of times you can draw with it. */

    /* Color modulation multiplies each pixel's red, green, and blue intensities by the mod values,
       so multiplying by 1.0f will leave a color intensity alone, 0.0f will shut off that color
       completely, etc. */

    /* top left; let's make this one blue! */
    SDL_FRect dstRect{0.0f, 0.0f, w, h};
    texture.setColorModFloat(0.0f, 0.0f, 1.0f); /* kill all red and green. */
    renderer.drawTexture(texture, nullptr, &dstRect);

    /* center this one, and have it cycle through red/green/blue modulations. */
    dstRect = {(WINDOW_WIDTH - w) / 2.0f, (WINDOW_HEIGHT - h) / 2.0f, w, h};
    texture.setColorModFloat(red, green, blue);
    renderer.drawTexture(texture, nullptr, &dstRect);

    /* bottom right; let's make this one red! */
    dstRect = {WINDOW_WIDTH - w, WINDOW_HEIGHT - h, w, h};
    texture.setColorModFloat(1.0f, 0.0f, 0.0f); /* kill all green and blue. */
    renderer.drawTexture(texture, nullptr, &dstRect);

    renderer.present(); /* put it all on the screen! */

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate); /* the wrappers clean up the renderer, window and SDL itself. */
}
