#include "GPUSampler.h"

#include <utility>

namespace
{

// Returns a copy of a description without its properties, which the caller may destroy.
SDL_GPUSamplerCreateInfo withoutProperties(SDL_GPUSamplerCreateInfo info) noexcept
{
    info.props = 0;
    return info;
}

} // anonymous namespace

namespace Sdlx
{

GPUSampler::GPUSampler(SDL_GPUDevice *device, SDL_GPUSamplerCreateInfo const &info)
    : device_(device), sampler_(SDL_CreateGPUSampler(device, &info)), info_(withoutProperties(info))
{
    if (sampler_ == nullptr)
    {
        device_ = nullptr;
        info_ = SDL_GPUSamplerCreateInfo{};
    }
}

GPUSampler::GPUSampler(SDL_GPUDevice *device, SDL_GPUSampler *sampler, SDL_GPUSamplerCreateInfo const &info) noexcept
    : device_(sampler != nullptr ? device : nullptr), sampler_(sampler),
      info_(sampler != nullptr ? withoutProperties(info) : SDL_GPUSamplerCreateInfo{})
{
}

GPUSampler::GPUSampler(GPUSampler &&other) noexcept
    : device_(other.device_), sampler_(other.sampler_), info_(other.info_)
{
    other.device_ = nullptr;
    other.sampler_ = nullptr;
    other.info_ = SDL_GPUSamplerCreateInfo{};
}

// Self-move leaves the sampler alone: reset does nothing when given the sampler it already holds.
GPUSampler &GPUSampler::operator=(GPUSampler &&other) noexcept
{
    if (this != &other)
    {
        SDL_GPUDevice *device = other.device_;
        SDL_GPUSamplerCreateInfo const info = other.info_;
        SDL_GPUSampler *sampler = other.release();
        reset(device, sampler, info);
    }
    return *this;
}

SDL_GPUSampler *GPUSampler::release() noexcept
{
    SDL_GPUSampler *sampler = sampler_;
    device_ = nullptr;
    sampler_ = nullptr;
    info_ = SDL_GPUSamplerCreateInfo{};
    return sampler;
}

void GPUSampler::reset(SDL_GPUDevice *device /* = nullptr */, SDL_GPUSampler *sampler /* = nullptr */,
                       SDL_GPUSamplerCreateInfo const &info /* = {} */) noexcept
{
    if (sampler != sampler_)
    {
        SDL_GPUDevice *oldDevice = device_;
        SDL_GPUSampler *oldSampler = sampler_;
        device_ = sampler != nullptr ? device : nullptr;
        sampler_ = sampler;
        info_ = sampler != nullptr ? withoutProperties(info) : SDL_GPUSamplerCreateInfo{};
        destroy(oldDevice, oldSampler);
    }
}

void GPUSampler::swap(GPUSampler &other) noexcept
{
    std::swap(device_, other.device_);
    std::swap(sampler_, other.sampler_);
    std::swap(info_, other.info_);
}

void GPUSampler::destroy(SDL_GPUDevice *device, SDL_GPUSampler *sampler) noexcept
{
    if (sampler != nullptr)
    {
        SDL_ReleaseGPUSampler(device, sampler);
    }
}

} // namespace Sdlx
