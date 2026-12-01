#pragma once

#include "GPUComputePass.h"
#include "GPUCopyPass.h"
#include "GPUDevice.h"
#include "GPUFence.h"
#include "GPURenderPass.h"
#include "GPUTexture.h"
#include "Window.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>

namespace Sdlx
{

namespace detail
{
struct GPUCommandBufferState;
} // namespace detail

//! A GPU command buffer.
//!
//! A command buffer records GPU work (passes, blits, uniform data and so on), which runs when the buffer is submitted.
//! The buffer itself is never freed by the application, but every acquired buffer must be either submitted or
//! cancelled, exactly once. A GPUCommandBuffer does that: submit, submitAndAcquireFence or cancel finish it explicitly,
//! and the destructor finishes it if it is still pending. A default-constructed, moved-from or finished
//! GPUCommandBuffer holds no buffer.
//!
//! If still pending when destroyed (or reset), the buffer is cancelled, so none of its commands run; an early return or
//! a failed check discards the half-recorded work. But a buffer can't be cancelled once a swapchain texture has been
//! acquired with it, so such a buffer is submitted instead.
//!
//! The GPUCommandBuffer keeps a copy of its GPUDevice, so the device lives at least as long as the buffer. After
//! SDL_Quit the GPUCommandBuffer is empty and finishes nothing.
//!
//! A command buffer has no reference count, so a GPUCommandBuffer can be moved but not copied.
//!
//! A GPUCommandBuffer never converts implicitly to SDL_GPUCommandBuffer *. Call get for the pointer, or release to
//! finish it yourself.
//!
//! The buffer tracks the pass begun through it that is still open, and ends it before another pass begins, before
//! blit, a swapchain acquisition or GPUTexture::generateMipmaps, and before the buffer is submitted, cancelled,
//! released or destroyed; the stale pass object then reads as empty.
//!
//! @warning    A pass begun with a raw SDL call on get, taken over from a raw pointer, or given up with release is not
//!             tracked: end it before the buffer does any of those.
//! @warning    Use a GPUCommandBuffer only on the thread that acquired it.
//! @warning    The destructor knows about swapchain textures acquired through acquireSwapchainTexture and
//!             waitAndAcquireSwapchainTexture, not through SDL functions called with get. Submit such a buffer
//!             explicitly.
//! @see SDL_GPUCommandBuffer

class GPUCommandBuffer
{
  public:
    //! Acquires a command buffer.
    //!
    //! @see SDL_AcquireGPUCommandBuffer
    explicit GPUCommandBuffer(GPUDevice const &device);

    //! Takes over a command buffer, to finish it.
    GPUCommandBuffer(GPUDevice const &device, SDL_GPUCommandBuffer *commandBuffer) noexcept;

    //! Creates a GPUCommandBuffer that holds no buffer.
    GPUCommandBuffer() noexcept = default;

    //! Finishes the buffer, if one is held.
    ~GPUCommandBuffer();

    //! Not allowed: a GPUCommandBuffer can be moved but not copied.
    GPUCommandBuffer(GPUCommandBuffer const &) = delete;
    //! Not allowed: a GPUCommandBuffer can be moved but not copied.
    GPUCommandBuffer &operator=(GPUCommandBuffer const &) = delete;

    //! Move constructor.
    GPUCommandBuffer(GPUCommandBuffer &&other) noexcept;

    //! Move-assignment operator.
    GPUCommandBuffer &operator=(GPUCommandBuffer &&other) noexcept;

    //! Returns the command buffer, or nullptr if there is none (or if the device is gone).
    SDL_GPUCommandBuffer *get() const noexcept;

    //! Returns a copy of the GPUDevice the buffer was acquired from (a share), or an empty GPUDevice if there is
    //! none.
    //!
    //! @return The GPUDevice, or an empty GPUDevice
    GPUDevice getDevice() const noexcept { return device_; }

    //! Gives up the command buffer without finishing it, and returns it, or nullptr if there is none.
    SDL_GPUCommandBuffer *release() noexcept;

    //! Finishes the buffer held, if any, as by the destructor, leaving the GPUCommandBuffer empty.
    void reset() noexcept;

    //! Takes over a different command buffer, finishing the one held before, if any, as by the destructor.
    void reset(GPUDevice const &device, SDL_GPUCommandBuffer *commandBuffer) noexcept;

    //! Exchanges the command buffers of two GPUCommandBuffers.
    void swap(GPUCommandBuffer &other) noexcept;

    //! Exchanges the command buffers of two GPUCommandBuffers.
    //!
    //! Found by argument-dependent lookup, so call it unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPUCommandBuffers to exchange
    friend void swap(GPUCommandBuffer &a, GPUCommandBuffer &b) noexcept { a.swap(b); }

    //! Returns true if a command buffer is held (it was acquired and hasn't been finished).
    //!
    //! @return true if a command buffer is held
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! @name Finishing
    //! Each of these finishes the buffer: afterward, the GPUCommandBuffer holds no buffer, even on failure.
    //! @{

    //! Submits the buffer, so its commands run on the GPU.
    //!
    //! @see SDL_SubmitGPUCommandBuffer
    bool submit();

    //! Submits the buffer, and returns a fence that is signaled when its commands have finished.
    //!
    //! @see SDL_SubmitGPUCommandBufferAndAcquireFence
    [[nodiscard]] GPUFence submitAndAcquireFence();

    //! Cancels the buffer, so none of its commands run.
    //!
    //! @see SDL_CancelGPUCommandBuffer
    bool cancel();

    //! Ends the pass begun through Sdlx on this buffer that is still open, if any.
    //!
    //! @see SDL_EndGPURenderPass, SDL_EndGPUCopyPass, SDL_EndGPUComputePass
    void endPass() noexcept;

    //! @}

    //! @name Passes
    //! These begin a pass on the buffer. Beginning a pass ends the open one first.
    //! @{

    //! Begins a render pass (see the matching GPURenderPass constructor).
    //!
    //! @param	colorTargets		The color targets, or nullptr if there are none
    //! @param	count				The number of color targets
    //! @param	depthStencilTarget	The depth-stencil target, or nullptr if there is none
    //! @return The pass.
    //! @see SDL_BeginGPURenderPass
    [[nodiscard]] GPURenderPass beginRenderPass(SDL_GPUColorTargetInfo const *colorTargets, Uint32 count,
                                                SDL_GPUDepthStencilTargetInfo const *depthStencilTarget = nullptr)
    {
        return GPURenderPass(*this, colorTargets, count, depthStencilTarget);
    }

    //! Begins a copy pass (see the matching GPUCopyPass constructor).
    //!
    //! @return The pass.
    //! @see SDL_BeginGPUCopyPass
    [[nodiscard]] GPUCopyPass beginCopyPass() { return GPUCopyPass(*this); }

    //! Begins a compute pass (see the matching GPUComputePass constructor).
    //!
    //! @param	storageTextures			The textures the pipelines write, or nullptr if there are none
    //! @param	storageTextureCount		The number of storage textures
    //! @param	storageBuffers			The buffers the pipelines write, or nullptr if there are none
    //! @param	storageBufferCount		The number of storage buffers
    //! @return The pass.
    //! @see SDL_BeginGPUComputePass
    [[nodiscard]] GPUComputePass beginComputePass(SDL_GPUStorageTextureReadWriteBinding const *storageTextures,
                                                  Uint32 storageTextureCount,
                                                  SDL_GPUStorageBufferReadWriteBinding const *storageBuffers,
                                                  Uint32 storageBufferCount)
    {
        return GPUComputePass(*this, storageTextures, storageTextureCount, storageBuffers, storageBufferCount);
    }

    //! @}

    //! @name Commands
    //! These record commands outside of any pass, or set data used by the passes that follow.
    //! @{

    //! Sets the data of one of the vertex shaders' uniform buffers, for the draws that follow in this buffer.
    //!
    //! @param	slot	The uniform buffer slot
    //! @param	data	The data. It is copied.
    //! @param	length	The length of the data in bytes
    //! @see SDL_PushGPUVertexUniformData
    void pushVertexUniformData(Uint32 slot, void const *data, Uint32 length)
    {
        SDL_PushGPUVertexUniformData(get(), slot, data, length);
    }

    //! Sets the data of one of the fragment shaders' uniform buffers, for the draws that follow in this buffer.
    //!
    //! @param	slot	The uniform buffer slot
    //! @param	data	The data. It is copied.
    //! @param	length	The length of the data in bytes
    //! @see SDL_PushGPUFragmentUniformData
    void pushFragmentUniformData(Uint32 slot, void const *data, Uint32 length)
    {
        SDL_PushGPUFragmentUniformData(get(), slot, data, length);
    }

    //! Sets the data of one of the compute shaders' uniform buffers, for the dispatches that follow in this buffer.
    //!
    //! @param	slot	The uniform buffer slot
    //! @param	data	The data. It is copied.
    //! @param	length	The length of the data in bytes
    //! @see SDL_PushGPUComputeUniformData
    void pushComputeUniformData(Uint32 slot, void const *data, Uint32 length)
    {
        SDL_PushGPUComputeUniformData(get(), slot, data, length);
    }

    //! Copies a region of one texture to a region of another, scaling and converting it.
    //!
    //! It can't be recorded in a pass, so the open tracked pass is ended first.
    //!
    //! @param	info	The source and destination regions, and how to filter, flip and load
    //! @see SDL_BlitGPUTexture
    void blit(SDL_GPUBlitInfo const &info)
    {
        endPass();
        SDL_BlitGPUTexture(get(), &info);
    }

    //! Inserts a label, shown by graphics debuggers.
    //!
    //! @param	text	The label, in UTF-8
    //! @see SDL_InsertGPUDebugLabel
    void insertDebugLabel(char const *text) { SDL_InsertGPUDebugLabel(get(), text); }

    //! Begins a named group of commands, shown by graphics debuggers.
    //!
    //! Groups nest; end each with popDebugGroup.
    //!
    //! @param	name	The name, in UTF-8
    //! @see SDL_PushGPUDebugGroup
    void pushDebugGroup(char const *name) { SDL_PushGPUDebugGroup(get(), name); }

    //! Ends the group begun by the last pushDebugGroup.
    //!
    //! @see SDL_PopGPUDebugGroup
    void popDebugGroup() { SDL_PopGPUDebugGroup(get()); }

    //! @}

    //! @name Swapchain
    //! These acquire the texture to draw to for a window claimed by the device (see GPUDevice::claimWindow), as a
    //! borrowed GPUTexture that reads as empty once the buffer is finished. Once a texture is acquired, the buffer
    //! must be submitted, not cancelled; the destructor does that.
    //! @{

    //! Acquires the window's next swapchain texture, if one is available now.
    //!
    //! @see SDL_AcquireGPUSwapchainTexture
    bool acquireSwapchainTexture(Window const &window, GPUTexture &texture, Uint32 *width = nullptr,
                                 Uint32 *height = nullptr);

    //! Acquires the window's next swapchain texture, waiting until one is available.
    //!
    //! @see SDL_WaitAndAcquireGPUSwapchainTexture
    bool waitAndAcquireSwapchainTexture(Window const &window, GPUTexture &texture, Uint32 *width = nullptr,
                                        Uint32 *height = nullptr);

    //! @}

  private:
    friend class GPURenderPass;
    friend class GPUCopyPass;
    friend class GPUComputePass;

    // Returns the state shared with the passes, creating it on first use, or nullptr if there is no buffer or memory
    // ran out.
    std::shared_ptr<detail::GPUCommandBufferState> track() noexcept;

    // Marks the shared state as no longer pending and drops this buffer's share of it.
    void closeState() noexcept;

    // Cancels a command buffer, or submits it if it acquired a swapchain texture, if there is one.
    // SDL_CancelGPUCommandBuffer(nullptr) would set SDL's error message.
    static void finish(SDL_GPUCommandBuffer *commandBuffer, bool swapchainAcquired) noexcept;

    GPUDevice device_;                              // The device the buffer was acquired from
    SDL_GPUCommandBuffer *commandBuffer_ = nullptr; // The command buffer to finish
    bool swapchainAcquired_ = false;                // True if a swapchain texture was acquired through this object
    // Shared with the tracked pass and the swapchain textures; created on first use
    std::shared_ptr<detail::GPUCommandBufferState> state_;
};

} // namespace Sdlx
