#pragma once

#include <SDL3/SDL.h>

#include "GPUDevice.h"

namespace Sdlx {

//! The rules by which shaders read a texture.
//!
//! A sampler sets the filtering, the handling of coordinates outside the texture, and the mip levels used when a shader
//! reads a texture. Create one from a GPUDevice, with the constructor or GPUDevice::createSampler, and bind it together
//! with a texture in a GPURenderPass (see GPURenderPass::bindFragmentSampler and GPURenderPass::bindVertexSampler).
//! getInfo returns the description the sampler was created with.
//!
//! A GPUSampler is move-only, and releases its sampler when it is destroyed. The sampler is freed once the GPU has
//! finished with it. A GPUSampler keeps its device alive: the device is not destroyed while a sampler created from it
//! exists.
//!
//! A default-constructed or moved-from GPUSampler is empty: get returns nullptr. A GPUSampler also becomes empty after
//! SDL_Quit, and one created from a borrowed GPUDevice becomes empty when that device is destroyed. A sampler that
//! still exists at SDL_Quit is never released.
//!
//! On failure, a constructor leaves the GPUSampler empty; call SDL_GetError for the reason.
//!
//! get returns the SDL_GPUSampler, for the SDL functions and structures that take one, such as
//! SDL_GPUTextureSamplerBinding.
//!
//! @warning    A sampler created from a borrowed GPUDevice does not keep the device alive.
//! @warning    Do not call SDL_ReleaseGPUSampler on the pointer that get returns.
//! @see SDL_GPUSampler, SDL_ReleaseGPUSampler

class GPUSampler {
  public:
    //! Creates a sampler from a description.
    GPUSampler(GPUDevice const &device, SDL_GPUSamplerCreateInfo const &info);

    //! Takes ownership of an existing sampler.
    GPUSampler(GPUDevice const &device, SDL_GPUSampler *sampler, SDL_GPUSamplerCreateInfo const &info = {}) noexcept;

    //! Creates an empty GPUSampler.
    //!
    //! get returns nullptr, and every field of getInfo is 0.
    GPUSampler() noexcept : info_{} {}

    //! Destroys the GPUSampler.
    ~GPUSampler();

    GPUSampler(GPUSampler const &) = delete;

    //! Not allowed: a GPUSampler can be moved but not copied.
    GPUSampler &operator=(GPUSampler const &) = delete;

    //! Moves a sampler from another GPUSampler.
    GPUSampler(GPUSampler &&other) noexcept;

    //! Replaces the sampler with one moved from another GPUSampler.
    GPUSampler &operator=(GPUSampler &&other) noexcept;

    //! Returns the sampler.
    SDL_GPUSampler *get() const noexcept;

    //! Returns the device that created the sampler.
    GPUDevice getDevice() const noexcept;

    //! Returns the description the sampler was created with.
    //!
    //! Its props field is always 0, because the properties may no longer exist. Every field is 0 for a sampler that
    //! the GPUSampler was given without its description, and for a default-constructed, reset or moved-from
    //! GPUSampler.
    //!
    //! @return The description.
    SDL_GPUSamplerCreateInfo const &getInfo() const noexcept { return info_; }

    //! Gives up ownership of the sampler and returns it.
    SDL_GPUSampler *release() noexcept;

    //! Releases the sampler, leaving the GPUSampler empty.
    void reset() noexcept;

    //! Takes ownership of a different sampler.
    void reset(GPUDevice const &device, SDL_GPUSampler *sampler, SDL_GPUSamplerCreateInfo const &info = {}) noexcept;

    //! Exchanges the samplers of two GPUSamplers.
    void swap(GPUSampler &other) noexcept;

    //! Exchanges the samplers of two GPUSamplers.
    //!
    //! Found by argument-dependent lookup, so call it unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param a,b The GPUSamplers to exchange
    friend void swap(GPUSampler &a, GPUSampler &b) noexcept { a.swap(b); }

    //! Tests whether the GPUSampler holds a sampler.
    //!
    //! A GPUSampler is empty if it was default-constructed, moved from, reset or released. It is also empty after
    //! SDL_Quit and, if it was created from a borrowed GPUDevice, after that device is destroyed.
    //!
    //! @return true if the GPUSampler holds a sampler.
    explicit operator bool() const noexcept { return get() != nullptr; }

  private:
    GPUDevice device_;                  // A copy of the device that created the sampler; empty if none
    SDL_GPUSampler *sampler_ = nullptr; // The owned sampler
    SDL_GPUSamplerCreateInfo info_;     // Its description, with props 0
};

} // namespace Sdlx
