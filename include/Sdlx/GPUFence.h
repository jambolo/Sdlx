#pragma once

#include "GPUDevice.h"

#include <SDL3/SDL.h>

namespace Sdlx
{

//! A GPU fence.
//!
//! A fence is signaled when the commands of the command buffer it was acquired with have finished on the GPU (see
//! GPUCommandBuffer::submitAndAcquireFence). It is how the application learns that, for example, a download's data
//! is ready to read.
//!
//! A GPUFence owns at most one fence, together with a copy of the GPUDevice that created it, and releases it when the
//! GPUFence is destroyed or given a different fence. A default-constructed or moved-from GPUFence owns nothing.
//!
//! The GPUFence keeps a copy of its GPUDevice, so the device lives at least as long as the fence. The GPUFence reads as
//! empty after SDL_Quit (no release call is made) and, for a fence of a borrowed GPUDevice, once that device is
//! destroyed.
//!
//! A fence has no reference count, so a GPUFence can be moved but not copied.
//!
//! A GPUFence never converts implicitly to SDL_GPUFence *. Call get for the pointer, or release to give up ownership of
//! it.
//!
//! @warning    A fence of a borrowed GPUDevice does not keep the device alive.
//! @see SDL_GPUFence, SDL_ReleaseGPUFence

class GPUFence
{
  public:
    //! Takes ownership of a fence.
    GPUFence(GPUDevice const &device, SDL_GPUFence *fence) noexcept;

    //! Creates a GPUFence that owns nothing.
    GPUFence() noexcept = default;

    //! Destroys the GPUFence, releasing the fence if there is one.
    ~GPUFence();

    //! Not allowed: a GPUFence can be moved but not copied.
    GPUFence(GPUFence const &) = delete;

    //! Not allowed: a GPUFence can be moved but not copied.
    GPUFence &operator=(GPUFence const &) = delete;

    //! Move constructor.
    GPUFence(GPUFence &&other) noexcept;

    //! Move-assignment operator.
    GPUFence &operator=(GPUFence &&other) noexcept;

    //! Returns the owned fence, or nullptr if there is none (or if the device is gone).
    SDL_GPUFence *get() const noexcept;

    //! Returns a copy of the GPUDevice that created the owned fence, or an empty GPUDevice if there is
    //! none.
    GPUDevice getDevice() const noexcept;

    //! Releases ownership of the owned fence and returns it, or nullptr if there is none.
    SDL_GPUFence *release() noexcept;

    //! Releases the owned fence, if there is one, leaving the GPUFence empty.
    void reset() noexcept;

    //! Gains ownership of a new fence, releasing the old one if there is one.
    void reset(GPUDevice const &device, SDL_GPUFence *fence) noexcept;

    //! Exchanges the fences of two GPUFences.
    void swap(GPUFence &other) noexcept;

    //! Exchanges the fences of two GPUFences.
    //!
    //! Found by argument-dependent lookup, so call it unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPUFences to exchange
    friend void swap(GPUFence &a, GPUFence &b) noexcept { a.swap(b); }

    //! Returns true if a fence is owned.
    //!
    //! @return	true if a fence is owned
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Returns true if the fence is signaled, meaning that its command buffer's commands have finished.
    bool query() const;

    //! Waits until the fence is signaled, meaning that its command buffer's commands have finished.
    bool wait() const;

  private:
    GPUDevice device_;                // The device that created the fence
    SDL_GPUFence *fence_ = nullptr;   // The owned fence
};

} // namespace Sdlx
