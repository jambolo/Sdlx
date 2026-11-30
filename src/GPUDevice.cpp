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

//! @details Wraps SDL_CreateGPUDevice. On failure, for example when no driver supports the shader formats, the
//! GPUDevice is empty; call SDL_GetError for the reason. Initializes the video subsystem if needed and holds it
//! while any copy of this GPUDevice exists.
//! @param	formats		The shader formats the application can provide (SDL_GPU_SHADERFORMAT_* flags, combined
//!						with |)
//! @param	debugMode	true to enable the driver's debugging and validation, which is slower
//! @param	name		The name of the driver to use (see getDriverName), or nullptr to let SDL choose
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

//! @details Wraps SDL_CreateGPUDeviceWithProperties. On failure, the GPUDevice is empty; call SDL_GetError for the
//! reason. Initializes the video subsystem if needed and holds it while any copy of this GPUDevice exists.
//! @param	props	The properties of the device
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

//! @details If the video subsystem cannot be initialized, the device is destroyed (SDL_DestroyGPUDevice) and the
//! GPUDevice is empty.
//! @param	device	The device to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_DestroyGPUDevice.
//! @warning   Never adopt a device that another GPUDevice already owns; it would be destroyed twice.
//! @warning   The device must be live: not destroyed, and not created before an SDL_Quit.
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

//! @details The result reads as empty once SDL destroys the device (for example a GPU renderer's own device,
//! destroyed with the renderer) or after SDL_Quit. It never holds video and never destroys the device.
//! @param	device	The device to observe. It may be nullptr.
//! @warning   The device must be live. A resource created from a borrowed GPUDevice does not keep the device
//!            alive.
//! @return	The borrowed GPUDevice
// The result observes the device through its properties (SDL_GetGPUDeviceProperties), which SDL_DestroyGPUDevice
// destroys.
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

//! @param	other	The GPUDevice to copy
//! @return	This GPUDevice
GPUDevice &GPUDevice::operator=(GPUDevice const &other) noexcept
{
    GPUDevice copy(other);
    swap(copy);
    return *this;
}

//! @param	other	The GPUDevice to take the device from
GPUDevice::GPUDevice(GPUDevice &&other) noexcept
    : hold_(std::move(other.hold_)), shared_(std::move(other.shared_)),
      borrowed_(std::exchange(other.borrowed_, nullptr)), state_(std::move(other.state_))
{
}

//! @param	other	The GPUDevice to take the device from
//! @return	This GPUDevice
GPUDevice &GPUDevice::operator=(GPUDevice &&other) noexcept
{
    if (this != &other)
    {
        GPUDevice moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @note   The returned pointer is borrowed. Do not call SDL_DestroyGPUDevice on it.
//! @return	The device, or nullptr
SDL_GPUDevice *GPUDevice::get() const noexcept
{
    if (SDL_GPUDevice *device = detail::sharedGet(shared_))
    {
        return device;
    }
    return state_ != nullptr && state_->alive() ? borrowed_ : nullptr;
}

//! @return	true if this GPUDevice owns a live device
bool GPUDevice::owns() const noexcept
{
    return detail::sharedGet(shared_) != nullptr;
}

//! @warning   Ownership passes to the caller for EVERY copy: other copies keep using the pointer and none
//!            destroys it, so call SDL_DestroyGPUDevice only after they are all gone.
//! @warning   Letting go of the video hold may quit video, which unloads the Vulkan loader the device needs; keep
//!            a Subsystem or Session.
//! @warning   The pointer from a borrowed GPUDevice carries no ownership.
//! @return	The device, or nullptr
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

//! @param	device	The SDL_GPUDevice to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_DestroyGPUDevice.
void GPUDevice::reset(SDL_GPUDevice *device /* = nullptr */) noexcept
{
    if (owns() && device == get())
    {
        return;
    }
    GPUDevice adopted(device);
    swap(adopted);
}

//! @param	other	The GPUDevice to exchange with
void GPUDevice::swap(GPUDevice &other) noexcept
{
    hold_.swap(other.hold_);
    shared_.swap(other.shared_);
    std::swap(borrowed_, other.borrowed_);
    state_.swap(other.state_);
}

//! @details Wraps SDL_ClaimWindowForGPUDevice. The claim is released before Sdlx destroys the window (also a child
//! destroyed with its parent through Sdlx, and before SDL_Quit when a Session ends). The window keeps a copy of this
//! GPUDevice, so the device lives until releaseWindow or the window's destruction. Claiming twice needs two
//! releaseWindow calls.
//! @param	window	The window to claim
//! @note   The swapchain uses SDL_GPU_SWAPCHAINCOMPOSITION_SDR and SDL_GPU_PRESENTMODE_VSYNC; call
//!         setSwapchainParameters to change them. Call this only on the thread that created the window.
//! @warning    A window destroyed by a raw SDL_DestroyWindow, or by SDL_Quit without a Session, skips the step and
//!             the swapchain leaks.
//! @return	true on success; on failure (for example, when no device is owned) call SDL_GetError for the reason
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

//! @details Wraps SDL_ReleaseWindowFromGPUDevice.
//! @param	window	The window to release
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

//! @details Wraps SDL_CreateGPUBuffer.
//! @param	info	The description of the buffer
//! @return	The buffer, empty on failure
GPUBuffer GPUDevice::createBuffer(SDL_GPUBufferCreateInfo const &info) const
{
    return GPUBuffer(*this, info);
}

//! @details Wraps SDL_CreateGPUTransferBuffer.
//! @param	info	The description of the transfer buffer
//! @return	The transfer buffer, empty on failure
GPUTransferBuffer GPUDevice::createTransferBuffer(SDL_GPUTransferBufferCreateInfo const &info) const
{
    return GPUTransferBuffer(*this, info);
}

//! @details Wraps SDL_CreateGPUSampler.
//! @param	info	The description of the sampler
//! @return	The sampler, empty on failure
GPUSampler GPUDevice::createSampler(SDL_GPUSamplerCreateInfo const &info) const
{
    return GPUSampler(*this, info);
}

//! @details Wraps SDL_CreateGPUShader.
//! @param	info	The description of the shader
//! @return	The shader, empty on failure
GPUShader GPUDevice::createShader(SDL_GPUShaderCreateInfo const &info) const
{
    return GPUShader(*this, info);
}

//! @details Wraps SDL_CreateGPUComputePipeline.
//! @param	info	The description of the pipeline
//! @return	The pipeline, empty on failure
GPUComputePipeline GPUDevice::createComputePipeline(SDL_GPUComputePipelineCreateInfo const &info) const
{
    return GPUComputePipeline(*this, info);
}

//! @details Wraps SDL_CreateGPUGraphicsPipeline.
//! @param	info	The description of the pipeline
//! @return	The pipeline, empty on failure
GPUGraphicsPipeline GPUDevice::createGraphicsPipeline(SDL_GPUGraphicsPipelineCreateInfo const &info) const
{
    return GPUGraphicsPipeline(*this, info);
}

//! @details Wraps SDL_CreateGPUTexture.
//! @param	info	The description of the texture
//! @return	The texture, empty on failure
GPUTexture GPUDevice::createTexture(SDL_GPUTextureCreateInfo const &info) const
{
    return GPUTexture(*this, info);
}

//! @details Wraps SDL_AcquireGPUCommandBuffer. On failure (for example, when this GPUDevice is empty), the
//! GPUCommandBuffer holds no buffer; call SDL_GetError for the reason.
//! @note   Submit or cancel the buffer on the thread that acquired it. If it is still pending when the
//!         GPUCommandBuffer is destroyed, it is cancelled (or submitted, if it acquired a swapchain texture).
//! @return	The command buffer
GPUCommandBuffer GPUDevice::acquireCommandBuffer()
{
    return GPUCommandBuffer(*this);
}

//! @details Wraps SDL_WaitForGPUFences. Fails if a fence is empty or from another device.
//! @param	waitAll		true to wait for all of the fences, false to wait for any of them
//! @param	fences		The fences, from GPUCommandBuffer::submitAndAcquireFence
//! @param	count		The number of fences
//! @return	true on success; on failure call SDL_GetError for the reason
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

//! @details Wraps SDL_QueryGPUFence. Fails if the fence is empty or from another device.
//! @param	fence	The fence, from GPUCommandBuffer::submitAndAcquireFence
//! @return	true if the fence is signaled
bool GPUDevice::queryFence(GPUFence const &fence) const
{
    SDL_GPUDevice *device = get();
    if (fence.get() == nullptr || fence.getDevice().get() != device)
    {
        return SDL_InvalidParamError("fence");
    }
    return SDL_QueryGPUFence(device, fence.get());
}

//! @details Wraps SDL_ReleaseGPUFence. Every fence from GPUCommandBuffer::submitAndAcquireFence must be released, or
//! destroyed.
//! @param	fence	The fence. It is empty afterward.
void GPUDevice::releaseFence(GPUFence &fence)
{
    fence.reset();
}

} // namespace Sdlx
