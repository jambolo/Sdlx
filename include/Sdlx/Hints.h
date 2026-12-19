// Static hint functions, a guard that sets a hint for a scope, and a hint-change callable registration.
#pragma once

#include <SDL3/SDL.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>

namespace Sdlx {

//! The functions that set and read hints.
//!
//! A hint is a named setting, with a string value, that changes how a part of the library behaves: for example which
//! render driver is used, or whether rendering waits for vsync. The names are the SDL_HINT_* macros; each one tells
//! what values the hint takes and when it is read, and the hint must be set before then. A hint's default is the value
//! of the environment variable of the same name, if that is set.
//!
//! Each value is set with a priority, and a value cannot replace one of higher priority. An environment variable
//! takes priority over any value set below Hints::Priority::OVERRIDE. ScopedHint sets a hint for a scope, and
//! HintCallback calls a callable when a hint changes.
//!
//! The functions need no subsystem to be initialized, and may be called from any thread. SDL_Quit erases every hint
//! value, so afterward a hint has no value, or its environment variable's.
//!
//! @see SDL_hints.h
class Hints {
  public:
    //! The priority of a hint value.
    //!
    //! @see SDL_HintPriority
    enum class Priority : std::underlying_type_t<SDL_HintPriority> {
        //! A default value, which a value of any priority replaces.
        DEFAULT = SDL_HINT_DEFAULT,
        //! An ordinary value, which replaces a default value but not the hint's environment variable.
        NORMAL = SDL_HINT_NORMAL,
        //! A value that takes priority over the hint's environment variable, and that values of lower priority cannot
        //! replace.
        OVERRIDE = SDL_HINT_OVERRIDE,
    };

    Hints() = delete;

    //! Sets a hint with normal priority.
    //!
    //! @see SDL_SetHint
    static bool set(std::string const &name, std::string const &value) noexcept;

    //! Sets a hint with a priority.
    //!
    //! @see SDL_SetHintWithPriority
    static bool set(std::string const &name, std::string const &value, Priority priority) noexcept;

    //! Returns the value of a hint.
    //!
    //! @see SDL_GetHint
    static std::optional<std::string> get(std::string const &name) noexcept;

    //! Returns the value of a hint as a boolean.
    //!
    //! @see SDL_GetHintBoolean
    static bool getBoolean(std::string const &name, bool defaultValue) noexcept;

    //! Resets a hint to its default.
    //!
    //! @see SDL_ResetHint
    static bool reset(std::string const &name) noexcept;

    //! Resets every hint to its default.
    //!
    //! @see SDL_ResetHints
    static void resetAll() noexcept;
};

//! A scoped change of a hint's value.
//!
//! The guard sets a hint when it is created and, when it ends, puts the previous value back, or resets the hint if it
//! had no value. Use it to set a hint for the creation of one object without changing it for the rest of the program:
//!
//! @code{.cpp}
//! Renderer renderer;
//! {
//!     ScopedHint vsync(SDL_HINT_RENDER_VSYNC, "1");
//!     renderer = Renderer(window);
//! } // SDL_HINT_RENDER_VSYNC has its previous value again
//! @endcode
//!
//! A ScopedHint is move-only; the guard moves with it. If the constructor fails, the guard is empty (it tests false)
//! and restores nothing. If SDL_Quit runs while the guard exists, SDL_Quit erases the hint, so the guard becomes empty
//! and restores nothing. Ending a guard leaves SDL_GetError unchanged.
//!
//! @warning    Nested guards of one hint must end in the reverse of the order they were made. Otherwise an older
//!             value is put back.
//! @warning    A hint's priority cannot be read, so after the previous value is put back the hint keeps this guard's
//!             priority.
//! @warning    A previous value that came from an environment variable is put back as a hint value.
//! @warning    Reading the previous value and setting the new one is not atomic: another thread that changes the hint
//!             at the same time can make the guard put back the wrong value.
//! @note       Keep the guard in a named variable. A temporary guard ends at the end of its statement.
//! @see SDL_GetHint, SDL_SetHintWithPriority, SDL_ResetHint
class ScopedHint {
  public:
    ScopedHint() noexcept = default;

    //! Sets a hint with normal priority.
    //!
    //! @see SDL_GetHint, SDL_SetHintWithPriority
    ScopedHint(std::string const &name, std::string const &value) noexcept;

    //! Sets a hint with a priority.
    //!
    //! @see SDL_GetHint, SDL_SetHintWithPriority
    ScopedHint(std::string const &name, std::string const &value, Hints::Priority priority) noexcept;

    ScopedHint(ScopedHint const &) = delete;

    //! Not allowed: a ScopedHint cannot be copied.
    ScopedHint &operator=(ScopedHint const &) = delete;

    //! Moves the guard from another ScopedHint.
    ScopedHint(ScopedHint &&other) noexcept;

    //! Ends this guard and takes the guard of another ScopedHint.
    //!
    //! @see SDL_SetHintWithPriority, SDL_ResetHint
    ScopedHint &operator=(ScopedHint &&other) noexcept;

    //! Destroys the ScopedHint.
    //!
    //! @see SDL_SetHintWithPriority, SDL_ResetHint
    ~ScopedHint();

    //! Tests whether the guard is in effect.
    explicit operator bool() const noexcept;

    //! Ends the guard.
    //!
    //! @see SDL_SetHintWithPriority, SDL_ResetHint
    void reset() noexcept;

  private:
    std::string name_;                                   // The hint name.
    std::optional<std::string> previous_;                // The value the hint had before, if it was set.
    Hints::Priority priority_ = Hints::Priority::NORMAL; // The priority this guard set.
    std::uint64_t session_ = 0;                          // The session the hint was set in.
    bool active_ = false;                                // True while the guard holds a hint to restore.
};

//! A callable that is called when a hint changes.
//!
//! A HintCallback calls its callable once when it is made, with the hint's current value as both the old and the new
//! value, and then each time the hint's value changes (including a reset), until the HintCallback is reset or
//! destroyed. Use it to apply a hint's value at once and again whenever it changes:
//!
//! @code{.cpp}
//! HintCallback logVsync(SDL_HINT_RENDER_VSYNC, [](char const *name, char const *, char const *newValue) {
//!     SDL_Log("%s is %s", name, newValue != nullptr ? newValue : "not set");
//! }); // logs the current value at once
//! Hints::set(SDL_HINT_RENDER_VSYNC, "1"); // logs the new value, on this thread, if the value changed
//! @endcode
//!
//! The callable receives the hint's name and its old and new values. A value is nullptr when the hint has none, and
//! is valid only during the call. The callable runs on the thread that changes the hint, which may be another thread
//! than the one that made the HintCallback; while it runs, other threads that read or change hints wait. A callable
//! that throws terminates the program.
//!
//! A HintCallback is move-only. A default-constructed or moved-from HintCallback is empty, and so is one whose
//! constructor failed. If SDL_Quit runs while the HintCallback exists, its callable is never called again and the
//! HintCallback becomes empty; ending it is harmless.
//!
//! @warning    The callable may reset its own HintCallback but must not end another HintCallback of the same hint
//!             during a call.
//! @warning    The callable must not wait for another thread that changes hints.
//! @warning    End the HintCallback before anything its callable uses is destroyed.
//! @see SDL_AddHintCallback, SDL_RemoveHintCallback, SDL_HintCallback
class HintCallback {
  public:
    //! The type of the callable.
    //!
    //! It receives the hint's name, its old value and its new value. A value is nullptr when the hint has none.
    using Function = std::function<void(char const *name, char const *oldValue, char const *newValue)>;

    HintCallback() noexcept;

    //! Registers a callable for a hint.
    //!
    //! @see SDL_AddHintCallback
    HintCallback(std::string name, Function function) noexcept;

    HintCallback(HintCallback const &) = delete;

    //! Not allowed: a HintCallback cannot be copied.
    HintCallback &operator=(HintCallback const &) = delete;

    //! Moves the registration from another HintCallback.
    HintCallback(HintCallback &&other) noexcept;

    //! Ends this registration and takes the registration of another HintCallback.
    //!
    //! @see SDL_RemoveHintCallback
    HintCallback &operator=(HintCallback &&other) noexcept;

    //! Destroys the HintCallback.
    //!
    //! @see SDL_RemoveHintCallback
    ~HintCallback();

    //! Tests whether the HintCallback holds a registration.
    explicit operator bool() const noexcept;

    //! Ends the registration.
    //!
    //! @see SDL_RemoveHintCallback
    void reset() noexcept;

  private:
    std::string name_;                   // The hint name.
    std::uint64_t session_ = 0;          // The session the callback was added in.
    std::shared_ptr<void> registration_; // The registered callable's token: get() is its userdata; empty if none.
};

} // namespace Sdlx
