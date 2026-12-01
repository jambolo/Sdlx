#include "EventFilter.h"

#include "Callbacks.h"

#include <memory>
#include <new>
#include <utility>

namespace Sdlx
{

namespace
{

using Registration = detail::CallbackRegistration<bool(SDL_Event *)>;

} // namespace

bool SDLCALL EventFilter::trampoline(void *userdata, SDL_Event *event) noexcept
{
    std::shared_ptr<void> callable = detail::findCallback(userdata);
    if (!callable)
    {
        // An ended filter lets the event through (the registration's own trampoline would drop it)
        return true;
    }
    return (*static_cast<Registration::Function *>(callable.get()))(event);
}

//! @details The result is empty on failure (an empty function, or out of memory); call SDL_GetError for the reason.
//!
//! @param	function	The callable, which returns false to drop an event
//!
//! @par Example
//! @code{.cpp}
//! class FilterApp : public Application
//! {
//!   public:
//!     Result init(std::vector<std::string> const &) override
//!     {
//!         window_ = Window("Hello SDL", 640, 480);
//!
//!         // The filter toggles `blue_` when the space bar is pressed and lets every event through.
//!         filter_ = EventFilter([this](Event const &event) {
//!             if (event.type() == SDL_EVENT_KEY_DOWN && event->key.key == SDLK_SPACE)
//!             {
//!                 blue_ = (blue_ == 0) ? 255 : 0;
//!             }
//!             return true;
//!         });
//!         return (window_ && filter_) ? Result::CONTINUE : Result::FAILURE;
//!     }
//!
//!     Result iterate() override
//!     {
//!         return Result::CONTINUE;
//!     }
//!
//!   private:
//!     Window window_;
//!     Uint8 blue_ = 0;
//!     EventFilter filter_; // Removed first, before anything it uses is destroyed.
//! };
//!
//! int main(int argc, char *argv[])
//! {
//!     return Application::run<FilterApp>(argc, argv);
//! }
//! @endcode
EventFilter::EventFilter(Function function) noexcept
{
    if (!function)
    {
        SDL_InvalidParamError("function");
        return;
    }

    try
    {
        registration_ =
            Registration([function = std::move(function)](SDL_Event *event) { return function(Event(*event)); });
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

    SDL_GetEventFilter(&previousFilter_, &previousUserdata_);
    SDL_SetEventFilter(&EventFilter::trampoline, registration_.get());
}

//! @param	other	The EventFilter to move from
EventFilter::EventFilter(EventFilter &&other) noexcept
    : registration_(std::move(other.registration_)),
      previousFilter_(std::exchange(other.previousFilter_, nullptr)),
      previousUserdata_(std::exchange(other.previousUserdata_, nullptr))
{
}

//! @param	other	The EventFilter to move from
//! @return *this
EventFilter &EventFilter::operator=(EventFilter &&other) noexcept
{
    if (this != &other)
    {
        reset();
        registration_ = std::move(other.registration_);
        previousFilter_ = std::exchange(other.previousFilter_, nullptr);
        previousUserdata_ = std::exchange(other.previousUserdata_, nullptr);
    }
    return *this;
}

EventFilter::~EventFilter()
{
    reset();
}

//! @see SDL_SetEventFilter
void EventFilter::reset() noexcept
{
    if (registration_)
    {
        SDL_EventFilter current = nullptr;
        void *currentUserdata = nullptr;
        SDL_GetEventFilter(&current, &currentUserdata);
        if (current == &EventFilter::trampoline && currentUserdata == registration_.get())
        {
            // Still the current filter
            if (previousFilter_ == &EventFilter::trampoline && !detail::findCallback(previousUserdata_))
            {
                // What it replaced is an EventFilter that has ended
                SDL_SetEventFilter(nullptr, nullptr);
            }
            else
            {
                SDL_SetEventFilter(previousFilter_, previousUserdata_);
            }
        }
        registration_.reset(); // Unregisters the callable
    }
    previousFilter_ = nullptr;
    previousUserdata_ = nullptr;
}

} // namespace Sdlx
