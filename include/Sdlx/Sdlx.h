#pragma once

#include "Event.h"
#include "Renderer.h"
#include "Surface.h"

#include <SDL3/SDL.h>

#include <functional>

//! An adaptation of SDL3 to C++ that maintains compatibility with SDL3.
namespace Sdlx
{

//! Loads an image file (using SDL3_image).
[[nodiscard]] Surface loadSurface(char const *filename);

//! Loads an image file and applies a color key.
[[nodiscard]] Surface loadColorKeyedSurface(char const *filename, SDL_Color key);

//! Loads an image file (using SDL3_image) into a texture of a renderer.
[[nodiscard]] Texture loadTexture(Renderer const &renderer, char const *filename);

//! Loads an image file (using SDL3_image) into a texture of a renderer and applies a color key.
[[nodiscard]] Texture loadColorKeyedTexture(Renderer const &renderer, char const *filename, SDL_Color key);

//! Idle processing callback of eventLoop.
//!
//! It returns false to stop being called until the loop has handled another event. It runs on the thread that calls
//! eventLoop.
using EventLoopIdleCallback = std::function<bool()>;

//! Event handler of eventLoop.
//!
//! It returns false to end the loop. It runs on the thread that calls eventLoop.
//!
//! @note   The strings in some events belong to SDL and are freed when the loop gets the next event (see Event).
using EventLoopEventHandler = std::function<bool(Event const &event)>;

//! Handles events until the handler returns false.
bool eventLoop(EventLoopEventHandler handler = {}, EventLoopIdleCallback idle = {});

} // namespace Sdlx
