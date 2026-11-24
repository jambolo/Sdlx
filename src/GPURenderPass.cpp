#include "GPURenderPass.h"

#include <utility>

namespace Sdlx
{

// Self-move leaves the pass alone: release returns the pass, and reset does nothing when given the pass it already
// holds.
GPURenderPass &GPURenderPass::operator=(GPURenderPass &&other) noexcept
{
    reset(other.release());
    return *this;
}

SDL_GPURenderPass *GPURenderPass::release() noexcept
{
    SDL_GPURenderPass *renderPass = renderPass_;
    renderPass_ = nullptr;
    return renderPass;
}

void GPURenderPass::reset(SDL_GPURenderPass *renderPass /* = nullptr */) noexcept
{
    if (renderPass != renderPass_)
    {
        SDL_GPURenderPass *old = renderPass_;
        renderPass_ = renderPass;
        finish(old);
    }
}

void GPURenderPass::swap(GPURenderPass &other) noexcept
{
    std::swap(renderPass_, other.renderPass_);
}

void GPURenderPass::finish(SDL_GPURenderPass *renderPass) noexcept
{
    if (renderPass != nullptr)
    {
        SDL_EndGPURenderPass(renderPass);
    }
}

} // namespace Sdlx
