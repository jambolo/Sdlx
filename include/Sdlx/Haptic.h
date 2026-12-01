// Haptic (force feedback) devices and their effects.

#pragma once

#include "Joystick.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace Sdlx
{

namespace detail
{
struct HapticState;
struct SubsystemHoldState;
} // namespace detail

class HapticEffect;

//! A move-only owner of one SDL open reference to a haptic device (SDL_Haptic), or a borrowed handle to a haptic
//! someone else keeps open.
//!
//! An owner holds the haptic subsystem for as long as it owns the reference. After SDL_Quit a Haptic reads as empty
//! and makes no SDL call. SDL counts the opens of one device, so two owners share one SDL_Haptic. Sdlx refuses an
//! empty handle itself, with "Parameter 'haptic' is invalid", because SDL checks the handle only with CHECK_PARAM.
//! Failures return 0, -1, false, an empty string or an empty Haptic, with the reason in SDL_GetError.
//!
//! @warning Not synchronized: a Haptic and its effects are used from one thread at a time.
class Haptic
{
  public:
    //! Makes an empty Haptic.
    Haptic() noexcept = default;

    //! Adopts one open reference to a haptic (from SDL_OpenHaptic): this object closes it.
    explicit Haptic(SDL_Haptic *haptic) noexcept;

    //! Opens a haptic device (wraps SDL_OpenHaptic).
    [[nodiscard]] static Haptic open(SDL_HapticID id) noexcept;

    //! Opens the haptic device of the mouse (wraps SDL_OpenHapticFromMouse).
    [[nodiscard]] static Haptic openFromMouse() noexcept;

    //! Opens the haptic device of a joystick (wraps SDL_OpenHapticFromJoystick).
    [[nodiscard]] static Haptic openFromJoystick(Joystick const &joystick) noexcept;

    //! Wraps a haptic without owning it.
    [[nodiscard]] static Haptic borrow(SDL_Haptic *haptic) noexcept;

    //! Gets a borrowed handle to an open haptic by instance ID (wraps SDL_GetHapticFromID).
    [[nodiscard]] static Haptic fromID(SDL_HapticID id) noexcept;

    //! Closes the haptic reference if this object owns it and SDL has not closed it.
    ~Haptic();

    //! Not allowed: the reference has one owner.
    Haptic(Haptic const &) = delete;

    //! Not allowed: the reference has one owner.
    Haptic &operator=(Haptic const &) = delete;

    //! Takes the haptic of another Haptic, which is left empty.
    Haptic(Haptic &&other) noexcept;

    //! Closes the owned reference (wraps SDL_CloseHaptic) and takes the haptic of another Haptic.
    //!
    //! @param	other	The Haptic to take from; it is left empty.
    //! @return This object.
    Haptic &operator=(Haptic &&other) noexcept
    {
        Haptic moved(std::move(other));
        swap(moved);
        return *this;
    }

    //! Gets the haptic.
    SDL_Haptic *get() const noexcept;

    //! Tells whether this object owns an open reference.
    //!
    //! @return true for an owner of a live haptic.
    bool owns() const noexcept
    {
        return owns_ && get() != nullptr;
    }

    //! Tells whether there is a haptic.
    //!
    //! @return true if get() is not nullptr.
    explicit operator bool() const noexcept
    {
        return get() != nullptr;
    }

    //! Gives up the haptic without closing it, and drops the subsystem hold.
    SDL_Haptic *release() noexcept;

    //! Closes the owned reference and adopts another, like the constructor (wraps SDL_CloseHaptic).
    void reset(SDL_Haptic *haptic = nullptr) noexcept;

    //! Exchanges the haptics and ownership with another Haptic.
    void swap(Haptic &other) noexcept;

    //! Exchanges two Haptics.
    //!
    //! @param	a	The first Haptic.
    //! @param	b	The second Haptic.
    friend void swap(Haptic &a, Haptic &b) noexcept
    {
        a.swap(b);
    }

    //! Gets the IDs of the attached haptic devices (wraps SDL_GetHaptics).
    static std::vector<SDL_HapticID> getAll() noexcept;

    //! Gets the name of a haptic device by ID (wraps SDL_GetHapticNameForID).
    static std::string getNameForID(SDL_HapticID id) noexcept;

    //! Tells whether the mouse is a haptic device (wraps SDL_IsMouseHaptic).
    static bool isMouseHaptic() noexcept;

    //! Tells whether a joystick is a haptic device (wraps SDL_IsJoystickHaptic).
    static bool isJoystickHaptic(Joystick const &joystick) noexcept;

    //! Gets the instance ID (wraps SDL_GetHapticID).
    SDL_HapticID getID() const noexcept;

    //! Gets the name (wraps SDL_GetHapticName).
    std::string getName() const noexcept;

    //! Gets the supported features (wraps SDL_GetHapticFeatures).
    Uint32 getFeatures() const noexcept;

    //! Gets the number of effects the device can store (wraps SDL_GetMaxHapticEffects).
    int getMaxEffects() const noexcept;

    //! Gets the number of effects the device can play at once (wraps SDL_GetMaxHapticEffectsPlaying).
    int getMaxEffectsPlaying() const noexcept;

    //! Gets the number of haptic axes (wraps SDL_GetNumHapticAxes).
    int getNumAxes() const noexcept;

    //! Tells whether the device supports an effect (wraps SDL_HapticEffectSupported).
    bool isEffectSupported(SDL_HapticEffect const &effect) const noexcept;

    //! Sets the global gain (wraps SDL_SetHapticGain).
    bool setGain(int gain) noexcept;

    //! Sets the autocenter strength (wraps SDL_SetHapticAutocenter).
    bool setAutocenter(int autocenter) noexcept;

    //! Pauses the device (wraps SDL_PauseHaptic).
    bool pause() noexcept;

    //! Resumes the device (wraps SDL_ResumeHaptic).
    bool resume() noexcept;

    //! Stops every running effect (wraps SDL_StopHapticEffects).
    bool stopEffects() noexcept;

    //! Tells whether the device supports simple rumble (wraps SDL_HapticRumbleSupported).
    bool isRumbleSupported() const noexcept;

    //! Initializes simple rumble (wraps SDL_InitHapticRumble).
    bool initRumble() noexcept;

    //! Plays simple rumble (wraps SDL_PlayHapticRumble).
    bool playRumble(float strength, Uint32 lengthMs) noexcept;

    //! Stops simple rumble (wraps SDL_StopHapticRumble).
    bool stopRumble() noexcept;

  private:
    // Destroys the tracked effects, closes the haptic if this object owns it and it is alive, then drops the joystick
    // reference and the hold, in that order.
    void close() noexcept;

    friend class HapticEffect;

    // An owner takes the hold before it opens the device and records the session, so after SDL_Quit get() returns
    // nullptr and no SDL call is made.
    SDL_Haptic *haptic_ = nullptr;                     // The haptic, or nullptr.
    std::uint64_t session_ = 0;                        // The session the haptic was recorded in.
    bool owns_ = false;                                // Whether this object closes the reference.
    std::shared_ptr<detail::SubsystemHoldState> hold_; // Keeps the haptic subsystem up for an owner.
    std::shared_ptr<detail::HapticState> state_;       // Shared with the effects, for an owner.
    Joystick joystick_;                                // The reference to the joystick of openFromJoystick.
};

//! A move-only owner of one haptic effect slot (SDL_HapticEffectID).
//!
//! It is tracked by the owning Haptic it was made from, and follows that Haptic across moves. Closing that Haptic
//! destroys its tracked effects first, and every such HapticEffect reads as empty; after SDL_Quit it reads as empty
//! and makes no SDL call. Two owning Haptics of one device share one SDL haptic, but each destroys only its own
//! effects.
//!
//! There is no adopting constructor and no borrow: a raw slot ID carries neither its haptic nor its type.
//! Operations on an empty effect fail with "Haptic: Invalid effect identifier.". update refuses a different effect
//! type with "Haptic: Updating effect type is illegal.".
//!
//! @warning Not synchronized: a Haptic and its effects are used from one thread at a time.
class HapticEffect
{
  public:
    //! Makes an empty effect.
    HapticEffect() noexcept = default;

    //! Creates an effect on a haptic (wraps SDL_CreateHapticEffect).
    HapticEffect(Haptic const &haptic, SDL_HapticEffect const &effect) noexcept;

    //! Destroys the effect slot if it is still ours and the haptic is open.
    ~HapticEffect();

    //! Not allowed: the slot has one owner.
    HapticEffect(HapticEffect const &) = delete;

    //! Not allowed: the slot has one owner.
    HapticEffect &operator=(HapticEffect const &) = delete;

    //! Takes the slot of another effect, which is left empty.
    HapticEffect(HapticEffect &&other) noexcept;

    //! Destroys the owned slot (wraps SDL_DestroyHapticEffect), then takes the slot of another effect, which is left
    //! empty.
    HapticEffect &operator=(HapticEffect &&other) noexcept;

    //! Gets the slot ID.
    SDL_HapticEffectID get() const noexcept;

    //! Tells whether there is an effect.
    //!
    //! @return true if get() is not negative.
    explicit operator bool() const noexcept
    {
        return get() >= 0;
    }

    //! Gets a borrowed handle to the haptic of this effect.
    Haptic getHaptic() const noexcept;

    //! Destroys the effect slot and leaves this object empty (wraps SDL_DestroyHapticEffect).
    void reset() noexcept;

    //! Gives up the slot without destroying it.
    SDL_HapticEffectID release() noexcept;

    //! Exchanges the effects with another one.
    void swap(HapticEffect &other) noexcept;

    //! Exchanges two effects.
    //!
    //! @param	a	The first effect.
    //! @param	b	The second effect.
    friend void swap(HapticEffect &a, HapticEffect &b) noexcept
    {
        a.swap(b);
    }

    //! Updates the effect (wraps SDL_UpdateHapticEffect).
    bool update(SDL_HapticEffect const &data) noexcept;

    //! Runs the effect (wraps SDL_RunHapticEffect).
    bool run(Uint32 iterations = 1) noexcept;

    //! Stops the effect (wraps SDL_StopHapticEffect).
    bool stop() noexcept;

    //! Tells whether the effect is playing (wraps SDL_GetHapticEffectStatus).
    bool getStatus() const noexcept;

  private:
    std::shared_ptr<detail::HapticState> state_; // The state of the Haptic that made the effect.
    SDL_HapticEffectID id_ = -1;                 // The slot, or -1.
    SDL_HapticEffectType type_ = 0;              // The type of the effect.
};

} // namespace Sdlx
