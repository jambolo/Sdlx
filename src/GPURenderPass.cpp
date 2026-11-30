#include "GPURenderPass.h"

#include "GPUCommandBuffer.h"
#include "GPUCommandBufferState.h"

#include <utility>

namespace Sdlx
{

//! @details It ends the buffer's open pass first. On failure, the GPURenderPass holds no pass; call SDL_GetError for
//! the reason.
//!
//! @param	commandBuffer		The command buffer
//! @param	colorTargets		The color targets, with their load and store operations, or nullptr if there are
//!								none
//! @param	count				The number of color targets
//! @param	depthStencilTarget	The depth-stencil target, or nullptr if there is none
//! @note   The viewport and scissor are set to the whole of the targets.
GPURenderPass::GPURenderPass(GPUCommandBuffer &commandBuffer, SDL_GPUColorTargetInfo const *colorTargets,
                             Uint32 count, SDL_GPUDepthStencilTargetInfo const *depthStencilTarget)
{
    commandBuffer.endPass();
    std::shared_ptr<detail::GPUCommandBufferState> state = commandBuffer.track();
    if (commandBuffer.get() != nullptr && state == nullptr)
    {
        return;
    }
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(commandBuffer.get(), colorTargets, count, depthStencilTarget);
    if (pass == nullptr)
    {
        return;
    }
    state->renderPass = pass;
    state->openToken = ++state->lastToken;
    token_ = state->openToken;
    renderPass_ = pass;
    state_ = std::move(state);
}

GPURenderPass::~GPURenderPass()
{
    if (SDL_GPURenderPass *pass = get())
    {
        SDL_EndGPURenderPass(pass);
    }
    untrack();
}

//! @param	other	The GPURenderPass to take the pass from; it is left empty
GPURenderPass::GPURenderPass(GPURenderPass &&other) noexcept
    : state_(std::move(other.state_)), token_(std::exchange(other.token_, 0)),
      renderPass_(std::exchange(other.renderPass_, nullptr))
{
}

//! @details The pass held before, if any, is ended.
//!
//! @param	other	The GPURenderPass to take the pass from; it is left empty
//! @return This GPURenderPass.
GPURenderPass &GPURenderPass::operator=(GPURenderPass &&other) noexcept
{
    // The moved pass takes the tracking with it, then swaps; self-move leaves the pass alone.
    if (this != &other)
    {
        GPURenderPass moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @note   The returned pointer is borrowed. Do not call SDL_EndGPURenderPass on it.
//! @return The render pass, or nullptr.
SDL_GPURenderPass *GPURenderPass::get() const noexcept
{
    if (state_ == nullptr)
    {
        return renderPass_;
    }
    return state_->openToken == token_ && state_->device.get() != nullptr ? renderPass_ : nullptr;
}

//! @details The command buffer no longer tracks the pass.
//!
//! @return The render pass, or nullptr if there is none.
//! @warning   The duty to end the pass passes to the caller: end it (SDL_EndGPURenderPass) before another pass begins
//!            on the buffer or the buffer is finished.
SDL_GPURenderPass *GPURenderPass::release() noexcept
{
    SDL_GPURenderPass *result = get();
    untrack();
    state_.reset();
    token_ = 0;
    renderPass_ = nullptr;
    return result;
}

//! @param	renderPass	The render pass to end later. It may be nullptr.
//! @warning   The duty to end the pass is transferred. Do not call SDL_EndGPURenderPass.
void GPURenderPass::reset(SDL_GPURenderPass *renderPass /* = nullptr */) noexcept
{
    if (renderPass != nullptr && renderPass == get())
    {
        return;
    }
    GPURenderPass taken(renderPass);
    swap(taken);
}

//! @param	other	The GPURenderPass to exchange with
void GPURenderPass::swap(GPURenderPass &other) noexcept
{
    state_.swap(other.state_);
    std::swap(token_, other.token_);
    std::swap(renderPass_, other.renderPass_);
}

//! @details One resource at the slot. It returns false, and sets the error (call SDL_GetError), if the pass or a
//! wrapper is empty; otherwise it returns true once the call has been passed to SDL.
//!
//! @param	slot	The slot to bind
//! @param	buffer	The buffer
//! @param	offset	The offset of the data in the buffer, in bytes
//! @return true if the call was passed to SDL; false if the pass or a wrapper is empty.
bool GPURenderPass::bindVertexBuffer(Uint32 slot, GPUBuffer const &buffer, Uint32 offset)
{
    if (get() == nullptr)
    {
        return SDL_InvalidParamError("render_pass");
    }
    if (buffer.get() == nullptr)
    {
        return SDL_InvalidParamError("buffer");
    }
    SDL_GPUBufferBinding binding{buffer.get(), offset};
    SDL_BindGPUVertexBuffers(get(), slot, &binding, 1);
    return true;
}

//! @details One resource at the slot. It returns false, and sets the error (call SDL_GetError), if the pass or a
//! wrapper is empty; otherwise it returns true once the call has been passed to SDL.
//!
//! @param	buffer	The buffer
//! @param	elementSize	The size of each index
//! @param	offset	The offset of the data in the buffer, in bytes
//! @return true if the call was passed to SDL; false if the pass or a wrapper is empty.
bool GPURenderPass::bindIndexBuffer(GPUBuffer const &buffer, SDL_GPUIndexElementSize elementSize, Uint32 offset)
{
    if (get() == nullptr)
    {
        return SDL_InvalidParamError("render_pass");
    }
    if (buffer.get() == nullptr)
    {
        return SDL_InvalidParamError("buffer");
    }
    SDL_GPUBufferBinding binding{buffer.get(), offset};
    SDL_BindGPUIndexBuffer(get(), &binding, elementSize);
    return true;
}

//! @details One resource at the slot. It returns false, and sets the error (call SDL_GetError), if the pass or a
//! wrapper is empty; otherwise it returns true once the call has been passed to SDL.
//!
//! @param	slot	The slot to bind
//! @param	texture	The texture, created with SDL_GPU_TEXTUREUSAGE_SAMPLER
//! @param	sampler	The sampler
//! @return true if the call was passed to SDL; false if the pass or a wrapper is empty.
bool GPURenderPass::bindVertexSampler(Uint32 slot, GPUTexture const &texture, GPUSampler const &sampler)
{
    if (get() == nullptr)
    {
        return SDL_InvalidParamError("render_pass");
    }
    if (texture.get() == nullptr)
    {
        return SDL_InvalidParamError("texture");
    }
    if (sampler.get() == nullptr)
    {
        return SDL_InvalidParamError("sampler");
    }
    SDL_GPUTextureSamplerBinding binding{texture.get(), sampler.get()};
    SDL_BindGPUVertexSamplers(get(), slot, &binding, 1);
    return true;
}

//! @details One resource at the slot. It returns false, and sets the error (call SDL_GetError), if the pass or a
//! wrapper is empty; otherwise it returns true once the call has been passed to SDL.
//!
//! @param	slot	The slot to bind
//! @param	texture	The texture, created with SDL_GPU_TEXTUREUSAGE_GRAPHICS_STORAGE_READ
//! @return true if the call was passed to SDL; false if the pass or a wrapper is empty.
bool GPURenderPass::bindVertexStorageTexture(Uint32 slot, GPUTexture const &texture)
{
    if (get() == nullptr)
    {
        return SDL_InvalidParamError("render_pass");
    }
    if (texture.get() == nullptr)
    {
        return SDL_InvalidParamError("texture");
    }
    SDL_GPUTexture *raw = texture.get();
    SDL_BindGPUVertexStorageTextures(get(), slot, &raw, 1);
    return true;
}

//! @details One resource at the slot. It returns false, and sets the error (call SDL_GetError), if the pass or a
//! wrapper is empty; otherwise it returns true once the call has been passed to SDL.
//!
//! @param	slot	The slot to bind
//! @param	buffer	The buffer, created with SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ
//! @return true if the call was passed to SDL; false if the pass or a wrapper is empty.
bool GPURenderPass::bindVertexStorageBuffer(Uint32 slot, GPUBuffer const &buffer)
{
    if (get() == nullptr)
    {
        return SDL_InvalidParamError("render_pass");
    }
    if (buffer.get() == nullptr)
    {
        return SDL_InvalidParamError("buffer");
    }
    SDL_GPUBuffer *raw = buffer.get();
    SDL_BindGPUVertexStorageBuffers(get(), slot, &raw, 1);
    return true;
}

//! @details One resource at the slot. It returns false, and sets the error (call SDL_GetError), if the pass or a
//! wrapper is empty; otherwise it returns true once the call has been passed to SDL.
//!
//! @param	slot	The slot to bind
//! @param	texture	The texture, created with SDL_GPU_TEXTUREUSAGE_SAMPLER
//! @param	sampler	The sampler
//! @return true if the call was passed to SDL; false if the pass or a wrapper is empty.
bool GPURenderPass::bindFragmentSampler(Uint32 slot, GPUTexture const &texture, GPUSampler const &sampler)
{
    if (get() == nullptr)
    {
        return SDL_InvalidParamError("render_pass");
    }
    if (texture.get() == nullptr)
    {
        return SDL_InvalidParamError("texture");
    }
    if (sampler.get() == nullptr)
    {
        return SDL_InvalidParamError("sampler");
    }
    SDL_GPUTextureSamplerBinding binding{texture.get(), sampler.get()};
    SDL_BindGPUFragmentSamplers(get(), slot, &binding, 1);
    return true;
}

//! @details One resource at the slot. It returns false, and sets the error (call SDL_GetError), if the pass or a
//! wrapper is empty; otherwise it returns true once the call has been passed to SDL.
//!
//! @param	slot	The slot to bind
//! @param	texture	The texture, created with SDL_GPU_TEXTUREUSAGE_GRAPHICS_STORAGE_READ
//! @return true if the call was passed to SDL; false if the pass or a wrapper is empty.
bool GPURenderPass::bindFragmentStorageTexture(Uint32 slot, GPUTexture const &texture)
{
    if (get() == nullptr)
    {
        return SDL_InvalidParamError("render_pass");
    }
    if (texture.get() == nullptr)
    {
        return SDL_InvalidParamError("texture");
    }
    SDL_GPUTexture *raw = texture.get();
    SDL_BindGPUFragmentStorageTextures(get(), slot, &raw, 1);
    return true;
}

//! @details One resource at the slot. It returns false, and sets the error (call SDL_GetError), if the pass or a
//! wrapper is empty; otherwise it returns true once the call has been passed to SDL.
//!
//! @param	slot	The slot to bind
//! @param	buffer	The buffer, created with SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ
//! @return true if the call was passed to SDL; false if the pass or a wrapper is empty.
bool GPURenderPass::bindFragmentStorageBuffer(Uint32 slot, GPUBuffer const &buffer)
{
    if (get() == nullptr)
    {
        return SDL_InvalidParamError("render_pass");
    }
    if (buffer.get() == nullptr)
    {
        return SDL_InvalidParamError("buffer");
    }
    SDL_GPUBuffer *raw = buffer.get();
    SDL_BindGPUFragmentStorageBuffers(get(), slot, &raw, 1);
    return true;
}

void GPURenderPass::untrack() noexcept
{
    if (state_ != nullptr && state_->openToken == token_)
    {
        state_->openToken = 0;
        state_->renderPass = nullptr;
    }
}

} // namespace Sdlx
