#pragma once

#include "Properties.h"
#include "Window.h"

#include <SDL3/SDL.h>

#include <memory>

namespace Sdlx
{

namespace detail
{
class ObjectState;
template <typename T> struct SharedBlock;
struct SubsystemHoldState;
} // namespace detail

class GPUBuffer;
class GPUCommandBuffer;
class GPUComputePipeline;
class GPUFence;
class GPUGraphicsPipeline;
class GPUSampler;
class GPUShader;
class GPUTexture;
class GPUTransferBuffer;

//! A copyable share of an SDL_GPUDevice, or a borrowed view of one.
//!
//! A GPUDevice is in one of three kinds. An empty GPUDevice has no device. An owner holds a share of a device it
//! created or adopted; copies of an owner own the same device, and the last owner copy destroys it with
//! SDL_DestroyGPUDevice. An SDL_GPUDevice has no reference count, and the resources created from a GPUDevice keep
//! copies of it, so the device outlives them. A borrowed GPUDevice (see borrow) only observes a device that someone
//! else owns.
//!
//! An owner holds the SDL video subsystem: the creating constructors initialize video if needed, and video quits
//! with the last hold. Keep a Subsystem or Session at application scope.
//!
//! After SDL_Quit every copy reads as empty and makes no destroy call, so the device leaks.
//!
//! The wrapper never converts implicitly to SDL_GPUDevice *. Call get to pass the device to an SDL function, such as
//! SDL_CreateGPUTexture, or release to give up ownership of it.
//!
//! @warning    A raw SDL_DestroyGPUDevice on the get() of an owner is not detected by the owners and the resources.
//! @warning    release disowns every copy of the device.
//! @warning    Use from several threads follows SDL's GPU rules; claim a window on the window's thread.

class GPUDevice
{
  public:
    //! Creates a GPU device.
    GPUDevice(SDL_GPUShaderFormat formats, bool debugMode, char const *name = nullptr);

    //! Creates a GPU device with properties.
    explicit GPUDevice(Properties const &props);

    //! Takes ownership of a GPU device, and holds the video subsystem.
    explicit GPUDevice(SDL_GPUDevice *device = nullptr) noexcept;

    //! Borrows a GPU device without owning it.
    [[nodiscard]] static GPUDevice borrow(SDL_GPUDevice *device) noexcept;

    //! Destroys the GPUDevice.
    //!
    //! The last owner copy destroys the device (SDL_DestroyGPUDevice), and then the video hold is let go.
    ~GPUDevice() = default;

    //! Copy constructor.
    //!
    //! A copy of an owner owns the same device; a copy of a borrowed GPUDevice is borrowed.
    //!
    //! @param	other	The GPUDevice to copy
    GPUDevice(GPUDevice const &other) noexcept = default;

    //! Copy-assignment operator.
    GPUDevice &operator=(GPUDevice const &other) noexcept;

    //! Move constructor.
    GPUDevice(GPUDevice &&other) noexcept;

    //! Move-assignment operator.
    GPUDevice &operator=(GPUDevice &&other) noexcept;

    //! Returns the device, or nullptr if there is none, or if SDL destroyed a borrowed one or SDL_Quit ran.
    SDL_GPUDevice *get() const noexcept;

    //! Returns true if this GPUDevice is an owner of a live device, false if it is empty or borrowed.
    bool owns() const noexcept;

    //! Gives up the device and returns it, or nullptr if there is none.
    SDL_GPUDevice *release() noexcept;

    //! Gains ownership of a new SDL_GPUDevice, letting go of the old one.
    void reset(SDL_GPUDevice *device = nullptr) noexcept;

    //! Exchanges two GPUDevices.
    void swap(GPUDevice &other) noexcept;

    //! Exchanges two GPUDevices.
    //!
    //! Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPUDevices to exchange
    friend void swap(GPUDevice &a, GPUDevice &b) noexcept { a.swap(b); }

    //! Returns true if a device is available (see get).
    //!
    //! @return	true if a device is available
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! @name Drivers
    //! These wrap the SDL functions that tell which GPU drivers are available, before a device is created.
    //! supportsShaderFormats and supportsProperties return false unless the SDL video subsystem is initialized.
    //! @{

    //! Returns the number of GPU drivers built into SDL (wraps SDL_GetNumGPUDrivers).
    //!
    //! Some of them may not work on this system.
    //!
    //! @return	The number of drivers
    static int getNumDrivers() { return SDL_GetNumGPUDrivers(); }

    //! Returns the name of a GPU driver built into SDL, such as "vulkan", "direct3d12" or "metal", or nullptr if the
    //! index is out of range (wraps SDL_GetGPUDriver).
    //!
    //! @param	index	The index of the driver, from 0 to getNumDrivers() - 1
    //! @return	The name of the driver, or nullptr
    static char const *getDriverName(int index) { return SDL_GetGPUDriver(index); }

    //! Returns true if a driver that accepts any of the shader formats is available on this system (wraps
    //! SDL_GPUSupportsShaderFormats).
    //!
    //! @param	formats		The shader formats (SDL_GPU_SHADERFORMAT_* flags, combined with |)
    //! @param	name		The name of the driver to check, or nullptr to check them all
    //! @return	true if a driver is available
    static bool supportsShaderFormats(SDL_GPUShaderFormat formats, char const *name = nullptr)
    {
        return SDL_GPUSupportsShaderFormats(formats, name);
    }

    //! Returns true if a device could be created with the properties (wraps SDL_GPUSupportsProperties).
    //!
    //! @param	props	The properties
    //! @return	true if a device could be created
    static bool supportsProperties(Properties const &props) { return SDL_GPUSupportsProperties(props.get()); }

    //! @}

    //! @name Device values
    //! These wrap the SDL functions that describe a device. A function returns the value given on failure (for
    //! example, when no device is owned); call SDL_GetError for the reason.
    //! @{

    //! Returns the name of the device's driver, or nullptr on failure (wraps SDL_GetGPUDeviceDriver).
    //!
    //! @return	The name of the driver, or nullptr
    char const *getDriver() const { return SDL_GetGPUDeviceDriver(get()); }

    //! Returns the shader formats the device accepts (SDL_GPU_SHADERFORMAT_* flags), or 0 on failure (wraps
    //! SDL_GetGPUShaderFormats).
    //!
    //! @return	The shader formats, or 0
    SDL_GPUShaderFormat getShaderFormats() const { return SDL_GetGPUShaderFormats(get()); }

    //! Returns the device's properties, such as its name and driver version, as a borrowed Properties (it never
    //! destroys them; they are destroyed with the device), or an empty Properties if no device is owned (wraps
    //! SDL_GetGPUDeviceProperties).
    //!
    //! @return	The device's properties
    Properties getProperties() const { return Properties::borrow(SDL_GetGPUDeviceProperties(get())); }

    //! Returns true if the device can create textures of a format, type and usage (wraps
    //! SDL_GPUTextureSupportsFormat).
    //!
    //! @param	format	The texture format
    //! @param	type	The texture type
    //! @param	usage	The texture usage (SDL_GPU_TEXTUREUSAGE_* flags, combined with |)
    //! @return	true if the textures are supported
    bool textureSupportsFormat(SDL_GPUTextureFormat format, SDL_GPUTextureType type,
                               SDL_GPUTextureUsageFlags usage) const
    {
        return SDL_GPUTextureSupportsFormat(get(), format, type, usage);
    }

    //! Returns true if the device can create multisampled textures of a format with a sample count (wraps
    //! SDL_GPUTextureSupportsSampleCount).
    //!
    //! @param	format		The texture format
    //! @param	sampleCount	The sample count
    //! @return	true if the textures are supported
    bool textureSupportsSampleCount(SDL_GPUTextureFormat format, SDL_GPUSampleCount sampleCount) const
    {
        return SDL_GPUTextureSupportsSampleCount(get(), format, sampleCount);
    }

    //! @}

    //! @name Windows
    //! These wrap the SDL functions that let the device draw to a window, through the window's swapchain. A function
    //! that returns bool returns false on failure (for example, when no device is owned, or the window isn't claimed
    //! by the device); call SDL_GetError for the reason.
    //! @{

    //! Claims a window, creating a swapchain for it, so the device can draw to it.
    bool claimWindow(Window const &window);

    //! Releases a window claimed by the device, destroying its swapchain.
    void releaseWindow(Window const &window);

    //! Returns true if a claimed window supports a swapchain composition (wraps
    //! SDL_WindowSupportsGPUSwapchainComposition).
    //!
    //! @param	window		The window, claimed by the device
    //! @param	composition	The swapchain composition
    //! @return	true if the composition is supported
    bool windowSupportsSwapchainComposition(Window const &window, SDL_GPUSwapchainComposition composition) const
    {
        return SDL_WindowSupportsGPUSwapchainComposition(get(), window.get(), composition);
    }

    //! Returns true if a claimed window supports a present mode (wraps SDL_WindowSupportsGPUPresentMode).
    //!
    //! @param	window		The window, claimed by the device
    //! @param	presentMode	The present mode
    //! @return	true if the present mode is supported
    bool windowSupportsPresentMode(Window const &window, SDL_GPUPresentMode presentMode) const
    {
        return SDL_WindowSupportsGPUPresentMode(get(), window.get(), presentMode);
    }

    //! Changes the swapchain composition and present mode of a claimed window (wraps
    //! SDL_SetGPUSwapchainParameters).
    //!
    //! @param	window		The window, claimed by the device
    //! @param	composition	The swapchain composition. It must be supported (see
    //!						windowSupportsSwapchainComposition).
    //! @param	presentMode	The present mode. It must be supported (see windowSupportsPresentMode).
    //! @return	true on success
    bool setSwapchainParameters(Window const &window, SDL_GPUSwapchainComposition composition,
                                SDL_GPUPresentMode presentMode)
    {
        return SDL_SetGPUSwapchainParameters(get(), window.get(), composition, presentMode);
    }

    //! Returns the texture format of a claimed window's swapchain, or SDL_GPU_TEXTUREFORMAT_INVALID on failure (wraps
    //! SDL_GetGPUSwapchainTextureFormat).
    //!
    //! @param	window	The window, claimed by the device
    //! @return	The texture format
    SDL_GPUTextureFormat getSwapchainTextureFormat(Window const &window) const
    {
        return SDL_GetGPUSwapchainTextureFormat(get(), window.get());
    }

    //! Waits until a swapchain texture of a claimed window is available (wraps SDL_WaitForGPUSwapchain).
    //!
    //! @param	window	The window, claimed by the device
    //! @return	true on success
    bool waitForSwapchain(Window const &window) { return SDL_WaitForGPUSwapchain(get(), window.get()); }

    //! Sets the number of frames that can be rendering at once, from 1 to 3 (wraps SDL_SetGPUAllowedFramesInFlight).
    //!
    //! The default is 2. Fewer frames lowers the latency, but may lower the frame rate.
    //!
    //! @param	count	The number of frames. A value outside 1 to 3 is clamped, but on a device created in debug mode
    //!					it fails an SDL assertion first.
    //! @return	true on success
    bool setAllowedFramesInFlight(Uint32 count) { return SDL_SetGPUAllowedFramesInFlight(get(), count); }

    //! @}

    //! @name Resources
    //! These create resources that belong to this device. Include the resource's header (for example
    //! <Sdlx/GPUTexture.h>) to call its function, because GPUDevice.h only forward-declares the resource classes.
    //! Each returns an empty wrapper on failure (for example, when this GPUDevice is empty); call SDL_GetError for the
    //! reason.
    //! @{

    //! Creates a buffer (see the matching GPUBuffer constructor).
    [[nodiscard]] GPUBuffer createBuffer(SDL_GPUBufferCreateInfo const &info) const;

    //! Creates a transfer buffer (see the matching GPUTransferBuffer constructor).
    [[nodiscard]] GPUTransferBuffer createTransferBuffer(SDL_GPUTransferBufferCreateInfo const &info) const;

    //! Creates a sampler (see the matching GPUSampler constructor).
    [[nodiscard]] GPUSampler createSampler(SDL_GPUSamplerCreateInfo const &info) const;

    //! Creates a shader (see the matching GPUShader constructor).
    [[nodiscard]] GPUShader createShader(SDL_GPUShaderCreateInfo const &info) const;

    //! Creates a compute pipeline (see the matching GPUComputePipeline constructor).
    [[nodiscard]] GPUComputePipeline createComputePipeline(SDL_GPUComputePipelineCreateInfo const &info) const;

    //! Creates a graphics pipeline (see the matching GPUGraphicsPipeline constructor).
    [[nodiscard]] GPUGraphicsPipeline createGraphicsPipeline(SDL_GPUGraphicsPipelineCreateInfo const &info) const;

    //! Creates a texture (see the matching GPUTexture constructor).
    [[nodiscard]] GPUTexture createTexture(SDL_GPUTextureCreateInfo const &info) const;

    //! @}

    //! @name Commands and synchronization
    //! These wrap the SDL functions that start work on the device and wait for it. A function that returns bool
    //! returns false on failure (for example, when this GPUDevice is empty); call SDL_GetError for the reason.
    //! @{

    //! Acquires a command buffer to record commands in (see the matching GPUCommandBuffer constructor).
    [[nodiscard]] GPUCommandBuffer acquireCommandBuffer();

    //! Waits until the device has finished all of its work (wraps SDL_WaitForGPUIdle).
    //!
    //! @return	true on success
    bool waitForIdle() { return SDL_WaitForGPUIdle(get()); }

    //! Waits until all, or any, of a set of fences are signaled.
    bool waitForFences(bool waitAll, GPUFence const *fences, Uint32 count);

    //! Returns true if a fence is signaled, meaning that the work it follows has finished.
    bool queryFence(GPUFence const &fence) const;

    //! Releases a fence.
    void releaseFence(GPUFence &fence);

    //! @}

  private:
    std::shared_ptr<detail::SubsystemHoldState> hold_;           // Owner: the video hold; outlives shared_.
    std::shared_ptr<detail::SharedBlock<SDL_GPUDevice>> shared_; // Owner: the share of the device.
    SDL_GPUDevice *borrowed_ = nullptr;                          // Borrowed: the observed device.
    std::shared_ptr<detail::ObjectState> state_; // Borrowed: the device's state block, through its properties.
};

} // namespace Sdlx
