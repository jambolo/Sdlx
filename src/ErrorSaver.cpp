#include "ErrorSaver.h"

#include <new>
#include <utility>

namespace Sdlx {

//! @details If memory runs out, the ErrorSaver is empty, and the error string is left as it is.
ErrorSaver::ErrorSaver() noexcept {
    try {
        saved_ = SDL_GetError();
        active_ = true;
    } catch (std::bad_alloc const &) {
        saved_.clear();
        active_ = false;
    }
}

//! @details The saved error moves to the new ErrorSaver, which restores it in place of other.
//! @param other The ErrorSaver to move from; it is empty afterward
ErrorSaver::ErrorSaver(ErrorSaver &&other) noexcept
    : saved_(std::move(other.saved_)), active_(std::exchange(other.active_, false)) {
    other.saved_.clear();
}

//! @details This ErrorSaver first restores its own saved error, if it has one, as reset does. Then the saved error of
//! other moves to it, and other becomes empty.
//! @param other The ErrorSaver to move from; it is empty afterward
//! @return *this.
ErrorSaver &ErrorSaver::operator=(ErrorSaver &&other) noexcept {
    if (this != &other) {
        reset();
        saved_ = std::move(other.saved_);
        active_ = std::exchange(other.active_, false);
        other.saved_.clear();
    }
    return *this;
}

//! @details It does nothing if the ErrorSaver is empty.
ErrorSaver::~ErrorSaver() { reset(); }

//! @details It does nothing if the ErrorSaver is empty.
void ErrorSaver::reset() noexcept {
    if (active_) {
        SDL_SetError("%s", saved_.c_str());
        active_ = false;
    }
}

//! @details The error string stays as it is, and saved still returns the saved copy.
void ErrorSaver::release() noexcept { active_ = false; }

} // namespace Sdlx
