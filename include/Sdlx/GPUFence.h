#pragma once

#include "GPUDevice.h"

#include <SDL3/SDL.h>

namespace Sdlx {

//! A signal that tells when a submitted command buffer has finished on the GPU.
//!
//! Get a fence by submitting a command buffer with GPUCommandBuffer::submitAndAcquireFence. The fence is signaled once
//! the buffer's commands have finished on the GPU: test it without waiting with query, wait for it with wait, or wait
//! for several fences at once with GPUDevice::waitForFences. It is how the application learns, for example, that a
//! download's data is ready to read:
//!
//! @code{.cpp}
//! GPUFence fence = commands.submitAndAcquireFence();
//! if (fence.wait()) {
//!     // the commands have finished: the downloaded data can be read from the transfer buffer
//! } else {
//!     SDL_Log("Waiting for the GPU failed: %s", SDL_GetError());
//! }
//! @endcode
//!
//! A GPUFence is move-only, and releases its fence when it is destroyed. It keeps a copy of the GPUDevice that created
//! the fence, so the device stays alive while the GPUFence holds a fence.
//!
//! A default-constructed or moved-from GPUFence is empty: get returns nullptr and its functions fail. A GPUFence also
//! becomes empty after SDL_Quit and, if its GPUDevice is borrowed, when that device is destroyed.
//!
//! wait reports failure with false; call SDL_GetError for the reason.
//!
//! get returns the SDL_GPUFence, for SDL functions that GPUFence doesn't provide.
//!
//! @warning    A fence of a borrowed GPUDevice does not keep the device alive.
//! @warning    Do not call SDL_ReleaseGPUFence on the pointer that get returns.
//! @see SDL_GPUFence, SDL_ReleaseGPUFence

class GPUFence {
  public:
    //! Takes ownership of a fence.
    GPUFence(GPUDevice const &device, SDL_GPUFence *fence) noexcept;

    GPUFence() noexcept = default;

    //! Destroys the GPUFence.
    ~GPUFence();

    GPUFence(GPUFence const &) = delete;

    //! Not allowed: a GPUFence is move-only, because a fence is released exactly once.
    GPUFence &operator=(GPUFence const &) = delete;

    //! Moves a GPUFence.
    GPUFence(GPUFence &&other) noexcept;

    //! Move-assigns a GPUFence.
    GPUFence &operator=(GPUFence &&other) noexcept;

    //! Returns the fence.
    SDL_GPUFence *get() const noexcept;

    //! Returns the GPUDevice that created the fence.
    GPUDevice getDevice() const noexcept;

    //! Gives up ownership of the fence and returns it.
    SDL_GPUFence *release() noexcept;

    //! Releases the fence and leaves the GPUFence empty.
    void reset() noexcept;

    //! Replaces the fence with another.
    void reset(GPUDevice const &device, SDL_GPUFence *fence) noexcept;

    //! Exchanges the contents of two GPUFences.
    void swap(GPUFence &other) noexcept;

    //! Exchanges the contents of two GPUFences.
    //!
    //! The same as a.swap(b). It is found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param a,b The GPUFences to exchange
    friend void swap(GPUFence &a, GPUFence &b) noexcept { a.swap(b); }

    //! Tests whether the GPUFence holds a fence.
    //!
    //! A GPUFence is empty if it was default-constructed, moved from, released or reset, if submitting failed, after
    //! SDL_Quit, and if its GPUDevice is borrowed and the device has been destroyed.
    //!
    //! @return true if the GPUFence holds a fence.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Tests whether the fence is signaled.
    bool query() const;

    //! Waits until the fence is signaled.
    bool wait() const;

  private:
    GPUDevice device_;              // The device that created the fence
    SDL_GPUFence *fence_ = nullptr; // The owned fence
};

} // namespace Sdlx
