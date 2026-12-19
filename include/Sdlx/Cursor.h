#pragma once

#include "Surface.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>
#include <type_traits>

namespace Sdlx {

namespace detail {
class SubsystemHold;
struct SubsystemHoldState;
} // namespace detail

//! An image that shows the mouse position.
//!
//! Create a cursor from a Surface, from black and white bitmaps, from a set of animation frames (createAnimated), or
//! as one of the system's cursors, and make it the current cursor with set. The static functions act on whichever
//! cursor is current: they restore the default cursor, and show or hide the cursor.
//!
//! A Cursor is move-only, and destroys its cursor when it is destroyed or given a different one. If that cursor is
//! the current one, the default cursor becomes current. A Cursor made by borrow, getCurrent or getDefault uses a
//! cursor that something else owns, and never destroys it. While a Cursor owns a cursor, it keeps the video subsystem
//! initialized; the creating constructors initialize it if needed.
//!
//! After SDL_Quit, every Cursor is empty: get returns nullptr and its functions fail. A default-constructed,
//! moved-from or reset Cursor is empty too. A borrowed Cursor is not told when its cursor is destroyed, and neither is
//! any Cursor whose cursor is destroyed outside Sdlx, with SDL_DestroyCursor or SDL_QuitSubSystem: use such a Cursor
//! only while its cursor is known to exist.
//!
//! A failed constructor leaves the Cursor empty; call SDL_GetError for the reason.
//!
//! get returns the SDL_Cursor, for SDL functions that Cursor doesn't provide, and release gives up its ownership.
//!
//! @warning    Create, use and destroy Cursors only on the main thread.
//! @warning    Do not call SDL_DestroyCursor on the pointer that get returns.
//! @see SDL_Cursor, SDL_DestroyCursor
class Cursor {
  public:
    //! A cursor shape that the system provides.
    //!
    //! @see SDL_SystemCursor
    enum class System : std::underlying_type_t<SDL_SystemCursor> {
        //! Default cursor. Usually an arrow.
        DEFAULT = SDL_SYSTEM_CURSOR_DEFAULT,
        //! Text selection. Usually an I-beam.
        TEXT = SDL_SYSTEM_CURSOR_TEXT,
        //! Wait. Usually an hourglass or watch or spinning ball.
        WAIT = SDL_SYSTEM_CURSOR_WAIT,
        //! Crosshair.
        CROSSHAIR = SDL_SYSTEM_CURSOR_CROSSHAIR,
        //! Program is busy but still interactive. Usually it's WAIT with an arrow.
        PROGRESS = SDL_SYSTEM_CURSOR_PROGRESS,
        //! Double arrow pointing northwest and southeast.
        NWSE_RESIZE = SDL_SYSTEM_CURSOR_NWSE_RESIZE,
        //! Double arrow pointing northeast and southwest.
        NESW_RESIZE = SDL_SYSTEM_CURSOR_NESW_RESIZE,
        //! Double arrow pointing west and east.
        EW_RESIZE = SDL_SYSTEM_CURSOR_EW_RESIZE,
        //! Double arrow pointing north and south.
        NS_RESIZE = SDL_SYSTEM_CURSOR_NS_RESIZE,
        //! Four pointed arrow pointing north, south, east, and west.
        MOVE = SDL_SYSTEM_CURSOR_MOVE,
        //! Not permitted. Usually a slashed circle or crossbones.
        NOT_ALLOWED = SDL_SYSTEM_CURSOR_NOT_ALLOWED,
        //! Pointer that indicates a link. Usually a pointing hand.
        POINTER = SDL_SYSTEM_CURSOR_POINTER,
        //! Window resize top-left. This may be a single arrow or a double arrow like NWSE_RESIZE.
        NW_RESIZE = SDL_SYSTEM_CURSOR_NW_RESIZE,
        //! Window resize top. May be NS_RESIZE.
        N_RESIZE = SDL_SYSTEM_CURSOR_N_RESIZE,
        //! Window resize top-right. May be NESW_RESIZE.
        NE_RESIZE = SDL_SYSTEM_CURSOR_NE_RESIZE,
        //! Window resize right. May be EW_RESIZE.
        E_RESIZE = SDL_SYSTEM_CURSOR_E_RESIZE,
        //! Window resize bottom-right. May be NWSE_RESIZE.
        SE_RESIZE = SDL_SYSTEM_CURSOR_SE_RESIZE,
        //! Window resize bottom. May be NS_RESIZE.
        S_RESIZE = SDL_SYSTEM_CURSOR_S_RESIZE,
        //! Window resize bottom-left. May be NESW_RESIZE.
        SW_RESIZE = SDL_SYSTEM_CURSOR_SW_RESIZE,
        //! Window resize left. May be EW_RESIZE.
        W_RESIZE = SDL_SYSTEM_CURSOR_W_RESIZE,
        //! The number of system cursors.
        COUNT = SDL_SYSTEM_CURSOR_COUNT,
    };

    //! Creates a cursor from an image.
    //!
    //! @see SDL_CreateColorCursor
    Cursor(Surface const &surface, int hotX, int hotY);

    //! Creates one of the system's cursors.
    //!
    //! @see SDL_CreateSystemCursor
    explicit Cursor(System id);

    //! Creates a black and white cursor from bitmaps.
    //!
    //! @see SDL_CreateCursor
    Cursor(std::uint8_t const *data, std::uint8_t const *mask, int width, int height, int hotX, int hotY);

    //! Takes ownership of a cursor.
    //!
    //! @see SDL_DestroyCursor
    explicit Cursor(SDL_Cursor *cursor = nullptr) noexcept;

    //! Makes a Cursor that uses a cursor without owning it.
    [[nodiscard]] static Cursor borrow(SDL_Cursor *cursor) noexcept;

    //! Destroys the Cursor.
    //!
    //! @see SDL_DestroyCursor
    ~Cursor();

    Cursor(Cursor const &) = delete;

    //! Not allowed: a Cursor can be moved but not copied.
    Cursor &operator=(Cursor const &) = delete;

    //! Moves a Cursor.
    Cursor(Cursor &&other) noexcept;

    //! Moves a Cursor into this one.
    Cursor &operator=(Cursor &&other) noexcept;

    //! Returns the SDL_Cursor.
    SDL_Cursor *get() const noexcept;

    //! Tests whether the Cursor owns its cursor.
    bool owns() const noexcept;

    //! Gives up ownership of the cursor and returns it.
    SDL_Cursor *release() noexcept;

    //! Takes ownership of another cursor.
    void reset(SDL_Cursor *cursor = nullptr) noexcept;

    //! Exchanges the cursors of two Cursors.
    void swap(Cursor &other) noexcept;

    //! Exchanges the cursors of two Cursors.
    //!
    //! Found by argument-dependent lookup, so call it unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param a,b The Cursors to exchange
    friend void swap(Cursor &a, Cursor &b) noexcept { a.swap(b); }

    //! Tests whether the Cursor holds a cursor.
    //!
    //! A Cursor is empty if it was default-constructed, moved from or reset, or after SDL_Quit. A borrowed Cursor
    //! holds a cursor too.
    //!
    //! @return true if the Cursor holds a cursor.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Creates an animated cursor.
    //!
    //! @see SDL_CreateAnimatedCursor
    [[nodiscard]] static Cursor createAnimated(SDL_CursorFrameInfo const *frames, int count, int hotX, int hotY);

    //! Makes the cursor the current one.
    //!
    //! @see SDL_SetCursor
    bool set() const;

    //! Tests whether the cursor is the current one.
    //!
    //! An empty Cursor is never the current one.
    //!
    //! @return true if the cursor is the current one.
    //! @see SDL_GetCursor
    bool isCurrent() const noexcept {
        SDL_Cursor *cursor = get();
        return cursor != nullptr && SDL_GetCursor() == cursor;
    }

    //! @name The mouse cursor
    //! These act on whichever cursor is current, and need the video subsystem to be initialized. A function that
    //! returns bool returns false on failure; call SDL_GetError for the reason.
    //! @{

    //! Makes the default cursor the current one.
    //!
    //! Use it to go back to the system's usual cursor after set made another one current.
    //!
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetCursor, SDL_GetDefaultCursor
    static bool setDefault() { return SDL_SetCursor(SDL_GetDefaultCursor()); }

    //! Returns the current cursor.
    //!
    //! The Cursor does not own the cursor and never destroys it. It is not told when the cursor is destroyed, so use it
    //! only while the cursor is current.
    //!
    //! @return The current cursor; empty if there is none, as when the video subsystem is not initialized.
    //! @see SDL_GetCursor
    static Cursor getCurrent() { return borrow(SDL_GetCursor()); }

    //! Returns the default cursor.
    //!
    //! The Cursor does not own the cursor and never destroys it. The default cursor is destroyed when the video
    //! subsystem quits, and the Cursor is not told, so use it only while the video subsystem is initialized.
    //!
    //! @return The default cursor; empty if there is none, as when the video subsystem is not initialized.
    //! @see SDL_GetDefaultCursor
    static Cursor getDefault() { return borrow(SDL_GetDefaultCursor()); }

    //! Shows the cursor.
    //!
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_ShowCursor
    static bool show() { return SDL_ShowCursor(); }

    //! Hides the cursor.
    //!
    //! The cursor stays current, and appears again with show.
    //!
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_HideCursor
    static bool hide() { return SDL_HideCursor(); }

    //! Tests whether the cursor is shown.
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
