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
//!
//! A compute pass is the part of a command buffer in which compute pipelines run. The constructor begins the pass,
//! binding the storage textures and buffers the pipelines write, and the destructor ends it. The pass belongs to the
//! command buffer, so ending it is all that is needed. A default-constructed or moved-from GPUComputePass holds no
//! pass.
//!
//! A GPUComputePass can be moved but not copied; moving it transfers the duty to end the pass.
//!
//! A pass is begun from a GPUCommandBuffer, which tracks it while it is open and ends it before another pass begins
//! or the buffer is finished (submitted, cancelled, released or destroyed). After that the pass object reads as
//! empty, and its destructor does nothing.
//!
//! A GPUComputePass never converts implicitly to SDL_GPUComputePass *. Call get for the pointer, or release to end it
//! yourself.
//!
//! @warning    Reads and writes within a compute pass are not synchronized. If a dispatch reads what an earlier
//!             dispatch wrote, end the pass and begin another between them. Writing a region twice, or reading and
//!             writing it, in one pass gives unexpected results.
//! @warning    Use a GPUComputePass only on the thread that acquired the command buffer.
//! @see SDL_BeginGPUComputePass, SDL_EndGPUComputePass

class GPUComputePass
{
  public:
    //! Begins a compute pass on the buffer.
    //!
    //! @see SDL_BeginGPUComputePass
    GPUComputePass(GPUCommandBuffer &commandBuffer, SDL_GPUStorageTextureReadWriteBinding const *storageTextures,
                   Uint32 storageTextureCount, SDL_GPUStorageBufferReadWriteBinding const *storageBuffers,
                   Uint32 storageBufferCount);

    //! Takes over a compute pass, to end it.
    //!
    //! @param	computePass		The compute pass to end. It may be nullptr.
    //! @warning   The duty to end the pass is transferred. Do not call SDL_EndGPUComputePass. The pass isn't tracked by
    //!            its command buffer: end it before another pass begins or the buffer is finished.
    explicit GPUComputePass(SDL_GPUComputePass *computePass = nullptr) noexcept : computePass_(computePass) {}

    //! Ends the pass, if it is held and still open.
    //!
    //! @see SDL_EndGPUComputePass
    ~GPUComputePass();

    //! Not allowed: only one GPUComputePass ends a pass.
    GPUComputePass(GPUComputePass const &) = delete;

    //! Not allowed: only one GPUComputePass ends a pass.
    GPUComputePass &operator=(GPUComputePass const &) = delete;

    //! Move constructor.
    GPUComputePass(GPUComputePass &&other) noexcept;

    //! Move-assignment operator.
    GPUComputePass &operator=(GPUComputePass &&other) noexcept;

    //! Returns the compute pass, or nullptr if there is none, or if its command buffer already ended it.
    SDL_GPUComputePass *get() const noexcept;

    //! Gives up the compute pass without ending it, and returns it, or nullptr if there is none.
    SDL_GPUComputePass *release() noexcept;

    //! Takes over a different compute pass, ending the one held before, if any.
    void reset(SDL_GPUComputePass *computePass = nullptr) noexcept;

    //! Ends the compute pass now, if there is one.
    //!
    //! The same as reset().
    //!
    //! @see SDL_EndGPUComputePass
    void end() noexcept { reset(); }

    //! Exchanges the compute passes of two GPUComputePasses.
    void swap(GPUComputePass &other) noexcept;

    //! Exchanges the compute passes of two GPUComputePasses.
    //!
    //! Found by argument-dependent lookup, so call it unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPUComputePasses to exchange
    friend void swap(GPUComputePass &a, GPUComputePass &b) noexcept { a.swap(b); }

    //! Returns true if a compute pass is held (it began and hasn't ended).
    //!
    //! @return	true if a compute pass is held
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! @name Bindings
    //! These bind a pipeline and the resources its shader reads, starting at a slot.
    //! @{

    //! Binds a compute pipeline.
    //!
    //! @param	pipeline	The pipeline
    //! @see SDL_BindGPUComputePipeline
    void bindComputePipeline(GPUComputePipeline const &pipeline)
    {
        SDL_BindGPUComputePipeline(get(), pipeline.get());
    }

    //! Binds textures and samplers.
    //!
    //! @param	firstSlot	The first slot to bind
    //! @param	bindings	The textures, created with SDL_GPU_TEXTUREUSAGE_SAMPLER, and their samplers
    //! @param	count		The number of bindings
    //! @see SDL_BindGPUComputeSamplers
    void bindSamplers(Uint32 firstSlot, SDL_GPUTextureSamplerBinding const *bindings, Uint32 count)
    {
        SDL_BindGPUComputeSamplers(get(), firstSlot, bindings, count);
    }

    //! Binds read-only storage textures.
    //!
    //! @param	firstSlot	The first slot to bind
    //! @param	textures	The textures, created with SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_READ
    //! @param	count		The number of textures
    //! @see SDL_BindGPUComputeStorageTextures
    void bindStorageTextures(Uint32 firstSlot, SDL_GPUTexture *const *textures, Uint32 count)
    {
        SDL_BindGPUComputeStorageTextures(get(), firstSlot, textures, count);
    }

    //! Binds read-only storage buffers.
    //!
    //! @param	firstSlot	The first slot to bind
    //! @param	buffers		The buffers, created with SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ
    //! @param	count		The number of buffers
    //! @see SDL_BindGPUComputeStorageBuffers
    void bindStorageBuffers(Uint32 firstSlot, SDL_GPUBuffer *const *buffers, Uint32 count)
    {
        SDL_BindGPUComputeStorageBuffers(get(), firstSlot, buffers, count);
    }

    //! Binds a texture and sampler.
    //!
    //! @see SDL_BindGPUComputeSamplers
    bool bindSampler(Uint32 slot, GPUTexture const &texture, GPUSampler const &sampler);

    //! Binds a read-only storage texture.
    //!
    //! @see SDL_BindGPUComputeStorageTextures
    bool bindStorageTexture(Uint32 slot, GPUTexture const &texture);

    //! Binds a read-only storage buffer.
    //!
    //! @see SDL_BindGPUComputeStorageBuffers
    bool bindStorageBuffer(Uint32 slot, GPUBuffer const &buffer);

    //! @}

    //! @name Dispatching
    //! These run the bound pipeline.
    //! @{

    //! Runs the bound pipeline on a grid of thread groups.
    //!
    //! Each group has the pipeline's thread counts.
    //!
    //! @param	groupCountX,groupCountY,groupCountZ		The number of groups in each dimension
    //! @see SDL_DispatchGPUCompute
    void dispatch(Uint32 groupCountX, Uint32 groupCountY = 1, Uint32 groupCountZ = 1)
    {
        SDL_DispatchGPUCompute(get(), groupCountX, groupCountY, groupCountZ);
    }

    //! Runs the bound pipeline with group counts read from a buffer, an SDL_GPUIndirectDispatchCommand.
    //!
    //! @param	buffer	The buffer, created with SDL_GPU_BUFFERUSAGE_INDIRECT
    //! @param	offset	The offset of the command in the buffer, in bytes
    //! @see SDL_DispatchGPUComputeIndirect
    void dispatchIndirect(GPUBuffer const &buffer, Uint32 offset)
    {
        SDL_DispatchGPUComputeIndirect(get(), buffer.get(), offset);
    }

    //! @}

  private:
    // Stops the command buffer tracking this pass, if it still does.
    void untrack() noexcept;

    std::shared_ptr<detail::GPUCommandBufferState> state_; // Shared with the command buffer while tracked
    std::uint64_t token_ = 0;                              // The token the command buffer gave this pass
    SDL_GPUComputePass *computePass_ = nullptr;            // The pass to end
};

} // namespace Sdlx
