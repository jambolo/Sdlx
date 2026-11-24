#pragma once

#include <SDL3/SDL.h>

namespace Sdlx
{

//! An owning wrapper for an SDL_GPUTransferBuffer.
//
//! A transfer buffer is memory that both the application and the GPU can reach. Data is uploaded to a GPUBuffer or
//! GPUTexture by writing it to an upload transfer buffer and recording a copy, and downloaded the other way round.
//!
//! A GPUTransferBuffer owns at most one SDL_GPUTransferBuffer, together with the device that created it, and
//! releases it with SDL_ReleaseGPUTransferBuffer when the GPUTransferBuffer is destroyed or given a different
//! transfer buffer. SDL frees it once the GPU has finished with it. A default-constructed or moved-from
//! GPUTransferBuffer owns nothing.
//!
//! An SDL_GPUTransferBuffer has no reference count, so a GPUTransferBuffer can be moved but not copied.
//!
//! An SDL_GPUTransferBuffer can't be asked for its size or usage, so a GPUTransferBuffer keeps a copy of the
//! description it was created with (see getInfo).
//!
//! The wrapper never converts implicitly to SDL_GPUTransferBuffer *. Call get to pass the transfer buffer to an SDL
//! function, such as SDL_UploadToGPUBuffer, or release to give up ownership of it. Call map to reach its memory.
//!
//! @warning    The device must outlive the GPUTransferBuffer. Destroy or release every GPUTransferBuffer before the
//!             GPUDevice.

class GPUTransferBuffer
{
  public:
    //! Creates a transfer buffer. On failure, the GPUTransferBuffer owns nothing; call SDL_GetError for the reason.
    //!
    //! @param	device	The device that creates the transfer buffer (see also GPUDevice::createTransferBuffer)
    //! @param	info	The description of the transfer buffer: SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD or
    //!					SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, and its size
    GPUTransferBuffer(SDL_GPUDevice *device, SDL_GPUTransferBufferCreateInfo const &info);

    //! Takes ownership of a transfer buffer.
    //!
    //! @param	device			The device that created the transfer buffer
    //! @param	transferBuffer	The transfer buffer to own. It may be nullptr.
    //! @param	info			The description the transfer buffer was created with, if known, for getInfo
    //! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUTransferBuffer.
    GPUTransferBuffer(SDL_GPUDevice *device, SDL_GPUTransferBuffer *transferBuffer,
                      SDL_GPUTransferBufferCreateInfo const &info = {}) noexcept;

    //! Creates a GPUTransferBuffer that owns nothing.
    GPUTransferBuffer() noexcept : info_{} {}

    // Destructor.
    ~GPUTransferBuffer() { destroy(device_, transferBuffer_); }

    GPUTransferBuffer(GPUTransferBuffer const &) = delete;
    GPUTransferBuffer &operator=(GPUTransferBuffer const &) = delete;

    //! Move constructor.
    GPUTransferBuffer(GPUTransferBuffer &&other) noexcept;

    //! Move-assignment operator.
    GPUTransferBuffer &operator=(GPUTransferBuffer &&other) noexcept;

    //! Returns the owned transfer buffer, or nullptr if there is none.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_ReleaseGPUTransferBuffer on it.
    SDL_GPUTransferBuffer *get() const noexcept { return transferBuffer_; }

    //! Returns the device that created the owned transfer buffer, or nullptr if there is none.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_DestroyGPUDevice on it.
    SDL_GPUDevice *getDevice() const noexcept { return device_; }

    //! Returns the description the transfer buffer was created with, or a description of zeros if it isn't known.
    //! Its props field is always 0, since the properties may no longer exist.
    SDL_GPUTransferBufferCreateInfo const &getInfo() const noexcept { return info_; }

    //! Releases ownership of the owned SDL_GPUTransferBuffer and returns it, or nullptr if there is none.
    //!
    //! @note   Ownership is transferred. The caller must call SDL_ReleaseGPUTransferBuffer on the returned pointer,
    //!         with the device from getDevice, which must be called first.
    SDL_GPUTransferBuffer *release() noexcept;

    //! Gains ownership of a new SDL_GPUTransferBuffer, releasing the old one if there is one.
    //!
    //! @param	device			The device that created the transfer buffer, or nullptr if transferBuffer is nullptr
    //! @param	transferBuffer	The transfer buffer to own. It may be nullptr.
    //! @param	info			The description the transfer buffer was created with, if known, for getInfo
    //! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUTransferBuffer.
    void reset(SDL_GPUDevice *device = nullptr, SDL_GPUTransferBuffer *transferBuffer = nullptr,
               SDL_GPUTransferBufferCreateInfo const &info = {}) noexcept;

    //! Exchanges the SDL_GPUTransferBuffers of two GPUTransferBuffers.
    //!
    //! @param	other	The GPUTransferBuffer to exchange with
    void swap(GPUTransferBuffer &other) noexcept;

    //! Exchanges the SDL_GPUTransferBuffers of two GPUTransferBuffers. Found by argument-dependent lookup, so call it
    //! unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPUTransferBuffers to exchange
    friend void swap(GPUTransferBuffer &a, GPUTransferBuffer &b) noexcept { a.swap(b); }

    //! Returns true if a transfer buffer is owned.
    explicit operator bool() const noexcept { return transferBuffer_ != nullptr; }

    //! A mapping of a GPUTransferBuffer's memory into the application's address space, held for the lifetime of the
    //! Map.
    //
    //! While a transfer buffer is mapped, its memory can be written (for an upload transfer buffer) or read (for a
    //! download transfer buffer) through data. The destructor unmaps it. A Map can't be copied or moved.
    //!
    //! @warning    Mappings don't nest. Don't map a transfer buffer that is already mapped, and destroy the Map
    //!             before recording a copy that uses the transfer buffer. The GPUTransferBuffer must keep its
    //!             SDL_GPUTransferBuffer for as long as the Map exists.
    //! @warning    The memory belongs to the graphics driver. Don't free it.

    class Map
    {
      public:
        //! Unmaps the transfer buffer, if it was mapped.
        ~Map();

        Map(Map const &) = delete;
        Map &operator=(Map const &) = delete;

        //! Returns true if the mapping succeeded.
        explicit operator bool() const noexcept { return data_ != nullptr; }

        //! Returns the mapped memory, or nullptr if the mapping failed.
        void *data() const noexcept { return data_; }

        //! Returns the size of the mapped memory in bytes, from the transfer buffer's description, or 0 if it isn't
        //! known or the mapping failed.
        Uint32 size() const noexcept { return size_; }

      private:
        friend class GPUTransferBuffer;

        Map(SDL_GPUDevice *device, SDL_GPUTransferBuffer *transferBuffer, Uint32 size, bool cycle);

        SDL_GPUDevice *device_ = nullptr;                 // The device that created the transfer buffer
        SDL_GPUTransferBuffer *transferBuffer_ = nullptr; // The mapped transfer buffer
        void *data_ = nullptr;                            // The mapped memory, or nullptr if the Map is not valid
        Uint32 size_ = 0;                                 // The size of the mapped memory, if known
    };

    //! Maps the transfer buffer's memory, for the lifetime of the returned Map. On failure (for example, when no
    //! transfer buffer is owned), the Map is not valid; call SDL_GetError for the reason.
    //!
    //! @param	cycle	true to give the transfer buffer new memory if a copy still in progress uses it, so the copy
    //!					keeps the old contents; false to map the memory the copy uses. Use true when writing data
    //!					for each frame.
    //! @return A Map on this GPUTransferBuffer: `auto map = transferBuffer.map(true);`
    //! @warning    Keep the result. A discarded Map unmaps the transfer buffer at the end of the statement.
    [[nodiscard]] Map map(bool cycle) & { return Map(device_, transferBuffer_, info_.size, cycle); }

    //! Deleted: a temporary GPUTransferBuffer would be released at the end of the statement, leaving the Map dangling.
    //!
    //! @param	cycle	Whether to cycle the transfer buffer
    Map map(bool cycle) && = delete;

  private:
    // Releases a transfer buffer, if there is one. SDL_ReleaseGPUTransferBuffer(nullptr, nullptr) would set SDL's
    // error message.
    static void destroy(SDL_GPUDevice *device, SDL_GPUTransferBuffer *transferBuffer) noexcept;

    SDL_GPUDevice *device_ = nullptr;                 // The device that created the transfer buffer
    SDL_GPUTransferBuffer *transferBuffer_ = nullptr; // The owned transfer buffer
    SDL_GPUTransferBufferCreateInfo info_;            // The description of the transfer buffer, with props 0
};

} // namespace Sdlx
