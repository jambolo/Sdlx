#pragma once

#include "Event.h"
#include "Surface.h"

#include <SDL3/SDL.h>

#include <functional>

//! SDL3 C++ extension library.
namespace Sdlx
{

//! Loads an image file (using SDL3_image). The result is empty on failure; call SDL_GetError for the reason.
[[nodiscard]] Surface loadSurface(char const *filename);

//! Loads an image file and applies a color key. A paletted image is converted to 32-bit RGBA.
//! The result is empty on failure; call SDL_GetError for the reason.
[[nodiscard]] Surface loadColorKeyedSurface(char const *filename, SDL_Color key);

//! Idle processing callback. It returns false to stop being called until the loop has handled another event.
using EventLoopIdleCallback = std::function<bool()>;

//! Event loop event handler. It returns false to end the loop.
//!
//! @note   The strings in some events belong to SDL and are freed when the loop gets the next event (see Event).
using EventLoopEventHandler = std::function<bool(Event const &event)>;

//! Handles events until the handler returns false; the default handler does so at SDL_EVENT_QUIT. Returns false if
//! the SDL events subsystem is not initialized.
//!
//! @param	handler		The event handler, or an empty function for the default
//! @param	idle		The idle callback, called when there is no event to handle, or an empty function for none
bool eventLoop(EventLoopEventHandler handler = {}, EventLoopIdleCallback idle = {});

} // namespace Sdlx
