#pragma once

#include "Event.h"
#include "Renderer.h"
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

//! Loads an image file (using SDL3_image) into a texture of a renderer. The result is empty on failure; call
//! SDL_GetError for the reason. The texture belongs to the renderer and reads as empty once the renderer is destroyed.
//!
//! @param	renderer	The renderer that the texture belongs to
//! @param	filename	The name of the file to load
[[nodiscard]] Texture loadTexture(Renderer const &renderer, char const *filename);

//! Loads an image file (using SDL3_image) into a texture of a renderer and applies a color key like
//! loadColorKeyedSurface: keyed pixels become transparent and the blend mode is SDL_BLENDMODE_BLEND. The result is
//! empty on failure; call SDL_GetError for the reason. The texture belongs to the renderer and reads as empty once the
//! renderer is destroyed.
//!
//! @param	renderer	The renderer that the texture belongs to
//! @param	filename	The name of the file to load
//! @param	key			The color that is treated as transparent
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
