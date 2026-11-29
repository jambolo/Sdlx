// Logging: static wrappers over SDL_log.h, and a scoped log output function.
#pragma once

#include <SDL3/SDL.h>

#include <functional>
#include <memory>
#include <string>

namespace Sdlx
{

//! Logging: message functions, priorities and prefixes, and SDL's default output.
//!
//! A static-only class that wraps SDL_log.h. The message functions pass the text to SDL as "%s": there is no printf
//! formatting, so format in C++ first. SDL drops one trailing newline from a message, and drops a message whose
//! priority is below the priority of its category.
class Log
{
  public:
    //! Not constructible: all members are static.
    Log() = delete;

    //! Logs a message in the application category at SDL_LOG_PRIORITY_INFO.
    //!
    //! @param	message	The text
    static void log(std::string const &message) noexcept;

    //! Logs a message at SDL_LOG_PRIORITY_TRACE.
    //!
    //! @param	category	The category
    //! @param	message	The text
    static void trace(int category, std::string const &message) noexcept;

    //! Logs a message at SDL_LOG_PRIORITY_VERBOSE.
    //!
    //! @param	category	The category
    //! @param	message	The text
    static void verbose(int category, std::string const &message) noexcept;

    //! Logs a message at SDL_LOG_PRIORITY_DEBUG.
    //!
    //! @param	category	The category
    //! @param	message	The text
    static void debug(int category, std::string const &message) noexcept;

    //! Logs a message at SDL_LOG_PRIORITY_INFO.
    //!
    //! @param	category	The category
    //! @param	message	The text
    static void info(int category, std::string const &message) noexcept;

    //! Logs a message at SDL_LOG_PRIORITY_WARN.
    //!
    //! @param	category	The category
    //! @param	message	The text
    static void warn(int category, std::string const &message) noexcept;

    //! Logs a message at SDL_LOG_PRIORITY_ERROR.
    //!
    //! @param	category	The category
    //! @param	message	The text
    static void error(int category, std::string const &message) noexcept;

    //! Logs a message at SDL_LOG_PRIORITY_CRITICAL.
    //!
    //! @param	category	The category
    //! @param	message	The text
    static void critical(int category, std::string const &message) noexcept;

    //! Logs a message at a given priority.
    //!
    //! @param	category	The category
    //! @param	priority	The priority
    //! @param	message	The text
    static void message(int category, SDL_LogPriority priority, std::string const &message) noexcept;

    //! Sets the priority of every category.
    //!
    //! @param	priority	The priority
    static void setPriorities(SDL_LogPriority priority) noexcept;

    //! Sets the priority of one category.
    //!
    //! @param	category	The category
    //! @param	priority	The priority
    static void setPriority(int category, SDL_LogPriority priority) noexcept;

    //! Returns the priority of a category.
    //!
    //! @param	category	The category
    //! @return The priority
    static SDL_LogPriority getPriority(int category) noexcept;

    //! Resets the priority of every category to SDL's default.
    static void resetPriorities() noexcept;

    //! Sets the text SDL's default output puts before messages of a priority. An empty prefix means no prefix. Only
    //! SDL_Quit restores the defaults. The prefix appears only in SDL's default output, not in a LogOutput.
    //!
    //! @param	priority	The priority, which must be valid
    //! @param	prefix	The prefix
    //! @return true on success; false if the priority is invalid or on failure (SDL_GetError has the reason)
    static bool setPriorityPrefix(SDL_LogPriority priority, std::string const &prefix) noexcept;

    //! Sends a message to SDL's default output function, bypassing the priority filter and the current output
    //! function.
    //!
    //! @param	category	The category
    //! @param	priority	The priority
    //! @param	message	The text
    static void defaultOutput(int category, SDL_LogPriority priority, std::string const &message) noexcept;
};

//! A scoped log output function: a callable that receives the messages SDL logs.
//!
//! A LogOutput replaces the current output function, and when it ends it restores the one it replaced if it is still
//! the current one: SDL's default if what it replaced was a LogOutput that has ended, and nothing if another function
//! replaced it. End LogOutputs in reverse order of creation. Once its callable is gone, its trampoline forwards to
//! SDL's default output. SDL does not reset the output function in SDL_Quit, so a LogOutput outlives it. A callable
//! that throws terminates the program.
//!
//! The callable runs on whichever thread logs, inside SDL's log-function mutex (so calls are serialized while SDL's
//! log is initialized), possibly during SDL_Quit.
//!
//! @warning    The callable must not log through SDL (it would recurse) and should make no other SDL call.
//! @warning    Create and end LogOutputs on one thread: reading and replacing the current function is not atomic
//!             against other threads.
class LogOutput
{
  public:
    //! The type of the callable. The message is valid only during the call.
    using Function = std::function<void(int category, SDL_LogPriority priority, char const *message)>;

    //! Creates an empty LogOutput.
    LogOutput() noexcept = default;

    //! Installs a callable as the log output function. The result is empty on failure (an empty function, or out of
    //! memory); call SDL_GetError for the reason.
    //!
    //! @param	function	The callable
    explicit LogOutput(Function function) noexcept;

    //! A LogOutput cannot be copied.
    LogOutput(LogOutput const &) = delete;

    //! A LogOutput cannot be copied.
    LogOutput &operator=(LogOutput const &) = delete;

    //! Moves the output function from another LogOutput, which becomes empty.
    LogOutput(LogOutput &&other) noexcept;

    //! Ends this output function, then moves it from another LogOutput, which becomes empty.
    LogOutput &operator=(LogOutput &&other) noexcept;

    //! Ends the output function, if any.
    ~LogOutput();

    //! Returns true if there is an output function.
    explicit operator bool() const noexcept
    {
        return static_cast<bool>(registration_);
    }

    //! Ends the output function, if any, restoring the one it replaced if it is still the current one.
    void reset() noexcept;

  private:
    //! The output function SDL calls; it looks up the callable and forwards to SDL's default output if it is gone.
    //!
    //! @param	userdata	The registration key
    //! @param	category	The category
    //! @param	priority	The priority
    //! @param	message	The text
    static void SDLCALL trampoline(void *userdata, int category, SDL_LogPriority priority,
                                   char const *message) noexcept;

    std::shared_ptr<void> registration_; //!< The registered callable's token: get() is its userdata; empty if none.
    SDL_LogOutputFunction previousFunction_ = nullptr; //!< The function this one replaced.
    void *previousUserdata_ = nullptr;                 //!< The userdata of the function this one replaced.
};

} // namespace Sdlx
