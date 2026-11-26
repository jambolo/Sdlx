#include "GPUFence.h"

#include <utility>

namespace Sdlx
{

GPUFence::GPUFence(GPUDevice const &device, SDL_GPUFence *fence) noexcept
{
    if (fence != nullptr && device.get() != nullptr)
    {
        device_ = device;
        fence_ = fence;
    }
}

GPUFence::~GPUFence()
{
    if (SDL_GPUFence *fence = get())
    {
        SDL_ReleaseGPUFence(device_.get(), fence);
    }
}

GPUFence::GPUFence(GPUFence &&other) noexcept
    : device_(std::move(other.device_)), fence_(std::exchange(other.fence_, nullptr))
{
}

GPUFence &GPUFence::operator=(GPUFence &&other) noexcept
{
    if (this != &other)
    {
        GPUFence moved(std::move(other));
        swap(moved);
    }
    return *this;
}

SDL_GPUFence *GPUFence::get() const noexcept
{
    return device_.get() != nullptr ? fence_ : nullptr;
}

GPUDevice GPUFence::getDevice() const noexcept
{
    return device_;
}

SDL_GPUFence *GPUFence::release() noexcept
{
    SDL_GPUFence *result = get();
    fence_ = nullptr;
    device_.reset();
    return result;
}

void GPUFence::reset() noexcept
{
    GPUFence empty;
    swap(empty);
}

void GPUFence::reset(GPUDevice const &device, SDL_GPUFence *fence) noexcept
{
    if (fence != fence_)
    {
        GPUFence adopted(device, fence);
        swap(adopted);
    }
}

void GPUFence::swap(GPUFence &other) noexcept
{
    device_.swap(other.device_);
    std::swap(fence_, other.fence_);
}

bool GPUFence::query() const
{
    SDL_GPUFence *fence = get();
    return fence != nullptr && SDL_QueryGPUFence(device_.get(), fence);
}

// SDL_WaitForGPUFences checks the device and the array, but not the fences in it, so a missing fence is reported here.
bool GPUFence::wait() const
{
    SDL_GPUFence *fence = get();
    if (fence == nullptr)
    {
        return SDL_InvalidParamError("fence");
    }
    SDL_GPUFence *const fences[] = {fence};
    return SDL_WaitForGPUFences(device_.get(), true, fences, 1);
}

} // namespace Sdlx
