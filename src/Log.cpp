#include "Log.h"

#include "Callbacks.h"

#include <memory>
#include <new>
#include <utility>

namespace Sdlx
{

namespace
{

using Registration = detail::CallbackRegistration<void(int, SDL_LogPriority, char const *)>;

} // namespace

//! @param	message	The text
void Log::log(std::string const &message) noexcept
{
    SDL_LogMessage(SDL_LOG_CATEGORY_APPLICATION, SDL_LOG_PRIORITY_INFO, "%s", message.c_str());
}

//! @param	category	The category
//! @param	message	The text
void Log::trace(int category, std::string const &message) noexcept
{
    SDL_LogMessage(category, SDL_LOG_PRIORITY_TRACE, "%s", message.c_str());
}

//! @param	category	The category
//! @param	message	The text
void Log::verbose(int category, std::string const &message) noexcept
{
    SDL_LogMessage(category, SDL_LOG_PRIORITY_VERBOSE, "%s", message.c_str());
}

//! @param	category	The category
//! @param	message	The text
void Log::debug(int category, std::string const &message) noexcept
{
    SDL_LogMessage(category, SDL_LOG_PRIORITY_DEBUG, "%s", message.c_str());
}

//! @param	category	The category
//! @param	message	The text
void Log::info(int category, std::string const &message) noexcept
{
    SDL_LogMessage(category, SDL_LOG_PRIORITY_INFO, "%s", message.c_str());
}

//! @param	category	The category
//! @param	message	The text
void Log::warn(int category, std::string const &message) noexcept
{
    SDL_LogMessage(category, SDL_LOG_PRIORITY_WARN, "%s", message.c_str());
}

//! @param	category	The category
//! @param	message	The text
void Log::error(int category, std::string const &message) noexcept
{
    SDL_LogMessage(category, SDL_LOG_PRIORITY_ERROR, "%s", message.c_str());
}

//! @param	category	The category
//! @param	message	The text
void Log::critical(int category, std::string const &message) noexcept
{
    SDL_LogMessage(category, SDL_LOG_PRIORITY_CRITICAL, "%s", message.c_str());
}

//! @param	category	The category
//! @param	priority	The priority
//! @param	message	The text
void Log::message(int category, SDL_LogPriority priority, std::string const &message) noexcept
{
    SDL_LogMessage(category, priority, "%s", message.c_str());
}

//! @param	priority	The priority
void Log::setPriorities(SDL_LogPriority priority) noexcept
{
    SDL_SetLogPriorities(priority);
}

//! @param	category	The category
//! @param	priority	The priority
void Log::setPriority(int category, SDL_LogPriority priority) noexcept
{
    SDL_SetLogPriority(category, priority);
}

//! @param	category	The category
//! @return The priority
SDL_LogPriority Log::getPriority(int category) noexcept
{
    return SDL_GetLogPriority(category);
}

void Log::resetPriorities() noexcept
{
    SDL_ResetLogPriorities();
}

//! @details An empty prefix means no prefix. Only SDL_Quit restores the defaults. The prefix appears only in SDL's
//! default output, not in a LogOutput.
//!
//! @param	priority	The priority, which must be valid
//! @param	prefix	The prefix
//! @return true on success; false if the priority is invalid or on failure (SDL_GetError has the reason)
bool Log::setPriorityPrefix(SDL_LogPriority priority, std::string const &prefix) noexcept
{
    if (priority <= SDL_LOG_PRIORITY_INVALID || priority >= SDL_LOG_PRIORITY_COUNT)
    {
        SDL_InvalidParamError("priority");
        return false;
    }
    // Makes SDL initialize its log state, so the prefix is set under SDL's lock and freed by the next SDL_Quit
    SDL_GetLogPriority(SDL_LOG_CATEGORY_APPLICATION);
    return SDL_SetLogPriorityPrefix(priority, prefix.c_str());
}

//! @param	category	The category
//! @param	priority	The priority
//! @param	message	The text
void Log::defaultOutput(int category, SDL_LogPriority priority, std::string const &message) noexcept
{
    SDL_GetDefaultLogOutputFunction()(nullptr, category, priority, message.c_str());
}

void SDLCALL LogOutput::trampoline(void *userdata, int category, SDL_LogPriority priority, char const *message) noexcept
{
    std::shared_ptr<void> callable = detail::findCallback(userdata);
    if (!callable)
    {
        SDL_GetDefaultLogOutputFunction()(nullptr, category, priority, message);
        return;
    }
    (*static_cast<Registration::Function *>(callable.get()))(category, priority, message);
}

//! @details The result is empty on failure (an empty function, or out of memory); call SDL_GetError for the reason.
//!
//! @param	function	The callable
LogOutput::LogOutput(Function function) noexcept
{
    if (!function)
    {
        SDL_InvalidParamError("function");
        return;
    }

    try
    {
        registration_ = Registration(std::move(function));
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return;
    }

    if (!registration_)
    {
        return;
    }

    // Makes SDL's log mutex exist
    SDL_GetLogPriority(SDL_LOG_CATEGORY_APPLICATION);
    SDL_GetLogOutputFunction(&previousFunction_, &previousUserdata_);
    SDL_SetLogOutputFunction(&LogOutput::trampoline, registration_.get());
}

//! @param	other	The LogOutput to move from
LogOutput::LogOutput(LogOutput &&other) noexcept
    : registration_(std::move(other.registration_)), previousFunction_(std::exchange(other.previousFunction_, nullptr)),
      previousUserdata_(std::exchange(other.previousUserdata_, nullptr))
{
}

//! @details Wraps SDL_SetLogOutputFunction for this output function, if any.
//!
//! @param	other	The LogOutput to move from
//! @return This LogOutput.
LogOutput &LogOutput::operator=(LogOutput &&other) noexcept
{
    if (this != &other)
    {
        reset();
        registration_ = std::move(other.registration_);
        previousFunction_ = std::exchange(other.previousFunction_, nullptr);
        previousUserdata_ = std::exchange(other.previousUserdata_, nullptr);
    }
    return *this;
}

//! @details Wraps SDL_SetLogOutputFunction.
LogOutput::~LogOutput()
{
    reset();
}

//! @details Wraps SDL_SetLogOutputFunction.
void LogOutput::reset() noexcept
{
    if (registration_)
    {
        SDL_LogOutputFunction current = nullptr;
        void *currentUserdata = nullptr;
        SDL_GetLogOutputFunction(&current, &currentUserdata);
        if (current == &LogOutput::trampoline && currentUserdata == registration_.get())
        {
            // Still the current function
            if (previousFunction_ == &LogOutput::trampoline && !detail::findCallback(previousUserdata_))
            {
                // What it replaced is a LogOutput that has ended
                SDL_SetLogOutputFunction(SDL_GetDefaultLogOutputFunction(), nullptr);
            }
            else
            {
                SDL_SetLogOutputFunction(previousFunction_, previousUserdata_);
            }
        }
        registration_.reset(); // Unregisters the callable
    }
    previousFunction_ = nullptr;
    previousUserdata_ = nullptr;
}

} // namespace Sdlx
