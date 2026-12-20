#include "GPURenderState.h"

#include "GPURenderStateRegistry.h"
#include "Lifetime.h"
#include "Renderer.h"

#include <functional>
#include <map>
#include <memory>
#include <new>
#include <utility>

namespace Sdlx {

namespace {

// Its address is the key the registry is attached to a renderer's state block with.
char const g_registryKey = 0;

// Returns the renderer's registry, attaching a new one if there is none. Returns nullptr (with SDL's error set) when
// it can't be allocated.
std::shared_ptr<detail::GPURenderStateRegistry> getOrCreateRegistry(detail::ObjectState &block,
                                                                    SDL_Renderer *renderer) noexcept {
    if (std::shared_ptr<detail::GPURenderStateRegistry> existing = detail::findGPURenderStateRegistry(block)) {
        return existing;
    }
    try {
        auto registry = std::make_shared<detail::GPURenderStateRegistry>();
        registry->renderer = renderer;
        block.attach(&g_registryKey, registry);
        return registry;
    } catch (std::bad_alloc const &) {
        SDL_OutOfMemory();
        return nullptr;
    }
}

// The pre-destroy step: runs while the renderer is still alive, so the states may be cleared and destroyed.
void destroyLiveStates(detail::GPURenderStateRegistry &registry) noexcept {
    registry.stepId = 0;
    if (registry.current != 0) {
        SDL_SetGPURenderState(registry.renderer, nullptr);
        registry.current = 0;
    }
    std::map<std::uint64_t, SDL_GPURenderState *> states;
    states.swap(registry.live);
    for (auto const &entry : states) {
        if (entry.second != nullptr) {
            SDL_DestroyGPURenderState(entry.second);
        }
    }
}

} // namespace

namespace detail {

//! @details A renderer has a registry once a GPURenderState has been created for it or has taken ownership of one of
//! its states.
//!
//! @param rendererState The renderer's state block
//! @return The registry, or nullptr if none is attached.
std::shared_ptr<GPURenderStateRegistry> findGPURenderStateRegistry(ObjectState &rendererState) noexcept {
    return std::static_pointer_cast<GPURenderStateRegistry>(rendererState.attached(&g_registryKey));
}

} // namespace detail

//! @details The state is not current until it is given to Renderer::setGPURenderState. Renderer::createGPURenderState
//! does the same.
//!
//! On failure (for example, when the renderer isn't a GPU renderer, or is empty), the GPURenderState is empty; call
//! SDL_GetError for the reason.
//!
//! @param renderer The GPU renderer that will use the state
//! @param info The description of the state: the fragment shader, created on the renderer's GPU device (see
//! Renderer::getGPUDevice), and the extra resources to bind. The arrays are copied.
GPURenderState::GPURenderState(Renderer const &renderer, SDL_GPURenderStateCreateInfo const &info) {
    track(renderer, SDL_CreateGPURenderState(renderer.get(), &info));
}

//! @details The GPURenderState destroys the state when it is destroyed, and becomes empty when the renderer is
//! destroyed, as if it had created the state.
//!
//! If the renderer is empty or has been destroyed, the GPURenderState is empty and the caller keeps the state; call
//! SDL_GetError for the reason. If it fails for another reason, the state is destroyed and the GPURenderState is
//! empty.
//!
//! @param renderer The renderer the state was created for
//! @param state The state to own, or nullptr. It must not be current.
//! @warning   Unless the renderer is empty or has been destroyed, do not call SDL_DestroyGPURenderState on the state
//!            afterward.
GPURenderState::GPURenderState(Renderer const &renderer, SDL_GPURenderState *state) noexcept { track(renderer, state); }

//! @details It destroys the state, if it holds one. If the state is current, it is cleared from the renderer first.
//! After the renderer has been destroyed, it does nothing.
GPURenderState::~GPURenderState() { destroy(); }

//! @details other is left empty. The state stays current if it was.
//! @param other The GPURenderState to move from
GPURenderState::GPURenderState(GPURenderState &&other) noexcept
    : rendererState_(std::move(other.rendererState_)), registry_(std::move(other.registry_)), state_(other.state_),
      token_(other.token_) {
    other.rendererState_.reset();
    other.registry_.reset();
    other.state_ = nullptr;
    other.token_ = 0;
}

//! @details The state held before, if any, is destroyed as by reset(), and other is left empty. Moving a
//! GPURenderState to itself keeps its state.
//!
//! @param other The GPURenderState to move from
//! @return This GPURenderState.
GPURenderState &GPURenderState::operator=(GPURenderState &&other) noexcept {
    if (this != &other) {
        GPURenderState moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @details The GPURenderState keeps ownership of the state, so do not call SDL_DestroyGPURenderState on the pointer.
//! @return The state, or nullptr if the GPURenderState is empty.
SDL_GPURenderState *GPURenderState::get() const noexcept {
    if (state_ != nullptr && rendererState_ != nullptr && rendererState_->alive() && registry_ != nullptr &&
        registry_->live.count(token_) != 0) {
        return state_;
    }
    return nullptr;
}

//! @details The GPURenderState becomes empty and no longer destroys the state; the caller must destroy it with
//! SDL_DestroyGPURenderState. If the state is current, it stays current.
//!
//! @return The state, or nullptr if the GPURenderState was empty.
//! @warning   Destroy the state before the renderer is destroyed. If it is current, clear it from the renderer first
//!            (SDL_SetGPURenderState with nullptr).
SDL_GPURenderState *GPURenderState::release() noexcept {
    SDL_GPURenderState *result = get();
    if (result != nullptr) {
        registry_->live.erase(token_);
        if (registry_->current == token_) {
            // The state stays set on the renderer; the caller clears and destroys it.
            registry_->current = 0;
        }
    }
    rendererState_.reset();
    registry_.reset();
    state_ = nullptr;
    token_ = 0;
    return result;
}

//! @details If the state is current, it is cleared from the renderer first. After the renderer has been destroyed, it
//! only makes the GPURenderState empty.
//! @see SDL_DestroyGPURenderState
void GPURenderState::reset() noexcept { destroy(); }

//! @details The state held before is destroyed, as by reset(), once the new one is owned. Giving the state that the
//! GPURenderState already holds does nothing. Otherwise it behaves as the constructor that takes a state: if the
//! renderer is empty or has been destroyed, the GPURenderState becomes empty and the caller keeps the state.
//!
//! @param renderer The renderer the state was created for
//! @param state The state to own, or nullptr. It must not be current.
//! @warning   Unless the renderer is empty or has been destroyed, do not call SDL_DestroyGPURenderState on the state
//!            afterward.
void GPURenderState::reset(Renderer const &renderer, SDL_GPURenderState *state) noexcept {
    if (state != nullptr && state == get()) {
        return;
    }
    // The new state is tracked before the old one is destroyed.
    GPURenderState adopted(renderer, state);
    swap(adopted);
}

//! @details The states stay with their renderers, and a current state stays current.
//! @param other The GPURenderState to exchange with
void GPURenderState::swap(GPURenderState &other) noexcept {
    rendererState_.swap(other.rendererState_);
    registry_.swap(other.registry_);
    std::swap(state_, other.state_);
    std::swap(token_, other.token_);
}

void GPURenderState::track(Renderer const &renderer, SDL_GPURenderState *state) noexcept {
    if (state == nullptr) {
        return;
    }
    SDL_Renderer *raw = renderer.get();
    if (raw == nullptr) {
        // The caller keeps the state.
        SDL_InvalidParamError("renderer");
        return;
    }
    std::shared_ptr<detail::ObjectState> block = detail::getObjectState(SDL_GetRendererProperties(raw));
    std::shared_ptr<detail::GPURenderStateRegistry> registry;
    if (block != nullptr) {
        registry = getOrCreateRegistry(*block, raw);
    }
    if (block == nullptr || registry == nullptr) {
        SDL_DestroyGPURenderState(state);
        return;
    }
    std::uint64_t const token = ++registry->lastToken;
    try {
        registry->live.emplace(token, state);
    } catch (std::bad_alloc const &) {
        SDL_OutOfMemory();
        SDL_DestroyGPURenderState(state);
        return;
    }
    if (registry->stepId == 0) {
        try {
            registry->stepId = block->addPreDestroyStep([registry]() { destroyLiveStates(*registry); });
        } catch (std::bad_alloc const &) {
            registry->stepId = 0;
        }
        if (registry->stepId == 0) {
            registry->live.erase(token);
            SDL_OutOfMemory();
            SDL_DestroyGPURenderState(state);
            return;
        }
    }
    rendererState_ = block;
    registry_ = registry;
    state_ = state;
    token_ = token;
}

// A state that is no longer live (its renderer was destroyed, or it was released) is only dropped: destroying it
// would read its freed renderer.
void GPURenderState::destroy() noexcept {
    if (SDL_GPURenderState *state = get()) {
        if (registry_->current == token_) {
            SDL_SetGPURenderState(registry_->renderer, nullptr);
            registry_->current = 0;
        }
        registry_->live.erase(token_);
        SDL_DestroyGPURenderState(state);
    }
    rendererState_.reset();
    registry_.reset();
    state_ = nullptr;
    token_ = 0;
}

} // namespace Sdlx
