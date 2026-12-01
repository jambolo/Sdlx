#pragma once

#include <SDL3/SDL.h>

#include "GPUDevice.h"

namespace Sdlx
{

//! A GPU sampler.
//!
//! A sampler says how shaders read a texture: the filtering, the handling of coordinates outside the texture, and
//! the mipmap levels used. It is bound with a texture in an SDL_GPUTextureSamplerBinding.
//!
//! A GPUSampler owns at most one sampler, together with a copy of the GPUDevice that created it, and releases it when
//! the GPUSampler is destroyed or given a different sampler. The sampler is freed once the GPU has finished with it. A
//! default-constructed or moved-from GPUSampler owns nothing.
//!
//! A sampler has no reference count, so a GPUSampler can be moved but not copied.
//!
//! A sampler can't be asked for its settings, so a GPUSampler keeps a copy of the description it was created with (see
//! getInfo).
//!
//! A GPUSampler never converts implicitly to SDL_GPUSampler *. Call get for the pointer, or release to give up
//! ownership of it.
//!
//! The GPUSampler keeps a copy of its GPUDevice, so the device lives at least as long as the sampler. A GPUSampler
//! reads as empty after SDL_Quit (no release call is made; the GPU objects leak with the device) and, for a sampler of
//! a borrowed GPUDevice, once that device is destroyed.
//!
//! @warning    A sampler of a borrowed GPUDevice does not keep the device alive.
//! @see SDL_GPUSampler, SDL_ReleaseGPUSampler

class GPUSampler
{
  public:
    //! Creates a sampler.
    GPUSampler(GPUDevice const &device, SDL_GPUSamplerCreateInfo const &info);

    //! Takes ownership of a sampler.
    GPUSampler(GPUDevice const &device, SDL_GPUSampler *sampler, SDL_GPUSamplerCreateInfo const &info = {}) noexcept;

    //! Creates a GPUSampler that owns nothing.
    GPUSampler() noexcept : info_{} {}

    //! Destroys the GPUSampler, releasing the owned sampler if there is one.
    ~GPUSampler();

    //! Not allowed: a GPUSampler can be moved but not copied.
    GPUSampler(GPUSampler const &) = delete;

    //! Not allowed: a GPUSampler can be moved but not copied.
    GPUSampler &operator=(GPUSampler const &) = delete;

    //! Move constructor.
    GPUSampler(GPUSampler &&other) noexcept;

    //! Move-assignment operator.
    GPUSampler &operator=(GPUSampler &&other) noexcept;

    //! Returns the owned sampler, or nullptr if there is none (or the device is gone).
    SDL_GPUSampler *get() const noexcept;

    //! Returns a copy of the GPUDevice that created the sampler, or an empty GPUDevice if none.
    GPUDevice getDevice() const noexcept;

    //! Returns the description the sampler was created with, or a description of zeros if it isn't known.
    //!
    //! Its props field is always 0, since the properties may no longer exist.
    //!
    //! @return	The description
    SDL_GPUSamplerCreateInfo const &getInfo() const noexcept { return info_; }

    //! Releases ownership of the owned sampler and returns it, or nullptr if there is none.
    SDL_GPUSampler *release() noexcept;

    //! Releases the owned sampler, if any.
    void reset() noexcept;

    //! Gains ownership of a new sampler, releasing the old one if there is one.
    void reset(GPUDevice const &device, SDL_GPUSampler *sampler, SDL_GPUSamplerCreateInfo const &info = {}) noexcept;

    //! Exchanges the samplers of two GPUSamplers.
    void swap(GPUSampler &other) noexcept;

    //! Exchanges the samplers of two GPUSamplers.
    //!
    //! Found by argument-dependent lookup, so call it unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPUSamplers to exchange
    friend void swap(GPUSampler &a, GPUSampler &b) noexcept { a.swap(b); }

    //! Returns true if a sampler is owned.
    //!
    //! @return	true if a sampler is owned
    explicit operator bool() const noexcept { return get() != nullptr; }

  private:
    GPUDevice device_;                  // A copy of the device that created the sampler; empty if none
    SDL_GPUSampler *sampler_ = nullptr; // The owned sampler
    SDL_GPUSamplerCreateInfo info_;     // Its description, with props 0
};

} // namespace Sdlx
