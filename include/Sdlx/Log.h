// Logging: static logging functions, and a scoped log output function.
#pragma once

#include <SDL3/SDL.h>

#include <functional>
#include <memory>
#include <string>

namespace Sdlx
{

//! Logging: message functions, priorities and prefixes, and the default output.
//!
//! A static-only class of logging functions. The message functions log the text as it is: there is no printf
//! formatting, so format in C++ first. One trailing newline is dropped from a message, and a message whose priority is
//! below the priority of its category is dropped.
//!
//! @see SDL_log.h
class Log
{
  public:
    //! Not constructible: all members are static.
    Log() = delete;

    //! Logs a message in the application category at SDL_LOG_PRIORITY_INFO.
    //!
    //! @see SDL_LogMessage
    static void log(std::string const &message) noexcept;

    //! Logs a message at SDL_LOG_PRIORITY_TRACE.
    //!
    //! @see SDL_LogMessage
    static void trace(int category, std::string const &message) noexcept;

    //! Logs a message at SDL_LOG_PRIORITY_VERBOSE.
    //!
    //! @see SDL_LogMessage
    static void verbose(int category, std::string const &message) noexcept;

    //! Logs a message at SDL_LOG_PRIORITY_DEBUG.
    //!
    //! @see SDL_LogMessage
    static void debug(int category, std::string const &message) noexcept;

    //! Logs a message at SDL_LOG_PRIORITY_INFO.
    //!
    //! @see SDL_LogMessage
    static void info(int category, std::string const &message) noexcept;

    //! Logs a message at SDL_LOG_PRIORITY_WARN.
    //!
    //! @see SDL_LogMessage
    static void warn(int category, std::string const &message) noexcept;

    //! Logs a message at SDL_LOG_PRIORITY_ERROR.
    //!
    //! @see SDL_LogMessage
    static void error(int category, std::string const &message) noexcept;

    //! Logs a message at SDL_LOG_PRIORITY_CRITICAL.
    //!
    //! @see SDL_LogMessage
    static void critical(int category, std::string const &message) noexcept;

    //! Logs a message at a given priority.
    //!
    //! @see SDL_LogMessage
    static void message(int category, SDL_LogPriority priority, std::string const &message) noexcept;

    //! Sets the priority of every category.
    //!
    //! @see SDL_SetLogPriorities
    static void setPriorities(SDL_LogPriority priority) noexcept;

    //! Sets the priority of one category.
    //!
    //! @see SDL_SetLogPriority
    static void setPriority(int category, SDL_LogPriority priority) noexcept;

    //! Returns the priority of a category.
    //!
    //! @see SDL_GetLogPriority
    static SDL_LogPriority getPriority(int category) noexcept;

    //! Resets the priority of every category to its default.
    //!
    //! @see SDL_ResetLogPriorities
    static void resetPriorities() noexcept;

    //! Sets the text the default output puts before messages of a priority.
    //!
    //! @see SDL_SetLogPriorityPrefix
    static bool setPriorityPrefix(SDL_LogPriority priority, std::string const &prefix) noexcept;

    //! Sends a message to the default output function, bypassing the priority filter and the current output function.
    //!
    //! @see SDL_GetDefaultLogOutputFunction
    static void defaultOutput(int category, SDL_LogPriority priority, std::string const &message) noexcept;
};

//! A scoped log output function: a callable that receives the logged messages.
//!
//! A LogOutput replaces the current output function, and when it ends it restores the one it replaced if it is still
//! the current one: the default if what it replaced was a LogOutput that has ended, and nothing if another function
//! replaced it. End LogOutputs in reverse order of creation. A message that still reaches the output function of an
//! ended LogOutput goes to the default output. SDL_Quit does not reset the output function, so a LogOutput outlives it.
//! A callable that throws terminates the program.
//!
//! The callable runs on whichever thread logs, inside the log-function mutex (so calls are serialized while the log is
//! initialized), possibly during SDL_Quit.
//!
//! @warning    The callable must not log (it would recurse) and should make no SDL call.
//! @warning    Create and end LogOutputs on one thread: reading and replacing the current function is not atomic
//!             against other threads.
//! @see SDL_SetLogOutputFunction, SDL_LogOutputFunction
class LogOutput
{
  public:
    //! The type of the callable.
    //!
    //! The message is valid only during the call.
    using Function = std::function<void(int category, SDL_LogPriority priority, char const *message)>;

    //! Creates an empty LogOutput.
    LogOutput() noexcept = default;

    //! Installs a callable as the log output function.
    //!
    //! @see SDL_SetLogOutputFunction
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
    //!
    //! @return Whether this LogOutput holds an output function.
    explicit operator bool() const noexcept
    {
        return static_cast<bool>(registration_);
    }

    //! Ends the output function, if any, restoring the one it replaced if it is still the current one.
    void reset() noexcept;

  private:
    // The output function SDL calls; it looks up the callable and forwards to the default output if it is gone.
    static void SDLCALL trampoline(void *userdata, int category, SDL_LogPriority priority,
                                   char const *message) noexcept;

    std::shared_ptr<void> registration_; // The registered callable's token: get() is its userdata; empty if none.
    SDL_LogOutputFunction previousFunction_ = nullptr; // The function this one replaced.
    void *previousUserdata_ = nullptr;                 // The userdata of the function this one replaced.
};

} // namespace Sdlx
