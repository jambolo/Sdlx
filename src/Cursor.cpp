#include "Cursor.h"

#include "Lifetime.h"

#include <cstdint>
#include <utility>

namespace Sdlx {

namespace {

// Fails the creation: keeps SDL's message while the hold is released, since releasing it may quit video and clear the
// error.
void releaseKeepingError(detail::SubsystemHold &hold) {
    char buffer[512];
    SDL_strlcpy(buffer, SDL_GetError(), sizeof(buffer));
    hold.reset();
    SDL_SetError("%s", buffer);
}

} // namespace

//! @details The image is copied, so the Surface can be destroyed afterward. Initializes the video subsystem if needed.
//! On failure, the Cursor is empty; call SDL_GetError for the reason.
//!
//! @param surface The image
//! @param hotX,hotY The point in the image that is the mouse position
//! @note   Give the surface alternate images (see Surface::addAlternateImage) for high-density displays.
//!
//! @par Example
//! @code{.cpp}
//! Subsystem video(InitFlags::VIDEO);
//! Surface surface = Surface::loadBMP("cursor.bmp");
//! Cursor cursor(surface, 0, 0);
//! if (!cursor)
//! {
//!     SDL_Log("Could not create the cursor: %s", SDL_GetError());
//!     return;
//! }
//! cursor.set();
//! // The cursor is destroyed when `cursor` goes out of scope.
//! @endcode
Cursor::Cursor(Surface const &surface, int hotX, int hotY) {
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold) {
        return;
    }
    SDL_Cursor *cursor = SDL_CreateColorCursor(surface.get(), hotX, hotY);
    if (cursor == nullptr) {
        releaseKeepingError(hold);
        return;
    }
    adopt(cursor, std::move(hold));
}

//! @details The cursor has the system's look for its purpose, such as an arrow or a text cursor. Initializes the
//! video subsystem if needed. On failure, for example when the video driver has no system cursors, the Cursor is
//! empty; call SDL_GetError for the reason.
//!
//! @param id The system cursor
//!
//! @par Example
//! @code{.cpp}
//! Subsystem video(InitFlags::VIDEO);
//! Cursor cursor(Cursor::System::POINTER);
//! if (cursor)
//! {
//!     cursor.set();
//! }
//! @endcode
Cursor::Cursor(Cursor::System id) {
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold) {
        return;
    }
    SDL_Cursor *cursor = SDL_CreateSystemCursor(static_cast<SDL_SystemCursor>(id));
    if (cursor == nullptr) {
        releaseKeepingError(hold);
        return;
    }
    adopt(cursor, std::move(hold));
}

//! @details Initializes the video subsystem if needed. On failure, which includes a null data or mask, the Cursor is
//! empty; call SDL_GetError for the reason.
//!
//! Each pixel is one bit, with the most significant bit leftmost, and each row is a whole number of bytes. A pixel is
//! white where data is 0 and mask is 1, black where both are 1, and transparent where both are 0. Where data is 1 and
//! mask is 0, it inverts the screen if the system supports that, and is black otherwise.
//!
//! @param data The color bits
//! @param mask The mask bits
//! @param width,height The size of the cursor. The width must be a multiple of 8.
//! @param hotX,hotY The point in the cursor that is the mouse position
//!
//! @par Example
//! @code{.cpp}
//! Subsystem video(InitFlags::VIDEO);
//! // An 8x8 arrow: X is black, . is white and a space is transparent.
//! static char const *const rows[8] = {"X       ", "XX      ", "X.X     ", "X..X    ",
//!                                     "X...X   ", "X....X  ", "X.....X ", "XXXXXXXX"};
//! std::uint8_t data[8] = {};
//! std::uint8_t mask[8] = {};
//! for (int row = 0; row < 8; ++row)
//! {
//!     for (int col = 0; col < 8; ++col)
//!     {
//!         data[row] = static_cast<std::uint8_t>(data[row] << 1);
//!         mask[row] = static_cast<std::uint8_t>(mask[row] << 1);
//!         if (rows[row][col] == 'X')
//!         {
//!             data[row] |= 1;
//!             mask[row] |= 1;
//!         }
//!         else if (rows[row][col] == '.')
//!         {
//!             mask[row] |= 1;
//!         }
//!     }
//! }
//! Cursor cursor(data, mask, 8, 8, 0, 0);
//! if (cursor)
//! {
//!     cursor.set();
//! }
//! @endcode
// SDL_CreateCursor reads the bitmaps without checking them, so it crashes on nullptr.
Cursor::Cursor(std::uint8_t const *data, std::uint8_t const *mask, int width, int height, int hotX, int hotY) {
    if (data == nullptr) {
        SDL_InvalidParamError("data");
        return;
    }
    if (mask == nullptr) {
        SDL_InvalidParamError("mask");
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold) {
        return;
    }
    SDL_Cursor *cursor = SDL_CreateCursor(data, mask, width, height, hotX, hotY);
    if (cursor == nullptr) {
        releaseKeepingError(hold);
        return;
    }
    adopt(cursor, std::move(hold));
}

//! @details The Cursor destroys the cursor when it is destroyed, and keeps the video subsystem initialized until then.
//! If the video subsystem can't be initialized, the cursor is destroyed at once and the Cursor is empty.
//!
//! @param cursor The cursor to own, or nullptr for an empty Cursor
//! @warning   Do not call SDL_DestroyCursor on the cursor afterward.
//! @warning   The cursor must have been created since the last SDL_Quit, while the video subsystem was initialized;
//!            otherwise it can be neither set nor destroyed.
//! @warning   Don't take ownership of the default cursor; use getDefault. Destroying it does nothing.
Cursor::Cursor(SDL_Cursor *cursor) noexcept {
    if (cursor == nullptr) {
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold) {
        SDL_DestroyCursor(cursor); // Ownership was transferred
        return;
    }
    adopt(cursor, std::move(hold));
}

Cursor::Cursor(SDL_Cursor *cursor, std::uint64_t session, detail::SubsystemHold hold) noexcept
    : cursor_(cursor), session_(session), hold_(std::move(hold)) {}

// Becomes the owner of a cursor, or destroys it (before the hold goes) if there is no session.
void Cursor::adopt(SDL_Cursor *cursor, detail::SubsystemHold hold) noexcept {
    std::uint64_t session = detail::currentSession();
    if (session == 0) {
        SDL_DestroyCursor(cursor);
        return;
    }
    cursor_ = cursor;
    session_ = session;
    hold_ = std::move(hold);
}

//! @details The Cursor never destroys the cursor, and does not keep the video subsystem initialized. It is empty
//! after SDL_Quit, and is empty from the start if the cursor is nullptr or SDL isn't initialized.
//!
//! @param cursor The cursor to use, or nullptr
//! @return A Cursor that does not own the cursor.
//! @warning   The Cursor is not told when the cursor's owner destroys it, or when the video subsystem quits, which
//!            destroys every cursor. Its functions then fail (set fails), unless a new cursor happens to have the same
//!            address. Use the Cursor only while the cursor is known to exist.
Cursor Cursor::borrow(SDL_Cursor *cursor) noexcept {
    if (cursor == nullptr) {
        return Cursor();
    }
    std::uint64_t session = detail::currentSession();
    if (session == 0) {
        return Cursor();
    }
    return Cursor(cursor, session, detail::SubsystemHold());
}

//! @details The cursor is destroyed if the Cursor owns it. If it was the current cursor, the default cursor becomes
//! current. The video subsystem may quit if nothing else keeps it initialized.
Cursor::~Cursor() {
    if (owns()) {
        SDL_DestroyCursor(get());
    }
}

//! @details The other Cursor is left empty.
//!
//! @param other The Cursor to move from
Cursor::Cursor(Cursor &&other) noexcept
    : cursor_(std::exchange(other.cursor_, nullptr)), session_(std::exchange(other.session_, 0)),
      hold_(std::move(other.hold_)) {}

//! @details The cursor this Cursor owned, if any, is destroyed. The other Cursor is left empty.
//!
//! @param other The Cursor to move from
//! @return *this
Cursor &Cursor::operator=(Cursor &&other) noexcept {
    if (this != &other) {
        Cursor moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @details Use the pointer for SDL functions that Cursor doesn't provide. The Cursor still owns the cursor.
//!
//! @return The cursor; nullptr if the Cursor is empty, including after SDL_Quit.
//! @note   Do not call SDL_DestroyCursor on the pointer.
SDL_Cursor *Cursor::get() const noexcept {
    return cursor_ != nullptr && detail::isCurrentSession(session_) ? cursor_ : nullptr;
}

//! @details A Cursor that owns its cursor destroys it. An empty Cursor, or one made by borrow, getCurrent or
//! getDefault, owns nothing.
//!
//! @return true if the Cursor owns its cursor.
bool Cursor::owns() const noexcept { return get() != nullptr && detail::heldFlags(hold_) != 0; }

//! @details The Cursor is left empty, and the caller becomes responsible for destroying the cursor.
//!
//! @return The cursor; nullptr if the Cursor was empty.
//! @note   Call SDL_DestroyCursor on the returned pointer when it is no longer needed.
//! @warning   The Cursor no longer keeps the video subsystem initialized. If nothing else does, it quits, and the
//!            released cursor is destroyed with it. Keep a Subsystem or Session.
//! @warning   A Cursor made by borrow, getCurrent or getDefault does not own its cursor; don't destroy the pointer it
//!            releases.
SDL_Cursor *Cursor::release() noexcept {
    SDL_Cursor *result = get();
    cursor_ = nullptr;
    session_ = 0;
    hold_.reset(); // Last: it may quit video
    return result;
}

//! @details The new cursor is owned as by the constructor that takes an SDL_Cursor. Then the cursor this Cursor
//! owned, if any, is destroyed. Resetting to the cursor the Cursor already owns does nothing.
//!
//! @param cursor The cursor to own, or nullptr to make the Cursor empty
//! @warning   Do not call SDL_DestroyCursor on the cursor afterward.
void Cursor::reset(SDL_Cursor *cursor /* = nullptr */) noexcept {
    if (owns() && cursor == cursor_) {
        return;
    }
    // The new cursor is adopted before the old one is destroyed
    Cursor adopted(cursor);
    swap(adopted);
}

//! @details Ownership goes with the cursors.
//!
//! @param other The Cursor to exchange with
void Cursor::swap(Cursor &other) noexcept {
    std::swap(cursor_, other.cursor_);
    std::swap(session_, other.session_);
    hold_.swap(other.hold_);
}

//! @details Each frame has an image and a duration in milliseconds. A duration of 0 stops the animation on that frame,
//! so a last frame with duration 0 makes it play once. The images are copied, so they can be destroyed afterward.
//! Initializes the video subsystem if needed.
//!
//! @param frames The frames. Their surfaces must all be the same size.
//! @param count The number of frames
//! @param hotX,hotY The point in each frame that is the mouse position
//! @return The new Cursor; empty on failure (call SDL_GetError for the reason).
//! @note   If the system doesn't support animated cursors, the cursor shows the first frame.
Cursor Cursor::createAnimated(SDL_CursorFrameInfo const *frames, int count, int hotX, int hotY) {
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold) {
        return Cursor();
    }
    // SDL_CreateAnimatedCursor takes a non-const array, but only reads it.
    SDL_Cursor *cursor = SDL_CreateAnimatedCursor(const_cast<SDL_CursorFrameInfo *>(frames), count, hotX, hotY);
    if (cursor == nullptr) {
        releaseKeepingError(hold);
        return Cursor();
    }
    Cursor result;
    result.adopt(cursor, std::move(hold));
    return result;
}

//! @details The change shows at once if the cursor is visible. The cursor stays current until another one is set, or
//! until it is destroyed, when the default cursor becomes current. An empty Cursor makes set fail.
//!
//! @return true on success, false on failure; call SDL_GetError for the reason.
// SDL_SetCursor(nullptr) doesn't clear the cursor; it redraws the current one. So a Cursor that has none fails.
bool Cursor::set() const {
    SDL_Cursor *cursor = get();
    if (cursor == nullptr) {
        return SDL_InvalidParamError("cursor");
    }
    return SDL_SetCursor(cursor);
}

} // namespace Sdlx
