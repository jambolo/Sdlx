// The bookkeeping that a GPUCommandBuffer shares with the passes it begins and the swapchain textures it acquires.
//
// This header is private: it is not installed. Public headers forward-declare the struct.

#pragma once

#include "GPUDevice.h"

#include <SDL3/SDL.h>

#include <cstdint>

namespace Sdlx::detail
{

//! Bookkeeping that a GPUCommandBuffer shares with the passes it begins and the swapchain textures it acquires.
struct GPUCommandBufferState
{
    GPUDevice device;                          //!< A copy of the command buffer's GPUDevice
    bool pending = true;                       //!< False once the buffer is submitted, cancelled, released or destroyed
    std::uint64_t openToken = 0;               //!< The token of the open tracked pass, or 0 if none is open
    std::uint64_t lastToken = 0;               //!< The last token handed out
    SDL_GPURenderPass *renderPass = nullptr;   //!< The open tracked render pass, if it is one
    SDL_GPUCopyPass *copyPass = nullptr;       //!< The open tracked copy pass, if it is one
    SDL_GPUComputePass *computePass = nullptr; //!< The open tracked compute pass, if it is one
};

} // namespace Sdlx::detail
