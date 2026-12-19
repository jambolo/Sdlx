#pragma once

#include "Display.h"
#include "Enums.h"
#include "Properties.h"
#include "Surface.h"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <type_traits>
#include <vector>

namespace Sdlx {

namespace detail {
class ObjectState;
class SubsystemHold;
struct SubsystemHoldState;
} // namespace detail

//! A window on the screen.
//!
//! A window shows what an application draws and receives the user's input. Create one with a title, a size and
//! Window::Flags, or from Properties for more options, then draw to it with a Renderer, a GPUDevice that claims
//! it, or its surface (getSurface). Its functions get and set its size, position, title and other values, show, hide
//! and arrange it, confine the keyboard and mouse to it, and start text input on it (TextInput). Events name a window
//! by its ID (getID); fromID finds the Window for an ID.
//!
//! A window can have a parent: a popup (createPopup) always has one, and setParent gives one to any window. Such a
//! child window is destroyed with its parent, and its Window then becomes empty:
//!
//! @code{.cpp}
//! Window parent("Editor", 800, 600);
//! Window menu = parent.createPopup(20, 20, 160, 200, Window::Flags::POPUP_MENU);
//! parent.reset(); // destroys the popup too
//! if (!menu)
//! {
//!     SDL_Log("The menu was destroyed with its parent");
//! }
//! @endcode
//!
//! A Window is move-only, and destroys its window when it is destroyed or given a different one. A Window made by
//! borrow, or returned by fromID, getAll, getGrabbed, getParent and the focus functions of Keyboard and Mouse, uses a
//! window that something else owns, and never destroys it. While a Window owns a window, it keeps the video subsystem
//! initialized; the creating constructors initialize it if needed.
//!
//! Every Window, owning or not, becomes empty when its window is destroyed, for example with its parent or by
//! SDL_Quit: get returns nullptr and its functions fail. A default-constructed, moved-from or reset Window is empty
//! too.
//!
//! A failed constructor leaves the Window empty; call SDL_GetError for the reason.
//!
//! get returns the SDL_Window, for SDL functions that Window doesn't provide, and release gives up its ownership.
//!
//! @warning    Create, use and destroy Windows only on the main thread.
//! @warning    Do not call SDL_DestroyWindow on the pointer that get returns, or SDL_Quit directly (use a Session).
//!             Objects that depend on the window, such as a GPUDevice that claimed it, are then not released first.
//! @see SDL_Window, SDL_DestroyWindow
class Window {
  public:
    //! The position that centers the window on the primary display.
    //!
    //! @see SDL_WINDOWPOS_CENTERED
    static constexpr int POSITION_CENTERED = SDL_WINDOWPOS_CENTERED;

    //! The position that lets the window system choose where the window goes.
    //!
    //! @see SDL_WINDOWPOS_UNDEFINED
    static constexpr int POSITION_UNDEFINED = SDL_WINDOWPOS_UNDEFINED;

    //! The surface vertical sync value with which updateSurface doesn't wait for the display's vertical refresh.
    //!
    //! @see SDL_WINDOW_SURFACE_VSYNC_DISABLED
    static constexpr int SURFACE_VSYNC_DISABLED = SDL_WINDOW_SURFACE_VSYNC_DISABLED;

    //! The surface vertical sync value with which updateSurface waits for the vertical refresh unless a frame is late.
    //!
    //! @see SDL_WINDOW_SURFACE_VSYNC_ADAPTIVE
    static constexpr int SURFACE_VSYNC_ADAPTIVE = SDL_WINDOW_SURFACE_VSYNC_ADAPTIVE;

    //! A set of window properties and states.
    //!
    //! @see SDL_WindowFlags
    enum class Flags : SDL_WindowFlags {
        //! The window is in fullscreen mode.
        FULLSCREEN = SDL_WINDOW_FULLSCREEN,
        //! The window can be used with an OpenGL context.
        OPENGL = SDL_WINDOW_OPENGL,
        //! The window is hidden behind other windows.
        OCCLUDED = SDL_WINDOW_OCCLUDED,
        //! The window is not shown on the desktop or in the taskbar.
        HIDDEN = SDL_WINDOW_HIDDEN,
        //! The window has no decorations.
        BORDERLESS = SDL_WINDOW_BORDERLESS,
        //! The user can resize the window.
        RESIZABLE = SDL_WINDOW_RESIZABLE,
        //! The window is minimized.
        MINIMIZED = SDL_WINDOW_MINIMIZED,
        //! The window is maximized.
        MAXIMIZED = SDL_WINDOW_MAXIMIZED,
        //! The window has grabbed the mouse.
        MOUSE_GRABBED = SDL_WINDOW_MOUSE_GRABBED,
        //! The window has input focus.
        INPUT_FOCUS = SDL_WINDOW_INPUT_FOCUS,
        //! The window has mouse focus.
        MOUSE_FOCUS = SDL_WINDOW_MOUSE_FOCUS,
        //! The window was not created by SDL.
        EXTERNAL = SDL_WINDOW_EXTERNAL,
        //! The window is modal.
        MODAL = SDL_WINDOW_MODAL,
        //! The window uses a high pixel density back buffer if possible.
        HIGH_PIXEL_DENSITY = SDL_WINDOW_HIGH_PIXEL_DENSITY,
        //! The window has captured the mouse, which is not the same as grabbing it.
        MOUSE_CAPTURE = SDL_WINDOW_MOUSE_CAPTURE,
        //! The window has relative mouse mode enabled.
        MOUSE_RELATIVE_MODE = SDL_WINDOW_MOUSE_RELATIVE_MODE,
        //! The window stays above other windows.
        ALWAYS_ON_TOP = SDL_WINDOW_ALWAYS_ON_TOP,
        //! The window is a utility window, not shown in the taskbar or window list.
        UTILITY = SDL_WINDOW_UTILITY,
        //! The window is a tooltip, which never gets focus; it needs a parent window.
        TOOLTIP = SDL_WINDOW_TOOLTIP,
        //! The window is a popup menu; it needs a parent window.
        POPUP_MENU = SDL_WINDOW_POPUP_MENU,
        //! The window has grabbed the keyboard.
        KEYBOARD_GRABBED = SDL_WINDOW_KEYBOARD_GRABBED,
        //! The window fills the web page (Emscripten only).
        FILL_DOCUMENT = SDL_WINDOW_FILL_DOCUMENT,
        //! The window can be used for a Vulkan surface.
        VULKAN = SDL_WINDOW_VULKAN,
        //! The window can be used for a Metal view.
        METAL = SDL_WINDOW_METAL,
        //! The window has a transparent buffer.
        TRANSPARENT_BACKGROUND = SDL_WINDOW_TRANSPARENT,
        //! The window can't get focus.
        NOT_FOCUSABLE = SDL_WINDOW_NOT_FOCUSABLE,
    };

    //! How a window is flashed to get attention.
    //!
    //! @see SDL_FlashOperation
    enum class FlashOperation : std::underlying_type_t<SDL_FlashOperation> {
        //! Cancel any window flash state.
        CANCEL = SDL_FLASH_CANCEL,
        //! Flash the window briefly to get attention.
        BRIEFLY = SDL_FLASH_BRIEFLY,
        //! Flash the window until it gets focus.
        UNTIL_FOCUSED = SDL_FLASH_UNTIL_FOCUSED,
    };

    //! What part of a window a point hits.
    //!
    //! @see SDL_HitTestResult
    enum class HitTestResult : std::underlying_type_t<SDL_HitTestResult> {
        //! Region is normal. No special properties.
        NORMAL = SDL_HITTEST_NORMAL,
        //! Region can drag entire window.
        DRAGGABLE = SDL_HITTEST_DRAGGABLE,
        //! Region is the resizable top-left corner border.
        RESIZE_TOP_LEFT = SDL_HITTEST_RESIZE_TOPLEFT,
        //! Region is the resizable top border.
        RESIZE_TOP = SDL_HITTEST_RESIZE_TOP,
        //! Region is the resizable top-right corner border.
        RESIZE_TOP_RIGHT = SDL_HITTEST_RESIZE_TOPRIGHT,
        //! Region is the resizable right border.
        RESIZE_RIGHT = SDL_HITTEST_RESIZE_RIGHT,
        //! Region is the resizable bottom-right corner border.
        RESIZE_BOTTOM_RIGHT = SDL_HITTEST_RESIZE_BOTTOMRIGHT,
        //! Region is the resizable bottom border.
        RESIZE_BOTTOM = SDL_HITTEST_RESIZE_BOTTOM,
        //! Region is the resizable bottom-left corner border.
        RESIZE_BOTTOM_LEFT = SDL_HITTEST_RESIZE_BOTTOMLEFT,
        //! Region is the resizable left border.
        RESIZE_LEFT = SDL_HITTEST_RESIZE_LEFT,
    };

    //! The type of a hit-test callback.
    //!
    //! window is the window the callback was set on, as a Window that does not own it. area is the point to test, in
    //! the window's coordinates. The result says what that point of the window acts as. setHitTest says when the
    //! callback is called.
    //!
    //! @see SDL_HitTest
    using HitTestCallback = std::function<HitTestResult(Window &window, SDL_Point const &area)>;

    //! The state of a progress bar on a window icon.
    //!
    //! @see SDL_ProgressState
    enum class ProgressState : std::underlying_type_t<SDL_ProgressState> {
        //! An invalid state, returned on failure.
        INVALID = SDL_PROGRESS_STATE_INVALID,
        //! No progress bar is shown.
        NONE = SDL_PROGRESS_STATE_NONE,
        //! The progress bar is shown in an indeterminate state.
        INDETERMINATE = SDL_PROGRESS_STATE_INDETERMINATE,
        //! The progress bar is shown in a normal state.
        NORMAL = SDL_PROGRESS_STATE_NORMAL,
        //! The progress bar is shown in a paused state.
        PAUSED = SDL_PROGRESS_STATE_PAUSED,
        //! The progress bar is shown in a state indicating the application had an error.
        ERROR_STATE = SDL_PROGRESS_STATE_ERROR,
    };

    //! Creates a window.
    //!
    //! @see SDL_CreateWindow
    Window(char const *title, int width, int height, Flags flags = {});

    //! Creates a window from properties.
    //!
    //! @see SDL_CreateWindowWithProperties
    explicit Window(Properties const &props);

    //! Takes ownership of a window.
    //!
    //! @see SDL_DestroyWindow
    explicit Window(SDL_Window *window = nullptr) noexcept;

    //! Makes a Window that uses a window without owning it.
    [[nodiscard]] static Window borrow(SDL_Window *window) noexcept;

    //! Returns every window.
    //!
    //! @see SDL_GetWindows
    [[nodiscard]] static std::vector<Window> getAll() noexcept;

    //! Returns the window that has an ID.
    //!
    //! The Window does not own the window: it never destroys it, and it becomes empty when the window is destroyed.
    //! It is empty if the ID is 0 or belongs to no window, or if the video subsystem is not initialized.
    //!
    //! @param id The window ID, as getID returns it or an event reports it
    //! @return The window; empty if there is none.
    //! @see SDL_GetWindowFromID
    [[nodiscard]] static Window fromID(SDL_WindowID id) noexcept { return Window::borrow(SDL_GetWindowFromID(id)); }

    //! Returns the window that has grabbed the mouse or the keyboard.
    //!
    //! The Window does not own the window: it never destroys it, and it becomes empty when the window is destroyed.
    //! If no window has a grab, the Window is empty and no error is set.
    //!
    //! @return The window that has grabbed the mouse or the keyboard; empty if there is none.
    //! @see SDL_GetGrabbedWindow
    [[nodiscard]] static Window getGrabbed() noexcept { return Window::borrow(SDL_GetGrabbedWindow()); }

    //! Destroys the Window.
    //!
    //! @see SDL_DestroyWindow
    ~Window();

    Window(Window const &) = delete;

    //! Not allowed: a Window can be moved but not copied.
    //!
    //! @return Never returns; the function is deleted.
    Window &operator=(Window const &) = delete;

    //! Moves a Window.
    Window(Window &&other) noexcept;

    //! Moves a Window into this one.
    Window &operator=(Window &&other) noexcept;

    //! Returns the SDL_Window.
    SDL_Window *get() const noexcept;

    //! Tests whether the Window owns its window.
    bool owns() const noexcept;

    //! Gives up ownership of the window and returns it.
    SDL_Window *release() noexcept;

    //! Takes ownership of another window.
    //!
    //! @see SDL_DestroyWindow
    void reset(SDL_Window *window = nullptr) noexcept;

    //! Exchanges the windows of two Windows.
    void swap(Window &other) noexcept;

    //! Exchanges the windows of two Windows.
    //!
    //! Found by argument-dependent lookup, so call it unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param a,b The Windows to exchange
    friend void swap(Window &a, Window &b) noexcept { a.swap(b); }

    //! Tests whether the Window holds a window.
    //!
    //! A Window is empty if it was default-constructed, moved from or reset, or if its window has been destroyed,
    //! including with its parent or after SDL_Quit.
    //!
    //! @return true if the Window holds a window.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Creates a popup window, such as a tooltip or a menu, over this window.
    //!
    //! @see SDL_CreatePopupWindow
    [[nodiscard]] Window createPopup(int offsetX, int offsetY, int width, int height, Flags flags) const;

    //! @name Window values
    //! These get and set a window's values. A function that returns bool returns false on failure, as when the Window
    //! is empty; call SDL_GetError for the reason. A size or position is in screen coordinates, unless the name says
    //! pixels.
    //!
    //! Some changes, such as to the size or position, are requests that the window system may carry out later, adjust,
    //! or refuse. Call sync to wait for them.
    //! @{

    //! Returns the window's ID.
    //!
    //! Window events identify their window by this ID, and fromID finds the window again from it.
    //!
    //! @return The window's ID, or 0 on failure.
    //! @see SDL_GetWindowID
    SDL_WindowID getID() const { return SDL_GetWindowID(get()); }

    //! Returns the window's flags.
    //!
    //! The flags tell the window's current state, such as whether it is hidden, minimized, fullscreen or has input
    //! focus.
    //!
    //! @return The window's flags, or no flags if the Window is empty.
    //! @see SDL_GetWindowFlags
    Flags getFlags() const { return static_cast<Flags>(SDL_GetWindowFlags(get())); }

    //! Returns the window's properties.
    //!
    //! The Properties does not own the set of properties, which is destroyed with the window.
    //!
    //! @return The window's properties, or an empty Properties if the Window is empty.
    //! @see SDL_GetWindowProperties
    Properties getProperties() const { return Properties::borrow(SDL_GetWindowProperties(get())); }

    //! Returns the parent window.
    //!
    //! The Window does not own the parent: it never destroys it, and it becomes empty when the parent is destroyed.
    //!
    //! @return The parent window; empty for a window that has no parent.
    //! @see SDL_GetWindowParent
    Window getParent() const { return Window::borrow(SDL_GetWindowParent(get())); }

    //! Sets or removes the parent window.
    //!
    //! A window with a parent is hidden and shown with it, and destroyed with it. A popup can't change its parent, and
    //! a modal window can't either until setModal(false). Some video drivers, such as the dummy driver, don't support
    //! this function.
    //!
    //! @param parent The new parent, or an empty Window to remove the parent
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @warning    The window is destroyed with its parent, and this Window then becomes empty.
    //! @see SDL_SetWindowParent
    bool setParent(Window const &parent) { return SDL_SetWindowParent(get(), parent.get()); }

    //! Sets the title.
    //!
    //! The title is shown in the window's title bar.
    //!
    //! @param title The title, in UTF-8
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowTitle
    bool setTitle(char const *title) { return SDL_SetWindowTitle(get(), title); }

    //! Returns the title.
    //!
    //! The string belongs to the window, and stays valid until the title changes or the window is destroyed.
    //!
    //! @return The title, in UTF-8; "" if there is none or the Window is empty.
    //! @see SDL_GetWindowTitle
    char const *getTitle() const { return SDL_GetWindowTitle(get()); }

    //! Sets the icon.
    //!
    //! Give the icon alternate images (see Surface::addAlternateImage) for high-density displays.
    //!
    //! @param icon The icon. It is copied, so it can be destroyed afterward.
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowIcon
    bool setIcon(Surface const &icon) { return SDL_SetWindowIcon(get(), icon.get()); }

    //! Requests a new position.
    //!
    //! The request does nothing while the window is maximized or in exclusive fullscreen. The window system may move
    //! the window later or to another position; an Event::Type::WINDOW_MOVED event reports where it went.
    //!
    //! @param x,y The position of the window's client area, or POSITION_CENTERED or POSITION_UNDEFINED
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowPosition
    bool setPosition(int x, int y) { return SDL_SetWindowPosition(get(), x, y); }

    //! Gets the position of the window's client area.
    //!
    //! The position is that of the client area's top-left corner on the desktop.
    //!
    //! @param x,y Receive the position
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetWindowPosition
    bool getPosition(int &x, int &y) const { return SDL_GetWindowPosition(get(), &x, &y); }

    //! Requests a new size of the client area.
    //!
    //! The request does nothing while the window is maximized or fullscreen. The window system may resize the window
    //! later or to another size; an Event::Type::WINDOW_RESIZED event reports the new size.
    //!
    //! @param width,height The size; each must be greater than 0
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowSize
    bool setSize(int width, int height) { return SDL_SetWindowSize(get(), width, height); }

    //! Gets the size of the client area.
    //!
    //! Use getSizeInPixels for the size to render at.
    //!
    //! @param width,height Receive the size
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetWindowSize
    bool getSize(int &width, int &height) const { return SDL_GetWindowSize(get(), &width, &height); }

    //! Gets the size of the client area in pixels.
    //!
    //! On a high-density display it is larger than the size in screen coordinates (see getPixelDensity).
    //!
    //! @param width,height Receive the size
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetWindowSizeInPixels
    bool getSizeInPixels(int &width, int &height) const { return SDL_GetWindowSizeInPixels(get(), &width, &height); }

    //! Gets the part of the client area that is safe for interactive content.
    //!
    //! The rest of the client area may be hidden or hard to reach, by notches, rounded corners, on-screen controls or
    //! overscan. Keep drawing there, but put nothing important in it.
    //!
    //! @param rect Receives the safe area, relative to the client area
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetWindowSafeArea
    bool getSafeArea(SDL_Rect &rect) const { return SDL_GetWindowSafeArea(get(), &rect); }

    //! Sets the range of aspect ratios of the client area.
    //!
    //! The aspect ratio is the width divided by the height. Like setSize, this is a request that the window system may
    //! carry out later; while the window is maximized or fullscreen, it waits until the window can be resized again.
    //!
    //! @param minAspect The minimum aspect ratio, or 0 for no minimum
    //! @param maxAspect The maximum aspect ratio, or 0 for no maximum
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowAspectRatio
    bool setAspectRatio(float minAspect, float maxAspect) {
        return SDL_SetWindowAspectRatio(get(), minAspect, maxAspect);
    }

    //! Gets the range of aspect ratios of the client area.
    //!
    //! The range is the one set with setAspectRatio.
    //!
    //! @param minAspect Receives the minimum aspect ratio, or 0 for no minimum
    //! @param maxAspect Receives the maximum aspect ratio, or 0 for no maximum
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetWindowAspectRatio
    bool getAspectRatio(float &minAspect, float &maxAspect) const {
        return SDL_GetWindowAspectRatio(get(), &minAspect, &maxAspect);
    }

    //! Gets the size of the window's borders around the client area.
    //!
    //! The borders are the decorations the window system adds, such as the title bar. On failure, every size is 0, as
    //! for a borderless window.
    //!
    //! @param top,left,bottom,right Receive the size of each border
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @note   This can fail, for example on platforms that don't report it, or before the window is shown.
    //! @see SDL_GetWindowBordersSize
    bool getBordersSize(int &top, int &left, int &bottom, int &right) const {
        return SDL_GetWindowBordersSize(get(), &top, &left, &bottom, &right);
    }

    //! Sets the minimum size of the client area.
    //!
    //! The user can't make the window smaller than this.
    //!
    //! @param width,height The minimum size, or 0 for no minimum
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowMinimumSize
    bool setMinimumSize(int width, int height) { return SDL_SetWindowMinimumSize(get(), width, height); }

    //! Gets the minimum size of the client area.
    //!
    //! The size is the one set with setMinimumSize.
    //!
    //! @param width,height Receive the minimum size
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetWindowMinimumSize
    bool getMinimumSize(int &width, int &height) const { return SDL_GetWindowMinimumSize(get(), &width, &height); }

    //! Sets the maximum size of the client area.
    //!
    //! The user can't make the window larger than this. Whether maximizing the window respects it depends on the
    //! platform.
    //!
    //! @param width,height The maximum size, or 0 for no maximum
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowMaximumSize
    bool setMaximumSize(int width, int height) { return SDL_SetWindowMaximumSize(get(), width, height); }

    //! Gets the maximum size of the client area.
    //!
    //! The size is the one set with setMaximumSize.
    //!
    //! @param width,height Receive the maximum size
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetWindowMaximumSize
    bool getMaximumSize(int &width, int &height) const { return SDL_GetWindowMaximumSize(get(), &width, &height); }

    //! Adds or removes the window's borders.
    //!
    //! The borders are the decorations the window system adds, such as the title bar. The borders of a fullscreen
    //! window can't be changed.
    //!
    //! @param bordered true to add the borders, false to remove them
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowBordered
    bool setBordered(bool bordered) { return SDL_SetWindowBordered(get(), bordered); }

    //! Lets or prevents the user resizing the window.
    //!
    //! A window that isn't resizable can't be maximized either. The setting of a fullscreen window can't be changed.
    //!
    //! @param resizable true to let the user resize the window
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowResizable
    bool setResizable(bool resizable) { return SDL_SetWindowResizable(get(), resizable); }

    //! Keeps the window above other windows, or stops doing so.
    //!
    //! An always-on-top window is brought to the front and kept above the other windows.
    //!
    //! @param onTop true to keep the window on top
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowAlwaysOnTop
    bool setAlwaysOnTop(bool onTop) { return SDL_SetWindowAlwaysOnTop(get(), onTop); }

    //! Makes the window fill the web page, or stops doing so.
    //!
    //! This applies only to Emscripten. A window that fills the page is resized with the browser window and covers
    //! everything else on the page, and the minimum size and aspect ratio may then not apply.
    //!
    //! @param fill true to fill the page
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowFillDocument
    bool setFillDocument(bool fill) { return SDL_SetWindowFillDocument(get(), fill); }

    //! Makes the window modal to its parent, or not.
    //!
    //! A modal window can't change its parent until it is made not modal again.
    //!
    //! @param modal true to make the window modal
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @note   The window must have a parent (see setParent).
    //! @see SDL_SetWindowModal
    bool setModal(bool modal) { return SDL_SetWindowModal(get(), modal); }

    //! Lets or prevents the window getting input focus.
    //!
    //! A window that can't get input focus doesn't receive keyboard input.
    //!
    //! @param focusable true to let the window get input focus
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowFocusable
    bool setFocusable(bool focusable) { return SDL_SetWindowFocusable(get(), focusable); }

    //! Sets the opacity.
    //!
    //! Not every platform supports it; where it isn't supported, setOpacity fails.
    //!
    //! @param opacity The opacity, from 0 (transparent) to 1 (opaque). Values outside the range are clamped.
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowOpacity
    bool setOpacity(float opacity) { return SDL_SetWindowOpacity(get(), opacity); }

    //! Returns the opacity.
    //!
    //! Where transparency isn't supported, the opacity is always 1.
    //!
    //! @return The opacity, from 0 (transparent) to 1 (opaque), or -1 on failure.
    //! @see SDL_GetWindowOpacity
    float getOpacity() const { return SDL_GetWindowOpacity(get()); }

    //! Sets the shape of the window.
    //!
    //! The window must have been created with Window::Flags::TRANSPARENT_BACKGROUND. Pixels where the shape's alpha is
    //! 0 are transparent to the user and to the mouse.
    //!
    //! @param shape The shape, the size of the window, or an empty Surface to remove the shape. It is copied, so it can
    //!              be destroyed afterward.
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowShape
    bool setShape(Surface const &shape) { return SDL_SetWindowShape(get(), shape.get()); }

    //! Sets a function that decides which parts of the window act as a title bar or resize borders.
    //!
    //! @see SDL_SetWindowHitTest
    bool setHitTest(HitTestCallback callback) noexcept;

    //! Sets the progress state shown on the window's taskbar button.
    //!
    //! The state says whether a progress bar is shown and how, such as normal, paused or in error.
    //!
    //! @param state The progress state
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowProgressState
    bool setProgressState(ProgressState state) {
        return SDL_SetWindowProgressState(get(), static_cast<SDL_ProgressState>(state));
    }

    //! Returns the progress state shown on the window's taskbar button.
    //!
    //! The state is the one set with setProgressState.
    //!
    //! @return The progress state, or Window::ProgressState::INVALID on failure.
    //! @see SDL_GetWindowProgressState
    ProgressState getProgressState() const { return static_cast<ProgressState>(SDL_GetWindowProgressState(get())); }

    //! Sets the progress value shown on the window's taskbar button.
    //!
    //! The value shows while the progress state shows a progress bar.
    //!
    //! @param value The progress, from 0 to 1. Values outside the range are clamped.
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowProgressValue
    bool setProgressValue(float value) { return SDL_SetWindowProgressValue(get(), value); }

    //! Returns the progress value shown on the window's taskbar button.
    //!
    //! The value is the one set with setProgressValue.
    //!
    //! @return The progress, from 0 to 1, or -1 on failure.
    //! @see SDL_GetWindowProgressValue
    float getProgressValue() const { return SDL_GetWindowProgressValue(get()); }

    //! @}

    //! @name Window state
    //! These show, hide and arrange a window. They return false on failure, as when the Window is empty; call
    //! SDL_GetError for the reason. Most are requests that the window system may carry out later, or refuse; call sync
    //! to wait for them.
    //! @{

    //! Shows the window.
    //!
    //! A window created with Window::Flags::HIDDEN, or hidden with hide, appears.
    //!
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_ShowWindow
    bool show() { return SDL_ShowWindow(get()); }

    //! Hides the window.
    //!
    //! Its child windows are hidden with it, and shown again with it unless they were hidden themselves.
    //!
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_HideWindow
    bool hide() { return SDL_HideWindow(get()); }

    //! Raises the window above other windows and asks for input focus.
    //!
    //! The window system may refuse, especially to take focus from another application. If the window gets focus, an
    //! Event::Type::WINDOW_FOCUS_GAINED event is sent.
    //!
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_RaiseWindow
    bool raise() { return SDL_RaiseWindow(get()); }

    //! Maximizes the window.
    //!
    //! It fails if the window isn't resizable. An Event::Type::WINDOW_MAXIMIZED event is sent when the window is
    //! maximized.
    //!
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_MaximizeWindow
    bool maximize() { return SDL_MaximizeWindow(get()); }

    //! Minimizes the window.
    //!
    //! An Event::Type::WINDOW_MINIMIZED event is sent when the window is minimized.
    //!
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_MinimizeWindow
    bool minimize() { return SDL_MinimizeWindow(get()); }

    //! Restores the size and position of a minimized or maximized window.
    //!
    //! An Event::Type::WINDOW_RESTORED event is sent when the window is restored.
    //!
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_RestoreWindow
    bool restore() { return SDL_RestoreWindow(get()); }

    //! Enters or leaves fullscreen.
    //!
    //! An Event::Type::WINDOW_ENTER_FULLSCREEN or Event::Type::WINDOW_LEAVE_FULLSCREEN event is sent when the change is
    //! made.
    //!
    //! @param fullscreen true to enter fullscreen, false to leave it
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @note   The fullscreen mode is the one set with setFullscreenMode, or borderless fullscreen desktop if none
    //!         is set.
    //! @see SDL_SetWindowFullscreen
    bool setFullscreen(bool fullscreen) { return SDL_SetWindowFullscreen(get(), fullscreen); }

    //! Waits for the requested changes to the window to be made.
    //!
    //! The changes are those to the window's state, position and size. Where the window system makes them at once,
    //! sync returns at once; otherwise it waits, possibly through an animation, but only up to a time limit.
    //!
    //! @return true if the changes were made; false if they weren't all made before the time limit, or if the Window
    //!         is empty.
    //! @see SDL_SyncWindow
    bool sync() { return SDL_SyncWindow(get()); }

    //! Draws the user's attention to the window.
    //!
    //! The window system shows it, for example, by flashing the window's taskbar button.
    //!
    //! @param operation How to flash the window
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_FlashWindow
    bool flash(FlashOperation operation) { return SDL_FlashWindow(get(), static_cast<SDL_FlashOperation>(operation)); }

    //! Shows the system's window menu at a location.
    //!
    //! The menu is the one the window system provides, for example to move the window to another display. Where there
    //! is none, nothing happens.
    //!
    //! @param x,y The location, relative to the client area
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_ShowWindowSystemMenu
    bool showSystemMenu(int x, int y) { return SDL_ShowWindowSystemMenu(get(), x, y); }

    //! @}

    //! @name Input grabs
    //! These confine the keyboard and mouse to a window. A function that returns bool returns false on failure, as
    //! when the Window is empty; call SDL_GetError for the reason.
    //! @{

    //! Grabs or releases the keyboard.
    //!
    //! While the keyboard is grabbed, system shortcuts such as Alt+Tab go to the window, though some, such as
    //! Ctrl+Alt+Del on Windows, can't be grabbed. It is meant for programs such as remote desktop clients, not for
    //! ordinary games. Grabbing the keyboard takes the grab from any other window.
    //!
    //! @param grabbed true to grab the keyboard, false to release it
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @note   The keyboard is grabbed only while the window has input focus.
    //! @see SDL_SetWindowKeyboardGrab
    bool setKeyboardGrab(bool grabbed) { return SDL_SetWindowKeyboardGrab(get(), grabbed); }

    //! Tests whether the window has grabbed the keyboard.
    //!
    //! The grab is set with setKeyboardGrab.
    //!
    //! @return true if the window has grabbed the keyboard.
    //! @see SDL_GetWindowKeyboardGrab
    bool getKeyboardGrab() const { return SDL_GetWindowKeyboardGrab(get()); }

    //! Grabs or releases the mouse.
    //!
    //! While the mouse is grabbed, the cursor can't leave the window.
    //!
    //! @param grabbed true to grab the mouse, false to release it
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowMouseGrab
    bool setMouseGrab(bool grabbed) { return SDL_SetWindowMouseGrab(get(), grabbed); }

    //! Tests whether the window has grabbed the mouse.
    //!
    //! The grab is set with setMouseGrab.
    //!
    //! @return true if the window has grabbed the mouse.
    //! @see SDL_GetWindowMouseGrab
    bool getMouseGrab() const { return SDL_GetWindowMouseGrab(get()); }

    //! Confines the mouse to a rectangle in the window.
    //!
    //! The mouse is confined while the window has mouse focus. This does not grab the mouse.
    //!
    //! @param rect The rectangle, relative to the client area, or nullptr to remove the confinement
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowMouseRect
    bool setMouseRect(SDL_Rect const *rect) { return SDL_SetWindowMouseRect(get(), rect); }

    //! Returns the rectangle the mouse is confined to.
    //!
    //! The rectangle is the one set with setMouseRect. It belongs to the window; do not free it.
    //!
    //! @return The rectangle, or nullptr if there is none.
    //! @see SDL_GetWindowMouseRect
    SDL_Rect const *getMouseRect() const { return SDL_GetWindowMouseRect(get()); }

    //! Turns relative mouse mode on or off for the window.
    //!
    //! In relative mouse mode, the cursor is hidden and kept in the window, and mouse motion is reported even when the
    //! mouse is at the edge of the window, which suits mouse-look controls. To leave the cursor at a chosen position
    //! when the mode ends, call warpMouse before turning it off.
    //!
    //! @param enabled true to turn relative mouse mode on, false to turn it off
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @note The mode applies while the window has keyboard focus.
    //! @see SDL_SetWindowRelativeMouseMode
    bool setRelativeMouseMode(bool enabled) { return SDL_SetWindowRelativeMouseMode(get(), enabled); }

    //! Tests whether relative mouse mode is on for the window.
    //!
    //! The mode is set with setRelativeMouseMode.
    //!
    //! @return true if relative mouse mode is on for the window.
    //! @see SDL_GetWindowRelativeMouseMode
    bool getRelativeMouseMode() const { return SDL_GetWindowRelativeMouseMode(get()); }

    //! Moves the mouse to a position in the window.
    //!
    //! @see SDL_WarpMouseInWindow
    bool warpMouse(float x, float y);

    //! @}

    //! A scoped text input on a window.
    class TextInput;

    //! @name Text input
    //! These are the functions for a window's text input and its input method. Start text input with a TextInput. A
    //! function that returns bool returns false on failure, as when the Window is empty; call SDL_GetError for the
    //! reason.
    //! @{

    //! Tests whether text input is on for the window.
    //!
    //! Text input is on while a TextInput exists for the window.
    //!
    //! @return true if text input is on for the window.
    //! @see SDL_TextInputActive
    bool isTextInputActive() const { return SDL_TextInputActive(get()); }

    //! Dismisses the text that the input method is composing.
    //!
    //! Text input stays on.
    //!
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_ClearComposition
    bool clearComposition() { return SDL_ClearComposition(get()); }

    //! Sets the area where text is being typed.
    //!
    //! The input method uses it to place its list of suggestions near the cursor without covering the text.
    //!
    //! @param rect The area, relative to the window, or nullptr to remove it
    //! @param cursor The position of the text cursor, as an offset from the left of the area
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetTextInputArea
    bool setTextInputArea(SDL_Rect const *rect, int cursor) { return SDL_SetTextInputArea(get(), rect, cursor); }

    //! Gets the area where text is being typed.
    //!
    //! The area is the one set with setTextInputArea.
    //!
    //! @param rect Receives the area
    //! @param cursor Receives the position of the text cursor, as an offset from the left of the area
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetTextInputArea
    bool getTextInputArea(SDL_Rect &rect, int &cursor) const { return SDL_GetTextInputArea(get(), &rect, &cursor); }

    //! @}

    //! @name Display
    //! These relate a window to its display. A function that returns bool returns false on failure, as when the Window
    //! is empty; call SDL_GetError for the reason.
    //! @{

    //! Returns the display the window is on.
    //!
    //! The display is the one that contains the center of the window.
    //!
    //! @return The display, or an empty Display on failure, as when the Window is empty.
    //!
    //! @par Example
    //! @code{.cpp}
    //! Subsystem video(InitFlags::VIDEO);
    //! Window window("My Window", 640, 480);
    //! if (window)
    //! {
    //!     SDL_Log("Window created on display '%s'", window.getDisplay().getName().c_str());
    //! }
    //! @endcode
    //! @see SDL_GetDisplayForWindow
    Display getDisplay() const { return Display(SDL_GetDisplayForWindow(get())); }

    //! Returns the number of pixels per screen coordinate.
    //!
    //! For example, a window of 1920x1080 screen coordinates that has 3840x2160 pixels has a pixel density of 2.
    //!
    //! @return The pixel density, or 0 on failure.
    //! @see SDL_GetWindowPixelDensity
    float getPixelDensity() const { return SDL_GetWindowPixelDensity(get()); }

    //! Returns the scale at which the window's content should be drawn.
    //!
    //! It combines the pixel density and the display's content scale, and changes when the user changes the display's
    //! scale setting or moves the window to a display with another one.
    //!
    //! @return The scale, or 0 on failure.
    //! @see SDL_GetWindowDisplayScale
    float getDisplayScale() const { return SDL_GetWindowDisplayScale(get()); }

    //! Returns the pixel format of the window.
    //!
    //! It is the format the window's pixels are shown in.
    //!
    //! @return The pixel format, or SDL_PIXELFORMAT_UNKNOWN on failure.
    //! @see SDL_GetWindowPixelFormat
    SDL_PixelFormat getPixelFormat() const { return SDL_GetWindowPixelFormat(get()); }

    //! Sets the display mode used when the window is fullscreen.
    //!
    //! It changes nothing while the window isn't fullscreen. If it is, the new mode is a request that the window system
    //! may carry out later; call sync to wait for it.
    //!
    //! @param mode A mode from Display::getFullscreenModes or Display::getClosestFullscreenMode, or nullptr for
    //!             borderless fullscreen desktop
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowFullscreenMode
    bool setFullscreenMode(SDL_DisplayMode const *mode) { return SDL_SetWindowFullscreenMode(get(), mode); }

    //! Returns the display mode used when the window is fullscreen.
    //!
    //! The mode is the one set with setFullscreenMode. It belongs to SDL; do not free it.
    //!
    //! @return The display mode, or nullptr for borderless fullscreen desktop.
    //! @see SDL_GetWindowFullscreenMode
    SDL_DisplayMode const *getFullscreenMode() const { return SDL_GetWindowFullscreenMode(get()); }

    //! Returns the ICC profile of the window's display.
    //!
    //! @see SDL_GetWindowICCProfile
    std::vector<std::uint8_t> getICCProfile() const noexcept;

    //! @}

    //! @name Window surface
    //! These are the functions for drawing to the window through a surface, without a renderer. Don't use them with a
    //! renderer for the same window. A function that returns bool returns false on failure, as when the Window is
    //! empty; call SDL_GetError for the reason.
    //! @{

    //! Returns the window's surface.
    //!
    //! The surface is created if the window has none. Draw to it, then call updateSurface to show what was drawn.
    //!
    //! The Surface does not own the surface. It becomes empty when the surface is replaced, which the first getSurface
    //! after the window is resized does, or destroyed, with destroySurface, with the window or after SDL_Quit. So call
    //! getSurface again after the window is resized.
    //!
    //! @return The window's surface, or an empty Surface on failure.
    //! @note   Don't use it with a renderer for the same window.
    //! @see SDL_GetWindowSurface
    Surface getSurface() const { return Surface::borrow(SDL_GetWindowSurface(get())); }

    //! Tests whether the window has a surface.
    //!
    //! getSurface creates the surface, and destroySurface destroys it.
    //!
    //! @return true if the window has a surface.
    //! @see SDL_WindowHasSurface
    bool hasSurface() const { return SDL_WindowHasSurface(get()); }

    //! Copies the window's surface to the screen.
    //!
    //! Call it after drawing to the surface, to show what was drawn.
    //!
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_UpdateWindowSurface
    bool updateSurface() { return SDL_UpdateWindowSurface(get()); }

    //! Copies rectangles of the window's surface to the screen.
    //!
    //! Use it in place of updateSurface when only parts of the surface changed.
    //!
    //! @param rects The rectangles to copy
    //! @param count The number of rectangles
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_UpdateWindowSurfaceRects
    bool updateSurfaceRects(SDL_Rect const *rects, int count) {
        return SDL_UpdateWindowSurfaceRects(get(), rects, count);
    }

    //! Destroys the window's surface.
    //!
    //! A Surface that getSurface returned becomes empty.
    //!
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_DestroyWindowSurface
    bool destroySurface() { return SDL_DestroyWindowSurface(get()); }

    //! Sets the vertical sync of updateSurface.
    //!
    //! A new surface starts with vertical sync off. Not every value is supported by every driver.
    //!
    //! @param vsync The number of vertical refreshes per update (1 to sync with every refresh),
    //!              SURFACE_VSYNC_DISABLED, or SURFACE_VSYNC_ADAPTIVE
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetWindowSurfaceVSync
    bool setSurfaceVSync(int vsync) { return SDL_SetWindowSurfaceVSync(get(), vsync); }

    //! Gets the vertical sync of updateSurface.
    //!
    //! The value is the one set with setSurfaceVSync.
    //!
    //! @param vsync Receives the vertical sync (see setSurfaceVSync)
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetWindowSurfaceVSync
    bool getSurfaceVSync(int &vsync) const { return SDL_GetWindowSurfaceVSync(get(), &vsync); }

    //! @}

  private:
    Window(SDL_Window *window, std::shared_ptr<detail::ObjectState> state, detail::SubsystemHold hold) noexcept;
    void adopt(SDL_Window *window, detail::SubsystemHold hold) noexcept;
    void destroy() noexcept;
    // Runs the pre-destroy steps of every descendant window, deepest first.
    void runDescendantSteps() noexcept;

    SDL_Window *window_ = nullptr;                     // The window; nullptr if empty.
    std::shared_ptr<detail::ObjectState> state_;       // The window's state block; nullptr if empty.
    std::shared_ptr<detail::SubsystemHoldState> hold_; // Owner only: the video hold; empty for a borrowed handle.
};

//! Lets Window::Flags values be combined with the bitwise operators.
template <> struct IsBitmask<Window::Flags> : std::true_type {};

//! A scoped text input on a window.
//!
//! While a TextInput exists, the window receives text input: Event::Type::TEXT_INPUT events with the text typed, and
//! Event::Type::TEXT_EDITING events while an input method composes text. On some platforms text input also shows the
//! screen keyboard or turns on an input method, which can keep some key presses from arriving as key events. Make a
//! TextInput while a text field has focus, and end it when the field loses focus:
//!
//! @code{.cpp}
//! {
//!     Window::TextInput textInput(window);
//!     editTextField(window); // text input events arrive here
//! } // text input stops, unless another TextInput on the window still exists
//! @endcode
//!
//! Several TextInputs can exist for one window: text input stops when the last of them ends. Each one applies its own
//! properties when it is made, so the newest one's properties are in effect.
//!
//! A TextInput can be moved but not copied, and can outlive the Window it was made from. When the window is
//! destroyed, the TextInput becomes empty: it tests false, and ending it does nothing. If the constructor fails, the
//! TextInput is empty too; call SDL_GetError for the reason.
//!
//! @note   Calling SDL_StopTextInput directly stops text input on the window for all its TextInputs.
//! @note   Keep the TextInput in a named variable. A temporary TextInput ends at the end of its statement.
//! @warning    Create and end TextInputs on the main thread.
//! @see SDL_StartTextInput, SDL_StartTextInputWithProperties, SDL_StopTextInput
class Window::TextInput {
  public:
    TextInput() noexcept = default;

    //! Starts text input on a window.
    //!
    //! @see SDL_StartTextInput
    explicit TextInput(Window &window) noexcept;

    //! Starts text input on a window, with properties.
    //!
    //! @see SDL_StartTextInputWithProperties
    TextInput(Window &window, Properties const &props) noexcept;

    TextInput(Window &&window) = delete;

    TextInput(Window &&window, Properties const &props) = delete;

    TextInput(TextInput const &) = delete;

    //! Not allowed: a TextInput can be moved but not copied.
    //!
    //! @return Never returns; the function is deleted.
    TextInput &operator=(TextInput const &) = delete;

    //! Moves a TextInput.
    TextInput(TextInput &&other) noexcept;

    //! Moves a TextInput into this one.
    TextInput &operator=(TextInput &&other) noexcept;

    //! Ends the TextInput.
    //!
    //! @see SDL_StopTextInput
    ~TextInput();

    //! Tests whether the TextInput is in effect.
    explicit operator bool() const noexcept;

    //! Ends the TextInput.
    //!
    //! @see SDL_StopTextInput
    void end() noexcept;

  private:
    // Returns the window, or nullptr if the guard is empty or the window has been destroyed.
    SDL_Window *get() const noexcept;
    SDL_Window *window_ = nullptr;               // The window; nullptr if empty.
    std::shared_ptr<detail::ObjectState> state_; // The window's state block.
    std::shared_ptr<int> count_;                 // The number of guards on the window, shared with its state block.
};

} // namespace Sdlx
