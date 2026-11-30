#include "Cursor.h"

#include "Lifetime.h"

#include <utility>

namespace Sdlx
{

namespace
{

// Fails the creation: keeps SDL's message while the hold is released, since releasing it may quit video and clear the
// error.
void releaseKeepingError(detail::SubsystemHold &hold)
{
    char buffer[512];
    SDL_strlcpy(buffer, SDL_GetError(), sizeof(buffer));
    hold.reset();
    SDL_SetError("%s", buffer);
}

} // namespace

//! @details Initializes the video subsystem if needed and holds it while the Cursor owns the cursor. On failure, the
//! Cursor is empty; call SDL_GetError for the reason.
//!
//! @param	surface		The image. SDL copies it, so it can be destroyed afterward.
//! @param	hotX,hotY	The point in the image that is the mouse position
//! @note   Give the surface alternate images (see Surface::addAlternateImage) for high-density displays.
//!
//! @par Example
//! @code{.cpp}
//! Subsystem video(SDL_INIT_VIDEO);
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
Cursor::Cursor(Surface const &surface, int hotX, int hotY)
{
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold)
    {
        return;
    }
    SDL_Cursor *cursor = SDL_CreateColorCursor(surface.get(), hotX, hotY);
    if (cursor == nullptr)
    {
        releaseKeepingError(hold);
        return;
    }
    adopt(cursor, std::move(hold));
}

//! @details Initializes the video subsystem if needed and holds it while the Cursor owns the cursor. On failure, for
//! example when the video driver has no system cursors, the Cursor is empty; call SDL_GetError for the reason.
//!
//! @param	id	The system cursor
//!
//! @par Example
//! @code{.cpp}
//! Subsystem video(SDL_INIT_VIDEO);
//! Cursor cursor(SDL_SYSTEM_CURSOR_POINTER);
//! if (cursor)
//! {
//!     cursor.set();
//! }
//! @endcode
Cursor::Cursor(SDL_SystemCursor id)
{
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold)
    {
        return;
    }
    SDL_Cursor *cursor = SDL_CreateSystemCursor(id);
    if (cursor == nullptr)
    {
        releaseKeepingError(hold);
        return;
    }
    adopt(cursor, std::move(hold));
}

//! @details Initializes the video subsystem if needed and holds it while the Cursor owns the cursor. On failure
//! (including a null data or mask), the Cursor is empty; call SDL_GetError for the reason.
//!
//! Each pixel is one bit, with the most significant bit leftmost, and each row is a whole number of bytes. A pixel is
//! white where data is 0 and mask is 1, black where both are 1, and transparent where both are 0. Where data is 1 and
//! mask is 0, it inverts the screen if the system supports that, and is black otherwise.
//!
//! @param	data			The color bits
//! @param	mask			The mask bits
//! @param	width,height	The size of the cursor. The width must be a multiple of 8.
//! @param	hotX,hotY		The point in the cursor that is the mouse position
//!
//! @par Example
//! @code{.cpp}
//! Subsystem video(SDL_INIT_VIDEO);
//! // An 8x8 arrow: X is black, . is white and a space is transparent.
//! static char const *const rows[8] = {"X       ", "XX      ", "X.X     ", "X..X    ",
//!                                     "X...X   ", "X....X  ", "X.....X ", "XXXXXXXX"};
//! Uint8 data[8] = {};
//! Uint8 mask[8] = {};
//! for (int row = 0; row < 8; ++row)
//! {
//!     for (int col = 0; col < 8; ++col)
//!     {
//!         data[row] = static_cast<Uint8>(data[row] << 1);
//!         mask[row] = static_cast<Uint8>(mask[row] << 1);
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
Cursor::Cursor(Uint8 const *data, Uint8 const *mask, int width, int height, int hotX, int hotY)
{
    if (data == nullptr)
    {
        SDL_InvalidParamError("data");
        return;
    }
    if (mask == nullptr)
    {
        SDL_InvalidParamError("mask");
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold)
    {
        return;
    }
    SDL_Cursor *cursor = SDL_CreateCursor(data, mask, width, height, hotX, hotY);
    if (cursor == nullptr)
    {
        releaseKeepingError(hold);
        return;
    }
    adopt(cursor, std::move(hold));
}

//! @details Holds the video subsystem while owning the cursor. If the video subsystem can't be held, the cursor is
//! destroyed and the Cursor is empty.
//!
//! @param	cursor	The cursor to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_DestroyCursor.
//! @warning   The cursor must have been created while video was initialized in the current session; otherwise it can
//!            be neither set nor freed.
//! @warning   Don't take ownership of the default cursor; use getDefault. SDL_DestroyCursor ignores it.
Cursor::Cursor(SDL_Cursor *cursor) noexcept
{
    if (cursor == nullptr)
    {
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold)
    {
        SDL_DestroyCursor(cursor); // Ownership was transferred
        return;
    }
    adopt(cursor, std::move(hold));
}

Cursor::Cursor(SDL_Cursor *cursor, std::uint64_t session, detail::SubsystemHold hold) noexcept
    : cursor_(cursor), session_(session), hold_(std::move(hold))
{
}

// Becomes the owner of a cursor, or destroys it (before the hold goes) if there is no session.
void Cursor::adopt(SDL_Cursor *cursor, detail::SubsystemHold hold) noexcept
{
    std::uint64_t session = detail::currentSession();
    if (session == 0)
    {
        SDL_DestroyCursor(cursor);
        return;
    }
    cursor_ = cursor;
    session_ = session;
    hold_ = std::move(hold);
}

//! @details The handle never initializes or holds video and never destroys the cursor. It reads as empty after
//! SDL_Quit. If the cursor is nullptr, or SDL isn't initialized, the handle is empty.
//!
//! @param	cursor	The cursor to borrow. It may be nullptr.
//! @return The borrowed handle.
//! @warning   The handle is not told when its owner destroys the cursor or when video quits (which frees every
//!            cursor). SDL's cursor functions then reject it (set fails) unless a new cursor has the same address. Use
//!            a borrowed Cursor only while the cursor is known to exist.
Cursor Cursor::borrow(SDL_Cursor *cursor) noexcept
{
    if (cursor == nullptr)
    {
        return Cursor();
    }
    std::uint64_t session = detail::currentSession();
    if (session == 0)
    {
        return Cursor();
    }
    return Cursor(cursor, session, detail::SubsystemHold());
}

//! @details Wraps SDL_DestroyCursor.
Cursor::~Cursor()
{
    if (owns())
    {
        SDL_DestroyCursor(get());
    }
}

//! @details The other Cursor is left empty.
//!
//! @param	other	The Cursor to move from
Cursor::Cursor(Cursor &&other) noexcept
    : cursor_(std::exchange(other.cursor_, nullptr)), session_(std::exchange(other.session_, 0)),
      hold_(std::move(other.hold_))
{
}

//! @details The other Cursor is left empty. A cursor this Cursor owned is destroyed.
//!
//! @param	other	The Cursor to move from
//! @return *this
Cursor &Cursor::operator=(Cursor &&other) noexcept
{
    if (this != &other)
    {
        Cursor moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @return The cursor, or nullptr if there is none or SDL has quit since it was taken.
//! @note   The returned pointer is borrowed. Do not call SDL_DestroyCursor on it.
SDL_Cursor *Cursor::get() const noexcept
{
    return cursor_ != nullptr && detail::isCurrentSession(session_) ? cursor_ : nullptr;
}

//! @return Whether this Cursor owns its cursor.
bool Cursor::owns() const noexcept
{
    return get() != nullptr && detail::heldFlags(hold_) != 0;
}

//! @details The Cursor is left empty.
//!
//! @return The cursor, or nullptr if there is none.
//! @note   Ownership is transferred. The caller must call SDL_DestroyCursor on the returned pointer.
//! @warning   If this Cursor held the last video hold, video quits and SDL frees the released cursor. Keep a
//!            Subsystem or Session.
//! @warning   The pointer from a borrowed handle carries no ownership; don't destroy it.
SDL_Cursor *Cursor::release() noexcept
{
    SDL_Cursor *result = get();
    cursor_ = nullptr;
    session_ = 0;
    hold_.reset(); // Last: it may quit video
    return result;
}

//! @param	cursor	The SDL_Cursor to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_DestroyCursor.
void Cursor::reset(SDL_Cursor *cursor /* = nullptr */) noexcept
{
    if (owns() && cursor == cursor_)
    {
        return;
    }
    // The new cursor is adopted before the old one is destroyed
    Cursor adopted(cursor);
    swap(adopted);
}

//! @param	other	The Cursor to exchange with
void Cursor::swap(Cursor &other) noexcept
{
    std::swap(cursor_, other.cursor_);
    std::swap(session_, other.session_);
    hold_.swap(other.hold_);
}

//! @details Initializes the video subsystem if needed and holds it while the Cursor owns the cursor. On failure, the
//! Cursor is empty; call SDL_GetError for the reason.
//!
//! @param	frames		The frames. Their surfaces must all be the same size. SDL copies them, so they can be
//!						destroyed afterward.
//! @param	count		The number of frames
//! @param	hotX,hotY	The point in each frame that is the mouse position
//! @return The new Cursor.
//! @note   If the system doesn't support animated cursors, the cursor shows the first frame.
Cursor Cursor::createAnimated(SDL_CursorFrameInfo const *frames, int count, int hotX, int hotY)
{
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold)
    {
        return Cursor();
    }
    // SDL_CreateAnimatedCursor takes a non-const array, but only reads it.
    SDL_Cursor *cursor = SDL_CreateAnimatedCursor(const_cast<SDL_CursorFrameInfo *>(frames), count, hotX, hotY);
    if (cursor == nullptr)
    {
        releaseKeepingError(hold);
        return Cursor();
    }
    Cursor result;
    result.adopt(cursor, std::move(hold));
    return result;
}

//! @return false on failure (for example, when the Cursor is empty); call SDL_GetError for the reason.
//! @note   The cursor stays current until another is set or it is destroyed, when SDL switches to the default.
// SDL_SetCursor(nullptr) doesn't clear the cursor; it redraws the current one. So a Cursor that has none fails.
bool Cursor::set() const
{
    SDL_Cursor *cursor = get();
    if (cursor == nullptr)
    {
        return SDL_InvalidParamError("cursor");
    }
    return SDL_SetCursor(cursor);
}

} // namespace Sdlx
