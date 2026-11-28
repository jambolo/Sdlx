#include "GPUTexture.h"

#include "GPUCommandBuffer.h"
#include "GPUCommandBufferState.h"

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

Uint32 GPUTexture::getFormatTexelBlockSize(SDL_GPUTextureFormat format) noexcept
{
    return knownFormat(format) ? SDL_GPUTextureFormatTexelBlockSize(format) : 0;
}

Uint32 GPUTexture::calculateFormatSize(SDL_GPUTextureFormat format, Uint32 width, Uint32 height,
                                       Uint32 depthOrLayerCount) noexcept
{
    return knownFormat(format) ? SDL_CalculateGPUTextureFormatSize(format, width, height, depthOrLayerCount) : 0;
}

GPUTexture::GPUTexture(GPUDevice const &device, SDL_GPUTextureCreateInfo const &info) : info_{}
{
    texture_ = SDL_CreateGPUTexture(device.get(), &info);
    if (texture_ != nullptr)
    {
        device_ = device;
        info_ = withoutProperties(info);
    }
}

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

GPUTexture::GPUTexture(GPUTexture &&other) noexcept
    : device_(std::move(other.device_)), texture_(std::exchange(other.texture_, nullptr)),
      info_(std::exchange(other.info_, SDL_GPUTextureCreateInfo{})), scope_(std::move(other.scope_))
{
}

GPUTexture &GPUTexture::operator=(GPUTexture &&other) noexcept
{
    if (this != &other)
    {
        GPUTexture moved(std::move(other));
        swap(moved);
    }
    return *this;
}

SDL_GPUTexture *GPUTexture::get() const noexcept
{
    return device_.get() != nullptr && (scope_ == nullptr || scope_->pending) ? texture_ : nullptr;
}

bool GPUTexture::owns() const noexcept
{
    return scope_ == nullptr && get() != nullptr;
}

GPUDevice GPUTexture::getDevice() const noexcept
{
    return device_;
}

SDL_GPUTexture *GPUTexture::release() noexcept
{
    SDL_GPUTexture *result = get();
    texture_ = nullptr;
    info_ = SDL_GPUTextureCreateInfo{};
    scope_.reset();
    device_.reset();
    return result;
}

void GPUTexture::reset() noexcept
{
    GPUTexture empty;
    swap(empty);
}

void GPUTexture::reset(GPUDevice const &device, SDL_GPUTexture *texture, SDL_GPUTextureCreateInfo const &info) noexcept
{
    if (texture != texture_)
    {
        GPUTexture adopted(device, texture, info);
        swap(adopted);
    }
}

void GPUTexture::swap(GPUTexture &other) noexcept
{
    device_.swap(other.device_);
    std::swap(texture_, other.texture_);
    std::swap(info_, other.info_);
    scope_.swap(other.scope_);
}

void GPUTexture::setName(char const *name)
{
    if (SDL_GPUTexture *texture = get())
    {
        SDL_SetGPUTextureName(device_.get(), texture, name);
    }
}

void GPUTexture::generateMipmaps(GPUCommandBuffer &commandBuffer)
{
    commandBuffer.endPass();
    SDL_GenerateMipmapsForGPUTexture(commandBuffer.get(), get());
}

} // namespace Sdlx
