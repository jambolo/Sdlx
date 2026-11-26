#pragma once

#include "GPUDevice.h"

#include <SDL3/SDL.h>

namespace Sdlx
{

//! An owning wrapper for an SDL_GPUTexture.
//
//! A GPUTexture owns at most one SDL_GPUTexture, and keeps a copy of the GPUDevice that created it. It releases the
//! texture with SDL_ReleaseGPUTexture when the GPUTexture is destroyed or given a different texture. SDL frees the
//! texture once the GPU has finished with it. A default-constructed or moved-from GPUTexture owns nothing.
//!
//! An SDL_GPUTexture has no reference count, so a GPUTexture can be moved but not copied.
//!
//! The GPUTexture keeps a copy of its GPUDevice, so the device lives at least as long as the texture. A GPUTexture
//! reads as empty after SDL_Quit (it makes no release call; the GPU objects leak with the device) and, for a texture
//! of a borrowed GPUDevice, once SDL destroys that device.
//!
//! An SDL_GPUTexture can't be asked for its size or format, so a GPUTexture keeps a copy of the description it was
//! created with (see getInfo).
//!
//! The wrapper never converts implicitly to SDL_GPUTexture *. Call get to pass the texture to an SDL function, or
//! release to give up ownership of it.
//!
//! @warning    A texture of a borrowed GPUDevice does not keep the device alive.
//! @warning    Don't wrap a swapchain texture (from SDL_AcquireGPUSwapchainTexture). It belongs to SDL.

class GPUTexture
{
  public:
    //! Creates a texture. On failure, the GPUTexture owns nothing; call SDL_GetError for the reason.
    //!
    //! @param	device	The device that creates the texture (see also GPUDevice::createTexture)
    //! @param	info	The description of the texture
    //! @note   The contents of the texture are undefined until they are written.
    GPUTexture(GPUDevice const &device, SDL_GPUTextureCreateInfo const &info);

    //! Takes ownership of a texture.
    //!
    //! @param	device	The device that created the texture
    //! @param	texture	The texture to own. It may be nullptr.
    //! @param	info	The description the texture was created with, if known, for getInfo
    //! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUTexture.
    //! @warning   The device must be the device that created the texture. A non-null texture with an empty device is
    //!            not kept and leaks.
    GPUTexture(GPUDevice const &device, SDL_GPUTexture *texture, SDL_GPUTextureCreateInfo const &info = {}) noexcept;

    //! Creates a GPUTexture that owns nothing.
    GPUTexture() noexcept;

    // Destructor.
    ~GPUTexture();

    GPUTexture(GPUTexture const &) = delete;
    GPUTexture &operator=(GPUTexture const &) = delete;

    //! Move constructor.
    GPUTexture(GPUTexture &&other) noexcept;

    //! Move-assignment operator.
    GPUTexture &operator=(GPUTexture &&other) noexcept;

    //! Returns the owned texture, or nullptr if there is none.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_ReleaseGPUTexture on it.
    SDL_GPUTexture *get() const noexcept;

    //! Returns a copy of the GPUDevice that created the owned texture (a share), or an empty GPUDevice if none.
    GPUDevice getDevice() const noexcept;

    //! Returns the description the texture was created with, or a description of zeros if it isn't known. Its props
    //! field is always 0, since the properties may no longer exist.
    SDL_GPUTextureCreateInfo const &getInfo() const noexcept { return info_; }

    //! Releases ownership of the owned SDL_GPUTexture and returns it, or nullptr if there is none.
    //!
    //! @note   Ownership is transferred. The caller must call SDL_ReleaseGPUTexture on the returned pointer.
    //! @warning   Call getDevice first and keep that GPUDevice until the raw release, because release drops the
    //!            texture's share and may destroy the device.
    SDL_GPUTexture *release() noexcept;

    //! Releases the owned texture, if any, and owns nothing.
    void reset() noexcept;

    //! Gains ownership of a new SDL_GPUTexture, releasing the old one if there is one.
    //!
    //! @param	device	The device that created the texture
    //! @param	texture	The texture to own. It may be nullptr.
    //! @param	info	The description the texture was created with, if known, for getInfo
    //! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUTexture.
    //! @warning   The device must be the device that created the texture. A non-null texture with an empty device is
    //!            not kept and leaks.
    void reset(GPUDevice const &device, SDL_GPUTexture *texture, SDL_GPUTextureCreateInfo const &info = {}) noexcept;

    //! Exchanges the SDL_GPUTextures of two GPUTextures.
    //!
    //! @param	other	The GPUTexture to exchange with
    void swap(GPUTexture &other) noexcept;

    //! Exchanges the SDL_GPUTextures of two GPUTextures. Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPUTextures to exchange
    friend void swap(GPUTexture &a, GPUTexture &b) noexcept { a.swap(b); }

    //! Returns true if a texture is owned.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Sets the name of the texture, shown by graphics debuggers. It does nothing if no texture is owned.
    //!
    //! @param	name	The name, in UTF-8
    //! @note   The name may be slow to set, and is ignored by some drivers. Set it once, not every frame.
    void setName(char const *name);

    //! Records a command that fills each mip level after the first from the one before.
    //!
    //! @param	commandBuffer	The command buffer, outside of any pass
    //! @note   The texture needs more than one level, and SDL_GPU_TEXTUREUSAGE_SAMPLER and
    //!         SDL_GPU_TEXTUREUSAGE_COLOR_TARGET usage.
    void generateMipmaps(SDL_GPUCommandBuffer *commandBuffer)
    {
        SDL_GenerateMipmapsForGPUTexture(commandBuffer, get());
    }

  private:
    GPUDevice device_;                  //!< A copy of the device that created the texture; empty if none
    SDL_GPUTexture *texture_ = nullptr; //!< The owned texture
    SDL_GPUTextureCreateInfo info_;     //!< Its description, with props 0
};

} // namespace Sdlx
