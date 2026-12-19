#pragma once

#include "GPUDevice.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>

namespace Sdlx {

//! Memory that the application and the GPU can both reach, for moving data to and from the GPU.
//!
//! Data reaches a GPUBuffer or GPUTexture through an upload transfer buffer: map it (map), write the data, end the
//! mapping, then record a copy from it in a GPUCopyPass. A download goes the other way: record a copy into a download
//! transfer buffer, wait until the GPU has finished the command buffer (with a GPUFence, for example), then map it and
//! read the data. The usage, upload or download, and the size are fixed when the transfer buffer is created. Create one
//! from a GPUDevice, with the constructor or GPUDevice::createTransferBuffer. For uploads, a GPUUploader can manage the
//! transfer buffers instead. getInfo returns the description the transfer buffer was created with.
//!
//! A GPUTransferBuffer is move-only, and releases its transfer buffer when it is destroyed. The transfer buffer is
//! freed once the GPU has finished with it. A GPUTransferBuffer keeps its device alive: the device is not destroyed
//! while a transfer buffer created from it exists.
//!
//! A default-constructed or moved-from GPUTransferBuffer is empty: get returns nullptr. A GPUTransferBuffer also
//! becomes empty after SDL_Quit, and one created from a borrowed GPUDevice becomes empty when that device is destroyed.
//! A transfer buffer that still exists at SDL_Quit is never released.
//!
//! On failure, a constructor leaves the GPUTransferBuffer empty; call SDL_GetError for the reason.
//!
//! get returns the SDL_GPUTransferBuffer, for the SDL functions and structures that take one.
//!
//! @warning    A transfer buffer created from a borrowed GPUDevice does not keep the device alive.
//! @warning    Do not call SDL_ReleaseGPUTransferBuffer on the pointer that get returns.
//! @see SDL_GPUTransferBuffer, SDL_ReleaseGPUTransferBuffer

class GPUTransferBuffer {
  private:
    // What a GPUTransferBuffer shares with its Map
    struct MapState {
        std::uint64_t mappedToken = 0; // The token of the live Map, or 0 if the buffer isn't mapped
        std::uint64_t lastToken = 0;   // The last token handed out
    };

  public:
    //! Creates a transfer buffer from a description.
    GPUTransferBuffer(GPUDevice const &device, SDL_GPUTransferBufferCreateInfo const &info);

    //! Takes ownership of an existing transfer buffer.
    GPUTransferBuffer(GPUDevice const &device, SDL_GPUTransferBuffer *transferBuffer,
                      SDL_GPUTransferBufferCreateInfo const &info = {}) noexcept;

    //! Creates an empty GPUTransferBuffer.
    GPUTransferBuffer() noexcept;

    //! Destroys the GPUTransferBuffer.
    ~GPUTransferBuffer();

    GPUTransferBuffer(GPUTransferBuffer const &) = delete;
    //! Not allowed: a GPUTransferBuffer can be moved but not copied.
    GPUTransferBuffer &operator=(GPUTransferBuffer const &) = delete;

    //! Moves a transfer buffer from another GPUTransferBuffer.
    GPUTransferBuffer(GPUTransferBuffer &&other) noexcept;

    //! Replaces the transfer buffer with one moved from another GPUTransferBuffer.
    GPUTransferBuffer &operator=(GPUTransferBuffer &&other) noexcept;

    //! Returns the transfer buffer.
    SDL_GPUTransferBuffer *get() const noexcept;

    //! Returns the device that created the transfer buffer.
    GPUDevice getDevice() const noexcept;

    //! Returns the description the transfer buffer was created with.
    //!
    //! Its props field is always 0, because the properties may no longer exist. Every field is 0 for a transfer buffer
    //! that the GPUTransferBuffer was given without its description, and for a default-constructed, reset or
    //! moved-from GPUTransferBuffer.
    //!
    //! @return The description.
    SDL_GPUTransferBufferCreateInfo const &getInfo() const noexcept { return info_; }

    //! Gives up ownership of the transfer buffer and returns it.
    SDL_GPUTransferBuffer *release() noexcept;

    //! Releases the transfer buffer, leaving the GPUTransferBuffer empty.
    void reset() noexcept;

    //! Takes ownership of a different transfer buffer.
    void reset(GPUDevice const &device, SDL_GPUTransferBuffer *transferBuffer,
               SDL_GPUTransferBufferCreateInfo const &info = {}) noexcept;

    //! Exchanges the transfer buffers of two GPUTransferBuffers.
    void swap(GPUTransferBuffer &other) noexcept;

    //! Exchanges the transfer buffers of two GPUTransferBuffers.
    //!
    //! Found by argument-dependent lookup, so call it unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param a,b The GPUTransferBuffers to exchange
    friend void swap(GPUTransferBuffer &a, GPUTransferBuffer &b) noexcept { a.swap(b); }

    //! Tests whether the GPUTransferBuffer holds a transfer buffer.
    //!
    //! A GPUTransferBuffer is empty if it was default-constructed, moved from, reset or released. It is also empty
    //! after SDL_Quit and, if it was created from a borrowed GPUDevice, after that device is destroyed.
    //!
    //! @return true if the GPUTransferBuffer holds a transfer buffer.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Tests whether the transfer buffer is mapped.
    bool isMapped() const noexcept;

    //! A scoped mapping of a transfer buffer's memory.
    //!
    //! map returns a Map, which makes the transfer buffer's memory available to the application until the Map is
    //! destroyed. Write the data to upload into an upload transfer buffer, or read downloaded data from a download
    //! transfer buffer, through data. Destroy the Map before recording a copy that uses the transfer buffer: the
    //! GPUCopyPass functions that take a GPUTransferBuffer fail while it is mapped.
    //!
    //! @code{.cpp}
    //! {
    //!     GPUTransferBuffer::Map map = transferBuffer.map(true);
    //!     if (!map) {
    //!         SDL_Log("Mapping failed: %s", SDL_GetError());
    //!         return;
    //!     }
    //!     SDL_memcpy(map.data(), vertices, sizeof(vertices));
    //! } // the transfer buffer is unmapped
    //! copyPass.uploadToBuffer(transferBuffer, 0, vertexBuffer, 0, sizeof(vertices), false);
    //! @endcode
    //!
    //! A Map can be neither copied nor moved. map fails while another Map of the transfer buffer holds a mapping, so
    //! end one mapping before starting the next. If mapping fails, the Map is empty (it tests false); call
    //! SDL_GetError for the reason. The Map also becomes empty when its GPUTransferBuffer releases or gives up the
    //! transfer buffer (when it is destroyed, reset, released or assigned to), after SDL_Quit, and, for a transfer
    //! buffer created from a borrowed GPUDevice, when that device is destroyed. An empty Map does nothing when it is
    //! destroyed. Moving the GPUTransferBuffer leaves the Map as it is.
    //!
    //! @warning    Do not use the pointer that data returns after the Map is destroyed or becomes empty.
    //! @warning    The memory belongs to the graphics driver. Do not free it.
    //! @note       Keep the Map in a named variable. A temporary Map ends at the end of its statement.
    //! @see SDL_MapGPUTransferBuffer, SDL_UnmapGPUTransferBuffer

    class Map {
      public:
        //! Destroys the Map, ending the mapping.
        //!
        //! @see SDL_UnmapGPUTransferBuffer
        ~Map();

        Map(Map const &) = delete;
        //! Not allowed: a Map can be neither copied nor moved.
        Map &operator=(Map const &) = delete;

        //! Tests whether the Map holds a mapping.
        //!
        //! A Map is empty if mapping failed, or if the mapping has ended because its GPUTransferBuffer released or
        //! gave up the transfer buffer, because of SDL_Quit, or because a borrowed device was destroyed.
        //!
        //! @return true if the Map holds a mapping.
        explicit operator bool() const noexcept { return data() != nullptr; }

        //! Returns the mapped memory.
        void *data() const noexcept;

        //! Returns the size of the mapped memory, in bytes.
        std::uint32_t size() const noexcept;

      private:
        friend class GPUTransferBuffer;

        Map(GPUTransferBuffer &transferBuffer, bool cycle);

        // Returns true if the mapping succeeded and neither unmapped nor quit since
        bool live() const noexcept;

        GPUDevice device_;                                // A copy of the device that created the transfer buffer
        std::shared_ptr<MapState> state_;                 // Shared with the GPUTransferBuffer
        std::uint64_t token_ = 0;                         // The token of this mapping
        SDL_GPUTransferBuffer *transferBuffer_ = nullptr; // The mapped transfer buffer
        void *data_ = nullptr;                            // The mapped memory, or nullptr if the Map is not valid
        std::uint32_t size_ = 0;                          // The size of the mapped memory, if known
    };

    //! Maps the transfer buffer's memory.
    //!
    //! The memory stays mapped until the returned Map is destroyed or becomes empty (see Map). Mapping fails if the
    //! GPUTransferBuffer is empty or the transfer buffer is already mapped; the Map is then empty; call SDL_GetError
    //! for the reason.
    //!
    //! @param cycle true to give the transfer buffer new memory if a copy still in progress uses it, so the copy keeps
    //! the old contents; false to map the memory the copy uses. Use true when writing data for each frame.
    //! @return The mapping: `auto map = transferBuffer.map(true);`
    //! @warning    Keep the result in a named variable. A discarded Map unmaps the transfer buffer at the end of the
    //!             statement.
    //! @see SDL_MapGPUTransferBuffer
    [[nodiscard]] Map map(bool cycle) & { return Map(*this, cycle); }

    //! Not allowed: a temporary GPUTransferBuffer would release its transfer buffer before the Map is used.
    //!
    //! @param cycle Whether to cycle the transfer buffer
    //! @return Nothing; the function can't be called.
    Map map(bool cycle) && = delete;

  private:
    // Unmaps the transfer buffer if a Map of it is live.
    void unmap() noexcept;

    GPUDevice device_;                                // A copy of the creating device; empty if none
    SDL_GPUTransferBuffer *transferBuffer_ = nullptr; // The owned transfer buffer
    SDL_GPUTransferBufferCreateInfo info_;            // Its description, with props 0
    std::shared_ptr<MapState> mapState_;              // Shared with the live Map; created on first map
};

} // namespace Sdlx
