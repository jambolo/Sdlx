#include "MessageDialog.h"

#include <climits>
#include <new>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace Sdlx
{

MessageDialog::MessageDialog(SDL_MessageBoxFlags flags, std::string title, std::string message)
    : flags_(flags), title_(std::move(title)), message_(std::move(message))
{
}

MessageDialog &MessageDialog::setFlags(SDL_MessageBoxFlags flags)
{
    flags_ = flags;
    return *this;
}

MessageDialog &MessageDialog::setTitle(std::string title)
{
    title_ = std::move(title);
    return *this;
}

MessageDialog &MessageDialog::setMessage(std::string message)
{
    message_ = std::move(message);
    return *this;
}

MessageDialog &MessageDialog::addButton(int id, std::string text, SDL_MessageBoxButtonFlags flags)
{
    buttons_.push_back(Button{id, std::move(text), flags});
    return *this;
}

MessageDialog &MessageDialog::clearButtons()
{
    buttons_.clear();
    return *this;
}

MessageDialog &MessageDialog::setColorScheme(SDL_MessageBoxColorScheme const &scheme)
{
    colorScheme_ = scheme;
    return *this;
}

MessageDialog &MessageDialog::clearColorScheme()
{
    colorScheme_.reset();
    return *this;
}

MessageDialog &MessageDialog::setParent(Window const &parent)
{
    hasParent_ = true;
    parentID_ = parent ? parent.getID() : 0;
    return *this;
}

MessageDialog &MessageDialog::clearParent()
{
    hasParent_ = false;
    parentID_ = 0;
    return *this;
}

SDL_MessageBoxFlags MessageDialog::getFlags() const noexcept
{
    return flags_;
}

std::string const &MessageDialog::getTitle() const noexcept
{
    return title_;
}

std::string const &MessageDialog::getMessage() const noexcept
{
    return message_;
}

std::vector<MessageDialog::Button> const &MessageDialog::getButtons() const noexcept
{
    return buttons_;
}

std::optional<SDL_MessageBoxColorScheme> const &MessageDialog::getColorScheme() const noexcept
{
    return colorScheme_;
}

bool MessageDialog::hasParent() const noexcept
{
    return hasParent_;
}

SDL_WindowID MessageDialog::getParentID() const noexcept
{
    return parentID_;
}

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

bool MessageDialog::showSimple(SDL_MessageBoxFlags flags, std::string const &title, std::string const &message) noexcept
{
    return SDL_ShowSimpleMessageBox(flags, title.c_str(), message.c_str(), nullptr);
}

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
