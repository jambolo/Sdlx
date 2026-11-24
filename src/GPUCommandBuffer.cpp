#include "GPUCommandBuffer.h"

#include <utility>

namespace Sdlx
{

GPUCommandBuffer::GPUCommandBuffer(SDL_GPUDevice *device) : commandBuffer_(SDL_AcquireGPUCommandBuffer(device))
{
    if (commandBuffer_ != nullptr)
    {
        device_ = device;
    }
}

GPUCommandBuffer::GPUCommandBuffer(GPUCommandBuffer &&other) noexcept
    : device_(other.device_), commandBuffer_(other.commandBuffer_), swapchainAcquired_(other.swapchainAcquired_)
{
    other.device_ = nullptr;
    other.commandBuffer_ = nullptr;
    other.swapchainAcquired_ = false;
}

// Self-move leaves the buffer alone, since there is nothing to do.
GPUCommandBuffer &GPUCommandBuffer::operator=(GPUCommandBuffer &&other) noexcept
{
    if (this != &other)
    {
        SDL_GPUCommandBuffer *oldBuffer = commandBuffer_;
        bool const oldAcquired = swapchainAcquired_;
        device_ = other.device_;
        commandBuffer_ = other.commandBuffer_;
        swapchainAcquired_ = other.swapchainAcquired_;
        other.device_ = nullptr;
        other.commandBuffer_ = nullptr;
        other.swapchainAcquired_ = false;
        finish(oldBuffer, oldAcquired);
    }
    return *this;
}

SDL_GPUCommandBuffer *GPUCommandBuffer::release() noexcept
{
    SDL_GPUCommandBuffer *commandBuffer = commandBuffer_;
    device_ = nullptr;
    commandBuffer_ = nullptr;
    swapchainAcquired_ = false;
    return commandBuffer;
}

void GPUCommandBuffer::reset(SDL_GPUDevice *device /* = nullptr */,
                             SDL_GPUCommandBuffer *commandBuffer /* = nullptr */) noexcept
{
    if (commandBuffer != commandBuffer_)
    {
        SDL_GPUCommandBuffer *oldBuffer = commandBuffer_;
        bool const oldAcquired = swapchainAcquired_;
        device_ = commandBuffer != nullptr ? device : nullptr;
        commandBuffer_ = commandBuffer;
        swapchainAcquired_ = false;
        finish(oldBuffer, oldAcquired);
    }
}

void GPUCommandBuffer::swap(GPUCommandBuffer &other) noexcept
{
    std::swap(device_, other.device_);
    std::swap(commandBuffer_, other.commandBuffer_);
    std::swap(swapchainAcquired_, other.swapchainAcquired_);
}

// The buffer is invalid after SDL_SubmitGPUCommandBuffer, SDL_SubmitGPUCommandBufferAndAcquireFence or
// SDL_CancelGPUCommandBuffer, whether they succeed or not, so it is forgotten first.
bool GPUCommandBuffer::submit()
{
    return SDL_SubmitGPUCommandBuffer(release());
}

GPUFence GPUCommandBuffer::submitAndAcquireFence()
{
    SDL_GPUDevice *device = device_;
    return GPUFence(device, SDL_SubmitGPUCommandBufferAndAcquireFence(release()));
}

bool GPUCommandBuffer::cancel()
{
    return SDL_CancelGPUCommandBuffer(release());
}

// SDL marks a buffer as having acquired a swapchain texture only when the texture isn't null, so this does too.
bool GPUCommandBuffer::acquireSwapchainTexture(Window const &window, SDL_GPUTexture *&texture,
                                               Uint32 *width /* = nullptr */, Uint32 *height /* = nullptr */)
{
    texture = nullptr;
    bool const result = SDL_AcquireGPUSwapchainTexture(commandBuffer_, window.get(), &texture, width, height);
    swapchainAcquired_ = swapchainAcquired_ || texture != nullptr;
    return result;
}

bool GPUCommandBuffer::waitAndAcquireSwapchainTexture(Window const &window, SDL_GPUTexture *&texture,
                                                      Uint32 *width /* = nullptr */, Uint32 *height /* = nullptr */)
{
    texture = nullptr;
    bool const result = SDL_WaitAndAcquireGPUSwapchainTexture(commandBuffer_, window.get(), &texture, width, height);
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
