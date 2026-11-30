#include "Haptic.h"

#include "HapticState.h"

#include <new>
#include <utility>

namespace Sdlx
{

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

HapticEffect::~HapticEffect()
{
    reset();
}

HapticEffect::HapticEffect(HapticEffect &&other) noexcept
    : state_(std::move(other.state_)), id_(std::exchange(other.id_, -1)), type_(std::exchange(other.type_, 0))
{
}

HapticEffect &HapticEffect::operator=(HapticEffect &&other) noexcept
{
    HapticEffect moved(std::move(other));
    swap(moved);
    return *this;
}

SDL_HapticEffectID HapticEffect::get() const noexcept
{
    return id_ >= 0 && state_ && state_->live() != nullptr ? id_ : -1;
}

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

void HapticEffect::swap(HapticEffect &other) noexcept
{
    std::swap(state_, other.state_);
    std::swap(id_, other.id_);
    std::swap(type_, other.type_);
}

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

bool HapticEffect::run(Uint32 iterations) noexcept
{
    if (get() < 0)
    {
        return SDL_SetError("Haptic: Invalid effect identifier.");
    }
    return SDL_RunHapticEffect(state_->live(), id_, iterations);
}

bool HapticEffect::stop() noexcept
{
    if (get() < 0)
    {
        return SDL_SetError("Haptic: Invalid effect identifier.");
    }
    return SDL_StopHapticEffect(state_->live(), id_);
}

bool HapticEffect::getStatus() const noexcept
{
    if (get() < 0)
    {
        return SDL_SetError("Haptic: Invalid effect identifier.");
    }
    return SDL_GetHapticEffectStatus(state_->live(), id_);
}

} // namespace Sdlx
