#include "Haptic.h"

#include "HapticState.h"

#include <new>
#include <utility>

namespace Sdlx
{

//! @details An empty Haptic (a released one included) fails with "Parameter 'haptic' is invalid", and a borrowed
//! Haptic fails with "The haptic effect needs an owned, open haptic device", both before any SDL call. SDL copies the
//! effect; it need not outlive the call. On failure the effect is empty and the reason is in SDL_GetError.
//! @param	haptic	The owning Haptic.
//! @param	effect	The effect description.
HapticEffect::HapticEffect(Haptic const &haptic, SDL_HapticEffect const &effect) noexcept
{
    SDL_Haptic *raw = haptic.get();
    if (raw == nullptr)
    {
        SDL_InvalidParamError("haptic");
        return;
    }
    if (!haptic.owns_ || !haptic.state_)
    {
        SDL_SetError("The haptic effect needs an owned, open haptic device");
        return;
    }
    SDL_HapticEffectID id = SDL_CreateHapticEffect(raw, &effect);
    if (id < 0)
    {
        return;
    }
    try
    {
        haptic.state_->track(id);
    }
    catch (std::bad_alloc const &)
    {
        SDL_DestroyHapticEffect(raw, id);
        SDL_OutOfMemory();
        return;
    }
    state_ = haptic.state_;
    id_ = id;
    type_ = effect.type;
}

//! @details Wraps SDL_DestroyHapticEffect.
HapticEffect::~HapticEffect()
{
    reset();
}

//! @param	other	The effect to take from.
HapticEffect::HapticEffect(HapticEffect &&other) noexcept
    : state_(std::move(other.state_)), id_(std::exchange(other.id_, -1)), type_(std::exchange(other.type_, 0))
{
}

//! @param	other	The effect to take from.
//! @return This object.
HapticEffect &HapticEffect::operator=(HapticEffect &&other) noexcept
{
    HapticEffect moved(std::move(other));
    swap(moved);
    return *this;
}

//! @return The slot ID, or -1 if empty or if the haptic was closed.
SDL_HapticEffectID HapticEffect::get() const noexcept
{
    return id_ >= 0 && state_ && state_->live() != nullptr ? id_ : -1;
}

//! @return A borrowed Haptic; empty if this effect is empty.
Haptic HapticEffect::getHaptic() const noexcept
{
    return get() >= 0 ? Haptic::borrow(state_->live()) : Haptic();
}

void HapticEffect::reset() noexcept
{
    if (get() >= 0)
    {
        SDL_Haptic *raw = state_->live();
        state_->untrack(id_);
        SDL_DestroyHapticEffect(raw, id_);
    }
    state_.reset();
    id_ = -1;
    type_ = 0;
}

//! @details The slot stays allocated: the caller destroys it with SDL_DestroyHapticEffect, or closing the haptic frees
//! it.
//! @return The slot ID, or -1 if empty.
SDL_HapticEffectID HapticEffect::release() noexcept
{
    SDL_HapticEffectID id = get();
    if (id >= 0)
    {
        state_->untrack(id);
    }
    state_.reset();
    id_ = -1;
    type_ = 0;
    return id;
}

//! @param	other	The effect to exchange with.
void HapticEffect::swap(HapticEffect &other) noexcept
{
    std::swap(state_, other.state_);
    std::swap(id_, other.id_);
    std::swap(type_, other.type_);
}

//! @details The type must not change.
//! @param	data	The new effect description.
//! @return true on success.
bool HapticEffect::update(SDL_HapticEffect const &data) noexcept
{
    if (get() < 0)
    {
        return SDL_SetError("Haptic: Invalid effect identifier.");
    }
    if (data.type != type_)
    {
        return SDL_SetError("Haptic: Updating effect type is illegal.");
    }
    return SDL_UpdateHapticEffect(state_->live(), id_, &data);
}

//! @param	iterations	The number of repeats; SDL_HAPTIC_INFINITY repeats forever.
//! @return true on success.
bool HapticEffect::run(Uint32 iterations) noexcept
{
    if (get() < 0)
    {
        return SDL_SetError("Haptic: Invalid effect identifier.");
    }
    return SDL_RunHapticEffect(state_->live(), id_, iterations);
}

//! @return true on success.
bool HapticEffect::stop() noexcept
{
    if (get() < 0)
    {
        return SDL_SetError("Haptic: Invalid effect identifier.");
    }
    return SDL_StopHapticEffect(state_->live(), id_);
}

//! @return true while playing; false with an empty SDL_GetError when not playing, and false with an error
//!         otherwise.
bool HapticEffect::getStatus() const noexcept
{
    if (get() < 0)
    {
        return SDL_SetError("Haptic: Invalid effect identifier.");
    }
    return SDL_GetHapticEffectStatus(state_->live(), id_);
}

} // namespace Sdlx
