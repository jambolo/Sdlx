#pragma once

#include "Lifetime.h"
#include "Surface.h"

#include <SDL3/SDL.h>

#include <cstdint>

namespace Sdlx
{

//! A wrapper for an SDL_Cursor, either owning it or borrowing it.
//
//! A Cursor is one of three kinds. An empty Cursor (default-constructed, moved-from or reset) has no cursor. An owner
//! owns its cursor and destroys it with SDL_DestroyCursor when the Cursor is destroyed or given a different cursor. A
//! borrowed handle (from borrow, getCurrent or getDefault) refers to a cursor someone else owns; it never destroys the
//! cursor and holds no video subsystem.
//!
//! An owner holds the SDL video subsystem. The creating constructors initialize video if needed, and video quits with
//! the last hold, so keep a Subsystem or Library at application scope.
//!
//! Every Cursor records the SDL session it was taken in. SDL frees every cursor when SDL_Quit runs, so after that every
//! Cursor reads as empty: get() is nullptr and the destructor does nothing. No destroy call is made.
//!
//! An SDL_Cursor has no reference count, so a Cursor can be moved but not copied. If the owned cursor is the current
//! one when it is destroyed, SDL switches to the default cursor.
//!
//! The wrapper never converts implicitly to SDL_Cursor *. Call get to pass the cursor to an SDL function, or release
//! to give up ownership of it.
//!
//! @warning    Destruction that bypasses Sdlx (a raw SDL_DestroyCursor on get(), a raw SDL_QuitSubSystem) is not
//!             detected.
//! @warning    A borrowed handle is not told when its cursor is destroyed.
//! @warning    Create, use and destroy Cursors only on the main thread.

class Cursor
{
  public:
    //! Creates a cursor from an image. Initializes the video subsystem if needed and holds it while the Cursor owns
    //! the cursor. On failure, the Cursor is empty; call SDL_GetError for the reason.
    //!
    //! @param	surface		The image. SDL copies it, so it can be destroyed afterward.
    //! @param	hotX,hotY	The point in the image that is the mouse position
    //! @note   Give the surface alternate images (see Surface::addAlternateImage) for high-density displays.
    Cursor(Surface const &surface, int hotX, int hotY);

    //! Creates one of the system's cursors. Initializes the video subsystem if needed and holds it while the Cursor
    //! owns the cursor. On failure, for example when the video driver has no system cursors, the Cursor is empty; call
    //! SDL_GetError for the reason.
    //!
    //! @param	id	The system cursor
    explicit Cursor(SDL_SystemCursor id);

    //! Creates a black and white cursor from bitmaps (see SDL_CreateCursor). Initializes the video subsystem if
    //! needed and holds it while the Cursor owns the cursor. On failure, the Cursor is empty; call SDL_GetError for
    //! the reason.
    //!
    //! Each pixel is one bit, with the most significant bit leftmost, and each row is a whole number of bytes. A
    //! pixel is white where data is 0 and mask is 1, black where both are 1, and transparent where both are 0. Where
    //! data is 1 and mask is 0, it inverts the screen if the system supports that, and is black otherwise.
    //!
    //! @param	data			The color bits
    //! @param	mask			The mask bits
    //! @param	width,height	The size of the cursor. The width must be a multiple of 8.
    //! @param	hotX,hotY		The point in the cursor that is the mouse position
    Cursor(Uint8 const *data, Uint8 const *mask, int width, int height, int hotX, int hotY);

    //! Takes ownership of a cursor, and holds the video subsystem while owning it. If the video subsystem can't be
    //! held, the cursor is destroyed and the Cursor is empty.
    //!
    //! @param	cursor	The cursor to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_DestroyCursor.
    //! @warning   The cursor must have been created while video was initialized in the current session; otherwise it
    //!            can be neither set nor freed.
    //! @warning   Don't take ownership of the default cursor; use getDefault. SDL_DestroyCursor ignores it.
    explicit Cursor(SDL_Cursor *cursor = nullptr) noexcept;

    //! Returns a handle that borrows a cursor. It observes nothing (SDL cursors have no properties), never
    //! initializes or holds video, and never destroys the cursor. It reads as empty after SDL_Quit. If the cursor is
    //! nullptr, or SDL isn't initialized, the handle is empty.
    //!
    //! @param	cursor	The cursor to borrow. It may be nullptr.
    //! @warning   The handle is not told when its owner destroys the cursor or when video quits (which frees every
    //!            cursor). SDL's cursor functions then reject it (set fails) unless a new cursor has the same address.
    //!            Use a borrowed Cursor only while the cursor is known to exist.
    [[nodiscard]] static Cursor borrow(SDL_Cursor *cursor) noexcept;

    //! Destructor. Destroys the cursor if this Cursor owns it.
    ~Cursor();

    Cursor(Cursor const &) = delete;
    Cursor &operator=(Cursor const &) = delete;

    //! Move constructor. The other Cursor is left empty.
    Cursor(Cursor &&other) noexcept;

    //! Move-assignment operator.
    Cursor &operator=(Cursor &&other) noexcept;

    //! Returns the cursor, or nullptr if there is none or SDL has quit since it was taken.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_DestroyCursor on it.
    SDL_Cursor *get() const noexcept
    {
        return cursor_ != nullptr && detail::isCurrentSession(session_) ? cursor_ : nullptr;
    }

    //! Returns true if this Cursor owns its cursor, and so destroys it; false if it is empty or borrowed.
    bool owns() const noexcept { return get() != nullptr && static_cast<bool>(hold_); }

    //! Releases the cursor and returns it, or nullptr if there is none. The Cursor is left empty.
    //!
    //! @note   Ownership is transferred. The caller must call SDL_DestroyCursor on the returned pointer.
    //! @warning   If this Cursor held the last video hold, video quits and SDL frees the released cursor. Keep a
    //!            Subsystem or Library.
    //! @warning   The pointer from a borrowed handle carries no ownership; don't destroy it.
    SDL_Cursor *release() noexcept;

    //! Gains ownership of a new SDL_Cursor, destroying the old one if this Cursor owned it.
    //!
    //! @param	cursor	The SDL_Cursor to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_DestroyCursor.
    void reset(SDL_Cursor *cursor = nullptr) noexcept;

    //! Exchanges the cursors of two Cursors.
    //!
    //! @param	other	The Cursor to exchange with
    void swap(Cursor &other) noexcept;

    //! Exchanges the cursors of two Cursors. Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The Cursors to exchange
    friend void swap(Cursor &a, Cursor &b) noexcept { a.swap(b); }

    //! Returns true if there is a cursor, owned or borrowed.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Creates an animated cursor. Initializes the video subsystem if needed and holds it while the Cursor owns the
    //! cursor. On failure, the Cursor is empty; call SDL_GetError for the reason.
    //!
    //! @param	frames		The frames. Their surfaces must all be the same size. SDL copies them, so they can be
    //!						destroyed afterward.
    //! @param	count		The number of frames
    //! @param	hotX,hotY	The point in each frame that is the mouse position
    //! @note   If the system doesn't support animated cursors, the cursor shows the first frame.
    [[nodiscard]] static Cursor createAnimated(SDL_CursorFrameInfo const *frames, int count, int hotX, int hotY);

    //! Makes this the current cursor.
    //!
    //! @return false on failure (for example, when the Cursor is empty); call SDL_GetError for the reason.
    //! @note   The cursor stays current until another is set or it is destroyed, when SDL switches to the default.
    bool set() const;

    //! Returns true if this is the current cursor.
    bool isCurrent() const noexcept
    {
        SDL_Cursor *cursor = get();
        return cursor != nullptr && SDL_GetCursor() == cursor;
    }

    //! @name The mouse cursor
    //! These wrap the SDL functions that affect whichever cursor is current. A function that returns bool returns
    //! false on failure; call SDL_GetError for the reason.
    //! @{

    //! Makes the default cursor current.
    static bool setDefault() { return SDL_SetCursor(SDL_GetDefaultCursor()); }

    //! Returns a borrowed handle to the current cursor. It is empty when there is none (always with video down). It
    //! never destroys the cursor.
    //!
    //! @warning   See borrow: the handle is not told when its cursor is destroyed.
    static Cursor getCurrent() { return borrow(SDL_GetCursor()); }

    //! Returns a borrowed handle to the default cursor. It is empty when there is none (always with video down). It
    //! never destroys the cursor.
    //!
    //! @warning   See borrow: the handle is not told when video quits.
    static Cursor getDefault() { return borrow(SDL_GetDefaultCursor()); }

    //! Shows the cursor.
    static bool show() { return SDL_ShowCursor(); }

    //! Hides the cursor.
    static bool hide() { return SDL_HideCursor(); }

    //! Returns true if the cursor is shown.
    static bool isVisible() { return SDL_CursorVisible(); }

    //! @}

  private:
    //! Takes every member.
    Cursor(SDL_Cursor *cursor, std::uint64_t session, detail::SubsystemHold hold) noexcept;

    //! Becomes an owner of a non-null cursor given a non-empty hold. If SDL has no session, destroys the cursor.
    void adopt(SDL_Cursor *cursor, detail::SubsystemHold hold) noexcept;

    SDL_Cursor *cursor_ = nullptr; //!< The cursor; nullptr if empty.
    std::uint64_t session_ = 0;    //!< The session the cursor was taken in; 0 if empty.
    detail::SubsystemHold hold_;   //!< Owner only: the video hold; empty for a borrowed handle.
};

} // namespace Sdlx
