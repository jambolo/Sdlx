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

GPUTexture::GPUTexture() noexcept : info_{} {}

GPUTexture::~GPUTexture()
{
    if (SDL_GPUTexture *texture = get())
    {
        SDL_ReleaseGPUTexture(device_.get(), texture);
    }
}

GPUTexture::GPUTexture(GPUTexture &&other) noexcept
    : device_(std::move(other.device_)), texture_(std::exchange(other.texture_, nullptr)),
      info_(std::exchange(other.info_, SDL_GPUTextureCreateInfo{}))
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
    return device_.get() != nullptr ? texture_ : nullptr;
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
}

void GPUTexture::setName(char const *name)
{
    if (SDL_GPUTexture *texture = get())
    {
        SDL_SetGPUTextureName(device_.get(), texture, name);
    }
}

} // namespace Sdlx
