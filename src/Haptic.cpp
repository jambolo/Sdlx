#include "Haptic.h"

#include "ErrorSaver.h"
#include "HapticState.h"
#include "Lifetime.h"
#include "Take.h"

#include <cmath>
#include <new>
#include <utility>

namespace Sdlx
{

namespace
{

std::string toString(char const *text)
{
    return text != nullptr ? std::string(text) : std::string();
}

// Makes the shared state; reports SDL_OutOfMemory and returns null if memory runs out.
std::shared_ptr<detail::HapticState> makeState() noexcept
{
    try
    {
        return std::make_shared<detail::HapticState>();
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return nullptr;
    }
}

} // namespace

//! @details The haptic subsystem is held while the reference is owned. If that fails (or memory runs out) the
//! reference is closed and the Haptic is empty.
//! @param	haptic	The haptic, or nullptr for an empty Haptic.
//! @warning A haptic opened from a joystick does not keep that joystick open.
Haptic::Haptic(SDL_Haptic *haptic) noexcept
{
    if (haptic == nullptr)
    {
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_HAPTIC);
    std::uint64_t const session = hold ? detail::currentSession() : 0;
    std::shared_ptr<detail::HapticState> state;
    if (hold && session != 0)
    {
        state = makeState();
    }
    if (state == nullptr)
    {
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

//! @details If the device is already open the same haptic is returned and another reference is counted. If the
//! subsystem cannot be initialized, the device is not found or the open fails, the result is empty and the reason is in
//! SDL_GetError.
//! @param	id	The haptic instance ID.
//! @return The haptic, or an empty Haptic on failure.
Haptic Haptic::open(SDL_HapticID id) noexcept
{
    detail::SubsystemHold hold(SDL_INIT_HAPTIC);
    if (!hold)
    {
        return Haptic();
    }
    std::uint64_t const session = detail::currentSession();
    if (session == 0)
    {
        return Haptic();
    }
    std::shared_ptr<detail::HapticState> state = makeState();
    if (state == nullptr)
    {
        return Haptic();
    }
    SDL_Haptic *raw = SDL_OpenHaptic(id);
    if (raw == nullptr)
    {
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

//! @warning SDL 3.4.20 passes the backend's device index to SDL_OpenHaptic as an instance ID, so when the mouse is
//!          haptic this usually fails or opens the wrong device.
//! @return The haptic, or an empty Haptic on failure.
Haptic Haptic::openFromMouse() noexcept
{
    detail::SubsystemHold hold(SDL_INIT_HAPTIC);
    if (!hold)
    {
        return Haptic();
    }
    std::uint64_t const session = detail::currentSession();
    if (session == 0)
    {
        return Haptic();
    }
    std::shared_ptr<detail::HapticState> state = makeState();
    if (state == nullptr)
    {
        return Haptic();
    }
    SDL_Haptic *raw = SDL_OpenHapticFromMouse();
    if (raw == nullptr)
    {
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

//! @details A haptic does not keep its joystick open, so the Haptic opens and keeps its own reference to it. An empty
//! joystick fails with "Parameter 'joystick' is invalid".
//! @param	joystick	The joystick.
//! @return The haptic, or an empty Haptic on failure.
//! @warning SDL_Quit quits joysticks before haptics, so end such a Haptic before SDL_Quit (a Windows DirectInput
//!          haptic uses its joystick's device).
Haptic Haptic::openFromJoystick(Joystick const &joystick) noexcept
{
    if (joystick.get() == nullptr)
    {
        SDL_InvalidParamError("joystick");
        return Haptic();
    }
    detail::SubsystemHold hold(SDL_INIT_HAPTIC);
    if (!hold)
    {
        return Haptic();
    }
    std::uint64_t const session = detail::currentSession();
    if (session == 0)
    {
        return Haptic();
    }
    Joystick own = Joystick::open(joystick.getID());
    if (!own)
    {
        ErrorSaver const saver;
        hold.reset();
        return Haptic();
    }
    std::shared_ptr<detail::HapticState> state = makeState();
    if (state == nullptr)
    {
        ErrorSaver const saver;
        own.reset();
        hold.reset();
        return Haptic();
    }
    SDL_Haptic *raw = SDL_OpenHapticFromJoystick(own.get());
    if (raw == nullptr)
    {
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

//! @details The handle never closes the haptic and holds no subsystem. It reads as empty after SDL_Quit.
//! @param	haptic	The haptic, or nullptr for an empty handle.
//! @return A borrowed handle; empty if the session cannot be determined.
//! @warning A borrowed handle is not told when its owners close the haptic.
Haptic Haptic::borrow(SDL_Haptic *haptic) noexcept
{
    Haptic result;
    if (haptic == nullptr)
    {
        return result;
    }
    std::uint64_t const session = detail::currentSession();
    if (session == 0)
    {
        return result;
    }
    result.haptic_ = haptic;
    result.session_ = session;
    return result;
}

//! @param	id	The haptic instance ID.
//! @return A borrowed handle; empty if the haptic is not open.
//! @warning A borrowed handle is not told when its owners close the haptic.
Haptic Haptic::fromID(SDL_HapticID id) noexcept
{
    return borrow(SDL_GetHapticFromID(id));
}

//! @details Destroys the effects made from this Haptic, then closes the haptic.
//! @see SDL_DestroyHapticEffect, SDL_CloseHaptic
Haptic::~Haptic()
{
    close();
}

//! @param	other	The Haptic to take from.
Haptic::Haptic(Haptic &&other) noexcept
    : haptic_(std::exchange(other.haptic_, nullptr)), session_(std::exchange(other.session_, 0)),
      owns_(std::exchange(other.owns_, false)), hold_(std::move(other.hold_)), state_(std::move(other.state_)),
      joystick_(std::move(other.joystick_))
{
}

//! @return The haptic, or nullptr if empty or after SDL_Quit.
SDL_Haptic *Haptic::get() const noexcept
{
    return haptic_ != nullptr && detail::isCurrentSession(session_) ? haptic_ : nullptr;
}

//! @details Effects made from this Haptic read as empty; their slots stay allocated until the haptic is closed.
//! @return The haptic, or nullptr if empty.
//! @warning Releasing the last haptic hold quits the subsystem, which force-closes the released haptic. A released
//!          haptic opened from a joystick no longer keeps its joystick open.
SDL_Haptic *Haptic::release() noexcept
{
    SDL_Haptic *raw = get();
    if (state_)
    {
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

//! @details The effects made from this Haptic are destroyed with the old reference. Does nothing if this is an
//! owner of the haptic already.
//! @param	haptic	The new haptic, or nullptr to become empty.
//! @warning   Don't pass the haptic this Haptic owns with a reference of its own (from SDL_OpenHaptic); that
//!            reference is never closed.
void Haptic::reset(SDL_Haptic *haptic) noexcept
{
    // Adopting first and closing the old reference would release this Haptic's only reference to the same pointer.
    if (haptic != nullptr && owns_ && haptic == get())
    {
        return;
    }
    Haptic adopted(haptic);
    adopted.swap(*this);
}

//! @param	other	The Haptic to exchange with.
void Haptic::swap(Haptic &other) noexcept
{
    std::swap(haptic_, other.haptic_);
    std::swap(session_, other.session_);
    std::swap(owns_, other.owns_);
    hold_.swap(other.hold_);
    state_.swap(other.state_);
    joystick_.swap(other.joystick_);
}

void Haptic::close() noexcept
{
    SDL_Haptic *raw = nullptr;
    if (owns_ && state_ && (raw = state_->live()) != nullptr)
    {
        for (SDL_HapticEffectID id : state_->close())
        {
            SDL_DestroyHapticEffect(raw, id);
        }
        SDL_CloseHaptic(raw);
    }
    else if (state_)
    {
        state_->close();
    }
    joystick_.reset();
    hold_.reset();
    haptic_ = nullptr;
    session_ = 0;
    owns_ = false;
    state_.reset();
}

//! @details Needs the haptic subsystem initialized.
//! @return The IDs; empty on failure.
std::vector<SDL_HapticID> Haptic::getAll() noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetHaptics(&count), count);
}

//! @details Needs the haptic subsystem initialized.
//! @param	id	The haptic instance ID.
//! @return The name; empty on failure.
std::string Haptic::getNameForID(SDL_HapticID id) noexcept
{
    return toString(SDL_GetHapticNameForID(id));
}

//! @details Needs the haptic subsystem initialized.
//! @return true if the mouse is haptic.
bool Haptic::isMouseHaptic() noexcept
{
    return SDL_IsMouseHaptic();
}

//! @details Needs the haptic subsystem initialized.
//! @param	joystick	The joystick; an empty one gives false.
//! @return true if the joystick is haptic.
bool Haptic::isJoystickHaptic(Joystick const &joystick) noexcept
{
    return SDL_IsJoystickHaptic(joystick.get());
}

//! @return The ID, or 0 on failure.
SDL_HapticID Haptic::getID() const noexcept
{
    SDL_Haptic *raw = get();
    if (raw == nullptr)
    {
        SDL_InvalidParamError("haptic");
        return 0;
    }
    return SDL_GetHapticID(raw);
}

//! @return The name; empty on failure.
std::string Haptic::getName() const noexcept
{
    SDL_Haptic *raw = get();
    if (raw == nullptr)
    {
        SDL_InvalidParamError("haptic");
        return std::string();
    }
    return toString(SDL_GetHapticName(raw));
}

//! @return The SDL_HAPTIC_* bits, or 0 on failure.
Uint32 Haptic::getFeatures() const noexcept
{
    SDL_Haptic *raw = get();
    if (raw == nullptr)
    {
        SDL_InvalidParamError("haptic");
        return 0;
    }
    return SDL_GetHapticFeatures(raw);
}

//! @return The count, or -1 on failure.
int Haptic::getMaxEffects() const noexcept
{
    SDL_Haptic *raw = get();
    if (raw == nullptr)
    {
        SDL_InvalidParamError("haptic");
        return -1;
    }
    return SDL_GetMaxHapticEffects(raw);
}

//! @return The count, or -1 on failure.
int Haptic::getMaxEffectsPlaying() const noexcept
{
    SDL_Haptic *raw = get();
    if (raw == nullptr)
    {
        SDL_InvalidParamError("haptic");
        return -1;
    }
    return SDL_GetMaxHapticEffectsPlaying(raw);
}

//! @return The count, or -1 on failure.
int Haptic::getNumAxes() const noexcept
{
    SDL_Haptic *raw = get();
    if (raw == nullptr)
    {
        SDL_InvalidParamError("haptic");
        return -1;
    }
    return SDL_GetNumHapticAxes(raw);
}

//! @param	effect	The effect.
//! @return true if supported.
bool Haptic::isEffectSupported(SDL_HapticEffect const &effect) const noexcept
{
    SDL_Haptic *raw = get();
    if (raw == nullptr)
    {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_HapticEffectSupported(raw, &effect);
}

//! @param	gain	The gain, 0 to 100.
//! @return true on success.
bool Haptic::setGain(int gain) noexcept
{
    SDL_Haptic *raw = get();
    if (raw == nullptr)
    {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_SetHapticGain(raw, gain);
}

//! @param	autocenter	The strength, 0 to 100; 0 disables it.
//! @return true on success.
bool Haptic::setAutocenter(int autocenter) noexcept
{
    SDL_Haptic *raw = get();
    if (raw == nullptr)
    {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_SetHapticAutocenter(raw, autocenter);
}

//! @return true on success.
bool Haptic::pause() noexcept
{
    SDL_Haptic *raw = get();
    if (raw == nullptr)
    {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_PauseHaptic(raw);
}

//! @details It succeeds when the device has no pause feature.
//! @return true on success.
bool Haptic::resume() noexcept
{
    SDL_Haptic *raw = get();
    if (raw == nullptr)
    {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_ResumeHaptic(raw);
}

//! @return true on success.
bool Haptic::stopEffects() noexcept
{
    SDL_Haptic *raw = get();
    if (raw == nullptr)
    {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_StopHapticEffects(raw);
}

//! @return true if supported.
bool Haptic::isRumbleSupported() const noexcept
{
    SDL_Haptic *raw = get();
    if (raw == nullptr)
    {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_HapticRumbleSupported(raw);
}

//! @return true on success.
bool Haptic::initRumble() noexcept
{
    SDL_Haptic *raw = get();
    if (raw == nullptr)
    {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_InitHapticRumble(raw);
}

//! @details A NaN strength fails with "Parameter 'strength' is invalid".
//! @param	strength	The strength, 0 to 1.
//! @param	lengthMs	The length in milliseconds.
//! @return true on success.
bool Haptic::playRumble(float strength, Uint32 lengthMs) noexcept
{
    SDL_Haptic *raw = get();
    if (raw == nullptr)
    {
        return SDL_InvalidParamError("haptic");
    }
    if (std::isnan(strength))
    {
        return SDL_InvalidParamError("strength");
    }
    return SDL_PlayHapticRumble(raw, strength, lengthMs);
}

//! @return true on success.
bool Haptic::stopRumble() noexcept
{
    SDL_Haptic *raw = get();
    if (raw == nullptr)
    {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_StopHapticRumble(raw);
}

} // namespace Sdlx
