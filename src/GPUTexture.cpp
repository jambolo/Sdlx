#include "GPUTexture.h"

#include <utility>

namespace
{

// Returns a copy of a description without its properties, which the caller may destroy.
SDL_GPUTextureCreateInfo withoutProperties(SDL_GPUTextureCreateInfo info) noexcept
{
    info.props = 0;
    return info;
}

} // anonymous namespace

namespace Sdlx
{

GPUTexture::GPUTexture(SDL_GPUDevice *device, SDL_GPUTextureCreateInfo const &info)
    : device_(device), texture_(SDL_CreateGPUTexture(device, &info)), info_(withoutProperties(info))
{
    if (texture_ == nullptr)
    {
        device_ = nullptr;
        info_ = SDL_GPUTextureCreateInfo{};
    }
}

GPUTexture::GPUTexture(SDL_GPUDevice *device, SDL_GPUTexture *texture, SDL_GPUTextureCreateInfo const &info) noexcept
    : device_(texture != nullptr ? device : nullptr), texture_(texture),
      info_(texture != nullptr ? withoutProperties(info) : SDL_GPUTextureCreateInfo{})
{
}

GPUTexture::GPUTexture(GPUTexture &&other) noexcept : device_(other.device_), texture_(other.texture_), info_(other.info_)
{
    other.device_ = nullptr;
    other.texture_ = nullptr;
    other.info_ = SDL_GPUTextureCreateInfo{};
}

// Self-move leaves the texture alone: reset does nothing when given the texture it already holds.
GPUTexture &GPUTexture::operator=(GPUTexture &&other) noexcept
{
    if (this != &other)
    {
        SDL_GPUDevice *device = other.device_;
        SDL_GPUTextureCreateInfo const info = other.info_;
        SDL_GPUTexture *texture = other.release();
        reset(device, texture, info);
    }
    return *this;
}

SDL_GPUTexture *GPUTexture::release() noexcept
{
    SDL_GPUTexture *texture = texture_;
    device_ = nullptr;
    texture_ = nullptr;
    info_ = SDL_GPUTextureCreateInfo{};
    return texture;
}

void GPUTexture::reset(SDL_GPUDevice *device /* = nullptr */, SDL_GPUTexture *texture /* = nullptr */,
                       SDL_GPUTextureCreateInfo const &info /* = {} */) noexcept
{
    if (texture != texture_)
    {
        SDL_GPUDevice *oldDevice = device_;
        SDL_GPUTexture *oldTexture = texture_;
        device_ = texture != nullptr ? device : nullptr;
        texture_ = texture;
        info_ = texture != nullptr ? withoutProperties(info) : SDL_GPUTextureCreateInfo{};
        destroy(oldDevice, oldTexture);
    }
}

void GPUTexture::swap(GPUTexture &other) noexcept
{
    std::swap(device_, other.device_);
    std::swap(texture_, other.texture_);
    std::swap(info_, other.info_);
}

void GPUTexture::setName(char const *name)
{
    if (texture_ != nullptr)
    {
        SDL_SetGPUTextureName(device_, texture_, name);
    }
}

void GPUTexture::destroy(SDL_GPUDevice *device, SDL_GPUTexture *texture) noexcept
{
    if (texture != nullptr)
    {
        SDL_ReleaseGPUTexture(device, texture);
    }
}

} // namespace Sdlx
