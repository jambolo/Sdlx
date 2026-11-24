#pragma once

#include <SDL3/SDL.h>

namespace Sdlx
{

//! A copy pass on a GPU command buffer, held for the lifetime of the GPUCopyPass.
//
//! A copy pass is the part of a command buffer in which data moves between transfer buffers, buffers and textures:
//! uploads from a transfer buffer, copies between GPU resources, and downloads to a transfer buffer. The constructor
//! begins the pass with SDL_BeginGPUCopyPass, and the destructor ends it with SDL_EndGPUCopyPass. The pass belongs to
//! the command buffer, so ending it is all that is needed. A default-constructed or moved-from GPUCopyPass holds no
//! pass.
//!
//! A GPUCopyPass can be moved but not copied; moving it transfers the duty to end the pass.
//!
//! The wrapper never converts implicitly to SDL_GPUCopyPass *. Call get to pass the copy pass to an SDL function, or
//! release to end it yourself.
//!
//! The copies run when the command buffer runs, not when they are recorded. A download's data is in the transfer
//! buffer only once the command buffer has finished (see GPUDevice::waitForFences).
//!
//! @warning    End the pass (by destroying the GPUCopyPass, or calling end) before beginning another pass on the
//!             same command buffer, and before submitting or cancelling the command buffer. Use a GPUCopyPass only on
//!             the thread that acquired the command buffer.
//! @warning    Unmap a transfer buffer (destroy its GPUTransferBuffer::Map) before recording a copy that uses it.

class GPUCopyPass
{
  public:
    //! Begins a copy pass. On failure, the GPUCopyPass holds no pass; call SDL_GetError for the reason.
    //!
    //! @param	commandBuffer	The command buffer, with no pass in progress
    explicit GPUCopyPass(SDL_GPUCommandBuffer *commandBuffer) : copyPass_(SDL_BeginGPUCopyPass(commandBuffer)) {}

    //! Takes over a copy pass, to end it.
    //!
    //! @param	copyPass	The copy pass to end. It may be nullptr.
    //! @warning   The duty to end the pass is transferred. Do not call SDL_EndGPUCopyPass.
    explicit GPUCopyPass(SDL_GPUCopyPass *copyPass = nullptr) noexcept : copyPass_(copyPass) {}

    // Destructor.
    ~GPUCopyPass() { finish(copyPass_); }

    GPUCopyPass(GPUCopyPass const &) = delete;
    GPUCopyPass &operator=(GPUCopyPass const &) = delete;

    //! Move constructor.
    GPUCopyPass(GPUCopyPass &&other) noexcept : copyPass_(other.release()) {}

    //! Move-assignment operator. The pass held before, if any, is ended.
    GPUCopyPass &operator=(GPUCopyPass &&other) noexcept;

    //! Returns the copy pass, or nullptr if there is none.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_EndGPUCopyPass on it.
    SDL_GPUCopyPass *get() const noexcept { return copyPass_; }

    //! Gives up the copy pass without ending it, and returns it, or nullptr if there is none.
    //!
    //! @note   The duty to end the pass is transferred. The caller must call SDL_EndGPUCopyPass.
    SDL_GPUCopyPass *release() noexcept;

    //! Takes over a different copy pass, ending the one held before, if any.
    //!
    //! @param	copyPass	The copy pass to end later. It may be nullptr.
    //! @warning   The duty to end the pass is transferred. Do not call SDL_EndGPUCopyPass.
    void reset(SDL_GPUCopyPass *copyPass = nullptr) noexcept;

    //! Ends the copy pass now, if there is one. The same as reset().
    void end() noexcept { reset(); }

    //! Exchanges the copy passes of two GPUCopyPasses.
    //!
    //! @param	other	The GPUCopyPass to exchange with
    void swap(GPUCopyPass &other) noexcept;

    //! Exchanges the copy passes of two GPUCopyPasses. Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPUCopyPasses to exchange
    friend void swap(GPUCopyPass &a, GPUCopyPass &b) noexcept { a.swap(b); }

    //! Returns true if a copy pass is held (it began and hasn't ended).
    explicit operator bool() const noexcept { return copyPass_ != nullptr; }

    //! @name Copies
    //! These wrap the SDL functions that record copies in the pass. A copy into a resource that earlier commands use
    //! (that is bound) can cycle it: with cycle true, the resource gets other memory, so those commands keep the old
    //! contents, but the rest of the resource is undefined afterward (for a texture, all of it) until it is written
    //! again. With cycle false, the copy overwrites the data, which gives unexpected results if earlier commands
    //! still use the part it overwrites. See the discussion of cycling in SDL_gpu.h.
    //! @{

    //! Uploads data from a transfer buffer to a texture.
    //!
    //! @param	source		The transfer buffer (with SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD), and the layout of the data
    //!						in it
    //! @param	destination	The region of the texture to fill
    //! @param	cycle		true to cycle the texture if it is in use
    void uploadToTexture(SDL_GPUTextureTransferInfo const &source, SDL_GPUTextureRegion const &destination, bool cycle)
    {
        SDL_UploadToGPUTexture(copyPass_, &source, &destination, cycle);
    }

    //! Uploads data from a transfer buffer to a buffer.
    //!
    //! @param	source		The transfer buffer (with SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD), and the offset of the data
    //!						in it
    //! @param	destination	The region of the buffer to fill
    //! @param	cycle		true to cycle the buffer if it is in use
    void uploadToBuffer(SDL_GPUTransferBufferLocation const &source, SDL_GPUBufferRegion const &destination,
                        bool cycle)
    {
        SDL_UploadToGPUBuffer(copyPass_, &source, &destination, cycle);
    }

    //! Copies a region of one texture to another, or within one texture. The textures must have compatible formats.
    //!
    //! @param	source			The texture, level, layer and corner of the region to copy
    //! @param	destination		The texture, level, layer and corner to copy it to
    //! @param	width,height	The size of the region, in texels
    //! @param	depth			The depth of the region, or 1 for a 2D texture
    //! @param	cycle			true to cycle the destination texture if it is in use
    void copyTextureToTexture(SDL_GPUTextureLocation const &source, SDL_GPUTextureLocation const &destination,
                              Uint32 width, Uint32 height, Uint32 depth, bool cycle)
    {
        SDL_CopyGPUTextureToTexture(copyPass_, &source, &destination, width, height, depth, cycle);
    }

    //! Copies data from one buffer to another, or within one buffer.
    //!
    //! @param	source		The buffer and offset to copy from
    //! @param	destination	The buffer and offset to copy to
    //! @param	size		The number of bytes to copy
    //! @param	cycle		true to cycle the destination buffer if it is in use
    void copyBufferToBuffer(SDL_GPUBufferLocation const &source, SDL_GPUBufferLocation const &destination, Uint32 size,
                            bool cycle)
    {
        SDL_CopyGPUBufferToBuffer(copyPass_, &source, &destination, size, cycle);
    }

    //! Downloads a region of a texture to a transfer buffer.
    //!
    //! @param	source		The region of the texture to download
    //! @param	destination	The transfer buffer (with SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD), and the layout to write
    //!						the data in
    void downloadFromTexture(SDL_GPUTextureRegion const &source, SDL_GPUTextureTransferInfo const &destination)
    {
        SDL_DownloadFromGPUTexture(copyPass_, &source, &destination);
    }

    //! Downloads a region of a buffer to a transfer buffer.
    //!
    //! @param	source		The region of the buffer to download
    //! @param	destination	The transfer buffer (with SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD), and the offset to write
    //!						the data at
    void downloadFromBuffer(SDL_GPUBufferRegion const &source, SDL_GPUTransferBufferLocation const &destination)
    {
        SDL_DownloadFromGPUBuffer(copyPass_, &source, &destination);
    }

    //! @}

  private:
    // Ends a copy pass, if there is one. SDL_EndGPUCopyPass(nullptr) would set SDL's error message.
    static void finish(SDL_GPUCopyPass *copyPass) noexcept;

    SDL_GPUCopyPass *copyPass_ = nullptr; // The copy pass to end
};

} // namespace Sdlx
