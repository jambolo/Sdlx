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

GPUSampler::GPUSampler(GPUDevice const &device, SDL_GPUSamplerCreateInfo const &info) : info_{}
{
    sampler_ = SDL_CreateGPUSampler(device.get(), &info);
    if (sampler_ != nullptr)
    {
        device_ = device;
        info_ = withoutProperties(info);
    }
}

GPUSampler::GPUSampler(GPUDevice const &device, SDL_GPUSampler *sampler, SDL_GPUSamplerCreateInfo const &info) noexcept
    : info_{}
{
    if (sampler != nullptr && device.get() != nullptr)
    {
        device_ = device;
        sampler_ = sampler;
        info_ = withoutProperties(info);
    }
}

GPUSampler::~GPUSampler()
{
    if (SDL_GPUSampler *sampler = get())
    {
        SDL_ReleaseGPUSampler(device_.get(), sampler);
    }
}

GPUSampler::GPUSampler(GPUSampler &&other) noexcept
    : device_(std::move(other.device_)), sampler_(std::exchange(other.sampler_, nullptr)),
      info_(std::exchange(other.info_, SDL_GPUSamplerCreateInfo{}))
{
}

GPUSampler &GPUSampler::operator=(GPUSampler &&other) noexcept
{
    if (this != &other)
    {
        GPUSampler moved(std::move(other));
        swap(moved);
    }
    return *this;
}

SDL_GPUSampler *GPUSampler::get() const noexcept
{
    return device_.get() != nullptr ? sampler_ : nullptr;
}

GPUDevice GPUSampler::getDevice() const noexcept
{
    return device_;
}

SDL_GPUSampler *GPUSampler::release() noexcept
{
    SDL_GPUSampler *result = get();
    sampler_ = nullptr;
    info_ = SDL_GPUSamplerCreateInfo{};
    device_.reset();
    return result;
}

void GPUSampler::reset() noexcept
{
    GPUSampler empty;
    swap(empty);
}

void GPUSampler::reset(GPUDevice const &device, SDL_GPUSampler *sampler, SDL_GPUSamplerCreateInfo const &info) noexcept
{
    if (sampler != sampler_)
    {
        GPUSampler adopted(device, sampler, info);
        swap(adopted);
    }
}

void GPUSampler::swap(GPUSampler &other) noexcept
{
    device_.swap(other.device_);
    std::swap(sampler_, other.sampler_);
    std::swap(info_, other.info_);
}

} // namespace Sdlx
