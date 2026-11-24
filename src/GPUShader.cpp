#include "GPUShader.h"

#include <utility>

namespace
{

// Returns a copy of a description without its pointers and properties, since what they point to may be freed.
SDL_GPUShaderCreateInfo withoutPointers(SDL_GPUShaderCreateInfo info) noexcept
{
    info.code = nullptr;
    info.entrypoint = nullptr;
    info.props = 0;
    return info;
}

} // anonymous namespace

namespace Sdlx
{

GPUShader::GPUShader(SDL_GPUDevice *device, SDL_GPUShaderCreateInfo const &info)
    : device_(device), shader_(SDL_CreateGPUShader(device, &info)), info_(withoutPointers(info))
{
    if (shader_ == nullptr)
    {
        device_ = nullptr;
        info_ = SDL_GPUShaderCreateInfo{};
    }
}

GPUShader::GPUShader(SDL_GPUDevice *device, SDL_GPUShader *shader, SDL_GPUShaderCreateInfo const &info) noexcept
    : device_(shader != nullptr ? device : nullptr), shader_(shader),
      info_(shader != nullptr ? withoutPointers(info) : SDL_GPUShaderCreateInfo{})
{
}

GPUShader::GPUShader(GPUShader &&other) noexcept : device_(other.device_), shader_(other.shader_), info_(other.info_)
{
    other.device_ = nullptr;
    other.shader_ = nullptr;
    other.info_ = SDL_GPUShaderCreateInfo{};
}

// Self-move leaves the shader alone: reset does nothing when given the shader it already holds.
GPUShader &GPUShader::operator=(GPUShader &&other) noexcept
{
    if (this != &other)
    {
        SDL_GPUDevice *device = other.device_;
        SDL_GPUShaderCreateInfo const info = other.info_;
        SDL_GPUShader *shader = other.release();
        reset(device, shader, info);
    }
    return *this;
}

SDL_GPUShader *GPUShader::release() noexcept
{
    SDL_GPUShader *shader = shader_;
    device_ = nullptr;
    shader_ = nullptr;
    info_ = SDL_GPUShaderCreateInfo{};
    return shader;
}

void GPUShader::reset(SDL_GPUDevice *device /* = nullptr */, SDL_GPUShader *shader /* = nullptr */,
                      SDL_GPUShaderCreateInfo const &info /* = {} */) noexcept
{
    if (shader != shader_)
    {
        SDL_GPUDevice *oldDevice = device_;
        SDL_GPUShader *oldShader = shader_;
        device_ = shader != nullptr ? device : nullptr;
        shader_ = shader;
        info_ = shader != nullptr ? withoutPointers(info) : SDL_GPUShaderCreateInfo{};
        destroy(oldDevice, oldShader);
    }
}

void GPUShader::swap(GPUShader &other) noexcept
{
    std::swap(device_, other.device_);
    std::swap(shader_, other.shader_);
    std::swap(info_, other.info_);
}

void GPUShader::destroy(SDL_GPUDevice *device, SDL_GPUShader *shader) noexcept
{
    if (shader != nullptr)
    {
        SDL_ReleaseGPUShader(device, shader);
    }
}

} // namespace Sdlx
