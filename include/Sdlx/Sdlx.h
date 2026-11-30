#pragma once

#include "Event.h"
#include "Surface.h"

#include <SDL3/SDL.h>

#include <functional>

//! SDL3 C++ extension library.
namespace Sdlx
{

//! Loads an image file (using SDL3_image).
[[nodiscard]] Surface loadSurface(char const *filename);

//! Loads an image file and applies a color key.
[[nodiscard]] Surface loadColorKeyedSurface(char const *filename, SDL_Color key);

//! Idle processing callback. It returns false to stop being called until the loop has handled another event.
using EventLoopIdleCallback = std::function<bool()>;

//! Event loop event handler. It returns false to end the loop.
//!
//! @note   The strings in some events belong to SDL and are freed when the loop gets the next event (see Event).
using EventLoopEventHandler = std::function<bool(Event const &event)>;

//! Handles events until the handler returns false.
bool eventLoop(EventLoopEventHandler handler = {}, EventLoopIdleCallback idle = {});

} // namespace Sdlx
