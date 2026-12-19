#pragma once

#include <SDL3/SDL.h>

#include "GPUDevice.h"
#include "GPUFence.h"
#include "GPUTransferBuffer.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace Sdlx {

class GPUBuffer;
class GPUTexture;
class GPUCommandBuffer;

//! A batch of uploads of data to GPU buffers and textures.
//!
//! An uploader gathers uploads, then records them all in one copy pass. queueBuffer and queueTexture copy the data
//! into upload transfer buffers at once, so the caller's memory can be reused or freed as soon as they return. Nothing
//! reaches the GPU until the uploads are recorded in a command buffer and that command buffer is submitted: record
//! adds them to the caller's command buffer, and submit, submitAndAcquireFence and submitAndWait record them in a
//! command buffer of their own and submit it. Command buffers acquired after that see
//! the uploaded data. The uploader can then be used for the next batch.
//!
//! @code{.cpp}
//! GPUUploader uploader(device);
//! uploader.queueBuffer(vertexBuffer, 0, vertices, sizeof(vertices));
//! uploader.queueTexture(texture, SDL_GPUTextureRegion{nullptr, 0, 0, 0, 0, 0, width, height, 1}, pixels);
//! // The data is copied already: vertices and pixels can be freed.
//! if (!uploader.submit()) {
//!     SDL_Log("Upload failed: %s", SDL_GetError());
//! }
//! // Command buffers acquired from now on see the uploaded data.
//! @endcode
//!
//! The uploads share transfer buffers of the chunk size given to the constructor; an upload larger than that gets a
//! transfer buffer of its own size. Once the uploads are recorded, the uploader releases its transfer buffers; they
//! are freed after the GPU has finished with them, so no fence or wait is needed to keep them alive. Uploads that are
//! never recorded are discarded by clear and by the destructor.
//!
//! A GPUUploader is move-only. A default-constructed or moved-from GPUUploader is empty: it has no device, and its
//! functions fail. An uploader whose device is empty is empty too. Functions report failure with false or an empty
//! GPUFence; call SDL_GetError for the reason.
//!
//! @warning A destination must stay alive until record (or a submit function) has returned, or until clear; the
//!          uploader can't detect a destination that has been released.
//! @see SDL_UploadToGPUBuffer, SDL_UploadToGPUTexture

class GPUUploader {
  public:
    //! The default size of a transfer buffer, in bytes.
    static constexpr std::uint32_t DEFAULT_CHUNK_SIZE = 4u * 1024u * 1024u;

    //! Creates an uploader for a device.
    explicit GPUUploader(GPUDevice const &device, std::uint32_t chunkSize = DEFAULT_CHUNK_SIZE);

    //! Creates an empty uploader.
    GPUUploader() noexcept;

    //! Destroys the uploader.
    ~GPUUploader();

    GPUUploader(GPUUploader const &) = delete;

    //! Not allowed: a GPUUploader can be moved but not copied.
    GPUUploader &operator=(GPUUploader const &) = delete;

    //! Moves the uploads of another GPUUploader.
    GPUUploader(GPUUploader &&other) noexcept;

    //! Replaces the uploads with those moved from another GPUUploader.
    GPUUploader &operator=(GPUUploader &&other) noexcept;

    //! Tests whether the uploader has a device.
    //!
    //! An uploader is empty if it was default-constructed or moved from, or if its device is empty (for example, after
    //! SDL_Quit).
    //!
    //! @return true if the uploader has a device.
    explicit operator bool() const noexcept { return device_.get() != nullptr; }

    //! Returns the device the uploader uploads to.
    //!
    //! The result shares the device with the uploader.
    //!
    //! @return The device, or an empty GPUDevice if the uploader is empty.
    GPUDevice getDevice() const noexcept { return device_; }

    //! Returns the number of queued uploads.
    //!
    //! These are the uploads queued since the last successful record or submit, or the last clear.
    //!
    //! @return The number of queued uploads.
    std::size_t getPendingCount() const noexcept { return uploads_.size(); }

    //! Returns the number of transfer buffers the uploader holds.
    //!
    //! The queued uploads are held in these transfer buffers until they are recorded or cleared.
    //!
    //! @return The number of transfer buffers.
    std::size_t getTransferBufferCount() const noexcept { return transferBuffers_.size(); }

    //! Queues an upload of data to a buffer.
    bool queueBuffer(GPUBuffer const &destination, std::uint32_t destinationOffset, void const *data,
                     std::uint32_t size, bool cycle = false);

    //! Queues an upload of pixels to a region of a texture.
    bool queueTexture(GPUTexture const &destination, SDL_GPUTextureRegion const &region, void const *pixels,
                      std::uint32_t pitch = 0, bool cycle = false);

    //! Records the queued uploads in a command buffer.
    bool record(GPUCommandBuffer &commandBuffer);

    //! Records the queued uploads in a new command buffer and submits it.
    bool submit();

    //! Records the queued uploads in a new command buffer, submits it and returns its fence.
    [[nodiscard]] GPUFence submitAndAcquireFence();

    //! Records the queued uploads in a new command buffer, submits it and waits for the GPU to finish it.
    bool submitAndWait();

    //! Discards the queued uploads.
    void clear() noexcept;

  private:
    // A queued upload
    struct Upload {
        bool isTexture;              // true for a texture upload
        std::size_t transferBuffer;  // The index of the transfer buffer
        std::uint32_t offset;        // The offset of the data in it
        SDL_GPUBuffer *buffer;       // The destination buffer (buffer uploads)
        std::uint32_t bufferOffset;  // The offset in the destination buffer
        std::uint32_t size;          // The size in bytes
        SDL_GPUTexture *texture;     // The destination texture (texture uploads)
        SDL_GPUTextureRegion region; // The destination region (texture uploads)
        bool cycle;                  // Whether to cycle the destination
    };

    // Finds room for an upload, creating a transfer buffer if needed. The uploads are packed one after another into
    // transfer buffers of the chunk size (or a buffer of their own size, if one is larger), each placed at an offset
    // aligned to 16 bytes for a buffer upload, or to the least common multiple of the texel block size and 512 for a
    // texture upload.
    bool reserve(std::uint64_t size, std::uint32_t alignment, std::size_t &index, std::uint32_t &offset, bool &created);

    // Copies bytes into a transfer buffer at an offset. On failure undoes the reserve.
    bool write(std::size_t index, std::uint32_t offset, bool created, std::uint32_t previousUsed, void const *source,
               std::uint32_t size, std::uint32_t srcPitch, std::uint32_t rowBytes, std::uint32_t rows);

    GPUDevice device_;                               // The device
    std::uint32_t chunkSize_ = DEFAULT_CHUNK_SIZE;   // The size of each transfer buffer
    std::vector<GPUTransferBuffer> transferBuffers_; // The transfer buffers, the last one being filled
    std::uint32_t used_ = 0;                         // Bytes used in transferBuffers_.back()
    std::vector<Upload> uploads_;                    // The queued uploads
};

} // namespace Sdlx
