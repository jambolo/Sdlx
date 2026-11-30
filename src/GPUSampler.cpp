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

//! @details Wraps SDL_CreateGPUSampler. On failure, the GPUSampler owns nothing; call SDL_GetError for the reason.
//! @param	device	The device that creates the sampler (see also GPUDevice::createSampler)
//! @param	info	The description of the sampler
GPUSampler::GPUSampler(GPUDevice const &device, SDL_GPUSamplerCreateInfo const &info) : info_{}
{
    sampler_ = SDL_CreateGPUSampler(device.get(), &info);
    if (sampler_ != nullptr)
    {
        device_ = device;
        info_ = withoutProperties(info);
    }
}

//! @param	device	The device that created the sampler
//! @param	sampler	The sampler to own. It may be nullptr.
//! @param	info	The description the sampler was created with, if known, for getInfo
//! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUSampler. The device must be the device that
//!            created the sampler. A non-null sampler with an empty device is not kept and leaks.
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

//! @details Wraps SDL_ReleaseGPUSampler.
GPUSampler::~GPUSampler()
{
    if (SDL_GPUSampler *sampler = get())
    {
        SDL_ReleaseGPUSampler(device_.get(), sampler);
    }
}

//! @param	other	The GPUSampler to take the sampler from
GPUSampler::GPUSampler(GPUSampler &&other) noexcept
    : device_(std::move(other.device_)), sampler_(std::exchange(other.sampler_, nullptr)),
      info_(std::exchange(other.info_, SDL_GPUSamplerCreateInfo{}))
{
}

//! @param	other	The GPUSampler to take the sampler from
//! @return	This GPUSampler
GPUSampler &GPUSampler::operator=(GPUSampler &&other) noexcept
{
    if (this != &other)
    {
        GPUSampler moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @note   The returned pointer is borrowed. Do not call SDL_ReleaseGPUSampler on it.
//! @return	The sampler, or nullptr
SDL_GPUSampler *GPUSampler::get() const noexcept
{
    return device_.get() != nullptr ? sampler_ : nullptr;
}

//! @return	The device
GPUDevice GPUSampler::getDevice() const noexcept
{
    return device_;
}

//! @warning    Ownership is transferred. The caller must call SDL_ReleaseGPUSampler on the returned pointer with
//!             the device: call getDevice first and keep that GPUDevice until then, because release drops the
//!             sampler's share and may destroy the device.
//! @return	The sampler, or nullptr
SDL_GPUSampler *GPUSampler::release() noexcept
{
    SDL_GPUSampler *result = get();
    sampler_ = nullptr;
    info_ = SDL_GPUSamplerCreateInfo{};
    device_.reset();
    return result;
}

//! @details Wraps SDL_ReleaseGPUSampler.
void GPUSampler::reset() noexcept
{
    GPUSampler empty;
    swap(empty);
}

//! @param	device	The device that created the sampler
//! @param	sampler	The sampler to own. It may be nullptr.
//! @param	info	The description the sampler was created with, if known, for getInfo
//! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUSampler. The device must be the device that
//!            created the sampler. A non-null sampler with an empty device is not kept and leaks.
void GPUSampler::reset(GPUDevice const &device, SDL_GPUSampler *sampler, SDL_GPUSamplerCreateInfo const &info) noexcept
{
    if (sampler != sampler_)
    {
        GPUSampler adopted(device, sampler, info);
        swap(adopted);
    }
}

//! @param	other	The GPUSampler to exchange with
void GPUSampler::swap(GPUSampler &other) noexcept
{
    device_.swap(other.device_);
    std::swap(sampler_, other.sampler_);
    std::swap(info_, other.info_);
}

} // namespace Sdlx
