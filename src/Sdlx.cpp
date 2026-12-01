#include "Sdlx.h"

#include <SDL3_image/SDL_image.h>

namespace
{

bool defaultEventLoopEventHandler(Sdlx::Event const &event)
{
    return (event.type() != SDL_EVENT_QUIT);
}

} // anonymous namespace

namespace Sdlx
{

//! @details All image formats supported by SDL3_image can be loaded (BMP, JPEG, PNG, GIF, TGA and more). There is no
//! "display format" to convert the image to, so it is returned in the format in which it was loaded.
//!
//! @param	filename	The name of the file to load
//! @return The loaded surface, owned by the result, or an empty Surface on failure (call SDL_GetError).
//! @see IMG_Load
Surface loadSurface(char const *filename)
{
    return Surface(IMG_Load(filename));
}

//! @details All image formats supported by SDL3_image can be loaded (BMP, JPEG, PNG, GIF, TGA and more). A paletted
//! image is converted to a 32-bit RGBA surface, so that only pixels of exactly the key color are transparent. Other
//! images are returned in the format in which they were loaded.
//!
//! @param	filename	The name of the file to load
//! @param	key			The color that is treated as transparent
//! @return The loaded surface, owned by the result, or an empty Surface on failure (call SDL_GetError).
//! @see IMG_Load, SDL_ConvertSurface, SDL_SetSurfaceColorKey
Surface loadColorKeyedSurface(char const *filename, SDL_Color key)
{
    Surface image = loadSurface(filename);

    if (!image)
    {
        return image;
    }

    // On a paletted surface, a color maps to the nearest palette entry (and only
    // to one entry), so the wrong color could become transparent. Converting to
    // true color makes the match exact.

    if (SDL_ISPIXELFORMAT_INDEXED(image->format))
    {
        image = image.converted(SDL_PIXELFORMAT_RGBA32);

        if (!image)
        {
            return image;
        }
    }

    image.setColorKey(true, image.mapRGB(key.r, key.g, key.b));

    // Note: RLE acceleration (SDL_SetSurfaceRLE) is deliberately not enabled.
    // With SDL3, an RLE-encoded surface that has an alpha channel ignores the
    // color key when blitted.

    return image;
}

//! @details All image formats supported by SDL3_image can be loaded (BMP, JPEG, PNG, GIF, TGA and more). An empty
//! renderer is refused with "Parameter 'renderer' is invalid" before the file is loaded. The texture belongs to the
//! renderer and reads as empty once the renderer is destroyed.
//! @param	renderer	The renderer that the texture belongs to.
//! @param	filename	The name of the file to load.
//! @return The texture, or an empty Texture on failure (call SDL_GetError).
//! @see IMG_Load, SDL_CreateTextureFromSurface
Texture loadTexture(Renderer const &renderer, char const *filename)
{
    if (!renderer.get())
    {
        SDL_InvalidParamError("renderer");
        return Texture{};
    }

    Surface image = loadSurface(filename);

    if (!image)
    {
        return Texture{};
    }

    return Texture(renderer, image);
}

//! @details The image is keyed as by loadColorKeyedSurface: in the texture, keyed pixels have alpha 0 and the blend
//! mode is SDL_BLENDMODE_BLEND. An empty renderer is refused with "Parameter 'renderer' is invalid" before the file is
//! loaded. The texture belongs to the renderer and reads as empty once the renderer is destroyed.
//! @param	renderer	The renderer that the texture belongs to.
//! @param	filename	The name of the file to load.
//! @param	key			The color that is treated as transparent.
//! @return The texture, or an empty Texture on failure (call SDL_GetError).
//! @see IMG_Load, SDL_ConvertSurface, SDL_SetSurfaceColorKey, SDL_CreateTextureFromSurface
Texture loadColorKeyedTexture(Renderer const &renderer, char const *filename, SDL_Color key)
{
    if (!renderer.get())
    {
        SDL_InvalidParamError("renderer");
        return Texture{};
    }

    Surface image = loadColorKeyedSurface(filename, key);

    if (!image)
    {
        return Texture{};
    }

    return Texture(renderer, image);
}

//! @details Waits for each event (or polls for it, while there is an idle callback to call), and calls the handler and
//! the idle callback on the calling thread. The default handler ends the loop when a SDL_EVENT_QUIT event is received.
//! If an idle processing callback is specified, it is called whenever there are no events to process. If the callback
//! returns false, then it will not be called again until after the next event occurs.
//!
//! @param	handler		The event handler, or an empty function for the default
//! @param	idle		The idle callback, or an empty function for none
//! @return true if the event handler ended the loop, or false if the loop ended because the events subsystem is not
//!         initialized, so that no event can arrive.
//! @see SDL_WaitEvent, SDL_PollEvent
bool eventLoop(EventLoopEventHandler handler /* = {} */, EventLoopIdleCallback idle /* = {} */)
{
    bool skipIdle = false;

    if (!handler)
    {
        handler = defaultEventLoopEventHandler;
    }

    for (;;)
    {
        Event event;

        // Get an event. If there is no idle function to call (or it no longer needs
        // to be called), then block until an event arrives, otherwise just check
        // for one.

        bool const waiting = (skipIdle || !idle);
        bool const haveEvent = waiting ? event.wait() : event.poll();

        if (haveEvent)
        {
            // Call the event handler. If it returns false, then we should exit.

            if (!handler(event))
            {
                return true;
            }

            skipIdle = false; // Now that we have processed a message, start calling
                              // the callback function again.
        }
        else if (SDL_WasInit(SDL_INIT_EVENTS) == 0)
        {
            // Without the events subsystem, no event can ever arrive (and waiting
            // for one fails), so the loop would never end.

            return false;
        }
        else if (waiting)
        {
            // Waiting can return without an event while events are still working (a
            // window system's wait may give up, for example). Try again, but don't
            // spin.

            SDL_Delay(1);
        }
        else
        {
            // Call the idle function. If it returns false, it no longer needs to be
            // called -- set 'skipIdle' so it won't be called again until after
            // another message is processed.

            skipIdle = !idle();
        }
    }
}

} // namespace Sdlx
