#include "GPUCommandBuffer.h"

#include "GPUCommandBufferState.h"

#include <new>
#include <utility>

namespace Sdlx
{

//! @details On failure, the GPUCommandBuffer holds no buffer; call SDL_GetError for the reason.
//!
//! @param	device	The GPUDevice the buffer's work runs on (see also GPUDevice::acquireCommandBuffer)
GPUCommandBuffer::GPUCommandBuffer(GPUDevice const &device)
    : commandBuffer_(SDL_AcquireGPUCommandBuffer(device.get()))
{
    if (commandBuffer_ != nullptr)
    {
        device_ = device;
    }
}

//! @param	device			The GPUDevice the buffer was acquired from, which submitAndAcquireFence needs. If it
//!							is empty, the GPUCommandBuffer is empty.
//! @param	commandBuffer	The command buffer, which must not have acquired a swapchain texture. It may be
//!							nullptr.
//! @warning   The duty to submit or cancel the buffer is transferred. The device must be the device the buffer
//!            came from.
GPUCommandBuffer::GPUCommandBuffer(GPUDevice const &device, SDL_GPUCommandBuffer *commandBuffer) noexcept
{
    if (commandBuffer != nullptr && device.get() != nullptr)
    {
        device_ = device;
        commandBuffer_ = commandBuffer;
    }
}

//! @details The open tracked pass, if any, is ended first. Then the buffer is cancelled, or submitted if a swapchain
//! texture was acquired through this GPUCommandBuffer.
//! @see SDL_CancelGPUCommandBuffer, SDL_SubmitGPUCommandBuffer
GPUCommandBuffer::~GPUCommandBuffer()
{
    endPass();
    finish(get(), swapchainAcquired_);
    closeState();
}

//! @param	other	The GPUCommandBuffer to take the buffer from; it is left empty
GPUCommandBuffer::GPUCommandBuffer(GPUCommandBuffer &&other) noexcept
    : device_(std::move(other.device_)), commandBuffer_(std::exchange(other.commandBuffer_, nullptr)),
      swapchainAcquired_(std::exchange(other.swapchainAcquired_, false)), state_(std::move(other.state_))
{
}

//! @details The buffer held before, if any, is finished as by the destructor.
//!
//! @param	other	The GPUCommandBuffer to take the buffer from; it is left empty
//! @return This GPUCommandBuffer.
GPUCommandBuffer &GPUCommandBuffer::operator=(GPUCommandBuffer &&other) noexcept
{
    if (this != &other)
    {
        GPUCommandBuffer moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @note   The returned pointer is borrowed. Do not submit or cancel it.
//! @return The command buffer, or nullptr.
SDL_GPUCommandBuffer *GPUCommandBuffer::get() const noexcept
{
    return device_.get() != nullptr ? commandBuffer_ : nullptr;
}

//! @details The open tracked pass, if any, is ended first, so the returned buffer has no tracked pass in progress.
//!
//! @return The command buffer, or nullptr if there is none.
//! @warning   The duty to submit or cancel the buffer is transferred to the caller, who must finish it
//!            (SDL_SubmitGPUCommandBuffer or SDL_CancelGPUCommandBuffer) with the device kept alive: call getDevice
//!            first and keep that GPUDevice until then, because release drops the share and may destroy the
//!            device.
SDL_GPUCommandBuffer *GPUCommandBuffer::release() noexcept
{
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

void GPUCommandBuffer::reset() noexcept
{
    GPUCommandBuffer empty;
    swap(empty);
}

//! @param	device			The GPUDevice the buffer was acquired from
//! @param	commandBuffer	The command buffer, which must not have acquired a swapchain texture. It may be
//!							nullptr.
//! @warning   The duty to submit or cancel the buffer is transferred. The device must be the device the buffer
//!            came from.
void GPUCommandBuffer::reset(GPUDevice const &device, SDL_GPUCommandBuffer *commandBuffer) noexcept
{
    if (commandBuffer != commandBuffer_)
    {
        GPUCommandBuffer adopted(device, commandBuffer);
        swap(adopted);
    }
}

//! @param	other	The GPUCommandBuffer to exchange with
void GPUCommandBuffer::swap(GPUCommandBuffer &other) noexcept
{
    device_.swap(other.device_);
    std::swap(commandBuffer_, other.commandBuffer_);
    std::swap(swapchainAcquired_, other.swapchainAcquired_);
    state_.swap(other.state_);
}

//! @details A pass begun with a raw SDL call is unknown to the buffer. The other functions that must run outside a pass
//! call this themselves.
void GPUCommandBuffer::endPass() noexcept
{
    if (state_ == nullptr || state_->openToken == 0)
    {
        return;
    }
    if (get() != nullptr)
    {
        if (state_->renderPass != nullptr)
        {
            SDL_EndGPURenderPass(state_->renderPass);
        }
        else if (state_->copyPass != nullptr)
        {
            SDL_EndGPUCopyPass(state_->copyPass);
        }
        else if (state_->computePass != nullptr)
        {
            SDL_EndGPUComputePass(state_->computePass);
        }
    }
    state_->openToken = 0;
    state_->renderPass = nullptr;
    state_->copyPass = nullptr;
    state_->computePass = nullptr;
}

std::shared_ptr<detail::GPUCommandBufferState> GPUCommandBuffer::track() noexcept
{
    if (get() == nullptr)
    {
        return nullptr;
    }
    if (state_ == nullptr)
    {
        try
        {
            auto state = std::make_shared<detail::GPUCommandBufferState>();
            state->device = device_;
            state_ = std::move(state);
        }
        catch (std::bad_alloc const &)
        {
            SDL_OutOfMemory();
            return nullptr;
        }
    }
    return state_;
}

void GPUCommandBuffer::closeState() noexcept
{
    if (state_ != nullptr)
    {
        state_->pending = false;
        state_.reset();
    }
}

//! @details Its commands begin before those of any later submission. Afterward, the GPUCommandBuffer holds no buffer,
//! even on failure.
//!
//! @return false on failure (for example, when no buffer is held); call SDL_GetError for the reason.
bool GPUCommandBuffer::submit()
{
    GPUDevice device = device_;
    return SDL_SubmitGPUCommandBuffer(release());
}

//! @details Afterward, the GPUCommandBuffer holds no buffer, even on failure.
//!
//! @return The fence, or a GPUFence that owns nothing on failure; call SDL_GetError for the reason.
GPUFence GPUCommandBuffer::submitAndAcquireFence()
{
    GPUDevice device = device_;
    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(release());
    return GPUFence(device, fence);
}

//! @details Afterward, the GPUCommandBuffer holds no buffer, even on failure.
//!
//! @return false on failure (for example, when no buffer is held); call SDL_GetError for the reason.
//! @warning    Don't cancel a buffer that acquired a swapchain texture; submit it.
bool GPUCommandBuffer::cancel()
{
    GPUDevice device = device_;
    return SDL_CancelGPUCommandBuffer(release());
}

//! @details An open tracked pass is ended first. Once a texture is acquired, the buffer must be submitted, not
//! cancelled; the destructor does that.
//!
//! @param	window		The window, claimed by the buffer's device (see GPUDevice::claimWindow)
//! @param	texture		Receives a borrowed GPUTexture (owns is false; it never releases the texture, which belongs to
//!						the swapchain) that reads as empty once this buffer is submitted, cancelled, released or
//!						destroyed, or an empty one if none is available (not a failure: for example, the window is
//!						minimized, or too many frames are in flight). Whatever it held before is released first.
//! @param	width		Receives the width of the texture, or nullptr if it isn't needed
//! @param	height		Receives the height of the texture, or nullptr if it isn't needed
//! @return false on failure; call SDL_GetError for the reason. An empty texture isn't a failure.
bool GPUCommandBuffer::acquireSwapchainTexture(Window const &window, GPUTexture &texture,
                                               Uint32 *width /* = nullptr */, Uint32 *height /* = nullptr */)
{
    texture.reset();
    endPass();
    std::shared_ptr<detail::GPUCommandBufferState> state = track();
    if (get() != nullptr && state == nullptr)
    {
        return false;
    }
    SDL_GPUTexture *raw = nullptr;
    // SDL marks a buffer as having acquired a swapchain texture only when the texture isn't null, so this does too.
    bool const result = SDL_AcquireGPUSwapchainTexture(get(), window.get(), &raw, width, height);
    if (raw != nullptr)
    {
        swapchainAcquired_ = true;
        texture = GPUTexture(device_, raw, std::move(state));
    }
    return result;
}

//! @details An open tracked pass is ended first. Once a texture is acquired, the buffer must be submitted, not
//! cancelled; the destructor does that.
//!
//! @param	window		The window, claimed by the buffer's device (see GPUDevice::claimWindow)
//! @param	texture		Receives a borrowed GPUTexture (owns is false; it never releases the texture, which belongs to
//!						the swapchain) that reads as empty once this buffer is submitted, cancelled, released or
//!						destroyed, or an empty one if none is available (not a failure: for example, the window is
//!						minimized). Whatever it held before is released first.
//! @param	width		Receives the width of the texture, or nullptr if it isn't needed
//! @param	height		Receives the height of the texture, or nullptr if it isn't needed
//! @return false on failure; call SDL_GetError for the reason. An empty texture isn't a failure.
bool GPUCommandBuffer::waitAndAcquireSwapchainTexture(Window const &window, GPUTexture &texture,
                                                      Uint32 *width /* = nullptr */, Uint32 *height /* = nullptr */)
{
    texture.reset();
    endPass();
    std::shared_ptr<detail::GPUCommandBufferState> state = track();
    if (get() != nullptr && state == nullptr)
    {
        return false;
    }
    SDL_GPUTexture *raw = nullptr;
    bool const result = SDL_WaitAndAcquireGPUSwapchainTexture(get(), window.get(), &raw, width, height);
    if (raw != nullptr)
    {
        swapchainAcquired_ = true;
        texture = GPUTexture(device_, raw, std::move(state));
    }
    return result;
}

void GPUCommandBuffer::finish(SDL_GPUCommandBuffer *commandBuffer, bool swapchainAcquired) noexcept
{
    if (commandBuffer != nullptr)
    {
        if (swapchainAcquired)
        {
            SDL_SubmitGPUCommandBuffer(commandBuffer);
        }
        else
        {
            SDL_CancelGPUCommandBuffer(commandBuffer);
        }
    }
}

} // namespace Sdlx
