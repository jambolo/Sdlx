#include "GPUFence.h"

#include <utility>

namespace Sdlx
{

//! @param	device	The GPUDevice that created the fence. If it is empty, the GPUFence is empty.
//! @param	fence	The fence to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUFence. The device must be the device the fence
//!            came from.
GPUFence::GPUFence(GPUDevice const &device, SDL_GPUFence *fence) noexcept
{
    if (fence != nullptr && device.get() != nullptr)
    {
        device_ = device;
        fence_ = fence;
    }
}

//! @details Wraps SDL_ReleaseGPUFence.
GPUFence::~GPUFence()
{
    if (SDL_GPUFence *fence = get())
    {
        SDL_ReleaseGPUFence(device_.get(), fence);
    }
}

//! @param	other	The GPUFence to take the fence from
GPUFence::GPUFence(GPUFence &&other) noexcept
    : device_(std::move(other.device_)), fence_(std::exchange(other.fence_, nullptr))
{
}

//! @param	other	The GPUFence to take the fence from
//! @return	This GPUFence
GPUFence &GPUFence::operator=(GPUFence &&other) noexcept
{
    if (this != &other)
    {
        GPUFence moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @note   The returned pointer is borrowed. Do not call SDL_ReleaseGPUFence on it.
//! @return	The fence, or nullptr
SDL_GPUFence *GPUFence::get() const noexcept
{
    return device_.get() != nullptr ? fence_ : nullptr;
}

//! @return	The device
GPUDevice GPUFence::getDevice() const noexcept
{
    return device_;
}

//! @warning   Ownership is transferred. The caller must finish with SDL_ReleaseGPUFence on the returned pointer,
//!            with the device kept alive: call getDevice first and keep that GPUDevice until then, because
//!            release drops the share and may destroy the device.
//! @return	The fence, or nullptr
SDL_GPUFence *GPUFence::release() noexcept
{
    SDL_GPUFence *result = get();
    fence_ = nullptr;
    device_.reset();
    return result;
}

//! @details Wraps SDL_ReleaseGPUFence.
void GPUFence::reset() noexcept
{
    GPUFence empty;
    swap(empty);
}

//! @param	device	The GPUDevice that created the fence
//! @param	fence	The fence to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUFence. The device must be the device the fence
//!            came from.
void GPUFence::reset(GPUDevice const &device, SDL_GPUFence *fence) noexcept
{
    if (fence != fence_)
    {
        GPUFence adopted(device, fence);
        swap(adopted);
    }
}

//! @param	other	The GPUFence to exchange with
void GPUFence::swap(GPUFence &other) noexcept
{
    device_.swap(other.device_);
    std::swap(fence_, other.fence_);
}

//! @details Wraps SDL_QueryGPUFence. It doesn't wait. It returns false if no fence is owned.
//! @return	true if the fence is signaled
bool GPUFence::query() const
{
    SDL_GPUFence *fence = get();
    return fence != nullptr && SDL_QueryGPUFence(device_.get(), fence);
}

//! @details Wraps SDL_WaitForGPUFences.
//! @return	false on failure (for example, when no fence is owned); call SDL_GetError for the reason.
bool GPUFence::wait() const
{
    SDL_GPUFence *fence = get();
    if (fence == nullptr)
    {
        // SDL_WaitForGPUFences checks the device and the array, but not the fences in it.
        return SDL_InvalidParamError("fence");
    }
    SDL_GPUFence *const fences[] = {fence};
    return SDL_WaitForGPUFences(device_.get(), true, fences, 1);
}

} // namespace Sdlx
