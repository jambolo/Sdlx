#pragma once

#include <SDL3/SDL.h>

#include "GPUBuffer.h"
#include "GPUTexture.h"
#include "GPUTransferBuffer.h"

#include <cstdint>
#include <memory>

namespace Sdlx {

class GPUCommandBuffer;
namespace detail {
struct GPUCommandBufferState;
} // namespace detail

//! A part of a GPU command buffer in which data is copied between transfer buffers, buffers and textures.
//!
//! A copy pass uploads data from a transfer buffer (GPUTransferBuffer) to buffers and textures, copies data between
//! buffers or between textures, and downloads data from buffers and textures to a transfer buffer. Begin one from a
//! GPUCommandBuffer (GPUCommandBuffer::beginCopyPass, or the constructor) and record copies in it. The pass ends when
//! the GPUCopyPass is destroyed or end is called.
//!
//! The copies run when the command buffer runs, not when they are recorded. Commands recorded after a copy see its
//! result. A download's data is in the transfer buffer only once the command buffer has finished: submit it with
//! GPUCommandBuffer::submitAndAcquireFence and wait for the fence (GPUFence::wait) before reading the data.
//!
//! One pass at a time can be open in a command buffer. The command buffer ends its open pass before another pass
//! begins and before the buffer is finished, and the GPUCopyPass of that pass then becomes empty (see
//! GPUCommandBuffer::beginRenderPass for an example).
//!
//! A GPUCopyPass is move-only; moving it moves the duty to end the pass. A default-constructed or moved-from
//! GPUCopyPass is empty: get returns nullptr and its functions fail. It also becomes empty after SDL_Quit.
//!
//! Functions that return bool report failure with false; call SDL_GetError for the reason.
//!
//! get returns the SDL_GPUCopyPass, for SDL functions that GPUCopyPass doesn't provide.
//!
//! @warning    Use a GPUCopyPass only on the thread that acquired the command buffer.
//! @warning    A transfer buffer must not be mapped when a copy that uses it is recorded. The overloads that take a
//!             GPUTransferBuffer fail if it is mapped; with the overloads that take SDL structs, destroy the
//!             GPUTransferBuffer::Map first.
//! @warning    Do not call SDL_EndGPUCopyPass on the pointer that get returns; use end or release.
//! @see SDL_BeginGPUCopyPass, SDL_EndGPUCopyPass

class GPUCopyPass {
  public:
    //! Begins a copy pass on a command buffer.
    //!
    //! @see SDL_BeginGPUCopyPass
    explicit GPUCopyPass(GPUCommandBuffer &commandBuffer);

    //! Takes over a copy pass that was begun elsewhere.
    //!
    //! Use it for a pass begun with SDL_BeginGPUCopyPass. The GPUCopyPass ends the pass when it is destroyed, but the
    //! command buffer does not end this pass for it: end it before another pass begins on the buffer or the buffer is
    //! finished. With nullptr, which is the default, the GPUCopyPass is empty.
    //!
    //! @param copyPass The copy pass to end. It may be nullptr.
    //! @warning   The duty to end the pass is transferred. Do not call SDL_EndGPUCopyPass on it afterward.
    explicit GPUCopyPass(SDL_GPUCopyPass *copyPass = nullptr) noexcept : copyPass_(copyPass) {}

    //! Destroys the GPUCopyPass.
    //!
    //! @see SDL_EndGPUCopyPass
    ~GPUCopyPass();

    GPUCopyPass(GPUCopyPass const &) = delete;
    //! Not allowed: a GPUCopyPass is move-only, because a pass is ended exactly once.
    GPUCopyPass &operator=(GPUCopyPass const &) = delete;

    //! Moves a GPUCopyPass.
    GPUCopyPass(GPUCopyPass &&other) noexcept;

    //! Move-assigns a GPUCopyPass.
    GPUCopyPass &operator=(GPUCopyPass &&other) noexcept;

    //! Returns the copy pass.
    SDL_GPUCopyPass *get() const noexcept;

    //! Gives up the copy pass without ending it, and returns it.
    SDL_GPUCopyPass *release() noexcept;

    //! Replaces the copy pass with another, or with none.
    void reset(SDL_GPUCopyPass *copyPass = nullptr) noexcept;

    //! Ends the copy pass.
    //!
    //! The same as reset(): the pass ends now, if it is still open, and the GPUCopyPass is empty afterward. It does
    //! nothing if the GPUCopyPass is empty.
    void end() noexcept { reset(); }

    //! Exchanges the contents of two GPUCopyPasses.
    void swap(GPUCopyPass &other) noexcept;

    //! Exchanges the contents of two GPUCopyPasses.
    //!
    //! The same as a.swap(b). It is found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param a,b The GPUCopyPasses to exchange
    friend void swap(GPUCopyPass &a, GPUCopyPass &b) noexcept { a.swap(b); }

    //! Tests whether the GPUCopyPass holds an open copy pass.
    //!
    //! A GPUCopyPass is empty if it was default-constructed, moved from or reset, if beginning the pass failed, once
    //! the pass has ended (including when its command buffer ended it), and after SDL_Quit.
    //!
    //! @return true if the GPUCopyPass holds an open copy pass.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! @name Copies
    //! These record copies in the pass. A copy into a resource that earlier commands use (that is bound) can cycle it:
    //! with cycle true, the resource gets other memory, so those commands keep the old contents, but the rest of the
    //! resource is undefined afterward (for a texture, all of it) until it is written again. With cycle false, the copy
    //! overwrites the data, which gives unexpected results if earlier commands still use the part it overwrites. See
    //! the discussion of cycling in SDL_gpu.h.
    //!
    //! The overloads that take SDL structs record the copy as given. The overloads that take a GPUTransferBuffer,
    //! GPUBuffer or GPUTexture check their arguments first, and return false if the pass or an argument is empty or the
    //! transfer buffer is mapped.
    //! @{

    //! Uploads data from a transfer buffer to a texture.
    //!
    //! The data must be aligned to a multiple of the size of a texel of the texture's format.
    //!
    //! @param source The transfer buffer (with SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD), and the layout of the data in it
    //! @param destination The region of the texture to fill
    //! @param cycle true to cycle the texture if it is in use
    //! @see SDL_UploadToGPUTexture
    void uploadToTexture(SDL_GPUTextureTransferInfo const &source, SDL_GPUTextureRegion const &destination,
                         bool cycle) {
        SDL_UploadToGPUTexture(get(), &source, &destination, cycle);
    }

    //! Uploads data from a transfer buffer to a buffer.
    //!
    //! The size of the destination region is the number of bytes copied.
    //!
    //! @param source The transfer buffer (with SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD), and the offset of the data in it
    //! @param destination The region of the buffer to fill
    //! @param cycle true to cycle the buffer if it is in use
    //! @see SDL_UploadToGPUBuffer
    void uploadToBuffer(SDL_GPUTransferBufferLocation const &source, SDL_GPUBufferRegion const &destination,
                        bool cycle) {
        SDL_UploadToGPUBuffer(get(), &source, &destination, cycle);
    }

    //! Copies a region of one texture to another, or within one texture.
    //!
    //! The textures must have compatible formats. A copy between a depth texture and a color texture is not
    //! supported.
    //!
    //! @param source The texture, level, layer and corner of the region to copy
    //! @param destination The texture, level, layer and corner to copy it to
    //! @param width,height The size of the region, in texels
    //! @param depth The depth of the region, or 1 for a 2D texture
    //! @param cycle true to cycle the destination texture if it is in use
    //! @see SDL_CopyGPUTextureToTexture
    void copyTextureToTexture(SDL_GPUTextureLocation const &source, SDL_GPUTextureLocation const &destination,
                              std::uint32_t width, std::uint32_t height, std::uint32_t depth, bool cycle) {
        SDL_CopyGPUTextureToTexture(get(), &source, &destination, width, height, depth, cycle);
    }

    //! Copies data from one buffer to another, or within one buffer.
    //!
    //! The copy runs on the GPU, so the data never passes through the application's memory.
    //!
    //! @param source The buffer and offset to copy from
    //! @param destination The buffer and offset to copy to
    //! @param size The number of bytes to copy
    //! @param cycle true to cycle the destination buffer if it is in use
    //! @see SDL_CopyGPUBufferToBuffer
    void copyBufferToBuffer(SDL_GPUBufferLocation const &source, SDL_GPUBufferLocation const &destination,
                            std::uint32_t size, bool cycle) {
        SDL_CopyGPUBufferToBuffer(get(), &source, &destination, size, cycle);
    }

    //! Downloads a region of a texture to a transfer buffer.
    //!
    //! The data is in the transfer buffer only once the command buffer has finished; wait for its fence before mapping
    //! the transfer buffer to read it.
    //!
    //! @param source The region of the texture to download
    //! @param destination The transfer buffer (with SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD), and the layout to write the
    //! data in
    //! @see SDL_DownloadFromGPUTexture
    void downloadFromTexture(SDL_GPUTextureRegion const &source, SDL_GPUTextureTransferInfo const &destination) {
        SDL_DownloadFromGPUTexture(get(), &source, &destination);
    }

    //! Downloads a region of a buffer to a transfer buffer.
    //!
    //! The data is in the transfer buffer only once the command buffer has finished; wait for its fence before mapping
    //! the transfer buffer to read it.
    //!
    //! @param source The region of the buffer to download
    //! @param destination The transfer buffer (with SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD), and the offset to write the
    //! data at
    //! @see SDL_DownloadFromGPUBuffer
    void downloadFromBuffer(SDL_GPUBufferRegion const &source, SDL_GPUTransferBufferLocation const &destination) {
        SDL_DownloadFromGPUBuffer(get(), &source, &destination);
    }

    //! Uploads data from a transfer buffer to a buffer.
    //!
    //! @see SDL_UploadToGPUBuffer
    bool uploadToBuffer(GPUTransferBuffer const &source, std::uint32_t sourceOffset, GPUBuffer const &destination,
                        std::uint32_t destinationOffset, std::uint32_t size, bool cycle);

    //! Uploads data from a transfer buffer to a texture.
    //!
    //! @see SDL_UploadToGPUTexture
    bool uploadToTexture(GPUTransferBuffer const &source, SDL_GPUTextureTransferInfo const &layout,
                         GPUTexture const &destination, SDL_GPUTextureRegion const &region, bool cycle);

    //! Downloads a region of a buffer to a transfer buffer.
    //!
    //! @see SDL_DownloadFromGPUBuffer
    bool downloadFromBuffer(GPUBuffer const &source, std::uint32_t sourceOffset, std::uint32_t size,
                            GPUTransferBuffer const &destination, std::uint32_t destinationOffset);

    //! Downloads a region of a texture to a transfer buffer.
    //!
    //! @see SDL_DownloadFromGPUTexture
    bool downloadFromTexture(GPUTexture const &source, SDL_GPUTextureRegion const &region,
                             GPUTransferBuffer const &destination, SDL_GPUTextureTransferInfo const &layout);

    //! @}

  private:
    // Stops the command buffer tracking this pass, if it still does.
    void untrack() noexcept;

    std::shared_ptr<detail::GPUCommandBufferState> state_; // Shared with the command buffer while tracked
    std::uint64_t token_ = 0;                              // The token the command buffer gave this pass
    SDL_GPUCopyPass *copyPass_ = nullptr;                  // The pass to end
};

} // namespace Sdlx
