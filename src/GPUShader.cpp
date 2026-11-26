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

GPUShader::GPUShader(GPUDevice const &device, SDL_GPUShaderCreateInfo const &info) : info_{}
{
    shader_ = SDL_CreateGPUShader(device.get(), &info);
    if (shader_ != nullptr)
    {
        device_ = device;
        info_ = withoutPointers(info);
    }
}

GPUShader::GPUShader(GPUDevice const &device, SDL_GPUShader *shader, SDL_GPUShaderCreateInfo const &info) noexcept
    : info_{}
{
    if (shader != nullptr && device.get() != nullptr)
    {
        device_ = device;
        shader_ = shader;
        info_ = withoutPointers(info);
    }
}

GPUShader::GPUShader() noexcept : info_{} {}

GPUShader::~GPUShader()
{
    if (SDL_GPUShader *shader = get())
    {
        SDL_ReleaseGPUShader(device_.get(), shader);
    }
}

GPUShader::GPUShader(GPUShader &&other) noexcept
    : device_(std::move(other.device_)), shader_(std::exchange(other.shader_, nullptr)),
      info_(std::exchange(other.info_, SDL_GPUShaderCreateInfo{}))
{
}

// Self-move leaves the shader alone.
GPUShader &GPUShader::operator=(GPUShader &&other) noexcept
{
    if (this != &other)
    {
        GPUShader moved(std::move(other));
        swap(moved);
    }
    return *this;
}

SDL_GPUShader *GPUShader::get() const noexcept
{
    return device_.get() != nullptr ? shader_ : nullptr;
}

GPUDevice GPUShader::getDevice() const noexcept
{
    return device_;
}

SDL_GPUShader *GPUShader::release() noexcept
{
    SDL_GPUShader *result = get();
    shader_ = nullptr;
    info_ = SDL_GPUShaderCreateInfo{};
    device_.reset();
    return result;
}

void GPUShader::reset() noexcept
{
    GPUShader empty;
    swap(empty);
}

void GPUShader::reset(GPUDevice const &device, SDL_GPUShader *shader,
                      SDL_GPUShaderCreateInfo const &info /* = {} */) noexcept
{
    if (shader != shader_)
    {
        GPUShader adopted(device, shader, info);
        swap(adopted);
    }
}

void GPUShader::swap(GPUShader &other) noexcept
{
    device_.swap(other.device_);
    std::swap(shader_, other.shader_);
    std::swap(info_, other.info_);
}

} // namespace Sdlx
