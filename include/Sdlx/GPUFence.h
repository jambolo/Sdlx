#pragma once

#include "GPUDevice.h"

#include <SDL3/SDL.h>

namespace Sdlx
{

//! An owning wrapper for an SDL_GPUFence.
//
//! A fence is signaled when the commands of the command buffer it was acquired with have finished on the GPU (see
//! GPUCommandBuffer::submitAndAcquireFence). It is how the application learns that, for example, a download's data
//! is ready to read.
//!
//! A GPUFence owns at most one SDL_GPUFence, together with a copy of the GPUDevice that created it, and releases it
//! with SDL_ReleaseGPUFence when the GPUFence is destroyed or given a different fence. A default-constructed or
//! moved-from GPUFence owns nothing.
//!
//! The GPUFence keeps a copy of its GPUDevice, so the device lives at least as long as the fence. The GPUFence reads
//! as empty after SDL_Quit (no release call is made) and, for a fence of a borrowed GPUDevice, once SDL destroys
//! that device.
//!
//! An SDL_GPUFence has no reference count, so a GPUFence can be moved but not copied.
//!
//! The wrapper never converts implicitly to SDL_GPUFence *. Call get to pass the fence to an SDL function, such as
//! SDL_WaitForGPUFences with several fences, or release to give up ownership of it.
//!
//! @warning    A fence of a borrowed GPUDevice does not keep the device alive.

class GPUFence
{
  public:
    //! Takes ownership of a fence.
    //!
    //! @param	device	The GPUDevice that created the fence. If it is empty, the GPUFence is empty.
    //! @param	fence	The fence to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUFence. The device must be the device the fence
    //!            came from.
    GPUFence(GPUDevice const &device, SDL_GPUFence *fence) noexcept;

    //! Creates a GPUFence that owns nothing.
    GPUFence() noexcept = default;

    //! Destructor. Releases the fence, if the GPUFence is not empty.
    ~GPUFence();

    GPUFence(GPUFence const &) = delete;
    GPUFence &operator=(GPUFence const &) = delete;

    //! Move constructor.
    GPUFence(GPUFence &&other) noexcept;

    //! Move-assignment operator.
    GPUFence &operator=(GPUFence &&other) noexcept;

    //! Returns the owned fence, or nullptr if there is none (or if the device is gone).
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_ReleaseGPUFence on it.
    SDL_GPUFence *get() const noexcept;

    //! Returns a copy of the GPUDevice that created the owned fence (a share), or an empty GPUDevice if there is
    //! none.
    GPUDevice getDevice() const noexcept;

    //! Releases ownership of the owned SDL_GPUFence and returns it, or nullptr if there is none.
    //!
    //! @warning   Ownership is transferred. The caller must finish with SDL_ReleaseGPUFence on the returned pointer,
    //!            with the device kept alive: call getDevice first and keep that GPUDevice until then, because
    //!            release drops the share and may destroy the device.
    SDL_GPUFence *release() noexcept;

    //! Releases the owned fence, if there is one, leaving the GPUFence empty.
    void reset() noexcept;

    //! Gains ownership of a new SDL_GPUFence, releasing the old one if there is one.
    //!
    //! @param	device	The GPUDevice that created the fence
    //! @param	fence	The fence to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUFence. The device must be the device the fence
    //!            came from.
    void reset(GPUDevice const &device, SDL_GPUFence *fence) noexcept;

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
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Returns true if the fence is signaled, meaning that its command buffer's commands have finished. It doesn't
    //! wait. It returns false if no fence is owned.
    bool query() const;

    //! Waits until the fence is signaled, meaning that its command buffer's commands have finished.
    //!
    //! @return false on failure (for example, when no fence is owned); call SDL_GetError for the reason.
    bool wait() const;

  private:
    GPUDevice device_;                //!< The device that created the fence
    SDL_GPUFence *fence_ = nullptr;   //!< The owned fence
};

} // namespace Sdlx
