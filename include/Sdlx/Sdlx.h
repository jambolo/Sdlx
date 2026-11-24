#pragma once

#include "Event.h"

#include <SDL3/SDL.h>

//! SDL3 extension library.
namespace Sdlx
{

//! Loads an image file (using SDL3_image). Free the result with SDL_DestroySurface.
SDL_Surface *loadSurface(char const *filename);

//! Loads an image file and applies a color key. A paletted image is converted to 32-bit RGBA.
SDL_Surface *loadColorKeyedSurface(char const *filename, SDL_Color key);

//! Idle processing callback.
typedef bool (*EventLoopIdleCallback)();

//! Event loop event handler. It returns false to end the loop.
//!
//! @note   The strings in some events belong to SDL and are freed when the loop gets the next event (see Event).
typedef bool (*EventLoopEventHandler)(Event const &event);

//! Handle events until a SDL_EVENT_QUIT event is received. Returns false if the SDL events subsystem is not
//! initialized.
bool eventLoop(EventLoopEventHandler pEH = 0, EventLoopIdleCallback pIdle = 0);

//! Returns an opaque color with the specified values
[[deprecated("Use SDL_Color{ r, g, b, 255 } instead")]]
SDL_Color makeColor(int red, int green, int blue);

//! Returns a rect with the specified values
[[deprecated("Use SDL_Rect{ x, y, w, h } instead")]]
SDL_Rect makeRect(int x, int y, int w, int h);

} // namespace Sdlx
