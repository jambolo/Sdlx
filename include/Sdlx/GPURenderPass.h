#pragma once

#include "GPUBuffer.h"
#include "GPUGraphicsPipeline.h"
#include "GPUSampler.h"
#include "GPUTexture.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>
#include <type_traits>

namespace Sdlx {

class GPUCommandBuffer;
namespace detail {
struct GPUCommandBufferState;
} // namespace detail

//! A part of a GPU command buffer in which graphics pipelines draw to a set of targets.
//!
//! Begin a render pass from a GPUCommandBuffer (GPUCommandBuffer::beginRenderPass, or the constructor), naming the
//! color targets and an optional depth-stencil target, with how each is loaded at the start of the pass (cleared, kept
//! or undefined) and stored at its end. Then bind a graphics pipeline and the resources its shaders use, set the
//! viewport and other state, and draw. The pass ends when the GPURenderPass is destroyed or end is called.
//!
//! One pass at a time can be open in a command buffer. The command buffer ends its open pass before another pass
//! begins and before the buffer is finished, and the GPURenderPass of that pass then becomes empty (see
//! GPUCommandBuffer::beginRenderPass for an example).
//!
//! A GPURenderPass is move-only; moving it moves the duty to end the pass. A default-constructed or moved-from
//! GPURenderPass is empty: get returns nullptr and its functions fail. It also becomes empty after SDL_Quit.
//!
//! Functions that return bool report failure with false; call SDL_GetError for the reason.
//!
//! get returns the SDL_GPURenderPass, for SDL functions that GPURenderPass doesn't provide.
//!
//! @warning    Use a GPURenderPass only on the thread that acquired the command buffer.
//! @warning    Do not call SDL_EndGPURenderPass on the pointer that get returns; use end or release.
//! @see SDL_BeginGPURenderPass, SDL_EndGPURenderPass

class GPURenderPass {
  public:
    //! The size of an index in a GPU index buffer.
    //!
    //! @see SDL_GPUIndexElementSize
    enum class IndexElementSize : std::underlying_type_t<SDL_GPUIndexElementSize> {
        //! The index elements are 16-bit.
        BITS_16 = SDL_GPU_INDEXELEMENTSIZE_16BIT,
        //! The index elements are 32-bit.
        BITS_32 = SDL_GPU_INDEXELEMENTSIZE_32BIT,
    };

    //! Begins a render pass on a command buffer.
    //!
    //! @see SDL_BeginGPURenderPass
    GPURenderPass(GPUCommandBuffer &commandBuffer, SDL_GPUColorTargetInfo const *colorTargets, std::uint32_t count,
                  SDL_GPUDepthStencilTargetInfo const *depthStencilTarget = nullptr);

    //! Takes over a render pass that was begun elsewhere.
    //!
    //! @see SDL_EndGPURenderPass
    explicit GPURenderPass(SDL_GPURenderPass *renderPass = nullptr) noexcept;

    //! Destroys the GPURenderPass.
    //!
    //! @see SDL_EndGPURenderPass
    ~GPURenderPass();

    GPURenderPass(GPURenderPass const &) = delete;
    //! Not allowed: a GPURenderPass is move-only, because a pass is ended exactly once.
    GPURenderPass &operator=(GPURenderPass const &) = delete;

    //! Moves a GPURenderPass.
    GPURenderPass(GPURenderPass &&other) noexcept;

    //! Move-assigns a GPURenderPass.
    GPURenderPass &operator=(GPURenderPass &&other) noexcept;

    //! Returns the render pass.
    SDL_GPURenderPass *get() const noexcept;

    //! Gives up the render pass without ending it, and returns it.
    SDL_GPURenderPass *release() noexcept;

    //! Replaces the render pass with another, or with none.
    void reset(SDL_GPURenderPass *renderPass = nullptr) noexcept;

    //! Ends the render pass.
    //!
    //! The same as reset(): the pass ends now, if it is still open, and the GPURenderPass is empty afterward. It does
    //! nothing if the GPURenderPass is empty.
    //!
    //! @see SDL_EndGPURenderPass
    void end() noexcept { reset(); }

    //! Exchanges the contents of two GPURenderPasses.
    void swap(GPURenderPass &other) noexcept;

    //! Exchanges the contents of two GPURenderPasses.
    //!
    //! The same as a.swap(b). It is found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param a,b The GPURenderPasses to exchange
    friend void swap(GPURenderPass &a, GPURenderPass &b) noexcept { a.swap(b); }

    //! Tests whether the GPURenderPass holds an open render pass.
    //!
    //! A GPURenderPass is empty if it was default-constructed, moved from or reset, if beginning the pass failed, once
    //! the pass has ended (including when its command buffer ended it), and after SDL_Quit.
    //!
    //! @return true if the GPURenderPass holds an open render pass.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! @name State
    //! These set the state used by the draws that follow, until it is set again or the pass ends.
    //! @{

    //! Binds a graphics pipeline.
    //!
    //! The draws that follow use the pipeline, until another one is bound. Bind one before drawing.
    //!
    //! @param pipeline The pipeline. Its target formats must match the pass's targets.
    //! @see SDL_BindGPUGraphicsPipeline
    void bindGraphicsPipeline(GPUGraphicsPipeline const &pipeline) {
        SDL_BindGPUGraphicsPipeline(get(), pipeline.get());
    }

    //! Sets the viewport, the area of the targets that the drawing is mapped to.
    //!
    //! The pass begins with a viewport that covers the whole of its targets.
    //!
    //! @param viewport The viewport
    //! @see SDL_SetGPUViewport
    void setViewport(SDL_GPUViewport const &viewport) { SDL_SetGPUViewport(get(), &viewport); }

    //! Sets the scissor rectangle.
    //!
    //! Pixels outside it aren't drawn. The pass begins with a scissor rectangle that covers the whole of its targets.
    //!
    //! @param scissor The scissor rectangle, in pixels
    //! @see SDL_SetGPUScissor
    void setScissor(SDL_Rect const &scissor) { SDL_SetGPUScissor(get(), &scissor); }

    //! Sets the constant color used by the constant-color blend factors.
    //!
    //! The blend factors SDL_GPU_BLENDFACTOR_CONSTANT_COLOR and SDL_GPU_BLENDFACTOR_ONE_MINUS_CONSTANT_COLOR use it.
    //!
    //! @param color The color
    //! @see SDL_SetGPUBlendConstants
    void setBlendConstants(SDL_FColor color) { SDL_SetGPUBlendConstants(get(), color); }

    //! Sets the reference value used by the stencil test.
    //!
    //! The bound pipeline's stencil test compares the stencil buffer's values with it.
    //!
    //! @param reference The reference value
    //! @see SDL_SetGPUStencilReference
    void setStencilReference(std::uint8_t reference) { SDL_SetGPUStencilReference(get(), reference); }

    //! @}

    //! @name Bindings
    //! These bind resources for the shaders of the draws that follow in the pass. The overloads that take SDL structs
    //! or pointers bind several slots at once, starting at a slot; the overloads that take a GPUBuffer, GPUTexture or
    //! GPUSampler bind one slot and return false if the pass or an argument is empty.
    //! @{

    //! Binds vertex buffers.
    //!
    //! The draws that follow read their vertices from the buffers.
    //!
    //! @param firstSlot The first slot to bind
    //! @param bindings The buffers and offsets
    //! @param count The number of bindings
    //! @see SDL_BindGPUVertexBuffers
    void bindVertexBuffers(std::uint32_t firstSlot, SDL_GPUBufferBinding const *bindings, std::uint32_t count) {
        SDL_BindGPUVertexBuffers(get(), firstSlot, bindings, count);
    }

    //! Binds an index buffer.
    //!
    //! drawIndexedPrimitives and drawIndexedPrimitivesIndirect read their indices from the buffer.
    //!
    //! @param binding The buffer and offset
    //! @param elementSize The size of each index, 16 or 32 bits
    //! @see SDL_BindGPUIndexBuffer
    void bindIndexBuffer(SDL_GPUBufferBinding const &binding, IndexElementSize elementSize) {
        SDL_BindGPUIndexBuffer(get(), &binding, static_cast<SDL_GPUIndexElementSize>(elementSize));
    }

    //! Binds textures and samplers to the vertex shader.
    //!
    //! Each texture is bound with the sampler that the shader reads it through.
    //!
    //! @param firstSlot The first slot to bind
    //! @param bindings The textures, created with GPUTextureUsageFlags::SAMPLER, and their samplers
    //! @param count The number of bindings
    //! @see SDL_BindGPUVertexSamplers
    void bindVertexSamplers(std::uint32_t firstSlot, SDL_GPUTextureSamplerBinding const *bindings,
                            std::uint32_t count) {
        SDL_BindGPUVertexSamplers(get(), firstSlot, bindings, count);
    }

    //! Binds read-only storage textures to the vertex shader.
    //!
    //! The shader reads the textures directly, without a sampler.
    //!
    //! @param firstSlot The first slot to bind
    //! @param textures The textures, created with GPUTextureUsageFlags::GRAPHICS_STORAGE_READ
    //! @param count The number of textures
    //! @see SDL_BindGPUVertexStorageTextures
    void bindVertexStorageTextures(std::uint32_t firstSlot, SDL_GPUTexture *const *textures, std::uint32_t count) {
        SDL_BindGPUVertexStorageTextures(get(), firstSlot, textures, count);
    }

    //! Binds read-only storage buffers to the vertex shader.
    //!
    //! The shader reads the buffers as arrays of structured data.
    //!
    //! @param firstSlot The first slot to bind
    //! @param buffers The buffers, created with GPUBuffer::UsageFlags::GRAPHICS_STORAGE_READ
    //! @param count The number of buffers
    //! @see SDL_BindGPUVertexStorageBuffers
    void bindVertexStorageBuffers(std::uint32_t firstSlot, SDL_GPUBuffer *const *buffers, std::uint32_t count) {
        SDL_BindGPUVertexStorageBuffers(get(), firstSlot, buffers, count);
    }

    //! Binds textures and samplers to the fragment shader.
    //!
    //! Each texture is bound with the sampler that the shader reads it through.
    //!
    //! @param firstSlot The first slot to bind
    //! @param bindings The textures, created with GPUTextureUsageFlags::SAMPLER, and their samplers
    //! @param count The number of bindings
    //! @see SDL_BindGPUFragmentSamplers
    void bindFragmentSamplers(std::uint32_t firstSlot, SDL_GPUTextureSamplerBinding const *bindings,
                              std::uint32_t count) {
        SDL_BindGPUFragmentSamplers(get(), firstSlot, bindings, count);
    }

    //! Binds read-only storage textures to the fragment shader.
    //!
    //! The shader reads the textures directly, without a sampler.
    //!
    //! @param firstSlot The first slot to bind
    //! @param textures The textures, created with GPUTextureUsageFlags::GRAPHICS_STORAGE_READ
    //! @param count The number of textures
    //! @see SDL_BindGPUFragmentStorageTextures
    void bindFragmentStorageTextures(std::uint32_t firstSlot, SDL_GPUTexture *const *textures, std::uint32_t count) {
        SDL_BindGPUFragmentStorageTextures(get(), firstSlot, textures, count);
    }

    //! Binds read-only storage buffers to the fragment shader.
    //!
    //! The shader reads the buffers as arrays of structured data.
    //!
    //! @param firstSlot The first slot to bind
    //! @param buffers The buffers, created with GPUBuffer::UsageFlags::GRAPHICS_STORAGE_READ
    //! @param count The number of buffers
    //! @see SDL_BindGPUFragmentStorageBuffers
    void bindFragmentStorageBuffers(std::uint32_t firstSlot, SDL_GPUBuffer *const *buffers, std::uint32_t count) {
        SDL_BindGPUFragmentStorageBuffers(get(), firstSlot, buffers, count);
    }

    //! Binds a vertex buffer.
    //!
    //! @see SDL_BindGPUVertexBuffers
    bool bindVertexBuffer(std::uint32_t slot, GPUBuffer const &buffer, std::uint32_t offset = 0);

    //! Binds an index buffer.
    //!
    //! @see SDL_BindGPUIndexBuffer
    bool bindIndexBuffer(GPUBuffer const &buffer, IndexElementSize elementSize, std::uint32_t offset = 0);

    //! Binds a texture and sampler to the vertex shader.
    //!
    //! @see SDL_BindGPUVertexSamplers
    bool bindVertexSampler(std::uint32_t slot, GPUTexture const &texture, GPUSampler const &sampler);

    //! Binds a read-only storage texture to the vertex shader.
    //!
    //! @see SDL_BindGPUVertexStorageTextures
    bool bindVertexStorageTexture(std::uint32_t slot, GPUTexture const &texture);

    //! Binds a read-only storage buffer to the vertex shader.
    //!
    //! @see SDL_BindGPUVertexStorageBuffers
    bool bindVertexStorageBuffer(std::uint32_t slot, GPUBuffer const &buffer);

    //! Binds a texture and sampler to the fragment shader.
    //!
    //! @see SDL_BindGPUFragmentSamplers
    bool bindFragmentSampler(std::uint32_t slot, GPUTexture const &texture, GPUSampler const &sampler);

    //! Binds a read-only storage texture to the fragment shader.
    //!
    //! @see SDL_BindGPUFragmentStorageTextures
    bool bindFragmentStorageTexture(std::uint32_t slot, GPUTexture const &texture);

    //! Binds a read-only storage buffer to the fragment shader.
    //!
    //! @see SDL_BindGPUFragmentStorageBuffers
    bool bindFragmentStorageBuffer(std::uint32_t slot, GPUBuffer const &buffer);

    //! @}

    //! @name Drawing
    //! These draw with the bound pipeline, bindings and state. A graphics pipeline must be bound first (see
    //! bindGraphicsPipeline).
    //! @{

    //! Draws primitives from the bound vertex buffers.
    //!
    //! The vertices are read in order, starting at firstVertex, and the whole set is drawn instanceCount times.
    //! Shaders' built-in vertex and instance IDs don't take firstVertex and firstInstance into account the same way on
    //! every driver; pass 0 for them if a shader depends on those IDs.
    //!
    //! @param vertexCount The number of vertices
    //! @param instanceCount The number of instances
    //! @param firstVertex The index of the first vertex
    //! @param firstInstance The index of the first instance
    //! @see SDL_DrawGPUPrimitives
    void drawPrimitives(std::uint32_t vertexCount, std::uint32_t instanceCount = 1, std::uint32_t firstVertex = 0,
                        std::uint32_t firstInstance = 0) {
        SDL_DrawGPUPrimitives(get(), vertexCount, instanceCount, firstVertex, firstInstance);
    }

    //! Draws primitives with the bound index buffer.
    //!
    //! The vertices are chosen by the indices in the bound index buffer, and the whole set is drawn instanceCount
    //! times. Shaders' built-in vertex and instance IDs don't take vertexOffset and firstInstance into account the
    //! same way on every driver; pass 0 for them if a shader depends on those IDs.
    //!
    //! @param indexCount The number of indices
    //! @param instanceCount The number of instances
    //! @param firstIndex The position of the first index in the index buffer
    //! @param vertexOffset The value added to each index
    //! @param firstInstance The index of the first instance
    //! @see SDL_DrawGPUIndexedPrimitives
    void drawIndexedPrimitives(std::uint32_t indexCount, std::uint32_t instanceCount = 1, std::uint32_t firstIndex = 0,
                               std::int32_t vertexOffset = 0, std::uint32_t firstInstance = 0) {
        SDL_DrawGPUIndexedPrimitives(get(), indexCount, instanceCount, firstIndex, vertexOffset, firstInstance);
    }

    //! Draws primitives with parameters read from a buffer.
    //!
    //! The buffer holds tightly packed SDL_GPUIndirectDrawCommand structs, one for each draw. The GPU reads them when
    //! the command buffer runs, so they can be written by earlier GPU work.
    //!
    //! @param buffer The buffer, created with GPUBuffer::UsageFlags::INDIRECT
    //! @param offset The offset of the first command in the buffer, in bytes
    //! @param drawCount The number of commands
    //! @see SDL_DrawGPUPrimitivesIndirect
    void drawPrimitivesIndirect(GPUBuffer const &buffer, std::uint32_t offset, std::uint32_t drawCount) {
        SDL_DrawGPUPrimitivesIndirect(get(), buffer.get(), offset, drawCount);
    }

    //! Draws primitives with the bound index buffer and parameters read from a buffer.
    //!
    //! The buffer holds tightly packed SDL_GPUIndexedIndirectDrawCommand structs, one for each draw. The GPU reads
    //! them when the command buffer runs, so they can be written by earlier GPU work.
    //!
    //! @param buffer The buffer, created with GPUBuffer::UsageFlags::INDIRECT
    //! @param offset The offset of the first command in the buffer, in bytes
    //! @param drawCount The number of commands
    //! @see SDL_DrawGPUIndexedPrimitivesIndirect
    void drawIndexedPrimitivesIndirect(GPUBuffer const &buffer, std::uint32_t offset, std::uint32_t drawCount) {
        SDL_DrawGPUIndexedPrimitivesIndirect(get(), buffer.get(), offset, drawCount);
    }

    //! @}

  private:
    // Stops the command buffer tracking this pass, if it still does.
    void untrack() noexcept;

    std::shared_ptr<detail::GPUCommandBufferState> state_; // Shared with the command buffer while tracked
    std::uint64_t token_ = 0;                              // The token the command buffer gave this pass
    SDL_GPURenderPass *renderPass_ = nullptr;              // The pass to end
    std::uint64_t session_ = 0;                            // The session an untracked pass was taken in
};

} // namespace Sdlx
