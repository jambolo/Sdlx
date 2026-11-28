#include "Window.h"

#include "Lifetime.h"
#include "Take.h"

#include <algorithm>
#include <memory>
#include <new>
#include <utility>

namespace Sdlx
{

// Creating constructors take the video hold first: SDL_CreateWindow initializes video itself, with a count nothing
// balances.
Window::Window(char const *title, int width, int height, SDL_WindowFlags flags)
{
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold)
    {
        return;
    }
    SDL_Window *window = SDL_CreateWindow(title, width, height, flags);
    if (window == nullptr)
    {
        // Letting go of the hold may call SDL_QuitSubSystem, which can change SDL's error
        char buffer[512];
        SDL_strlcpy(buffer, SDL_GetError(), sizeof(buffer));
        hold.reset();
        SDL_SetError("%s", buffer);
        return;
    }
    adopt(window, std::move(hold));
}

Window::Window(Properties const &props)
{
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold)
    {
        return;
    }
    SDL_Window *window = SDL_CreateWindowWithProperties(props.get());
    if (window == nullptr)
    {
        char buffer[512];
        SDL_strlcpy(buffer, SDL_GetError(), sizeof(buffer));
        hold.reset();
        SDL_SetError("%s", buffer);
        return;
    }
    adopt(window, std::move(hold));
}

Window::Window(SDL_Window *window) noexcept
{
    if (window == nullptr)
    {
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold)
    {
        // Ownership was transferred
        SDL_DestroyWindow(window);
        return;
    }
    adopt(window, std::move(hold));
}

Window::Window(SDL_Window *window, std::shared_ptr<detail::ObjectState> state, detail::SubsystemHold hold) noexcept
    : window_(window), state_(std::move(state)), hold_(std::move(hold))
{
}

// Becomes the owner of a window, or destroys it (before the hold goes) if its state block can't be found.
void Window::adopt(SDL_Window *window, detail::SubsystemHold hold) noexcept
{
    SDL_PropertiesID props = SDL_GetWindowProperties(window);
    std::shared_ptr<detail::ObjectState> state = props != 0 ? detail::getObjectState(props) : nullptr;
    if (state == nullptr)
    {
        SDL_DestroyWindow(window);
        return;
    }
    window_ = window;
    state_ = std::move(state);
    hold_ = std::move(hold);
}

Window Window::borrow(SDL_Window *window) noexcept
{
    if (window == nullptr)
    {
        return Window();
    }
    SDL_PropertiesID props = SDL_GetWindowProperties(window);
    if (props == 0)
    {
        return Window();
    }
    std::shared_ptr<detail::ObjectState> state = detail::getObjectState(props);
    if (state == nullptr)
    {
        return Window();
    }
    return Window(window, std::move(state), detail::SubsystemHold());
}

std::vector<Window> Window::getAll() noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetWindows(&count), count, [](SDL_Window *window) { return Window::borrow(window); });
}

Window::~Window()
{
    destroy();
}

Window::Window(Window &&other) noexcept
    : window_(std::exchange(other.window_, nullptr)), state_(std::move(other.state_)), hold_(std::move(other.hold_))
{
}

// Self-move leaves the window alone.
Window &Window::operator=(Window &&other) noexcept
{
    if (this != &other)
    {
        Window moved(std::move(other));
        swap(moved);
    }
    return *this;
}

SDL_Window *Window::get() const noexcept
{
    return state_ != nullptr && state_->alive() ? window_ : nullptr;
}

bool Window::owns() const noexcept
{
    return get() != nullptr && detail::heldFlags(hold_) != 0;
}

SDL_Window *Window::release() noexcept
{
    SDL_Window *result = get();
    window_ = nullptr;
    state_.reset();
    hold_.reset();
    return result;
}

void Window::reset(SDL_Window *window /* = nullptr */) noexcept
{
    if (owns() && window == window_)
    {
        return;
    }
    // The new window is adopted, with its hold, before the old one is destroyed
    Window adopted(window);
    swap(adopted);
}

void Window::swap(Window &other) noexcept
{
    std::swap(window_, other.window_);
    state_.swap(other.state_);
    hold_.swap(other.hold_);
}

// SDL_CreatePopupWindow doesn't check the parent before it initializes the video subsystem if necessary, so an empty
// Window would initialize it.
Window Window::createPopup(int offsetX, int offsetY, int width, int height, SDL_WindowFlags flags) const
{
    if (get() == nullptr)
    {
        SDL_InvalidParamError("parent");
        return Window();
    }
    return Window(SDL_CreatePopupWindow(get(), offsetX, offsetY, width, height, flags));
}

// SDL_GetWindowICCProfile checks neither the window nor the video subsystem, so it crashes on nullptr.
std::vector<Uint8> Window::getICCProfile() const
{
    std::vector<Uint8> profile;
    if (get() == nullptr)
    {
        SDL_InvalidParamError("window");
        return profile;
    }
    std::size_t size = 0;
    void *data = SDL_GetWindowICCProfile(get(), &size);
    if (data != nullptr)
    {
        Uint8 const *bytes = static_cast<Uint8 const *>(data);
        profile.assign(bytes, bytes + size);
        SDL_free(data);
    }
    return profile;
}

bool Window::warpMouse(float x, float y)
{
    SDL_Window *window = get();
    if (window == nullptr)
    {
        // SDL_WarpMouseInWindow(nullptr, ...) warps the mouse in the window that has mouse focus,
        // so an empty Window refuses.
        return SDL_InvalidParamError("window");
    }
    SDL_WarpMouseInWindow(window, x, y);
    return true;
}

// Runs the pre-destroy steps of every window below this one, deepest first. Windows without a state block are left
// alone. If the depth list can't be allocated the pass is skipped.
void Window::runDescendantSteps() noexcept
{
    SDL_Window *self = get();
    if (self == nullptr)
    {
        return;
    }
    int count = 0;
    std::vector<SDL_Window *> windows = detail::takeArray(SDL_GetWindows(&count), count);
    std::vector<std::pair<int, SDL_Window *>> descendants;
    try
    {
        for (SDL_Window *candidate : windows)
        {
            int depth = 0;
            SDL_Window *ancestor = SDL_GetWindowParent(candidate);
            while (ancestor != nullptr && ancestor != self)
            {
                ++depth;
                ancestor = SDL_GetWindowParent(ancestor);
            }
            if (ancestor == self)
            {
                descendants.emplace_back(depth, candidate);
            }
        }
    }
    catch (std::bad_alloc const &)
    {
        return;
    }
    std::stable_sort(descendants.begin(), descendants.end(),
                     [](std::pair<int, SDL_Window *> const &a, std::pair<int, SDL_Window *> const &b)
                     { return a.first > b.first; });
    for (auto const &entry : descendants)
    {
        SDL_PropertiesID props = SDL_GetWindowProperties(entry.second);
        if (props != 0 && SDL_HasProperty(props, detail::STATE_PROPERTY))
        {
            if (auto state = detail::getObjectState(props))
            {
                state->runPreDestroySteps();
            }
        }
    }
}

// Only an owner of a live window destroys it; an empty, borrowed, dead or stale Window makes no SDL call. The hold goes
// last.
void Window::destroy() noexcept
{
    if (owns())
    {
        // SDL destroys children first (W1), so their steps run first
        runDescendantSteps();
        state_->runPreDestroySteps();
        // A step may have destroyed the window
        if (SDL_Window *window = get())
        {
            SDL_DestroyWindow(window);
        }
    }
    window_ = nullptr;
    state_.reset();
    hold_.reset();
}

namespace
{

// Its ADDRESS is the key under which a window's TextInput count is attached to the window's ObjectState.
char const g_textInputCountKey = 0;

// Gets or creates the window's guard count; nullptr on failure (the SDL error is set)
std::shared_ptr<int> textInputCount(detail::ObjectState &state) noexcept
{
    auto count = std::static_pointer_cast<int>(state.attached(&g_textInputCountKey));
    if (!count)
    {
        try
        {
            count = std::make_shared<int>(0);
        }
        catch (std::bad_alloc const &)
        {
            SDL_OutOfMemory();
            return nullptr;
        }
        state.attach(&g_textInputCountKey, count);
        if (state.attached(&g_textInputCountKey) != count)
        {
            SDL_OutOfMemory();
            return nullptr;
        }
    }
    return count;
}

} // namespace

Window::TextInput::TextInput(Window &window) noexcept
{
    SDL_Window *w = window.get();
    std::shared_ptr<int> count;
    if (w != nullptr)
    {
        // The count is attached before SDL's start, so a failure here leaves text input untouched
        count = textInputCount(*window.state_);
        if (!count)
        {
            return;
        }
    }
    // SDL gets w even when it is nullptr, so that it sets the error
    if (!SDL_StartTextInput(w))
    {
        return;
    }
    ++*count;
    window_ = w;
    state_ = window.state_;
    count_ = std::move(count);
}

Window::TextInput::TextInput(Window &window, Properties const &props) noexcept
{
    SDL_Window *w = window.get();
    std::shared_ptr<int> count;
    if (w != nullptr)
    {
        // The count is attached before SDL's start, so a failure here leaves text input untouched
        count = textInputCount(*window.state_);
        if (!count)
        {
            return;
        }
    }
    // SDL gets w even when it is nullptr, so that it sets the error
    if (!SDL_StartTextInputWithProperties(w, props.get()))
    {
        return;
    }
    ++*count;
    window_ = w;
    state_ = window.state_;
    count_ = std::move(count);
}

Window::TextInput::TextInput(TextInput &&other) noexcept
    : window_(std::exchange(other.window_, nullptr)), state_(std::move(other.state_)), count_(std::move(other.count_))
{
}

Window::TextInput &Window::TextInput::operator=(TextInput &&other) noexcept
{
    if (this != &other)
    {
        end();
        window_ = std::exchange(other.window_, nullptr);
        state_ = std::move(other.state_);
        count_ = std::move(other.count_);
    }
    return *this;
}

Window::TextInput::~TextInput()
{
    end();
}

SDL_Window *Window::TextInput::get() const noexcept
{
    return state_ && state_->alive() ? window_ : nullptr;
}

Window::TextInput::operator bool() const noexcept
{
    return get() != nullptr;
}

void Window::TextInput::end() noexcept
{
    // Text input stops only with the last guard; a destroyed window gets no SDL call
    if (get() != nullptr && --*count_ == 0)
    {
        SDL_StopTextInput(get());
    }
    window_ = nullptr;
    state_.reset();
    count_.reset();
}

} // namespace Sdlx
