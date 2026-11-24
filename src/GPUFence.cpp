#include "GPUFence.h"

#include <utility>

namespace Sdlx
{

GPUFence::GPUFence(GPUFence &&other) noexcept : device_(other.device_), fence_(other.fence_)
{
    other.device_ = nullptr;
    other.fence_ = nullptr;
}

// Self-move leaves the fence alone: reset does nothing when given the fence it already holds.
GPUFence &GPUFence::operator=(GPUFence &&other) noexcept
{
    if (this != &other)
    {
        SDL_GPUDevice *device = other.device_;
        SDL_GPUFence *fence = other.release();
        reset(device, fence);
    }
    return *this;
}

SDL_GPUFence *GPUFence::release() noexcept
{
    SDL_GPUFence *fence = fence_;
    device_ = nullptr;
    fence_ = nullptr;
    return fence;
}

void GPUFence::reset(SDL_GPUDevice *device /* = nullptr */, SDL_GPUFence *fence /* = nullptr */) noexcept
{
    if (fence != fence_)
    {
        SDL_GPUDevice *oldDevice = device_;
        SDL_GPUFence *oldFence = fence_;
        device_ = fence != nullptr ? device : nullptr;
        fence_ = fence;
        destroy(oldDevice, oldFence);
    }
}

void GPUFence::swap(GPUFence &other) noexcept
{
    std::swap(device_, other.device_);
    std::swap(fence_, other.fence_);
}

// SDL_WaitForGPUFences checks the device and the array, but not the fences in it, so a missing fence is reported here.
bool GPUFence::wait() const
{
    if (fence_ == nullptr)
    {
        return SDL_InvalidParamError("fence");
    }
    SDL_GPUFence *const fences[] = {fence_};
    return SDL_WaitForGPUFences(device_, true, fences, 1);
}

void GPUFence::destroy(SDL_GPUDevice *device, SDL_GPUFence *fence) noexcept
{
    if (fence != nullptr)
    {
        SDL_ReleaseGPUFence(device, fence);
    }
}

} // namespace Sdlx
