#pragma once

#include "GPUCopyPass.h"
#include "GPUDevice.h"
#include "GPUFence.h"
#include "GPURenderPass.h"
#include "GPUTexture.h"
#include "Window.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>

namespace Sdlx {

namespace detail {
struct GPUCommandBufferState;
} // namespace detail

//! A list of GPU commands that is recorded and then run on the GPU.
//!
//! A command buffer collects the work of a frame or a task: render passes (GPURenderPass) that draw, copy passes
//! (GPUCopyPass) that move data, blits, mipmap generation and uniform data. Acquire one from a GPUDevice
//! (GPUDevice::acquireCommandBuffer), record commands in it, then submit it so that they run on the GPU, or cancel it
//! so that none of them run. To draw to a window, acquire the window's swapchain texture with the buffer and render to
//! it; it is shown in the window when the buffer is submitted.
//!
//! Every acquired buffer must be submitted or cancelled exactly once. If the buffer is still unfinished when the
//! GPUCommandBuffer is destroyed, it is cancelled, so an early return discards the work recorded so far:
//!
//! @code{.cpp}
//! GPUCommandBuffer commands = device.acquireCommandBuffer();
//! {
//!     GPUCopyPass copy = commands.beginCopyPass();
//!     if (!copy.uploadToBuffer(staging, 0, vertices, 0, size, false)) {
//!         return false; // the buffer is cancelled: nothing runs
//!     }
//! }
//! if (!commands.submit()) {
//!     SDL_Log("Submitting failed: %s", SDL_GetError());
//! }
//! @endcode
//!
//! A buffer with which a swapchain texture was acquired can't be cancelled, so the destructor submits it instead.
//!
//! One pass at a time can be open in a buffer. The buffer ends its open pass before another pass begins, before blit,
//! a swapchain texture acquisition or GPUTexture::generateMipmaps, and before the buffer is submitted, cancelled,
//! released or destroyed. The GPURenderPass or GPUCopyPass of a pass ended that way becomes empty.
//!
//! A GPUCommandBuffer is move-only. It keeps a copy of its GPUDevice, so the device stays alive while the
//! GPUCommandBuffer holds a buffer.
//!
//! A GPUCommandBuffer becomes empty once its buffer is submitted, cancelled or released, when the device of a borrowed
//! GPUDevice it came from is destroyed, and after SDL_Quit: get returns nullptr and its functions fail. A
//! default-constructed or moved-from GPUCommandBuffer is empty too.
//!
//! Functions report failure with false or an empty object; call SDL_GetError for the reason.
//!
//! get returns the SDL_GPUCommandBuffer, for SDL functions that GPUCommandBuffer doesn't provide.
//!
//! @warning    The buffer ends only the passes begun through it. End a pass begun with an SDL function on the
//!             pointer from get, a GPURenderPass or GPUCopyPass made from a raw pass pointer, or a pass given up with
//!             release, yourself, before another pass begins on the buffer or the buffer is finished.
//! @warning    Use a GPUCommandBuffer only on the thread that acquired it.
//! @warning    The destructor submits instead of cancelling only if the swapchain texture was acquired with
//!             acquireSwapchainTexture or waitAndAcquireSwapchainTexture. If it was acquired with an SDL function on
//!             the pointer from get, submit the buffer explicitly.
//! @warning    Do not submit or cancel the pointer that get returns; use submit, cancel or release.
//! @see SDL_GPUCommandBuffer

class GPUCommandBuffer {
  public:
    //! Acquires a command buffer from a device.
    //!
    //! @see SDL_AcquireGPUCommandBuffer
    explicit GPUCommandBuffer(GPUDevice const &device);

    //! Takes over a command buffer that was acquired elsewhere.
    GPUCommandBuffer(GPUDevice const &device, SDL_GPUCommandBuffer *commandBuffer) noexcept;

    GPUCommandBuffer() noexcept = default;

    //! Destroys the GPUCommandBuffer.
    ~GPUCommandBuffer();

    GPUCommandBuffer(GPUCommandBuffer const &) = delete;
    //! Not allowed: a GPUCommandBuffer is move-only, because a buffer is finished exactly once.
    GPUCommandBuffer &operator=(GPUCommandBuffer const &) = delete;

    //! Moves a GPUCommandBuffer.
    GPUCommandBuffer(GPUCommandBuffer &&other) noexcept;

    //! Move-assigns a GPUCommandBuffer.
    GPUCommandBuffer &operator=(GPUCommandBuffer &&other) noexcept;

    //! Returns the command buffer.
    SDL_GPUCommandBuffer *get() const noexcept;

    //! Returns the GPUDevice the buffer was acquired from.
    //!
    //! The result is a copy of that GPUDevice, which shares its device. It is empty if the GPUCommandBuffer is empty.
    //!
    //! @return The GPUDevice, or an empty GPUDevice if the GPUCommandBuffer is empty.
    GPUDevice getDevice() const noexcept { return device_; }

    //! Gives up the command buffer without finishing it, and returns it.
    SDL_GPUCommandBuffer *release() noexcept;

    //! Finishes the command buffer and leaves the GPUCommandBuffer empty.
    void reset() noexcept;

    //! Replaces the command buffer with one that was acquired elsewhere.
    void reset(GPUDevice const &device, SDL_GPUCommandBuffer *commandBuffer) noexcept;

    //! Exchanges the contents of two GPUCommandBuffers.
    void swap(GPUCommandBuffer &other) noexcept;

    //! Exchanges the contents of two GPUCommandBuffers.
    //!
    //! The same as a.swap(b). It is found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param a,b The GPUCommandBuffers to exchange
    friend void swap(GPUCommandBuffer &a, GPUCommandBuffer &b) noexcept { a.swap(b); }

    //! Tests whether the GPUCommandBuffer holds a command buffer.
    //!
    //! A GPUCommandBuffer is empty if it was default-constructed or moved from, if acquiring failed, once its buffer is
    //! submitted, cancelled or released, after SDL_Quit, and if its GPUDevice is borrowed and the device has been
    //! destroyed.
    //!
    //! @return true if the GPUCommandBuffer holds a command buffer.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! @name Finishing
    //! submit, submitAndAcquireFence and cancel finish the buffer: afterward, the GPUCommandBuffer is empty, even on
    //! failure. Each ends the open pass first. endPass ends only the open pass.
    //! @{

    //! Submits the buffer, so that its commands run on the GPU.
    //!
    //! @see SDL_SubmitGPUCommandBuffer
    bool submit();

    //! Submits the buffer, and returns a fence that is signaled when its commands have finished.
    //!
    //! @see SDL_SubmitGPUCommandBufferAndAcquireFence
    [[nodiscard]] GPUFence submitAndAcquireFence();

    //! Cancels the buffer, so that none of its commands run.
    //!
    //! @see SDL_CancelGPUCommandBuffer
    bool cancel();

    //! Ends the buffer's open pass.
    //!
    //! @see SDL_EndGPURenderPass, SDL_EndGPUCopyPass
    void endPass() noexcept;

    //! @}

    //! @name Passes
    //! These begin a pass on the buffer. One pass at a time can be open, so beginning a pass ends the open one first,
    //! and its GPURenderPass or GPUCopyPass becomes empty. On failure they return an empty pass; call SDL_GetError for
    //! the reason.
    //! @{

    //! Begins a render pass, in which graphics pipelines draw to a set of targets.
    //!
    //! It does the same as the matching GPURenderPass constructor. The pass ends when the GPURenderPass is destroyed,
    //! or earlier, when the buffer begins another pass or is finished:
    //!
    //! @code{.cpp}
    //! GPUCopyPass upload = commands.beginCopyPass();
    //! upload.uploadToBuffer(staging, 0, vertices, 0, size, false);
    //! GPURenderPass pass = commands.beginRenderPass(&color, 1); // ends the copy pass: upload is empty now
    //! pass.bindGraphicsPipeline(pipeline);
    //! pass.bindVertexBuffer(0, vertices);
    //! pass.drawPrimitives(3);
    //! @endcode
    //!
    //! @param colorTargets The color targets, with their load and store operations, or nullptr if there are none
    //! @param count The number of color targets
    //! @param depthStencilTarget The depth-stencil target, or nullptr if there is none
    //! @return The pass, or an empty GPURenderPass on failure.
    //! @see SDL_BeginGPURenderPass
    [[nodiscard]] GPURenderPass beginRenderPass(SDL_GPUColorTargetInfo const *colorTargets, std::uint32_t count,
                                                SDL_GPUDepthStencilTargetInfo const *depthStencilTarget = nullptr) {
        return GPURenderPass(*this, colorTargets, count, depthStencilTarget);
    }

    //! Begins a copy pass, in which data moves between transfer buffers, buffers and textures.
    //!
    //! It does the same as the matching GPUCopyPass constructor. The pass ends when the GPUCopyPass is destroyed, or
    //! earlier, when the buffer begins another pass or is finished (see beginRenderPass for an example).
    //!
    //! @return The pass, or an empty GPUCopyPass on failure.
    //! @see SDL_BeginGPUCopyPass
    [[nodiscard]] GPUCopyPass beginCopyPass() { return GPUCopyPass(*this); }

    //! @}

    //! @name Commands
    //! These record commands outside of any pass, or set data used by the passes that follow.
    //! @{

    //! Sets the data of a vertex shader uniform buffer.
    //!
    //! The data is used by the draws that follow in this command buffer, in this pass and later ones, until it is set
    //! again. It can be set inside or outside a pass. The data must follow the std140 layout rules: for example,
    //! vec3 and vec4 members are aligned to 16 bytes.
    //!
    //! @param slot The uniform buffer slot
    //! @param data The data. It is copied, so the memory can be reused afterward.
    //! @param length The length of the data, in bytes
    //! @see SDL_PushGPUVertexUniformData
    void pushVertexUniformData(std::uint32_t slot, void const *data, std::uint32_t length) {
        SDL_PushGPUVertexUniformData(get(), slot, data, length);
    }

    //! Sets the data of a fragment shader uniform buffer.
    //!
    //! The data is used by the draws that follow in this command buffer, in this pass and later ones, until it is set
    //! again. It can be set inside or outside a pass. The data must follow the std140 layout rules: for example,
    //! vec3 and vec4 members are aligned to 16 bytes.
    //!
    //! @param slot The uniform buffer slot
    //! @param data The data. It is copied, so the memory can be reused afterward.
    //! @param length The length of the data, in bytes
    //! @see SDL_PushGPUFragmentUniformData
    void pushFragmentUniformData(std::uint32_t slot, void const *data, std::uint32_t length) {
        SDL_PushGPUFragmentUniformData(get(), slot, data, length);
    }

    //! Copies a region of one texture to a region of another, scaling and converting it.
    //!
    //! A blit is recorded outside any pass, so the buffer's open pass is ended first.
    //!
    //! @param info The source and destination regions, and how to filter, flip and load
    //! @see SDL_BlitGPUTexture
    void blit(SDL_GPUBlitInfo const &info) {
        endPass();
        SDL_BlitGPUTexture(get(), &info);
    }

    //! Inserts a label, shown by graphics debuggers.
    //!
    //! The label marks a point in the commands, to help find it when the frame is inspected in a graphics debugger.
    //!
    //! @param text The label, in UTF-8
    //! @see SDL_InsertGPUDebugLabel
    void insertDebugLabel(char const *text) { SDL_InsertGPUDebugLabel(get(), text); }

    //! Begins a named group of commands, shown by graphics debuggers.
    //!
    //! Groups nest; end each with popDebugGroup. A group begun inside a pass should end in the same pass, because some
    //! drivers limit it to the pass.
    //!
    //! @param name The name, in UTF-8
    //! @see SDL_PushGPUDebugGroup
    void pushDebugGroup(char const *name) { SDL_PushGPUDebugGroup(get(), name); }

    //! Ends the group begun by the last pushDebugGroup.
    //!
    //! Each pushDebugGroup needs a matching popDebugGroup.
    //!
    //! @see SDL_PopGPUDebugGroup
    void popDebugGroup() { SDL_PopGPUDebugGroup(get()); }

    //! @}

    //! @name Swapchain
    //! These acquire a window's swapchain texture: the texture to draw the window's next frame to, which is shown in
    //! the window when the buffer is submitted. The window must be claimed by the buffer's device (see
    //! GPUDevice::claimWindow). The GPUTexture they give does not own the texture, which belongs to the swapchain, and
    //! becomes empty once the buffer is submitted, cancelled, released or destroyed. A buffer with which a swapchain
    //! texture was acquired must be submitted, not cancelled; if it is unfinished when the GPUCommandBuffer is
    //! destroyed, it is submitted.
    //! @{

    //! Acquires a window's next swapchain texture, if one is available now.
    //!
    //! @see SDL_AcquireGPUSwapchainTexture
    bool acquireSwapchainTexture(Window const &window, GPUTexture &texture, std::uint32_t *width = nullptr,
                                 std::uint32_t *height = nullptr);

    //! Acquires a window's next swapchain texture, waiting until one is available.
    //!
    //! @see SDL_WaitAndAcquireGPUSwapchainTexture
    bool waitAndAcquireSwapchainTexture(Window const &window, GPUTexture &texture, std::uint32_t *width = nullptr,
                                        std::uint32_t *height = nullptr);

    //! @}

  private:
    friend class GPURenderPass;
    friend class GPUCopyPass;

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
