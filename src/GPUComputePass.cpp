#include "GPUComputePass.h"

#include "GPUCommandBuffer.h"
#include "GPUCommandBufferState.h"

#include <utility>

namespace Sdlx
{

//! @details It ends the buffer's open pass first. On failure, the GPUComputePass holds no pass; call SDL_GetError for
//! the reason.
//!
//! @param	commandBuffer			The command buffer
//! @param	storageTextures			The textures the pipelines write (created with
//!									SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE), or nullptr if there are none
//! @param	storageTextureCount		The number of storage textures
//! @param	storageBuffers			The buffers the pipelines write (created with
//!									SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE), or nullptr if there are none
//! @param	storageBufferCount		The number of storage buffers
GPUComputePass::GPUComputePass(GPUCommandBuffer &commandBuffer,
                               SDL_GPUStorageTextureReadWriteBinding const *storageTextures,
                               Uint32 storageTextureCount, SDL_GPUStorageBufferReadWriteBinding const *storageBuffers,
                               Uint32 storageBufferCount)
{
    commandBuffer.endPass();
    std::shared_ptr<detail::GPUCommandBufferState> state = commandBuffer.track();
    if (commandBuffer.get() != nullptr && state == nullptr)
    {
        return;
    }
    SDL_GPUComputePass *pass = SDL_BeginGPUComputePass(commandBuffer.get(), storageTextures, storageTextureCount,
                                                       storageBuffers, storageBufferCount);
    if (pass == nullptr)
    {
        return;
    }
    state->computePass = pass;
    state->openToken = ++state->lastToken;
    token_ = state->openToken;
    computePass_ = pass;
    state_ = std::move(state);
}

GPUComputePass::~GPUComputePass()
{
    if (SDL_GPUComputePass *pass = get())
    {
        SDL_EndGPUComputePass(pass);
    }
    untrack();
}

//! @param	other	The GPUComputePass to take the pass from; it is left empty
GPUComputePass::GPUComputePass(GPUComputePass &&other) noexcept
    : state_(std::move(other.state_)), token_(std::exchange(other.token_, 0)),
      computePass_(std::exchange(other.computePass_, nullptr))
{
}

//! @details The pass held before, if any, is ended.
//!
//! @param	other	The GPUComputePass to take the pass from; it is left empty
//! @return This GPUComputePass.
GPUComputePass &GPUComputePass::operator=(GPUComputePass &&other) noexcept
{
    // The moved pass takes the tracking with it, then swaps; self-move leaves the pass alone.
    if (this != &other)
    {
        GPUComputePass moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @note   The returned pointer is borrowed. Do not call SDL_EndGPUComputePass on it.
//! @return The compute pass, or nullptr.
SDL_GPUComputePass *GPUComputePass::get() const noexcept
{
    if (state_ == nullptr)
    {
        return computePass_;
    }
    return state_->openToken == token_ && state_->device.get() != nullptr ? computePass_ : nullptr;
}

//! @details The command buffer no longer tracks the pass.
//!
//! @return The compute pass, or nullptr if there is none.
//! @warning   The duty to end the pass passes to the caller: end it (SDL_EndGPUComputePass) before another pass begins
//!            on the buffer or the buffer is finished.
SDL_GPUComputePass *GPUComputePass::release() noexcept
{
    SDL_GPUComputePass *result = get();
    untrack();
    state_.reset();
    token_ = 0;
    computePass_ = nullptr;
    return result;
}

//! @details It ends the pass held before with SDL_EndGPUComputePass.
//!
//! @param	computePass		The compute pass to end later. It may be nullptr.
//! @warning   The duty to end the pass is transferred. Do not call SDL_EndGPUComputePass.
void GPUComputePass::reset(SDL_GPUComputePass *computePass /* = nullptr */) noexcept
{
    if (computePass != nullptr && computePass == get())
    {
        return;
    }
    GPUComputePass taken(computePass);
    swap(taken);
}

//! @param	other	The GPUComputePass to exchange with
void GPUComputePass::swap(GPUComputePass &other) noexcept
{
    state_.swap(other.state_);
    std::swap(token_, other.token_);
    std::swap(computePass_, other.computePass_);
}

//! @details One resource at the slot. It returns false, and sets the error (call SDL_GetError), if the pass or a
//! wrapper is empty; otherwise it returns true once the call has been passed to SDL.
//!
//! @param	slot	The slot to bind
//! @param	texture	The texture, created with SDL_GPU_TEXTUREUSAGE_SAMPLER
//! @param	sampler	The sampler
//! @return true if the call was passed to SDL; false if the pass or a wrapper is empty.
bool GPUComputePass::bindSampler(Uint32 slot, GPUTexture const &texture, GPUSampler const &sampler)
{
    if (get() == nullptr)
    {
        return SDL_InvalidParamError("compute_pass");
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
    SDL_BindGPUComputeSamplers(get(), slot, &binding, 1);
    return true;
}

//! @details One resource at the slot. It returns false, and sets the error (call SDL_GetError), if the pass or a
//! wrapper is empty; otherwise it returns true once the call has been passed to SDL.
//!
//! @param	slot	The slot to bind
//! @param	texture	The texture, created with SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_READ
//! @return true if the call was passed to SDL; false if the pass or a wrapper is empty.
bool GPUComputePass::bindStorageTexture(Uint32 slot, GPUTexture const &texture)
{
    if (get() == nullptr)
    {
        return SDL_InvalidParamError("compute_pass");
    }
    if (texture.get() == nullptr)
    {
        return SDL_InvalidParamError("texture");
    }
    SDL_GPUTexture *raw = texture.get();
    SDL_BindGPUComputeStorageTextures(get(), slot, &raw, 1);
    return true;
}

//! @details One resource at the slot. It returns false, and sets the error (call SDL_GetError), if the pass or a
//! wrapper is empty; otherwise it returns true once the call has been passed to SDL.
//!
//! @param	slot	The slot to bind
//! @param	buffer	The buffer, created with SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ
//! @return true if the call was passed to SDL; false if the pass or a wrapper is empty.
bool GPUComputePass::bindStorageBuffer(Uint32 slot, GPUBuffer const &buffer)
{
    if (get() == nullptr)
    {
        return SDL_InvalidParamError("compute_pass");
    }
    if (buffer.get() == nullptr)
    {
        return SDL_InvalidParamError("buffer");
    }
    SDL_GPUBuffer *raw = buffer.get();
    SDL_BindGPUComputeStorageBuffers(get(), slot, &raw, 1);
    return true;
}

void GPUComputePass::untrack() noexcept
{
    if (state_ != nullptr && state_->openToken == token_)
    {
        state_->openToken = 0;
        state_->computePass = nullptr;
    }
}

} // namespace Sdlx
