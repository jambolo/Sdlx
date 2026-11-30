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

//! A move-only owner of one SDL open reference to a haptic device, or a borrowed handle to a haptic someone else keeps
//! open. An owner holds the haptic subsystem (the hold is taken before the device is opened) and records the session,
//! so after SDL_Quit it reads as empty and makes no SDL call. SDL counts the opens of one device, so two owners share
//! one SDL_Haptic. Sdlx refuses an empty handle itself, with "Parameter 'haptic' is invalid", because SDL checks the
//! handle only with CHECK_PARAM. Failures return 0, -1, false, an empty string or an empty Haptic, with the reason in
//! SDL_GetError.
//!
//! @warning Not synchronized: a Haptic and its effects are used from one thread at a time.
class Haptic
{
  public:
    //! Makes an empty Haptic.
    Haptic() noexcept = default;

    //! Adopts one open reference to a haptic: this object closes it. It takes the haptic subsystem hold and records
    //! the session; if either fails (or memory runs out) the reference is closed and the Haptic is empty.
    //!
    //! @warning A haptic opened from a joystick does not keep that joystick open.
    //!
    //! @param	haptic	The haptic, or nullptr for an empty Haptic.
    explicit Haptic(SDL_Haptic *haptic) noexcept;

    //! Opens a haptic device. If the device is already open SDL returns the same haptic and counts another
    //! reference. If the subsystem cannot be initialized, the device is not found or SDL fails, the result is empty
    //! and the reason is in SDL_GetError.
    //!
    //! @param	id	The haptic instance ID.
    //! @return The haptic, or an empty Haptic on failure.
    [[nodiscard]] static Haptic open(SDL_HapticID id) noexcept;

    //! Opens the haptic device of the mouse.
    //!
    //! @warning SDL 3.4.20 passes the backend's device index to SDL_OpenHaptic as an instance ID, so when the mouse is
    //!          haptic this usually fails or opens the wrong device.
    //!
    //! @return The haptic, or an empty Haptic on failure.
    [[nodiscard]] static Haptic openFromMouse() noexcept;

    //! Opens the haptic device of a joystick. SDL takes no reference on the joystick, so the Haptic opens and keeps
    //! its own reference to it. An empty joystick fails with "Parameter 'joystick' is invalid".
    //!
    //! @warning SDL_Quit quits joysticks before haptics, so end such a Haptic before SDL_Quit (a Windows DirectInput
    //!          haptic uses its joystick's device).
    //!
    //! @param	joystick	The joystick.
    //! @return The haptic, or an empty Haptic on failure.
    [[nodiscard]] static Haptic openFromJoystick(Joystick const &joystick) noexcept;

    //! Wraps a haptic without owning it. It makes no SDL call besides reading the session.
    //!
    //! @warning A borrowed handle is not told when its owners close the haptic.
    //!
    //! @param	haptic	The haptic, or nullptr for an empty handle.
    //! @return A borrowed handle; empty if the session cannot be determined.
    [[nodiscard]] static Haptic borrow(SDL_Haptic *haptic) noexcept;

    //! Gets a borrowed handle to an open haptic by instance ID.
    //!
    //! @warning A borrowed handle is not told when its owners close the haptic.
    //!
    //! @param	id	The haptic instance ID.
    //! @return A borrowed handle; empty if the haptic is not open.
    [[nodiscard]] static Haptic fromID(SDL_HapticID id) noexcept;

    //! Closes the haptic reference if this object owns it and SDL has not closed it.
    ~Haptic();

    //! Not allowed: the reference has one owner.
    Haptic(Haptic const &) = delete;

    //! Not allowed: the reference has one owner.
    Haptic &operator=(Haptic const &) = delete;

    //! Takes the haptic of another Haptic, which is left empty.
    //!
    //! @param	other	The Haptic to take from.
    Haptic(Haptic &&other) noexcept;

    //! Closes the owned reference, then takes the haptic of another Haptic, which is left empty.
    //!
    //! @param	other	The Haptic to take from.
    //! @return This object.
    Haptic &operator=(Haptic &&other) noexcept
    {
        Haptic moved(std::move(other));
        swap(moved);
        return *this;
    }

    //! Gets the haptic.
    //!
    //! @return The haptic, or nullptr if empty or if the session changed.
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

    //! Gives up the haptic without closing it, and drops the subsystem hold. Effects made from this Haptic read as
    //! empty; their slots stay in SDL until SDL closes the haptic.
    //!
    //! @warning Releasing the last haptic hold quits the subsystem, which force-closes the released haptic. A released
    //!          haptic opened from a joystick no longer keeps its joystick open.
    //!
    //! @return The haptic, or nullptr if empty.
    SDL_Haptic *release() noexcept;

    //! Closes the owned reference and adopts another, like the constructor.
    //!
    //! @param	haptic	The new haptic, or nullptr to become empty.
    void reset(SDL_Haptic *haptic = nullptr) noexcept;

    //! Exchanges the haptics and ownership with another Haptic.
    //!
    //! @param	other	The Haptic to exchange with.
    void swap(Haptic &other) noexcept;

    //! Exchanges two Haptics.
    //!
    //! @param	a	The first Haptic.
    //! @param	b	The second Haptic.
    friend void swap(Haptic &a, Haptic &b) noexcept
    {
        a.swap(b);
    }

    //! Gets the IDs of the attached haptic devices. Needs the haptic subsystem initialized.
    //!
    //! @return The IDs; empty on failure.
    static std::vector<SDL_HapticID> getAll() noexcept;

    //! Gets the name of a haptic device by ID. Needs the haptic subsystem initialized.
    //!
    //! @param	id	The haptic instance ID.
    //! @return The name; empty on failure.
    static std::string getNameForID(SDL_HapticID id) noexcept;

    //! Tells whether the mouse is a haptic device. Needs the haptic subsystem initialized.
    //!
    //! @return true if the mouse is haptic.
    static bool isMouseHaptic() noexcept;

    //! Tells whether a joystick is a haptic device. Needs the haptic subsystem initialized.
    //!
    //! @param	joystick	The joystick; an empty one gives false.
    //! @return true if the joystick is haptic.
    static bool isJoystickHaptic(Joystick const &joystick) noexcept;

    //! Gets the instance ID.
    //!
    //! @return The ID, or 0 on failure.
    SDL_HapticID getID() const noexcept;

    //! Gets the name.
    //!
    //! @return The name; empty on failure.
    std::string getName() const noexcept;

    //! Gets the supported features.
    //!
    //! @return The SDL_HAPTIC_* bits, or 0 on failure.
    Uint32 getFeatures() const noexcept;

    //! Gets the number of effects the device can store.
    //!
    //! @return The count, or -1 on failure.
    int getMaxEffects() const noexcept;

    //! Gets the number of effects the device can play at once.
    //!
    //! @return The count, or -1 on failure.
    int getMaxEffectsPlaying() const noexcept;

    //! Gets the number of haptic axes.
    //!
    //! @return The count, or -1 on failure.
    int getNumAxes() const noexcept;

    //! Tells whether the device supports an effect.
    //!
    //! @param	effect	The effect.
    //! @return true if supported.
    bool isEffectSupported(SDL_HapticEffect const &effect) const noexcept;

    //! Sets the global gain.
    //!
    //! @param	gain	The gain, 0 to 100.
    //! @return true on success.
    bool setGain(int gain) noexcept;

    //! Sets the autocenter strength.
    //!
    //! @param	autocenter	The strength, 0 to 100; 0 disables it.
    //! @return true on success.
    bool setAutocenter(int autocenter) noexcept;

    //! Pauses the device.
    //!
    //! @return true on success.
    bool pause() noexcept;

    //! Resumes the device. It succeeds when the device has no pause feature.
    //!
    //! @return true on success.
    bool resume() noexcept;

    //! Stops every running effect.
    //!
    //! @return true on success.
    bool stopEffects() noexcept;

    //! Tells whether the device supports simple rumble.
    //!
    //! @return true if supported.
    bool isRumbleSupported() const noexcept;

    //! Initializes simple rumble.
    //!
    //! @return true on success.
    bool initRumble() noexcept;

    //! Plays simple rumble. A NaN strength fails with "Parameter 'strength' is invalid".
    //!
    //! @param	strength	The strength, 0 to 1.
    //! @param	lengthMs	The length in milliseconds.
    //! @return true on success.
    bool playRumble(float strength, Uint32 lengthMs) noexcept;

    //! Stops simple rumble.
    //!
    //! @return true on success.
    bool stopRumble() noexcept;

  private:
    //! Destroys the tracked effects, closes the haptic if this object owns it and it is alive, then drops the joystick
    //! reference and the hold, in that order.
    void close() noexcept;

    friend class HapticEffect;

    SDL_Haptic *haptic_ = nullptr;                     //!< The haptic, or nullptr.
    std::uint64_t session_ = 0;                        //!< The session the haptic was recorded in.
    bool owns_ = false;                                //!< Whether this object closes the reference.
    std::shared_ptr<detail::SubsystemHoldState> hold_; //!< Keeps the haptic subsystem up for an owner.
    std::shared_ptr<detail::HapticState> state_;       //!< Shared with the effects, for an owner.
    Joystick joystick_;                                //!< The reference to the joystick of openFromJoystick.
};

//! A move-only owner of one haptic effect slot. It is tracked by the owning Haptic it was made from (through shared
//! state, so it follows the Haptic across moves). Closing that Haptic destroys its tracked effects first, and every
//! such HapticEffect reads as empty; after SDL_Quit it reads as empty and makes no SDL call. Two owning Haptics of one
//! device share one SDL haptic, but each destroys only its own effects.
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

    //! Creates an effect on a haptic. An empty Haptic fails with "Parameter 'haptic' is invalid", and a Haptic that is
    //! borrowed or released fails with "The haptic effect needs an owned, open haptic device", both before any SDL
    //! call. Otherwise SDL_CreateHapticEffect runs (SDL copies the effect; it need not outlive the call). On failure
    //! the effect is empty and the reason is in SDL_GetError.
    //!
    //! @param	haptic	The owning Haptic.
    //! @param	effect	The effect description.
    HapticEffect(Haptic const &haptic, SDL_HapticEffect const &effect) noexcept;

    //! Destroys the effect slot if it is still ours and the haptic is open.
    ~HapticEffect();

    //! Not allowed: the slot has one owner.
    HapticEffect(HapticEffect const &) = delete;

    //! Not allowed: the slot has one owner.
    HapticEffect &operator=(HapticEffect const &) = delete;

    //! Takes the slot of another effect, which is left empty.
    //!
    //! @param	other	The effect to take from.
    HapticEffect(HapticEffect &&other) noexcept;

    //! Destroys the owned slot, then takes the slot of another effect, which is left empty.
    //!
    //! @param	other	The effect to take from.
    //! @return This object.
    HapticEffect &operator=(HapticEffect &&other) noexcept;

    //! Gets the slot ID.
    //!
    //! @return The slot ID, or -1 if empty or if the haptic was closed.
    SDL_HapticEffectID get() const noexcept;

    //! Tells whether there is an effect.
    //!
    //! @return true if get() is not negative.
    explicit operator bool() const noexcept
    {
        return get() >= 0;
    }

    //! Gets a borrowed handle to the haptic of this effect.
    //!
    //! @return A borrowed Haptic; empty if this effect is empty.
    Haptic getHaptic() const noexcept;

    //! Destroys the effect slot and leaves this object empty.
    void reset() noexcept;

    //! Gives up the slot without destroying it. The slot stays allocated: the caller destroys it with
    //! SDL_DestroyHapticEffect, or closing the haptic frees it.
    //!
    //! @return The slot ID, or -1 if empty.
    SDL_HapticEffectID release() noexcept;

    //! Exchanges the effects with another one.
    //!
    //! @param	other	The effect to exchange with.
    void swap(HapticEffect &other) noexcept;

    //! Exchanges two effects.
    //!
    //! @param	a	The first effect.
    //! @param	b	The second effect.
    friend void swap(HapticEffect &a, HapticEffect &b) noexcept
    {
        a.swap(b);
    }

    //! Updates the effect. The type must not change.
    //!
    //! @param	data	The new effect description.
    //! @return true on success.
    bool update(SDL_HapticEffect const &data) noexcept;

    //! Runs the effect.
    //!
    //! @param	iterations	The number of repeats; SDL_HAPTIC_INFINITY repeats forever.
    //! @return true on success.
    bool run(Uint32 iterations = 1) noexcept;

    //! Stops the effect.
    //!
    //! @return true on success.
    bool stop() noexcept;

    //! Tells whether the effect is playing.
    //!
    //! @return true while playing; false with an empty SDL_GetError when not playing, and false with an error
    //!         otherwise.
    bool getStatus() const noexcept;

  private:
    std::shared_ptr<detail::HapticState> state_; //!< The state of the Haptic that made the effect.
    SDL_HapticEffectID id_ = -1;                 //!< The slot, or -1.
    SDL_HapticEffectType type_ = 0;              //!< The type of the effect.
};

} // namespace Sdlx
