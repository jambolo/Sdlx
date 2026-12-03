#include "GPUSampler.h"

#include <utility>

namespace {

// Returns a copy of a description without its properties, which the caller may destroy.
SDL_GPUSamplerCreateInfo withoutProperties(SDL_GPUSamplerCreateInfo info) noexcept {
    info.props = 0;
    return info;
}

} // anonymous namespace

namespace Sdlx {

//! @details GPUDevice::createSampler does the same. On failure, the GPUSampler is empty; call SDL_GetError for the
//! reason.
//!
//! @param device The device that creates the sampler
//! @param info The description of the sampler: its filters, mipmap mode, address modes, level-of-detail range,
//! anisotropy and compare operation
//! @see SDL_CreateGPUSampler
GPUSampler::GPUSampler(GPUDevice const &device, SDL_GPUSamplerCreateInfo const &info) : info_{} {
    sampler_ = SDL_CreateGPUSampler(device.get(), &info);
    if (sampler_ != nullptr) {
        device_ = device;
        info_ = withoutProperties(info);
    }
}

//! @details The GPUSampler releases the sampler when it is destroyed. If the sampler is nullptr or the device is
//! empty, the GPUSampler is empty; a sampler given with an empty device is never released.
//!
//! @param device The device that created the sampler
//! @param sampler The sampler to own, or nullptr
//! @param info The description the sampler was created with, returned by getInfo; leave it out if it isn't known
//! @warning   Do not call SDL_ReleaseGPUSampler on the sampler afterward.
//! @warning   The device must be the one that created the sampler.
GPUSampler::GPUSampler(GPUDevice const &device, SDL_GPUSampler *sampler, SDL_GPUSamplerCreateInfo const &info) noexcept
    : info_{} {
    if (sampler != nullptr && device.get() != nullptr) {
        device_ = device;
        sampler_ = sampler;
        info_ = withoutProperties(info);
    }
}

//! @details It releases the sampler, if it holds one. The sampler is freed once the GPU has finished with it.
//! @see SDL_ReleaseGPUSampler
GPUSampler::~GPUSampler() {
    if (SDL_GPUSampler *sampler = get()) {
        SDL_ReleaseGPUSampler(device_.get(), sampler);
    }
}

//! @details other is left empty.
//! @param other The GPUSampler to move from
GPUSampler::GPUSampler(GPUSampler &&other) noexcept
    : device_(std::move(other.device_)), sampler_(std::exchange(other.sampler_, nullptr)),
      info_(std::exchange(other.info_, SDL_GPUSamplerCreateInfo{})) {}

//! @details The sampler this GPUSampler held before is released, and other is left empty. Moving a GPUSampler to
//! itself keeps its sampler.
//! @param other The GPUSampler to move from
//! @return This GPUSampler.
GPUSampler &GPUSampler::operator=(GPUSampler &&other) noexcept {
    if (this != &other) {
        GPUSampler moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @details The GPUSampler keeps ownership of the sampler, so do not call SDL_ReleaseGPUSampler on the pointer.
//! @return The sampler, or nullptr if the GPUSampler is empty.
SDL_GPUSampler *GPUSampler::get() const noexcept { return device_.get() != nullptr ? sampler_ : nullptr; }

//! @details The result shares the device with the GPUSampler. It is empty if the GPUSampler is empty.
//! @return The device, or an empty GPUDevice.
GPUDevice GPUSampler::getDevice() const noexcept { return device_; }

//! @details The GPUSampler becomes empty and no longer releases the sampler; the caller must release it with
//! SDL_ReleaseGPUSampler.
//! @warning    SDL_ReleaseGPUSampler needs the device. Call getDevice before release and keep that GPUDevice until the
//!             sampler is released, because the device may be destroyed when the GPUSampler lets go of it.
//! @return The sampler, or nullptr if the GPUSampler was empty.
SDL_GPUSampler *GPUSampler::release() noexcept {
    SDL_GPUSampler *result = get();
    sampler_ = nullptr;
    info_ = SDL_GPUSamplerCreateInfo{};
    device_.reset();
    return result;
}

//! @details The sampler is freed once the GPU has finished with it.
//! @see SDL_ReleaseGPUSampler
void GPUSampler::reset() noexcept {
    GPUSampler empty;
    swap(empty);
}

//! @details The sampler held before is released. Giving the sampler that the GPUSampler already holds does nothing. If
//! the new sampler is nullptr or the device is empty, the GPUSampler becomes empty; a sampler given with an empty
//! device is never released.
//!
//! @param device The device that created the sampler
//! @param sampler The sampler to own, or nullptr
//! @param info The description the sampler was created with, returned by getInfo; leave it out if it isn't known
//! @warning   Do not call SDL_ReleaseGPUSampler on the sampler afterward.
//! @warning   The device must be the one that created the sampler.
void GPUSampler::reset(GPUDevice const &device, SDL_GPUSampler *sampler,
                       SDL_GPUSamplerCreateInfo const &info) noexcept {
    if (sampler != sampler_) {
        GPUSampler adopted(device, sampler, info);
        swap(adopted);
    }
}

//! @details Their devices and descriptions are exchanged too.
//! @param other The GPUSampler to exchange with
void GPUSampler::swap(GPUSampler &other) noexcept {
    device_.swap(other.device_);
    std::swap(sampler_, other.sampler_);
    std::swap(info_, other.info_);
}

} // namespace Sdlx
