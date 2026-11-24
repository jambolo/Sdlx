#pragma once

#include "Surface.h"

#include <SDL3/SDL.h>

namespace Sdlx
{

//! An owning wrapper for an SDL_Cursor.
//
//! A Cursor owns at most one SDL_Cursor, and destroys it with SDL_DestroyCursor when the Cursor is destroyed or given
//! a different cursor. A default-constructed or moved-from Cursor owns nothing. If the owned cursor is the current
//! one when it is destroyed, SDL switches to the default cursor.
//!
//! An SDL_Cursor has no reference count, so a Cursor can be moved but not copied.
//!
//! The wrapper never converts implicitly to SDL_Cursor *. Call get to pass the cursor to an SDL function, or release
//! to give up ownership of it.
//!
//! @warning    SDL destroys every cursor when the video subsystem quits. Destroy or release every Cursor first.
//! @warning    Create, use and destroy Cursors only on the main thread, with the video subsystem initialized.

class Cursor
{
  public:
    //! Creates a cursor from an image. On failure, the Cursor owns nothing; call SDL_GetError for the reason.
    //!
    //! @param	surface		The image. SDL copies it, so it can be destroyed afterward.
    //! @param	hotX,hotY	The point in the image that is the mouse position
    //! @note   Give the surface alternate images (see Surface::addAlternateImage) for high-density displays.
    Cursor(Surface const &surface, int hotX, int hotY) : cursor_(SDL_CreateColorCursor(surface.get(), hotX, hotY)) {}

    //! Creates one of the system's cursors. On failure, for example when the video driver has no system cursors, the
    //! Cursor owns nothing; call SDL_GetError for the reason.
    //!
    //! @param	id	The system cursor
    explicit Cursor(SDL_SystemCursor id) : cursor_(SDL_CreateSystemCursor(id)) {}

    //! Creates a black and white cursor from bitmaps (see SDL_CreateCursor). On failure, the Cursor owns nothing;
    //! call SDL_GetError for the reason.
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

    //! Takes ownership of a cursor.
    //!
    //! @param	cursor	The cursor to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_DestroyCursor. Don't take ownership of the default
    //!            cursor (from SDL_GetDefaultCursor); SDL never destroys it.
    explicit Cursor(SDL_Cursor *cursor = nullptr) noexcept : cursor_(cursor) {}

    // Destructor.
    ~Cursor() { SDL_DestroyCursor(cursor_); }

    Cursor(Cursor const &) = delete;
    Cursor &operator=(Cursor const &) = delete;

    //! Move constructor.
    Cursor(Cursor &&other) noexcept : cursor_(other.release()) {}

    //! Move-assignment operator.
    Cursor &operator=(Cursor &&other) noexcept;

    //! Returns the owned cursor, or nullptr if there is none.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_DestroyCursor on it.
    SDL_Cursor *get() const noexcept { return cursor_; }

    //! Releases ownership of the owned SDL_Cursor and returns it, or nullptr if there is none.
    //!
    //! @note   Ownership is transferred. The caller must call SDL_DestroyCursor on the returned pointer.
    SDL_Cursor *release() noexcept;

    //! Gains ownership of a new SDL_Cursor, destroying the old one if there is one.
    //!
    //! @param	cursor	The SDL_Cursor to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_DestroyCursor.
    void reset(SDL_Cursor *cursor = nullptr) noexcept;

    //! Exchanges the SDL_Cursors of two Cursors.
    //!
    //! @param	other	The Cursor to exchange with
    void swap(Cursor &other) noexcept;

    //! Exchanges the SDL_Cursors of two Cursors. Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The Cursors to exchange
    friend void swap(Cursor &a, Cursor &b) noexcept { a.swap(b); }

    //! Returns true if a cursor is owned.
    explicit operator bool() const noexcept { return cursor_ != nullptr; }

    //! Creates an animated cursor. On failure, the Cursor owns nothing; call SDL_GetError for the reason.
    //!
    //! @param	frames		The frames. Their surfaces must all be the same size. SDL copies them, so they can be
    //!						destroyed afterward.
    //! @param	count		The number of frames
    //! @param	hotX,hotY	The point in each frame that is the mouse position
    //! @note   If the system doesn't support animated cursors, the cursor shows the first frame.
    [[nodiscard]] static Cursor createAnimated(SDL_CursorFrameInfo const *frames, int count, int hotX, int hotY);

    //! Makes this the current cursor.
    //!
    //! @return false on failure (for example, when no cursor is owned); call SDL_GetError for the reason.
    //! @note   The cursor stays current until another is set or it is destroyed, when SDL switches to the default.
    bool set() const;

    //! Returns true if this is the current cursor.
    bool isCurrent() const noexcept { return cursor_ != nullptr && SDL_GetCursor() == cursor_; }

    //! @name The mouse cursor
    //! These wrap the SDL functions that affect whichever cursor is current. A function that returns bool returns
    //! false on failure; call SDL_GetError for the reason.
    //! @{

    //! Makes the default cursor current.
    static bool setDefault() { return SDL_SetCursor(SDL_GetDefaultCursor()); }

    //! Returns the current cursor, or nullptr if there is none.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_DestroyCursor on it.
    static SDL_Cursor *getCurrent() { return SDL_GetCursor(); }

    //! Returns the default cursor, or nullptr if there is none.
    //!
    //! @note   The returned pointer is borrowed. SDL never destroys the default cursor.
    static SDL_Cursor *getDefault() { return SDL_GetDefaultCursor(); }

    //! Shows the cursor.
    static bool show() { return SDL_ShowCursor(); }

    //! Hides the cursor.
    static bool hide() { return SDL_HideCursor(); }

    //! Returns true if the cursor is shown.
    static bool isVisible() { return SDL_CursorVisible(); }

    //! @}

  private:
    SDL_Cursor *cursor_ = nullptr; // The owned cursor
};

} // namespace Sdlx
