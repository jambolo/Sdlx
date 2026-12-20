#include "Sdlx.h"

#include <SDL3_image/SDL_image.h>

namespace {

bool defaultEventLoopEventHandler(Sdlx::Event const &event) { return (event.type() != Sdlx::Event::Type::QUIT); }

} // anonymous namespace

namespace Sdlx {

//! @details Any image format that SDL3_image supports can be loaded (BMP, JPEG, PNG, GIF, TGA and more). The surface
//! keeps the pixel format of the image.
//!
//! @param filename The name of the file to load
//! @return The surface, or an empty Surface on failure; call SDL_GetError for the reason.
//! @see IMG_Load
Surface loadSurface(char const *filename) { return Surface(IMG_Load(filename)); }

//! @details Any image format that loadSurface can load can be used. The surface gets the key as its color key, so
//! pixels of the key color are skipped when it is blitted; the alpha of key is ignored. A paletted image is converted
//! to a 32-bit RGBA surface, so that only pixels of exactly the key color are transparent; other images keep their
//! pixel format.
//!
//! @param filename The name of the file to load
//! @param key The color that is treated as transparent
//! @return The surface, or an empty Surface on failure; call SDL_GetError for the reason.
//! @see IMG_Load, SDL_ConvertSurface, SDL_SetSurfaceColorKey
Surface loadColorKeyedSurface(char const *filename, SDL_Color key) {
    Surface image = loadSurface(filename);

    if (!image) {
        return image;
    }

    // On a paletted surface, a color maps to the nearest palette entry (and only
    // to one entry), so the wrong color could become transparent. Converting to
    // true color makes the match exact.

    if (SDL_ISPIXELFORMAT_INDEXED(image->format)) {
        image = image.converted(SDL_PIXELFORMAT_RGBA32);

        if (!image) {
            return image;
        }
    }

    image.setColorKey(true, image.mapRGB(key.r, key.g, key.b));

    // Note: RLE acceleration (SDL_SetSurfaceRLE) is deliberately not enabled.
    // With SDL3, an RLE-encoded surface that has an alpha channel ignores the
    // color key when blitted.

    return image;
}

//! @details Any image format that loadSurface can load can be used. The texture belongs to the renderer, and becomes
//! empty when the renderer is destroyed. An empty renderer fails with an invalid-parameter error before the file is
//! loaded.
//! @param renderer The renderer that will draw the texture
//! @param filename The name of the file to load
//! @return The texture, or an empty Texture on failure; call SDL_GetError for the reason.
//! @see IMG_Load, SDL_CreateTextureFromSurface
Texture loadTexture(Renderer const &renderer, char const *filename) {
    if (!renderer.get()) {
        SDL_InvalidParamError("renderer");
        return Texture{};
    }

    Surface image = loadSurface(filename);

    if (!image) {
        return Texture{};
    }

    return Texture(renderer, image);
}

//! @details The image is keyed as by loadColorKeyedSurface: in the texture, pixels of the key color have alpha 0, and
//! the blend mode is BlendMode::BLEND. The texture belongs to the renderer, and becomes empty when the renderer is
//! destroyed. An empty renderer fails with an invalid-parameter error before the file is loaded.
//! @param renderer The renderer that will draw the texture
//! @param filename The name of the file to load
//! @param key The color that is treated as transparent
//! @return The texture, or an empty Texture on failure; call SDL_GetError for the reason.
//! @see IMG_Load, SDL_ConvertSurface, SDL_SetSurfaceColorKey, SDL_CreateTextureFromSurface
Texture loadColorKeyedTexture(Renderer const &renderer, char const *filename, SDL_Color key) {
    if (!renderer.get()) {
        SDL_InvalidParamError("renderer");
        return Texture{};
    }

    Surface image = loadColorKeyedSurface(filename, key);

    if (!image) {
        return Texture{};
    }

    return Texture(renderer, image);
}

//! @details It is the blocking main loop of a program that runs its own loop; an Application is the non-blocking
//! alternative. Call it on the main thread. It takes events from the queue and passes each one to the handler, on the
//! calling thread. The default handler ends the loop when an Event::Type::QUIT event arrives.
//!
//! While no event is waiting, the loop calls the idle callback, again and again. When the idle callback returns false,
//! the loop waits for the next event, and calls the idle callback again after handling it. Without an idle callback,
//! the loop waits for each event.
//!
//! @code{.cpp}
//! eventLoop(
//!     [](Event const &event) { return event.type() != Event::Type::QUIT; },
//!     [&] {
//!         drawFrame(renderer); // Called while no event is waiting.
//!         return true;         // Keep being called.
//!     });
//! @endcode
//!
//! @param handler The event handler, or an empty function for the default
//! @param idle The idle callback, or an empty function for none
//! @return true if the event handler ended the loop, or false if the loop ended because the events subsystem is not
//!         initialized, so that no event can arrive.
//! @see SDL_WaitEvent, SDL_PollEvent
bool eventLoop(EventLoopEventHandler handler /* = {} */, EventLoopIdleCallback idle /* = {} */) {
    bool skipIdle = false;

    if (!handler) {
        handler = defaultEventLoopEventHandler;
    }

    for (;;) {
        Event event;

        // Get an event. If there is no idle function to call (or it no longer needs
        // to be called), then block until an event arrives, otherwise just check
        // for one.

        bool const waiting = (skipIdle || !idle);
        bool const haveEvent = waiting ? event.wait() : event.poll();

        if (haveEvent) {
            // Call the event handler. If it returns false, then we should exit.

            if (!handler(event)) {
                return true;
            }

            skipIdle = false; // Now that we have processed a message, start calling
                              // the callback function again.
        } else if (SDL_WasInit(SDL_INIT_EVENTS) == 0) {
            // Without the events subsystem, no event can ever arrive (and waiting
            // for one fails), so the loop would never end.

            return false;
        } else if (waiting) {
            // Waiting can return without an event while events are still working (a
            // window system's wait may give up, for example). Try again, but don't
            // spin.

            SDL_Delay(1);
        } else {
            // Call the idle function. If it returns false, it no longer needs to be
            // called -- set 'skipIdle' so it won't be called again until after
            // another message is processed.

            skipIdle = !idle();
        }
    }
}

} // namespace Sdlx
