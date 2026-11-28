#include "EventWatch.h"

#include "Callbacks.h"

#include <new>
#include <utility>

namespace Sdlx
{

namespace
{

using Registration = detail::CallbackRegistration<bool(SDL_Event *)>;

} // namespace

EventWatch::EventWatch(Function function) noexcept
{
    if (!function)
    {
        SDL_InvalidParamError("function");
        return;
    }

    try
    {
        registration_ = Registration([function = std::move(function)](SDL_Event *event) {
            function(Event(*event));
            return true;
        });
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

    if (!SDL_AddEventWatch(Registration::trampoline, registration_.get()))
    {
        registration_.reset(); // Unregisters the callable
    }
}

EventWatch &EventWatch::operator=(EventWatch &&other) noexcept
{
    if (this != &other)
    {
        reset();
        registration_ = std::move(other.registration_);
    }
    return *this;
}

EventWatch::~EventWatch()
{
    reset();
}

void EventWatch::reset() noexcept
{
    if (registration_)
    {
        SDL_RemoveEventWatch(Registration::trampoline, registration_.get());
        registration_.reset(); // Unregisters the callable
    }
}

} // namespace Sdlx
