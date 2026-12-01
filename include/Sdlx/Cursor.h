#pragma once

#include "Surface.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>

namespace Sdlx {

namespace detail {
class SubsystemHold;
struct SubsystemHoldState;
} // namespace detail

//! A cursor, either owned or borrowed.
//!
//! A Cursor is one of three kinds. An empty Cursor (default-constructed, moved-from or reset) has no cursor. An owner
//! owns its cursor and destroys it when the Cursor is destroyed or given a different cursor. A borrowed handle (from
//! borrow, getCurrent or getDefault) refers to a cursor someone else owns; it never destroys the cursor and holds no
//! video subsystem.
//!
//! An owner holds the video subsystem. The creating constructors initialize video if needed, and video quits with the
//! last hold, so keep a Subsystem or Session at application scope.
//!
//! Every cursor is freed when SDL_Quit runs, so after that every Cursor reads as empty: get() is nullptr and the
//! destructor does nothing.
//!
//! A cursor has no reference count, so a Cursor can be moved but not copied. If the owned cursor is the current one
//! when it is destroyed, the default cursor becomes current.
//!
//! A Cursor never converts implicitly to SDL_Cursor *. Call get for the pointer, or release to give up ownership of it.
//!
//! @warning    Destruction that bypasses Sdlx (a raw SDL_DestroyCursor on get(), a raw SDL_QuitSubSystem) is not
//!             detected.
//! @warning    A borrowed handle is not told when its cursor is destroyed.
//! @warning    Create, use and destroy Cursors only on the main thread.
//! @see SDL_Cursor, SDL_DestroyCursor

class Cursor {
  public:
    //! Creates a cursor from an image.
    //!
    //! @see SDL_CreateColorCursor
    Cursor(Surface const &surface, int hotX, int hotY);

    //! Creates one of the system's cursors.
    //!
    //! @see SDL_CreateSystemCursor
    explicit Cursor(SDL_SystemCursor id);

    //! Creates a black and white cursor from bitmaps.
    //!
    //! @see SDL_CreateCursor
    Cursor(Uint8 const *data, Uint8 const *mask, int width, int height, int hotX, int hotY);

    //! Takes ownership of a cursor.
    explicit Cursor(SDL_Cursor *cursor = nullptr) noexcept;

    //! Returns a handle that borrows a cursor.
    [[nodiscard]] static Cursor borrow(SDL_Cursor *cursor) noexcept;

    //! Destroys the cursor if this Cursor owns it.
    ~Cursor();

    //! Not allowed: a Cursor can be moved but not copied.
    Cursor(Cursor const &) = delete;

    //! Not allowed: a Cursor can be moved but not copied.
    Cursor &operator=(Cursor const &) = delete;

    //! Move constructor.
    Cursor(Cursor &&other) noexcept;

    //! Move-assignment operator.
    Cursor &operator=(Cursor &&other) noexcept;

    //! Returns the cursor, or nullptr if there is none or SDL_Quit has run since it was taken.
    SDL_Cursor *get() const noexcept;

    //! Returns true if this Cursor owns its cursor, and so destroys it; false if it is empty or borrowed.
    bool owns() const noexcept;

    //! Releases the cursor and returns it, or nullptr if there is none.
    SDL_Cursor *release() noexcept;

    //! Gains ownership of a new cursor, destroying the old one if this Cursor owned it.
    void reset(SDL_Cursor *cursor = nullptr) noexcept;

    //! Exchanges the cursors of two Cursors.
    void swap(Cursor &other) noexcept;

    //! Exchanges the cursors of two Cursors.
    //!
    //! Found by argument-dependent lookup, so call it unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param a,b The Cursors to exchange
    friend void swap(Cursor &a, Cursor &b) noexcept { a.swap(b); }

    //! Returns true if there is a cursor, owned or borrowed.
    //!
    //! @return true if there is a cursor.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Creates an animated cursor.
    //!
    //! @see SDL_CreateAnimatedCursor
    [[nodiscard]] static Cursor createAnimated(SDL_CursorFrameInfo const *frames, int count, int hotX, int hotY);

    //! Makes this the current cursor.
    //!
    //! @see SDL_SetCursor
    bool set() const;

    //! Returns true if this is the current cursor.
    //!
    //! @return true if this is the current cursor.
    //! @see SDL_GetCursor
    bool isCurrent() const noexcept {
        SDL_Cursor *cursor = get();
        return cursor != nullptr && SDL_GetCursor() == cursor;
    }

    //! @name The mouse cursor
    //! These affect whichever cursor is current. A function that returns bool returns false on failure; call
    //! SDL_GetError for the reason.
    //! @{

    //! Makes the default cursor current.
    //!
    //! @return true on success.
    //! @see SDL_SetCursor, SDL_GetDefaultCursor
    static bool setDefault() { return SDL_SetCursor(SDL_GetDefaultCursor()); }

    //! Returns a borrowed handle to the current cursor.
    //!
    //! It is empty when there is none (always with video down). It never destroys the cursor.
    //!
    //! @return The current cursor.
    //! @warning   See borrow: the handle is not told when its cursor is destroyed.
    //! @see SDL_GetCursor
    static Cursor getCurrent() { return borrow(SDL_GetCursor()); }

    //! Returns a borrowed handle to the default cursor.
    //!
    //! It is empty when there is none (always with video down). It never destroys the cursor.
    //!
    //! @return The default cursor.
    //! @warning   See borrow: the handle is not told when video quits.
    //! @see SDL_GetDefaultCursor
    static Cursor getDefault() { return borrow(SDL_GetDefaultCursor()); }

    //! Shows the cursor.
    //!
    //! @return true on success.
    //! @see SDL_ShowCursor
    static bool show() { return SDL_ShowCursor(); }

    //! Hides the cursor.
    //!
    //! @return true on success.
    //! @see SDL_HideCursor
    static bool hide() { return SDL_HideCursor(); }

    //! Returns true if the cursor is shown.
    //!
    //! @return true if the cursor is shown.
    //! @see SDL_CursorVisible
    static bool isVisible() { return SDL_CursorVisible(); }

    //! @}

  private:
    // Takes every member.
    Cursor(SDL_Cursor *cursor, std::uint64_t session, detail::SubsystemHold hold) noexcept;

    // Becomes an owner of a non-null cursor given a non-empty hold. If there is no session, destroys the cursor.
    void adopt(SDL_Cursor *cursor, detail::SubsystemHold hold) noexcept;

    SDL_Cursor *cursor_ = nullptr;                     // The cursor; nullptr if empty.
    std::uint64_t session_ = 0;                        // The session the cursor was taken in; 0 if empty.
    std::shared_ptr<detail::SubsystemHoldState> hold_; // Owner only: the video hold; empty for a borrowed handle.
};

} // namespace Sdlx
