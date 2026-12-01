#include "MessageDialog.h"

#include <climits>
#include <new>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace Sdlx
{

//! @param	flags	The SDL_MessageBoxFlags (type and button layout).
//! @param	title	The UTF-8 title.
//! @param	message	The UTF-8 message.
MessageDialog::MessageDialog(SDL_MessageBoxFlags flags, std::string title, std::string message)
    : flags_(flags), title_(std::move(title)), message_(std::move(message))
{
}

//! @param	flags	The SDL_MessageBoxFlags.
//! @return *this.
MessageDialog &MessageDialog::setFlags(SDL_MessageBoxFlags flags)
{
    flags_ = flags;
    return *this;
}

//! @param	title	The UTF-8 title.
//! @return *this.
MessageDialog &MessageDialog::setTitle(std::string title)
{
    title_ = std::move(title);
    return *this;
}

//! @param	message	The UTF-8 message.
//! @return *this.
MessageDialog &MessageDialog::setMessage(std::string message)
{
    message_ = std::move(message);
    return *this;
}

//! @param	id	The value show() returns when the button is picked.
//! @param	text	The UTF-8 label.
//! @param	flags	The SDL_MessageBoxButtonFlags.
//! @return *this.
MessageDialog &MessageDialog::addButton(int id, std::string text, SDL_MessageBoxButtonFlags flags)
{
    buttons_.push_back(Button{id, std::move(text), flags});
    return *this;
}

//! @return *this.
MessageDialog &MessageDialog::clearButtons()
{
    buttons_.clear();
    return *this;
}

//! @param	scheme	The color scheme.
//! @return *this.
MessageDialog &MessageDialog::setColorScheme(SDL_MessageBoxColorScheme const &scheme)
{
    colorScheme_ = scheme;
    return *this;
}

//! @return *this.
MessageDialog &MessageDialog::clearColorScheme()
{
    colorScheme_.reset();
    return *this;
}

//! @details An empty Window records a parent that show() refuses.
//!
//! @param	parent	The parent window.
//! @return *this.
MessageDialog &MessageDialog::setParent(Window const &parent)
{
    hasParent_ = true;
    parentID_ = parent ? parent.getID() : 0;
    return *this;
}

//! @return *this.
MessageDialog &MessageDialog::clearParent()
{
    hasParent_ = false;
    parentID_ = 0;
    return *this;
}

//! @return The flags.
SDL_MessageBoxFlags MessageDialog::getFlags() const noexcept
{
    return flags_;
}

//! @return The title.
std::string const &MessageDialog::getTitle() const noexcept
{
    return title_;
}

//! @return The message.
std::string const &MessageDialog::getMessage() const noexcept
{
    return message_;
}

//! @return The buttons in order.
std::vector<MessageDialog::Button> const &MessageDialog::getButtons() const noexcept
{
    return buttons_;
}

//! @return The scheme, or an empty optional for the system colors.
std::optional<SDL_MessageBoxColorScheme> const &MessageDialog::getColorScheme() const noexcept
{
    return colorScheme_;
}

//! @return true if setParent was called and not cleared.
bool MessageDialog::hasParent() const noexcept
{
    return hasParent_;
}

//! @return The ID; 0 when there is no parent or the parent was empty.
SDL_WindowID MessageDialog::getParentID() const noexcept
{
    return parentID_;
}

//! @details Returns the chosen button's ID, -1 when the box closed without a button (where the platform reports it;
//! give no button the ID -1 to tell them apart), or std::nullopt on failure (see SDL_GetError). A box with no buttons
//! is platform-defined. Call on the main thread or the parent window's thread. May be called before SDL_Init. With no
//! usable message system (e.g. only the dummy video driver) it fails with "No message system available". A parent
//! that is empty or no longer alive is refused with "Parameter 'window' is invalid".
//!
//! @return The chosen button ID, -1, or std::nullopt on failure.
std::optional<int> MessageDialog::show() const noexcept
{
    Window parent;
    if (hasParent_)
    {
        if (parentID_ != 0)
        {
            parent = Window::fromID(parentID_);
        }
        if (!parent)
        {
            SDL_InvalidParamError("window");
            return std::nullopt;
        }
    }
    if (buttons_.size() > static_cast<std::size_t>(INT_MAX))
    {
        SDL_SetError("Invalid number of buttons");
        return std::nullopt;
    }
    try
    {
        std::vector<SDL_MessageBoxButtonData> buttons;
        buttons.reserve(buttons_.size());
        for (Button const &button : buttons_)
        {
            SDL_MessageBoxButtonData buttonData{};
            buttonData.flags = button.flags;
            buttonData.buttonID = button.id;
            buttonData.text = button.text.c_str();
            buttons.push_back(buttonData);
        }
        SDL_MessageBoxData data{};
        data.flags = flags_;
        data.window = parent.get();
        data.title = title_.c_str();
        data.message = message_.c_str();
        data.numbuttons = static_cast<int>(buttons.size());
        data.buttons = buttons.empty() ? nullptr : buttons.data();
        data.colorScheme = colorScheme_ ? &*colorScheme_ : nullptr;
        int buttonId = -1;
        if (!SDL_ShowMessageBox(&data, &buttonId))
        {
            return std::nullopt;
        }
        return buttonId;
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return std::nullopt;
    }
}

//! @param	flags	The SDL_MessageBoxFlags.
//! @param	title	The UTF-8 title.
//! @param	message	The UTF-8 message.
//! @return true on success; false on failure (see SDL_GetError).
bool MessageDialog::showSimple(SDL_MessageBoxFlags flags, std::string const &title, std::string const &message) noexcept
{
    return SDL_ShowSimpleMessageBox(flags, title.c_str(), message.c_str(), nullptr);
}

//! @param	flags	The SDL_MessageBoxFlags.
//! @param	title	The UTF-8 title.
//! @param	message	The UTF-8 message.
//! @param	parent	The parent window; an empty one is refused with "Parameter 'window' is invalid".
//! @return true on success; false on failure (see SDL_GetError).
bool MessageDialog::showSimple(SDL_MessageBoxFlags flags, std::string const &title, std::string const &message,
                               Window const &parent) noexcept
{
    if (!parent)
    {
        return SDL_InvalidParamError("window");
    }
    return SDL_ShowSimpleMessageBox(flags, title.c_str(), message.c_str(), parent.get());
}

} // namespace Sdlx
