#include "GPUCommandBuffer.h"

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
    finish(get(), swapchainAcquired_);
}

GPUCommandBuffer::GPUCommandBuffer(GPUCommandBuffer &&other) noexcept
    : device_(std::move(other.device_)), commandBuffer_(std::exchange(other.commandBuffer_, nullptr)),
      swapchainAcquired_(std::exchange(other.swapchainAcquired_, false))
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
bool GPUCommandBuffer::acquireSwapchainTexture(Window const &window, SDL_GPUTexture *&texture,
                                               Uint32 *width /* = nullptr */, Uint32 *height /* = nullptr */)
{
    texture = nullptr;
    bool const result = SDL_AcquireGPUSwapchainTexture(get(), window.get(), &texture, width, height);
    swapchainAcquired_ = swapchainAcquired_ || texture != nullptr;
    return result;
}

bool GPUCommandBuffer::waitAndAcquireSwapchainTexture(Window const &window, SDL_GPUTexture *&texture,
                                                      Uint32 *width /* = nullptr */, Uint32 *height /* = nullptr */)
{
    texture = nullptr;
    bool const result = SDL_WaitAndAcquireGPUSwapchainTexture(get(), window.get(), &texture, width, height);
    swapchainAcquired_ = swapchainAcquired_ || texture != nullptr;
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
