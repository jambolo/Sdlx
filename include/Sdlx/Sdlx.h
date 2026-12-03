#pragma once

#include "Event.h"
#include "Renderer.h"
#include "Surface.h"

#include <SDL3/SDL.h>

#include <functional>

//! An adaptation of SDL3 to C++ that maintains compatibility with SDL3.
namespace Sdlx {

//! Loads an image file into a surface.
[[nodiscard]] Surface loadSurface(char const *filename);

//! Loads an image file into a surface with one color transparent.
[[nodiscard]] Surface loadColorKeyedSurface(char const *filename, SDL_Color key);

//! Loads an image file into a texture.
[[nodiscard]] Texture loadTexture(Renderer const &renderer, char const *filename);

//! Loads an image file into a texture with one color transparent.
[[nodiscard]] Texture loadColorKeyedTexture(Renderer const &renderer, char const *filename, SDL_Color key);

//! A function that eventLoop calls while no event is waiting.
//!
//! It returns false to stop being called until the loop has handled another event. It runs on the thread that calls
//! eventLoop.
using EventLoopIdleCallback = std::function<bool()>;

//! A function that handles an event for eventLoop.
//!
//! It returns false to end the loop. It runs on the thread that calls eventLoop.
//!
//! @note   The strings in some events are valid only until the loop gets the next event (see Event).
using EventLoopEventHandler = std::function<bool(Event const &event)>;

//! Handles events until the handler ends the loop.
bool eventLoop(EventLoopEventHandler handler = {}, EventLoopIdleCallback idle = {});

} // namespace Sdlx
