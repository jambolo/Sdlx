#include "GPUTexture.h"

#include "GPUCommandBuffer.h"
#include "GPUCommandBufferState.h"
#include "GPUUploader.h"
#include "Surface.h"

#include <utility>

namespace
{

// Returns a copy of a description without its properties, which the caller may destroy.
SDL_GPUTextureCreateInfo withoutProperties(SDL_GPUTextureCreateInfo info) noexcept
{
    info.props = 0;
    return info;
}

// SDL raises a release assertion for any format outside this range.
bool knownFormat(SDL_GPUTextureFormat format) noexcept
{
    if (static_cast<int>(format) >= static_cast<int>(SDL_GPU_TEXTUREFORMAT_A8_UNORM) &&
        static_cast<int>(format) <= static_cast<int>(SDL_GPU_TEXTUREFORMAT_ASTC_12x12_FLOAT))
    {
        return true;
    }
    return SDL_InvalidParamError("format");
}

} // anonymous namespace

namespace Sdlx
{

//! @details It returns 0 with `Parameter 'format' is invalid` for SDL_GPU_TEXTUREFORMAT_INVALID or a value past the
//! formats SDL 3.4 defines (a format added by a newer SDL is refused until Sdlx moves the bound).
//! @param	format	The texture format
//! @return	The bytes per texel block
//! @see SDL_GPUTextureFormatTexelBlockSize
Uint32 GPUTexture::getFormatTexelBlockSize(SDL_GPUTextureFormat format) noexcept
{
    return knownFormat(format) ? SDL_GPUTextureFormatTexelBlockSize(format) : 0;
}

//! @details It returns 0 with `Parameter 'format' is invalid` for SDL_GPU_TEXTUREFORMAT_INVALID or a value past the
//! formats SDL 3.4 defines (a format added by a newer SDL is refused until Sdlx moves the bound).
//! @param	format				The texture format
//! @param	width,height		The size in texels
//! @param	depthOrLayerCount	The depth or the layer count
//! @note   The product can overflow Uint32.
//! @return	The size in bytes
//! @see SDL_CalculateGPUTextureFormatSize
Uint32 GPUTexture::calculateFormatSize(SDL_GPUTextureFormat format, Uint32 width, Uint32 height,
                                       Uint32 depthOrLayerCount) noexcept
{
    return knownFormat(format) ? SDL_CalculateGPUTextureFormatSize(format, width, height, depthOrLayerCount) : 0;
}

//! @details The texture has one mip level, unless mipmaps is true: then a full chain is generated on the GPU, and the
//! usage gains SDL_GPU_TEXTUREUSAGE_SAMPLER and SDL_GPU_TEXTUREUSAGE_COLOR_TARGET. The surface is converted to the
//! pixel format matching the texture format when it differs.
//! @param	device	The device that creates the texture
//! @param	surface	The surface to take the pixels from
//! @param	format	The texture format. By default it is the surface's own format when the device supports it, else
//!					SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM.
//! @param	usage	The usage flags of the texture
//! @param	mipmaps	True to generate a full mip chain
//! @return	The texture, or an empty GPUTexture on failure; call SDL_GetError for the reason.
//! @note   The upload is submitted but not waited for. Command buffers acquired afterwards see the data.
//! @see SDL_CreateGPUTexture, SDL_UploadToGPUTexture, SDL_GenerateMipmapsForGPUTexture
GPUTexture GPUTexture::createFromSurface(GPUDevice const &device, Surface const &surface, SDL_GPUTextureFormat format,
                                         SDL_GPUTextureUsageFlags usage, bool mipmaps)
{
    if (!device)
    {
        SDL_SetError("Invalid GPU device");
        return GPUTexture();
    }
    if (!surface || surface.get() == nullptr)
    {
        SDL_InvalidParamError("surface");
        return GPUTexture();
    }
    SDL_GPUTextureUsageFlags const finalUsage =
        usage | (mipmaps ? (SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET) : 0);
    if (format == SDL_GPU_TEXTUREFORMAT_INVALID)
    {
        SDL_GPUTextureFormat const candidate = getFormatFromPixelFormat(surface.get()->format);
        if (candidate != SDL_GPU_TEXTUREFORMAT_INVALID &&
            device.textureSupportsFormat(candidate, SDL_GPU_TEXTURETYPE_2D, finalUsage))
        {
            format = candidate;
        }
        else
        {
            format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        }
    }
    SDL_PixelFormat const pixelFormat = getPixelFormatFromFormat(format);
    if (pixelFormat == SDL_PIXELFORMAT_UNKNOWN)
    {
        SDL_SetError("The texture format has no matching pixel format");
        return GPUTexture();
    }
    if (!device.textureSupportsFormat(format, SDL_GPU_TEXTURETYPE_2D, finalUsage))
    {
        SDL_SetError("The device doesn't support the texture format for this usage");
        return GPUTexture();
    }
    Uint32 const w = static_cast<Uint32>(surface.get()->w);
    Uint32 const h = static_cast<Uint32>(surface.get()->h);
    Uint32 levels = 1;
    if (mipmaps)
    {
        for (Uint32 largest = (w > h ? w : h); largest > 1; largest /= 2)
        {
            ++levels;
        }
    }
    GPUTexture texture(device, SDL_GPUTextureCreateInfo{SDL_GPU_TEXTURETYPE_2D, format, finalUsage, w, h, 1, levels,
                                                        SDL_GPU_SAMPLECOUNT_1, 0});
    if (!texture)
    {
        return GPUTexture();
    }
    Surface source = (surface.get()->format == pixelFormat) ? surface : surface.converted(pixelFormat);
    if (!source)
    {
        return GPUTexture();
    }
    Surface::Lock lock(source);
    if (!lock)
    {
        return GPUTexture();
    }
    GPUUploader uploader(device, calculateFormatSize(format, w, h, 1));
    if (!uploader.queueTexture(texture, SDL_GPUTextureRegion{nullptr, 0, 0, 0, 0, 0, w, h, 1}, source.get()->pixels,
                               static_cast<Uint32>(source.get()->pitch)))
    {
        return GPUTexture();
    }
    GPUDevice sharedDevice = device; // a share; acquireCommandBuffer isn't const
    GPUCommandBuffer commands = sharedDevice.acquireCommandBuffer();
    if (!commands || !uploader.record(commands))
    {
        return GPUTexture();
    }
    if (levels > 1)
    {
        texture.generateMipmaps(commands);
    }
    if (!commands.submit())
    {
        return GPUTexture();
    }
    return texture;
}

//! @details On failure, the GPUTexture owns nothing; call SDL_GetError for the reason.
//! @param	device	The device that creates the texture (see also GPUDevice::createTexture)
//! @param	info	The description of the texture
//! @note   The contents of the texture are undefined until they are written.
//! @see SDL_CreateGPUTexture
GPUTexture::GPUTexture(GPUDevice const &device, SDL_GPUTextureCreateInfo const &info) : info_{}
{
    texture_ = SDL_CreateGPUTexture(device.get(), &info);
    if (texture_ != nullptr)
    {
        device_ = device;
        info_ = withoutProperties(info);
    }
}

//! @param	device	The device that created the texture
//! @param	texture	The texture to own. It may be nullptr.
//! @param	info	The description the texture was created with, if known, for getInfo
//! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUTexture.
//! @warning   The device must be the device that created the texture. A non-null texture with an empty device is
//!            not kept and leaks.
GPUTexture::GPUTexture(GPUDevice const &device, SDL_GPUTexture *texture, SDL_GPUTextureCreateInfo const &info) noexcept
    : info_{}
{
    if (texture != nullptr && device.get() != nullptr)
    {
        device_ = device;
        texture_ = texture;
        info_ = withoutProperties(info);
    }
}

// A borrowed swapchain texture of a command buffer: never released, empty once the buffer is finished.
GPUTexture::GPUTexture(GPUDevice const &device, SDL_GPUTexture *texture,
                       std::shared_ptr<detail::GPUCommandBufferState> scope) noexcept
    : info_{}
{
    if (texture != nullptr && device.get() != nullptr)
    {
        device_ = device;
        texture_ = texture;
        scope_ = std::move(scope);
    }
}

GPUTexture::GPUTexture() noexcept : info_{} {}

//! @details A borrowed swapchain texture is not released.
//! @see SDL_ReleaseGPUTexture
GPUTexture::~GPUTexture()
{
    if (scope_ == nullptr)
    {
        if (SDL_GPUTexture *texture = get())
        {
            SDL_ReleaseGPUTexture(device_.get(), texture);
        }
    }
}

//! @param	other	The GPUTexture to take the texture from
GPUTexture::GPUTexture(GPUTexture &&other) noexcept
    : device_(std::move(other.device_)), texture_(std::exchange(other.texture_, nullptr)),
      info_(std::exchange(other.info_, SDL_GPUTextureCreateInfo{})), scope_(std::move(other.scope_))
{
}

//! @param	other	The GPUTexture to take the texture from
//! @return	This GPUTexture
GPUTexture &GPUTexture::operator=(GPUTexture &&other) noexcept
{
    if (this != &other)
    {
        GPUTexture moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @note   The returned pointer is borrowed. Do not call SDL_ReleaseGPUTexture on it.
//! @return	The texture, or nullptr
SDL_GPUTexture *GPUTexture::get() const noexcept
{
    return device_.get() != nullptr && (scope_ == nullptr || scope_->pending) ? texture_ : nullptr;
}

//! @return	true if the texture is owned
bool GPUTexture::owns() const noexcept
{
    return scope_ == nullptr && get() != nullptr;
}

//! @return	The device
GPUDevice GPUTexture::getDevice() const noexcept
{
    return device_;
}

//! @note   Ownership is transferred. The caller must call SDL_ReleaseGPUTexture on the returned pointer. For a
//!         borrowed texture the pointer carries no ownership: don't release it.
//! @warning   Call getDevice first and keep that GPUDevice until the raw release, because release drops the
//!            texture's share and may destroy the device.
//! @return	The texture, or nullptr
SDL_GPUTexture *GPUTexture::release() noexcept
{
    SDL_GPUTexture *result = get();
    texture_ = nullptr;
    info_ = SDL_GPUTextureCreateInfo{};
    scope_.reset();
    device_.reset();
    return result;
}

//! @details A borrowed swapchain texture is not released.
//! @see SDL_ReleaseGPUTexture
void GPUTexture::reset() noexcept
{
    GPUTexture empty;
    swap(empty);
}

//! @param	device	The device that created the texture
//! @param	texture	The texture to own. It may be nullptr.
//! @param	info	The description the texture was created with, if known, for getInfo
//! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUTexture.
//! @warning   The device must be the device that created the texture. A non-null texture with an empty device is
//!            not kept and leaks.
void GPUTexture::reset(GPUDevice const &device, SDL_GPUTexture *texture, SDL_GPUTextureCreateInfo const &info) noexcept
{
    if (texture != texture_)
    {
        GPUTexture adopted(device, texture, info);
        swap(adopted);
    }
}

//! @param	other	The GPUTexture to exchange with
void GPUTexture::swap(GPUTexture &other) noexcept
{
    device_.swap(other.device_);
    std::swap(texture_, other.texture_);
    std::swap(info_, other.info_);
    scope_.swap(other.scope_);
}

//! @details It does nothing if no texture is owned.
//! @param	name	The name, in UTF-8
//! @note   The name may be slow to set, and is ignored by some drivers. Set it once, not every frame.
//! @see SDL_SetGPUTextureName
void GPUTexture::setName(char const *name)
{
    if (SDL_GPUTexture *texture = get())
    {
        SDL_SetGPUTextureName(device_.get(), texture, name);
    }
}

//! @details It records outside any pass, so it ends the command buffer's open tracked pass first.
//! @param	commandBuffer	The command buffer
//! @note   The texture needs more than one level, and SDL_GPU_TEXTUREUSAGE_SAMPLER and
//!         SDL_GPU_TEXTUREUSAGE_COLOR_TARGET usage.
//! @see SDL_GenerateMipmapsForGPUTexture
void GPUTexture::generateMipmaps(GPUCommandBuffer &commandBuffer)
{
    commandBuffer.endPass();
    SDL_GenerateMipmapsForGPUTexture(commandBuffer.get(), get());
}

} // namespace Sdlx
