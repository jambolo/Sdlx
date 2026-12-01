#include "ErrorSaver.h"

#include <new>
#include <utility>

namespace Sdlx
{

//! @details On out of memory it becomes empty and leaves the error untouched.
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

//! @param	other	The ErrorSaver to take from; it is empty afterward.
ErrorSaver::ErrorSaver(ErrorSaver &&other) noexcept
    : saved_(std::move(other.saved_)), active_(std::exchange(other.active_, false))
{
    other.saved_.clear();
}

//! @details The other ErrorSaver becomes empty.
//! @param	other	The ErrorSaver to take from; it is empty afterward.
//! @return This ErrorSaver.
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

//! @details It does nothing if the ErrorSaver is empty.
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
