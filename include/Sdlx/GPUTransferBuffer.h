#pragma once

#include "GPUDevice.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>

namespace Sdlx
{

//! An owning wrapper for an SDL_GPUTransferBuffer.
//!
//! A transfer buffer is memory that both the application and the GPU can reach. Data is uploaded to a GPUBuffer or
//! GPUTexture by writing it to an upload transfer buffer and recording a copy, and downloaded the other way round.
//!
//! A GPUTransferBuffer owns at most one SDL_GPUTransferBuffer, and keeps a copy of the GPUDevice that created it, and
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
//! The GPUTransferBuffer keeps a copy of its GPUDevice, so the device lives at least as long as the transfer buffer.
//! A GPUTransferBuffer reads as empty after SDL_Quit (no release call is made; the GPU objects leak with the device)
//! and, for a transfer buffer of a borrowed GPUDevice, once SDL destroys that device.
//!
//! @warning    A transfer buffer of a borrowed GPUDevice does not keep the device alive.

class GPUTransferBuffer
{
  private:
    // What a GPUTransferBuffer shares with its Map
    struct MapState
    {
        std::uint64_t mappedToken = 0; // The token of the live Map, or 0 if the buffer isn't mapped
        std::uint64_t lastToken = 0;   // The last token handed out
    };

  public:
    //! Creates a transfer buffer.
    GPUTransferBuffer(GPUDevice const &device, SDL_GPUTransferBufferCreateInfo const &info);

    //! Takes ownership of a transfer buffer.
    GPUTransferBuffer(GPUDevice const &device, SDL_GPUTransferBuffer *transferBuffer,
                      SDL_GPUTransferBufferCreateInfo const &info = {}) noexcept;

    //! Creates a GPUTransferBuffer that owns nothing.
    GPUTransferBuffer() noexcept;

    //! Releases the owned transfer buffer, if any, and drops the share of the device.
    ~GPUTransferBuffer();

    //! Not allowed: a GPUTransferBuffer can be moved but not copied.
    GPUTransferBuffer(GPUTransferBuffer const &) = delete;
    //! Not allowed: a GPUTransferBuffer can be moved but not copied.
    GPUTransferBuffer &operator=(GPUTransferBuffer const &) = delete;

    //! Move constructor.
    GPUTransferBuffer(GPUTransferBuffer &&other) noexcept;

    //! Move-assignment operator.
    GPUTransferBuffer &operator=(GPUTransferBuffer &&other) noexcept;

    //! Returns the owned transfer buffer, or nullptr if there is none.
    SDL_GPUTransferBuffer *get() const noexcept;

    //! Returns a copy of the GPUDevice that created the owned transfer buffer, or an empty GPUDevice if
    //! there is none.
    GPUDevice getDevice() const noexcept;

    //! Returns the description the transfer buffer was created with, or a description of zeros if it isn't known.
    //!
    //! Its props field is always 0, since the properties may no longer exist.
    //!
    //! @return	The description
    SDL_GPUTransferBufferCreateInfo const &getInfo() const noexcept { return info_; }

    //! Releases ownership of the owned SDL_GPUTransferBuffer and returns it, or nullptr if there is none.
    SDL_GPUTransferBuffer *release() noexcept;

    //! Releases the owned transfer buffer, if any.
    void reset() noexcept;

    //! Gains ownership of a new SDL_GPUTransferBuffer, releasing the old one if there is one.
    void reset(GPUDevice const &device, SDL_GPUTransferBuffer *transferBuffer,
               SDL_GPUTransferBufferCreateInfo const &info = {}) noexcept;

    //! Exchanges the SDL_GPUTransferBuffers of two GPUTransferBuffers.
    void swap(GPUTransferBuffer &other) noexcept;

    //! Exchanges the SDL_GPUTransferBuffers of two GPUTransferBuffers.
    //!
    //! Found by argument-dependent lookup, so call it unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPUTransferBuffers to exchange
    friend void swap(GPUTransferBuffer &a, GPUTransferBuffer &b) noexcept { a.swap(b); }

    //! Returns true if a transfer buffer is owned.
    //!
    //! @return	true if a transfer buffer is owned
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Returns true while a Map of this transfer buffer is live.
    //!
    //! @return	true if the transfer buffer is mapped
    bool isMapped() const noexcept;

    //! A mapping of a GPUTransferBuffer's memory into the application's address space, held for the lifetime of the
    //! Map.
    //!
    //! While a transfer buffer is mapped, its memory can be written (for an upload transfer buffer) or read (for a
    //! download transfer buffer) through data. The destructor unmaps it. A Map can't be copied or moved, and is made
    //! only by map.
    //!
    //! map refuses a transfer buffer that is already mapped (the error is `The transfer buffer is already mapped`).
    //! The GPUTransferBuffer unmaps before it releases or gives up its SDL_GPUTransferBuffer, after which the Map
    //! reads as empty and its destructor makes no SDL call. The GPUCopyPass upload and download overloads that take a
    //! GPUTransferBuffer refuse a mapped one.
    //!
    //! @warning    Don't use the data pointer after the Map is destroyed or reads as empty.
    //! @warning    The memory belongs to the graphics driver. Don't free it.

    class Map
    {
      public:
        //! Unmaps the transfer buffer, if it was mapped (wraps SDL_UnmapGPUTransferBuffer).
        ~Map();

        //! Not allowed: a Map can be moved but not copied.
        Map(Map const &) = delete;
        //! Not allowed: a Map can be moved but not copied.
        Map &operator=(Map const &) = delete;

        //! Returns true if the Map is valid: the mapping succeeded and is still live.
        //!
        //! @return	true if the Map is valid
        explicit operator bool() const noexcept { return data() != nullptr; }

        //! Returns the mapped memory, or nullptr if the mapping failed or the Map reads as empty.
        void *data() const noexcept;

        //! Returns the size of the mapped memory in bytes, or 0 if it isn't known, the mapping failed or the Map
        //! reads as empty.
        Uint32 size() const noexcept;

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
        Uint32 size_ = 0;                                 // The size of the mapped memory, if known
    };

    //! Maps the transfer buffer's memory, for the lifetime of the returned Map (wraps SDL_MapGPUTransferBuffer).
    //!
    //! On failure (no transfer buffer is owned, or it is already mapped), the Map is not valid; call SDL_GetError for
    //! the reason.
    //!
    //! @param	cycle	true to give the transfer buffer new memory if a copy still in progress uses it, so the copy
    //!					keeps the old contents; false to map the memory the copy uses. Use true when writing data
    //!					for each frame.
    //! @return A Map on this GPUTransferBuffer: `auto map = transferBuffer.map(true);`
    //! @warning    Keep the result. A discarded Map unmaps the transfer buffer at the end of the statement.
    [[nodiscard]] Map map(bool cycle) & { return Map(*this, cycle); }

    //! Deleted: a temporary GPUTransferBuffer would be released at the end of the statement, leaving the Map dangling.
    //!
    //! @param	cycle	Whether to cycle the transfer buffer
    //! @return	Never returns; the function is deleted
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
