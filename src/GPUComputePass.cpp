#include "GPUComputePass.h"

#include "GPUCommandBuffer.h"
#include "GPUCommandBufferState.h"

#include <utility>

namespace Sdlx
{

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

GPUComputePass::GPUComputePass(GPUComputePass &&other) noexcept
    : state_(std::move(other.state_)), token_(std::exchange(other.token_, 0)),
      computePass_(std::exchange(other.computePass_, nullptr))
{
}

// The moved copy takes the tracking with it, then swaps; self-move leaves the pass alone.
GPUComputePass &GPUComputePass::operator=(GPUComputePass &&other) noexcept
{
    if (this != &other)
    {
        GPUComputePass moved(std::move(other));
        swap(moved);
    }
    return *this;
}

SDL_GPUComputePass *GPUComputePass::get() const noexcept
{
    if (state_ == nullptr)
    {
        return computePass_;
    }
    return state_->openToken == token_ && state_->device.get() != nullptr ? computePass_ : nullptr;
}

SDL_GPUComputePass *GPUComputePass::release() noexcept
{
    SDL_GPUComputePass *result = get();
    untrack();
    state_.reset();
    token_ = 0;
    computePass_ = nullptr;
    return result;
}

void GPUComputePass::reset(SDL_GPUComputePass *computePass /* = nullptr */) noexcept
{
    if (computePass != nullptr && computePass == get())
    {
        return;
    }
    GPUComputePass taken(computePass);
    swap(taken);
}

void GPUComputePass::swap(GPUComputePass &other) noexcept
{
    state_.swap(other.state_);
    std::swap(token_, other.token_);
    std::swap(computePass_, other.computePass_);
}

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
