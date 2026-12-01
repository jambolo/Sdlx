// The bookkeeping a Haptic shares with its HapticEffects: whether the haptic is still open and which slots are theirs.

#pragma once

#include <SDL3/SDL.h>

#include "Lifetime.h"

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

namespace Sdlx::detail
{

//! The state one owning Haptic shares (through std::shared_ptr) with its HapticEffects. SDL reuses a destroyed effect
//! slot index at once, so an effect must know whether its haptic is still open and its slot still its own.
//!
//! It is not synchronized: a Haptic and its effects are used from one thread at a time.
struct HapticState
{
    SDL_Haptic *haptic = nullptr;            //!< The haptic; null once the owner closed or released it.
    std::uint64_t session = 0;               //!< The session the owner opened the haptic in.
    std::vector<SDL_HapticEffectID> effects; //!< Slots created through HapticEffect, not yet destroyed or released.

    //! Returns the haptic if it is still usable.
    //!
    //! @return The haptic, or nullptr if it was closed or released or the session changed.
    SDL_Haptic *live() const noexcept
    {
        return haptic != nullptr && isCurrentSession(session) ? haptic : nullptr;
    }

    //! Records a slot as owned by a HapticEffect.
    //!
    //! @param	id	The effect slot.
    //! @throws std::bad_alloc if memory runs out.
    void track(SDL_HapticEffectID id)
    {
        effects.push_back(id);
    }

    //! Forgets a slot.
    //!
    //! @param	id	The effect slot.
    //! @return true if the slot was tracked.
    bool untrack(SDL_HapticEffectID id) noexcept
    {
        auto const it = std::find(effects.begin(), effects.end(), id);
        if (it == effects.end())
        {
            return false;
        }
        effects.erase(it);
        return true;
    }

    //! Marks the haptic closed and hands over the tracked slots.
    //!
    //! @return The slots that were still tracked; the list is now empty.
    std::vector<SDL_HapticEffectID> close() noexcept
    {
        haptic = nullptr;
        return std::exchange(effects, {});
    }
};

} // namespace Sdlx::detail
