#pragma once

#include "GPUBuffer.h"
#include "GPUGraphicsPipeline.h"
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

//! A render pass on a GPU command buffer, held for the lifetime of the GPURenderPass.
//
//! A render pass is the part of a command buffer in which graphics pipelines draw to a set of render targets. The
//! constructor begins the pass with SDL_BeginGPURenderPass, and the destructor ends it with SDL_EndGPURenderPass. The
//! pass belongs to the command buffer, so ending it is all that is needed. A default-constructed or moved-from
//! GPURenderPass holds no pass.
//!
//! A GPURenderPass can be moved but not copied; moving it transfers the duty to end the pass.
//!
//! A pass is begun from a GPUCommandBuffer, which tracks it while it is open and ends it before another pass begins
//! or the buffer is finished (submitted, cancelled, released or destroyed). After that the pass object reads as
//! empty, and its destructor does nothing.
//!
//! The wrapper never converts implicitly to SDL_GPURenderPass *. Call get to pass the render pass to an SDL function,
//! or release to end it yourself.
//!
//! @warning    Use a GPURenderPass only on the thread that acquired the command buffer.

class GPURenderPass
{
  public:
    //! Begins a render pass on the buffer, ending the buffer's open pass first. On failure, the GPURenderPass holds no
    //! pass; call SDL_GetError for the reason.
    //!
    //! @param	commandBuffer		The command buffer
    //! @param	colorTargets		The color targets, with their load and store operations, or nullptr if there are
    //!								none
    //! @param	count				The number of color targets
    //! @param	depthStencilTarget	The depth-stencil target, or nullptr if there is none
    //! @note   The viewport and scissor are set to the whole of the targets.
    GPURenderPass(GPUCommandBuffer &commandBuffer, SDL_GPUColorTargetInfo const *colorTargets, Uint32 count,
                  SDL_GPUDepthStencilTargetInfo const *depthStencilTarget = nullptr);

    //! Takes over a render pass, to end it.
    //!
    //! @param	renderPass	The render pass to end. It may be nullptr.
    //! @warning   The duty to end the pass is transferred. Do not call SDL_EndGPURenderPass. The pass isn't tracked by
    //!            its command buffer: end it before another pass begins or the buffer is finished.
    explicit GPURenderPass(SDL_GPURenderPass *renderPass = nullptr) noexcept : renderPass_(renderPass) {}

    //! Destructor. Ends the pass, if it is held and still open.
    ~GPURenderPass();

    GPURenderPass(GPURenderPass const &) = delete;
    GPURenderPass &operator=(GPURenderPass const &) = delete;

    //! Move constructor.
    GPURenderPass(GPURenderPass &&other) noexcept;

    //! Move-assignment operator. The pass held before, if any, is ended.
    GPURenderPass &operator=(GPURenderPass &&other) noexcept;

    //! Returns the render pass, or nullptr if there is none, or if its command buffer already ended it.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_EndGPURenderPass on it.
    SDL_GPURenderPass *get() const noexcept;

    //! Gives up the render pass without ending it, and returns it, or nullptr if there is none.
    //!
    //! @warning   The duty to end the pass passes to the caller and the command buffer no longer tracks it: end it
    //!            (SDL_EndGPURenderPass) before another pass begins on the buffer or the buffer is finished.
    SDL_GPURenderPass *release() noexcept;

    //! Takes over a different render pass, ending the one held before, if any.
    //!
    //! @param	renderPass	The render pass to end later. It may be nullptr.
    //! @warning   The duty to end the pass is transferred. Do not call SDL_EndGPURenderPass.
    void reset(SDL_GPURenderPass *renderPass = nullptr) noexcept;

    //! Ends the render pass now, if there is one. The same as reset().
    void end() noexcept { reset(); }

    //! Exchanges the render passes of two GPURenderPasses.
    //!
    //! @param	other	The GPURenderPass to exchange with
    void swap(GPURenderPass &other) noexcept;

    //! Exchanges the render passes of two GPURenderPasses. Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPURenderPasses to exchange
    friend void swap(GPURenderPass &a, GPURenderPass &b) noexcept { a.swap(b); }

    //! Returns true if a render pass is held (it began and hasn't ended).
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! @name State
    //! These wrap the SDL functions that set the state used by the draws that follow, until the pass ends.
    //! @{

    //! Binds a graphics pipeline.
    //!
    //! @param	pipeline	The pipeline. Its target formats must match the pass's targets.
    void bindGraphicsPipeline(GPUGraphicsPipeline const &pipeline)
    {
        SDL_BindGPUGraphicsPipeline(get(), pipeline.get());
    }

    //! Sets the viewport, the area of the targets that the drawing is mapped to.
    //!
    //! @param	viewport	The viewport
    void setViewport(SDL_GPUViewport const &viewport) { SDL_SetGPUViewport(get(), &viewport); }

    //! Sets the scissor rectangle. Pixels outside it aren't drawn.
    //!
    //! @param	scissor		The scissor rectangle, in pixels
    void setScissor(SDL_Rect const &scissor) { SDL_SetGPUScissor(get(), &scissor); }

    //! Sets the constant color used by the SDL_GPU_BLENDFACTOR_CONSTANT_COLOR blend factors.
    //!
    //! @param	color	The color
    void setBlendConstants(SDL_FColor color) { SDL_SetGPUBlendConstants(get(), color); }

    //! Sets the reference value used by the stencil test.
    //!
    //! @param	reference	The reference value
    void setStencilReference(Uint8 reference) { SDL_SetGPUStencilReference(get(), reference); }

    //! @}

    //! @name Bindings
    //! These wrap the SDL functions that bind resources to the bound pipeline's shaders, starting at a slot.
    //! @{

    //! Binds vertex buffers.
    //!
    //! @param	firstSlot	The first slot to bind
    //! @param	bindings	The buffers and offsets
    //! @param	count		The number of bindings
    void bindVertexBuffers(Uint32 firstSlot, SDL_GPUBufferBinding const *bindings, Uint32 count)
    {
        SDL_BindGPUVertexBuffers(get(), firstSlot, bindings, count);
    }

    //! Binds an index buffer.
    //!
    //! @param	binding		The buffer and offset
    //! @param	elementSize	The size of each index
    void bindIndexBuffer(SDL_GPUBufferBinding const &binding, SDL_GPUIndexElementSize elementSize)
    {
        SDL_BindGPUIndexBuffer(get(), &binding, elementSize);
    }

    //! Binds textures and samplers to the vertex shader.
    //!
    //! @param	firstSlot	The first slot to bind
    //! @param	bindings	The textures, created with SDL_GPU_TEXTUREUSAGE_SAMPLER, and their samplers
    //! @param	count		The number of bindings
    void bindVertexSamplers(Uint32 firstSlot, SDL_GPUTextureSamplerBinding const *bindings, Uint32 count)
    {
        SDL_BindGPUVertexSamplers(get(), firstSlot, bindings, count);
    }

    //! Binds read-only storage textures to the vertex shader.
    //!
    //! @param	firstSlot	The first slot to bind
    //! @param	textures	The textures, created with SDL_GPU_TEXTUREUSAGE_GRAPHICS_STORAGE_READ
    //! @param	count		The number of textures
    void bindVertexStorageTextures(Uint32 firstSlot, SDL_GPUTexture *const *textures, Uint32 count)
    {
        SDL_BindGPUVertexStorageTextures(get(), firstSlot, textures, count);
    }

    //! Binds read-only storage buffers to the vertex shader.
    //!
    //! @param	firstSlot	The first slot to bind
    //! @param	buffers		The buffers, created with SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ
    //! @param	count		The number of buffers
    void bindVertexStorageBuffers(Uint32 firstSlot, SDL_GPUBuffer *const *buffers, Uint32 count)
    {
        SDL_BindGPUVertexStorageBuffers(get(), firstSlot, buffers, count);
    }

    //! Binds textures and samplers to the fragment shader.
    //!
    //! @param	firstSlot	The first slot to bind
    //! @param	bindings	The textures, created with SDL_GPU_TEXTUREUSAGE_SAMPLER, and their samplers
    //! @param	count		The number of bindings
    void bindFragmentSamplers(Uint32 firstSlot, SDL_GPUTextureSamplerBinding const *bindings, Uint32 count)
    {
        SDL_BindGPUFragmentSamplers(get(), firstSlot, bindings, count);
    }

    //! Binds read-only storage textures to the fragment shader.
    //!
    //! @param	firstSlot	The first slot to bind
    //! @param	textures	The textures, created with SDL_GPU_TEXTUREUSAGE_GRAPHICS_STORAGE_READ
    //! @param	count		The number of textures
    void bindFragmentStorageTextures(Uint32 firstSlot, SDL_GPUTexture *const *textures, Uint32 count)
    {
        SDL_BindGPUFragmentStorageTextures(get(), firstSlot, textures, count);
    }

    //! Binds read-only storage buffers to the fragment shader.
    //!
    //! @param	firstSlot	The first slot to bind
    //! @param	buffers		The buffers, created with SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ
    //! @param	count		The number of buffers
    void bindFragmentStorageBuffers(Uint32 firstSlot, SDL_GPUBuffer *const *buffers, Uint32 count)
    {
        SDL_BindGPUFragmentStorageBuffers(get(), firstSlot, buffers, count);
    }

    //! Binds a vertex buffer. One resource at the slot.
    //! Returns false, and sets the error (call SDL_GetError), if the pass or a wrapper is empty; otherwise
    //! returns true once the call has been passed to SDL.
    //!
    //! SDL does not check the resources inside a binding on a normal device, and the backend would dereference NULL,
    //! so this takes wrappers and refuses an empty one before any SDL call.
    //!
    //! @param	slot	The slot to bind
    //! @param	buffer	The buffer
    //! @param	offset	The offset of the data in the buffer, in bytes
    bool bindVertexBuffer(Uint32 slot, GPUBuffer const &buffer, Uint32 offset = 0);

    //! Binds an index buffer. One resource at the slot.
    //! Returns false, and sets the error (call SDL_GetError), if the pass or a wrapper is empty; otherwise
    //! returns true once the call has been passed to SDL.
    //!
    //! SDL does not check the resources inside a binding on a normal device, and the backend would dereference NULL,
    //! so this takes wrappers and refuses an empty one before any SDL call.
    //!
    //! @param	buffer	The buffer
    //! @param	elementSize	The size of each index
    //! @param	offset	The offset of the data in the buffer, in bytes
    bool bindIndexBuffer(GPUBuffer const &buffer, SDL_GPUIndexElementSize elementSize, Uint32 offset = 0);

    //! Binds a texture and sampler to the vertex shader. One resource at the slot.
    //! Returns false, and sets the error (call SDL_GetError), if the pass or a wrapper is empty; otherwise
    //! returns true once the call has been passed to SDL.
    //!
    //! SDL does not check the resources inside a binding on a normal device, and the backend would dereference NULL,
    //! so this takes wrappers and refuses an empty one before any SDL call.
    //!
    //! @param	slot	The slot to bind
    //! @param	texture	The texture, created with SDL_GPU_TEXTUREUSAGE_SAMPLER
    //! @param	sampler	The sampler
    bool bindVertexSampler(Uint32 slot, GPUTexture const &texture, GPUSampler const &sampler);

    //! Binds a read-only storage texture to the vertex shader. One resource at the slot.
    //! Returns false, and sets the error (call SDL_GetError), if the pass or a wrapper is empty; otherwise
    //! returns true once the call has been passed to SDL.
    //!
    //! SDL does not check the resources inside a binding on a normal device, and the backend would dereference NULL,
    //! so this takes wrappers and refuses an empty one before any SDL call.
    //!
    //! @param	slot	The slot to bind
    //! @param	texture	The texture, created with SDL_GPU_TEXTUREUSAGE_GRAPHICS_STORAGE_READ
    bool bindVertexStorageTexture(Uint32 slot, GPUTexture const &texture);

    //! Binds a read-only storage buffer to the vertex shader. One resource at the slot.
    //! Returns false, and sets the error (call SDL_GetError), if the pass or a wrapper is empty; otherwise
    //! returns true once the call has been passed to SDL.
    //!
    //! SDL does not check the resources inside a binding on a normal device, and the backend would dereference NULL,
    //! so this takes wrappers and refuses an empty one before any SDL call.
    //!
    //! @param	slot	The slot to bind
    //! @param	buffer	The buffer, created with SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ
    bool bindVertexStorageBuffer(Uint32 slot, GPUBuffer const &buffer);

    //! Binds a texture and sampler to the fragment shader. One resource at the slot.
    //! Returns false, and sets the error (call SDL_GetError), if the pass or a wrapper is empty; otherwise
    //! returns true once the call has been passed to SDL.
    //!
    //! SDL does not check the resources inside a binding on a normal device, and the backend would dereference NULL,
    //! so this takes wrappers and refuses an empty one before any SDL call.
    //!
    //! @param	slot	The slot to bind
    //! @param	texture	The texture, created with SDL_GPU_TEXTUREUSAGE_SAMPLER
    //! @param	sampler	The sampler
    bool bindFragmentSampler(Uint32 slot, GPUTexture const &texture, GPUSampler const &sampler);

    //! Binds a read-only storage texture to the fragment shader. One resource at the slot.
    //! Returns false, and sets the error (call SDL_GetError), if the pass or a wrapper is empty; otherwise
    //! returns true once the call has been passed to SDL.
    //!
    //! SDL does not check the resources inside a binding on a normal device, and the backend would dereference NULL,
    //! so this takes wrappers and refuses an empty one before any SDL call.
    //!
    //! @param	slot	The slot to bind
    //! @param	texture	The texture, created with SDL_GPU_TEXTUREUSAGE_GRAPHICS_STORAGE_READ
    bool bindFragmentStorageTexture(Uint32 slot, GPUTexture const &texture);

    //! Binds a read-only storage buffer to the fragment shader. One resource at the slot.
    //! Returns false, and sets the error (call SDL_GetError), if the pass or a wrapper is empty; otherwise
    //! returns true once the call has been passed to SDL.
    //!
    //! SDL does not check the resources inside a binding on a normal device, and the backend would dereference NULL,
    //! so this takes wrappers and refuses an empty one before any SDL call.
    //!
    //! @param	slot	The slot to bind
    //! @param	buffer	The buffer, created with SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ
    bool bindFragmentStorageBuffer(Uint32 slot, GPUBuffer const &buffer);

    //! @}

    //! @name Drawing
    //! These wrap the SDL draw functions. They use the bound pipeline, bindings and state.
    //! @{

    //! Draws primitives from the bound vertex buffers.
    //!
    //! @param	vertexCount		The number of vertices
    //! @param	instanceCount	The number of instances
    //! @param	firstVertex		The index of the first vertex
    //! @param	firstInstance	The index of the first instance
    void drawPrimitives(Uint32 vertexCount, Uint32 instanceCount = 1, Uint32 firstVertex = 0, Uint32 firstInstance = 0)
    {
        SDL_DrawGPUPrimitives(get(), vertexCount, instanceCount, firstVertex, firstInstance);
    }

    //! Draws primitives with the bound index buffer.
    //!
    //! @param	indexCount		The number of indices
    //! @param	instanceCount	The number of instances
    //! @param	firstIndex		The position of the first index in the index buffer
    //! @param	vertexOffset	The value added to each index
    //! @param	firstInstance	The index of the first instance
    void drawIndexedPrimitives(Uint32 indexCount, Uint32 instanceCount = 1, Uint32 firstIndex = 0,
                               Sint32 vertexOffset = 0, Uint32 firstInstance = 0)
    {
        SDL_DrawGPUIndexedPrimitives(get(), indexCount, instanceCount, firstIndex, vertexOffset, firstInstance);
    }

    //! Draws primitives with parameters read from a buffer (an array of SDL_GPUIndirectDrawCommand).
    //!
    //! @param	buffer		The buffer, created with SDL_GPU_BUFFERUSAGE_INDIRECT
    //! @param	offset		The offset of the first command in the buffer, in bytes
    //! @param	drawCount	The number of commands
    void drawPrimitivesIndirect(GPUBuffer const &buffer, Uint32 offset, Uint32 drawCount)
    {
        SDL_DrawGPUPrimitivesIndirect(get(), buffer.get(), offset, drawCount);
    }

    //! Draws primitives with the bound index buffer and parameters read from a buffer (an array of
    //! SDL_GPUIndexedIndirectDrawCommand).
    //!
    //! @param	buffer		The buffer, created with SDL_GPU_BUFFERUSAGE_INDIRECT
    //! @param	offset		The offset of the first command in the buffer, in bytes
    //! @param	drawCount	The number of commands
    void drawIndexedPrimitivesIndirect(GPUBuffer const &buffer, Uint32 offset, Uint32 drawCount)
    {
        SDL_DrawGPUIndexedPrimitivesIndirect(get(), buffer.get(), offset, drawCount);
    }

    //! @}

  private:
    // Stops the command buffer tracking this pass, if it still does.
    void untrack() noexcept;

    std::shared_ptr<detail::GPUCommandBufferState> state_; //!< Shared with the command buffer while tracked; empty otherwise
    std::uint64_t token_ = 0;                              //!< The token the command buffer gave this pass
    SDL_GPURenderPass *renderPass_ = nullptr;              //!< The pass to end
};

} // namespace Sdlx
