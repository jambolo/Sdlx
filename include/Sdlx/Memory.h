// Memory helpers: owning pointers for memory that must be freed with SDL_free.

#pragma once

#include <SDL3/SDL.h>

#include <memory>

namespace Sdlx
{

//! Frees memory with SDL_free.
//!
//! Use it as the deleter of a std::unique_ptr that owns memory that must be freed with SDL_free.
struct SdlDeleter
{
    //! Frees memory with SDL_free.
    //!
    //! @param	pointer		The memory to free, or nullptr. It is not const, so memory that the caller must not free
    //!                     (returned as a const pointer) cannot be passed by mistake.
    void operator()(void *pointer) const noexcept
    {
        SDL_free(pointer);
    }
};

//! An owning pointer to memory that SDL_free frees.
//!
//! @tparam	T	The pointed-to type (T, T[] or void).
template <typename T> using SdlPtr = std::unique_ptr<T, SdlDeleter>;

} // namespace Sdlx
