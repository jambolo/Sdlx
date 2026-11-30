#pragma once

#include "GPUDevice.h"

#include <SDL3/SDL.h>

#include <memory>

namespace Sdlx
{

class GPUCommandBuffer;
class Surface;

namespace detail
{
struct GPUCommandBufferState;
} // namespace detail

//! An owning wrapper for an SDL_GPUTexture, or a borrowed swapchain texture.
//!
//! A GPUTexture is either an owner, or a borrowed swapchain texture. An owner owns at most one SDL_GPUTexture, and
//! keeps a copy of the GPUDevice that created it. It releases the texture with SDL_ReleaseGPUTexture when the
//! GPUTexture is destroyed or given a different texture. SDL frees the texture once the GPU has finished with it. A
//! default-constructed or moved-from GPUTexture owns nothing.
//!
//! A borrowed swapchain texture comes from GPUCommandBuffer::acquireSwapchainTexture or
//! GPUCommandBuffer::waitAndAcquireSwapchainTexture. SDL owns it, so a GPUTexture never releases it, and it reads as
//! empty once its command buffer is submitted or otherwise finished. owns tells the two kinds apart.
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
//! @warning    Don't wrap a swapchain texture (from SDL_AcquireGPUSwapchainTexture). It belongs to SDL. The swapchain
//!             functions of GPUCommandBuffer give one.

class GPUTexture
{
  public:
    //! Creates a texture.
    GPUTexture(GPUDevice const &device, SDL_GPUTextureCreateInfo const &info);

    //! Takes ownership of a texture.
    GPUTexture(GPUDevice const &device, SDL_GPUTexture *texture, SDL_GPUTextureCreateInfo const &info = {}) noexcept;

    //! Creates a 2D texture with one layer from a surface, and uploads the pixels. On failure, the result is empty;
    //! call SDL_GetError for the reason.
    //!
    //! The texture has one mip level, unless mipmaps is true: then a full chain is generated on the GPU, and the usage
    //! gains SDL_GPU_TEXTUREUSAGE_SAMPLER and SDL_GPU_TEXTUREUSAGE_COLOR_TARGET. The surface is converted to the pixel
    //! format matching the texture format when it differs.
    //!
    //! @param	device	The device that creates the texture
    //! @param	surface	The surface to take the pixels from
    //! @param	format	The texture format. By default it is the surface's own format when the device supports it, else
    //!					SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM.
    //! @param	usage	The usage flags of the texture
    //! @param	mipmaps	True to generate a full mip chain
    //! @note   The upload is submitted but not waited for. Command buffers acquired afterwards see the data.
    [[nodiscard]] static GPUTexture createFromSurface(GPUDevice const &device, Surface const &surface,
                                                      SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_INVALID,
                                                      SDL_GPUTextureUsageFlags usage = SDL_GPU_TEXTUREUSAGE_SAMPLER,
                                                      bool mipmaps = false);

    //! Creates a GPUTexture that owns nothing.
    GPUTexture() noexcept;

    //! Destroys the GPUTexture, releasing the owned texture if there is one.
    ~GPUTexture();

    //! Not allowed: an SDL_GPUTexture has no reference count.
    GPUTexture(GPUTexture const &) = delete;

    //! Not allowed: an SDL_GPUTexture has no reference count.
    GPUTexture &operator=(GPUTexture const &) = delete;

    //! Move constructor.
    GPUTexture(GPUTexture &&other) noexcept;

    //! Move-assignment operator.
    GPUTexture &operator=(GPUTexture &&other) noexcept;

    //! Returns the texture, or nullptr if there is none (or, for a swapchain texture, its command buffer is finished).
    SDL_GPUTexture *get() const noexcept;

    //! Returns true for a texture this GPUTexture owns and will release; false when empty or borrowed.
    bool owns() const noexcept;

    //! Returns a copy of the GPUDevice that created the owned texture, or an empty GPUDevice if none.
    GPUDevice getDevice() const noexcept;

    //! Returns the description the texture was created with, or a description of zeros if it isn't known.
    //!
    //! Its props field is always 0, since the properties may no longer exist.
    //!
    //! @return	The description
    SDL_GPUTextureCreateInfo const &getInfo() const noexcept { return info_; }

    //! Releases ownership of the owned SDL_GPUTexture and returns it, or nullptr if there is none.
    SDL_GPUTexture *release() noexcept;

    //! Releases the owned texture, if any, and owns nothing.
    void reset() noexcept;

    //! Gains ownership of a new SDL_GPUTexture, releasing the old one if there is one.
    void reset(GPUDevice const &device, SDL_GPUTexture *texture, SDL_GPUTextureCreateInfo const &info = {}) noexcept;

    //! Exchanges the SDL_GPUTextures of two GPUTextures.
    void swap(GPUTexture &other) noexcept;

    //! Exchanges the SDL_GPUTextures of two GPUTextures.
    //!
    //! Found by argument-dependent lookup, so call it unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPUTextures to exchange
    friend void swap(GPUTexture &a, GPUTexture &b) noexcept { a.swap(b); }

    //! Returns true if a texture is owned.
    //!
    //! @return	true if a texture is owned
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Sets the name of the texture, shown by graphics debuggers.
    void setName(char const *name);

    //! Records a command that fills each mip level after the first from the one before.
    void generateMipmaps(GPUCommandBuffer &commandBuffer);

    //! @name Texture formats
    //! These describe texture formats. They need no device.
    //! @{

    //! Returns the bytes per texel block of a format: per texel for uncompressed formats.
    static Uint32 getFormatTexelBlockSize(SDL_GPUTextureFormat format) noexcept;

    //! Returns the bytes needed for a texture of a format, size and depth or layer count.
    static Uint32 calculateFormatSize(SDL_GPUTextureFormat format, Uint32 width, Uint32 height, Uint32 depthOrLayerCount) noexcept;

    //! Returns the texture format matching a pixel format, or SDL_GPU_TEXTUREFORMAT_INVALID if there is none.
    //!
    //! No error is set. Wraps SDL_GetGPUTextureFormatFromPixelFormat.
    //!
    //! @param	format	The pixel format
    //! @return	The texture format
    static SDL_GPUTextureFormat getFormatFromPixelFormat(SDL_PixelFormat format) noexcept { return SDL_GetGPUTextureFormatFromPixelFormat(format); }

    //! Returns the pixel format matching a texture format, or SDL_PIXELFORMAT_UNKNOWN if there is none.
    //!
    //! No error is set. Wraps SDL_GetPixelFormatFromGPUTextureFormat.
    //!
    //! @param	format	The texture format
    //! @return	The pixel format
    static SDL_PixelFormat getPixelFormatFromFormat(SDL_GPUTextureFormat format) noexcept { return SDL_GetPixelFormatFromGPUTextureFormat(format); }

    //! @}

  private:
    friend class GPUCommandBuffer;

    // A borrowed swapchain texture of a command buffer: never released, empty once the buffer is finished.
    GPUTexture(GPUDevice const &device, SDL_GPUTexture *texture,
               std::shared_ptr<detail::GPUCommandBufferState> scope) noexcept;

    GPUDevice device_;                  // A copy of the device that created the texture; empty if none
    SDL_GPUTexture *texture_ = nullptr; // The owned texture
    SDL_GPUTextureCreateInfo info_;     // Its description, with props 0
    std::shared_ptr<detail::GPUCommandBufferState> scope_; // Set for a swapchain texture: its command buffer's state
};

} // namespace Sdlx
