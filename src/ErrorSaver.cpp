#include "ErrorSaver.h"

#include <new>
#include <utility>

namespace Sdlx
{

ErrorSaver::ErrorSaver() noexcept
{
    try
    {
        saved_ = SDL_GetError();
        active_ = true;
    }
    catch (std::bad_alloc const &)
    {
        saved_.clear();
        active_ = false;
    }
}

ErrorSaver::ErrorSaver(ErrorSaver &&other) noexcept
    : saved_(std::move(other.saved_)), active_(std::exchange(other.active_, false))
{
    other.saved_.clear();
}

ErrorSaver &ErrorSaver::operator=(ErrorSaver &&other) noexcept
{
    if (this != &other)
    {
        reset();
        saved_ = std::move(other.saved_);
        active_ = std::exchange(other.active_, false);
        other.saved_.clear();
    }
    return *this;
}

ErrorSaver::~ErrorSaver()
{
    reset();
}

void ErrorSaver::reset() noexcept
{
    if (active_)
    {
        SDL_SetError("%s", saved_.c_str());
        active_ = false;
    }
}

void ErrorSaver::release() noexcept
{
    active_ = false;
}

} // namespace Sdlx
