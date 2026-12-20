// The bookkeeping that a GPUCommandBuffer shares with the passes it begins and the swapchain textures it acquires.
//
// This header is private: it is not installed. Public headers forward-declare the struct.

#pragma once

#include "GPUDevice.h"

#include <SDL3/SDL.h>

#include <cstdint>

namespace Sdlx::detail {

//! Bookkeeping that a GPUCommandBuffer shares with the passes it begins and the swapchain textures it acquires.
//!
//! The command buffer creates it on first use, and each GPURenderPass, GPUCopyPass and swapchain GPUTexture made
//! through the buffer keeps a share of it. Through it a pass learns that the buffer has ended it (its token is no
//! longer the open one), and a swapchain texture learns that the buffer is no longer pending. It is not for
//! application use.
struct GPUCommandBufferState {
    GPUDevice device; //!< A copy of the command buffer's GPUDevice.
    //! False once the buffer is submitted, cancelled, released or destroyed.
    bool pending = true;
    std::uint64_t openToken = 0;               //!< The token of the open tracked pass, or 0 if none is open.
    std::uint64_t lastToken = 0;               //!< The last token handed out.
    SDL_GPURenderPass *renderPass = nullptr;   //!< The open tracked render pass, if it is one.
    SDL_GPUCopyPass *copyPass = nullptr;       //!< The open tracked copy pass, if it is one.
};

} // namespace Sdlx::detail
