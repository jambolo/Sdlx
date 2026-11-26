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
//! Bookkeeping that a GPUCommandBuffer shares with the passes it begins and the swapchain textures it acquires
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
} // namespace detail

//! An owning wrapper for an SDL_GPUCommandBuffer.
//
//! A command buffer records GPU work (passes, blits, uniform data and so on), which runs when the buffer is submitted.
//! SDL owns the buffer itself, but every acquired buffer must be either submitted or cancelled, exactly once. A
//! GPUCommandBuffer does that: submit, submitAndAcquireFence or cancel finish it explicitly, and the destructor
//! finishes it if it is still pending. A default-constructed, moved-from or finished GPUCommandBuffer holds no buffer.
//!
//! If still pending when destroyed (or reset), the buffer is cancelled, so none of its commands run; an early return
//! or a failed check discards the half-recorded work. But SDL doesn't allow cancelling a buffer once a swapchain
//! texture has been acquired with it, so such a buffer is submitted instead.
//!
//! The GPUCommandBuffer keeps a copy of its GPUDevice, so the device lives at least as long as the buffer. After
//! SDL_Quit the GPUCommandBuffer is empty and finishes nothing.
//!
//! An SDL_GPUCommandBuffer has no reference count, so a GPUCommandBuffer can be moved but not copied.
//!
//! The wrapper never converts implicitly to SDL_GPUCommandBuffer *. Call get to pass the buffer to an SDL function, or
//! release to finish it yourself.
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

class GPUCommandBuffer
{
  public:
    //! Acquires a command buffer. On failure, the GPUCommandBuffer holds no buffer; call SDL_GetError for the reason.
    //!
    //! @param	device	The GPUDevice the buffer's work runs on (see also GPUDevice::acquireCommandBuffer)
    explicit GPUCommandBuffer(GPUDevice const &device);

    //! Takes over a command buffer, to finish it.
    //!
    //! @param	device			The GPUDevice the buffer was acquired from, which submitAndAcquireFence needs. If it
    //!							is empty, the GPUCommandBuffer is empty.
    //! @param	commandBuffer	The command buffer, which must not have acquired a swapchain texture. It may be
    //!							nullptr.
    //! @warning   The duty to submit or cancel the buffer is transferred. The device must be the device the buffer
    //!            came from.
    GPUCommandBuffer(GPUDevice const &device, SDL_GPUCommandBuffer *commandBuffer) noexcept;

    //! Creates a GPUCommandBuffer that holds no buffer.
    GPUCommandBuffer() noexcept = default;

    //! Destructor. Finishes the buffer, if one is held.
    ~GPUCommandBuffer();

    GPUCommandBuffer(GPUCommandBuffer const &) = delete;
    GPUCommandBuffer &operator=(GPUCommandBuffer const &) = delete;

    //! Move constructor.
    GPUCommandBuffer(GPUCommandBuffer &&other) noexcept;

    //! Move-assignment operator. The buffer held before, if any, is finished as by the destructor.
    GPUCommandBuffer &operator=(GPUCommandBuffer &&other) noexcept;

    //! Returns the command buffer, or nullptr if there is none (or if the device is gone).
    //!
    //! @note   The returned pointer is borrowed. Do not submit or cancel it.
    SDL_GPUCommandBuffer *get() const noexcept;

    //! Returns a copy of the GPUDevice the buffer was acquired from (a share), or an empty GPUDevice if there is
    //! none.
    GPUDevice getDevice() const noexcept { return device_; }

    //! Gives up the command buffer without finishing it, and returns it, or nullptr if there is none.
    //!
    //! The open tracked pass, if any, is ended first, so the returned buffer has no tracked pass in progress.
    //!
    //! @warning   The duty to submit or cancel the buffer is transferred to the caller, who must finish it
    //!            (SDL_SubmitGPUCommandBuffer or SDL_CancelGPUCommandBuffer) with the device kept alive: call getDevice
    //!            first and keep that GPUDevice until then, because release drops the share and may destroy the
    //!            device.
    SDL_GPUCommandBuffer *release() noexcept;

    //! Finishes the buffer held, if any, as by the destructor, leaving the GPUCommandBuffer empty.
    void reset() noexcept;

    //! Takes over a different command buffer, finishing the one held before, if any, as by the destructor.
    //!
    //! @param	device			The GPUDevice the buffer was acquired from
    //! @param	commandBuffer	The command buffer, which must not have acquired a swapchain texture. It may be
    //!							nullptr.
    //! @warning   The duty to submit or cancel the buffer is transferred. The device must be the device the buffer
    //!            came from.
    void reset(GPUDevice const &device, SDL_GPUCommandBuffer *commandBuffer) noexcept;

    //! Exchanges the command buffers of two GPUCommandBuffers.
    //!
    //! @param	other	The GPUCommandBuffer to exchange with
    void swap(GPUCommandBuffer &other) noexcept;

    //! Exchanges the command buffers of two GPUCommandBuffers. Found by argument-dependent lookup, so call it
    //! unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPUCommandBuffers to exchange
    friend void swap(GPUCommandBuffer &a, GPUCommandBuffer &b) noexcept { a.swap(b); }

    //! Returns true if a command buffer is held (it was acquired and hasn't been finished).
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! @name Finishing
    //! Each of these finishes the buffer: afterward, the GPUCommandBuffer holds no buffer, even on failure.
    //! @{

    //! Submits the buffer, so its commands run on the GPU. Its commands begin before those of any later submission.
    //!
    //! @return false on failure (for example, when no buffer is held); call SDL_GetError for the reason.
    bool submit();

    //! Submits the buffer, and returns a fence that is signaled when its commands have finished.
    //!
    //! @return The fence, or a GPUFence that owns nothing on failure; call SDL_GetError for the reason.
    [[nodiscard]] GPUFence submitAndAcquireFence();

    //! Cancels the buffer, so none of its commands run.
    //!
    //! @return false on failure (for example, when no buffer is held); call SDL_GetError for the reason.
    //! @warning    Don't cancel a buffer that acquired a swapchain texture; submit it.
    bool cancel();

    //! Ends the pass begun through Sdlx on this buffer that is still open, if any (a pass begun with a raw SDL call is
    //! unknown to it). The other functions call it themselves where SDL requires no open pass.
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
    [[nodiscard]] GPURenderPass beginRenderPass(SDL_GPUColorTargetInfo const *colorTargets, Uint32 count,
                                                SDL_GPUDepthStencilTargetInfo const *depthStencilTarget = nullptr)
    {
        return GPURenderPass(*this, colorTargets, count, depthStencilTarget);
    }

    //! Begins a copy pass (see the matching GPUCopyPass constructor).
    [[nodiscard]] GPUCopyPass beginCopyPass() { return GPUCopyPass(*this); }

    //! Begins a compute pass (see the matching GPUComputePass constructor).
    //!
    //! @param	storageTextures			The textures the pipelines write, or nullptr if there are none
    //! @param	storageTextureCount		The number of storage textures
    //! @param	storageBuffers			The buffers the pipelines write, or nullptr if there are none
    //! @param	storageBufferCount		The number of storage buffers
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
    void pushVertexUniformData(Uint32 slot, void const *data, Uint32 length)
    {
        SDL_PushGPUVertexUniformData(get(), slot, data, length);
    }

    //! Sets the data of one of the fragment shaders' uniform buffers, for the draws that follow in this buffer.
    //!
    //! @param	slot	The uniform buffer slot
    //! @param	data	The data. It is copied.
    //! @param	length	The length of the data in bytes
    void pushFragmentUniformData(Uint32 slot, void const *data, Uint32 length)
    {
        SDL_PushGPUFragmentUniformData(get(), slot, data, length);
    }

    //! Sets the data of one of the compute shaders' uniform buffers, for the dispatches that follow in this buffer.
    //!
    //! @param	slot	The uniform buffer slot
    //! @param	data	The data. It is copied.
    //! @param	length	The length of the data in bytes
    void pushComputeUniformData(Uint32 slot, void const *data, Uint32 length)
    {
        SDL_PushGPUComputeUniformData(get(), slot, data, length);
    }

    //! Copies a region of one texture to a region of another, scaling and converting it. Outside of any pass: the
    //! open tracked pass is ended first.
    //!
    //! @param	info	The source and destination regions, and how to filter, flip and load
    void blit(SDL_GPUBlitInfo const &info)
    {
        endPass();
        SDL_BlitGPUTexture(get(), &info);
    }

    //! Inserts a label, shown by graphics debuggers.
    //!
    //! @param	text	The label, in UTF-8
    void insertDebugLabel(char const *text) { SDL_InsertGPUDebugLabel(get(), text); }

    //! Begins a named group of commands, shown by graphics debuggers. Groups nest; end each with popDebugGroup.
    //!
    //! @param	name	The name, in UTF-8
    void pushDebugGroup(char const *name) { SDL_PushGPUDebugGroup(get(), name); }

    //! Ends the group begun by the last pushDebugGroup.
    void popDebugGroup() { SDL_PopGPUDebugGroup(get()); }

    //! @}

    //! @name Swapchain
    //! These acquire the texture to draw to for a window claimed by the device (see GPUDevice::claimWindow), as a
    //! borrowed GPUTexture that reads as empty once the buffer is finished. Once a texture is acquired, the buffer
    //! must be submitted, not cancelled; the destructor does that.
    //! @{

    //! Acquires the window's next swapchain texture, if one is available now. An open tracked pass is ended first.
    //!
    //! @param	window		The window, claimed by the buffer's device
    //! @param	texture		Receives a borrowed GPUTexture (owns is false; it never releases the texture, which
    //!						belongs to SDL) that reads as empty once this buffer is submitted, cancelled, released or
    //!						destroyed, or an empty one if none is available (not a failure: for example, the window is
    //!						minimized, or too many frames are in flight). Whatever it held before is released first.
    //! @param	width		Receives the width of the texture, or nullptr if it isn't needed
    //! @param	height		Receives the height of the texture, or nullptr if it isn't needed
    //! @return false on failure; call SDL_GetError for the reason. An empty texture isn't a failure.
    bool acquireSwapchainTexture(Window const &window, GPUTexture &texture, Uint32 *width = nullptr,
                                 Uint32 *height = nullptr);

    //! Acquires the window's next swapchain texture, waiting until one is available. An open tracked pass is ended
    //! first.
    //!
    //! @param	window		The window, claimed by the buffer's device
    //! @param	texture		Receives a borrowed GPUTexture (owns is false; it never releases the texture, which
    //!						belongs to SDL) that reads as empty once this buffer is submitted, cancelled, released or
    //!						destroyed, or an empty one if none is available (not a failure: for example, the window is
    //!						minimized). Whatever it held before is released first.
    //! @param	width		Receives the width of the texture, or nullptr if it isn't needed
    //! @param	height		Receives the height of the texture, or nullptr if it isn't needed
    //! @return false on failure; call SDL_GetError for the reason. An empty texture isn't a failure.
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

    GPUDevice device_;                              //!< The device the buffer was acquired from
    SDL_GPUCommandBuffer *commandBuffer_ = nullptr; //!< The command buffer to finish
    bool swapchainAcquired_ = false;                //!< True if a swapchain texture was acquired through this wrapper
    //! Shared with the tracked pass and the swapchain textures; created on first use
    std::shared_ptr<detail::GPUCommandBufferState> state_;
};

} // namespace Sdlx
