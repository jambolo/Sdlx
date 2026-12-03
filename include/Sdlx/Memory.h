// Memory helpers: owning pointers for memory that must be freed with SDL_free.

#pragma once

#include <SDL3/SDL.h>

#include <memory>

namespace Sdlx {

//! A deleter for memory that must be freed with SDL_free.
//!
//! Use it as the deleter of a `std::unique_ptr` that owns memory that an SDL function returned for the caller to free
//! with SDL_free. SdlPtr is such a `std::unique_ptr`.
//!
//! @see SDL_free
struct SdlDeleter {
    //! Frees memory.
    //!
    //! Passing nullptr does nothing.
    //!
    //! @param pointer The memory to free, or nullptr. It is not const, so memory that the caller must not free
    //!                     (returned as a const pointer) cannot be passed by mistake.
    //! @see SDL_free
    void operator()(void *pointer) const noexcept { SDL_free(pointer); }
};

//! An owning pointer to memory that must be freed with SDL_free.
//!
//! The memory is freed when the SdlPtr is destroyed or reset. Like any `std::unique_ptr`, it is move-only.
//!
//! @tparam T The pointed-to type: an object type, an array type such as char[], or void
//! @see SDL_free
template <typename T> using SdlPtr = std::unique_ptr<T, SdlDeleter>;

} // namespace Sdlx
