#pragma once

#include "Enums.h"
#include "GPUDevice.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>

namespace Sdlx {

class GPUCommandBuffer;
class Surface;

namespace detail {
struct GPUCommandBufferState;
} // namespace detail

//! An image on the GPU, which shaders can read and render passes can draw to.
//!
//! A texture holds texels that drawing reads, as a sampled or storage texture, or writes, as a color or depth-stencil
//! target. Its type, format, size, number of mip levels and usage flags are fixed when it is created. Create one from
//! a GPUDevice (with the constructor, GPUDevice::createTexture or createFromSurface), fill it with a GPUUploader or in
//! a GPUCopyPass, and bind it in a GPURenderPass or name it as a target when a render pass begins. getInfo returns the
//! description the texture was created with, including its size and format.
//!
//! A GPUTexture is move-only, and releases its texture when it is destroyed. The texture is freed once the GPU has
//! finished with it. A GPUTexture keeps its device alive: the device is not destroyed while a texture created from it
//! exists.
//!
//! A GPUTexture can also hold a window's swapchain texture, the texture that is drawn to and then shown in the window.
//! GPUCommandBuffer::acquireSwapchainTexture and GPUCommandBuffer::waitAndAcquireSwapchainTexture give one. A swapchain
//! texture belongs to the window, so the GPUTexture never releases it, and owns returns false for it. It becomes empty
//! once its command buffer is submitted, cancelled or destroyed.
//!
//! A default-constructed or moved-from GPUTexture is empty: get returns nullptr. A GPUTexture also becomes empty after
//! SDL_Quit, and one created from a borrowed GPUDevice becomes empty when that device is destroyed. A texture that
//! still exists at SDL_Quit is never released.
//!
//! On failure, a constructor leaves the GPUTexture empty; call SDL_GetError for the reason.
//!
//! get returns the SDL_GPUTexture, for the SDL functions and structures that take one.
//!
//! @warning    A texture created from a borrowed GPUDevice does not keep the device alive.
//! @warning    Do not call SDL_ReleaseGPUTexture on the pointer that get returns.
//! @warning    Do not give a GPUTexture a swapchain texture from SDL_AcquireGPUSwapchainTexture, because it would
//!             release it. Use the swapchain functions of GPUCommandBuffer instead.
//! @see SDL_GPUTexture, SDL_ReleaseGPUTexture

class GPUTexture {
  public:
    //! Creates a texture from a description.
    GPUTexture(GPUDevice const &device, SDL_GPUTextureCreateInfo const &info);

    //! Takes ownership of an existing texture.
    GPUTexture(GPUDevice const &device, SDL_GPUTexture *texture, SDL_GPUTextureCreateInfo const &info = {}) noexcept;

    //! Creates a 2D texture that holds a surface's pixels.
    [[nodiscard]] static GPUTexture createFromSurface(GPUDevice const &device, Surface const &surface,
                                                      GPUTextureFormat format = GPUTextureFormat::INVALID,
                                                      GPUTextureUsageFlags usage = GPUTextureUsageFlags::SAMPLER,
                                                      bool mipmaps = false);

    //! Creates an empty GPUTexture.
    GPUTexture() noexcept;

    //! Destroys the GPUTexture.
    ~GPUTexture();

    GPUTexture(GPUTexture const &) = delete;

    //! Not allowed: a GPUTexture can be moved but not copied.
    GPUTexture &operator=(GPUTexture const &) = delete;

    //! Moves a texture from another GPUTexture.
    GPUTexture(GPUTexture &&other) noexcept;

    //! Replaces the texture with one moved from another GPUTexture.
    GPUTexture &operator=(GPUTexture &&other) noexcept;

    //! Returns the texture.
    SDL_GPUTexture *get() const noexcept;

    //! Tests whether the GPUTexture owns its texture.
    bool owns() const noexcept;

    //! Returns the device that created the texture.
    GPUDevice getDevice() const noexcept;

    //! Returns the description the texture was created with.
    //!
    //! Its props field is always 0, because the properties may no longer exist. Every field is 0 for a swapchain
    //! texture, for a texture that the GPUTexture was given without its description, and for a default-constructed,
    //! reset or moved-from GPUTexture.
    //!
    //! @return The description.
    SDL_GPUTextureCreateInfo const &getInfo() const noexcept { return info_; }

    //! Gives up ownership of the texture and returns it.
    SDL_GPUTexture *release() noexcept;

    //! Releases the texture, leaving the GPUTexture empty.
    void reset() noexcept;

    //! Takes ownership of a different texture.
    void reset(GPUDevice const &device, SDL_GPUTexture *texture, SDL_GPUTextureCreateInfo const &info = {}) noexcept;

    //! Exchanges the textures of two GPUTextures.
    void swap(GPUTexture &other) noexcept;

    //! Exchanges the textures of two GPUTextures.
    //!
    //! Found by argument-dependent lookup, so call it unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param a,b The GPUTextures to exchange
    friend void swap(GPUTexture &a, GPUTexture &b) noexcept { a.swap(b); }

    //! Tests whether the GPUTexture holds a texture.
    //!
    //! A GPUTexture is empty if it was default-constructed, moved from, reset or released. It is also empty after
    //! SDL_Quit, after its borrowed GPUDevice is destroyed, and, for a swapchain texture, once its command buffer is
    //! submitted, cancelled or destroyed.
    //!
    //! @return true if the GPUTexture holds a texture.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Sets the name of the texture, shown by graphics debuggers.
    void setName(char const *name);

    //! Records a command that fills the texture's mip levels from its first level.
    void generateMipmaps(GPUCommandBuffer &commandBuffer);

    //! @name Texture formats
    //! These describe texture formats. They need no device.
    //! @{

    //! Returns the size of a format's texel block, in bytes.
    static std::uint32_t getFormatTexelBlockSize(GPUTextureFormat format) noexcept;

    //! Returns the size of the texels of a given format and size, in bytes.
    static std::uint32_t calculateFormatSize(GPUTextureFormat format, std::uint32_t width, std::uint32_t height,
                                             std::uint32_t depthOrLayerCount) noexcept;

    //! Returns the texture format that matches a pixel format.
    //!
    //! A texture of the returned format holds texels laid out like the pixels of the given format. No error is set
    //! when there is no such texture format.
    //!
    //! @param format The pixel format
    //! @return The texture format, or GPUTextureFormat::INVALID if none matches.
    //! @see SDL_GetGPUTextureFormatFromPixelFormat
    static GPUTextureFormat getFormatFromPixelFormat(SDL_PixelFormat format) noexcept {
        return static_cast<GPUTextureFormat>(SDL_GetGPUTextureFormatFromPixelFormat(format));
    }

    //! Returns the pixel format that matches a texture format.
    //!
    //! Only some three- and four-channel color formats have a matching pixel format; compressed, depth and one- or
    //! two-channel formats have none. No error is set when there is none.
    //!
    //! @param format The texture format
    //! @return The pixel format, or SDL_PIXELFORMAT_UNKNOWN if none matches.
    //! @see SDL_GetPixelFormatFromGPUTextureFormat
    static SDL_PixelFormat getPixelFormatFromFormat(GPUTextureFormat format) noexcept {
        return SDL_GetPixelFormatFromGPUTextureFormat(static_cast<SDL_GPUTextureFormat>(format));
    }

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
