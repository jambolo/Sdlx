#include "GPUCommandBuffer.h"

#include "GPUCommandBufferState.h"

#include <new>
#include <utility>

namespace Sdlx
{

GPUCommandBuffer::GPUCommandBuffer(GPUDevice const &device)
    : commandBuffer_(SDL_AcquireGPUCommandBuffer(device.get()))
{
    if (commandBuffer_ != nullptr)
    {
        device_ = device;
    }
}

GPUCommandBuffer::GPUCommandBuffer(GPUDevice const &device, SDL_GPUCommandBuffer *commandBuffer) noexcept
{
    if (commandBuffer != nullptr && device.get() != nullptr)
    {
        device_ = device;
        commandBuffer_ = commandBuffer;
    }
}

GPUCommandBuffer::~GPUCommandBuffer()
{
    endPass();
    finish(get(), swapchainAcquired_);
    closeState();
}

GPUCommandBuffer::GPUCommandBuffer(GPUCommandBuffer &&other) noexcept
    : device_(std::move(other.device_)), commandBuffer_(std::exchange(other.commandBuffer_, nullptr)),
      swapchainAcquired_(std::exchange(other.swapchainAcquired_, false)), state_(std::move(other.state_))
{
}

GPUCommandBuffer &GPUCommandBuffer::operator=(GPUCommandBuffer &&other) noexcept
{
    if (this != &other)
    {
        GPUCommandBuffer moved(std::move(other));
        swap(moved);
    }
    return *this;
}

SDL_GPUCommandBuffer *GPUCommandBuffer::get() const noexcept
{
    return device_.get() != nullptr ? commandBuffer_ : nullptr;
}

// The buffer is invalid after SDL_SubmitGPUCommandBuffer, SDL_SubmitGPUCommandBufferAndAcquireFence or
// SDL_CancelGPUCommandBuffer, whether they succeed or not, so release forgets it first. The finishing functions keep a
// local copy of the device across the SDL call, since release drops this wrapper's share.
SDL_GPUCommandBuffer *GPUCommandBuffer::release() noexcept
{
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

void GPUCommandBuffer::reset(GPUDevice const &device, SDL_GPUCommandBuffer *commandBuffer) noexcept
{
    if (commandBuffer != commandBuffer_)
    {
        GPUCommandBuffer adopted(device, commandBuffer);
        swap(adopted);
    }
}

void GPUCommandBuffer::swap(GPUCommandBuffer &other) noexcept
{
    device_.swap(other.device_);
    std::swap(commandBuffer_, other.commandBuffer_);
    std::swap(swapchainAcquired_, other.swapchainAcquired_);
    state_.swap(other.state_);
}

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

bool GPUCommandBuffer::submit()
{
    GPUDevice device = device_;
    return SDL_SubmitGPUCommandBuffer(release());
}

GPUFence GPUCommandBuffer::submitAndAcquireFence()
{
    GPUDevice device = device_;
    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(release());
    return GPUFence(device, fence);
}

bool GPUCommandBuffer::cancel()
{
    GPUDevice device = device_;
    return SDL_CancelGPUCommandBuffer(release());
}

// SDL marks a buffer as having acquired a swapchain texture only when the texture isn't null, so this does too.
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
    bool const result = SDL_AcquireGPUSwapchainTexture(get(), window.get(), &raw, width, height);
    if (raw != nullptr)
    {
        swapchainAcquired_ = true;
        texture = GPUTexture(device_, raw, std::move(state));
    }
    return result;
}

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
