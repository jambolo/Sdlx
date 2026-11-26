#pragma once

#include "GPUBuffer.h"
#include "GPUComputePipeline.h"
#include "GPUSampler.h"
#include "GPUTexture.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>

namespace Sdlx
{

class GPUCommandBuffer;
namespace detail
{
struct GPUCommandBufferState;
} // namespace detail

//! A compute pass on a GPU command buffer, held for the lifetime of the GPUComputePass.
//
//! A compute pass is the part of a command buffer in which compute pipelines run. The constructor begins the pass with
//! SDL_BeginGPUComputePass, binding the storage textures and buffers the pipelines write, and the destructor ends it
//! with SDL_EndGPUComputePass. The pass belongs to the command buffer, so ending it is all that is needed. A
//! default-constructed or moved-from GPUComputePass holds no pass.
//!
//! A GPUComputePass can be moved but not copied; moving it transfers the duty to end the pass.
//!
//! A pass is begun from a GPUCommandBuffer, which tracks it while it is open and ends it before another pass begins
//! or the buffer is finished (submitted, cancelled, released or destroyed). After that the pass object reads as
//! empty, and its destructor does nothing.
//!
//! The wrapper never converts implicitly to SDL_GPUComputePass *. Call get to pass the compute pass to an SDL
//! function, or release to end it yourself.
//!
//! @warning    Reads and writes within a compute pass are not synchronized. If a dispatch reads what an earlier
//!             dispatch wrote, end the pass and begin another between them. Writing a region twice, or reading and
//!             writing it, in one pass gives unexpected results.
//! @warning    Use a GPUComputePass only on the thread that acquired the command buffer.

class GPUComputePass
{
  public:
    //! Begins a compute pass on the buffer, ending the buffer's open pass first. On failure, the GPUComputePass holds
    //! no pass; call SDL_GetError for the reason.
    //!
    //! @param	commandBuffer			The command buffer
    //! @param	storageTextures			The textures the pipelines write (created with
    //!									SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE), or nullptr if there are none
    //! @param	storageTextureCount		The number of storage textures
    //! @param	storageBuffers			The buffers the pipelines write (created with
    //!									SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE), or nullptr if there are none
    //! @param	storageBufferCount		The number of storage buffers
    GPUComputePass(GPUCommandBuffer &commandBuffer, SDL_GPUStorageTextureReadWriteBinding const *storageTextures,
                   Uint32 storageTextureCount, SDL_GPUStorageBufferReadWriteBinding const *storageBuffers,
                   Uint32 storageBufferCount);

    //! Takes over a compute pass, to end it.
    //!
    //! @param	computePass		The compute pass to end. It may be nullptr.
    //! @warning   The duty to end the pass is transferred. Do not call SDL_EndGPUComputePass. The pass isn't tracked by
    //!            its command buffer: end it before another pass begins or the buffer is finished.
    explicit GPUComputePass(SDL_GPUComputePass *computePass = nullptr) noexcept : computePass_(computePass) {}

    //! Destructor. Ends the pass, if it is held and still open.
    ~GPUComputePass();

    GPUComputePass(GPUComputePass const &) = delete;
    GPUComputePass &operator=(GPUComputePass const &) = delete;

    //! Move constructor.
    GPUComputePass(GPUComputePass &&other) noexcept;

    //! Move-assignment operator. The pass held before, if any, is ended.
    GPUComputePass &operator=(GPUComputePass &&other) noexcept;

    //! Returns the compute pass, or nullptr if there is none, or if its command buffer already ended it.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_EndGPUComputePass on it.
    SDL_GPUComputePass *get() const noexcept;

    //! Gives up the compute pass without ending it, and returns it, or nullptr if there is none.
    //!
    //! @warning   The duty to end the pass passes to the caller and the command buffer no longer tracks it: end it
    //!            (SDL_EndGPUComputePass) before another pass begins on the buffer or the buffer is finished.
    SDL_GPUComputePass *release() noexcept;

    //! Takes over a different compute pass, ending the one held before, if any.
    //!
    //! @param	computePass		The compute pass to end later. It may be nullptr.
    //! @warning   The duty to end the pass is transferred. Do not call SDL_EndGPUComputePass.
    void reset(SDL_GPUComputePass *computePass = nullptr) noexcept;

    //! Ends the compute pass now, if there is one. The same as reset().
    void end() noexcept { reset(); }

    //! Exchanges the compute passes of two GPUComputePasses.
    //!
    //! @param	other	The GPUComputePass to exchange with
    void swap(GPUComputePass &other) noexcept;

    //! Exchanges the compute passes of two GPUComputePasses. Found by argument-dependent lookup, so call it
    //! unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPUComputePasses to exchange
    friend void swap(GPUComputePass &a, GPUComputePass &b) noexcept { a.swap(b); }

    //! Returns true if a compute pass is held (it began and hasn't ended).
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! @name Bindings
    //! These wrap the SDL functions that bind a pipeline and the resources its shader reads, starting at a slot.
    //! @{

    //! Binds a compute pipeline.
    //!
    //! @param	pipeline	The pipeline
    void bindComputePipeline(GPUComputePipeline const &pipeline)
    {
        SDL_BindGPUComputePipeline(get(), pipeline.get());
    }

    //! Binds textures and samplers.
    //!
    //! @param	firstSlot	The first slot to bind
    //! @param	bindings	The textures, created with SDL_GPU_TEXTUREUSAGE_SAMPLER, and their samplers
    //! @param	count		The number of bindings
    void bindSamplers(Uint32 firstSlot, SDL_GPUTextureSamplerBinding const *bindings, Uint32 count)
    {
        SDL_BindGPUComputeSamplers(get(), firstSlot, bindings, count);
    }

    //! Binds read-only storage textures.
    //!
    //! @param	firstSlot	The first slot to bind
    //! @param	textures	The textures, created with SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_READ
    //! @param	count		The number of textures
    void bindStorageTextures(Uint32 firstSlot, SDL_GPUTexture *const *textures, Uint32 count)
    {
        SDL_BindGPUComputeStorageTextures(get(), firstSlot, textures, count);
    }

    //! Binds read-only storage buffers.
    //!
    //! @param	firstSlot	The first slot to bind
    //! @param	buffers		The buffers, created with SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ
    //! @param	count		The number of buffers
    void bindStorageBuffers(Uint32 firstSlot, SDL_GPUBuffer *const *buffers, Uint32 count)
    {
        SDL_BindGPUComputeStorageBuffers(get(), firstSlot, buffers, count);
    }

    //! Binds a texture and sampler. One resource at the slot.
    //! Returns false, and sets the error (call SDL_GetError), if the pass or a wrapper is empty; otherwise
    //! returns true once the call has been passed to SDL.
    //!
    //! SDL does not check the resources inside a binding on a normal device, and the backend would dereference NULL,
    //! so this takes wrappers and refuses an empty one before any SDL call.
    //!
    //! @param	slot	The slot to bind
    //! @param	texture	The texture, created with SDL_GPU_TEXTUREUSAGE_SAMPLER
    //! @param	sampler	The sampler
    bool bindSampler(Uint32 slot, GPUTexture const &texture, GPUSampler const &sampler);

    //! Binds a read-only storage texture. One resource at the slot.
    //! Returns false, and sets the error (call SDL_GetError), if the pass or a wrapper is empty; otherwise
    //! returns true once the call has been passed to SDL.
    //!
    //! SDL does not check the resources inside a binding on a normal device, and the backend would dereference NULL,
    //! so this takes wrappers and refuses an empty one before any SDL call.
    //!
    //! @param	slot	The slot to bind
    //! @param	texture	The texture, created with SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_READ
    bool bindStorageTexture(Uint32 slot, GPUTexture const &texture);

    //! Binds a read-only storage buffer. One resource at the slot.
    //! Returns false, and sets the error (call SDL_GetError), if the pass or a wrapper is empty; otherwise
    //! returns true once the call has been passed to SDL.
    //!
    //! SDL does not check the resources inside a binding on a normal device, and the backend would dereference NULL,
    //! so this takes wrappers and refuses an empty one before any SDL call.
    //!
    //! @param	slot	The slot to bind
    //! @param	buffer	The buffer, created with SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ
    bool bindStorageBuffer(Uint32 slot, GPUBuffer const &buffer);

    //! @}

    //! @name Dispatching
    //! These wrap the SDL functions that run the bound pipeline.
    //! @{

    //! Runs the bound pipeline on a grid of thread groups. Each group has the pipeline's thread counts.
    //!
    //! @param	groupCountX,groupCountY,groupCountZ		The number of groups in each dimension
    void dispatch(Uint32 groupCountX, Uint32 groupCountY = 1, Uint32 groupCountZ = 1)
    {
        SDL_DispatchGPUCompute(get(), groupCountX, groupCountY, groupCountZ);
    }

    //! Runs the bound pipeline with group counts read from a buffer (an SDL_GPUIndirectDispatchCommand).
    //!
    //! @param	buffer	The buffer, created with SDL_GPU_BUFFERUSAGE_INDIRECT
    //! @param	offset	The offset of the command in the buffer, in bytes
    void dispatchIndirect(GPUBuffer const &buffer, Uint32 offset)
    {
        SDL_DispatchGPUComputeIndirect(get(), buffer.get(), offset);
    }

    //! @}

  private:
    // Stops the command buffer tracking this pass, if it still does.
    void untrack() noexcept;

    std::shared_ptr<detail::GPUCommandBufferState> state_; //!< Shared with the command buffer while tracked; empty otherwise
    std::uint64_t token_ = 0;                              //!< The token the command buffer gave this pass
    SDL_GPUComputePass *computePass_ = nullptr;            //!< The pass to end
};

} // namespace Sdlx
