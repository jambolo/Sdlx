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

//! A window: an owner, a borrowed handle, or empty.
//!
//! A Window is in one of three kinds. An empty Window (default-constructed, moved-from, or reset) refers to no window.
//! An owner refers to a window and destroys it when the Window is destroyed or given a different window. A borrowed
//! handle (see borrow) observes a window it never destroys and holds no video.
//!
//! An owner holds the video subsystem: the creating constructors initialize video if needed, and video quits with the
//! last hold, so keep a Subsystem or Session at application scope.
//!
//! Every Window reads as empty (get is nullptr, the destructor does nothing) once the window is destroyed by any path:
//! with its parent window (child windows and popups), when video quits, or at SDL_Quit. So a child Window may outlive
//! its parent's.
//!
//! A window has no reference count, so a Window can be moved but not copied.
//!
//! A Window never converts implicitly to SDL_Window *. Call get for the pointer, or release to give up ownership of it.
//!
//! @warning    Destruction that bypasses Sdlx (a raw SDL_DestroyWindow on get(), a raw SDL_Quit) is not detected by
//!             what depends on the window, such as a GPUDevice that claimed it.
//! @warning    Create, use and destroy Windows only on the main thread.
//! @see SDL_Window, SDL_DestroyWindow
class Window
{
  public:
    //! Creates a window.
    //!
    //! @see SDL_CreateWindow
    Window(char const *title, int width, int height, SDL_WindowFlags flags = 0);

    //! Creates a window with properties.
    //!
    //! @see SDL_CreateWindowWithProperties
    explicit Window(Properties const &props);

    //! Takes ownership of a window.
    explicit Window(SDL_Window *window = nullptr) noexcept;

    //! Returns a Window that observes a window without owning it.
    [[nodiscard]] static Window borrow(SDL_Window *window) noexcept;

    //! Lists every window as borrowed Windows.
    //!
    //! @see SDL_GetWindows
    [[nodiscard]] static std::vector<Window> getAll() noexcept;

    //! Finds a window by its ID.
    //!
    //! The result is borrowed: it never destroys the window, holds no video and reads as empty once the window is
    //! destroyed. It is empty for 0, an unknown or destroyed window ID (`Invalid window ID`) or without video.
    //!
    //! @param	id	The window ID.
    //! @return The window.
    //! @see SDL_GetWindowFromID
    [[nodiscard]] static Window fromID(SDL_WindowID id) noexcept { return Window::borrow(SDL_GetWindowFromID(id)); }

    //! Returns the window holding a mouse or keyboard grab, or an empty Window if none (no error is set).
    //!
    //! The result is borrowed: it never destroys the window, holds no video and reads as empty once the window is
    //! destroyed.
    //!
    //! @return The window holding a mouse or keyboard grab, or an empty Window if none (no error is set).
    //! @see SDL_GetGrabbedWindow
    [[nodiscard]] static Window getGrabbed() noexcept { return Window::borrow(SDL_GetGrabbedWindow()); }

    //! Destroys the window if this Window owns it and it has not already been destroyed.
    ~Window();

    //! Deleted: a window has no reference count, so a Window can't be copied.
    Window(Window const &) = delete;

    //! Deleted: a window has no reference count, so a Window can't be copied.
    //!
    //! @return Never returns; the function is deleted.
    Window &operator=(Window const &) = delete;

    //! Moves a Window, leaving the other Window empty.
    Window(Window &&other) noexcept;

    //! Move-assigns a Window, leaving the other Window empty.
    Window &operator=(Window &&other) noexcept;

    //! Returns the window, or nullptr if the Window is empty or the window has been destroyed.
    SDL_Window *get() const noexcept;

    //! Returns true if this Window owns its window.
    bool owns() const noexcept;

    //! Releases the window and returns it, or nullptr if there is none.
    SDL_Window *release() noexcept;

    //! Gains ownership of a new window, destroying the old one if there is one.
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

    //! Creates a popup window (a tooltip or a menu) with this window as its parent.
    //!
    //! @see SDL_CreatePopupWindow
    [[nodiscard]] Window createPopup(int offsetX, int offsetY, int width, int height, SDL_WindowFlags flags) const;

    //! @name Window values
    //! These get and set a window's values. A function that returns bool returns false on failure (for example, when
    //! the Window is empty); call SDL_GetError for the reason. A size or position is in screen coordinates, unless the
    //! name says pixels.
    //!
    //! Some changes, such as to the size or position, are requests that the window system may carry out later, or
    //! not at all. Call sync to wait for them.
    //! @{

    //! Returns the window's ID, or 0 on failure.
    //!
    //! Window events identify their window by this ID.
    //!
    //! @return The window's ID, or 0 on failure.
    //! @see SDL_GetWindowID
    SDL_WindowID getID() const { return SDL_GetWindowID(get()); }

    //! Returns the window's SDL_WINDOW_* flags, or 0 if the Window is empty.
    //!
    //! @return The window's SDL_WINDOW_* flags, or 0 if the Window is empty.
    //! @see SDL_GetWindowFlags
    SDL_WindowFlags getFlags() const { return SDL_GetWindowFlags(get()); }

    //! Returns the window's properties as a borrowed Properties (it never destroys them; they are destroyed with the
    //! window), or an empty Properties if the Window is empty.
    //!
    //! @return The window's properties as a borrowed Properties (it never destroys them; they are destroyed with the
    //!         window), or an empty Properties if the Window is empty.
    //! @see SDL_GetWindowProperties
    Properties getProperties() const { return Properties::borrow(SDL_GetWindowProperties(get())); }

    //! Returns the parent window as a borrowed Window.
    //!
    //! It never destroys the parent, and is empty once the parent is destroyed, and for a top-level window.
    //!
    //! @return The parent window as a borrowed Window.
    //! @see SDL_GetWindowParent
    Window getParent() const { return Window::borrow(SDL_GetWindowParent(get())); }

    //! Sets or clears the parent window.
    //!
    //! @param	parent	The new parent, or an empty Window to clear the parent
    //! @return false on failure; call SDL_GetError for the reason.
    //! @warning    This window is destroyed with the parent, after which this Window reads as empty.
    //! @see SDL_SetWindowParent
    bool setParent(Window const &parent) { return SDL_SetWindowParent(get(), parent.get()); }

    //! Sets the title.
    //!
    //! @param	title	The title, in UTF-8
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowTitle
    bool setTitle(char const *title) { return SDL_SetWindowTitle(get(), title); }

    //! Returns the title, in UTF-8, or "" if there is none or no window is owned.
    //!
    //! @return The title, in UTF-8, or "" if there is none or no window is owned.
    //! @note   The returned string belongs to the window and is valid until the title changes.
    //! @see SDL_GetWindowTitle
    char const *getTitle() const { return SDL_GetWindowTitle(get()); }

    //! Sets the icon.
    //!
    //! @param	icon	The icon. It is copied, so it can be destroyed afterward.
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowIcon
    bool setIcon(Surface const &icon) { return SDL_SetWindowIcon(get(), icon.get()); }

    //! Requests a new position.
    //!
    //! @param	x,y		The position of the window's client area, or SDL_WINDOWPOS_CENTERED or
    //!					SDL_WINDOWPOS_UNDEFINED
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowPosition
    bool setPosition(int x, int y) { return SDL_SetWindowPosition(get(), x, y); }

    //! Gets the position of the window's client area.
    //!
    //! @param	x,y		Receive the position
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetWindowPosition
    bool getPosition(int &x, int &y) const { return SDL_GetWindowPosition(get(), &x, &y); }

    //! Requests a new size of the client area.
    //!
    //! @param	width,height	The size
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowSize
    bool setSize(int width, int height) { return SDL_SetWindowSize(get(), width, height); }

    //! Gets the size of the client area.
    //!
    //! @param	width,height	Receive the size
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetWindowSize
    bool getSize(int &width, int &height) const { return SDL_GetWindowSize(get(), &width, &height); }

    //! Gets the size of the client area in pixels, which may differ from its size on a high-density display.
    //!
    //! @param	width,height	Receive the size
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetWindowSizeInPixels
    bool getSizeInPixels(int &width, int &height) const { return SDL_GetWindowSizeInPixels(get(), &width, &height); }

    //! Gets the area of the client area that is safe for interactive content, away from notches and rounded corners.
    //!
    //! @param	rect	Receives the safe area, relative to the client area
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetWindowSafeArea
    bool getSafeArea(SDL_Rect &rect) const { return SDL_GetWindowSafeArea(get(), &rect); }

    //! Sets the range of aspect ratios (width divided by height) of the client area.
    //!
    //! @param	minAspect	The minimum aspect ratio, or 0 for no minimum
    //! @param	maxAspect	The maximum aspect ratio, or 0 for no maximum
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowAspectRatio
    bool setAspectRatio(float minAspect, float maxAspect)
    {
        return SDL_SetWindowAspectRatio(get(), minAspect, maxAspect);
    }

    //! Gets the range of aspect ratios of the client area.
    //!
    //! @param	minAspect	Receives the minimum aspect ratio, or 0 for no minimum
    //! @param	maxAspect	Receives the maximum aspect ratio, or 0 for no maximum
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetWindowAspectRatio
    bool getAspectRatio(float &minAspect, float &maxAspect) const
    {
        return SDL_GetWindowAspectRatio(get(), &minAspect, &maxAspect);
    }

    //! Gets the size of the window's borders (the decorations) around the client area.
    //!
    //! @param	top,left,bottom,right	Receive the size of each border
    //! @return false on failure; call SDL_GetError for the reason.
    //! @note   This can fail, for example on platforms that don't report it, or before the window is shown.
    //! @see SDL_GetWindowBordersSize
    bool getBordersSize(int &top, int &left, int &bottom, int &right) const
    {
        return SDL_GetWindowBordersSize(get(), &top, &left, &bottom, &right);
    }

    //! Sets the minimum size of the client area.
    //!
    //! @param	width,height	The minimum size, or 0 for no minimum
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowMinimumSize
    bool setMinimumSize(int width, int height) { return SDL_SetWindowMinimumSize(get(), width, height); }

    //! Gets the minimum size of the client area.
    //!
    //! @param	width,height	Receive the minimum size
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetWindowMinimumSize
    bool getMinimumSize(int &width, int &height) const { return SDL_GetWindowMinimumSize(get(), &width, &height); }

    //! Sets the maximum size of the client area.
    //!
    //! @param	width,height	The maximum size, or 0 for no maximum
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowMaximumSize
    bool setMaximumSize(int width, int height) { return SDL_SetWindowMaximumSize(get(), width, height); }

    //! Gets the maximum size of the client area.
    //!
    //! @param	width,height	Receive the maximum size
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetWindowMaximumSize
    bool getMaximumSize(int &width, int &height) const { return SDL_GetWindowMaximumSize(get(), &width, &height); }

    //! Adds or removes the window's borders (the decorations).
    //!
    //! @param	bordered	true to add the borders
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowBordered
    bool setBordered(bool bordered) { return SDL_SetWindowBordered(get(), bordered); }

    //! Lets or prevents the user resizing the window.
    //!
    //! @param	resizable	true to let the user resize the window
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowResizable
    bool setResizable(bool resizable) { return SDL_SetWindowResizable(get(), resizable); }

    //! Keeps or stops keeping the window above other windows.
    //!
    //! @param	onTop	true to keep the window on top
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowAlwaysOnTop
    bool setAlwaysOnTop(bool onTop) { return SDL_SetWindowAlwaysOnTop(get(), onTop); }

    //! Makes the window fill or stop filling the web page (Emscripten only).
    //!
    //! @param	fill	true to fill the document
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowFillDocument
    bool setFillDocument(bool fill) { return SDL_SetWindowFillDocument(get(), fill); }

    //! Makes the window modal to its parent, or not.
    //!
    //! @param	modal	true to make the window modal
    //! @return false on failure; call SDL_GetError for the reason.
    //! @note   The window must have a parent (see setParent).
    //! @see SDL_SetWindowModal
    bool setModal(bool modal) { return SDL_SetWindowModal(get(), modal); }

    //! Lets or prevents the window getting input focus.
    //!
    //! @param	focusable	true to let the window get input focus
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowFocusable
    bool setFocusable(bool focusable) { return SDL_SetWindowFocusable(get(), focusable); }

    //! Sets the opacity.
    //!
    //! @param	opacity		The opacity, from 0 (transparent) to 1 (opaque). Values outside the range are clamped.
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowOpacity
    bool setOpacity(float opacity) { return SDL_SetWindowOpacity(get(), opacity); }

    //! Returns the opacity, from 0 (transparent) to 1 (opaque), or -1 on failure.
    //!
    //! @return The opacity, from 0 (transparent) to 1 (opaque), or -1 on failure.
    //! @see SDL_GetWindowOpacity
    float getOpacity() const { return SDL_GetWindowOpacity(get()); }

    //! Sets the shape of a window created with SDL_WINDOW_TRANSPARENT.
    //!
    //! Pixels where the shape's alpha is 0 are transparent to the user and to the mouse.
    //!
    //! @param	shape	The shape, the size of the window, or an empty Surface to remove the shape. The window keeps its
    //!					own reference to it.
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowShape
    bool setShape(Surface const &shape) { return SDL_SetWindowShape(get(), shape.get()); }

    //! Sets a callback that decides which parts of the window act as a title bar or resize borders.
    //!
    //! @param	callback		The callback, or nullptr to remove it
    //! @param	callbackData	The value passed to the callback
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowHitTest
    bool setHitTest(SDL_HitTest callback, void *callbackData)
    {
        return SDL_SetWindowHitTest(get(), callback, callbackData);
    }

    //! Sets the progress state shown on the window's taskbar button.
    //!
    //! @param	state	The progress state
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowProgressState
    bool setProgressState(SDL_ProgressState state) { return SDL_SetWindowProgressState(get(), state); }

    //! Returns the progress state shown on the window's taskbar button, or SDL_PROGRESS_STATE_INVALID on failure.
    //!
    //! @return The progress state shown on the window's taskbar button, or SDL_PROGRESS_STATE_INVALID on failure.
    //! @see SDL_GetWindowProgressState
    SDL_ProgressState getProgressState() const { return SDL_GetWindowProgressState(get()); }

    //! Sets the progress value shown on the window's taskbar button.
    //!
    //! @param	value	The progress, from 0 to 1
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowProgressValue
    bool setProgressValue(float value) { return SDL_SetWindowProgressValue(get(), value); }

    //! Returns the progress value shown on the window's taskbar button, or -1 on failure.
    //!
    //! @return The progress value shown on the window's taskbar button, or -1 on failure.
    //! @see SDL_GetWindowProgressValue
    float getProgressValue() const { return SDL_GetWindowProgressValue(get()); }

    //! @}

    //! @name Window state
    //! These show, hide, and arrange a window. They return false on failure (for example, when the Window is empty);
    //! call SDL_GetError for the reason. Most are requests that the window system may carry out later; call sync to
    //! wait for them.
    //! @{

    //! Shows the window.
    //!
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_ShowWindow
    bool show() { return SDL_ShowWindow(get()); }

    //! Hides the window.
    //!
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_HideWindow
    bool hide() { return SDL_HideWindow(get()); }

    //! Raises the window above other windows and asks for input focus.
    //!
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_RaiseWindow
    bool raise() { return SDL_RaiseWindow(get()); }

    //! Maximizes the window.
    //!
    //! Nothing happens if the window isn't resizable.
    //!
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_MaximizeWindow
    bool maximize() { return SDL_MaximizeWindow(get()); }

    //! Minimizes the window.
    //!
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_MinimizeWindow
    bool minimize() { return SDL_MinimizeWindow(get()); }

    //! Restores the size and position of a minimized or maximized window.
    //!
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_RestoreWindow
    bool restore() { return SDL_RestoreWindow(get()); }

    //! Enters or leaves fullscreen.
    //!
    //! @param	fullscreen	true to enter fullscreen
    //! @return false on failure; call SDL_GetError for the reason.
    //! @note   The fullscreen mode is the one set with setFullscreenMode, or borderless fullscreen desktop if none
    //!         is set.
    //! @see SDL_SetWindowFullscreen
    bool setFullscreen(bool fullscreen) { return SDL_SetWindowFullscreen(get(), fullscreen); }

    //! Waits for the window system to carry out the requested changes to the window's state, position, and size.
    //!
    //! @return false if the changes weren't all carried out before a timeout (see
    //!         SDL_HINT_VIDEO_SYNC_WINDOW_OPERATIONS)
    //! @see SDL_SyncWindow
    bool sync() { return SDL_SyncWindow(get()); }

    //! Requests that the user's attention be drawn to the window, for example by flashing its taskbar button.
    //!
    //! @param	operation	How to flash the window
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_FlashWindow
    bool flash(SDL_FlashOperation operation) { return SDL_FlashWindow(get(), operation); }

    //! Shows the system's window menu at a location.
    //!
    //! @param	x,y		The location, relative to the client area
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_ShowWindowSystemMenu
    bool showSystemMenu(int x, int y) { return SDL_ShowWindowSystemMenu(get(), x, y); }

    //! @}

    //! @name Input grabs
    //! These confine the keyboard and mouse to a window. A function that returns bool returns false on failure (for
    //! example, when the Window is empty); call SDL_GetError for the reason.
    //! @{

    //! Grabs or releases the keyboard, so that system shortcuts such as Alt+Tab go to the window.
    //!
    //! @param	grabbed		true to grab the keyboard
    //! @return false on failure; call SDL_GetError for the reason.
    //! @note   The keyboard is grabbed only while the window has input focus.
    //! @see SDL_SetWindowKeyboardGrab
    bool setKeyboardGrab(bool grabbed) { return SDL_SetWindowKeyboardGrab(get(), grabbed); }

    //! Returns true if the window has grabbed the keyboard.
    //!
    //! @return true if the window has grabbed the keyboard.
    //! @see SDL_GetWindowKeyboardGrab
    bool getKeyboardGrab() const { return SDL_GetWindowKeyboardGrab(get()); }

    //! Grabs or releases the mouse, confining it to the window.
    //!
    //! @param	grabbed		true to grab the mouse
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowMouseGrab
    bool setMouseGrab(bool grabbed) { return SDL_SetWindowMouseGrab(get(), grabbed); }

    //! Returns true if the window has grabbed the mouse.
    //!
    //! @return true if the window has grabbed the mouse.
    //! @see SDL_GetWindowMouseGrab
    bool getMouseGrab() const { return SDL_GetWindowMouseGrab(get()); }

    //! Confines the mouse to a rectangle in the window while the window has input focus.
    //!
    //! @param	rect	The rectangle, relative to the client area, or nullptr to remove the confinement
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowMouseRect
    bool setMouseRect(SDL_Rect const *rect) { return SDL_SetWindowMouseRect(get(), rect); }

    //! Returns the rectangle the mouse is confined to, or nullptr if there is none.
    //!
    //! @return The rectangle the mouse is confined to, or nullptr if there is none.
    //! @note   The returned rectangle belongs to the window.
    //! @see SDL_GetWindowMouseRect
    SDL_Rect const *getMouseRect() const { return SDL_GetWindowMouseRect(get()); }

    //! Sets or clears relative mouse mode for the window; returns false on failure (SDL_GetError has the reason).
    //!
    //! @param	enabled	True to enable relative mouse mode
    //! @return false on failure; call SDL_GetError for the reason.
    //! @note	The mode applies while the window has keyboard focus.
    //! @see SDL_SetWindowRelativeMouseMode
    bool setRelativeMouseMode(bool enabled) { return SDL_SetWindowRelativeMouseMode(get(), enabled); }

    //! Returns true if relative mouse mode is set for the window.
    //!
    //! @return true if relative mouse mode is set for the window.
    //! @see SDL_GetWindowRelativeMouseMode
    bool getRelativeMouseMode() const { return SDL_GetWindowRelativeMouseMode(get()); }

    //! Moves the mouse to a position in window coordinates.
    //!
    //! @see SDL_WarpMouseInWindow
    bool warpMouse(float x, float y);

    //! @}

    //! A guard that starts text input on a window and stops it; see Window::TextInput.
    class TextInput;

    //! @name Text input
    //! These are the functions for a window's text input and its input method. Start text input with a TextInput guard.
    //! A function that returns bool returns false on failure (for example, when the Window is empty); call SDL_GetError
    //! for the reason.
    //! @{

    //! Returns true if text input is active for the window.
    //!
    //! @return true if text input is active for the window.
    //! @see SDL_TextInputActive
    bool isTextInputActive() const { return SDL_TextInputActive(get()); }

    //! Dismisses the composition (pre-edit text) of the input method.
    //!
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_ClearComposition
    bool clearComposition() { return SDL_ClearComposition(get()); }

    //! Sets the area used to type Unicode text input, so the input method can place its candidate list.
    //!
    //! @param	rect	The input area, relative to the window, or nullptr to clear it
    //! @param	cursor	The cursor offset in the area
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetTextInputArea
    bool setTextInputArea(SDL_Rect const *rect, int cursor) { return SDL_SetTextInputArea(get(), rect, cursor); }

    //! Gets the area used to type Unicode text input.
    //!
    //! @param	rect	Receives the input area
    //! @param	cursor	Receives the cursor offset in the area
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetTextInputArea
    bool getTextInputArea(SDL_Rect &rect, int &cursor) const { return SDL_GetTextInputArea(get(), &rect, &cursor); }

    //! @}

    //! @name Display
    //! These relate a window to its display. A function that returns bool returns false on failure (for example, when
    //! the Window is empty); call SDL_GetError for the reason.
    //! @{

    //! Returns the display that contains the center of the window, or an empty Display on failure (for example, when
    //! the Window is empty).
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
    //! @see SDL_GetDisplayForWindow
    Display getDisplay() const { return Display(SDL_GetDisplayForWindow(get())); }

    //! Returns the number of pixels per screen coordinate, or 0 on failure.
    //!
    //! @return The number of pixels per screen coordinate, or 0 on failure.
    //! @see SDL_GetWindowPixelDensity
    float getPixelDensity() const { return SDL_GetWindowPixelDensity(get()); }

    //! Returns the scale at which the window's content should be drawn, or 0 on failure.
    //!
    //! It combines the pixel density and the display's content scale.
    //!
    //! @return The scale at which the window's content should be drawn, or 0 on failure.
    //! @see SDL_GetWindowDisplayScale
    float getDisplayScale() const { return SDL_GetWindowDisplayScale(get()); }

    //! Returns the pixel format of the window, or SDL_PIXELFORMAT_UNKNOWN on failure.
    //!
    //! @return The pixel format of the window, or SDL_PIXELFORMAT_UNKNOWN on failure.
    //! @see SDL_GetWindowPixelFormat
    SDL_PixelFormat getPixelFormat() const { return SDL_GetWindowPixelFormat(get()); }

    //! Sets the display mode used when the window is fullscreen.
    //!
    //! @param	mode	A mode from SDL_GetFullscreenDisplayModes or SDL_GetClosestFullscreenDisplayMode, or nullptr
    //!					for borderless fullscreen desktop
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowFullscreenMode
    bool setFullscreenMode(SDL_DisplayMode const *mode) { return SDL_SetWindowFullscreenMode(get(), mode); }

    //! Returns the display mode used when the window is fullscreen, or nullptr for borderless fullscreen desktop.
    //!
    //! @return The display mode used when the window is fullscreen, or nullptr for borderless fullscreen desktop.
    //! @note   The returned mode belongs to SDL.
    //! @see SDL_GetWindowFullscreenMode
    SDL_DisplayMode const *getFullscreenMode() const { return SDL_GetWindowFullscreenMode(get()); }

    //! Returns the ICC profile of the window's display.
    //!
    //! @see SDL_GetWindowICCProfile
    std::vector<Uint8> getICCProfile() const;

    //! @}

    //! @name Window surface
    //! These are the functions for drawing to the window through a surface, without a renderer. Don't use them with a
    //! renderer for the same window. A function that returns bool returns false on failure (for example, when the
    //! Window is empty); call SDL_GetError for the reason.
    //! @{

    //! Returns the window surface as a borrowed Surface (never a share), creating it if necessary, or an empty Surface
    //! on failure.
    //!
    //! Call updateSurface to show what was drawn.
    //!
    //! The Surface reads as empty once the window surface is replaced (the next getSurface after the window's size
    //! changes) or freed (destroySurface, the window's destruction, SDL_Quit). Call getSurface again after a resize.
    //!
    //! @return The window surface as a borrowed Surface (never a share), creating it if necessary, or an empty Surface
    //!         on failure.
    //! @note   Don't use it with a renderer for the same window.
    //! @see SDL_GetWindowSurface
    Surface getSurface() const { return Surface::borrow(SDL_GetWindowSurface(get())); }

    //! Returns true if the window has a surface.
    //!
    //! @return true if the window has a surface.
    //! @see SDL_WindowHasSurface
    bool hasSurface() const { return SDL_WindowHasSurface(get()); }

    //! Copies the window's surface to the screen.
    //!
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_UpdateWindowSurface
    bool updateSurface() { return SDL_UpdateWindowSurface(get()); }

    //! Copies rectangles of the window's surface to the screen.
    //!
    //! @param	rects	The rectangles to copy
    //! @param	count	The number of rectangles
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_UpdateWindowSurfaceRects
    bool updateSurfaceRects(SDL_Rect const *rects, int count)
    {
        return SDL_UpdateWindowSurfaceRects(get(), rects, count);
    }

    //! Destroys the window's surface.
    //!
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_DestroyWindowSurface
    bool destroySurface() { return SDL_DestroyWindowSurface(get()); }

    //! Sets the vertical sync of updateSurface.
    //!
    //! @param	vsync	The number of vertical refreshes per update (1 to sync with every refresh),
    //!					SDL_WINDOW_SURFACE_VSYNC_DISABLED, or SDL_WINDOW_SURFACE_VSYNC_ADAPTIVE
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowSurfaceVSync
    bool setSurfaceVSync(int vsync) { return SDL_SetWindowSurfaceVSync(get(), vsync); }

    //! Gets the vertical sync of updateSurface.
    //!
    //! @param	vsync	Receives the vertical sync (see setSurfaceVSync)
    //! @return false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetWindowSurfaceVSync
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
//! of the statement). It may outlive a moved, reset or destroyed Window. Once the window is destroyed (with its parent,
//! when video quits, at SDL_Quit) the guard is empty.
//!
//! Guards on the same window share its text input: the window stops text input when the last of them ends.
//!
//! @note   A raw SDL_StopTextInput stops text input for every guard. Each start applies its properties (the newest
//!         apply).
//! @warning    Create and end TextInputs on the main thread.
//! @see SDL_StartTextInput, SDL_StartTextInputWithProperties, SDL_StopTextInput
class Window::TextInput
{
  public:
    //! Creates an empty guard.
    TextInput() noexcept = default;

    //! Starts text input on a window.
    //!
    //! @see SDL_StartTextInput
    explicit TextInput(Window &window) noexcept;

    //! Starts text input on a window with properties.
    //!
    //! @see SDL_StartTextInputWithProperties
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
    // Returns the window, or nullptr if the guard is empty or the window has been destroyed.
    SDL_Window *get() const noexcept;
    SDL_Window *window_ = nullptr;                // The window; nullptr if empty.
    std::shared_ptr<detail::ObjectState> state_;  // The window's state block.
    std::shared_ptr<int> count_;                  // The number of guards on the window, shared with its state block.
};

} // namespace Sdlx
