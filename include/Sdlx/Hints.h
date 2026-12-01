// Static hint functions, a guard that sets a hint for a scope, and a hint-change callable registration.
#pragma once

#include <SDL3/SDL.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace Sdlx
{

//! A static-only class of hint functions.
//!
//! Hints live in the session: SDL_Quit erases every hint value, so afterwards a hint reads as unset (or as its
//! environment variable).
//!
//! @see SDL_hints.h
class Hints
{
  public:
    //! Not constructible: all members are static.
    Hints() = delete;

    //! Sets a hint with normal priority.
    //!
    //! @see SDL_SetHint
    static bool set(std::string const &name, std::string const &value) noexcept;

    //! Sets a hint with a priority.
    //!
    //! @see SDL_SetHintWithPriority
    static bool set(std::string const &name, std::string const &value, SDL_HintPriority priority) noexcept;

    //! Returns a copy of a hint's value.
    //!
    //! @see SDL_GetHint
    static std::optional<std::string> get(std::string const &name);

    //! Returns a hint as a boolean: false for "0" or "false" (any case), true for any other value.
    //!
    //! @see SDL_GetHintBoolean
    static bool getBoolean(std::string const &name, bool defaultValue) noexcept;

    //! Resets a hint to its default, the environment variable if any.
    //!
    //! @see SDL_ResetHint
    static bool reset(std::string const &name) noexcept;

    //! Resets every hint to its default.
    //!
    //! @see SDL_ResetHints
    static void resetAll() noexcept;
};

//! A guard that sets a hint and restores the previous value when it ends.
//!
//! The guard is empty if the set failed (an empty name, no session, or the hint holds a higher priority), and then
//! restores nothing. If SDL_Quit runs while it is alive, the hint has already been erased, so ending makes no SDL call.
//! Guards of one name nest when they end in reverse order of creation. Ending never changes SDL_GetError().
//!
//! Ending the guard sets the hint to its previous value, or resets the hint if it was unset.
//!
//! @warning    End guards in LIFO order: ending out of order restores stale values.
//! @warning    A hint's priority cannot be read, so after restoring a previous value the hint keeps this guard's
//!             priority.
//! @warning    A previous value that came from an environment variable is restored as a hint value.
//! @warning    Reading the previous value and setting the new one is not atomic across threads.
//! @see SDL_SetHintWithPriority, SDL_ResetHint
class ScopedHint
{
  public:
    //! Creates an empty ScopedHint.
    ScopedHint() noexcept = default;

    //! Sets a hint with normal priority.
    //!
    //! @see SDL_SetHint
    ScopedHint(std::string const &name, std::string const &value) noexcept;

    //! Sets a hint with a priority.
    //!
    //! @see SDL_SetHintWithPriority
    ScopedHint(std::string const &name, std::string const &value, SDL_HintPriority priority) noexcept;

    //! A ScopedHint cannot be copied.
    ScopedHint(ScopedHint const &) = delete;

    //! A ScopedHint cannot be copied.
    ScopedHint &operator=(ScopedHint const &) = delete;

    //! Takes the hint from another ScopedHint, which becomes empty.
    ScopedHint(ScopedHint &&other) noexcept;

    //! Ends this guard, then takes the hint from another ScopedHint, which becomes empty.
    ScopedHint &operator=(ScopedHint &&other) noexcept;

    //! Ends the guard, if any.
    ~ScopedHint();

    //! Returns true if the guard is active and its session is still the current one.
    explicit operator bool() const noexcept;

    //! Ends the guard now, restoring the previous value.
    void reset() noexcept;

  private:
    std::string name_;                            // The hint name.
    std::optional<std::string> previous_;         // The value the hint had before, if it was set.
    SDL_HintPriority priority_ = SDL_HINT_NORMAL; // The priority this guard set.
    std::uint64_t session_ = 0;                   // The session the hint was set in.
    bool active_ = false;                         // True while the guard holds a hint to restore.
};

//! A registration of a callable that is called when a hint changes.
//!
//! The callable runs once inside the constructor, with the current value as both old and new value, and afterwards with
//! (name, oldValue, newValue) whenever the hint's value changes (including a reset). Values are nullptr when the hint
//! is unset and valid only during the call. The callable runs on the thread that changes the hint, with the hint lock
//! held. A callable that throws terminates the program. If SDL_Quit runs while the registration is alive, the
//! registration is dropped: it reads false, the callable is never called again, and ending it is harmless.
//!
//! @warning    The callable may reset its own HintCallback but must not end another HintCallback of the same hint
//!             during a call.
//! @warning    The callable must not wait for another thread that changes hints.
//! @see SDL_AddHintCallback, SDL_RemoveHintCallback, SDL_HintCallback
class HintCallback
{
  public:
    //! The type of the callable: (name, oldValue, newValue); the values are nullptr when the hint is unset.
    using Function = std::function<void(char const *name, char const *oldValue, char const *newValue)>;

    //! Creates an empty HintCallback.
    HintCallback() noexcept;

    //! Registers a callable for a hint.
    //!
    //! @see SDL_AddHintCallback
    HintCallback(std::string name, Function function) noexcept;

    //! A HintCallback cannot be copied.
    HintCallback(HintCallback const &) = delete;

    //! A HintCallback cannot be copied.
    HintCallback &operator=(HintCallback const &) = delete;

    //! Takes the registration from another HintCallback, which becomes empty.
    HintCallback(HintCallback &&other) noexcept;

    //! Ends this registration, then takes the registration from another HintCallback, which becomes empty.
    HintCallback &operator=(HintCallback &&other) noexcept;

    //! Ends the registration, if any.
    ~HintCallback();

    //! Returns true if there is a registration and its session is still the current one.
    explicit operator bool() const noexcept;

    //! Ends the registration, if any.
    void reset() noexcept;

  private:
    std::string name_;                   // The hint name.
    std::uint64_t session_ = 0;          // The session the callback was added in.
    std::shared_ptr<void> registration_; // The registered callable's token: get() is its userdata; empty if none.
};

} // namespace Sdlx
