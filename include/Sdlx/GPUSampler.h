#pragma once

#include <SDL3/SDL.h>

#include "GPUDevice.h"

namespace Sdlx
{

//! An owning wrapper for an SDL_GPUSampler.
//
//! A sampler says how shaders read a texture: the filtering, the handling of coordinates outside the texture, and
//! the mipmap levels used. It is bound with a texture in an SDL_GPUTextureSamplerBinding.
//!
//! A GPUSampler owns at most one SDL_GPUSampler, together with a copy of the GPUDevice that created it, and releases
//! it with SDL_ReleaseGPUSampler when the GPUSampler is destroyed or given a different sampler. SDL frees the sampler
//! once the GPU has finished with it. A default-constructed or moved-from GPUSampler owns nothing.
//!
//! An SDL_GPUSampler has no reference count, so a GPUSampler can be moved but not copied.
//!
//! An SDL_GPUSampler can't be asked for its settings, so a GPUSampler keeps a copy of the description it was created
//! with (see getInfo).
//!
//! The wrapper never converts implicitly to SDL_GPUSampler *. Call get to pass the sampler to an SDL function, or
//! release to give up ownership of it.
//!
//! The GPUSampler keeps a copy of its GPUDevice, so the device lives at least as long as the sampler. A GPUSampler
//! reads as empty after SDL_Quit (no release call is made; the GPU objects leak with the device) and, for a sampler
//! of a borrowed GPUDevice, once SDL destroys that device.
//!
//! @warning    A sampler of a borrowed GPUDevice does not keep the device alive.

class GPUSampler
{
  public:
    //! Creates a sampler. On failure, the GPUSampler owns nothing; call SDL_GetError for the reason.
    //!
    //! @param	device	The device that creates the sampler (see also GPUDevice::createSampler)
    //! @param	info	The description of the sampler
    GPUSampler(GPUDevice const &device, SDL_GPUSamplerCreateInfo const &info);

    //! Takes ownership of a sampler.
    //!
    //! @param	device	The device that created the sampler
    //! @param	sampler	The sampler to own. It may be nullptr.
    //! @param	info	The description the sampler was created with, if known, for getInfo
    //! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUSampler. The device must be the device that
    //!            created the sampler. A non-null sampler with an empty device is not kept and leaks.
    GPUSampler(GPUDevice const &device, SDL_GPUSampler *sampler, SDL_GPUSamplerCreateInfo const &info = {}) noexcept;

    //! Creates a GPUSampler that owns nothing.
    GPUSampler() noexcept : info_{} {}

    //! Destructor. Releases the owned sampler, if any.
    ~GPUSampler();

    GPUSampler(GPUSampler const &) = delete;
    GPUSampler &operator=(GPUSampler const &) = delete;

    //! Move constructor.
    GPUSampler(GPUSampler &&other) noexcept;

    //! Move-assignment operator.
    GPUSampler &operator=(GPUSampler &&other) noexcept;

    //! Returns the owned sampler, or nullptr if there is none (or the device is gone).
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_ReleaseGPUSampler on it.
    SDL_GPUSampler *get() const noexcept;

    //! Returns a copy of the GPUDevice that created the sampler (a share), or an empty GPUDevice if none.
    GPUDevice getDevice() const noexcept;

    //! Returns the description the sampler was created with, or a description of zeros if it isn't known. Its props
    //! field is always 0, since the properties may no longer exist.
    SDL_GPUSamplerCreateInfo const &getInfo() const noexcept { return info_; }

    //! Releases ownership of the owned SDL_GPUSampler and returns it, or nullptr if there is none.
    //!
    //! @warning    Ownership is transferred. The caller must call SDL_ReleaseGPUSampler on the returned pointer with
    //!             the device: call getDevice first and keep that GPUDevice until then, because release drops the
    //!             sampler's share and may destroy the device.
    SDL_GPUSampler *release() noexcept;

    //! Releases the owned sampler, if any.
    void reset() noexcept;

    //! Gains ownership of a new SDL_GPUSampler, releasing the old one if there is one.
    //!
    //! @param	device	The device that created the sampler
    //! @param	sampler	The sampler to own. It may be nullptr.
    //! @param	info	The description the sampler was created with, if known, for getInfo
    //! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUSampler. The device must be the device that
    //!            created the sampler. A non-null sampler with an empty device is not kept and leaks.
    void reset(GPUDevice const &device, SDL_GPUSampler *sampler, SDL_GPUSamplerCreateInfo const &info = {}) noexcept;

    //! Exchanges the SDL_GPUSamplers of two GPUSamplers.
    //!
    //! @param	other	The GPUSampler to exchange with
    void swap(GPUSampler &other) noexcept;

    //! Exchanges the SDL_GPUSamplers of two GPUSamplers. Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPUSamplers to exchange
    friend void swap(GPUSampler &a, GPUSampler &b) noexcept { a.swap(b); }

    //! Returns true if a sampler is owned.
    explicit operator bool() const noexcept { return get() != nullptr; }

  private:
    GPUDevice device_;                  //!< A copy of the device that created the sampler; empty if none
    SDL_GPUSampler *sampler_ = nullptr; //!< The owned sampler
    SDL_GPUSamplerCreateInfo info_;     //!< Its description, with props 0
};

} // namespace Sdlx
