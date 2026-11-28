// The GPU render state bookkeeping of a renderer, shared by its GPURenderStates and the Renderer.
//
// This header is private: it is not installed. Public headers forward-declare the struct.

#pragma once

#include "Lifetime.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <map>
#include <memory>

namespace Sdlx::detail
{

//! The GPU render state bookkeeping of one renderer, attached to the renderer's ObjectState.
struct GPURenderStateRegistry
{
    SDL_Renderer *renderer = nullptr;                   //!< The renderer; valid while its ObjectState is alive
    std::map<std::uint64_t, SDL_GPURenderState *> live; //!< The tracked states not yet destroyed, by token
    std::uint64_t current = 0;                          //!< The token of the tracked state that is current, or 0
    std::uint64_t lastToken = 0;                        //!< The last token handed out
    std::uint64_t stepId = 0; //!< The registered pre-destroy step that destroys the live states, or 0 if none
};

//! Returns the GPU render state registry attached to a renderer's state block.
//!
//! @param	rendererState	The renderer's state block
//! @return The registry, or nullptr if none is attached.
std::shared_ptr<GPURenderStateRegistry> findGPURenderStateRegistry(ObjectState &rendererState) noexcept;

} // namespace Sdlx::detail
