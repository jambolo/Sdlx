#include "GPURenderState.h"

#include <utility>

namespace Sdlx
{

// Self-move leaves the state alone: release returns the owned state, and reset does nothing when given the state it
// already holds.
GPURenderState &GPURenderState::operator=(GPURenderState &&other) noexcept
{
    reset(other.release());
    return *this;
}

SDL_GPURenderState *GPURenderState::release() noexcept
{
    SDL_GPURenderState *state = state_;
    state_ = nullptr;
    return state;
}

void GPURenderState::reset(SDL_GPURenderState *state /* = nullptr */) noexcept
{
    if (state != state_)
    {
        SDL_GPURenderState *old = state_;
        state_ = state;
        SDL_DestroyGPURenderState(old);
    }
}

void GPURenderState::swap(GPURenderState &other) noexcept
{
    std::swap(state_, other.state_);
}

} // namespace Sdlx
