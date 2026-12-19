#include "GPUCommandBuffer.h"

#include "GPUCommandBufferState.h"

#include <cstdint>
#include <new>
#include <utility>

namespace Sdlx {

//! @details The same as GPUDevice::acquireCommandBuffer. Record commands in the buffer, then finish it with submit,
//! submitAndAcquireFence or cancel; if it is unfinished when the GPUCommandBuffer is destroyed, it is cancelled, or
//! submitted if a swapchain texture was acquired with it. Several buffers can be acquired and recorded at once.
//!
//! On failure (for example, when the GPUDevice is empty), the GPUCommandBuffer is empty; call SDL_GetError for the
//! reason.
//!
//! @param device The GPUDevice the buffer's work runs on
//! @note   Use the buffer, and submit or cancel it, on the thread that acquired it.
GPUCommandBuffer::GPUCommandBuffer(GPUDevice const &device)
    : commandBuffer_(SDL_AcquireGPUCommandBuffer(device.get())) {
    if (commandBuffer_ != nullptr) {
        device_ = device;
    }
}

//! @details Use it for a buffer acquired with SDL_AcquireGPUCommandBuffer. The GPUCommandBuffer then finishes the
//! buffer as one it acquired itself: submit, submitAndAcquireFence or cancel finish it, and the destructor cancels it
//! if it is unfinished.
//!
//! If the device is empty or the buffer is nullptr, the GPUCommandBuffer is empty, and a buffer that was given is left
//! for the caller to finish.
//!
//! @param device The GPUDevice the buffer was acquired from, which submitAndAcquireFence needs
//! @param commandBuffer The command buffer, which must not have acquired a swapchain texture. It may be nullptr.
//! @warning   The duty to submit or cancel the buffer is transferred. Do not call SDL_SubmitGPUCommandBuffer or
//!            SDL_CancelGPUCommandBuffer on it afterward.
//! @warning   The device must be the device the buffer came from.
GPUCommandBuffer::GPUCommandBuffer(GPUDevice const &device, SDL_GPUCommandBuffer *commandBuffer) noexcept {
    if (commandBuffer != nullptr && device.get() != nullptr) {
        device_ = device;
        commandBuffer_ = commandBuffer;
    }
}

//! @details If the buffer is unfinished, its open pass is ended and the buffer is cancelled, so none of its commands
//! run, or submitted if a swapchain texture was acquired with it. An empty GPUCommandBuffer does nothing.
//!
//! @see SDL_CancelGPUCommandBuffer, SDL_SubmitGPUCommandBuffer
GPUCommandBuffer::~GPUCommandBuffer() {
    endPass();
    finish(get(), swapchainAcquired_);
    closeState();
}

//! @details The new GPUCommandBuffer takes over the command buffer of other, and other is left empty. The buffer's open
//! pass and its swapchain texture stay valid.
//!
//! @param other The GPUCommandBuffer to move from
GPUCommandBuffer::GPUCommandBuffer(GPUCommandBuffer &&other) noexcept
    : device_(std::move(other.device_)), commandBuffer_(std::exchange(other.commandBuffer_, nullptr)),
      swapchainAcquired_(std::exchange(other.swapchainAcquired_, false)), state_(std::move(other.state_)) {}

//! @details The buffer this GPUCommandBuffer held before, if any, is finished as the destructor does. Then this
//! GPUCommandBuffer takes over the command buffer of other, and other is left empty.
//!
//! @param other The GPUCommandBuffer to move from
//! @return This GPUCommandBuffer.
GPUCommandBuffer &GPUCommandBuffer::operator=(GPUCommandBuffer &&other) noexcept {
    if (this != &other) {
        GPUCommandBuffer moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @details Use the pointer with SDL functions that GPUCommandBuffer doesn't provide. It is nullptr for an empty
//! GPUCommandBuffer (see operator bool).
//!
//! @return The command buffer, or nullptr if the GPUCommandBuffer is empty.
//! @note   Do not submit or cancel the returned pointer; use submit, cancel or release.
SDL_GPUCommandBuffer *GPUCommandBuffer::get() const noexcept {
    return device_.get() != nullptr ? commandBuffer_ : nullptr;
}

//! @details The buffer's open pass is ended first, so the returned buffer has no pass open. The GPUCommandBuffer is
//! left empty, and a swapchain texture acquired with it becomes empty. The caller must then finish the buffer with
//! SDL_SubmitGPUCommandBuffer, SDL_SubmitGPUCommandBufferAndAcquireFence or SDL_CancelGPUCommandBuffer; a buffer with
//! which a swapchain texture was acquired must be submitted.
//!
//! @return The command buffer, or nullptr if the GPUCommandBuffer is empty.
//! @warning   The GPUCommandBuffer no longer keeps the device alive, and the buffer must be finished while the device
//!            exists: call getDevice first, and keep that GPUDevice until the buffer is finished.
SDL_GPUCommandBuffer *GPUCommandBuffer::release() noexcept {
    // The buffer is invalid after SDL_SubmitGPUCommandBuffer, SDL_SubmitGPUCommandBufferAndAcquireFence or
    // SDL_CancelGPUCommandBuffer, whether they succeed or not, so release forgets it first. The finishing functions
    // keep a local copy of the device across the SDL call, since release drops this object's share.
    endPass();
    closeState();
    SDL_GPUCommandBuffer *result = get();
    commandBuffer_ = nullptr;
    swapchainAcquired_ = false;
    device_.reset();
    return result;
}

//! @details It does what the destructor does: the buffer, if it is unfinished, is cancelled, or submitted if a
//! swapchain texture was acquired with it.
//!
//! @see SDL_CancelGPUCommandBuffer, SDL_SubmitGPUCommandBuffer
void GPUCommandBuffer::reset() noexcept {
    GPUCommandBuffer empty;
    swap(empty);
}

//! @details The buffer held before, if any, is finished as the destructor does, and the new one is handled as by the
//! constructor that takes an SDL_GPUCommandBuffer. Resetting to the buffer already held does nothing.
//!
//! @param device The GPUDevice the buffer was acquired from
//! @param commandBuffer The command buffer, which must not have acquired a swapchain texture. It may be nullptr,
//!                      which leaves the GPUCommandBuffer empty.
//! @warning   The duty to submit or cancel the buffer is transferred. Do not call SDL_SubmitGPUCommandBuffer or
//!            SDL_CancelGPUCommandBuffer on it afterward.
//! @warning   The device must be the device the buffer came from.
//! @see SDL_CancelGPUCommandBuffer, SDL_SubmitGPUCommandBuffer
void GPUCommandBuffer::reset(GPUDevice const &device, SDL_GPUCommandBuffer *commandBuffer) noexcept {
    if (commandBuffer != commandBuffer_) {
        GPUCommandBuffer adopted(device, commandBuffer);
        swap(adopted);
    }
}

//! @details Each GPUCommandBuffer ends up with the command buffer of the other, together with its open pass and its
//! swapchain texture.
//!
//! @param other The GPUCommandBuffer to exchange with
void GPUCommandBuffer::swap(GPUCommandBuffer &other) noexcept {
    device_.swap(other.device_);
    std::swap(commandBuffer_, other.commandBuffer_);
    std::swap(swapchainAcquired_, other.swapchainAcquired_);
    state_.swap(other.state_);
}

//! @details The open pass is the last one begun through this buffer (beginRenderPass, beginCopyPass or the
//! GPURenderPass and GPUCopyPass constructors), if it has not ended. Its GPURenderPass or GPUCopyPass becomes empty.
//! It does nothing if no pass is open.
//!
//! The functions that must record outside a pass, and those that finish the buffer, call it themselves, so it is
//! needed only to end a pass sooner. A pass begun with an SDL function on the pointer from get is not ended.
void GPUCommandBuffer::endPass() noexcept {
    if (state_ == nullptr || state_->openToken == 0) {
        return;
    }
    if (get() != nullptr) {
        if (state_->renderPass != nullptr) {
            SDL_EndGPURenderPass(state_->renderPass);
        } else if (state_->copyPass != nullptr) {
            SDL_EndGPUCopyPass(state_->copyPass);
        }
    }
    state_->openToken = 0;
    state_->renderPass = nullptr;
    state_->copyPass = nullptr;
}

std::shared_ptr<detail::GPUCommandBufferState> GPUCommandBuffer::track() noexcept {
    if (get() == nullptr) {
        return nullptr;
    }
    if (state_ == nullptr) {
        try {
            auto state = std::make_shared<detail::GPUCommandBufferState>();
            state->device = device_;
            state_ = std::move(state);
        } catch (std::bad_alloc const &) {
            SDL_OutOfMemory();
            return nullptr;
        }
    }
    return state_;
}

void GPUCommandBuffer::closeState() noexcept {
    if (state_ != nullptr) {
        state_->pending = false;
        state_.reset();
    }
}

//! @details The buffer's open pass is ended first. The commands run in the background: the call does not wait for
//! them, and they begin before those of any buffer submitted later. A swapchain texture acquired with the buffer is
//! shown in its window. To learn when the commands have finished, use submitAndAcquireFence instead.
//!
//! Afterward, the GPUCommandBuffer is empty, even on failure, and a swapchain texture acquired with it becomes empty.
//!
//! @return true on success, false on failure (for example, when the GPUCommandBuffer is empty); call SDL_GetError for
//! the reason.
bool GPUCommandBuffer::submit() {
    GPUDevice device = device_;
    return SDL_SubmitGPUCommandBuffer(release());
}

//! @details It submits the buffer as submit does. The fence it returns is signaled once the buffer's commands have
//! finished on the GPU: test it with GPUFence::query, or wait for it with GPUFence::wait or GPUDevice::waitForFences.
//! The GPUFence releases the fence when it is destroyed.
//!
//! Afterward, the GPUCommandBuffer is empty, even on failure, and a swapchain texture acquired with it becomes empty.
//!
//! @return The fence, or an empty GPUFence on failure (for example, when the GPUCommandBuffer is empty); call
//! SDL_GetError for the reason.
GPUFence GPUCommandBuffer::submitAndAcquireFence() {
    GPUDevice device = device_;
    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(release());
    return GPUFence(device, fence);
}

//! @details The buffer's open pass is ended first, and none of the buffer's commands run. Afterward, the
//! GPUCommandBuffer is empty, even on failure.
//!
//! @return true on success, false on failure (for example, when the GPUCommandBuffer is empty); call SDL_GetError for
//! the reason.
//! @warning    Don't cancel a buffer with which a swapchain texture was acquired; submit it.
bool GPUCommandBuffer::cancel() {
    GPUDevice device = device_;
    return SDL_CancelGPUCommandBuffer(release());
}

//! @details It does not wait. When no texture is available now, for example because the window is minimized or the
//! allowed number of frames is in flight (see GPUDevice::setAllowedFramesInFlight), it gives an empty GPUTexture and
//! returns true. Then skip drawing to the window for this frame. waitAndAcquireSwapchainTexture waits instead, which
//! suits most applications; acquiring without waiting can make command buffers pile up while the GPU catches up.
//!
//! The buffer's open pass is ended first. Once a texture is acquired, the buffer must be submitted, not cancelled; if
//! it is unfinished when the GPUCommandBuffer is destroyed, it is submitted. The texture belongs to the window's
//! swapchain and can only be written: draw to it, but do not sample or read it.
//!
//! @param window The window, claimed by the buffer's device (see GPUDevice::claimWindow)
//! @param texture Receives the texture, as a GPUTexture that does not own it (owns returns false) and becomes
//!                empty once this buffer is submitted, cancelled, released or destroyed. It receives an empty
//!                GPUTexture if no texture is available. Whatever it held before is reset first (see
//!                GPUTexture::reset).
//! @param width Receives the width of the texture, in pixels, or nullptr if it isn't needed
//! @param height Receives the height of the texture, in pixels, or nullptr if it isn't needed
//! @return true on success, false on failure; call SDL_GetError for the reason. An empty texture isn't a failure.
//! @note   Call this on the thread that created the window.
bool GPUCommandBuffer::acquireSwapchainTexture(Window const &window, GPUTexture &texture,
                                               std::uint32_t *width /* = nullptr */,
                                               std::uint32_t *height /* = nullptr */) {
    texture.reset();
    endPass();
    std::shared_ptr<detail::GPUCommandBufferState> state = track();
    if (get() != nullptr && state == nullptr) {
        return false;
    }
    SDL_GPUTexture *raw = nullptr;
    // SDL marks a buffer as having acquired a swapchain texture only when the texture isn't null, so this does too.
    bool const result = SDL_AcquireGPUSwapchainTexture(get(), window.get(), &raw, width, height);
    if (raw != nullptr) {
        swapchainAcquired_ = true;
        texture = GPUTexture(device_, raw, std::move(state));
    }
    return result;
}

//! @details It blocks the calling thread until a texture is available, for example until fewer than the allowed number
//! of frames are in flight (see GPUDevice::setAllowedFramesInFlight). It can still give an empty GPUTexture and return
//! true, for example when the window is minimized; then skip drawing to the window for this frame.
//!
//! The buffer's open pass is ended first. Once a texture is acquired, the buffer must be submitted, not cancelled; if
//! it is unfinished when the GPUCommandBuffer is destroyed, it is submitted. The texture belongs to the window's
//! swapchain and can only be written: draw to it, but do not sample or read it. It is valid only until the buffer is
//! finished:
//!
//! @code{.cpp}
//! GPUCommandBuffer commands = device.acquireCommandBuffer();
//! GPUTexture target;
//! if (commands.waitAndAcquireSwapchainTexture(window, target) && target) {
//!     SDL_GPUColorTargetInfo color{};
//!     color.texture = target.get();
//!     color.load_op = SDL_GPU_LOADOP_CLEAR;
//!     color.store_op = SDL_GPU_STOREOP_STORE;
//!     GPURenderPass pass = commands.beginRenderPass(&color, 1);
//!     // ... draw ...
//! }
//! commands.submit(); // shows the frame; target is empty from here on
//! @endcode
//!
//! @param window The window, claimed by the buffer's device (see GPUDevice::claimWindow)
//! @param texture Receives the texture, as a GPUTexture that does not own it (owns returns false) and becomes
//!                empty once this buffer is submitted, cancelled, released or destroyed. It receives an empty
//!                GPUTexture if no texture is available. Whatever it held before is reset first (see
//!                GPUTexture::reset).
//! @param width Receives the width of the texture, in pixels, or nullptr if it isn't needed
//! @param height Receives the height of the texture, in pixels, or nullptr if it isn't needed
//! @return true on success, false on failure; call SDL_GetError for the reason. An empty texture isn't a failure.
//! @note   Call this on the thread that created the window.
bool GPUCommandBuffer::waitAndAcquireSwapchainTexture(Window const &window, GPUTexture &texture,
                                                      std::uint32_t *width /* = nullptr */,
                                                      std::uint32_t *height /* = nullptr */) {
    texture.reset();
    endPass();
    std::shared_ptr<detail::GPUCommandBufferState> state = track();
    if (get() != nullptr && state == nullptr) {
        return false;
    }
    SDL_GPUTexture *raw = nullptr;
    bool const result = SDL_WaitAndAcquireGPUSwapchainTexture(get(), window.get(), &raw, width, height);
    if (raw != nullptr) {
        swapchainAcquired_ = true;
        texture = GPUTexture(device_, raw, std::move(state));
    }
    return result;
}

void GPUCommandBuffer::finish(SDL_GPUCommandBuffer *commandBuffer, bool swapchainAcquired) noexcept {
    if (commandBuffer != nullptr) {
        if (swapchainAcquired) {
            SDL_SubmitGPUCommandBuffer(commandBuffer);
        } else {
            SDL_CancelGPUCommandBuffer(commandBuffer);
        }
    }
}

} // namespace Sdlx
