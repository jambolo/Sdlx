#include "GPURenderPass.h"

#include "GPUCommandBuffer.h"
#include "GPUCommandBufferState.h"

#include <utility>

namespace Sdlx
{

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

GPURenderPass::GPURenderPass(GPURenderPass &&other) noexcept
    : state_(std::move(other.state_)), token_(std::exchange(other.token_, 0)),
      renderPass_(std::exchange(other.renderPass_, nullptr))
{
}

// The moved pass takes the tracking with it, then swaps; self-move leaves the pass alone.
GPURenderPass &GPURenderPass::operator=(GPURenderPass &&other) noexcept
{
    if (this != &other)
    {
        GPURenderPass moved(std::move(other));
        swap(moved);
    }
    return *this;
}

SDL_GPURenderPass *GPURenderPass::get() const noexcept
{
    if (state_ == nullptr)
    {
        return renderPass_;
    }
    return state_->openToken == token_ && state_->device.get() != nullptr ? renderPass_ : nullptr;
}

SDL_GPURenderPass *GPURenderPass::release() noexcept
{
    SDL_GPURenderPass *result = get();
    untrack();
    state_.reset();
    token_ = 0;
    renderPass_ = nullptr;
    return result;
}

void GPURenderPass::reset(SDL_GPURenderPass *renderPass /* = nullptr */) noexcept
{
    if (renderPass != nullptr && renderPass == get())
    {
        return;
    }
    GPURenderPass taken(renderPass);
    swap(taken);
}

void GPURenderPass::swap(GPURenderPass &other) noexcept
{
    state_.swap(other.state_);
    std::swap(token_, other.token_);
    std::swap(renderPass_, other.renderPass_);
}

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
