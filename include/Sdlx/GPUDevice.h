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
//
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
    //! Creates a GPU device. On failure, for example when no driver supports the shader formats, the GPUDevice is
    //! empty; call SDL_GetError for the reason. Initializes the video subsystem if needed and holds it while any copy
    //! of this GPUDevice exists.
    //!
    //! @param	formats		The shader formats the application can provide (SDL_GPU_SHADERFORMAT_* flags, combined
    //!						with |)
    //! @param	debugMode	true to enable the driver's debugging and validation, which is slower
    //! @param	name		The name of the driver to use (see getDriverName), or nullptr to let SDL choose
    GPUDevice(SDL_GPUShaderFormat formats, bool debugMode, char const *name = nullptr);

    //! Creates a GPU device with properties (see SDL_CreateGPUDeviceWithProperties). On failure, the GPUDevice is
    //! empty; call SDL_GetError for the reason. Initializes the video subsystem if needed and holds it while any copy
    //! of this GPUDevice exists.
    //!
    //! @param	props	The properties of the device
    explicit GPUDevice(Properties const &props);

    //! Takes ownership of a GPU device, and holds the video subsystem. If the video subsystem cannot be initialized,
    //! the device is destroyed and the GPUDevice is empty.
    //!
    //! @param	device	The device to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_DestroyGPUDevice.
    //! @warning   Never adopt a device that another GPUDevice already owns; it would be destroyed twice.
    //! @warning   The device must be live: not destroyed, and not created before an SDL_Quit.
    explicit GPUDevice(SDL_GPUDevice *device = nullptr) noexcept;

    //! Borrows a GPU device without owning it. The result observes the device through its properties, and reads as
    //! empty once SDL destroys the device (for example a GPU renderer's own device, destroyed with the renderer) or
    //! after SDL_Quit. It never holds video and never destroys the device.
    //!
    //! @param	device	The device to observe. It may be nullptr.
    //! @warning   The device must be live. A resource created from a borrowed GPUDevice does not keep the device
    //!            alive.
    [[nodiscard]] static GPUDevice borrow(SDL_GPUDevice *device) noexcept;

    //! Destructor. The last owner copy destroys the device, and then the video hold is let go.
    ~GPUDevice() = default;

    //! Copy constructor. A copy of an owner owns the same device; a copy of a borrowed GPUDevice is borrowed.
    GPUDevice(GPUDevice const &other) noexcept = default;

    //! Copy-assignment operator.
    GPUDevice &operator=(GPUDevice const &other) noexcept;

    //! Move constructor.
    GPUDevice(GPUDevice &&other) noexcept;

    //! Move-assignment operator.
    GPUDevice &operator=(GPUDevice &&other) noexcept;

    //! Returns the device, or nullptr if there is none, or if SDL destroyed a borrowed one or SDL_Quit ran.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_DestroyGPUDevice on it.
    SDL_GPUDevice *get() const noexcept;

    //! Returns true if this GPUDevice is an owner of a live device, false if it is empty or borrowed.
    bool owns() const noexcept;

    //! Gives up the device and returns it, or nullptr if there is none.
    //!
    //! @warning   Ownership passes to the caller for EVERY copy: other copies keep using the pointer and none
    //!            destroys it, so call SDL_DestroyGPUDevice only after they are all gone.
    //! @warning   Letting go of the video hold may quit video, which unloads the Vulkan loader the device needs; keep
    //!            a Subsystem or Session.
    //! @warning   The pointer from a borrowed GPUDevice carries no ownership.
    SDL_GPUDevice *release() noexcept;

    //! Gains ownership of a new SDL_GPUDevice, letting go of the old one.
    //!
    //! @param	device	The SDL_GPUDevice to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_DestroyGPUDevice.
    void reset(SDL_GPUDevice *device = nullptr) noexcept;

    //! Exchanges two GPUDevices.
    //!
    //! @param	other	The GPUDevice to exchange with
    void swap(GPUDevice &other) noexcept;

    //! Exchanges two GPUDevices. Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPUDevices to exchange
    friend void swap(GPUDevice &a, GPUDevice &b) noexcept { a.swap(b); }

    //! Returns true if a device is available (see get).
    explicit operator bool() const noexcept { return get() != nullptr; }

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
    char const *getDriver() const { return SDL_GetGPUDeviceDriver(get()); }

    //! Returns the shader formats the device accepts (SDL_GPU_SHADERFORMAT_* flags), or 0 on failure.
    SDL_GPUShaderFormat getShaderFormats() const { return SDL_GetGPUShaderFormats(get()); }

    //! Returns the device's properties, such as its name and driver version, as a borrowed Properties (it never
    //! destroys them; they are destroyed with the device), or an empty Properties if no device is owned.
    Properties getProperties() const { return Properties::borrow(SDL_GetGPUDeviceProperties(get())); }

    //! Returns true if the device can create textures of a format, type and usage.
    //!
    //! @param	format	The texture format
    //! @param	type	The texture type
    //! @param	usage	The texture usage (SDL_GPU_TEXTUREUSAGE_* flags, combined with |)
    bool textureSupportsFormat(SDL_GPUTextureFormat format, SDL_GPUTextureType type,
                               SDL_GPUTextureUsageFlags usage) const
    {
        return SDL_GPUTextureSupportsFormat(get(), format, type, usage);
    }

    //! Returns true if the device can create multisampled textures of a format with a sample count.
    //!
    //! @param	format		The texture format
    //! @param	sampleCount	The sample count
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

    //! Claims a window, creating a swapchain for it, so the device can draw to it. The claim is released before Sdlx
    //! destroys the window (also a child destroyed with its parent through Sdlx, and before SDL_Quit when a Session
    //! ends). The window keeps a copy of this GPUDevice, so the device lives until releaseWindow or the window's
    //! destruction. Claiming twice needs two releaseWindow calls.
    //!
    //! @param	window	The window to claim
    //! @note   The swapchain uses SDL_GPU_SWAPCHAINCOMPOSITION_SDR and SDL_GPU_PRESENTMODE_VSYNC; call
    //!         setSwapchainParameters to change them. Call this only on the thread that created the window.
    //! @warning    A window destroyed by a raw SDL_DestroyWindow, or by SDL_Quit without a Session, skips the step and
    //!             the swapchain leaks.
    bool claimWindow(Window const &window);

    //! Releases a window claimed by the device, destroying its swapchain.
    //!
    //! @param	window	The window to release
    void releaseWindow(Window const &window);

    //! Returns true if a claimed window supports a swapchain composition.
    //!
    //! @param	window		The window, claimed by the device
    //! @param	composition	The swapchain composition
    bool windowSupportsSwapchainComposition(Window const &window, SDL_GPUSwapchainComposition composition) const
    {
        return SDL_WindowSupportsGPUSwapchainComposition(get(), window.get(), composition);
    }

    //! Returns true if a claimed window supports a present mode.
    //!
    //! @param	window		The window, claimed by the device
    //! @param	presentMode	The present mode
    bool windowSupportsPresentMode(Window const &window, SDL_GPUPresentMode presentMode) const
    {
        return SDL_WindowSupportsGPUPresentMode(get(), window.get(), presentMode);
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
        return SDL_SetGPUSwapchainParameters(get(), window.get(), composition, presentMode);
    }

    //! Returns the texture format of a claimed window's swapchain, or SDL_GPU_TEXTUREFORMAT_INVALID on failure.
    //!
    //! @param	window	The window, claimed by the device
    SDL_GPUTextureFormat getSwapchainTextureFormat(Window const &window) const
    {
        return SDL_GetGPUSwapchainTextureFormat(get(), window.get());
    }

    //! Waits until a swapchain texture of a claimed window is available.
    //!
    //! @param	window	The window, claimed by the device
    bool waitForSwapchain(Window const &window) { return SDL_WaitForGPUSwapchain(get(), window.get()); }

    //! Sets the number of frames that can be rendering at once, from 1 to 3. The default is 2. Fewer frames lowers
    //! the latency, but may lower the frame rate.
    //!
    //! @param	count	The number of frames. A value outside 1 to 3 is clamped, but on a device created in debug mode
    //!					it fails an SDL assertion first.
    bool setAllowedFramesInFlight(Uint32 count) { return SDL_SetGPUAllowedFramesInFlight(get(), count); }

    //! @}

    //! @name Resources
    //! These create resources that belong to this device. Include the resource's header (for example
    //! <Sdlx/GPUTexture.h>) to call its function, because GPUDevice.h only forward-declares the resource classes.
    //! Each returns an empty wrapper on failure (for example, when this GPUDevice is empty); call SDL_GetError for the
    //! reason.
    //! @{

    //! Creates a buffer (see the matching GPUBuffer constructor).
    //!
    //! @param	info	The description of the buffer
    [[nodiscard]] GPUBuffer createBuffer(SDL_GPUBufferCreateInfo const &info) const;

    //! Creates a transfer buffer (see the matching GPUTransferBuffer constructor).
    //!
    //! @param	info	The description of the transfer buffer
    [[nodiscard]] GPUTransferBuffer createTransferBuffer(SDL_GPUTransferBufferCreateInfo const &info) const;

    //! Creates a sampler (see the matching GPUSampler constructor).
    //!
    //! @param	info	The description of the sampler
    [[nodiscard]] GPUSampler createSampler(SDL_GPUSamplerCreateInfo const &info) const;

    //! Creates a shader (see the matching GPUShader constructor).
    //!
    //! @param	info	The description of the shader
    [[nodiscard]] GPUShader createShader(SDL_GPUShaderCreateInfo const &info) const;

    //! Creates a compute pipeline (see the matching GPUComputePipeline constructor).
    //!
    //! @param	info	The description of the pipeline
    [[nodiscard]] GPUComputePipeline createComputePipeline(SDL_GPUComputePipelineCreateInfo const &info) const;

    //! Creates a graphics pipeline (see the matching GPUGraphicsPipeline constructor).
    //!
    //! @param	info	The description of the pipeline
    [[nodiscard]] GPUGraphicsPipeline createGraphicsPipeline(SDL_GPUGraphicsPipelineCreateInfo const &info) const;

    //! Creates a texture (see the matching GPUTexture constructor).
    //!
    //! @param	info	The description of the texture
    [[nodiscard]] GPUTexture createTexture(SDL_GPUTextureCreateInfo const &info) const;

    //! @}

    //! @name Commands and synchronization
    //! These wrap the SDL functions that start work on the device and wait for it. A function that returns bool
    //! returns false on failure (for example, when this GPUDevice is empty); call SDL_GetError for the reason.
    //! @{

    //! Acquires a command buffer to record commands in (see the matching GPUCommandBuffer constructor). On failure
    //! (for example, when this GPUDevice is empty), the GPUCommandBuffer holds no buffer; call SDL_GetError for
    //! the reason.
    //!
    //! @note   Submit or cancel the buffer on the thread that acquired it. If it is still pending when the
    //!         GPUCommandBuffer is destroyed, it is cancelled (or submitted, if it acquired a swapchain texture).
    [[nodiscard]] GPUCommandBuffer acquireCommandBuffer();

    //! Waits until the device has finished all of its work.
    bool waitForIdle() { return SDL_WaitForGPUIdle(get()); }

    //! Waits until all, or any, of a set of fences are signaled. Fails if a fence is empty or from another device.
    //!
    //! @param	waitAll		true to wait for all of the fences, false to wait for any of them
    //! @param	fences		The fences, from GPUCommandBuffer::submitAndAcquireFence
    //! @param	count		The number of fences
    bool waitForFences(bool waitAll, GPUFence const *fences, Uint32 count);

    //! Returns true if a fence is signaled, meaning that the work it follows has finished. Fails if the fence is
    //! empty or from another device.
    //!
    //! @param	fence	The fence, from GPUCommandBuffer::submitAndAcquireFence
    bool queryFence(GPUFence const &fence) const;

    //! Releases a fence. Every fence from GPUCommandBuffer::submitAndAcquireFence must be released, or destroyed.
    //!
    //! @param	fence	The fence. It is empty afterward.
    void releaseFence(GPUFence &fence);

    //! @}

  private:
    std::shared_ptr<detail::SubsystemHoldState> hold_;           //!< Owner: the video hold; outlives shared_.
    std::shared_ptr<detail::SharedBlock<SDL_GPUDevice>> shared_; //!< Owner: the share of the device.
    SDL_GPUDevice *borrowed_ = nullptr;                          //!< Borrowed: the observed device.
    std::shared_ptr<detail::ObjectState> state_; //!< Borrowed: the device's state block, through its properties.
};

} // namespace Sdlx
