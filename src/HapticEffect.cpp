#include "Haptic.h"

#include "HapticState.h"

#include <cstdint>
#include <new>
#include <utility>

namespace Sdlx {

//! @details The effect is stored on the device, ready to run, and belongs to the Haptic: it becomes empty when the
//! Haptic closes its reference. The description is copied, so it need not outlive the call. Use
//! Haptic::isEffectSupported to test the description first.
//!
//! On failure, the HapticEffect is empty; call SDL_GetError for the reason. Creating an effect fails when the Haptic
//! is empty or borrowed, when the device doesn't support the effect, or when the device can store no more effects.
//!
//! @param haptic The owning Haptic of the device
//! @param effect The description of the effect
HapticEffect::HapticEffect(Haptic const &haptic, SDL_HapticEffect const &effect) noexcept {
    SDL_Haptic *raw = haptic.get();
    if (raw == nullptr) {
        SDL_InvalidParamError("haptic");
        return;
    }
    if (!haptic.owns_ || !haptic.state_) {
        SDL_SetError("The haptic effect needs an owned, open haptic device");
        return;
    }
    SDL_HapticEffectID id = SDL_CreateHapticEffect(raw, &effect);
    if (id < 0) {
        return;
    }
    try {
        haptic.state_->track(id);
    } catch (std::bad_alloc const &) {
        SDL_DestroyHapticEffect(raw, id);
        SDL_OutOfMemory();
        return;
    }
    state_ = haptic.state_;
    id_ = id;
    type_ = effect.type;
}

//! @details The effect is removed from the device, unless the HapticEffect is empty.
HapticEffect::~HapticEffect() { reset(); }

//! @details The new HapticEffect takes over the effect of other, and other is left empty.
//!
//! @param other The HapticEffect to move from
HapticEffect::HapticEffect(HapticEffect &&other) noexcept
    : state_(std::move(other.state_)), id_(std::exchange(other.id_, -1)), type_(std::exchange(other.type_, 0)) {}

//! @details This HapticEffect destroys the effect it held, if any, then takes over the effect of other. other is left
//! empty.
//!
//! @param other The HapticEffect to move from
//! @return This HapticEffect.
HapticEffect &HapticEffect::operator=(HapticEffect &&other) noexcept {
    HapticEffect moved(std::move(other));
    swap(moved);
    return *this;
}

//! @details Use the ID with SDL functions that HapticEffect doesn't provide, together with the haptic device from
//! getHaptic.
//!
//! @return The ID of the effect, or -1 if the HapticEffect is empty.
//! @note   Do not call SDL_DestroyHapticEffect on the returned ID.
SDL_HapticEffectID HapticEffect::get() const noexcept {
    return id_ >= 0 && state_ && state_->live() != nullptr ? id_ : -1;
}

//! @details The result is a borrowed Haptic, as from Haptic::borrow: it never closes the device.
//!
//! @return The haptic device, or an empty Haptic if the HapticEffect is empty.
Haptic HapticEffect::getHaptic() const noexcept { return get() >= 0 ? Haptic::borrow(state_->live()) : Haptic(); }

//! @details The effect is removed from the device and the HapticEffect is left empty. An empty HapticEffect stays
//! empty.
void HapticEffect::reset() noexcept {
    if (get() >= 0) {
        SDL_Haptic *raw = state_->live();
        state_->untrack(id_);
        SDL_DestroyHapticEffect(raw, id_);
    }
    state_.reset();
    id_ = -1;
    type_ = 0;
}

//! @details The HapticEffect is left empty, and the effect stays on the device: the caller destroys it with
//! SDL_DestroyHapticEffect, or it is destroyed when the device is closed.
//!
//! @return The ID of the effect, or -1 if the HapticEffect is empty.
SDL_HapticEffectID HapticEffect::release() noexcept {
    SDL_HapticEffectID id = get();
    if (id >= 0) {
        state_->untrack(id);
    }
    state_.reset();
    id_ = -1;
    type_ = 0;
    return id;
}

//! @details Each HapticEffect takes over the effect of the other. No effect is destroyed.
//!
//! @param other The HapticEffect to exchange with
void HapticEffect::swap(HapticEffect &other) noexcept {
    std::swap(state_, other.state_);
    std::swap(id_, other.id_);
    std::swap(type_, other.type_);
}

//! @details The effect can be updated while it plays, but changing its direction then may make it start again from
//! the beginning.
//!
//! @param data The new description of the effect; its type must be the type the effect was created with
//! @return true on success, false on failure, for example if the type differs; call SDL_GetError for the reason.
bool HapticEffect::update(SDL_HapticEffect const &data) noexcept {
    if (get() < 0) {
        return SDL_SetError("Haptic: Invalid effect identifier.");
    }
    if (data.type != type_) {
        return SDL_SetError("Haptic: Updating effect type is illegal.");
    }
    return SDL_UpdateHapticEffect(state_->live(), id_, &data);
}

//! @details Each iteration plays the effect once, with its attack and fade. To make one iteration last until stop is
//! called, set the length of the effect to SDL_HAPTIC_INFINITY instead.
//!
//! @param iterations The number of times to play the effect; REPEAT_FOREVER repeats it until stop is called
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool HapticEffect::run(std::uint32_t iterations) noexcept {
    if (get() < 0) {
        return SDL_SetError("Haptic: Invalid effect identifier.");
    }
    return SDL_RunHapticEffect(state_->live(), id_, iterations);
}

//! @details The effect stays on the device, and can be run again.
//!
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool HapticEffect::stop() noexcept {
    if (get() < 0) {
        return SDL_SetError("Haptic: Invalid effect identifier.");
    }
    return SDL_StopHapticEffect(state_->live(), id_);
}

//! @details The device must support Haptic::Features::STATUS (see Haptic::getFeatures).
//!
//! @return true while the effect is playing; false when it is not, with SDL_GetError empty; false on failure, with
//!         the reason in SDL_GetError.
bool HapticEffect::getStatus() const noexcept {
    if (get() < 0) {
        return SDL_SetError("Haptic: Invalid effect identifier.");
    }
    return SDL_GetHapticEffectStatus(state_->live(), id_);
}

} // namespace Sdlx
