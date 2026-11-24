#pragma once

#include <SDL3/SDL.h>

namespace Sdlx
{

//! An owning wrapper for an SDL_GPUFence.
//
//! A fence is signaled when the commands of the command buffer it was acquired with have finished on the GPU (see
//! GPUCommandBuffer::submitAndAcquireFence). It is how the application learns that, for example, a download's data
//! is ready to read.
//!
//! A GPUFence owns at most one SDL_GPUFence, together with the device that created it, and releases it with
//! SDL_ReleaseGPUFence when the GPUFence is destroyed or given a different fence. A default-constructed or moved-from
//! GPUFence owns nothing.
//!
//! An SDL_GPUFence has no reference count, so a GPUFence can be moved but not copied.
//!
//! The wrapper never converts implicitly to SDL_GPUFence *. Call get to pass the fence to an SDL function, such as
//! SDL_WaitForGPUFences with several fences, or release to give up ownership of it.
//!
//! @warning    The device must outlive the GPUFence. Destroy or release every GPUFence before the GPUDevice.

class GPUFence
{
  public:
    //! Takes ownership of a fence.
    //!
    //! @param	device	The device that created the fence
    //! @param	fence	The fence to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUFence.
    GPUFence(SDL_GPUDevice *device, SDL_GPUFence *fence) noexcept
        : device_(fence != nullptr ? device : nullptr), fence_(fence)
    {
    }

    //! Creates a GPUFence that owns nothing.
    GPUFence() noexcept = default;

    // Destructor.
    ~GPUFence() { destroy(device_, fence_); }

    GPUFence(GPUFence const &) = delete;
    GPUFence &operator=(GPUFence const &) = delete;

    //! Move constructor.
    GPUFence(GPUFence &&other) noexcept;

    //! Move-assignment operator.
    GPUFence &operator=(GPUFence &&other) noexcept;

    //! Returns the owned fence, or nullptr if there is none.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_ReleaseGPUFence on it.
    SDL_GPUFence *get() const noexcept { return fence_; }

    //! Returns the device that created the owned fence, or nullptr if there is none.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_DestroyGPUDevice on it.
    SDL_GPUDevice *getDevice() const noexcept { return device_; }

    //! Releases ownership of the owned SDL_GPUFence and returns it, or nullptr if there is none.
    //!
    //! @note   Ownership is transferred. The caller must call SDL_ReleaseGPUFence on the returned pointer, with the
    //!         device from getDevice, which must be called first.
    SDL_GPUFence *release() noexcept;

    //! Gains ownership of a new SDL_GPUFence, releasing the old one if there is one.
    //!
    //! @param	device	The device that created the fence, or nullptr if fence is nullptr
    //! @param	fence	The fence to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUFence.
    void reset(SDL_GPUDevice *device = nullptr, SDL_GPUFence *fence = nullptr) noexcept;

    //! Exchanges the SDL_GPUFences of two GPUFences.
    //!
    //! @param	other	The GPUFence to exchange with
    void swap(GPUFence &other) noexcept;

    //! Exchanges the SDL_GPUFences of two GPUFences. Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPUFences to exchange
    friend void swap(GPUFence &a, GPUFence &b) noexcept { a.swap(b); }

    //! Returns true if a fence is owned.
    explicit operator bool() const noexcept { return fence_ != nullptr; }

    //! Returns true if the fence is signaled, meaning that its command buffer's commands have finished. It doesn't
    //! wait. It returns false if no fence is owned.
    bool query() const { return fence_ != nullptr && SDL_QueryGPUFence(device_, fence_); }

    //! Waits until the fence is signaled, meaning that its command buffer's commands have finished.
    //!
    //! @return false on failure (for example, when no fence is owned); call SDL_GetError for the reason.
    bool wait() const;

  private:
    // Releases a fence, if there is one. SDL_ReleaseGPUFence(nullptr, nullptr) would set SDL's error message.
    static void destroy(SDL_GPUDevice *device, SDL_GPUFence *fence) noexcept;

    SDL_GPUDevice *device_ = nullptr; // The device that created the fence
    SDL_GPUFence *fence_ = nullptr;   // The owned fence
};

} // namespace Sdlx
