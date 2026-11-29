// Static wrappers over the SDL hints, a guard that sets a hint for a scope, and a registration of a hint-change callable.
#pragma once

#include <SDL3/SDL.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace Sdlx
{

//! Static wrappers over the SDL hints (SDL_hints.h). Hints live in the SDL session: SDL_Quit erases every hint
//! value, so afterwards a hint reads as unset (or as its environment variable).
class Hints
{
  public:
    Hints() = delete;

    //! Sets a hint with normal priority. An empty name is refused with SDL_GetError() set.
    //!
    //! @param	name	The hint name
    //! @param	value	The hint value
    //! @return	True if the hint was set
    static bool set(std::string const &name, std::string const &value) noexcept;

    //! Sets a hint with a priority. An empty name is refused with SDL_GetError() set. Returns false without setting
    //! an error when the hint already holds a higher priority.
    //!
    //! @param	name	The hint name
    //! @param	value	The hint value
    //! @param	priority	The priority of the value
    //! @return	True if the hint was set
    static bool set(std::string const &name, std::string const &value, SDL_HintPriority priority) noexcept;

    //! Returns a copy of a hint's value.
    //!
    //! @param	name	The hint name
    //! @return	The value, which may be empty, or std::nullopt if the hint is unset
    static std::optional<std::string> get(std::string const &name);

    //! Returns a hint as a boolean: false for "0" or "false" (any case), true for any other value.
    //!
    //! @param	name	The hint name
    //! @param	defaultValue	The result if the hint is unset or empty
    //! @return	The boolean value of the hint
    static bool getBoolean(std::string const &name, bool defaultValue) noexcept;

    //! Resets a hint to its default (the environment variable, if any). An empty name is refused with SDL_GetError()
    //! set. Returns false without an error for a hint never set.
    //!
    //! @param	name	The hint name
    //! @return	True if the hint was reset
    static bool reset(std::string const &name) noexcept;

    //! Resets every hint to its default.
    static void resetAll() noexcept;
};

//! A guard that sets a hint and restores the previous value when it ends. The guard is empty if the set failed (an
//! empty name, no SDL session, or the hint holds a higher priority), and then restores nothing. If SDL_Quit runs
//! while it is alive, SDL has already erased the hint, so ending makes no SDL call. Guards of one name nest when they
//! end in reverse order of creation. Ending never changes SDL_GetError().
//!
//! @warning    End guards in LIFO order: ending out of order restores stale values.
//! @warning    SDL cannot report a hint's priority, so after restoring a previous value the hint keeps this guard's
//!             priority.
//! @warning    A previous value that came from an environment variable is restored as a hint value.
//! @warning    Reading the previous value and setting the new one is not atomic across threads.
class ScopedHint
{
  public:
    //! Creates an empty ScopedHint.
    ScopedHint() noexcept = default;

    //! Sets a hint with normal priority. The result is empty on failure; call SDL_GetError for the reason, if any.
    //!
    //! @param	name	The hint name
    //! @param	value	The hint value
    ScopedHint(std::string const &name, std::string const &value) noexcept;

    //! Sets a hint with a priority. The result is empty on failure; call SDL_GetError for the reason, if any.
    //!
    //! @param	name	The hint name
    //! @param	value	The hint value
    //! @param	priority	The priority of the value
    ScopedHint(std::string const &name, std::string const &value, SDL_HintPriority priority) noexcept;

    //! A ScopedHint cannot be copied.
    ScopedHint(ScopedHint const &) = delete;

    //! A ScopedHint cannot be copied.
    ScopedHint &operator=(ScopedHint const &) = delete;

    //! Takes the hint from another ScopedHint, which becomes empty.
    //!
    //! @param	other	The ScopedHint to take from
    ScopedHint(ScopedHint &&other) noexcept;

    //! Ends this guard, then takes the hint from another ScopedHint, which becomes empty.
    //!
    //! @param	other	The ScopedHint to take from
    //! @return	This ScopedHint
    ScopedHint &operator=(ScopedHint &&other) noexcept;

    //! Ends the guard, if any.
    ~ScopedHint();

    //! Returns true if the guard is active and its SDL session is still the current one.
    explicit operator bool() const noexcept;

    //! Ends the guard now, restoring the previous value. It does nothing if the guard is empty.
    void reset() noexcept;

  private:
    std::string name_;                            //!< The hint name.
    std::optional<std::string> previous_;         //!< The value the hint had before, if it was set.
    SDL_HintPriority priority_ = SDL_HINT_NORMAL; //!< The priority this guard set.
    std::uint64_t session_ = 0;                   //!< The SDL session the hint was set in.
    bool active_ = false;                         //!< True while the guard holds a hint to restore.
};

//! A registration of a callable that SDL calls when a hint changes. The callable runs once inside the constructor, with
//! the current value as both old and new value, and afterwards with (name, oldValue, newValue) whenever the hint's
//! value changes (including a reset). Values are nullptr when the hint is unset and valid only during the call. The
//! callable runs on the thread that changes the hint, with SDL's hint lock held. If SDL_Quit runs while the
//! registration is alive, SDL drops it: it reads false, the callable is never called again, and ending it is harmless.
//!
//! @warning    The callable may reset its own HintCallback but must not end another HintCallback of the same hint
//!             during a call.
//! @warning    The callable must not wait for another thread that changes hints.
class HintCallback
{
  public:
    //! The type of the callable: (name, oldValue, newValue); the values are nullptr when the hint is unset.
    using Function = std::function<void(char const *name, char const *oldValue, char const *newValue)>;

    //! Creates an empty HintCallback.
    HintCallback() noexcept;

    //! Registers a callable for a hint. The callable runs once before this returns. The result is empty on failure
    //! (an empty name or function, no SDL session, or out of memory); call SDL_GetError for the reason.
    //!
    //! @param	name	The hint name
    //! @param	function	The callable, which runs on the thread that changes the hint
    HintCallback(std::string name, Function function) noexcept;

    //! A HintCallback cannot be copied.
    HintCallback(HintCallback const &) = delete;

    //! A HintCallback cannot be copied.
    HintCallback &operator=(HintCallback const &) = delete;

    //! Takes the registration from another HintCallback, which becomes empty.
    //!
    //! @param	other	The HintCallback to take from
    HintCallback(HintCallback &&other) noexcept;

    //! Ends this registration, then takes the registration from another HintCallback, which becomes empty.
    //!
    //! @param	other	The HintCallback to take from
    //! @return	This HintCallback
    HintCallback &operator=(HintCallback &&other) noexcept;

    //! Ends the registration, if any.
    ~HintCallback();

    //! Returns true if there is a registration and its SDL session is still the current one.
    explicit operator bool() const noexcept;

    //! Ends the registration, if any. It is safe to call from inside the callable.
    void reset() noexcept;

  private:
    std::string name_;                   //!< The hint name.
    std::uint64_t session_ = 0;          //!< The SDL session the callback was added in.
    std::shared_ptr<void> registration_; //!< The registered callable's token: get() is its userdata; empty if none.
};

} // namespace Sdlx
