#pragma once

#include "GPUDevice.h"

#include <SDL3/SDL.h>

namespace Sdlx
{

//! An owning wrapper for an SDL_GPUBuffer.
//!
//! A GPUBuffer owns at most one SDL_GPUBuffer, and keeps a copy of the GPUDevice that created it. It releases the
//! buffer with SDL_ReleaseGPUBuffer when the GPUBuffer is destroyed or given a different buffer. SDL frees the buffer
//! once the GPU has finished with it. A default-constructed or moved-from GPUBuffer owns nothing.
//!
//! Because the GPUBuffer keeps a copy of its GPUDevice, the device lives at least as long as the buffer. A GPUBuffer
//! reads as empty after SDL_Quit (no release call is made; the GPU objects leak with the device) and, for a buffer of
//! a borrowed GPUDevice, once SDL destroys that device.
//!
//! An SDL_GPUBuffer has no reference count, so a GPUBuffer can be moved but not copied.
//!
//! An SDL_GPUBuffer can't be asked for its size or usage, so a GPUBuffer keeps a copy of the description it was
//! created with (see getInfo).
//!
//! The wrapper never converts implicitly to SDL_GPUBuffer *. Call get to pass the buffer to an SDL function, such as
//! SDL_UploadToGPUBuffer or SDL_BindGPUVertexBuffers, or release to give up ownership of it.
//!
//! @warning    A buffer of a borrowed GPUDevice does not keep the device alive.

class GPUBuffer
{
  public:
    //! Creates a buffer.
    GPUBuffer(GPUDevice const &device, SDL_GPUBufferCreateInfo const &info);

    //! Takes ownership of a buffer.
    GPUBuffer(GPUDevice const &device, SDL_GPUBuffer *buffer, SDL_GPUBufferCreateInfo const &info = {}) noexcept;

    //! Creates a buffer and fills it with data. On failure, the result is empty; call SDL_GetError for the reason.
    //!
    //! @param	device	The device that creates the buffer
    //! @param	usage	The usage flags of the buffer
    //! @param	data	The bytes to copy into the buffer; it must not be nullptr
    //! @param	size	The size of the buffer and of the data in bytes; it must not be 0
    //! @note   The upload is submitted but not waited for. Command buffers acquired afterwards see the data.
    [[nodiscard]] static GPUBuffer createWithData(GPUDevice const &device, SDL_GPUBufferUsageFlags usage,
                                                  void const *data, Uint32 size);

    //! Creates a GPUBuffer that owns nothing.
    GPUBuffer() noexcept;

    //! Destroys the GPUBuffer, releasing the owned buffer if there is one.
    ~GPUBuffer();

    //! Not allowed: a GPUBuffer can be moved but not copied.
    GPUBuffer(GPUBuffer const &) = delete;

    //! Not allowed: a GPUBuffer can be moved but not copied.
    GPUBuffer &operator=(GPUBuffer const &) = delete;

    //! Move constructor.
    GPUBuffer(GPUBuffer &&other) noexcept;

    //! Move-assignment operator.
    GPUBuffer &operator=(GPUBuffer &&other) noexcept;

    //! Returns the owned buffer, or nullptr if there is none.
    SDL_GPUBuffer *get() const noexcept;

    //! Returns a copy of the GPUDevice that created the buffer, or an empty GPUDevice if none.
    GPUDevice getDevice() const noexcept;

    //! Returns the description the buffer was created with, or a description of zeros if it isn't known.
    //!
    //! Its props field is always 0, since the properties may no longer exist.
    //!
    //! @return	The description
    SDL_GPUBufferCreateInfo const &getInfo() const noexcept { return info_; }

    //! Releases ownership of the owned SDL_GPUBuffer and returns it, or nullptr if there is none.
    SDL_GPUBuffer *release() noexcept;

    //! Releases the owned buffer, if there is one, leaving the GPUBuffer empty.
    void reset() noexcept;

    //! Gains ownership of a new SDL_GPUBuffer, releasing the old one if there is one.
    void reset(GPUDevice const &device, SDL_GPUBuffer *buffer, SDL_GPUBufferCreateInfo const &info = {}) noexcept;

    //! Exchanges the SDL_GPUBuffers of two GPUBuffers.
    void swap(GPUBuffer &other) noexcept;

    //! Exchanges the SDL_GPUBuffers of two GPUBuffers.
    //!
    //! Found by argument-dependent lookup, so call it unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPUBuffers to exchange
    friend void swap(GPUBuffer &a, GPUBuffer &b) noexcept { a.swap(b); }

    //! Returns true if a buffer is owned.
    //!
    //! @return	true if a buffer is owned
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Sets the name of the buffer, shown by graphics debuggers.
    void setName(char const *name);

  private:
    GPUDevice device_;                // A copy of the device that created the buffer; empty if none
    SDL_GPUBuffer *buffer_ = nullptr; // The owned buffer
    SDL_GPUBufferCreateInfo info_;    // Its description, with props 0
};

} // namespace Sdlx
