// Haptic (force feedback) devices and their effects.

#pragma once

#include "Enums.h"
#include "Joystick.h"

#include <SDL3/SDL.h>

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace Sdlx {

namespace detail {
struct HapticState;
struct SubsystemHoldState;
} // namespace detail

class HapticEffect;

//! An open haptic device, which plays force-feedback effects.
//!
//! A haptic device makes a joystick, a controller or the mouse push back or vibrate. Get the instance IDs of the
//! haptic devices with getAll and open one with open, or open the haptic device of a Joystick (openFromJoystick) or of
//! the mouse (openFromMouse). getFeatures tells what the device can do. Play a simple rumble with initRumble and
//! playRumble, or create effects described by an SDL_HapticEffect with HapticEffect and run them.
//!
//! A Haptic is move-only. An owning Haptic (from open, openFromMouse, openFromJoystick or the adopting constructor)
//! holds one reference to the device and closes it when it is destroyed. Opening a device that is already open gives
//! another reference to the same device, which is closed with its last reference. An owning Haptic keeps the haptic
//! subsystem initialized while it exists. A borrowed Haptic (from borrow, fromID or HapticEffect::getHaptic) refers to
//! a device that something else keeps open, and never closes it.
//!
//! The effects made from an owning Haptic belong to it. When it closes its reference (when it is destroyed, reset or
//! assigned to), it destroys its effects first, and they become empty. Moving the Haptic doesn't affect them.
//!
//! A default-constructed or moved-from Haptic is empty: get returns nullptr and its functions fail. After SDL_Quit,
//! every Haptic is empty. A borrowed Haptic does not become empty when its device is closed: its functions then fail,
//! unless a new device has been opened at the same address, so use a borrowed Haptic only while its device is open.
//!
//! Functions report failure with false, 0, -1 or an empty string; call SDL_GetError for the reason.
//!
//! get returns the SDL_Haptic, for SDL functions that Haptic doesn't provide.
//!
//! @warning    Use a Haptic and its effects on one thread at a time.
//! @warning    Do not call SDL_CloseHaptic on the pointer that get returns.
//! @see SDL_Haptic
class Haptic {
  public:
    //! A set of haptic effects and features.
    //!
    //! @see SDL_GetHapticFeatures
    enum class Features : std::uint32_t {
        //! Constant force effects.
        CONSTANT = SDL_HAPTIC_CONSTANT,
        //! Sine wave periodic effects.
        SINE = SDL_HAPTIC_SINE,
        //! Square wave periodic effects.
        SQUARE = SDL_HAPTIC_SQUARE,
        //! Triangle wave periodic effects.
        TRIANGLE = SDL_HAPTIC_TRIANGLE,
        //! Rising sawtooth wave periodic effects.
        SAWTOOTH_UP = SDL_HAPTIC_SAWTOOTHUP,
        //! Falling sawtooth wave periodic effects.
        SAWTOOTH_DOWN = SDL_HAPTIC_SAWTOOTHDOWN,
        //! Ramp effects.
        RAMP = SDL_HAPTIC_RAMP,
        //! Spring effects, based on the axis position.
        SPRING = SDL_HAPTIC_SPRING,
        //! Damper effects, based on the axis velocity.
        DAMPER = SDL_HAPTIC_DAMPER,
        //! Inertia effects, based on the axis acceleration.
        INERTIA = SDL_HAPTIC_INERTIA,
        //! Friction effects, based on the axis movement.
        FRICTION = SDL_HAPTIC_FRICTION,
        //! Left/right motor effects.
        LEFT_RIGHT = SDL_HAPTIC_LEFTRIGHT,
        //! Reserved for future use.
        RESERVED_1 = SDL_HAPTIC_RESERVED1,
        //! Reserved for future use.
        RESERVED_2 = SDL_HAPTIC_RESERVED2,
        //! Reserved for future use.
        RESERVED_3 = SDL_HAPTIC_RESERVED3,
        //! Custom effects.
        CUSTOM = SDL_HAPTIC_CUSTOM,
        //! The gain can be set.
        GAIN = SDL_HAPTIC_GAIN,
        //! Autocenter can be set.
        AUTOCENTER = SDL_HAPTIC_AUTOCENTER,
        //! The status of effects can be queried.
        STATUS = SDL_HAPTIC_STATUS,
        //! The device can be paused and resumed.
        PAUSE = SDL_HAPTIC_PAUSE,
    };

    Haptic() noexcept = default;

    //! Takes ownership of an open haptic device.
    explicit Haptic(SDL_Haptic *haptic) noexcept;

    //! Opens a haptic device.
    //!
    //! @see SDL_OpenHaptic
    [[nodiscard]] static Haptic open(SDL_HapticID id) noexcept;

    //! Opens the haptic device of the mouse.
    //!
    //! @see SDL_OpenHapticFromMouse
    [[nodiscard]] static Haptic openFromMouse() noexcept;

    //! Opens the haptic device of a joystick.
    //!
    //! @see SDL_OpenHapticFromJoystick
    [[nodiscard]] static Haptic openFromJoystick(Joystick const &joystick) noexcept;

    //! Makes a Haptic that refers to a haptic device without owning it.
    [[nodiscard]] static Haptic borrow(SDL_Haptic *haptic) noexcept;

    //! Finds an open haptic device by its instance ID.
    //!
    //! @see SDL_GetHapticFromID
    [[nodiscard]] static Haptic fromID(SDL_HapticID id) noexcept;

    //! Destroys the Haptic.
    //!
    //! @see SDL_DestroyHapticEffect, SDL_CloseHaptic
    ~Haptic();

    Haptic(Haptic const &) = delete;

    //! Not allowed: a Haptic is move-only.
    Haptic &operator=(Haptic const &) = delete;

    //! Moves a Haptic.
    Haptic(Haptic &&other) noexcept;

    //! Move-assigns a Haptic.
    //!
    //! This Haptic closes the reference it owned, if any, and destroys the effects made from it. Then it takes over the
    //! device of other, owned or borrowed as it was, together with the effects made from other. other is left empty.
    //!
    //! @param other The Haptic to move from
    //! @return This Haptic.
    //! @see SDL_DestroyHapticEffect, SDL_CloseHaptic
    Haptic &operator=(Haptic &&other) noexcept {
        Haptic moved(std::move(other));
        swap(moved);
        return *this;
    }

    //! Returns the haptic device.
    SDL_Haptic *get() const noexcept;

    //! Tests whether the Haptic owns a reference to its device.
    //!
    //! An owning Haptic closes its reference when it is destroyed, and HapticEffects can be made only from an owning
    //! Haptic. A borrowed Haptic never closes the device.
    //!
    //! @return true if the Haptic owns a reference to a device, false if it is empty or borrowed.
    bool owns() const noexcept { return owns_ && get() != nullptr; }

    //! Tests whether the Haptic refers to a haptic device.
    //!
    //! A Haptic is empty if it was default-constructed, moved from, reset or released, or after SDL_Quit.
    //!
    //! @return true if get returns a device.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Gives up the haptic device without closing it, and returns it.
    SDL_Haptic *release() noexcept;

    //! Replaces the haptic device with another, or with none.
    //!
    //! @see SDL_DestroyHapticEffect, SDL_CloseHaptic
    void reset(SDL_Haptic *haptic = nullptr) noexcept;

    //! Exchanges the contents of two Haptics.
    void swap(Haptic &other) noexcept;

    //! Exchanges the contents of two Haptics.
    //!
    //! Each Haptic takes over the device of the other, owned or borrowed as it was, together with its effects. No
    //! device is closed and no effect is destroyed.
    //!
    //! @param a,b The Haptics to exchange
    friend void swap(Haptic &a, Haptic &b) noexcept { a.swap(b); }

    //! Returns the instance IDs of the haptic devices.
    //!
    //! @see SDL_GetHaptics
    static std::vector<SDL_HapticID> getAll() noexcept;

    //! Returns the name of a haptic device, by instance ID.
    //!
    //! @see SDL_GetHapticNameForID
    static std::string getNameForID(SDL_HapticID id) noexcept;

    //! Tests whether the mouse has a haptic device.
    //!
    //! @see SDL_IsMouseHaptic
    static bool isMouseHaptic() noexcept;

    //! Tests whether a joystick has a haptic device.
    //!
    //! @see SDL_IsJoystickHaptic
    static bool isJoystickHaptic(Joystick const &joystick) noexcept;

    //! Returns the instance ID of the haptic device.
    //!
    //! @see SDL_GetHapticID
    SDL_HapticID getID() const noexcept;

    //! Returns the name of the haptic device.
    //!
    //! @see SDL_GetHapticName
    std::string getName() const noexcept;

    //! Returns the features the haptic device supports.
    //!
    //! @see SDL_GetHapticFeatures
    Features getFeatures() const noexcept;

    //! Returns the number of effects the haptic device can store.
    //!
    //! @see SDL_GetMaxHapticEffects
    int getMaxEffects() const noexcept;

    //! Returns the number of effects the haptic device can play at once.
    //!
    //! @see SDL_GetMaxHapticEffectsPlaying
    int getMaxEffectsPlaying() const noexcept;

    //! Returns the number of axes of the haptic device.
    //!
    //! @see SDL_GetNumHapticAxes
    int getNumAxes() const noexcept;

    //! Tests whether the haptic device supports an effect.
    //!
    //! @see SDL_HapticEffectSupported
    bool isEffectSupported(SDL_HapticEffect const &effect) const noexcept;

    //! Sets the overall strength of the effects.
    //!
    //! @see SDL_SetHapticGain
    bool setGain(int gain) noexcept;

    //! Sets the strength of the autocenter.
    //!
    //! @see SDL_SetHapticAutocenter
    bool setAutocenter(int autocenter) noexcept;

    //! Pauses the haptic device.
    //!
    //! @see SDL_PauseHaptic
    bool pause() noexcept;

    //! Resumes the haptic device after pause.
    //!
    //! @see SDL_ResumeHaptic
    bool resume() noexcept;

    //! Stops every effect that is playing.
    //!
    //! @see SDL_StopHapticEffects
    bool stopEffects() noexcept;

    //! Tests whether the haptic device can play a simple rumble.
    //!
    //! @see SDL_HapticRumbleSupported
    bool isRumbleSupported() const noexcept;

    //! Prepares the haptic device for simple rumble.
    //!
    //! @see SDL_InitHapticRumble
    bool initRumble() noexcept;

    //! Plays a simple rumble.
    //!
    //! @see SDL_PlayHapticRumble
    bool playRumble(float strength, std::chrono::milliseconds length) noexcept;

    //! Stops a simple rumble.
    //!
    //! @see SDL_StopHapticRumble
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

//! Lets Haptic::Features values be combined with the bitwise operators.
template <> struct IsBitmask<Haptic::Features> : std::true_type {};

//! A force-feedback effect stored on a haptic device.
//!
//! An effect is described by an SDL_HapticEffect: its type (such as SDL_HAPTIC_SINE or SDL_HAPTIC_CONSTANT), length,
//! strength and envelope. Create one from an owning Haptic, then run and stop it as often as needed, and change it with
//! update. The device stores a limited number of effects (Haptic::getMaxEffects).
//!
//! An effect belongs to the Haptic it was made from. When that Haptic closes its reference (when it is destroyed,
//! reset or assigned to), it destroys its effects first, and every HapticEffect made from it becomes empty: get returns
//! -1 and its functions fail. The Haptic may be moved; its effects stay valid. Two owning Haptics of one device share
//! the device, but each destroys only its own effects.
//!
//! @code{.cpp}
//! Haptic haptic = Haptic::open(id);
//! SDL_HapticEffect desc{};
//! desc.type = SDL_HAPTIC_SINE;
//! desc.periodic.period = 100;
//! desc.periodic.magnitude = 20000;
//! desc.periodic.length = 1000;
//! HapticEffect effect(haptic, desc);
//! effect.run();
//! haptic.reset(); // destroys the effect too: effect is now empty
//! @endcode
//!
//! A HapticEffect is move-only, and destroys its effect when it is destroyed. A default-constructed or moved-from
//! HapticEffect is empty, and so is every HapticEffect after SDL_Quit. There is no way to take over an effect ID made
//! with SDL_CreateHapticEffect.
//!
//! Functions report failure with false or -1; call SDL_GetError for the reason.
//!
//! @warning    Use a Haptic and its effects on one thread at a time.
//! @see SDL_HapticEffectID
class HapticEffect {
  public:
    //! The number of iterations with which run repeats the effect until stop is called.
    //!
    //! @see SDL_HAPTIC_INFINITY
    static constexpr std::uint32_t REPEAT_FOREVER = SDL_HAPTIC_INFINITY;

    HapticEffect() noexcept = default;

    //! Creates an effect on a haptic device.
    //!
    //! @see SDL_CreateHapticEffect
    HapticEffect(Haptic const &haptic, SDL_HapticEffect const &effect) noexcept;

    //! Destroys the HapticEffect.
    //!
    //! @see SDL_DestroyHapticEffect
    ~HapticEffect();

    HapticEffect(HapticEffect const &) = delete;

    //! Not allowed: a HapticEffect is move-only.
    HapticEffect &operator=(HapticEffect const &) = delete;

    //! Moves a HapticEffect.
    HapticEffect(HapticEffect &&other) noexcept;

    //! Move-assigns a HapticEffect.
    //!
    //! @see SDL_DestroyHapticEffect
    HapticEffect &operator=(HapticEffect &&other) noexcept;

    //! Returns the ID of the effect.
    SDL_HapticEffectID get() const noexcept;

    //! Tests whether the HapticEffect holds an effect.
    //!
    //! A HapticEffect is empty if it was default-constructed, moved from, reset or released, if its Haptic has closed
    //! its reference or been released, or after SDL_Quit.
    //!
    //! @return true if get returns an effect ID.
    explicit operator bool() const noexcept { return get() >= 0; }

    //! Returns the haptic device of the effect.
    Haptic getHaptic() const noexcept;

    //! Destroys the effect.
    //!
    //! @see SDL_DestroyHapticEffect
    void reset() noexcept;

    //! Gives up the effect without destroying it, and returns its ID.
    SDL_HapticEffectID release() noexcept;

    //! Exchanges the contents of two HapticEffects.
    void swap(HapticEffect &other) noexcept;

    //! Exchanges the contents of two HapticEffects.
    //!
    //! Each HapticEffect takes over the effect of the other. No effect is destroyed.
    //!
    //! @param a,b The HapticEffects to exchange
    friend void swap(HapticEffect &a, HapticEffect &b) noexcept { a.swap(b); }

    //! Changes the description of the effect.
    //!
    //! @see SDL_UpdateHapticEffect
    bool update(SDL_HapticEffect const &data) noexcept;

    //! Plays the effect.
    //!
    //! @see SDL_RunHapticEffect
    bool run(std::uint32_t iterations = 1) noexcept;

    //! Stops the effect.
    //!
    //! @see SDL_StopHapticEffect
    bool stop() noexcept;

    //! Tests whether the effect is playing.
    //!
    //! @see SDL_GetHapticEffectStatus
    bool getStatus() const noexcept;

  private:
    std::shared_ptr<detail::HapticState> state_; // The state of the Haptic that made the effect.
    SDL_HapticEffectID id_ = -1;                 // The slot, or -1.
    SDL_HapticEffectType type_ = 0;              // The type of the effect.
};

} // namespace Sdlx
