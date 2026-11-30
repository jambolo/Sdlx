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

Haptic Haptic::fromID(SDL_HapticID id) noexcept
{
    return borrow(SDL_GetHapticFromID(id));
}

Haptic::~Haptic()
{
    close();
}

Haptic::Haptic(Haptic &&other) noexcept
    : haptic_(std::exchange(other.haptic_, nullptr)), session_(std::exchange(other.session_, 0)),
      owns_(std::exchange(other.owns_, false)), hold_(std::move(other.hold_)), state_(std::move(other.state_)),
      joystick_(std::move(other.joystick_))
{
}

SDL_Haptic *Haptic::get() const noexcept
{
    return haptic_ != nullptr && detail::isCurrentSession(session_) ? haptic_ : nullptr;
}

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

void Haptic::reset(SDL_Haptic *haptic) noexcept
{
    Haptic adopted(haptic);
    adopted.swap(*this);
}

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

std::vector<SDL_HapticID> Haptic::getAll() noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetHaptics(&count), count);
}

std::string Haptic::getNameForID(SDL_HapticID id) noexcept
{
    return toString(SDL_GetHapticNameForID(id));
}

bool Haptic::isMouseHaptic() noexcept
{
    return SDL_IsMouseHaptic();
}

bool Haptic::isJoystickHaptic(Joystick const &joystick) noexcept
{
    return SDL_IsJoystickHaptic(joystick.get());
}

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

bool Haptic::isEffectSupported(SDL_HapticEffect const &effect) const noexcept
{
    SDL_Haptic *raw = get();
    if (raw == nullptr)
    {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_HapticEffectSupported(raw, &effect);
}

bool Haptic::setGain(int gain) noexcept
{
    SDL_Haptic *raw = get();
    if (raw == nullptr)
    {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_SetHapticGain(raw, gain);
}

bool Haptic::setAutocenter(int autocenter) noexcept
{
    SDL_Haptic *raw = get();
    if (raw == nullptr)
    {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_SetHapticAutocenter(raw, autocenter);
}

bool Haptic::pause() noexcept
{
    SDL_Haptic *raw = get();
    if (raw == nullptr)
    {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_PauseHaptic(raw);
}

bool Haptic::resume() noexcept
{
    SDL_Haptic *raw = get();
    if (raw == nullptr)
    {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_ResumeHaptic(raw);
}

bool Haptic::stopEffects() noexcept
{
    SDL_Haptic *raw = get();
    if (raw == nullptr)
    {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_StopHapticEffects(raw);
}

bool Haptic::isRumbleSupported() const noexcept
{
    SDL_Haptic *raw = get();
    if (raw == nullptr)
    {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_HapticRumbleSupported(raw);
}

bool Haptic::initRumble() noexcept
{
    SDL_Haptic *raw = get();
    if (raw == nullptr)
    {
        return SDL_InvalidParamError("haptic");
    }
    return SDL_InitHapticRumble(raw);
}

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
