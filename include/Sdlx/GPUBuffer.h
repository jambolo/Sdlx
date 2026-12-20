#pragma once

#include "Enums.h"
#include "GPUDevice.h"

#include <SDL3/SDL.h>

#include <cstdint>

namespace Sdlx {

//! A block of data on the GPU, such as vertices or indices.
//!
//! A buffer holds data that drawing reads on the GPU: vertices, indices, indirect draw commands, or storage data for
//! shaders. Its usage flags, fixed when it is created, say which. Create one from a GPUDevice (with the constructor,
//! GPUDevice::createBuffer or createWithData), fill it with a GPUUploader or in a GPUCopyPass, and bind it in a
//! GPURenderPass. getInfo returns the description the buffer was created with, including its size and usage.
//!
//! A GPUBuffer is move-only, and releases its buffer when it is destroyed. The buffer is freed once the GPU has
//! finished with it.
//!
//! A GPUBuffer keeps its device alive: the device is not destroyed while a buffer created from it exists. A borrowed
//! GPUDevice (see GPUDevice::borrow) is the exception.
//!
//! A default-constructed or moved-from GPUBuffer is empty: get returns nullptr. A GPUBuffer also becomes empty after
//! SDL_Quit, and one created from a borrowed GPUDevice becomes empty when that device is destroyed. A buffer that
//! still exists at SDL_Quit is never released.
//!
//! On failure, a constructor leaves the GPUBuffer empty; call SDL_GetError for the reason.
//!
//! get returns the SDL_GPUBuffer, for the SDL functions and structures that take one.
//!
//! @warning    A buffer created from a borrowed GPUDevice does not keep the device alive.
//! @warning    Do not call SDL_ReleaseGPUBuffer on the pointer that get returns.
//! @see SDL_GPUBuffer, SDL_ReleaseGPUBuffer

class GPUBuffer {
  public:
    //! The ways a GPU buffer can be used.
    //!
    //! @see SDL_GPUBufferUsageFlags
    enum class UsageFlags : SDL_GPUBufferUsageFlags {
        //! The buffer is a vertex buffer.
        VERTEX = SDL_GPU_BUFFERUSAGE_VERTEX,
        //! The buffer is an index buffer.
        INDEX = SDL_GPU_BUFFERUSAGE_INDEX,
        //! The buffer holds indirect draw arguments.
        INDIRECT = SDL_GPU_BUFFERUSAGE_INDIRECT,
        //! The buffer can be read as storage in graphics stages.
        GRAPHICS_STORAGE_READ = SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ,
        //! The buffer can be read as storage in the compute stage.
        COMPUTE_STORAGE_READ = SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ,
        //! The buffer can be written as storage in the compute stage.
        COMPUTE_STORAGE_WRITE = SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE,
    };

    //! Creates a buffer from a description.
    GPUBuffer(GPUDevice const &device, SDL_GPUBufferCreateInfo const &info);

    //! Takes ownership of an existing buffer.
    GPUBuffer(GPUDevice const &device, SDL_GPUBuffer *buffer, SDL_GPUBufferCreateInfo const &info = {}) noexcept;

    //! Creates a buffer and fills it with data.
    [[nodiscard]] static GPUBuffer createWithData(GPUDevice const &device, UsageFlags usage, void const *data,
                                                  std::uint32_t size);

    //! Creates an empty GPUBuffer.
    GPUBuffer() noexcept;

    //! Destroys the GPUBuffer.
    ~GPUBuffer();

    GPUBuffer(GPUBuffer const &) = delete;

    //! Not allowed: a GPUBuffer can be moved but not copied.
    GPUBuffer &operator=(GPUBuffer const &) = delete;

    //! Moves a buffer from another GPUBuffer.
    GPUBuffer(GPUBuffer &&other) noexcept;

    //! Replaces the buffer with one moved from another GPUBuffer.
    GPUBuffer &operator=(GPUBuffer &&other) noexcept;

    //! Returns the buffer.
    SDL_GPUBuffer *get() const noexcept;

    //! Returns the device that created the buffer.
    GPUDevice getDevice() const noexcept;

    //! Returns the description the buffer was created with.
    //!
    //! Its props field is always 0, because the properties may no longer exist. Every field is 0 for a buffer that the
    //! GPUBuffer was given without its description, and for a default-constructed, reset or moved-from GPUBuffer.
    //!
    //! @return The description.
    SDL_GPUBufferCreateInfo const &getInfo() const noexcept { return info_; }

    //! Gives up ownership of the buffer and returns it.
    SDL_GPUBuffer *release() noexcept;

    //! Releases the buffer, leaving the GPUBuffer empty.
    void reset() noexcept;

    //! Takes ownership of a different buffer.
    void reset(GPUDevice const &device, SDL_GPUBuffer *buffer, SDL_GPUBufferCreateInfo const &info = {}) noexcept;

    //! Exchanges the buffers of two GPUBuffers.
    void swap(GPUBuffer &other) noexcept;

    //! Exchanges the buffers of two GPUBuffers.
    //!
    //! Found by argument-dependent lookup, so call it unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param a,b The GPUBuffers to exchange
    friend void swap(GPUBuffer &a, GPUBuffer &b) noexcept { a.swap(b); }

    //! Tests whether the GPUBuffer holds a buffer.
    //!
    //! A GPUBuffer is empty if it was default-constructed, moved from, reset or released. It is also empty after
    //! SDL_Quit and, if it was created from a borrowed GPUDevice, after that device is destroyed.
    //!
    //! @return true if the GPUBuffer holds a buffer.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Sets the name of the buffer, shown by graphics debuggers.
    void setName(char const *name);

  private:
    GPUDevice device_;                // A copy of the device that created the buffer; empty if none
    SDL_GPUBuffer *buffer_ = nullptr; // The owned buffer
    SDL_GPUBufferCreateInfo info_;    // Its description, with props 0
};

//! Lets GPUBuffer::UsageFlags values be combined with the bitwise operators.
template <> struct IsBitmask<GPUBuffer::UsageFlags> : std::true_type {};

} // namespace Sdlx
