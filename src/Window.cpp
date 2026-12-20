#include "Window.h"

#include "Callbacks.h"
#include "Lifetime.h"
#include "Take.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <memory>
#include <new>
#include <utility>

namespace Sdlx {

//! @details The window is shown at once, unless flags include Window::Flags::HIDDEN. Initializes the video subsystem if
//! needed. On failure, the Window is empty; call SDL_GetError for the reason.
//!
//! @param title The title of the window, in UTF-8
//! @param width,height The size of the window, in screen coordinates
//! @param flags The window flags, combined with |, or {} for none
//!
//! @par Example
//! @code{.cpp}
//! class WindowApp : public Application
//! {
//!   public:
//!     Result init(std::vector<std::string> const &) override
//!     {
//!         window_ = Window("An SDL3 window", 640, 480, Window::Flags::OPENGL);
//!         if (!window_)
//!         {
//!             SDL_Log("Could not create window: %s", SDL_GetError());
//!             return Result::FAILURE;
//!         }
//!         setIterateOnEvent(); // Nothing to draw, so iterate only when an event arrives.
//!         return Result::CONTINUE;
//!     }
//!
//!     Result iterate() override
//!     {
//!         return Result::CONTINUE;
//!     }
//!
//!   private:
//!     Window window_; // The window is destroyed with the app, before SDL_Quit.
//! };
//!
//! int main(int argc, char *argv[])
//! {
//!     return Application::run<WindowApp>(argc, argv);
//! }
//! @endcode
// Creating constructors take the video hold first: SDL_CreateWindow initializes video itself, with a count nothing
// balances.
Window::Window(char const *title, int width, int height, Window::Flags flags) {
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold) {
        return;
    }
    SDL_Window *window = SDL_CreateWindow(title, width, height, static_cast<SDL_WindowFlags>(flags));
    if (window == nullptr) {
        // Letting go of the hold may call SDL_QuitSubSystem, which can change SDL's error
        char buffer[512];
        SDL_strlcpy(buffer, SDL_GetError(), sizeof(buffer));
        hold.reset();
        SDL_SetError("%s", buffer);
        return;
    }
    adopt(window, std::move(hold));
}

//! @details The SDL_PROP_WINDOW_CREATE_* properties give the window's title, size, position, flags and parent, and
//! more. A window created with a parent is destroyed with it. Initializes the video subsystem if needed. On failure,
//! the Window is empty; call SDL_GetError for the reason.
//!
//! @param props The properties of the window
//!
//! @par Example
//! @code{.cpp}
//! Subsystem video(InitFlags::VIDEO);
//! Properties props = Properties::create();
//! props.setString(SDL_PROP_WINDOW_CREATE_TITLE_STRING, "My Window");
//! props.setBoolean(SDL_PROP_WINDOW_CREATE_RESIZABLE_BOOLEAN, true);
//! props.setNumber(SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, 640);
//! props.setNumber(SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, 480);
//!
//! Window window(props);
//! if (!window)
//! {
//!     SDL_Log("Unable to create window: %s", SDL_GetError());
//! }
//! @endcode
Window::Window(Properties const &props) {
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold) {
        return;
    }
    SDL_Window *window = SDL_CreateWindowWithProperties(props.get());
    if (window == nullptr) {
        char buffer[512];
        SDL_strlcpy(buffer, SDL_GetError(), sizeof(buffer));
        hold.reset();
        SDL_SetError("%s", buffer);
        return;
    }
    adopt(window, std::move(hold));
}

//! @details The Window destroys the window when it is destroyed, and keeps the video subsystem initialized until then.
//! If the Window can't take the window, it destroys the window at once and is empty.
//!
//! @param window The window to own, or nullptr for an empty Window
//! @warning   The window must exist, and must have been created since the last SDL_Quit.
//! @warning   Do not call SDL_DestroyWindow on the window afterward.
// It fails if the video hold can't be taken or the window can't be observed (its state block can't be found).
Window::Window(SDL_Window *window) noexcept {
    if (window == nullptr) {
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold) {
        // Ownership was transferred
        SDL_DestroyWindow(window);
        return;
    }
    adopt(window, std::move(hold));
}

Window::Window(SDL_Window *window, std::shared_ptr<detail::ObjectState> state, detail::SubsystemHold hold) noexcept
    : window_(window), state_(std::move(state)), hold_(std::move(hold)) {}

// Becomes the owner of a window, or destroys it (before the hold goes) if its state block can't be found.
void Window::adopt(SDL_Window *window, detail::SubsystemHold hold) noexcept {
    SDL_PropertiesID props = SDL_GetWindowProperties(window);
    std::shared_ptr<detail::ObjectState> state = props != 0 ? detail::getObjectState(props) : nullptr;
    if (state == nullptr) {
        SDL_DestroyWindow(window);
        return;
    }
    window_ = window;
    state_ = std::move(state);
    hold_ = std::move(hold);
}

//! @details The Window never destroys the window, and does not keep the video subsystem initialized. It becomes empty
//! when the window is destroyed, and is empty from the start if window is nullptr or not a valid window.
//!
//! @param window The window to use, or nullptr
//! @return A Window that does not own the window.
//! @warning   The window must exist, and must have been created since the last SDL_Quit.
Window Window::borrow(SDL_Window *window) noexcept {
    if (window == nullptr) {
        return Window();
    }
    SDL_PropertiesID props = SDL_GetWindowProperties(window);
    if (props == 0) {
        return Window();
    }
    std::shared_ptr<detail::ObjectState> state = detail::getObjectState(props);
    if (state == nullptr) {
        return Window();
    }
    return Window(window, std::move(state), detail::SubsystemHold());
}

//! @details The Windows do not own their windows: they never destroy them, and each becomes empty when its window is
//! destroyed.
//!
//! @return The windows; empty if there are none, if the video subsystem is not initialized, or on failure.
std::vector<Window> Window::getAll() noexcept {
    int count = 0;
    return detail::takeArray(SDL_GetWindows(&count), count, [](SDL_Window *window) { return Window::borrow(window); });
}

//! @details The window is destroyed if the Window owns it, and its child windows with it. Before that, a GPUDevice
//! that claimed any of these windows releases it. The video subsystem then quits if nothing else keeps it
//! initialized, such as a Session, a Subsystem or another Window that owns a window.
Window::~Window() { destroy(); }

//! @details The other Window is left empty.
//!
//! @param other The Window to move from
Window::Window(Window &&other) noexcept
    : window_(std::exchange(other.window_, nullptr)), state_(std::move(other.state_)), hold_(std::move(other.hold_)) {}

//! @details The window this Window owned, if any, is destroyed, as by the destructor. The other Window is left empty.
//!
//! @param other The Window to move from
//! @return This Window.
// Self-move leaves the window alone.
Window &Window::operator=(Window &&other) noexcept {
    if (this != &other) {
        Window moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @details Use the pointer for SDL functions that Window doesn't provide. The Window still owns the window.
//!
//! @return The window; nullptr if the Window is empty or the window has been destroyed.
//! @note   Do not call SDL_DestroyWindow on the pointer.
SDL_Window *Window::get() const noexcept { return state_ != nullptr && state_->alive() ? window_ : nullptr; }

//! @details A Window that owns its window destroys it. An empty Window, one whose window has been destroyed, and one
//! that uses a window without owning it (such as one made by borrow) own nothing.
//!
//! @return true if the Window owns its window.
bool Window::owns() const noexcept { return get() != nullptr && detail::heldFlags(hold_) != 0; }

//! @details The Window is left empty, and the caller becomes responsible for destroying the window.
//!
//! @return The window; nullptr if the Window was empty.
//! @note   Call SDL_DestroyWindow on the returned pointer when it is no longer needed. A GPUDevice that claimed the
//!         window is not told; release the window from it first (GPUDevice::releaseWindow).
//! @warning   The Window no longer keeps the video subsystem initialized. If nothing else does (a Session, a Subsystem
//!            or another Window that owns a window), it quits, and the released window is destroyed with it.
SDL_Window *Window::release() noexcept {
    SDL_Window *result = get();
    window_ = nullptr;
    state_.reset();
    hold_.reset();
    return result;
}

//! @details The new window is owned as by the constructor that takes an SDL_Window. Then the window this Window owned,
//! if any, is destroyed, as by the destructor. Resetting to the window the Window already owns does nothing.
//!
//! @param window The window to own, or nullptr to make the Window empty
//! @warning   Do not call SDL_DestroyWindow on the window afterward.
void Window::reset(SDL_Window *window /* = nullptr */) noexcept {
    if (owns() && window == window_) {
        return;
    }
    // The new window is adopted, with its hold, before the old one is destroyed
    Window adopted(window);
    swap(adopted);
}

//! @details Ownership goes with the windows.
//!
//! @param other The Window to exchange with
void Window::swap(Window &other) noexcept {
    std::swap(window_, other.window_);
    state_.swap(other.state_);
    hold_.swap(other.hold_);
}

//! @details This window is the popup's parent: the popup is hidden and shown with it, and destroyed with it. A popup
//! has no border, does not appear in the taskbar, and can't be minimized, maximized, made fullscreen or modal, or
//! grab the mouse or keyboard. A popup menu takes keyboard focus when it is shown, unless flags include
//! Window::Flags::NOT_FOCUSABLE. The size is a request that the window system may adjust.
//!
//! The returned Window owns the popup, as any Window that creates a window does. If this Window is empty, or on
//! failure, it is empty; call SDL_GetError for the reason.
//!
//! @param offsetX,offsetY The position of the popup relative to this window's origin
//! @param width,height The size of the popup
//! @param flags Window::Flags::TOOLTIP or Window::Flags::POPUP_MENU, combined with | with any other window flags
//! @return The popup.
//! @warning    The popup is destroyed with this window, and its Window then becomes empty.
// SDL_CreatePopupWindow doesn't check the parent before it initializes the video subsystem if necessary, so an empty
// Window would initialize it.
Window Window::createPopup(int offsetX, int offsetY, int width, int height, Window::Flags flags) const {
    if (get() == nullptr) {
        SDL_InvalidParamError("parent");
        return Window();
    }
    return Window(SDL_CreatePopupWindow(get(), offsetX, offsetY, width, height, static_cast<SDL_WindowFlags>(flags)));
}

//! @details The profile is the raw ICC data of the display the window is on. An empty Window makes the call fail.
//!
//! @return The ICC profile, or an empty vector on failure; call SDL_GetError for the reason.
// SDL_GetWindowICCProfile checks neither the window nor the video subsystem, so it crashes on nullptr.
std::vector<std::uint8_t> Window::getICCProfile() const noexcept {
    if (get() == nullptr) {
        SDL_InvalidParamError("window");
        return std::vector<std::uint8_t>();
    }
    // takeArray frees the profile on every path, and reads size after SDL wrote it
    std::size_t size = 0;
    return detail::takeArray(static_cast<std::uint8_t *>(SDL_GetWindowICCProfile(get(), &size)), size);
}

//! @details Unless relative mouse mode is on, a mouse motion event is sent. Success means the move was requested: the
//! platform does not report whether the mouse moved, and over Microsoft Remote Desktop it doesn't. An empty Window
//! makes the call fail. Use Mouse::warpGlobal to move the mouse to a position on the desktop.
//!
//! @param x The x position in the window
//! @param y The y position in the window
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Window::warpMouse(float x, float y) {
    SDL_Window *window = get();
    if (window == nullptr) {
        // SDL_WarpMouseInWindow(nullptr, ...) warps the mouse in the window that has mouse focus,
        // so an empty Window refuses.
        return SDL_InvalidParamError("window");
    }
    SDL_WarpMouseInWindow(window, x, y);
    return true;
}

// Runs the pre-destroy steps of every window below this one, deepest first. Windows without a state block are left
// alone. If the depth list can't be allocated the pass is skipped.
void Window::runDescendantSteps() noexcept {
    SDL_Window *self = get();
    if (self == nullptr) {
        return;
    }
    int count = 0;
    std::vector<SDL_Window *> windows = detail::takeArray(SDL_GetWindows(&count), count);
    std::vector<std::pair<int, SDL_Window *>> descendants;
    try {
        for (SDL_Window *candidate : windows) {
            int depth = 0;
            SDL_Window *ancestor = SDL_GetWindowParent(candidate);
            while (ancestor != nullptr && ancestor != self) {
                ++depth;
                ancestor = SDL_GetWindowParent(ancestor);
            }
            if (ancestor == self) {
                descendants.emplace_back(depth, candidate);
            }
        }
    } catch (std::bad_alloc const &) {
        return;
    }
    std::stable_sort(
        descendants.begin(), descendants.end(),
        [](std::pair<int, SDL_Window *> const &a, std::pair<int, SDL_Window *> const &b) { return a.first > b.first; });
    for (auto const &entry : descendants) {
        SDL_PropertiesID props = SDL_GetWindowProperties(entry.second);
        if (props != 0 && SDL_HasProperty(props, detail::STATE_PROPERTY)) {
            if (auto state = detail::getObjectState(props)) {
                state->runPreDestroySteps();
            }
        }
    }
}

// Only an owner of a live window destroys it; an empty, borrowed, dead or stale Window makes no SDL call. The hold goes
// last.
void Window::destroy() noexcept {
    if (owns()) {
        // SDL destroys children first (W1), so their steps run first
        runDescendantSteps();
        state_->runPreDestroySteps();
        // A step may have destroyed the window
        if (SDL_Window *window = get()) {
            SDL_DestroyWindow(window);
        }
    }
    window_ = nullptr;
    state_.reset();
    hold_.reset();
}

namespace {

// Its ADDRESS is the key under which a window's hit-test callback is attached to the window's ObjectState.
char const g_hitTestKey = 0;

using HitTestRegistration = detail::CallbackRegistration<SDL_HitTestResult(SDL_Window *, SDL_Point const *)>;

// SDL passes the userdata last; CallbackRegistration's own trampoline takes it first.
SDL_HitTestResult SDLCALL hitTestTrampoline(SDL_Window *window, SDL_Point const *area, void *data) noexcept {
    return HitTestRegistration::invoke(data, window, area);
}

} // namespace

//! @details This lets the user move or resize a window from its client area, for example a borderless window with a
//! title bar of its own. The callback is given a point of the window and returns what that point acts as:
//! Window::HitTestResult::NORMAL for an ordinary part of the window, Window::HitTestResult::DRAGGABLE for a part that
//! moves the window, or one of the RESIZE values for a part that resizes it. Mouse input in a part it marks goes to
//! moving or resizing the window instead of to the application.
//!
//! @code{.cpp}
//! Window window("Borderless", 640, 480, Window::Flags::BORDERLESS);
//! window.setHitTest([](Window &, SDL_Point const &area) {
//!     // The top 32 pixels act as a title bar
//!     return area.y < 32 ? Window::HitTestResult::DRAGGABLE : Window::HitTestResult::NORMAL;
//! });
//! @endcode
//!
//! The callback runs on the main thread while events are processed, at any time and often, so keep it fast. It
//! receives the window as a Window that does not own it, and must not destroy the window. Setting a callback replaces
//! the previous one, and an empty HitTestCallback removes it. The callback stays with the window when the Window is
//! moved or released, and goes when the window is destroyed.
//!
//! @param callback The callback, or an empty HitTestCallback to remove it
//! @return true on success, false on failure; call SDL_GetError for the reason. An empty Window fails, and so does
//!         every call on a platform that doesn't support hit testing.
//! @note   A callback that throws an exception terminates the program.
bool Window::setHitTest(HitTestCallback callback) noexcept {
    SDL_Window *window = get();
    if (window == nullptr) {
        return SDL_InvalidParamError("window");
    }
    if (!callback) {
        if (!SDL_SetWindowHitTest(window, nullptr, nullptr)) {
            return false;
        }
        (void)state_->detach(&g_hitTestKey);
        return true;
    }
    std::shared_ptr<HitTestRegistration> registration;
    try {
        // The state is held weakly: it owns the registration, which owns this callable
        registration = std::make_shared<HitTestRegistration>(
            [fn = std::move(callback), weakState = std::weak_ptr<detail::ObjectState>(state_)](SDL_Window *raw,
                                                                                               SDL_Point const *area) {
                Window borrowed(raw, weakState.lock(), detail::SubsystemHold());
                return static_cast<SDL_HitTestResult>(fn(borrowed, *area));
            });
    } catch (std::bad_alloc const &) {
        return SDL_OutOfMemory();
    }
    if (!*registration) {
        return false;
    }
    // The callable is attached before SDL is given it, and the previous one goes only once SDL no longer has it
    std::shared_ptr<void> previous = state_->attach(&g_hitTestKey, registration);
    if (state_->attached(&g_hitTestKey) != registration) {
        return SDL_OutOfMemory();
    }
    if (!SDL_SetWindowHitTest(window, hitTestTrampoline, registration->userdata())) {
        if (previous) {
            (void)state_->attach(&g_hitTestKey, previous);
        } else {
            (void)state_->detach(&g_hitTestKey);
        }
        return false;
    }
    return true;
}

namespace {

// Its ADDRESS is the key under which a window's TextInput count is attached to the window's ObjectState.
char const g_textInputCountKey = 0;

// Gets or creates the window's guard count; nullptr on failure (the SDL error is set)
std::shared_ptr<int> textInputCount(detail::ObjectState &state) noexcept {
    auto count = std::static_pointer_cast<int>(state.attached(&g_textInputCountKey));
    if (!count) {
        try {
            count = std::make_shared<int>(0);
        } catch (std::bad_alloc const &) {
            SDL_OutOfMemory();
            return nullptr;
        }
        state.attach(&g_textInputCountKey, count);
        if (state.attached(&g_textInputCountKey) != count) {
            SDL_OutOfMemory();
            return nullptr;
        }
    }
    return count;
}

} // namespace

//! @details Text input starts on the window, or stays on if another TextInput already started it. On failure, as when
//! the Window is empty, the TextInput is empty; call SDL_GetError for the reason.
//!
//! @param window The window
Window::TextInput::TextInput(Window &window) noexcept {
    SDL_Window *w = window.get();
    std::shared_ptr<int> count;
    if (w != nullptr) {
        // The count is attached before SDL's start, so a failure here leaves text input untouched
        count = textInputCount(*window.state_);
        if (!count) {
            return;
        }
    }
    // SDL gets w even when it is nullptr, so that it sets the error
    if (!SDL_StartTextInput(w)) {
        return;
    }
    ++*count;
    window_ = w;
    state_ = window.state_;
    count_ = std::move(count);
}

//! @details The SDL_PROP_TEXTINPUT_* properties describe the text, such as its type (for example, a number or a
//! password), its capitalization, and whether it may have several lines. They replace the properties of any
//! TextInput already on the window. On failure, as when the Window is empty, the TextInput is empty; call
//! SDL_GetError for the reason.
//!
//! @param window The window
//! @param props The text input properties; an empty Properties means none
Window::TextInput::TextInput(Window &window, Properties const &props) noexcept {
    SDL_Window *w = window.get();
    std::shared_ptr<int> count;
    if (w != nullptr) {
        // The count is attached before SDL's start, so a failure here leaves text input untouched
        count = textInputCount(*window.state_);
        if (!count) {
            return;
        }
    }
    // SDL gets w even when it is nullptr, so that it sets the error
    if (!SDL_StartTextInputWithProperties(w, props.get())) {
        return;
    }
    ++*count;
    window_ = w;
    state_ = window.state_;
    count_ = std::move(count);
}

//! @details The other TextInput is left empty.
//!
//! @param other The TextInput to move from
Window::TextInput::TextInput(TextInput &&other) noexcept
    : window_(std::exchange(other.window_, nullptr)), state_(std::move(other.state_)), count_(std::move(other.count_)) {
}

//! @details This TextInput ends first, as by end. The other TextInput is left empty.
//!
//! @param other The TextInput to move from
//! @return This TextInput.
Window::TextInput &Window::TextInput::operator=(TextInput &&other) noexcept {
    if (this != &other) {
        end();
        window_ = std::exchange(other.window_, nullptr);
        state_ = std::move(other.state_);
        count_ = std::move(other.count_);
    }
    return *this;
}

//! @details Text input stops on the window if this was its last TextInput.
Window::TextInput::~TextInput() { end(); }

SDL_Window *Window::TextInput::get() const noexcept { return state_ && state_->alive() ? window_ : nullptr; }

//! @details A TextInput is empty if it was default-constructed, moved from or ended, if its constructor failed, or if
//! its window has been destroyed.
//!
//! @return true if the TextInput started text input and its window still exists.
Window::TextInput::operator bool() const noexcept { return get() != nullptr; }

//! @details Text input stops on the window if this was its last TextInput. The TextInput is then empty. Ending an empty
//! TextInput does nothing.
void Window::TextInput::end() noexcept {
    // Text input stops only with the last guard; a destroyed window gets no SDL call
    if (get() != nullptr && --*count_ == 0) {
        SDL_StopTextInput(get());
    }
    window_ = nullptr;
    state_.reset();
    count_.reset();
}

} // namespace Sdlx
