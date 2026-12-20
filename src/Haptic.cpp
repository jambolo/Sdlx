#include "Haptic.h"

#include "Durations.h"
#include "ErrorSaver.h"
#include "HapticState.h"
#include "Lifetime.h"
#include "Take.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <new>
#include <utility>

namespace Sdlx {

namespace {

std::string toString(char const *text) { return text != nullptr ? std::string(text) : std::string(); }

// Makes the shared state; reports SDL_OutOfMemory and returns null if memory runs out.
std::shared_ptr<detail::HapticState> makeState() noexcept {
    try {
        return std::make_shared<detail::HapticState>();
    } catch (std::bad_alloc const &) {
        SDL_OutOfMemory();
        return nullptr;
    }
}

} // namespace

//! @details The Haptic takes over one reference to the device, as SDL_OpenHaptic returns it, and closes that
//! reference when it is destroyed. It keeps the haptic subsystem initialized while it owns the reference. With
//! nullptr, the Haptic is empty.
//!
//! On failure, for example when the haptic subsystem cannot be initialized or memory runs out, the reference is closed
//! and the Haptic is empty; call SDL_GetError for the reason.
//!
//! @param haptic The haptic device, or nullptr for an empty Haptic
//! @warning   Never give a reference that another Haptic already owns; it would be closed twice.
//! @warning   For a device from SDL_OpenHapticFromJoystick, the Haptic does not keep the joystick open. Keep it open
//!            until the Haptic is destroyed, or use openFromJoystick instead.
Haptic::Haptic(SDL_Haptic *haptic) noexcept {
    if (haptic == nullptr) {
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_HAPTIC);
    std::uint64_t const session = hold ? detail::currentSession() : 0;
    std::shared_ptr<detail::HapticState> state;
    if (hold && session != 0) {
        state = makeState();
    }
    if (state == nullptr) {
        ErrorSaver const saver;
        SDL_CloseHaptic(haptic); // Before the hold is dropped
        hold.reset();
        return;
    }
    state->haptic = haptic;
    state->session = session;
    haptic_ = haptic;
    session_ = session;
    owns_ = true;
    hold_ = std::move(hold);
    state_ = std::move(state);
}

//! @details The haptic subsystem is initialized if it isn't already, and stays initialized while the result exists.
//! If the device is already open, the result refers to the same device with another reference of its own. A device
//! that is opened starts with its gain at maximum and autocenter off.
//!
//! @param id The instance ID of the device, as getAll returns it
//! @return The open device, or an empty Haptic on failure, for example when the device is not found; call
//!         SDL_GetError for the reason.
Haptic Haptic::open(SDL_HapticID id) noexcept {
    detail::SubsystemHold hold(SDL_INIT_HAPTIC);
    if (!hold) {
        return Haptic();
    }
    std::uint64_t const session = detail::currentSession();
    if (session == 0) {
        return Haptic();
    }
    std::shared_ptr<detail::HapticState> state = makeState();
    if (state == nullptr) {
        return Haptic();
    }
    SDL_Haptic *raw = SDL_OpenHaptic(id);
    if (raw == nullptr) {
        ErrorSaver const saver;
        hold.reset();
        return Haptic();
    }
    state->haptic = raw;
    state->session = session;
    Haptic result;
    result.haptic_ = raw;
    result.session_ = session;
    result.owns_ = true;
    result.hold_ = std::move(hold);
    result.state_ = std::move(state);
    return result;
}

//! @details As with open, the haptic subsystem stays initialized while the result exists. isMouseHaptic tells whether
//! the mouse has a haptic device.
//!
//! @return The open device, or an empty Haptic on failure; call SDL_GetError for the reason.
//! @warning   With SDL 3.4.20, this usually fails or opens the wrong device even when the mouse is haptic.
Haptic Haptic::openFromMouse() noexcept {
    detail::SubsystemHold hold(SDL_INIT_HAPTIC);
    if (!hold) {
        return Haptic();
    }
    std::uint64_t const session = detail::currentSession();
    if (session == 0) {
        return Haptic();
    }
    std::shared_ptr<detail::HapticState> state = makeState();
    if (state == nullptr) {
        return Haptic();
    }
    SDL_Haptic *raw = SDL_OpenHapticFromMouse();
    if (raw == nullptr) {
        ErrorSaver const saver;
        hold.reset();
        return Haptic();
    }
    state->haptic = raw;
    state->session = session;
    Haptic result;
    result.haptic_ = raw;
    result.session_ = session;
    result.owns_ = true;
    result.hold_ = std::move(hold);
    result.state_ = std::move(state);
    return result;
}

//! @details The haptic device of a joystick needs the joystick to stay open, so the result opens and keeps a reference
//! of its own to the joystick. The Joystick given may then be destroyed:
//!
//! @code{.cpp}
//! Joystick stick = Joystick::open(id);
//! if (Haptic::isJoystickHaptic(stick)) {
//!     Haptic haptic = Haptic::openFromJoystick(stick);
//!     stick.reset(); // the joystick stays open for haptic
//!     haptic.initRumble();
//!     haptic.playRumble(0.5f, std::chrono::milliseconds(250));
//! }
//! @endcode
//!
//! As with open, the haptic subsystem stays initialized while the result exists. A joystick that is a gamepad is
//! normally not haptic; rumble it with Joystick::rumble or Gamepad::rumble instead.
//!
//! @param joystick The joystick; it must not be empty
//! @return The open device, or an empty Haptic on failure, for example when the joystick is not haptic; call
//!         SDL_GetError for the reason.
//! @warning   Destroy the result before SDL_Quit. SDL_Quit closes the joysticks before the haptic devices, and on some
//!            systems (DirectInput on Windows) the haptic device uses its joystick's device.
Haptic Haptic::openFromJoystick(Joystick const &joystick) noexcept {
    if (joystick.get() == nullptr) {
        SDL_InvalidParamError("joystick");
        return Haptic();
    }
    detail::SubsystemHold hold(SDL_INIT_HAPTIC);
    if (!hold) {
        return Haptic();
    }
    std::uint64_t const session = detail::currentSession();
    if (session == 0) {
        return Haptic();
    }
    Joystick own = Joystick::open(joystick.getID());
    if (!own) {
        ErrorSaver const saver;
        hold.reset();
        return Haptic();
    }
    std::shared_ptr<detail::HapticState> state = makeState();
    if (state == nullptr) {
        ErrorSaver const saver;
        own.reset();
        hold.reset();
        return Haptic();
    }
    SDL_Haptic *raw = SDL_OpenHapticFromJoystick(own.get());
    if (raw == nullptr) {
        ErrorSaver const saver;
        own.reset();
        hold.reset();
        return Haptic();
    }
    state->haptic = raw;
    state->session = session;
    Haptic result;
    result.haptic_ = raw;
    result.session_ = session;
    result.owns_ = true;
    result.hold_ = std::move(hold);
    result.state_ = std::move(state);
    result.joystick_ = std::move(own);
    return result;
}

//! @details Use it to call Haptic functions on a device that something else keeps open. The result never closes the
//! device and does not keep the haptic subsystem initialized. No HapticEffect can be made from it. It becomes empty
//! after SDL_Quit.
//!
//! @param haptic The haptic device, or nullptr for an empty Haptic
//! @return The borrowed Haptic, or an empty Haptic on failure.
//! @warning   The result does not become empty when the device is closed. Its functions then fail, unless a new
//!            device has been opened at the same address, in which case they act on that one.
Haptic Haptic::borrow(SDL_Haptic *haptic) noexcept {
    Haptic result;
    if (haptic == nullptr) {
        return result;
    }
    std::uint64_t const session = detail::currentSession();
    if (session == 0) {
        return result;
    }
    result.haptic_ = haptic;
    result.session_ = session;
    return result;
}

//! @details The result is borrowed, as from borrow: it never closes the device, and no HapticEffect can be made from
//! it.
//!
//! @param id The instance ID of the device
//! @return The borrowed Haptic, or an empty Haptic if no open device has that ID.
//! @warning   The result does not become empty when the device is closed.
Haptic Haptic::fromID(SDL_HapticID id) noexcept { return borrow(SDL_GetHapticFromID(id)); }

//! @details An owning Haptic destroys the effects made from it, then closes its reference; the device itself is closed
//! with its last reference. A borrowed Haptic closes nothing.
Haptic::~Haptic() { close(); }

//! @details The new Haptic takes over the device of other, owned or borrowed as it was, together with the effects made
//! from other, which stay valid. other is left empty.
//!
//! @param other The Haptic to move from
Haptic::Haptic(Haptic &&other) noexcept
    : haptic_(std::exchange(other.haptic_, nullptr)), session_(std::exchange(other.session_, 0)),
      owns_(std::exchange(other.owns_, false)), hold_(std::move(other.hold_)), state_(std::move(other.state_)),
      joystick_(std::move(other.joystick_)) {}

//! @details Use the pointer with SDL functions that Haptic doesn't provide. It is nullptr for an empty Haptic (see
//! operator bool).
//!
//! @return The haptic device, or nullptr if the Haptic is empty.
//! @note   Do not call SDL_CloseHaptic on the returned pointer.
SDL_Haptic *Haptic::get() const noexcept {
    return haptic_ != nullptr && detail::isCurrentSession(session_) ? haptic_ : nullptr;
}

//! @details The Haptic is left empty. If it owned a reference, the caller becomes responsible for closing it with
//! SDL_CloseHaptic. The effects made from the Haptic become empty, but stay on the device until it is closed.
//!
//! @return The haptic device, or nullptr if the Haptic is empty.
//! @warning   The Haptic no longer keeps the haptic subsystem initialized. If nothing else does, the subsystem quits
//!            at once and closes the device, so keep a Subsystem or another owning Haptic.
//! @warning   For a device from openFromJoystick, the joystick is no longer kept open.
SDL_Haptic *Haptic::release() noexcept {
    SDL_Haptic *raw = get();
    if (state_) {
        state_->close();
    }
    joystick_.reset();
    hold_.reset();
    haptic_ = nullptr;
    session_ = 0;
    owns_ = false;
    state_.reset();
    return raw;
}

//! @details The Haptic destroys the effects made from it and closes the reference it owned, if any, and then takes
//! over the new one, as the constructor that takes an SDL_Haptic does. If the Haptic already owns the given device,
//! nothing changes. With nullptr, the Haptic is left empty.
//!
//! @param haptic The new haptic device, as SDL_OpenHaptic returns it, or nullptr to become empty
//! @warning   Don't give the device this Haptic owns with a new reference of its own (from SDL_OpenHaptic); that
//!            reference is never closed.
void Haptic::reset(SDL_Haptic *haptic) noexcept {
    // Adopting first and closing the old reference would release this Haptic's only reference to the same pointer.
    if (haptic != nullptr && owns_ && haptic == get()) {
        return;
    }
    Haptic adopted(haptic);
    adopted.swap(*this);
}

//! @details Each Haptic takes over the device of the other, owned or borrowed as it was, together with its effects. No
//! device is closed and no effect is destroyed.
//!
//! @param other The Haptic to exchange with
void Haptic::swap(Haptic &other) noexcept {
    std::swap(haptic_, other.haptic_);
    std::swap(session_, other.session_);
    std::swap(owns_, other.owns_);
    hold_.swap(other.hold_);
    state_.swap(other.state_);
    joystick_.swap(other.joystick_);
}

void Haptic::close() noexcept {
    SDL_Haptic *raw = nullptr;
    if (owns_ && state_ && (raw = state_->live()) != nullptr) {
        for (SDL_HapticEffectID id : state_->close()) {
            SDL_DestroyHapticEffect(raw, id);
        }
        SDL_CloseHaptic(raw);
    } else if (state_) {
        state_->close();
    }
    joystick_.reset();
    hold_.reset();
    haptic_ = nullptr;
    session_ = 0;
    owns_ = false;
    state_.reset();
}

//! @details The haptic subsystem must be initialized. An instance ID names a device while it stays connected.
//!
//! @return The instance IDs, or an empty vector if there is none or on failure.
std::vector<SDL_HapticID> Haptic::getAll() noexcept {
    int count = 0;
    return detail::takeArray(SDL_GetHaptics(&count), count);
}

//! @details The haptic subsystem must be initialized; the device need not be open.
//!
//! @param id The instance ID of the device
//! @return The name, or an empty string on failure.
std::string Haptic::getNameForID(SDL_HapticID id) noexcept { return toString(SDL_GetHapticNameForID(id)); }

//! @details If it does, openFromMouse opens it. The haptic subsystem must be initialized.
//!
//! @return true if the mouse has a haptic device.
bool Haptic::isMouseHaptic() noexcept { return SDL_IsMouseHaptic(); }

//! @details If it does, openFromJoystick opens it. A joystick that is a gamepad is normally not haptic; rumble it with
//! Joystick::rumble or Gamepad::rumble instead. The haptic subsystem must be initialized.
//!
//! @param joystick The joystick; an empty one gives false
//! @return true if the joystick has a haptic device.
bool Haptic::isJoystickHaptic(Joystick const &joystick) noexcept { return SDL_IsJoystickHaptic(joystick.get()); }

//! @details The instance ID names the device while it stays connected, in getAll, open and fromID.
//!
//! @return The instance ID, or 0 on failure.
SDL_HapticID Haptic::getID() const noexcept {
    SDL_Haptic *raw = get();
    if (raw == nullptr) {
        SDL_InvalidParamError("haptic");
        return 0;
    }
    return SDL_GetHapticID(raw);
}

//! @details The name depends on the system and the device.
//!
//! @return The name, or an empty string on failure.
std::string Haptic::getName() const noexcept {
    SDL_Haptic *raw = get();
    if (raw == nullptr) {
        SDL_InvalidParamError("haptic");
        return std::string();
    }
    return toString(SDL_GetHapticName(raw));
}

//! @details The features are the effect types the device can play (such as Haptic::Features::SINE) and the settings it
//! supports (such as Haptic::Features::GAIN, Haptic::Features::PAUSE and Haptic::Features::STATUS).
//!
//! @return The features, or no features on failure.
Haptic::Features Haptic::getFeatures() const noexcept {
    SDL_Haptic *raw = get();
    if (raw == nullptr) {
        SDL_InvalidParamError("haptic");
        return Features{};
    }
    return static_cast<Haptic::Features>(SDL_GetHapticFeatures(raw));
}

//! @details On some systems this is only an estimate, so check that creating each HapticEffect succeeds.
//!
//! @return The number of effects, or -1 on failure.
int Haptic::getMaxEffects() const noexcept {
    SDL_Haptic *raw = get();
    if (raw == nullptr) {
        SDL_InvalidParamError("haptic");
        return -1;
    }
    return SDL_GetMaxHapticEffects(raw);
}

//! @details Some systems can't tell, but a value is always returned for an open device.
//!
//! @return The number of effects, or -1 on failure.
int Haptic::getMaxEffectsPlaying() const noexcept {
    SDL_Haptic *raw = get();
    if (raw == nullptr) {
        SDL_InvalidParamError("haptic");
        return -1;
    }
    return SDL_GetMaxHapticEffectsPlaying(raw);
}

//! @details The axes are the directions in which the device can push, which an effect's direction refers to.
//!
//! @return The number of axes, or -1 on failure.
int Haptic::getNumAxes() const noexcept {
    SDL_Haptic *raw = get();
    if (raw == nullptr) {
        SDL_InvalidParamError("haptic");
        return -1;
    }
    return SDL_GetNumHapticAxes(raw);
}

//! @details Test an effect with this before creating it with HapticEffect.
//!
//! @param effect The description of the effect
//! @return true if the device supports the effect, false if it does not or on failure.
bool Haptic::isEffectSupported(SDL_HapticEffect const &effect) const noexcept {
    SDL_Haptic *raw = get();
    if (raw == nullptr) {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_HapticEffectSupported(raw, &effect);
}

//! @details The gain scales the strength of every effect. The device must support Haptic::Features::GAIN. If the
//! environment variable SDL_HAPTIC_GAIN_MAX is set, the gain is scaled to it.
//!
//! @param gain The gain, from 0 to 100
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Haptic::setGain(int gain) noexcept {
    SDL_Haptic *raw = get();
    if (raw == nullptr) {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_SetHapticGain(raw, gain);
}

//! @details Autocenter pulls the device back to its center. The device must support Haptic::Features::AUTOCENTER.
//!
//! @param autocenter The strength, from 0 to 100; 0 turns autocenter off
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Haptic::setAutocenter(int autocenter) noexcept {
    SDL_Haptic *raw = get();
    if (raw == nullptr) {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_SetHapticAutocenter(raw, autocenter);
}

//! @details The effects stop playing until resume is called. The device must support Haptic::Features::PAUSE.
//!
//! @return true on success, false on failure; call SDL_GetError for the reason.
//! @warning   Do not create, change or destroy effects while the device is paused.
bool Haptic::pause() noexcept {
    SDL_Haptic *raw = get();
    if (raw == nullptr) {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_PauseHaptic(raw);
}

//! @details It succeeds, and does nothing, when the device doesn't support Haptic::Features::PAUSE.
//!
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Haptic::resume() noexcept {
    SDL_Haptic *raw = get();
    if (raw == nullptr) {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_ResumeHaptic(raw);
}

//! @details The effects stay on the device, and can be run again.
//!
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Haptic::stopEffects() noexcept {
    SDL_Haptic *raw = get();
    if (raw == nullptr) {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_StopHapticEffects(raw);
}

//! @details Simple rumble (initRumble, playRumble) needs no HapticEffect.
//!
//! @return true if the device can play a simple rumble, false if it can't or on failure.
bool Haptic::isRumbleSupported() const noexcept {
    SDL_Haptic *raw = get();
    if (raw == nullptr) {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_HapticRumbleSupported(raw);
}

//! @details Call it once before playRumble.
//!
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Haptic::initRumble() noexcept {
    SDL_Haptic *raw = get();
    if (raw == nullptr) {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_InitHapticRumble(raw);
}

//! @details initRumble must have been called. A NaN strength fails, and so does a negative length.
//!
//! @param strength The strength, from 0 to 1
//! @param length The length, in whole milliseconds. A length too long to count in 32 bits of milliseconds (about 49.7
//!               days) makes the rumble play until stopRumble.
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Haptic::playRumble(float strength, std::chrono::milliseconds length) noexcept {
    SDL_Haptic *raw = get();
    if (raw == nullptr) {
        return SDL_InvalidParamError("haptic");
    }
    if (std::isnan(strength)) {
        return SDL_InvalidParamError("strength");
    }
    // The longest count is SDL_HAPTIC_INFINITY
    std::uint32_t lengthMs = 0;
    if (!detail::toMilliseconds(length, "length", lengthMs)) {
        return false;
    }
    return SDL_PlayHapticRumble(raw, strength, lengthMs);
}

//! @details It stops the rumble that playRumble started.
//!
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Haptic::stopRumble() noexcept {
    SDL_Haptic *raw = get();
    if (raw == nullptr) {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_StopHapticRumble(raw);
}

} // namespace Sdlx
