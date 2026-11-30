#pragma once

#include <SDL3/SDL.h>

#include "GPUDevice.h"
#include "GPUFence.h"
#include "GPUTransferBuffer.h"

#include <cstddef>
#include <vector>

namespace Sdlx
{

class GPUBuffer;
class GPUTexture;
class GPUCommandBuffer;

//! Batches uploads of data to GPU buffers and textures.
//
//! queueBuffer and queueTexture copy the data into upload transfer buffers at once, so the caller's memory need not
//! outlive the call. The uploads are packed one after another into transfer buffers of the chunk size (or a buffer of
//! their own size, if one is larger), each placed at an offset aligned to 16 bytes for a buffer upload, or to the
//! least common multiple of the texel block size and 512 for a texture upload.
//!
//! record records all the queued uploads in one copy pass of a command buffer. At the end of a successful record the
//! transfer buffers are released. SDL frees a transfer buffer only after the GPU has finished with it, so no fence or
//! wait is needed to keep them alive. The pending uploads are discarded by the destructor and by clear.
//!
//! A GPUUploader can be moved but not copied. A default-constructed or moved-from GPUUploader is empty.
//!
//! @warning A destination must stay alive until record (or a submit function) has returned, or until clear; the
//!          uploader can't detect a released destination.

class GPUUploader
{
  public:
    //! The default size of a transfer buffer, in bytes
    static constexpr Uint32 DEFAULT_CHUNK_SIZE = 4u * 1024u * 1024u;

    //! Creates an uploader. No transfer buffer is created until data is queued.
    //!
    //! @param	device		The device that the destinations belong to. If it is empty, so is the uploader.
    //! @param	chunkSize	The size of each transfer buffer; 0 sizes each to its first upload
    explicit GPUUploader(GPUDevice const &device, Uint32 chunkSize = DEFAULT_CHUNK_SIZE);

    //! Creates an empty uploader.
    GPUUploader() noexcept;

    //! Discards the pending uploads.
    ~GPUUploader();

    GPUUploader(GPUUploader const &) = delete;
    GPUUploader &operator=(GPUUploader const &) = delete;

    //! Move constructor.
    GPUUploader(GPUUploader &&other) noexcept;

    //! Move-assignment operator.
    GPUUploader &operator=(GPUUploader &&other) noexcept;

    //! Returns true if the uploader has a device.
    explicit operator bool() const noexcept { return device_.get() != nullptr; }

    //! Returns a copy of the GPUDevice, or an empty GPUDevice if the uploader is empty.
    GPUDevice getDevice() const noexcept { return device_; }

    //! Returns the number of queued uploads.
    std::size_t getPendingCount() const noexcept { return uploads_.size(); }

    //! Returns the number of transfer buffers held.
    std::size_t getTransferBufferCount() const noexcept { return transferBuffers_.size(); }

    //! Queues an upload of data to a buffer. On failure nothing is queued; call SDL_GetError for the reason.
    //!
    //! @param	destination			The buffer
    //! @param	destinationOffset	The offset in the buffer, in bytes
    //! @param	data				The data, copied before the function returns
    //! @param	size				The size of the data in bytes; 0 queues nothing and succeeds
    //! @param	cycle				true to cycle the buffer if it is in use
    bool queueBuffer(GPUBuffer const &destination, Uint32 destinationOffset, void const *data, Uint32 size,
                     bool cycle = false);

    //! Queues an upload of pixels to a region of a texture. On failure nothing is queued; call SDL_GetError for the
    //! reason.
    //!
    //! @param	destination	The texture
    //! @param	region		The region to fill; its texture field is ignored
    //! @param	pixels		The pixels, copied before the function returns
    //! @param	pitch		The size of a row of pixels (or of texel blocks) in bytes, or 0 for tightly packed rows
    //! @param	cycle		true to cycle the texture if it is in use
    bool queueTexture(GPUTexture const &destination, SDL_GPUTextureRegion const &region, void const *pixels,
                      Uint32 pitch = 0, bool cycle = false);

    //! Records the queued uploads in one copy pass and releases the transfer buffers. With nothing queued, no pass
    //! is begun. On failure the queue is kept.
    //!
    //! @param	commandBuffer	The command buffer to record in
    bool record(GPUCommandBuffer &commandBuffer);

    //! Records the queued uploads in a new command buffer and submits it. Later command buffers see the uploaded
    //! data without a CPU wait.
    bool submit();

    //! Records the queued uploads in a new command buffer and submits it. Later command buffers see the uploaded
    //! data without a CPU wait. Returns an empty fence on failure.
    [[nodiscard]] GPUFence submitAndAcquireFence();

    //! Records the queued uploads in a new command buffer, submits it and waits for the GPU to finish it. Later
    //! command buffers see the uploaded data.
    bool submitAndWait();

    //! Discards the queued uploads and releases the transfer buffers.
    void clear() noexcept;

  private:
    //! A queued upload
    struct Upload
    {
        bool isTexture;              //!< true for a texture upload
        std::size_t transferBuffer;  //!< The index of the transfer buffer
        Uint32 offset;               //!< The offset of the data in it
        SDL_GPUBuffer *buffer;       //!< The destination buffer (buffer uploads)
        Uint32 bufferOffset;         //!< The offset in the destination buffer
        Uint32 size;                 //!< The size in bytes
        SDL_GPUTexture *texture;     //!< The destination texture (texture uploads)
        SDL_GPUTextureRegion region; //!< The destination region (texture uploads)
        bool cycle;                  //!< Whether to cycle the destination
    };

    //! Finds room for an upload, creating a transfer buffer if needed.
    bool reserve(Uint64 size, Uint32 alignment, std::size_t &index, Uint32 &offset, bool &created);

    //! Copies bytes into a transfer buffer at an offset. On failure undoes the reserve.
    bool write(std::size_t index, Uint32 offset, bool created, Uint32 previousUsed, void const *source, Uint32 size,
               Uint32 srcPitch, Uint32 rowBytes, Uint32 rows);

    GPUDevice device_;                               //!< The device
    Uint32 chunkSize_ = DEFAULT_CHUNK_SIZE;          //!< The size of each transfer buffer
    std::vector<GPUTransferBuffer> transferBuffers_; //!< The transfer buffers, the last one being filled
    Uint32 used_ = 0;                                //!< Bytes used in transferBuffers_.back()
    std::vector<Upload> uploads_;                    //!< The queued uploads
};

} // namespace Sdlx
