#pragma once

#include "Enums.h"
#include "Properties.h"
#include "Window.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>
#include <type_traits>

namespace Sdlx {

namespace detail {
class ObjectState;
template <typename T> struct SharedBlock;
struct SubsystemHoldState;
} // namespace detail

class GPUBuffer;
class GPUCommandBuffer;
class GPUFence;
class GPUGraphicsPipeline;
class GPUSampler;
class GPUShader;
class GPUTexture;
class GPUTransferBuffer;

//! A GPU device, from which GPU resources and command buffers are made.
//!
//! A GPU device gives an application direct use of the graphics hardware, to draw with its own shaders. Create one by
//! naming the shader formats the application can provide, and claim a window (claimWindow) to draw to it. The
//! resources that drawing needs are made from the device: GPUShader, GPUGraphicsPipeline, GPUBuffer, GPUTexture,
//! GPUSampler and GPUTransferBuffer. To draw, acquire a GPUCommandBuffer, record passes in it and submit it. A Renderer
//! can draw with a GPU device too (see the Renderer constructor that takes a GPUDevice).
//!
//! Copies of a GPUDevice share one device, which is destroyed with the last copy. Everything made from a GPUDevice
//! keeps a copy of it, so the device stays alive while any resource, command buffer or fence made from it exists.
//!
//! A borrowed GPUDevice (see borrow) refers to a device that something else owns, such as the device a GPU renderer
//! created for itself. It never destroys the device and does not keep it alive, and it becomes empty when the device
//! is destroyed. owns tells whether a GPUDevice owns its device or borrows it.
//!
//! A GPUDevice that owns a device keeps the video subsystem initialized while it exists. When the last one is
//! destroyed, the video subsystem quits unless something else keeps it initialized, so keep a Session or a Subsystem
//! for the life of the application.
//!
//! A default-constructed or moved-from GPUDevice is empty: get returns nullptr and its functions fail. After SDL_Quit,
//! every GPUDevice is empty, and a device that still existed is never destroyed; destroy every GPUDevice, and
//! everything made from it, before SDL_Quit.
//!
//! Functions report failure with false, nullptr, 0 or an empty object; call SDL_GetError for the reason.
//!
//! get returns the SDL_GPUDevice, for SDL functions that GPUDevice doesn't provide.
//!
//! @warning    Do not call SDL_DestroyGPUDevice on the pointer that get returns. The GPUDevices that share the device,
//!             and everything made from it, would go on using it.
//! @warning    release gives up ownership for every copy of the GPUDevice, not only for the one it is called on.
//! @warning    Using a device from several threads is subject to the threading rules in SDL_gpu.h. Claim a window on
//!             the thread that created the window.
//! @see SDL_GPUDevice, SDL_DestroyGPUDevice

class GPUDevice {
  public:
    //! A set of shader formats.
    //!
    //! @see SDL_GPUShaderFormat
    enum class ShaderFormat : SDL_GPUShaderFormat {
        //! No format.
        INVALID = SDL_GPU_SHADERFORMAT_INVALID,
        //! Shaders for platforms under a non-disclosure agreement.
        PRIVATE = SDL_GPU_SHADERFORMAT_PRIVATE,
        //! SPIR-V shaders, for Vulkan.
        SPIRV = SDL_GPU_SHADERFORMAT_SPIRV,
        //! DXBC SM5_1 shaders, for Direct3D 12.
        DXBC = SDL_GPU_SHADERFORMAT_DXBC,
        //! DXIL SM6_0 shaders, for Direct3D 12.
        DXIL = SDL_GPU_SHADERFORMAT_DXIL,
        //! MSL shaders, for Metal.
        MSL = SDL_GPU_SHADERFORMAT_MSL,
        //! Precompiled metallib shaders, for Metal.
        METALLIB = SDL_GPU_SHADERFORMAT_METALLIB,
    };

    //! How a swapchain presents frames.
    //!
    //! @see SDL_GPUPresentMode
    enum class PresentMode : std::underlying_type_t<SDL_GPUPresentMode> {
        //! Waits for vertical sync; frames are never dropped.
        VSYNC = SDL_GPU_PRESENTMODE_VSYNC,
        //! Presents at once, which can tear.
        IMMEDIATE = SDL_GPU_PRESENTMODE_IMMEDIATE,
        //! Waits for vertical sync and replaces a waiting frame with a newer one.
        MAILBOX = SDL_GPU_PRESENTMODE_MAILBOX,
    };

    //! The number of samples per pixel of a GPU texture.
    //!
    //! @see SDL_GPUSampleCount
    enum class SampleCount : std::underlying_type_t<SDL_GPUSampleCount> {
        //! No multisampling.
        X1 = SDL_GPU_SAMPLECOUNT_1,
        //! MSAA 2x.
        X2 = SDL_GPU_SAMPLECOUNT_2,
        //! MSAA 4x.
        X4 = SDL_GPU_SAMPLECOUNT_4,
        //! MSAA 8x.
        X8 = SDL_GPU_SAMPLECOUNT_8,
    };

    //! How a swapchain composes its colors.
    //!
    //! @see SDL_GPUSwapchainComposition
    enum class SwapchainComposition : std::underlying_type_t<SDL_GPUSwapchainComposition> {
        //! Standard dynamic range in sRGB.
        SDR = SDL_GPU_SWAPCHAINCOMPOSITION_SDR,
        //! Standard dynamic range with linear values that the GPU converts to sRGB.
        SDR_LINEAR = SDL_GPU_SWAPCHAINCOMPOSITION_SDR_LINEAR,
        //! High dynamic range in extended linear sRGB.
        HDR_EXTENDED_LINEAR = SDL_GPU_SWAPCHAINCOMPOSITION_HDR_EXTENDED_LINEAR,
        //! High dynamic range in HDR10 with the ST 2084 curve.
        HDR10_ST2084 = SDL_GPU_SWAPCHAINCOMPOSITION_HDR10_ST2084,
    };

    //! Creates a GPU device.
    GPUDevice(ShaderFormat formats, bool debugMode, char const *name = nullptr);

    //! Creates a GPU device from a set of properties.
    explicit GPUDevice(Properties const &props);

    //! Takes ownership of a GPU device.
    explicit GPUDevice(SDL_GPUDevice *device = nullptr) noexcept;

    //! Makes a GPUDevice that refers to a device without owning it.
    [[nodiscard]] static GPUDevice borrow(SDL_GPUDevice *device) noexcept;

    //! Destroys the GPUDevice.
    //!
    //! The device itself is destroyed only if this GPUDevice owns it and no other GPUDevice shares it.
    //!
    //! @see SDL_DestroyGPUDevice
    ~GPUDevice() = default;

    //! Copies a GPUDevice; the copies share one device.
    GPUDevice(GPUDevice const &other) noexcept = default;

    //! Assigns a copy of a GPUDevice.
    GPUDevice &operator=(GPUDevice const &other) noexcept;

    //! Moves a GPUDevice.
    GPUDevice(GPUDevice &&other) noexcept;

    //! Move-assigns a GPUDevice.
    GPUDevice &operator=(GPUDevice &&other) noexcept;

    //! Returns the device.
    SDL_GPUDevice *get() const noexcept;

    //! Tests whether the GPUDevice owns its device.
    bool owns() const noexcept;

    //! Gives up ownership of the device and returns it.
    SDL_GPUDevice *release() noexcept;

    //! Replaces the device with another, or with none.
    void reset(SDL_GPUDevice *device = nullptr) noexcept;

    //! Exchanges the contents of two GPUDevices.
    void swap(GPUDevice &other) noexcept;

    //! Exchanges the contents of two GPUDevices.
    //!
    //! The same as a.swap(b). It is found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param a,b The GPUDevices to exchange
    friend void swap(GPUDevice &a, GPUDevice &b) noexcept { a.swap(b); }

    //! Tests whether the GPUDevice has a device.
    //!
    //! A GPUDevice is empty if it was default-constructed, moved from, released or reset to nothing, if it is borrowed
    //! and its device has been destroyed, or after SDL_Quit.
    //!
    //! @return true if the GPUDevice has a device.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! @name Drivers
    //! These tell which GPU drivers there are, before a device is created. supportsShaderFormats and supportsProperties
    //! need the video subsystem: they return false if it isn't initialized.
    //! @{

    //! Returns the number of GPU drivers built into SDL.
    //!
    //! Every driver that SDL was built with is counted, whether or not it works on this system. To find out whether
    //! one does, give its name to supportsShaderFormats.
    //!
    //! @return The number of drivers.
    //! @see SDL_GetNumGPUDrivers
    static int getNumDrivers() { return SDL_GetNumGPUDrivers(); }

    //! Returns the name of a GPU driver built into SDL.
    //!
    //! The names are short identifiers such as "vulkan", "direct3d12" and "metal". The drivers are listed in the order
    //! in which they are tried when a device is created without naming one.
    //!
    //! @param index The index of the driver, from 0 to getNumDrivers() - 1
    //! @return The name of the driver, or nullptr if the index is out of range.
    //! @see SDL_GetGPUDriver
    static char const *getDriverName(int index) { return SDL_GetGPUDriver(index); }

    //! Tests whether a driver that accepts any of a set of shader formats works on this system.
    //!
    //! If it returns true, a device can be created with the same shader formats and driver name.
    //!
    //! @param formats The shader formats, combined with |
    //! @param name The name of the driver to check, or nullptr to check them all
    //! @return true if such a driver works on this system.
    //! @see SDL_GPUSupportsShaderFormats
    static bool supportsShaderFormats(ShaderFormat formats, char const *name = nullptr) {
        return SDL_GPUSupportsShaderFormats(static_cast<SDL_GPUShaderFormat>(formats), name);
    }

    //! Tests whether a device could be created from a set of properties.
    //!
    //! The properties are the ones that the constructor that takes a Properties accepts.
    //!
    //! @param props The properties
    //! @return true if a device could be created.
    //! @see SDL_GPUSupportsProperties
    static bool supportsProperties(Properties const &props) { return SDL_GPUSupportsProperties(props.get()); }

    //! @}

    //! @name Device values
    //! These describe the device. On failure (for example, when the GPUDevice is empty), each returns the value given
    //! below; call SDL_GetError for the reason.
    //! @{

    //! Returns the name of the device's driver.
    //!
    //! It is one of the names that getDriverName returns, such as "vulkan".
    //!
    //! @return The name of the driver, or nullptr on failure.
    //! @see SDL_GetGPUDeviceDriver
    char const *getDriver() const { return SDL_GetGPUDeviceDriver(get()); }

    //! Returns the shader formats the device accepts.
    //!
    //! A shader created on the device must be in one of these formats.
    //!
    //! @return The shader formats, or no formats on failure.
    //! @see SDL_GetGPUShaderFormats
    ShaderFormat getShaderFormats() const { return static_cast<ShaderFormat>(SDL_GetGPUShaderFormats(get())); }

    //! Returns the device's properties.
    //!
    //! The properties describe the device, with values such as its name (SDL_PROP_GPU_DEVICE_NAME_STRING) and the name
    //! and version of its driver. Which ones are present depends on the driver. They belong to the device: the returned
    //! Properties never destroys them, and they are destroyed with the device.
    //!
    //! @return The device's properties, or an empty Properties if the GPUDevice is empty.
    //! @see SDL_GetGPUDeviceProperties
    Properties getProperties() const { return Properties::borrow(SDL_GetGPUDeviceProperties(get())); }

    //! Tests whether the device can create textures of a format, type and usage.
    //!
    //! Not every device supports every format for every usage, so test a combination before relying on it. It returns
    //! false if the GPUDevice is empty.
    //!
    //! @param format The texture format
    //! @param type The texture type
    //! @param usage The texture usage flags, combined with |
    //! @return true if the textures are supported.
    //! @see SDL_GPUTextureSupportsFormat
    bool textureSupportsFormat(GPUTextureFormat format, GPUTextureType type, GPUTextureUsageFlags usage) const {
        return SDL_GPUTextureSupportsFormat(get(), static_cast<SDL_GPUTextureFormat>(format),
                                            static_cast<SDL_GPUTextureType>(type),
                                            static_cast<SDL_GPUTextureUsageFlags>(usage));
    }

    //! Tests whether the device can create multisampled textures of a format with a sample count.
    //!
    //! It returns false if the GPUDevice is empty.
    //!
    //! @param format The texture format
    //! @param sampleCount The sample count
    //! @return true if the textures are supported.
    //! @see SDL_GPUTextureSupportsSampleCount
    bool textureSupportsSampleCount(GPUTextureFormat format, SampleCount sampleCount) const {
        return SDL_GPUTextureSupportsSampleCount(get(), static_cast<SDL_GPUTextureFormat>(format),
                                                 static_cast<SDL_GPUSampleCount>(sampleCount));
    }

    //! @}

    //! @name Windows
    //! These let the device draw to a window through the window's swapchain, the textures that are drawn to and then
    //! shown in the window. Apart from claimWindow, they need a window that this device has claimed. A function that
    //! returns bool returns false on failure (for example, when the GPUDevice is empty, or the window isn't claimed by
    //! the device); call SDL_GetError for the reason.
    //! @{

    //! Claims a window, so that the device can draw to it.
    bool claimWindow(Window const &window);

    //! Releases a window that the device claimed.
    void releaseWindow(Window const &window);

    //! Tests whether a claimed window supports a swapchain composition.
    //!
    //! The swapchain composition is the format and color space of the swapchain's textures, for standard or high
    //! dynamic range. Test a composition before giving it to setSwapchainParameters.
    //!
    //! @param window The window, claimed by the device
    //! @param composition The swapchain composition
    //! @return true if the composition is supported.
    //! @see SDL_WindowSupportsGPUSwapchainComposition
    bool windowSupportsSwapchainComposition(Window const &window, SwapchainComposition composition) const {
        return SDL_WindowSupportsGPUSwapchainComposition(get(), window.get(),
                                                         static_cast<SDL_GPUSwapchainComposition>(composition));
    }

    //! Tests whether a claimed window supports a present mode.
    //!
    //! The present mode is how finished frames are timed against the display's refresh. Test a present mode before
    //! giving it to setSwapchainParameters.
    //!
    //! @param window The window, claimed by the device
    //! @param presentMode The present mode
    //! @return true if the present mode is supported.
    //! @see SDL_WindowSupportsGPUPresentMode
    bool windowSupportsPresentMode(Window const &window, PresentMode presentMode) const {
        return SDL_WindowSupportsGPUPresentMode(get(), window.get(), static_cast<SDL_GPUPresentMode>(presentMode));
    }

    //! Changes the swapchain composition and present mode of a claimed window.
    //!
    //! A claimed window starts with GPUDevice::SwapchainComposition::SDR and GPUDevice::PresentMode::VSYNC, a
    //! combination that is always supported. The call fails if the window doesn't support the composition or the
    //! present mode. A change of composition can change the format of the swapchain's textures (see
    //! getSwapchainTextureFormat).
    //!
    //! @param window The window, claimed by the device
    //! @param composition The swapchain composition. It must be supported (see windowSupportsSwapchainComposition).
    //! @param presentMode The present mode. It must be supported (see windowSupportsPresentMode).
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetGPUSwapchainParameters
    bool setSwapchainParameters(Window const &window, SwapchainComposition composition, PresentMode presentMode) {
        return SDL_SetGPUSwapchainParameters(get(), window.get(), static_cast<SDL_GPUSwapchainComposition>(composition),
                                             static_cast<SDL_GPUPresentMode>(presentMode));
    }

    //! Returns the texture format of a claimed window's swapchain.
    //!
    //! A graphics pipeline that draws to the window's swapchain texture needs this format as its color target format.
    //! The format can change when setSwapchainParameters changes the composition.
    //!
    //! @param window The window, claimed by the device
    //! @return The texture format, or GPUTextureFormat::INVALID on failure.
    //! @see SDL_GetGPUSwapchainTextureFormat
    GPUTextureFormat getSwapchainTextureFormat(Window const &window) const {
        return static_cast<GPUTextureFormat>(SDL_GetGPUSwapchainTextureFormat(get(), window.get()));
    }

    //! Waits until a swapchain texture of a claimed window is available.
    //!
    //! It blocks the calling thread until GPUCommandBuffer::acquireSwapchainTexture can give a texture for the window.
    //! GPUCommandBuffer::waitAndAcquireSwapchainTexture waits and acquires in one call. Call this on the thread that
    //! created the window.
    //!
    //! @param window The window, claimed by the device
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_WaitForGPUSwapchain
    bool waitForSwapchain(Window const &window) { return SDL_WaitForGPUSwapchain(get(), window.get()); }

    //! Sets how many frames can be in flight at once.
    //!
    //! A frame is in flight from when it is submitted until the GPU has finished it. While the allowed number of frames
    //! is in flight, GPUCommandBuffer::acquireSwapchainTexture gives an empty GPUTexture and
    //! GPUCommandBuffer::waitAndAcquireSwapchainTexture waits. The default is 2. Fewer frames lower the latency, but
    //! may lower the frame rate.
    //!
    //! @param count The number of frames, from 1 to 3. A value outside 1 to 3 is clamped, but on a device created in
    //!              debug mode it fails an SDL assertion first.
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetGPUAllowedFramesInFlight
    bool setAllowedFramesInFlight(std::uint32_t count) { return SDL_SetGPUAllowedFramesInFlight(get(), count); }

    //! @}

    //! @name Resources
    //! These create resources that belong to this device. Each does the same as the matching constructor of the
    //! resource's class, and returns an empty object on failure (for example, when this GPUDevice is empty); call
    //! SDL_GetError for the reason. To call one, include the resource's header (for example `<Sdlx/GPUTexture.h>`),
    //! because GPUDevice.h only declares the names of the resource classes.
    //! @{

    //! Creates a buffer.
    [[nodiscard]] GPUBuffer createBuffer(SDL_GPUBufferCreateInfo const &info) const;

    //! Creates a transfer buffer.
    [[nodiscard]] GPUTransferBuffer createTransferBuffer(SDL_GPUTransferBufferCreateInfo const &info) const;

    //! Creates a sampler.
    [[nodiscard]] GPUSampler createSampler(SDL_GPUSamplerCreateInfo const &info) const;

    //! Creates a shader.
    [[nodiscard]] GPUShader createShader(SDL_GPUShaderCreateInfo const &info) const;

    //! Creates a graphics pipeline.
    [[nodiscard]] GPUGraphicsPipeline createGraphicsPipeline(SDL_GPUGraphicsPipelineCreateInfo const &info) const;

    //! Creates a texture.
    [[nodiscard]] GPUTexture createTexture(SDL_GPUTextureCreateInfo const &info) const;

    //! @}

    //! @name Commands and synchronization
    //! These start work on the device and wait for it to finish. A function that returns bool returns false on failure
    //! (for example, when this GPUDevice is empty); call SDL_GetError for the reason.
    //! @{

    //! Acquires a command buffer to record commands in.
    [[nodiscard]] GPUCommandBuffer acquireCommandBuffer();

    //! Waits until the device has finished all of its work.
    //!
    //! It blocks the calling thread until every submitted command buffer has finished on the GPU. To wait for
    //! particular command buffers only, use their fences (see waitForFences).
    //!
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_WaitForGPUIdle
    bool waitForIdle() { return SDL_WaitForGPUIdle(get()); }

    //! Waits until all, or any, of a set of fences are signaled.
    bool waitForFences(bool waitAll, GPUFence const *fences, std::uint32_t count);

    //! Tests whether a fence is signaled.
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

//! Lets GPUDevice::ShaderFormat values be combined with the bitwise operators.
template <> struct IsBitmask<GPUDevice::ShaderFormat> : std::true_type {};

} // namespace Sdlx
