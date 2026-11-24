#pragma once

#include <SDL3/SDL.h>

namespace Sdlx
{

//! An owning wrapper for an SDL_GPUBuffer.
//
//! A GPUBuffer owns at most one SDL_GPUBuffer, together with the device that created it, and releases it with
//! SDL_ReleaseGPUBuffer when the GPUBuffer is destroyed or given a different buffer. SDL frees the buffer once the GPU
//! has finished with it. A default-constructed or moved-from GPUBuffer owns nothing.
//!
//! An SDL_GPUBuffer has no reference count, so a GPUBuffer can be moved but not copied.
//!
//! An SDL_GPUBuffer can't be asked for its size or usage, so a GPUBuffer keeps a copy of the description it was
//! created with (see getInfo).
//!
//! The wrapper never converts implicitly to SDL_GPUBuffer *. Call get to pass the buffer to an SDL function, such as
//! SDL_UploadToGPUBuffer or SDL_BindGPUVertexBuffers, or release to give up ownership of it.
//!
//! @warning    The device must outlive the GPUBuffer. Destroy or release every GPUBuffer before the GPUDevice.

class GPUBuffer
{
  public:
    //! Creates a buffer. On failure, the GPUBuffer owns nothing; call SDL_GetError for the reason.
    //!
    //! @param	device	The device that creates the buffer (see also GPUDevice::createBuffer)
    //! @param	info	The description of the buffer. Some combinations of usage flags are invalid; for example, a
    //!					buffer can't be both a vertex and an index buffer.
    //! @note   The contents of the buffer are undefined until they are written. The data in a storage buffer must
    //!         follow the std140 layout rules.
    GPUBuffer(SDL_GPUDevice *device, SDL_GPUBufferCreateInfo const &info);

    //! Takes ownership of a buffer.
    //!
    //! @param	device	The device that created the buffer
    //! @param	buffer	The buffer to own. It may be nullptr.
    //! @param	info	The description the buffer was created with, if known, for getInfo
    //! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUBuffer.
    GPUBuffer(SDL_GPUDevice *device, SDL_GPUBuffer *buffer, SDL_GPUBufferCreateInfo const &info = {}) noexcept;

    //! Creates a GPUBuffer that owns nothing.
    GPUBuffer() noexcept : info_{} {}

    // Destructor.
    ~GPUBuffer() { destroy(device_, buffer_); }

    GPUBuffer(GPUBuffer const &) = delete;
    GPUBuffer &operator=(GPUBuffer const &) = delete;

    //! Move constructor.
    GPUBuffer(GPUBuffer &&other) noexcept;

    //! Move-assignment operator.
    GPUBuffer &operator=(GPUBuffer &&other) noexcept;

    //! Returns the owned buffer, or nullptr if there is none.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_ReleaseGPUBuffer on it.
    SDL_GPUBuffer *get() const noexcept { return buffer_; }

    //! Returns the device that created the owned buffer, or nullptr if there is none.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_DestroyGPUDevice on it.
    SDL_GPUDevice *getDevice() const noexcept { return device_; }

    //! Returns the description the buffer was created with, or a description of zeros if it isn't known. Its props
    //! field is always 0, since the properties may no longer exist.
    SDL_GPUBufferCreateInfo const &getInfo() const noexcept { return info_; }

    //! Releases ownership of the owned SDL_GPUBuffer and returns it, or nullptr if there is none.
    //!
    //! @note   Ownership is transferred. The caller must call SDL_ReleaseGPUBuffer on the returned pointer, with the
    //!         device from getDevice, which must be called first.
    SDL_GPUBuffer *release() noexcept;

    //! Gains ownership of a new SDL_GPUBuffer, releasing the old one if there is one.
    //!
    //! @param	device	The device that created the buffer, or nullptr if buffer is nullptr
    //! @param	buffer	The buffer to own. It may be nullptr.
    //! @param	info	The description the buffer was created with, if known, for getInfo
    //! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUBuffer.
    void reset(SDL_GPUDevice *device = nullptr, SDL_GPUBuffer *buffer = nullptr,
               SDL_GPUBufferCreateInfo const &info = {}) noexcept;

    //! Exchanges the SDL_GPUBuffers of two GPUBuffers.
    //!
    //! @param	other	The GPUBuffer to exchange with
    void swap(GPUBuffer &other) noexcept;

    //! Exchanges the SDL_GPUBuffers of two GPUBuffers. Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPUBuffers to exchange
    friend void swap(GPUBuffer &a, GPUBuffer &b) noexcept { a.swap(b); }

    //! Returns true if a buffer is owned.
    explicit operator bool() const noexcept { return buffer_ != nullptr; }

    //! Sets the name of the buffer, shown by graphics debuggers. It does nothing if no buffer is owned.
    //!
    //! @param	name	The name, in UTF-8
    //! @note   The name may be slow to set, and is ignored by some drivers. Set it once, not every frame.
    void setName(char const *name);

  private:
    // Releases a buffer, if there is one. SDL_ReleaseGPUBuffer(nullptr, nullptr) would set SDL's error message.
    static void destroy(SDL_GPUDevice *device, SDL_GPUBuffer *buffer) noexcept;

    SDL_GPUDevice *device_ = nullptr; // The device that created the buffer
    SDL_GPUBuffer *buffer_ = nullptr; // The owned buffer
    SDL_GPUBufferCreateInfo info_;    // The description of the buffer, with props 0
};

} // namespace Sdlx
