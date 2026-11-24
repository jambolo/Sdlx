#include "GPUDevice.h"

#include <utility>

namespace Sdlx
{

// Self-move leaves the device alone: release returns the owned device, and reset does nothing when given the device
// it already holds.
GPUDevice &GPUDevice::operator=(GPUDevice &&other) noexcept
{
    reset(other.release());
    return *this;
}

SDL_GPUDevice *GPUDevice::release() noexcept
{
    SDL_GPUDevice *device = device_;
    device_ = nullptr;
    return device;
}

void GPUDevice::reset(SDL_GPUDevice *device /* = nullptr */) noexcept
{
    if (device != device_)
    {
        SDL_GPUDevice *old = device_;
        device_ = device;
        destroy(old);
    }
}

void GPUDevice::swap(GPUDevice &other) noexcept
{
    std::swap(device_, other.device_);
}

void GPUDevice::destroy(SDL_GPUDevice *device) noexcept
{
    if (device != nullptr)
    {
        SDL_DestroyGPUDevice(device);
    }
}

} // namespace Sdlx
