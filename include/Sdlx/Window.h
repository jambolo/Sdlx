#pragma once

#include "Display.h"
#include "Properties.h"
#include "Surface.h"

#include <SDL3/SDL.h>

#include <cstddef>
#include <memory>
#include <vector>

namespace Sdlx
{

namespace detail
{
class ObjectState;
class SubsystemHold;
struct SubsystemHoldState;
} // namespace detail

//! A wrapper for an SDL_Window: an owner, a borrowed handle, or empty.
//!
//! A Window is in one of three kinds. An empty Window (default-constructed, moved-from, or reset) refers to no
//! window. An owner refers to a window and destroys it with SDL_DestroyWindow when the Window is destroyed or given a
//! different window. A borrowed handle (see borrow) observes a window it never destroys and holds no video.
//!
//! An owner holds the SDL video subsystem: the creating constructors initialize video if needed, and video quits with
//! the last hold, so keep a Subsystem or Session at application scope.
//!
//! Every Window reads as empty (get is nullptr, the destructor does nothing) once SDL destroys the window by any
//! path: with its parent window (child windows and popups), when video quits, or at SDL_Quit. So a child Window may
//! outlive its parent's.
//!
//! Unlike an SDL_Surface, an SDL_Window has no reference count, so a Window can be moved but not copied.
//!
//! The wrapper never converts implicitly to SDL_Window *. Call get to pass the window to an SDL function, or release
//! to give up ownership of it.
//!
//! @warning    Destruction that bypasses Sdlx (a raw SDL_DestroyWindow on get(), a raw SDL_Quit) is not detected by
//!             what depends on the window, such as a GPUDevice that claimed it.
//! @warning    Create, use and destroy Windows only on the main thread, as SDL requires.
class Window
{
  public:
    //! Creates a window (wraps SDL_CreateWindow).
    Window(char const *title, int width, int height, SDL_WindowFlags flags = 0);

    //! Creates a window with properties (wraps SDL_CreateWindowWithProperties).
    explicit Window(Properties const &props);

    //! Takes ownership of a window.
    explicit Window(SDL_Window *window = nullptr) noexcept;

    //! Returns a Window that observes a window without owning it.
    [[nodiscard]] static Window borrow(SDL_Window *window) noexcept;

    //! Lists every window as borrowed Windows (wraps SDL_GetWindows).
    [[nodiscard]] static std::vector<Window> getAll() noexcept;

    //! Finds a window by its ID (wraps SDL_GetWindowFromID).
    //!
    //! The result is borrowed: it never destroys the window, holds no video and reads as empty once SDL destroys the
    //! window. It is empty for 0, an unknown or destroyed window ID (`Invalid window ID`) or without video.
    //!
    //! @param	id	The window ID.
    //! @return The window.
    [[nodiscard]] static Window fromID(SDL_WindowID id) noexcept { return Window::borrow(SDL_GetWindowFromID(id)); }

    //! Returns the window holding a mouse or keyboard grab, or an empty Window if none (no error is set) (wraps
    //! SDL_GetGrabbedWindow).
    //!
    //! The result is borrowed: it never destroys the window, holds no video and reads as empty once SDL destroys the
    //! window.
    //!
    //! @return The window holding a mouse or keyboard grab, or an empty Window if none (no error is set).
    [[nodiscard]] static Window getGrabbed() noexcept { return Window::borrow(SDL_GetGrabbedWindow()); }

    //! Destroys the window if this Window owns it and SDL has not already destroyed it.
    ~Window();

    //! Deleted: an SDL_Window has no reference count, so a Window can't be copied.
    Window(Window const &) = delete;

    //! Deleted: an SDL_Window has no reference count, so a Window can't be copied.
    //!
    //! @return Never returns; the function is deleted.
    Window &operator=(Window const &) = delete;

    //! Moves a Window, leaving the other Window empty.
    Window(Window &&other) noexcept;

    //! Move-assigns a Window, leaving the other Window empty.
    Window &operator=(Window &&other) noexcept;

    //! Returns the window, or nullptr if the Window is empty or SDL has destroyed the window.
    SDL_Window *get() const noexcept;

    //! Returns true if this Window owns its window.
    bool owns() const noexcept;

    //! Releases the window and returns it, or nullptr if there is none.
    SDL_Window *release() noexcept;

    //! Gains ownership of a new SDL_Window, destroying the old one if there is one.
    void reset(SDL_Window *window = nullptr) noexcept;

    //! Exchanges the windows of two Windows.
    void swap(Window &other) noexcept;

    //! Exchanges the windows of two Windows. Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The Windows to exchange
    friend void swap(Window &a, Window &b) noexcept { a.swap(b); }

    //! Returns true if the Window refers to a live window.
    //!
    //! @return True if get is not nullptr.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Creates a popup window (a tooltip or a menu) with this window as its parent (wraps SDL_CreatePopupWindow).
    [[nodiscard]] Window createPopup(int offsetX, int offsetY, int width, int height, SDL_WindowFlags flags) const;

    //! @name Window values
    //! These wrap the SDL_Window get and set functions. A function that returns bool returns false on failure (for
    //! example, when the Window is empty); call SDL_GetError for the reason. A size or position is in screen
    //! coordinates, unless the name says pixels.
    //!
    //! Some changes, such as to the size or position, are requests that the window system may carry out later, or
    //! not at all. Call sync to wait for them.
    //! @{

    //! Returns the window's ID, or 0 on failure (wraps SDL_GetWindowID).
    //!
    //! SDL window events identify their window by this ID.
    //!
    //! @return The window's ID, or 0 on failure.
    SDL_WindowID getID() const { return SDL_GetWindowID(get()); }

    //! Returns the window's SDL_WINDOW_* flags, or 0 if the Window is empty (wraps SDL_GetWindowFlags).
    //!
    //! @return The window's SDL_WINDOW_* flags, or 0 if the Window is empty.
    SDL_WindowFlags getFlags() const { return SDL_GetWindowFlags(get()); }

    //! Returns the window's properties as a borrowed Properties (it never destroys them; they are destroyed with the
    //! window), or an empty Properties if the Window is empty (wraps SDL_GetWindowProperties).
    //!
    //! @return The window's properties as a borrowed Properties (it never destroys them; they are destroyed with the
    //!         window), or an empty Properties if the Window is empty.
    Properties getProperties() const { return Properties::borrow(SDL_GetWindowProperties(get())); }

    //! Returns the parent window as a borrowed Window (wraps SDL_GetWindowParent).
    //!
    //! It never destroys the parent, and is empty once SDL destroys the parent, and for a top-level window.
    //!
    //! @return The parent window as a borrowed Window.
    Window getParent() const { return Window::borrow(SDL_GetWindowParent(get())); }

    //! Sets or clears the parent window (wraps SDL_SetWindowParent).
    //!
    //! @param	parent	The new parent, or an empty Window to clear the parent
    //! @return false on failure; call SDL_GetError for the reason.
    //! @warning    SDL destroys this window with the parent, after which this Window reads as empty.
    bool setParent(Window const &parent) { return SDL_SetWindowParent(get(), parent.get()); }

    //! Sets the title (wraps SDL_SetWindowTitle).
    //!
    //! @param	title	The title, in UTF-8
    //! @return false on failure; call SDL_GetError for the reason.
    bool setTitle(char const *title) { return SDL_SetWindowTitle(get(), title); }

    //! Returns the title, in UTF-8, or "" if there is none or no window is owned (wraps SDL_GetWindowTitle).
    //!
    //! @return The title, in UTF-8, or "" if there is none or no window is owned.
    //! @note   The returned string belongs to the window and is valid until the title changes.
    char const *getTitle() const { return SDL_GetWindowTitle(get()); }

    //! Sets the icon (wraps SDL_SetWindowIcon).
    //!
    //! @param	icon	The icon. SDL copies it, so it can be destroyed afterward.
    //! @return false on failure; call SDL_GetError for the reason.
    bool setIcon(Surface const &icon) { return SDL_SetWindowIcon(get(), icon.get()); }

    //! Requests a new position (wraps SDL_SetWindowPosition).
    //!
    //! @param	x,y		The position of the window's client area, or SDL_WINDOWPOS_CENTERED or
    //!					SDL_WINDOWPOS_UNDEFINED
    //! @return false on failure; call SDL_GetError for the reason.
    bool setPosition(int x, int y) { return SDL_SetWindowPosition(get(), x, y); }

    //! Gets the position of the window's client area (wraps SDL_GetWindowPosition).
    //!
    //! @param	x,y		Receive the position
    //! @return false on failure; call SDL_GetError for the reason.
    bool getPosition(int &x, int &y) const { return SDL_GetWindowPosition(get(), &x, &y); }

    //! Requests a new size of the client area (wraps SDL_SetWindowSize).
    //!
    //! @param	width,height	The size
    //! @return false on failure; call SDL_GetError for the reason.
    bool setSize(int width, int height) { return SDL_SetWindowSize(get(), width, height); }

    //! Gets the size of the client area (wraps SDL_GetWindowSize).
    //!
    //! @param	width,height	Receive the size
    //! @return false on failure; call SDL_GetError for the reason.
    bool getSize(int &width, int &height) const { return SDL_GetWindowSize(get(), &width, &height); }

    //! Gets the size of the client area in pixels, which may differ from its size on a high-density display (wraps
    //! SDL_GetWindowSizeInPixels).
    //!
    //! @param	width,height	Receive the size
    //! @return false on failure; call SDL_GetError for the reason.
    bool getSizeInPixels(int &width, int &height) const { return SDL_GetWindowSizeInPixels(get(), &width, &height); }

    //! Gets the area of the client area that is safe for interactive content, away from notches and rounded corners
    //! (wraps SDL_GetWindowSafeArea).
    //!
    //! @param	rect	Receives the safe area, relative to the client area
    //! @return false on failure; call SDL_GetError for the reason.
    bool getSafeArea(SDL_Rect &rect) const { return SDL_GetWindowSafeArea(get(), &rect); }

    //! Sets the range of aspect ratios (width divided by height) of the client area (wraps SDL_SetWindowAspectRatio).
    //!
    //! @param	minAspect	The minimum aspect ratio, or 0 for no minimum
    //! @param	maxAspect	The maximum aspect ratio, or 0 for no maximum
    //! @return false on failure; call SDL_GetError for the reason.
    bool setAspectRatio(float minAspect, float maxAspect)
    {
        return SDL_SetWindowAspectRatio(get(), minAspect, maxAspect);
    }

    //! Gets the range of aspect ratios of the client area (wraps SDL_GetWindowAspectRatio).
    //!
    //! @param	minAspect	Receives the minimum aspect ratio, or 0 for no minimum
    //! @param	maxAspect	Receives the maximum aspect ratio, or 0 for no maximum
    //! @return false on failure; call SDL_GetError for the reason.
    bool getAspectRatio(float &minAspect, float &maxAspect) const
    {
        return SDL_GetWindowAspectRatio(get(), &minAspect, &maxAspect);
    }

    //! Gets the size of the window's borders (the decorations) around the client area (wraps SDL_GetWindowBordersSize).
    //!
    //! @param	top,left,bottom,right	Receive the size of each border
    //! @return false on failure; call SDL_GetError for the reason.
    //! @note   This can fail, for example on platforms that don't report it, or before the window is shown.
    bool getBordersSize(int &top, int &left, int &bottom, int &right) const
    {
        return SDL_GetWindowBordersSize(get(), &top, &left, &bottom, &right);
    }

    //! Sets the minimum size of the client area (wraps SDL_SetWindowMinimumSize).
    //!
    //! @param	width,height	The minimum size, or 0 for no minimum
    //! @return false on failure; call SDL_GetError for the reason.
    bool setMinimumSize(int width, int height) { return SDL_SetWindowMinimumSize(get(), width, height); }

    //! Gets the minimum size of the client area (wraps SDL_GetWindowMinimumSize).
    //!
    //! @param	width,height	Receive the minimum size
    //! @return false on failure; call SDL_GetError for the reason.
    bool getMinimumSize(int &width, int &height) const { return SDL_GetWindowMinimumSize(get(), &width, &height); }

    //! Sets the maximum size of the client area (wraps SDL_SetWindowMaximumSize).
    //!
    //! @param	width,height	The maximum size, or 0 for no maximum
    //! @return false on failure; call SDL_GetError for the reason.
    bool setMaximumSize(int width, int height) { return SDL_SetWindowMaximumSize(get(), width, height); }

    //! Gets the maximum size of the client area (wraps SDL_GetWindowMaximumSize).
    //!
    //! @param	width,height	Receive the maximum size
    //! @return false on failure; call SDL_GetError for the reason.
    bool getMaximumSize(int &width, int &height) const { return SDL_GetWindowMaximumSize(get(), &width, &height); }

    //! Adds or removes the window's borders (the decorations) (wraps SDL_SetWindowBordered).
    //!
    //! @param	bordered	true to add the borders
    //! @return false on failure; call SDL_GetError for the reason.
    bool setBordered(bool bordered) { return SDL_SetWindowBordered(get(), bordered); }

    //! Lets or prevents the user resizing the window (wraps SDL_SetWindowResizable).
    //!
    //! @param	resizable	true to let the user resize the window
    //! @return false on failure; call SDL_GetError for the reason.
    bool setResizable(bool resizable) { return SDL_SetWindowResizable(get(), resizable); }

    //! Keeps or stops keeping the window above other windows (wraps SDL_SetWindowAlwaysOnTop).
    //!
    //! @param	onTop	true to keep the window on top
    //! @return false on failure; call SDL_GetError for the reason.
    bool setAlwaysOnTop(bool onTop) { return SDL_SetWindowAlwaysOnTop(get(), onTop); }

    //! Makes the window fill or stop filling the web page (Emscripten only) (wraps SDL_SetWindowFillDocument).
    //!
    //! @param	fill	true to fill the document
    //! @return false on failure; call SDL_GetError for the reason.
    bool setFillDocument(bool fill) { return SDL_SetWindowFillDocument(get(), fill); }

    //! Makes the window modal to its parent, or not (wraps SDL_SetWindowModal).
    //!
    //! @param	modal	true to make the window modal
    //! @return false on failure; call SDL_GetError for the reason.
    //! @note   The window must have a parent (see setParent).
    bool setModal(bool modal) { return SDL_SetWindowModal(get(), modal); }

    //! Lets or prevents the window getting input focus (wraps SDL_SetWindowFocusable).
    //!
    //! @param	focusable	true to let the window get input focus
    //! @return false on failure; call SDL_GetError for the reason.
    bool setFocusable(bool focusable) { return SDL_SetWindowFocusable(get(), focusable); }

    //! Sets the opacity (wraps SDL_SetWindowOpacity).
    //!
    //! @param	opacity		The opacity, from 0 (transparent) to 1 (opaque). Values outside the range are clamped.
    //! @return false on failure; call SDL_GetError for the reason.
    bool setOpacity(float opacity) { return SDL_SetWindowOpacity(get(), opacity); }

    //! Returns the opacity, from 0 (transparent) to 1 (opaque), or -1 on failure (wraps SDL_GetWindowOpacity).
    //!
    //! @return The opacity, from 0 (transparent) to 1 (opaque), or -1 on failure.
    float getOpacity() const { return SDL_GetWindowOpacity(get()); }

    //! Sets the shape of a window created with SDL_WINDOW_TRANSPARENT (wraps SDL_SetWindowShape).
    //!
    //! Pixels where the shape's alpha is 0 are transparent to the user and to the mouse.
    //!
    //! @param	shape	The shape, the size of the window, or an empty Surface to remove the shape. SDL
    //!					keeps its own reference to it.
    //! @return false on failure; call SDL_GetError for the reason.
    bool setShape(Surface const &shape) { return SDL_SetWindowShape(get(), shape.get()); }

    //! Sets a callback that decides which parts of the window act as a title bar or resize borders (wraps
    //! SDL_SetWindowHitTest).
    //!
    //! @param	callback		The callback, or nullptr to remove it
    //! @param	callbackData	The value passed to the callback
    //! @return false on failure; call SDL_GetError for the reason.
    bool setHitTest(SDL_HitTest callback, void *callbackData)
    {
        return SDL_SetWindowHitTest(get(), callback, callbackData);
    }

    //! Sets the progress state shown on the window's taskbar button (wraps SDL_SetWindowProgressState).
    //!
    //! @param	state	The progress state
    //! @return false on failure; call SDL_GetError for the reason.
    bool setProgressState(SDL_ProgressState state) { return SDL_SetWindowProgressState(get(), state); }

    //! Returns the progress state shown on the window's taskbar button, or SDL_PROGRESS_STATE_INVALID on failure (wraps
    //! SDL_GetWindowProgressState).
    //!
    //! @return The progress state shown on the window's taskbar button, or SDL_PROGRESS_STATE_INVALID on failure.
    SDL_ProgressState getProgressState() const { return SDL_GetWindowProgressState(get()); }

    //! Sets the progress value shown on the window's taskbar button (wraps SDL_SetWindowProgressValue).
    //!
    //! @param	value	The progress, from 0 to 1
    //! @return false on failure; call SDL_GetError for the reason.
    bool setProgressValue(float value) { return SDL_SetWindowProgressValue(get(), value); }

    //! Returns the progress value shown on the window's taskbar button, or -1 on failure (wraps
    //! SDL_GetWindowProgressValue).
    //!
    //! @return The progress value shown on the window's taskbar button, or -1 on failure.
    float getProgressValue() const { return SDL_GetWindowProgressValue(get()); }

    //! @}

    //! @name Window state
    //! These wrap the SDL functions that show, hide, and arrange a window. They return false on failure (for example,
    //! when the Window is empty); call SDL_GetError for the reason. Most are requests that the window system may carry
    //! out later; call sync to wait for them.
    //! @{

    //! Shows the window (wraps SDL_ShowWindow).
    //!
    //! @return false on failure; call SDL_GetError for the reason.
    bool show() { return SDL_ShowWindow(get()); }

    //! Hides the window (wraps SDL_HideWindow).
    //!
    //! @return false on failure; call SDL_GetError for the reason.
    bool hide() { return SDL_HideWindow(get()); }

    //! Raises the window above other windows and asks for input focus (wraps SDL_RaiseWindow).
    //!
    //! @return false on failure; call SDL_GetError for the reason.
    bool raise() { return SDL_RaiseWindow(get()); }

    //! Maximizes the window (wraps SDL_MaximizeWindow).
    //!
    //! Nothing happens if the window isn't resizable.
    //!
    //! @return false on failure; call SDL_GetError for the reason.
    bool maximize() { return SDL_MaximizeWindow(get()); }

    //! Minimizes the window (wraps SDL_MinimizeWindow).
    //!
    //! @return false on failure; call SDL_GetError for the reason.
    bool minimize() { return SDL_MinimizeWindow(get()); }

    //! Restores the size and position of a minimized or maximized window (wraps SDL_RestoreWindow).
    //!
    //! @return false on failure; call SDL_GetError for the reason.
    bool restore() { return SDL_RestoreWindow(get()); }

    //! Enters or leaves fullscreen (wraps SDL_SetWindowFullscreen).
    //!
    //! @param	fullscreen	true to enter fullscreen
    //! @return false on failure; call SDL_GetError for the reason.
    //! @note   The fullscreen mode is the one set with setFullscreenMode, or borderless fullscreen desktop if none
    //!         is set.
    bool setFullscreen(bool fullscreen) { return SDL_SetWindowFullscreen(get(), fullscreen); }

    //! Waits for the window system to carry out the requested changes to the window's state, position, and size (wraps
    //! SDL_SyncWindow).
    //!
    //! @return false if the changes weren't all carried out before a timeout (see
    //!         SDL_HINT_VIDEO_SYNC_WINDOW_OPERATIONS)
    bool sync() { return SDL_SyncWindow(get()); }

    //! Requests that the user's attention be drawn to the window, for example by flashing its taskbar button (wraps
    //! SDL_FlashWindow).
    //!
    //! @param	operation	How to flash the window
    //! @return false on failure; call SDL_GetError for the reason.
    bool flash(SDL_FlashOperation operation) { return SDL_FlashWindow(get(), operation); }

    //! Shows the system's window menu at a location (wraps SDL_ShowWindowSystemMenu).
    //!
    //! @param	x,y		The location, relative to the client area
    //! @return false on failure; call SDL_GetError for the reason.
    bool showSystemMenu(int x, int y) { return SDL_ShowWindowSystemMenu(get(), x, y); }

    //! @}

    //! @name Input grabs
    //! These wrap the SDL functions that confine the keyboard and mouse to a window. A function that returns bool
    //! returns false on failure (for example, when the Window is empty); call SDL_GetError for the reason.
    //! @{

    //! Grabs or releases the keyboard, so that system shortcuts such as Alt+Tab go to the window (wraps
    //! SDL_SetWindowKeyboardGrab).
    //!
    //! @param	grabbed		true to grab the keyboard
    //! @return false on failure; call SDL_GetError for the reason.
    //! @note   The keyboard is grabbed only while the window has input focus.
    bool setKeyboardGrab(bool grabbed) { return SDL_SetWindowKeyboardGrab(get(), grabbed); }

    //! Returns true if the window has grabbed the keyboard (wraps SDL_GetWindowKeyboardGrab).
    //!
    //! @return true if the window has grabbed the keyboard.
    bool getKeyboardGrab() const { return SDL_GetWindowKeyboardGrab(get()); }

    //! Grabs or releases the mouse, confining it to the window (wraps SDL_SetWindowMouseGrab).
    //!
    //! @param	grabbed		true to grab the mouse
    //! @return false on failure; call SDL_GetError for the reason.
    bool setMouseGrab(bool grabbed) { return SDL_SetWindowMouseGrab(get(), grabbed); }

    //! Returns true if the window has grabbed the mouse (wraps SDL_GetWindowMouseGrab).
    //!
    //! @return true if the window has grabbed the mouse.
    bool getMouseGrab() const { return SDL_GetWindowMouseGrab(get()); }

    //! Confines the mouse to a rectangle in the window while the window has input focus (wraps SDL_SetWindowMouseRect).
    //!
    //! @param	rect	The rectangle, relative to the client area, or nullptr to remove the confinement
    //! @return false on failure; call SDL_GetError for the reason.
    bool setMouseRect(SDL_Rect const *rect) { return SDL_SetWindowMouseRect(get(), rect); }

    //! Returns the rectangle the mouse is confined to, or nullptr if there is none (wraps SDL_GetWindowMouseRect).
    //!
    //! @return The rectangle the mouse is confined to, or nullptr if there is none.
    //! @note   The returned rectangle belongs to the window.
    SDL_Rect const *getMouseRect() const { return SDL_GetWindowMouseRect(get()); }

    //! Sets or clears relative mouse mode for the window; returns false on failure (SDL_GetError has the reason) (wraps
    //! SDL_SetWindowRelativeMouseMode).
    //!
    //! @param	enabled	True to enable relative mouse mode
    //! @return false on failure; call SDL_GetError for the reason.
    //! @note	SDL applies the mode while the window has keyboard focus.
    bool setRelativeMouseMode(bool enabled) { return SDL_SetWindowRelativeMouseMode(get(), enabled); }

    //! Returns true if relative mouse mode is set for the window (wraps SDL_GetWindowRelativeMouseMode).
    //!
    //! @return true if relative mouse mode is set for the window.
    bool getRelativeMouseMode() const { return SDL_GetWindowRelativeMouseMode(get()); }

    //! Moves the mouse to a position in window coordinates (wraps SDL_WarpMouseInWindow).
    bool warpMouse(float x, float y);

    //! @}

    //! A guard that starts text input on a window and stops it; see Window::TextInput.
    class TextInput;

    //! @name Text input
    //! These wrap the SDL functions for a window's text input and its input method. Start text input with a
    //! TextInput guard. A function that returns bool returns false on failure (for example, when the Window is
    //! empty); call SDL_GetError for the reason.
    //! @{

    //! Returns true if text input is active for the window (wraps SDL_TextInputActive).
    //!
    //! @return true if text input is active for the window.
    bool isTextInputActive() const { return SDL_TextInputActive(get()); }

    //! Dismisses the composition (pre-edit text) of the input method (wraps SDL_ClearComposition).
    //!
    //! @return false on failure; call SDL_GetError for the reason.
    bool clearComposition() { return SDL_ClearComposition(get()); }

    //! Sets the area used to type Unicode text input, so the input method can place its candidate list (wraps
    //! SDL_SetTextInputArea).
    //!
    //! @param	rect	The input area, relative to the window, or nullptr to clear it
    //! @param	cursor	The cursor offset in the area
    //! @return false on failure; call SDL_GetError for the reason.
    bool setTextInputArea(SDL_Rect const *rect, int cursor) { return SDL_SetTextInputArea(get(), rect, cursor); }

    //! Gets the area used to type Unicode text input (wraps SDL_GetTextInputArea).
    //!
    //! @param	rect	Receives the input area
    //! @param	cursor	Receives the cursor offset in the area
    //! @return false on failure; call SDL_GetError for the reason.
    bool getTextInputArea(SDL_Rect &rect, int &cursor) const { return SDL_GetTextInputArea(get(), &rect, &cursor); }

    //! @}

    //! @name Display
    //! These wrap the SDL functions that relate a window to its display. A function that returns bool returns false
    //! on failure (for example, when the Window is empty); call SDL_GetError for the reason.
    //! @{

    //! Returns the display that contains the center of the window, or an empty Display on failure (for example, when
    //! the Window is empty) (wraps SDL_GetDisplayForWindow).
    //!
    //! @return The display that contains the center of the window, or an empty Display on failure (for example, when
    //!         the Window is empty).
    //!
    //! @par Example
    //! @code{.cpp}
    //! Subsystem video(SDL_INIT_VIDEO);
    //! Window window("My Window", 640, 480);
    //! if (window)
    //! {
    //!     SDL_Log("Window created on display '%s'", window.getDisplay().getName().c_str());
    //! }
    //! @endcode
    Display getDisplay() const { return Display(SDL_GetDisplayForWindow(get())); }

    //! Returns the number of pixels per screen coordinate, or 0 on failure (wraps SDL_GetWindowPixelDensity).
    //!
    //! @return The number of pixels per screen coordinate, or 0 on failure.
    float getPixelDensity() const { return SDL_GetWindowPixelDensity(get()); }

    //! Returns the scale at which the window's content should be drawn, or 0 on failure (wraps
    //! SDL_GetWindowDisplayScale).
    //!
    //! It combines the pixel density and the display's content scale.
    //!
    //! @return The scale at which the window's content should be drawn, or 0 on failure.
    float getDisplayScale() const { return SDL_GetWindowDisplayScale(get()); }

    //! Returns the pixel format of the window, or SDL_PIXELFORMAT_UNKNOWN on failure (wraps SDL_GetWindowPixelFormat).
    //!
    //! @return The pixel format of the window, or SDL_PIXELFORMAT_UNKNOWN on failure.
    SDL_PixelFormat getPixelFormat() const { return SDL_GetWindowPixelFormat(get()); }

    //! Sets the display mode used when the window is fullscreen (wraps SDL_SetWindowFullscreenMode).
    //!
    //! @param	mode	A mode from SDL_GetFullscreenDisplayModes or SDL_GetClosestFullscreenDisplayMode, or nullptr
    //!					for borderless fullscreen desktop
    //! @return false on failure; call SDL_GetError for the reason.
    bool setFullscreenMode(SDL_DisplayMode const *mode) { return SDL_SetWindowFullscreenMode(get(), mode); }

    //! Returns the display mode used when the window is fullscreen, or nullptr for borderless fullscreen desktop (wraps
    //! SDL_GetWindowFullscreenMode).
    //!
    //! @return The display mode used when the window is fullscreen, or nullptr for borderless fullscreen desktop.
    //! @note   The returned mode belongs to SDL.
    SDL_DisplayMode const *getFullscreenMode() const { return SDL_GetWindowFullscreenMode(get()); }

    //! Returns the ICC profile of the window's display (wraps SDL_GetWindowICCProfile).
    std::vector<Uint8> getICCProfile() const;

    //! @}

    //! @name Window surface
    //! These wrap the SDL functions for drawing to the window through a surface, without a renderer. Don't use them
    //! with an SDL_Renderer for the same window. A function that returns bool returns false on failure (for example,
    //! when the Window is empty); call SDL_GetError for the reason.
    //! @{

    //! Returns the window surface as a borrowed Surface (never a share), creating it if necessary, or an empty Surface
    //! on failure (wraps SDL_GetWindowSurface).
    //!
    //! Call updateSurface to show what was drawn.
    //!
    //! The Surface reads as empty once SDL replaces the window surface (the next getSurface after the window's size
    //! changes) or frees it (destroySurface, the window's destruction, SDL_Quit). Call getSurface again after a
    //! resize.
    //!
    //! @return The window surface as a borrowed Surface (never a share), creating it if necessary, or an empty Surface
    //!         on failure.
    //! @note   Don't use it with an SDL_Renderer for the same window.
    Surface getSurface() const { return Surface::borrow(SDL_GetWindowSurface(get())); }

    //! Returns true if the window has a surface (wraps SDL_WindowHasSurface).
    //!
    //! @return true if the window has a surface.
    bool hasSurface() const { return SDL_WindowHasSurface(get()); }

    //! Copies the window's surface to the screen (wraps SDL_UpdateWindowSurface).
    //!
    //! @return false on failure; call SDL_GetError for the reason.
    bool updateSurface() { return SDL_UpdateWindowSurface(get()); }

    //! Copies rectangles of the window's surface to the screen (wraps SDL_UpdateWindowSurfaceRects).
    //!
    //! @param	rects	The rectangles to copy
    //! @param	count	The number of rectangles
    //! @return false on failure; call SDL_GetError for the reason.
    bool updateSurfaceRects(SDL_Rect const *rects, int count)
    {
        return SDL_UpdateWindowSurfaceRects(get(), rects, count);
    }

    //! Destroys the window's surface (wraps SDL_DestroyWindowSurface).
    //!
    //! @return false on failure; call SDL_GetError for the reason.
    bool destroySurface() { return SDL_DestroyWindowSurface(get()); }

    //! Sets the vertical sync of updateSurface (wraps SDL_SetWindowSurfaceVSync).
    //!
    //! @param	vsync	The number of vertical refreshes per update (1 to sync with every refresh),
    //!					SDL_WINDOW_SURFACE_VSYNC_DISABLED, or SDL_WINDOW_SURFACE_VSYNC_ADAPTIVE
    //! @return false on failure; call SDL_GetError for the reason.
    bool setSurfaceVSync(int vsync) { return SDL_SetWindowSurfaceVSync(get(), vsync); }

    //! Gets the vertical sync of updateSurface (wraps SDL_GetWindowSurfaceVSync).
    //!
    //! @param	vsync	Receives the vertical sync (see setSurfaceVSync)
    //! @return false on failure; call SDL_GetError for the reason.
    bool getSurfaceVSync(int &vsync) const { return SDL_GetWindowSurfaceVSync(get(), &vsync); }

    //! @}

  private:
    Window(SDL_Window *window, std::shared_ptr<detail::ObjectState> state, detail::SubsystemHold hold) noexcept;
    void adopt(SDL_Window *window, detail::SubsystemHold hold) noexcept;
    void destroy() noexcept;
    // Runs the pre-destroy steps of every descendant window, deepest first.
    void runDescendantSteps() noexcept;

    SDL_Window *window_ = nullptr;               // The window; nullptr if empty.
    std::shared_ptr<detail::ObjectState> state_; // The window's state block; nullptr if empty.
    std::shared_ptr<detail::SubsystemHoldState> hold_; // Owner only: the video hold; empty for a borrowed handle.
};

//! A guard that starts text input on a window and stops it when the last guard on the window ends.
//!
//! A TextInput is a guard, made only from a non-const lvalue Window (a temporary's window would be destroyed at the end
//! of the statement). It may outlive a moved, reset or destroyed Window. Once SDL destroys the window (with its parent,
//! when video quits, at SDL_Quit) the guard is empty.
//!
//! Guards on the same window share its text input: the window stops text input when the last of them ends. It wraps
//! SDL_StartTextInput, SDL_StartTextInputWithProperties and SDL_StopTextInput.
//!
//! @note   A raw SDL_StopTextInput stops text input for every guard. Each start applies its properties (the newest
//!         apply).
//! @warning    Create and end TextInputs on the main thread.
class Window::TextInput
{
  public:
    //! Creates an empty guard.
    TextInput() noexcept = default;

    //! Starts text input on a window (wraps SDL_StartTextInput).
    explicit TextInput(Window &window) noexcept;

    //! Starts text input on a window with properties (wraps SDL_StartTextInputWithProperties).
    TextInput(Window &window, Properties const &props) noexcept;

    //! Deleted: a temporary's window would be destroyed at the end of the statement.
    //!
    //! @param	window	The window
    TextInput(Window &&window) = delete;

    //! Deleted: a temporary's window would be destroyed at the end of the statement.
    //!
    //! @param	window	The window
    //! @param	props	The text input properties
    TextInput(Window &&window, Properties const &props) = delete;

    //! Deleted: a guard cannot be copied.
    TextInput(TextInput const &) = delete;

    //! Deleted: a guard cannot be copied.
    //!
    //! @return Never returns; the function is deleted.
    TextInput &operator=(TextInput const &) = delete;

    //! Moves a guard, leaving the other guard empty.
    TextInput(TextInput &&other) noexcept;

    //! Move-assigns a guard, ending this guard first.
    TextInput &operator=(TextInput &&other) noexcept;

    //! Ends the guard.
    ~TextInput();

    //! Returns true if the guard is active.
    explicit operator bool() const noexcept;

    //! Ends the guard.
    void end() noexcept;

  private:
    // Returns the window, or nullptr if the guard is empty or SDL has destroyed the window.
    SDL_Window *get() const noexcept;
    SDL_Window *window_ = nullptr;                // The window; nullptr if empty.
    std::shared_ptr<detail::ObjectState> state_;  // The window's state block.
    std::shared_ptr<int> count_;                  // The number of guards on the window, shared with its state block.
};

} // namespace Sdlx
