#include "GPUFence.h"

#include <utility>

namespace Sdlx {

//! @details Use it for a fence from SDL_SubmitGPUCommandBufferAndAcquireFence; GPUCommandBuffer::submitAndAcquireFence
//! gives a GPUFence directly. The GPUFence releases the fence when it is destroyed.
//!
//! If the device is empty or the fence is nullptr, the GPUFence is empty, and a fence that was given is left for the
//! caller to release.
//!
//! @param device The GPUDevice that created the fence
//! @param fence The fence to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUFence on the fence afterward.
//! @warning   The device must be the device the fence came from.
GPUFence::GPUFence(GPUDevice const &device, SDL_GPUFence *fence) noexcept {
    if (fence != nullptr && device.get() != nullptr) {
        device_ = device;
        fence_ = fence;
    }
}

//! @details It releases the fence, if the GPUFence holds one.
//!
//! @see SDL_ReleaseGPUFence
GPUFence::~GPUFence() {
    if (SDL_GPUFence *fence = get()) {
        SDL_ReleaseGPUFence(device_.get(), fence);
    }
}

//! @details The new GPUFence takes over the fence of other, and other is left empty.
//!
//! @param other The GPUFence to move from
GPUFence::GPUFence(GPUFence &&other) noexcept
    : device_(std::move(other.device_)), fence_(std::exchange(other.fence_, nullptr)) {}

//! @details The fence this GPUFence held before, if any, is released. Then this GPUFence takes over the fence of other,
//! and other is left empty.
//!
//! @param other The GPUFence to move from
//! @return This GPUFence.
GPUFence &GPUFence::operator=(GPUFence &&other) noexcept {
    if (this != &other) {
        GPUFence moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @details Use the pointer with SDL functions that GPUFence doesn't provide. It is nullptr for an empty GPUFence (see
//! operator bool).
//!
//! @return The fence, or nullptr if the GPUFence is empty.
//! @note   Do not call SDL_ReleaseGPUFence on the returned pointer.
SDL_GPUFence *GPUFence::get() const noexcept { return device_.get() != nullptr ? fence_ : nullptr; }

//! @details The result is a copy of that GPUDevice, which shares its device. It is empty if the GPUFence is empty.
//!
//! @return The GPUDevice, or an empty GPUDevice if the GPUFence is empty.
GPUDevice GPUFence::getDevice() const noexcept { return device_; }

//! @details The GPUFence is left empty, and the caller becomes responsible for releasing the fence with
//! SDL_ReleaseGPUFence.
//!
//! @return The fence, or nullptr if the GPUFence is empty.
//! @warning   The GPUFence no longer keeps the device alive, and the fence must be released while the device exists:
//!            call getDevice first, and keep that GPUDevice until the fence is released.
SDL_GPUFence *GPUFence::release() noexcept {
    SDL_GPUFence *result = get();
    fence_ = nullptr;
    device_.reset();
    return result;
}

//! @details It does what the destructor does. Use it to release a fence before the GPUFence is destroyed.
//!
//! @see SDL_ReleaseGPUFence
void GPUFence::reset() noexcept {
    GPUFence empty;
    swap(empty);
}

//! @details The fence held before, if any, is released, and the new one is owned as by the constructor that takes an
//! SDL_GPUFence. Resetting to the fence already held does nothing.
//!
//! @param device The GPUDevice that created the fence
//! @param fence The fence to own. It may be nullptr, which leaves the GPUFence empty.
//! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUFence on the fence afterward.
//! @warning   The device must be the device the fence came from.
//! @see SDL_ReleaseGPUFence
void GPUFence::reset(GPUDevice const &device, SDL_GPUFence *fence) noexcept {
    if (fence != fence_) {
        GPUFence adopted(device, fence);
        swap(adopted);
    }
}

//! @details Each GPUFence ends up with the fence of the other.
//!
//! @param other The GPUFence to exchange with
void GPUFence::swap(GPUFence &other) noexcept {
    device_.swap(other.device_);
    std::swap(fence_, other.fence_);
}

//! @details A fence is signaled once the commands of the command buffer it came from have finished on the GPU. The
//! function does not wait, so it suits polling, for example once a frame. It returns false if the GPUFence is empty.
//!
//! @return true if the fence is signaled, false if it is not or the GPUFence is empty.
//! @see SDL_QueryGPUFence
bool GPUFence::query() const {
    SDL_GPUFence *fence = get();
    return fence != nullptr && SDL_QueryGPUFence(device_.get(), fence);
}

//! @details It blocks the calling thread until the commands of the command buffer the fence came from have finished on
//! the GPU (see the example in the GPUFence description). To wait for several fences at once, use
//! GPUDevice::waitForFences.
//!
//! @return true on success, false on failure (for example, when the GPUFence is empty); call SDL_GetError for the
//! reason.
//! @see SDL_WaitForGPUFences
bool GPUFence::wait() const {
    SDL_GPUFence *fence = get();
    if (fence == nullptr) {
        // SDL_WaitForGPUFences checks the device and the array, but not the fences in it.
        return SDL_InvalidParamError("fence");
    }
    SDL_GPUFence *const fences[] = {fence};
    return SDL_WaitForGPUFences(device_.get(), true, fences, 1);
}

} // namespace Sdlx
