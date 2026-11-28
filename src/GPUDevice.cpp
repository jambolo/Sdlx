#include "GPUDevice.h"

#include "GPUBuffer.h"
#include "GPUCommandBuffer.h"
#include "GPUComputePipeline.h"
#include "GPUFence.h"
#include "GPUGraphicsPipeline.h"
#include "GPUSampler.h"
#include "GPUShader.h"
#include "GPUTexture.h"
#include "GPUTransferBuffer.h"
#include "Lifetime.h"

#include <cstdint>
#include <memory>
#include <new>
#include <utility>
#include <vector>

namespace Sdlx
{

namespace
{

// Lets go of a hold while keeping SDL's error message, which the hold's quit may overwrite.
void resetHoldKeepingError(detail::SubsystemHold &hold) noexcept
{
    char buffer[512];
    SDL_strlcpy(buffer, SDL_GetError(), sizeof(buffer));
    hold.reset();
    SDL_SetError("%s", buffer);
}

} // namespace

GPUDevice::GPUDevice(SDL_GPUShaderFormat formats, bool debugMode, char const *name /* = nullptr */)
{
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold)
    {
        return;
    }
    SDL_GPUDevice *device = SDL_CreateGPUDevice(formats, debugMode, name);
    if (device == nullptr)
    {
        resetHoldKeepingError(hold);
        return;
    }
    detail::Shared<SDL_GPUDevice> shared(device, SDL_DestroyGPUDevice);
    if (!shared)
    {
        resetHoldKeepingError(hold);
        return;
    }
    hold_ = std::move(hold);
    shared_ = std::move(shared);
}

GPUDevice::GPUDevice(Properties const &props)
{
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold)
    {
        return;
    }
    SDL_GPUDevice *device = SDL_CreateGPUDeviceWithProperties(props.get());
    if (device == nullptr)
    {
        resetHoldKeepingError(hold);
        return;
    }
    detail::Shared<SDL_GPUDevice> shared(device, SDL_DestroyGPUDevice);
    if (!shared)
    {
        resetHoldKeepingError(hold);
        return;
    }
    hold_ = std::move(hold);
    shared_ = std::move(shared);
}

GPUDevice::GPUDevice(SDL_GPUDevice *device) noexcept
{
    if (device == nullptr)
    {
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold)
    {
        SDL_DestroyGPUDevice(device);
        return;
    }
    detail::Shared<SDL_GPUDevice> shared(device, SDL_DestroyGPUDevice);
    if (!shared)
    {
        resetHoldKeepingError(hold);
        return;
    }
    hold_ = std::move(hold);
    shared_ = std::move(shared);
}

GPUDevice GPUDevice::borrow(SDL_GPUDevice *device) noexcept
{
    GPUDevice result;
    if (device == nullptr)
    {
        return result;
    }
    SDL_PropertiesID props = SDL_GetGPUDeviceProperties(device);
    if (props == 0)
    {
        return result;
    }
    std::shared_ptr<detail::ObjectState> state = detail::getObjectState(props);
    if (state == nullptr)
    {
        return result;
    }
    result.borrowed_ = device;
    result.state_ = std::move(state);
    return result;
}

GPUDevice &GPUDevice::operator=(GPUDevice const &other) noexcept
{
    GPUDevice copy(other);
    swap(copy);
    return *this;
}

GPUDevice::GPUDevice(GPUDevice &&other) noexcept
    : hold_(std::move(other.hold_)), shared_(std::move(other.shared_)),
      borrowed_(std::exchange(other.borrowed_, nullptr)), state_(std::move(other.state_))
{
}

GPUDevice &GPUDevice::operator=(GPUDevice &&other) noexcept
{
    if (this != &other)
    {
        GPUDevice moved(std::move(other));
        swap(moved);
    }
    return *this;
}

SDL_GPUDevice *GPUDevice::get() const noexcept
{
    if (SDL_GPUDevice *device = detail::sharedGet(shared_))
    {
        return device;
    }
    return state_ != nullptr && state_->alive() ? borrowed_ : nullptr;
}

bool GPUDevice::owns() const noexcept
{
    return detail::sharedGet(shared_) != nullptr;
}

SDL_GPUDevice *GPUDevice::release() noexcept
{
    SDL_GPUDevice *result = get();
    if (owns())
    {
        detail::sharedRelease(shared_);
    }
    shared_.reset();
    borrowed_ = nullptr;
    state_.reset();
    hold_.reset();
    return result;
}

void GPUDevice::reset(SDL_GPUDevice *device /* = nullptr */) noexcept
{
    if (owns() && device == get())
    {
        return;
    }
    GPUDevice adopted(device);
    swap(adopted);
}

void GPUDevice::swap(GPUDevice &other) noexcept
{
    hold_.swap(other.hold_);
    shared_.swap(other.shared_);
    std::swap(borrowed_, other.borrowed_);
    state_.swap(other.state_);
}

bool GPUDevice::claimWindow(Window const &window)
{
    SDL_Window *raw = window.get();
    if (raw == nullptr)
    {
        return SDL_InvalidParamError("window");
    }
    SDL_GPUDevice *device = get();
    if (device == nullptr)
    {
        return SDL_ClaimWindowForGPUDevice(device, raw);
    }
    std::shared_ptr<detail::ObjectState> state = detail::getObjectState(SDL_GetWindowProperties(raw));
    if (state == nullptr)
    {
        return false;
    }
    if (!SDL_ClaimWindowForGPUDevice(device, raw))
    {
        return false;
    }
    std::uint64_t id = 0;
    try
    {
        id = state->addPreDestroyStep([keep = *this, raw]() {
            if (SDL_GPUDevice *d = keep.get())
            {
                SDL_ReleaseWindowFromGPUDevice(d, raw);
            }
        });
    }
    catch (std::bad_alloc const &)
    {
        id = 0;
    }
    if (id == 0)
    {
        SDL_ReleaseWindowFromGPUDevice(device, raw);
        return SDL_OutOfMemory();
    }
    void const *key = static_cast<void const *>(device);
    try
    {
        auto ids = std::static_pointer_cast<std::vector<std::uint64_t>>(state->attached(key));
        if (ids == nullptr)
        {
            ids = std::make_shared<std::vector<std::uint64_t>>();
            // attach returns the value it replaced, not success: read the value back to confirm it was stored.
            state->attach(key, ids);
            if (state->attached(key) != ids)
            {
                throw std::bad_alloc();
            }
        }
        ids->push_back(id);
    }
    catch (std::bad_alloc const &)
    {
        state->removePreDestroyStep(id);
        SDL_ReleaseWindowFromGPUDevice(device, raw);
        return SDL_OutOfMemory();
    }
    return true;
}

void GPUDevice::releaseWindow(Window const &window)
{
    SDL_Window *raw = window.get();
    SDL_GPUDevice *device = get();
    SDL_ReleaseWindowFromGPUDevice(device, raw);
    if (device == nullptr || raw == nullptr)
    {
        return;
    }
    std::shared_ptr<detail::ObjectState> state = detail::getObjectState(SDL_GetWindowProperties(raw));
    if (state == nullptr)
    {
        return;
    }
    auto ids =
        std::static_pointer_cast<std::vector<std::uint64_t>>(state->attached(static_cast<void const *>(device)));
    if (ids != nullptr && !ids->empty())
    {
        std::uint64_t id = ids->back();
        ids->pop_back();
        state->removePreDestroyStep(id);
    }
}

GPUBuffer GPUDevice::createBuffer(SDL_GPUBufferCreateInfo const &info) const
{
    return GPUBuffer(*this, info);
}

GPUTransferBuffer GPUDevice::createTransferBuffer(SDL_GPUTransferBufferCreateInfo const &info) const
{
    return GPUTransferBuffer(*this, info);
}

GPUSampler GPUDevice::createSampler(SDL_GPUSamplerCreateInfo const &info) const
{
    return GPUSampler(*this, info);
}

GPUShader GPUDevice::createShader(SDL_GPUShaderCreateInfo const &info) const
{
    return GPUShader(*this, info);
}

GPUComputePipeline GPUDevice::createComputePipeline(SDL_GPUComputePipelineCreateInfo const &info) const
{
    return GPUComputePipeline(*this, info);
}

GPUGraphicsPipeline GPUDevice::createGraphicsPipeline(SDL_GPUGraphicsPipelineCreateInfo const &info) const
{
    return GPUGraphicsPipeline(*this, info);
}

GPUTexture GPUDevice::createTexture(SDL_GPUTextureCreateInfo const &info) const
{
    return GPUTexture(*this, info);
}

GPUCommandBuffer GPUDevice::acquireCommandBuffer()
{
    return GPUCommandBuffer(*this);
}

bool GPUDevice::waitForFences(bool waitAll, GPUFence const *fences, Uint32 count)
{
    SDL_GPUDevice *device = get();
    if (count == 0)
    {
        return SDL_WaitForGPUFences(device, waitAll, nullptr, 0);
    }
    if (fences == nullptr)
    {
        return SDL_InvalidParamError("fences");
    }
    for (Uint32 i = 0; i < count; ++i)
    {
        if (fences[i].get() == nullptr || fences[i].getDevice().get() != device)
        {
            return SDL_InvalidParamError("fences");
        }
    }
    std::vector<SDL_GPUFence *> raw;
    try
    {
        raw.reserve(count);
        for (Uint32 i = 0; i < count; ++i)
        {
            raw.push_back(fences[i].get());
        }
    }
    catch (std::bad_alloc const &)
    {
        return SDL_OutOfMemory();
    }
    return SDL_WaitForGPUFences(device, waitAll, raw.data(), count);
}

bool GPUDevice::queryFence(GPUFence const &fence) const
{
    SDL_GPUDevice *device = get();
    if (fence.get() == nullptr || fence.getDevice().get() != device)
    {
        return SDL_InvalidParamError("fence");
    }
    return SDL_QueryGPUFence(device, fence.get());
}

void GPUDevice::releaseFence(GPUFence &fence)
{
    fence.reset();
}

} // namespace Sdlx
