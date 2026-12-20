#include "GPUDevice.h"

#include "GPUBuffer.h"
#include "GPUCommandBuffer.h"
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

namespace Sdlx {

namespace {

// Lets go of a hold while keeping SDL's error message, which the hold's quit may overwrite.
void resetHoldKeepingError(detail::SubsystemHold &hold) noexcept {
    char buffer[512];
    SDL_strlcpy(buffer, SDL_GetError(), sizeof(buffer));
    hold.reset();
    SDL_SetError("%s", buffer);
}

} // namespace

//! @details The device uses a driver that accepts at least one of the shader formats; getShaderFormats then tells which
//! formats the device accepts. The video subsystem is initialized if it isn't already, and stays initialized while this
//! GPUDevice or a copy of it exists.
//!
//! On failure, for example when no driver supports the shader formats, the GPUDevice is empty; call SDL_GetError for
//! the reason.
//!
//! @param formats The shader formats the application can provide, combined with |
//! @param debugMode true to enable the driver's debugging and validation, which is slower
//! @param name The name of the driver to use (see getDriverName), or nullptr to have one chosen automatically
//! @see SDL_CreateGPUDevice
GPUDevice::GPUDevice(GPUDevice::ShaderFormat formats, bool debugMode, char const *name /* = nullptr */) {
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold) {
        return;
    }
    SDL_GPUDevice *device = SDL_CreateGPUDevice(static_cast<SDL_GPUShaderFormat>(formats), debugMode, name);
    if (device == nullptr) {
        resetHoldKeepingError(hold);
        return;
    }
    detail::Shared<SDL_GPUDevice> shared(device, SDL_DestroyGPUDevice);
    if (!shared) {
        resetHoldKeepingError(hold);
        return;
    }
    hold_ = std::move(hold);
    shared_ = std::move(shared);
}

//! @details The properties name the shader formats the application can provide, and can choose the driver, debug mode
//! and driver-specific options (see the SDL_PROP_GPU_DEVICE_CREATE_* names). The video subsystem is initialized if it
//! isn't already, and stays initialized while this GPUDevice or a copy of it exists.
//!
//! On failure, the GPUDevice is empty; call SDL_GetError for the reason.
//!
//! @param props The properties of the device
//! @see SDL_CreateGPUDeviceWithProperties
GPUDevice::GPUDevice(Properties const &props) {
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold) {
        return;
    }
    SDL_GPUDevice *device = SDL_CreateGPUDeviceWithProperties(props.get());
    if (device == nullptr) {
        resetHoldKeepingError(hold);
        return;
    }
    detail::Shared<SDL_GPUDevice> shared(device, SDL_DestroyGPUDevice);
    if (!shared) {
        resetHoldKeepingError(hold);
        return;
    }
    hold_ = std::move(hold);
    shared_ = std::move(shared);
}

//! @details The GPUDevice destroys the device when its last copy is destroyed, and keeps the video subsystem
//! initialized (initializing it if needed) until then. With nullptr, which is the default, the GPUDevice is empty.
//!
//! On failure, for example when the video subsystem cannot be initialized, the device is destroyed and the GPUDevice
//! is empty; call SDL_GetError for the reason.
//!
//! @param device The device to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_DestroyGPUDevice on the device afterward.
//! @warning   Never give a device that another GPUDevice already owns; it would be destroyed twice. Copy that
//!            GPUDevice instead.
//! @warning   The device must exist: not destroyed, and not created before an SDL_Quit.
//! @see SDL_DestroyGPUDevice
GPUDevice::GPUDevice(SDL_GPUDevice *device) noexcept {
    if (device == nullptr) {
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold) {
        SDL_DestroyGPUDevice(device);
        return;
    }
    detail::Shared<SDL_GPUDevice> shared(device, SDL_DestroyGPUDevice);
    if (!shared) {
        resetHoldKeepingError(hold);
        return;
    }
    hold_ = std::move(hold);
    shared_ = std::move(shared);
}

//! @details Use it to call GPUDevice functions on, or make resources from, a device that something else owns and will
//! destroy: for example the device a GPU renderer created for itself, which is destroyed with the renderer. The result
//! never destroys the device and does not keep the video subsystem initialized. It becomes empty when the device is
//! destroyed, and after SDL_Quit.
//!
//! @param device The device to refer to. It may be nullptr, which gives an empty GPUDevice.
//! @return The borrowed GPUDevice, or an empty GPUDevice on failure.
//! @warning   The device must exist: not destroyed, and not created before an SDL_Quit.
//! @warning   Nothing made from a borrowed GPUDevice keeps the device alive. A resource made from it becomes empty
//!            when the device is destroyed.
// The result observes the device through its properties (SDL_GetGPUDeviceProperties), which SDL_DestroyGPUDevice
// destroys.
GPUDevice GPUDevice::borrow(SDL_GPUDevice *device) noexcept {
    GPUDevice result;
    if (device == nullptr) {
        return result;
    }
    SDL_PropertiesID props = SDL_GetGPUDeviceProperties(device);
    if (props == 0) {
        return result;
    }
    std::shared_ptr<detail::ObjectState> state = detail::getObjectState(props);
    if (state == nullptr) {
        return result;
    }
    result.borrowed_ = device;
    result.state_ = std::move(state);
    return result;
}

//! @details Afterward this GPUDevice shares the device of other, or borrows it if other is borrowed. The device it had
//! before is destroyed if this GPUDevice owned it and no other GPUDevice shares it.
//!
//! @param other The GPUDevice to copy
//! @return This GPUDevice.
GPUDevice &GPUDevice::operator=(GPUDevice const &other) noexcept {
    GPUDevice copy(other);
    swap(copy);
    return *this;
}

//! @details The new GPUDevice takes over the device of other, and other is left empty.
//!
//! @param other The GPUDevice to move from
GPUDevice::GPUDevice(GPUDevice &&other) noexcept
    : hold_(std::move(other.hold_)), shared_(std::move(other.shared_)),
      borrowed_(std::exchange(other.borrowed_, nullptr)), state_(std::move(other.state_)) {}

//! @details This GPUDevice takes over the device of other, and other is left empty. The device this GPUDevice had
//! before is destroyed if this GPUDevice owned it and no other GPUDevice shares it.
//!
//! @param other The GPUDevice to move from
//! @return This GPUDevice.
GPUDevice &GPUDevice::operator=(GPUDevice &&other) noexcept {
    if (this != &other) {
        GPUDevice moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @details Use the pointer with SDL functions that GPUDevice doesn't provide. It is nullptr for an empty GPUDevice
//! (see operator bool).
//!
//! @return The device, or nullptr if the GPUDevice is empty.
//! @note   Do not call SDL_DestroyGPUDevice on the returned pointer.
SDL_GPUDevice *GPUDevice::get() const noexcept {
    if (SDL_GPUDevice *device = detail::sharedGet(shared_)) {
        return device;
    }
    return state_ != nullptr && state_->alive() ? borrowed_ : nullptr;
}

//! @details A GPUDevice that owns its device takes part in destroying it: the device is destroyed with the last such
//! GPUDevice. A borrowed GPUDevice never destroys its device.
//!
//! @return true if the GPUDevice owns a device, false if it is empty or borrowed.
bool GPUDevice::owns() const noexcept { return detail::sharedGet(shared_) != nullptr; }

//! @details The GPUDevice is left empty, and the caller becomes responsible for destroying the device with
//! SDL_DestroyGPUDevice. For a borrowed GPUDevice, the returned pointer carries no ownership.
//!
//! @return The device, or nullptr if the GPUDevice is empty.
//! @warning   Ownership is given up for EVERY copy: the other copies keep using the device and none destroys it, so
//!            call SDL_DestroyGPUDevice only after they, and everything made from the device, are gone.
//! @warning   This GPUDevice stops keeping the video subsystem initialized. If nothing else keeps it initialized, it
//!            quits, which unloads the Vulkan library that the device needs; keep a Subsystem or Session.
SDL_GPUDevice *GPUDevice::release() noexcept {
    SDL_GPUDevice *result = get();
    if (owns()) {
        detail::sharedRelease(shared_);
    }
    shared_.reset();
    borrowed_ = nullptr;
    state_.reset();
    hold_.reset();
    return result;
}

//! @details The GPUDevice takes ownership of the new device as the constructor that takes an SDL_GPUDevice does; if
//! that fails, the new device is destroyed and the GPUDevice is empty. The device the GPUDevice had before is destroyed
//! if this GPUDevice owned it and no other GPUDevice shares it. Resetting to the device this GPUDevice already owns
//! does nothing.
//!
//! @param device The device to own. It may be nullptr, which leaves the GPUDevice empty.
//! @warning   Ownership is transferred. Do not call SDL_DestroyGPUDevice on the device afterward.
//! @see SDL_DestroyGPUDevice
void GPUDevice::reset(SDL_GPUDevice *device /* = nullptr */) noexcept {
    if (owns() && device == get()) {
        return;
    }
    GPUDevice adopted(device);
    swap(adopted);
}

//! @details Each GPUDevice ends up with the device of the other, owned or borrowed as it was.
//!
//! @param other The GPUDevice to exchange with
void GPUDevice::swap(GPUDevice &other) noexcept {
    hold_.swap(other.hold_);
    shared_.swap(other.shared_);
    std::swap(borrowed_, other.borrowed_);
    state_.swap(other.state_);
}

//! @details A window must be claimed before a swapchain texture can be acquired for it (see
//! GPUCommandBuffer::waitAndAcquireSwapchainTexture). Claim it once, after creating the device and the window:
//!
//! @code{.cpp}
//! GPUDevice::ShaderFormat const formats =
//!     GPUDevice::ShaderFormat::SPIRV | GPUDevice::ShaderFormat::DXIL | GPUDevice::ShaderFormat::MSL;
//! GPUDevice device(formats, false);
//! Window window("Example", 1280, 720);
//! if (!device.claimWindow(window)) {
//!     SDL_Log("The device can't draw to the window: %s", SDL_GetError());
//! }
//! @endcode
//!
//! The window's swapchain is created with GPUDevice::SwapchainComposition::SDR and GPUDevice::PresentMode::VSYNC; call
//! setSwapchainParameters to change them.
//!
//! The claim lasts until releaseWindow, or until the Window is destroyed, which releases the claim first (also when the
//! window is destroyed with its parent Window, or when a Session ends). The device and the window can therefore be
//! destroyed in either order. A claimed window keeps a copy of this GPUDevice, so the device stays alive until the
//! claim is released. A device that claims a window more than once must release it as many times.
//!
//! @param window The window to claim
//! @return true on success, false on failure (for example, when the GPUDevice or the Window is empty); call
//! SDL_GetError for the reason.
//! @note   Call this only on the thread that created the window.
//! @warning   If the window is destroyed with SDL_DestroyWindow, or by SDL_Quit without a Session, the claim is not
//!            released and the swapchain leaks.
//! @see SDL_ClaimWindowForGPUDevice
bool GPUDevice::claimWindow(Window const &window) {
    SDL_Window *raw = window.get();
    if (raw == nullptr) {
        return SDL_InvalidParamError("window");
    }
    SDL_GPUDevice *device = get();
    if (device == nullptr) {
        return SDL_ClaimWindowForGPUDevice(device, raw);
    }
    std::shared_ptr<detail::ObjectState> state = detail::getObjectState(SDL_GetWindowProperties(raw));
    if (state == nullptr) {
        return false;
    }
    if (!SDL_ClaimWindowForGPUDevice(device, raw)) {
        return false;
    }
    std::uint64_t id = 0;
    try {
        id = state->addPreDestroyStep([keep = *this, raw]() {
            if (SDL_GPUDevice *d = keep.get()) {
                SDL_ReleaseWindowFromGPUDevice(d, raw);
            }
        });
    } catch (std::bad_alloc const &) {
        id = 0;
    }
    if (id == 0) {
        SDL_ReleaseWindowFromGPUDevice(device, raw);
        return SDL_OutOfMemory();
    }
    void const *key = static_cast<void const *>(device);
    try {
        auto ids = std::static_pointer_cast<std::vector<std::uint64_t>>(state->attached(key));
        if (ids == nullptr) {
            ids = std::make_shared<std::vector<std::uint64_t>>();
            // attach returns the value it replaced, not success: read the value back to confirm it was stored.
            state->attach(key, ids);
            if (state->attached(key) != ids) {
                throw std::bad_alloc();
            }
        }
        ids->push_back(id);
    } catch (std::bad_alloc const &) {
        state->removePreDestroyStep(id);
        SDL_ReleaseWindowFromGPUDevice(device, raw);
        return SDL_OutOfMemory();
    }
    return true;
}

//! @details The device can no longer draw to the window, and the window no longer keeps the device alive. The
//! window's swapchain is destroyed, unless the device claimed the window more than once: each claim needs its own
//! release. With an empty GPUDevice or Window, nothing is released.
//!
//! @param window The window to release
//! @see SDL_ReleaseWindowFromGPUDevice
void GPUDevice::releaseWindow(Window const &window) {
    SDL_Window *raw = window.get();
    SDL_GPUDevice *device = get();
    SDL_ReleaseWindowFromGPUDevice(device, raw);
    if (device == nullptr || raw == nullptr) {
        return;
    }
    std::shared_ptr<detail::ObjectState> state = detail::getObjectState(SDL_GetWindowProperties(raw));
    if (state == nullptr) {
        return;
    }
    auto ids = std::static_pointer_cast<std::vector<std::uint64_t>>(state->attached(static_cast<void const *>(device)));
    if (ids != nullptr && !ids->empty()) {
        std::uint64_t id = ids->back();
        ids->pop_back();
        state->removePreDestroyStep(id);
    }
}

//! @details The same as constructing a GPUBuffer from this GPUDevice and the description. On failure (for example,
//! when this GPUDevice is empty), the GPUBuffer is empty; call SDL_GetError for the reason.
//!
//! @param info The description of the buffer
//! @return The buffer, or an empty GPUBuffer on failure.
//! @see SDL_CreateGPUBuffer
GPUBuffer GPUDevice::createBuffer(SDL_GPUBufferCreateInfo const &info) const { return GPUBuffer(*this, info); }

//! @details The same as constructing a GPUTransferBuffer from this GPUDevice and the description. On failure (for
//! example, when this GPUDevice is empty), the GPUTransferBuffer is empty; call SDL_GetError for the reason.
//!
//! @param info The description of the transfer buffer
//! @return The transfer buffer, or an empty GPUTransferBuffer on failure.
//! @see SDL_CreateGPUTransferBuffer
GPUTransferBuffer GPUDevice::createTransferBuffer(SDL_GPUTransferBufferCreateInfo const &info) const {
    return GPUTransferBuffer(*this, info);
}

//! @details The same as constructing a GPUSampler from this GPUDevice and the description. On failure (for example,
//! when this GPUDevice is empty), the GPUSampler is empty; call SDL_GetError for the reason.
//!
//! @param info The description of the sampler
//! @return The sampler, or an empty GPUSampler on failure.
//! @see SDL_CreateGPUSampler
GPUSampler GPUDevice::createSampler(SDL_GPUSamplerCreateInfo const &info) const { return GPUSampler(*this, info); }

//! @details The same as constructing a GPUShader from this GPUDevice and the description. On failure (for example,
//! when this GPUDevice is empty), the GPUShader is empty; call SDL_GetError for the reason.
//!
//! @param info The description of the shader
//! @return The shader, or an empty GPUShader on failure.
//! @see SDL_CreateGPUShader
GPUShader GPUDevice::createShader(SDL_GPUShaderCreateInfo const &info) const { return GPUShader(*this, info); }

//! @details The same as constructing a GPUGraphicsPipeline from this GPUDevice and the description. On failure (for
//! example, when this GPUDevice is empty), the GPUGraphicsPipeline is empty; call SDL_GetError for the reason.
//!
//! @param info The description of the pipeline
//! @return The pipeline, or an empty GPUGraphicsPipeline on failure.
//! @see SDL_CreateGPUGraphicsPipeline
GPUGraphicsPipeline GPUDevice::createGraphicsPipeline(SDL_GPUGraphicsPipelineCreateInfo const &info) const {
    return GPUGraphicsPipeline(*this, info);
}

//! @details The same as constructing a GPUTexture from this GPUDevice and the description. On failure (for example,
//! when this GPUDevice is empty), the GPUTexture is empty; call SDL_GetError for the reason.
//!
//! @param info The description of the texture
//! @return The texture, or an empty GPUTexture on failure.
//! @see SDL_CreateGPUTexture
GPUTexture GPUDevice::createTexture(SDL_GPUTextureCreateInfo const &info) const { return GPUTexture(*this, info); }

//! @details The same as constructing a GPUCommandBuffer from this GPUDevice. Record commands in the buffer, then finish
//! it with GPUCommandBuffer::submit, GPUCommandBuffer::submitAndAcquireFence or GPUCommandBuffer::cancel. If it has not
//! been finished when the GPUCommandBuffer is destroyed, it is cancelled, or submitted if a swapchain texture was
//! acquired with it.
//!
//! On failure (for example, when this GPUDevice is empty), the GPUCommandBuffer is empty; call SDL_GetError for the
//! reason.
//!
//! @return The command buffer, or an empty GPUCommandBuffer on failure.
//! @note   Use the buffer, and submit or cancel it, on the thread that acquired it.
//! @see SDL_AcquireGPUCommandBuffer
GPUCommandBuffer GPUDevice::acquireCommandBuffer() { return GPUCommandBuffer(*this); }

//! @details It blocks the calling thread until the commands of the command buffers that the fences came from have
//! finished on the GPU: those of every fence, or of any one of them.
//!
//! @code{.cpp}
//! GPUFence fences[] = {uploads.submitAndAcquireFence(), frame.submitAndAcquireFence()};
//! if (!device.waitForFences(true, fences, 2)) {
//!     SDL_Log("Waiting for the GPU failed: %s", SDL_GetError());
//! }
//! @endcode
//!
//! It fails if a fence is empty or comes from another device. With a count of 0, it returns true at once, unless the
//! GPUDevice is empty.
//!
//! @param waitAll true to wait for all of the fences, false to wait for any one of them
//! @param fences The fences, from GPUCommandBuffer::submitAndAcquireFence
//! @param count The number of fences
//! @return true on success, false on failure; call SDL_GetError for the reason.
//! @see SDL_WaitForGPUFences
bool GPUDevice::waitForFences(bool waitAll, GPUFence const *fences, std::uint32_t count) {
    SDL_GPUDevice *device = get();
    if (count == 0) {
        return SDL_WaitForGPUFences(device, waitAll, nullptr, 0);
    }
    if (fences == nullptr) {
        return SDL_InvalidParamError("fences");
    }
    for (std::uint32_t i = 0; i < count; ++i) {
        if (fences[i].get() == nullptr || fences[i].getDevice().get() != device) {
            return SDL_InvalidParamError("fences");
        }
    }
    std::vector<SDL_GPUFence *> raw;
    try {
        raw.reserve(count);
        for (std::uint32_t i = 0; i < count; ++i) {
            raw.push_back(fences[i].get());
        }
    } catch (std::bad_alloc const &) {
        return SDL_OutOfMemory();
    }
    return SDL_WaitForGPUFences(device, waitAll, raw.data(), count);
}

//! @details A fence is signaled once the commands of the command buffer it came from have finished on the GPU. The
//! function does not wait. It fails, returning false, if the fence is empty or comes from another device.
//!
//! @param fence The fence, from GPUCommandBuffer::submitAndAcquireFence
//! @return true if the fence is signaled.
//! @see SDL_QueryGPUFence
bool GPUDevice::queryFence(GPUFence const &fence) const {
    SDL_GPUDevice *device = get();
    if (fence.get() == nullptr || fence.getDevice().get() != device) {
        return SDL_InvalidParamError("fence");
    }
    return SDL_QueryGPUFence(device, fence.get());
}

//! @details The same as fence.reset(). A GPUFence releases its fence when it is destroyed, so this is needed only to
//! release one sooner. Every fence from GPUCommandBuffer::submitAndAcquireFence must be released, one way or the
//! other.
//!
//! @param fence The fence. It is empty afterward.
//! @see SDL_ReleaseGPUFence
void GPUDevice::releaseFence(GPUFence &fence) { fence.reset(); }

} // namespace Sdlx
