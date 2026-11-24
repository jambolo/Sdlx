#pragma once

#include "GPUBuffer.h"
#include "GPUGraphicsPipeline.h"

#include <SDL3/SDL.h>

namespace Sdlx
{

//! A render pass on a GPU command buffer, held for the lifetime of the GPURenderPass.
//
//! A render pass is the part of a command buffer in which graphics pipelines draw to a set of render targets. The
//! constructor begins the pass with SDL_BeginGPURenderPass, and the destructor ends it with SDL_EndGPURenderPass. The
//! pass belongs to the command buffer, so ending it is all that is needed. A default-constructed or moved-from
//! GPURenderPass holds no pass.
//!
//! A GPURenderPass can be moved but not copied; moving it transfers the duty to end the pass.
//!
//! The wrapper never converts implicitly to SDL_GPURenderPass *. Call get to pass the render pass to an SDL function,
//! or release to end it yourself.
//!
//! @warning    End the pass (by destroying the GPURenderPass, or calling end) before beginning another pass on the
//!             same command buffer, and before submitting or cancelling the command buffer. Use a GPURenderPass only
//!             on the thread that acquired the command buffer.

class GPURenderPass
{
  public:
    //! Begins a render pass. On failure, the GPURenderPass holds no pass; call SDL_GetError for the reason.
    //!
    //! @param	commandBuffer		The command buffer, with no pass in progress
    //! @param	colorTargets		The color targets, with their load and store operations, or nullptr if there are
    //!								none
    //! @param	count				The number of color targets
    //! @param	depthStencilTarget	The depth-stencil target, or nullptr if there is none
    //! @note   The viewport and scissor are set to the whole of the targets.
    GPURenderPass(SDL_GPUCommandBuffer *commandBuffer, SDL_GPUColorTargetInfo const *colorTargets, Uint32 count,
                  SDL_GPUDepthStencilTargetInfo const *depthStencilTarget = nullptr)
        : renderPass_(SDL_BeginGPURenderPass(commandBuffer, colorTargets, count, depthStencilTarget))
    {
    }

    //! Takes over a render pass, to end it.
    //!
    //! @param	renderPass	The render pass to end. It may be nullptr.
    //! @warning   The duty to end the pass is transferred. Do not call SDL_EndGPURenderPass.
    explicit GPURenderPass(SDL_GPURenderPass *renderPass = nullptr) noexcept : renderPass_(renderPass) {}

    // Destructor.
    ~GPURenderPass() { finish(renderPass_); }

    GPURenderPass(GPURenderPass const &) = delete;
    GPURenderPass &operator=(GPURenderPass const &) = delete;

    //! Move constructor.
    GPURenderPass(GPURenderPass &&other) noexcept : renderPass_(other.release()) {}

    //! Move-assignment operator. The pass held before, if any, is ended.
    GPURenderPass &operator=(GPURenderPass &&other) noexcept;

    //! Returns the render pass, or nullptr if there is none.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_EndGPURenderPass on it.
    SDL_GPURenderPass *get() const noexcept { return renderPass_; }

    //! Gives up the render pass without ending it, and returns it, or nullptr if there is none.
    //!
    //! @note   The duty to end the pass is transferred. The caller must call SDL_EndGPURenderPass.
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
    explicit operator bool() const noexcept { return renderPass_ != nullptr; }

    //! @name State
    //! These wrap the SDL functions that set the state used by the draws that follow, until the pass ends.
    //! @{

    //! Binds a graphics pipeline.
    //!
    //! @param	pipeline	The pipeline. Its target formats must match the pass's targets.
    void bindGraphicsPipeline(GPUGraphicsPipeline const &pipeline)
    {
        SDL_BindGPUGraphicsPipeline(renderPass_, pipeline.get());
    }

    //! Sets the viewport, the area of the targets that the drawing is mapped to.
    //!
    //! @param	viewport	The viewport
    void setViewport(SDL_GPUViewport const &viewport) { SDL_SetGPUViewport(renderPass_, &viewport); }

    //! Sets the scissor rectangle. Pixels outside it aren't drawn.
    //!
    //! @param	scissor		The scissor rectangle, in pixels
    void setScissor(SDL_Rect const &scissor) { SDL_SetGPUScissor(renderPass_, &scissor); }

    //! Sets the constant color used by the SDL_GPU_BLENDFACTOR_CONSTANT_COLOR blend factors.
    //!
    //! @param	color	The color
    void setBlendConstants(SDL_FColor color) { SDL_SetGPUBlendConstants(renderPass_, color); }

    //! Sets the reference value used by the stencil test.
    //!
    //! @param	reference	The reference value
    void setStencilReference(Uint8 reference) { SDL_SetGPUStencilReference(renderPass_, reference); }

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
        SDL_BindGPUVertexBuffers(renderPass_, firstSlot, bindings, count);
    }

    //! Binds an index buffer.
    //!
    //! @param	binding		The buffer and offset
    //! @param	elementSize	The size of each index
    void bindIndexBuffer(SDL_GPUBufferBinding const &binding, SDL_GPUIndexElementSize elementSize)
    {
        SDL_BindGPUIndexBuffer(renderPass_, &binding, elementSize);
    }

    //! Binds textures and samplers to the vertex shader.
    //!
    //! @param	firstSlot	The first slot to bind
    //! @param	bindings	The textures, created with SDL_GPU_TEXTUREUSAGE_SAMPLER, and their samplers
    //! @param	count		The number of bindings
    void bindVertexSamplers(Uint32 firstSlot, SDL_GPUTextureSamplerBinding const *bindings, Uint32 count)
    {
        SDL_BindGPUVertexSamplers(renderPass_, firstSlot, bindings, count);
    }

    //! Binds read-only storage textures to the vertex shader.
    //!
    //! @param	firstSlot	The first slot to bind
    //! @param	textures	The textures, created with SDL_GPU_TEXTUREUSAGE_GRAPHICS_STORAGE_READ
    //! @param	count		The number of textures
    void bindVertexStorageTextures(Uint32 firstSlot, SDL_GPUTexture *const *textures, Uint32 count)
    {
        SDL_BindGPUVertexStorageTextures(renderPass_, firstSlot, textures, count);
    }

    //! Binds read-only storage buffers to the vertex shader.
    //!
    //! @param	firstSlot	The first slot to bind
    //! @param	buffers		The buffers, created with SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ
    //! @param	count		The number of buffers
    void bindVertexStorageBuffers(Uint32 firstSlot, SDL_GPUBuffer *const *buffers, Uint32 count)
    {
        SDL_BindGPUVertexStorageBuffers(renderPass_, firstSlot, buffers, count);
    }

    //! Binds textures and samplers to the fragment shader.
    //!
    //! @param	firstSlot	The first slot to bind
    //! @param	bindings	The textures, created with SDL_GPU_TEXTUREUSAGE_SAMPLER, and their samplers
    //! @param	count		The number of bindings
    void bindFragmentSamplers(Uint32 firstSlot, SDL_GPUTextureSamplerBinding const *bindings, Uint32 count)
    {
        SDL_BindGPUFragmentSamplers(renderPass_, firstSlot, bindings, count);
    }

    //! Binds read-only storage textures to the fragment shader.
    //!
    //! @param	firstSlot	The first slot to bind
    //! @param	textures	The textures, created with SDL_GPU_TEXTUREUSAGE_GRAPHICS_STORAGE_READ
    //! @param	count		The number of textures
    void bindFragmentStorageTextures(Uint32 firstSlot, SDL_GPUTexture *const *textures, Uint32 count)
    {
        SDL_BindGPUFragmentStorageTextures(renderPass_, firstSlot, textures, count);
    }

    //! Binds read-only storage buffers to the fragment shader.
    //!
    //! @param	firstSlot	The first slot to bind
    //! @param	buffers		The buffers, created with SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ
    //! @param	count		The number of buffers
    void bindFragmentStorageBuffers(Uint32 firstSlot, SDL_GPUBuffer *const *buffers, Uint32 count)
    {
        SDL_BindGPUFragmentStorageBuffers(renderPass_, firstSlot, buffers, count);
    }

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
        SDL_DrawGPUPrimitives(renderPass_, vertexCount, instanceCount, firstVertex, firstInstance);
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
        SDL_DrawGPUIndexedPrimitives(renderPass_, indexCount, instanceCount, firstIndex, vertexOffset, firstInstance);
    }

    //! Draws primitives with parameters read from a buffer (an array of SDL_GPUIndirectDrawCommand).
    //!
    //! @param	buffer		The buffer, created with SDL_GPU_BUFFERUSAGE_INDIRECT
    //! @param	offset		The offset of the first command in the buffer, in bytes
    //! @param	drawCount	The number of commands
    void drawPrimitivesIndirect(GPUBuffer const &buffer, Uint32 offset, Uint32 drawCount)
    {
        SDL_DrawGPUPrimitivesIndirect(renderPass_, buffer.get(), offset, drawCount);
    }

    //! Draws primitives with the bound index buffer and parameters read from a buffer (an array of
    //! SDL_GPUIndexedIndirectDrawCommand).
    //!
    //! @param	buffer		The buffer, created with SDL_GPU_BUFFERUSAGE_INDIRECT
    //! @param	offset		The offset of the first command in the buffer, in bytes
    //! @param	drawCount	The number of commands
    void drawIndexedPrimitivesIndirect(GPUBuffer const &buffer, Uint32 offset, Uint32 drawCount)
    {
        SDL_DrawGPUIndexedPrimitivesIndirect(renderPass_, buffer.get(), offset, drawCount);
    }

    //! @}

  private:
    // Ends a render pass, if there is one. SDL_EndGPURenderPass(nullptr) would set SDL's error message.
    static void finish(SDL_GPURenderPass *renderPass) noexcept;

    SDL_GPURenderPass *renderPass_ = nullptr; // The render pass to end
};

} // namespace Sdlx
