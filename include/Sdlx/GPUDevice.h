#pragma once

#include "GPUBuffer.h"
#include "GPUCommandBuffer.h"
#include "GPUComputePipeline.h"
#include "GPUGraphicsPipeline.h"
#include "GPUSampler.h"
#include "GPUShader.h"
#include "GPUTexture.h"
#include "GPUTransferBuffer.h"
#include "Properties.h"
#include "Window.h"

#include <SDL3/SDL.h>

namespace Sdlx
{

//! An owning wrapper for an SDL_GPUDevice.
//
//! A GPUDevice owns at most one SDL_GPUDevice, and destroys it with SDL_DestroyGPUDevice when the GPUDevice is
//! destroyed or given a different device. A default-constructed or moved-from GPUDevice owns nothing.
//!
//! An SDL_GPUDevice has no reference count, so a GPUDevice can be moved but not copied.
//!
//! The wrapper never converts implicitly to SDL_GPUDevice *. Call get to pass the device to an SDL function, such as
//! SDL_CreateGPUTexture, or release to give up ownership of it.
//!
//! @warning    Release every resource created by the device (buffers, textures, samplers, shaders, pipelines,
//!             transfer buffers and fences) before the device is destroyed. Also submit or cancel every command
//!             buffer acquired from it; a pending GPUCommandBuffer destroyed later would cancel on a destroyed device.
//! @warning    A window claimed by the device (see claimWindow) must be released from it, or the device destroyed,
//!             before the window is destroyed. Destroying the device releases the windows it claimed.

class GPUDevice
{
  public:
    //! Creates a GPU device. On failure, for example when no driver supports the shader formats, the GPUDevice owns
    //! nothing; call SDL_GetError for the reason.
    //!
    //! @param	formats		The shader formats the application can provide (SDL_GPU_SHADERFORMAT_* flags, combined
    //!						with |)
    //! @param	debugMode	true to enable the driver's debugging and validation, which is slower
    //! @param	name		The name of the driver to use (see getDriverName), or nullptr to let SDL choose
    //! @note   The SDL video subsystem must be initialized, even for a device that draws to no window.
    GPUDevice(SDL_GPUShaderFormat formats, bool debugMode, char const *name = nullptr)
        : device_(SDL_CreateGPUDevice(formats, debugMode, name))
    {
    }

    //! Creates a GPU device with properties (see SDL_CreateGPUDeviceWithProperties). On failure, the GPUDevice owns
    //! nothing; call SDL_GetError for the reason.
    //!
    //! @param	props	The properties of the device
    //! @note   The SDL video subsystem must be initialized, even for a device that draws to no window.
    explicit GPUDevice(Properties const &props) : device_(SDL_CreateGPUDeviceWithProperties(props.get())) {}

    //! Takes ownership of a GPU device.
    //!
    //! @param	device	The device to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_DestroyGPUDevice.
    explicit GPUDevice(SDL_GPUDevice *device = nullptr) noexcept : device_(device) {}

    // Destructor.
    ~GPUDevice() { destroy(device_); }

    GPUDevice(GPUDevice const &) = delete;
    GPUDevice &operator=(GPUDevice const &) = delete;

    //! Move constructor.
    GPUDevice(GPUDevice &&other) noexcept : device_(other.release()) {}

    //! Move-assignment operator.
    GPUDevice &operator=(GPUDevice &&other) noexcept;

    //! Returns the owned device, or nullptr if there is none.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_DestroyGPUDevice on it.
    SDL_GPUDevice *get() const noexcept { return device_; }

    //! Releases ownership of the owned SDL_GPUDevice and returns it, or nullptr if there is none.
    //!
    //! @note   Ownership is transferred. The caller must call SDL_DestroyGPUDevice on the returned pointer.
    SDL_GPUDevice *release() noexcept;

    //! Gains ownership of a new SDL_GPUDevice, destroying the old one if there is one.
    //!
    //! @param	device	The SDL_GPUDevice to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_DestroyGPUDevice.
    void reset(SDL_GPUDevice *device = nullptr) noexcept;

    //! Exchanges the SDL_GPUDevices of two GPUDevices.
    //!
    //! @param	other	The GPUDevice to exchange with
    void swap(GPUDevice &other) noexcept;

    //! Exchanges the SDL_GPUDevices of two GPUDevices. Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPUDevices to exchange
    friend void swap(GPUDevice &a, GPUDevice &b) noexcept { a.swap(b); }

    //! Returns true if a device is owned.
    explicit operator bool() const noexcept { return device_ != nullptr; }

    //! @name Drivers
    //! These wrap the SDL functions that tell which GPU drivers are available, before a device is created.
    //! supportsShaderFormats and supportsProperties return false unless the SDL video subsystem is initialized.
    //! @{

    //! Returns the number of GPU drivers built into SDL. Some of them may not work on this system.
    static int getNumDrivers() { return SDL_GetNumGPUDrivers(); }

    //! Returns the name of a GPU driver built into SDL, such as "vulkan", "direct3d12" or "metal", or nullptr if the
    //! index is out of range.
    //!
    //! @param	index	The index of the driver, from 0 to getNumDrivers() - 1
    static char const *getDriverName(int index) { return SDL_GetGPUDriver(index); }

    //! Returns true if a driver that accepts any of the shader formats is available on this system.
    //!
    //! @param	formats		The shader formats (SDL_GPU_SHADERFORMAT_* flags, combined with |)
    //! @param	name		The name of the driver to check, or nullptr to check them all
    static bool supportsShaderFormats(SDL_GPUShaderFormat formats, char const *name = nullptr)
    {
        return SDL_GPUSupportsShaderFormats(formats, name);
    }

    //! Returns true if a device could be created with the properties (see SDL_CreateGPUDeviceWithProperties).
    //!
    //! @param	props	The properties
    static bool supportsProperties(Properties const &props) { return SDL_GPUSupportsProperties(props.get()); }

    //! @}

    //! @name Device values
    //! These wrap the SDL functions that describe a device. A function returns the value given on failure (for
    //! example, when no device is owned); call SDL_GetError for the reason.
    //! @{

    //! Returns the name of the device's driver, or nullptr on failure.
    char const *getDriver() const { return SDL_GetGPUDeviceDriver(device_); }

    //! Returns the shader formats the device accepts (SDL_GPU_SHADERFORMAT_* flags), or 0 on failure.
    SDL_GPUShaderFormat getShaderFormats() const { return SDL_GetGPUShaderFormats(device_); }

    //! Returns the device's properties, such as its name and driver version, as a borrowed Properties (it never
    //! destroys them; they are destroyed with the device), or an empty Properties if no device is owned.
    Properties getProperties() const { return Properties::borrow(SDL_GetGPUDeviceProperties(device_)); }

    //! Returns true if the device can create textures of a format, type and usage.
    //!
    //! @param	format	The texture format
    //! @param	type	The texture type
    //! @param	usage	The texture usage (SDL_GPU_TEXTUREUSAGE_* flags, combined with |)
    bool textureSupportsFormat(SDL_GPUTextureFormat format, SDL_GPUTextureType type,
                               SDL_GPUTextureUsageFlags usage) const
    {
        return SDL_GPUTextureSupportsFormat(device_, format, type, usage);
    }

    //! Returns true if the device can create multisampled textures of a format with a sample count.
    //!
    //! @param	format		The texture format
    //! @param	sampleCount	The sample count
    bool textureSupportsSampleCount(SDL_GPUTextureFormat format, SDL_GPUSampleCount sampleCount) const
    {
        return SDL_GPUTextureSupportsSampleCount(device_, format, sampleCount);
    }

    //! @}

    //! @name Windows
    //! These wrap the SDL functions that let the device draw to a window, through the window's swapchain. A function
    //! that returns bool returns false on failure (for example, when no device is owned, or the window isn't claimed
    //! by the device); call SDL_GetError for the reason.
    //! @{

    //! Claims a window, creating a swapchain for it, so the device can draw to it.
    //!
    //! @param	window	The window to claim
    //! @note   The swapchain uses SDL_GPU_SWAPCHAINCOMPOSITION_SDR and SDL_GPU_PRESENTMODE_VSYNC; call
    //!         setSwapchainParameters to change them. Call this only on the thread that created the window.
    //! @warning    Release the window (see releaseWindow), or destroy the device, before destroying the window.
    bool claimWindow(Window const &window) { return SDL_ClaimWindowForGPUDevice(device_, window.get()); }

    //! Releases a window claimed by the device, destroying its swapchain.
    //!
    //! @param	window	The window to release
    void releaseWindow(Window const &window) { SDL_ReleaseWindowFromGPUDevice(device_, window.get()); }

    //! Returns true if a claimed window supports a swapchain composition.
    //!
    //! @param	window		The window, claimed by the device
    //! @param	composition	The swapchain composition
    bool windowSupportsSwapchainComposition(Window const &window, SDL_GPUSwapchainComposition composition) const
    {
        return SDL_WindowSupportsGPUSwapchainComposition(device_, window.get(), composition);
    }

    //! Returns true if a claimed window supports a present mode.
    //!
    //! @param	window		The window, claimed by the device
    //! @param	presentMode	The present mode
    bool windowSupportsPresentMode(Window const &window, SDL_GPUPresentMode presentMode) const
    {
        return SDL_WindowSupportsGPUPresentMode(device_, window.get(), presentMode);
    }

    //! Changes the swapchain composition and present mode of a claimed window.
    //!
    //! @param	window		The window, claimed by the device
    //! @param	composition	The swapchain composition. It must be supported (see
    //!						windowSupportsSwapchainComposition).
    //! @param	presentMode	The present mode. It must be supported (see windowSupportsPresentMode).
    bool setSwapchainParameters(Window const &window, SDL_GPUSwapchainComposition composition,
                                SDL_GPUPresentMode presentMode)
    {
        return SDL_SetGPUSwapchainParameters(device_, window.get(), composition, presentMode);
    }

    //! Returns the texture format of a claimed window's swapchain, or SDL_GPU_TEXTUREFORMAT_INVALID on failure.
    //!
    //! @param	window	The window, claimed by the device
    SDL_GPUTextureFormat getSwapchainTextureFormat(Window const &window) const
    {
        return SDL_GetGPUSwapchainTextureFormat(device_, window.get());
    }

    //! Waits until a swapchain texture of a claimed window is available.
    //!
    //! @param	window	The window, claimed by the device
    bool waitForSwapchain(Window const &window) { return SDL_WaitForGPUSwapchain(device_, window.get()); }

    //! Sets the number of frames that can be rendering at once, from 1 to 3. The default is 2. Fewer frames lowers
    //! the latency, but may lower the frame rate.
    //!
    //! @param	count	The number of frames. A value outside 1 to 3 is clamped, but on a device created in debug mode
    //!					it fails an SDL assertion first.
    bool setAllowedFramesInFlight(Uint32 count) { return SDL_SetGPUAllowedFramesInFlight(device_, count); }

    //! @}

    //! @name Resources
    //! These create resources that belong to this device. Each returns a wrapper that owns nothing on failure (for
    //! example, when this GPUDevice owns nothing); call SDL_GetError for the reason.
    //! @{

    //! Creates a buffer (see the matching GPUBuffer constructor).
    //!
    //! @param	info	The description of the buffer
    //! @warning    The buffer must be destroyed or released before this device.
    [[nodiscard]] GPUBuffer createBuffer(SDL_GPUBufferCreateInfo const &info) const
    {
        return GPUBuffer(device_, info);
    }

    //! Creates a transfer buffer (see the matching GPUTransferBuffer constructor).
    //!
    //! @param	info	The description of the transfer buffer
    //! @warning    The transfer buffer must be destroyed or released before this device.
    [[nodiscard]] GPUTransferBuffer createTransferBuffer(SDL_GPUTransferBufferCreateInfo const &info) const
    {
        return GPUTransferBuffer(device_, info);
    }

    //! Creates a sampler (see the matching GPUSampler constructor).
    //!
    //! @param	info	The description of the sampler
    //! @warning    The sampler must be destroyed or released before this device.
    [[nodiscard]] GPUSampler createSampler(SDL_GPUSamplerCreateInfo const &info) const
    {
        return GPUSampler(device_, info);
    }

    //! Creates a shader (see the matching GPUShader constructor).
    //!
    //! @param	info	The description of the shader
    //! @warning    The shader must be destroyed or released before this device.
    [[nodiscard]] GPUShader createShader(SDL_GPUShaderCreateInfo const &info) const
    {
        return GPUShader(device_, info);
    }

    //! Creates a compute pipeline (see the matching GPUComputePipeline constructor).
    //!
    //! @param	info	The description of the pipeline
    //! @warning    The pipeline must be destroyed or released before this device.
    [[nodiscard]] GPUComputePipeline createComputePipeline(SDL_GPUComputePipelineCreateInfo const &info) const
    {
        return GPUComputePipeline(device_, info);
    }

    //! Creates a graphics pipeline (see the matching GPUGraphicsPipeline constructor).
    //!
    //! @param	info	The description of the pipeline
    //! @warning    The pipeline must be destroyed or released before this device.
    [[nodiscard]] GPUGraphicsPipeline createGraphicsPipeline(SDL_GPUGraphicsPipelineCreateInfo const &info) const
    {
        return GPUGraphicsPipeline(device_, info);
    }

    //! Creates a texture (see the matching GPUTexture constructor).
    //!
    //! @param	info	The description of the texture
    //! @warning    The texture must be destroyed or released before this device.
    [[nodiscard]] GPUTexture createTexture(SDL_GPUTextureCreateInfo const &info) const
    {
        return GPUTexture(device_, info);
    }

    //! @}

    //! @name Commands and synchronization
    //! These wrap the SDL functions that start work on the device and wait for it. A function that returns bool
    //! returns false on failure (for example, when no device is owned); call SDL_GetError for the reason.
    //! @{

    //! Acquires a command buffer to record commands in (see the matching GPUCommandBuffer constructor). On failure
    //! (for example, when this GPUDevice owns nothing), the GPUCommandBuffer holds no buffer; call SDL_GetError for
    //! the reason.
    //!
    //! @note   Submit or cancel the buffer on the thread that acquired it. If it is still pending when the
    //!         GPUCommandBuffer is destroyed, it is cancelled (or submitted, if it acquired a swapchain texture).
    [[nodiscard]] GPUCommandBuffer acquireCommandBuffer() { return GPUCommandBuffer(device_); }

    //! Waits until the device has finished all of its work.
    bool waitForIdle() { return SDL_WaitForGPUIdle(device_); }

    //! Waits until all, or any, of a set of fences are signaled.
    //!
    //! @param	waitAll		true to wait for all of the fences, false to wait for any of them
    //! @param	fences		The fences, from SDL_SubmitGPUCommandBufferAndAcquireFence
    //! @param	count		The number of fences
    bool waitForFences(bool waitAll, SDL_GPUFence *const *fences, Uint32 count)
    {
        return SDL_WaitForGPUFences(device_, waitAll, fences, count);
    }

    //! Returns true if a fence is signaled, meaning that the work it follows has finished.
    //!
    //! @param	fence	The fence
    bool queryFence(SDL_GPUFence *fence) const { return SDL_QueryGPUFence(device_, fence); }

    //! Releases a fence. Every fence from SDL_SubmitGPUCommandBufferAndAcquireFence must be released.
    //!
    //! @param	fence	The fence. It is invalid afterward.
    void releaseFence(SDL_GPUFence *fence) { SDL_ReleaseGPUFence(device_, fence); }

    //! @}

  private:
    // Destroys a device, if there is one. SDL_DestroyGPUDevice(nullptr) would set SDL's error message.
    static void destroy(SDL_GPUDevice *device) noexcept;

    SDL_GPUDevice *device_ = nullptr; // The owned device
};

} // namespace Sdlx
