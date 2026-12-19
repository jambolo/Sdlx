#include "GPUTexture.h"

#include "GPUCommandBuffer.h"
#include "GPUCommandBufferState.h"
#include "GPUUploader.h"
#include "Surface.h"

#include <cstdint>
#include <utility>

namespace {

// Returns a copy of a description without its properties, which the caller may destroy.
SDL_GPUTextureCreateInfo withoutProperties(SDL_GPUTextureCreateInfo info) noexcept {
    info.props = 0;
    return info;
}

// SDL raises a release assertion for any format outside this range.
bool knownFormat(Sdlx::GPUTextureFormat format) noexcept {
    if (format >= Sdlx::GPUTextureFormat::A8_UNORM && format <= Sdlx::GPUTextureFormat::ASTC_12X12_FLOAT) {
        return true;
    }
    return SDL_InvalidParamError("format");
}

} // anonymous namespace

namespace Sdlx {

//! @details A texel block is one texel in an uncompressed format, and the block of texels that is compressed as a unit
//! (often 4 by 4) in a compressed format. Data uploaded to a texture is laid out in whole blocks.
//!
//! It fails for GPUTextureFormat::INVALID and for a format that SDL 3.4 doesn't define, including one added by a
//! later SDL version.
//!
//! @param format The texture format
//! @return The size of a texel block in bytes, or 0 on failure; call SDL_GetError for the reason.
//! @see SDL_GPUTextureFormatTexelBlockSize
std::uint32_t GPUTexture::getFormatTexelBlockSize(GPUTextureFormat format) noexcept {
    return knownFormat(format) ? SDL_GPUTextureFormatTexelBlockSize(static_cast<SDL_GPUTextureFormat>(format)) : 0;
}

//! @details It gives the size of tightly packed data for one mip level: for a compressed format, the width and height
//! are rounded up to whole texel blocks.
//!
//! It fails for GPUTextureFormat::INVALID and for a format that SDL 3.4 doesn't define, including one added by a
//! later SDL version.
//!
//! @param format The texture format
//! @param width,height The size, in texels
//! @param depthOrLayerCount The depth of a 3D texture, or the number of layers
//! @return The size in bytes, or 0 on failure; call SDL_GetError for the reason.
//! @note   The size is computed as a std::uint32_t and can overflow for very large textures.
//! @see SDL_CalculateGPUTextureFormatSize
std::uint32_t GPUTexture::calculateFormatSize(GPUTextureFormat format, std::uint32_t width, std::uint32_t height,
                                              std::uint32_t depthOrLayerCount) noexcept {
    return knownFormat(format) ? SDL_CalculateGPUTextureFormatSize(static_cast<SDL_GPUTextureFormat>(format), width,
                                                                   height, depthOrLayerCount)
                               : 0;
}

//! @details The texture has the surface's size, one layer and one mip level. If mipmaps is true, it has a full chain of
//! mip levels instead, generated on the GPU from the surface's pixels, and its usage gains
//! GPUTextureUsageFlags::SAMPLER and GPUTextureUsageFlags::COLOR_TARGET.
//!
//! The pixels are converted to the texture format when the surface's format differs; the surface is unchanged. They
//! are copied before the function returns, so the surface can be changed or destroyed afterward. The upload is
//! submitted to the GPU but not waited for: command buffers acquired afterward see the pixels.
//!
//! It fails if the device or the surface is empty, if the texture format has no matching pixel format (see
//! getPixelFormatFromFormat), or if the device can't create 2D textures of that format with the usage.
//!
//! @param device The device that creates the texture
//! @param surface The surface whose pixels fill the texture
//! @param format The texture format. GPUTextureFormat::INVALID, the default, selects the format that matches the
//! surface's, if the device supports it, and GPUTextureFormat::R8G8B8A8_UNORM otherwise.
//! @param usage The usage flags of the texture, combined with |
//! @param mipmaps true to generate a full chain of mip levels
//! @return The texture, or an empty GPUTexture on failure; call SDL_GetError for the reason.
//! @see SDL_CreateGPUTexture, SDL_UploadToGPUTexture, SDL_GenerateMipmapsForGPUTexture
GPUTexture GPUTexture::createFromSurface(GPUDevice const &device, Surface const &surface, GPUTextureFormat format,
                                         GPUTextureUsageFlags usage, bool mipmaps) {
    if (!device) {
        SDL_SetError("Invalid GPU device");
        return GPUTexture();
    }
    if (!surface || surface.get() == nullptr) {
        SDL_InvalidParamError("surface");
        return GPUTexture();
    }
    GPUTextureUsageFlags const finalUsage =
        usage | (mipmaps ? GPUTextureUsageFlags::SAMPLER | GPUTextureUsageFlags::COLOR_TARGET : GPUTextureUsageFlags{});
    if (format == GPUTextureFormat::INVALID) {
        GPUTextureFormat const candidate = getFormatFromPixelFormat(surface.get()->format);
        if (candidate != GPUTextureFormat::INVALID &&
            device.textureSupportsFormat(candidate, GPUTextureType::T2D, finalUsage)) {
            format = candidate;
        } else {
            format = GPUTextureFormat::R8G8B8A8_UNORM;
        }
    }
    SDL_PixelFormat const pixelFormat = getPixelFormatFromFormat(format);
    if (pixelFormat == SDL_PIXELFORMAT_UNKNOWN) {
        SDL_SetError("The texture format has no matching pixel format");
        return GPUTexture();
    }
    if (!device.textureSupportsFormat(format, GPUTextureType::T2D, finalUsage)) {
        SDL_SetError("The device doesn't support the texture format for this usage");
        return GPUTexture();
    }
    std::uint32_t const w = static_cast<std::uint32_t>(surface.get()->w);
    std::uint32_t const h = static_cast<std::uint32_t>(surface.get()->h);
    std::uint32_t levels = 1;
    if (mipmaps) {
        for (std::uint32_t largest = (w > h ? w : h); largest > 1; largest /= 2) {
            ++levels;
        }
    }
    GPUTexture texture(device,
                       SDL_GPUTextureCreateInfo{SDL_GPU_TEXTURETYPE_2D, static_cast<SDL_GPUTextureFormat>(format),
                                                static_cast<SDL_GPUTextureUsageFlags>(finalUsage), w, h, 1, levels,
                                                SDL_GPU_SAMPLECOUNT_1, 0});
    if (!texture) {
        return GPUTexture();
    }
    Surface source = (surface.get()->format == pixelFormat) ? surface : surface.converted(pixelFormat);
    if (!source) {
        return GPUTexture();
    }
    Surface::Lock lock(source);
    if (!lock) {
        return GPUTexture();
    }
    GPUUploader uploader(device, calculateFormatSize(format, w, h, 1));
    if (!uploader.queueTexture(texture, SDL_GPUTextureRegion{nullptr, 0, 0, 0, 0, 0, w, h, 1}, source.get()->pixels,
                               static_cast<std::uint32_t>(source.get()->pitch))) {
        return GPUTexture();
    }
    GPUDevice sharedDevice = device; // a share; acquireCommandBuffer isn't const
    GPUCommandBuffer commands = sharedDevice.acquireCommandBuffer();
    if (!commands || !uploader.record(commands)) {
        return GPUTexture();
    }
    if (levels > 1) {
        texture.generateMipmaps(commands);
    }
    if (!commands.submit()) {
        return GPUTexture();
    }
    return texture;
}

//! @details The contents of the texture are undefined until they are written. Test a combination of format, type and
//! usage with GPUDevice::textureSupportsFormat before relying on it. GPUDevice::createTexture does the same.
//!
//! On failure, the GPUTexture is empty; call SDL_GetError for the reason.
//!
//! @param device The device that creates the texture
//! @param info The description of the texture: its type, format, usage flags, size, number of layers or depth, number
//! of mip levels and sample count
//! @see SDL_CreateGPUTexture
GPUTexture::GPUTexture(GPUDevice const &device, SDL_GPUTextureCreateInfo const &info) : info_{} {
    texture_ = SDL_CreateGPUTexture(device.get(), &info);
    if (texture_ != nullptr) {
        device_ = device;
        info_ = withoutProperties(info);
    }
}

//! @details The GPUTexture releases the texture when it is destroyed. If the texture is nullptr or the device is empty,
//! the GPUTexture is empty; a texture given with an empty device is never released.
//!
//! @param device The device that created the texture
//! @param texture The texture to own, or nullptr
//! @param info The description the texture was created with, returned by getInfo; leave it out if it isn't known
//! @warning   Do not call SDL_ReleaseGPUTexture on the texture afterward.
//! @warning   The device must be the one that created the texture.
GPUTexture::GPUTexture(GPUDevice const &device, SDL_GPUTexture *texture, SDL_GPUTextureCreateInfo const &info) noexcept
    : info_{} {
    if (texture != nullptr && device.get() != nullptr) {
        device_ = device;
        texture_ = texture;
        info_ = withoutProperties(info);
    }
}

// A borrowed swapchain texture of a command buffer: never released, empty once the buffer is finished.
GPUTexture::GPUTexture(GPUDevice const &device, SDL_GPUTexture *texture,
                       std::shared_ptr<detail::GPUCommandBufferState> scope) noexcept
    : info_{} {
    if (texture != nullptr && device.get() != nullptr) {
        device_ = device;
        texture_ = texture;
        scope_ = std::move(scope);
    }
}

//! @details get returns nullptr, and every field of getInfo is 0.
GPUTexture::GPUTexture() noexcept : info_{} {}

//! @details It releases the texture, if it owns one. The texture is freed once the GPU has finished with it. A
//! swapchain texture is not released.
//! @see SDL_ReleaseGPUTexture
GPUTexture::~GPUTexture() {
    if (scope_ == nullptr) {
        if (SDL_GPUTexture *texture = get()) {
            SDL_ReleaseGPUTexture(device_.get(), texture);
        }
    }
}

//! @details other is left empty.
//! @param other The GPUTexture to move from
GPUTexture::GPUTexture(GPUTexture &&other) noexcept
    : device_(std::move(other.device_)), texture_(std::exchange(other.texture_, nullptr)),
      info_(std::exchange(other.info_, SDL_GPUTextureCreateInfo{})), scope_(std::move(other.scope_)) {}

//! @details The texture this GPUTexture owned before is released, and other is left empty. Moving a GPUTexture to
//! itself keeps its texture.
//! @param other The GPUTexture to move from
//! @return This GPUTexture.
GPUTexture &GPUTexture::operator=(GPUTexture &&other) noexcept {
    if (this != &other) {
        GPUTexture moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @details The GPUTexture keeps ownership of the texture, so do not call SDL_ReleaseGPUTexture on the pointer.
//! @return The texture, or nullptr if the GPUTexture is empty.
SDL_GPUTexture *GPUTexture::get() const noexcept {
    return device_.get() != nullptr && (scope_ == nullptr || scope_->pending) ? texture_ : nullptr;
}

//! @details It returns false for an empty GPUTexture, and for a swapchain texture, which belongs to its window.
//! @return true if the GPUTexture holds a texture that it releases.
bool GPUTexture::owns() const noexcept { return scope_ == nullptr && get() != nullptr; }

//! @details The result shares the device with the GPUTexture. It is empty if the GPUTexture is empty.
//! @return The device, or an empty GPUDevice.
GPUDevice GPUTexture::getDevice() const noexcept { return device_; }

//! @details The GPUTexture becomes empty and no longer releases the texture; the caller must release it with
//! SDL_ReleaseGPUTexture. A swapchain texture is the exception: it belongs to its window, so do not release it.
//! @warning   SDL_ReleaseGPUTexture needs the device. Call getDevice before release and keep that GPUDevice until the
//!            texture is released, because the device may be destroyed when the GPUTexture lets go of it.
//! @return The texture, or nullptr if the GPUTexture was empty.
SDL_GPUTexture *GPUTexture::release() noexcept {
    SDL_GPUTexture *result = get();
    texture_ = nullptr;
    info_ = SDL_GPUTextureCreateInfo{};
    scope_.reset();
    device_.reset();
    return result;
}

//! @details The texture is freed once the GPU has finished with it. A swapchain texture is not released.
//! @see SDL_ReleaseGPUTexture
void GPUTexture::reset() noexcept {
    GPUTexture empty;
    swap(empty);
}

//! @details The texture held before is released, unless it is a swapchain texture. Giving the texture that the
//! GPUTexture already holds does nothing. If the new texture is nullptr or the device is empty, the GPUTexture becomes
//! empty; a texture given with an empty device is never released.
//!
//! @param device The device that created the texture
//! @param texture The texture to own, or nullptr
//! @param info The description the texture was created with, returned by getInfo; leave it out if it isn't known
//! @warning   Do not call SDL_ReleaseGPUTexture on the texture afterward.
//! @warning   The device must be the one that created the texture.
void GPUTexture::reset(GPUDevice const &device, SDL_GPUTexture *texture,
                       SDL_GPUTextureCreateInfo const &info) noexcept {
    if (texture != texture_) {
        GPUTexture adopted(device, texture, info);
        swap(adopted);
    }
}

//! @details Their devices and descriptions are exchanged too.
//! @param other The GPUTexture to exchange with
void GPUTexture::swap(GPUTexture &other) noexcept {
    device_.swap(other.device_);
    std::swap(texture_, other.texture_);
    std::swap(info_, other.info_);
    scope_.swap(other.scope_);
}

//! @details It does nothing if the GPUTexture is empty.
//! @param name The name, in UTF-8
//! @note   The name may be slow to set, and is ignored by some drivers. Set it once, not every frame.
//! @see SDL_SetGPUTextureName
void GPUTexture::setName(char const *name) {
    if (SDL_GPUTexture *texture = get()) {
        SDL_SetGPUTextureName(device_.get(), texture, name);
    }
}

//! @details Each mip level after the first is filled with a smaller copy of the level before it, when the command
//! buffer runs. Fill the first level before this command, for example with a GPUUploader recorded earlier in the same
//! command buffer.
//!
//! The command can't be recorded inside a pass, so the GPURenderPass or GPUCopyPass that is open on the command buffer,
//! if any, is ended first. Nothing is recorded if the GPUTexture or the command buffer is empty.
//!
//! @param commandBuffer The command buffer to record the command in
//! @note   The texture needs more than one mip level, and both GPUTextureUsageFlags::SAMPLER and
//!         GPUTextureUsageFlags::COLOR_TARGET usage.
//! @see SDL_GenerateMipmapsForGPUTexture
void GPUTexture::generateMipmaps(GPUCommandBuffer &commandBuffer) {
    commandBuffer.endPass();
    SDL_GenerateMipmapsForGPUTexture(commandBuffer.get(), get());
}

} // namespace Sdlx
