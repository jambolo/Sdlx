#include "MessageDialog.h"

#include <climits>
#include <new>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace Sdlx {

//! @details Add buttons with addButton before calling show; showSimple needs none.
//!
//! @param flags The kind of message box (MessageDialog::Flags::ERROR_ICON, MessageDialog::Flags::WARNING or
//!              MessageDialog::Flags::INFORMATION) and the order of the buttons, combined with |
//! @param title The title, in UTF-8
//! @param message The message, in UTF-8
MessageDialog::MessageDialog(MessageDialog::Flags flags, std::string title, std::string message)
    : flags_(flags), title_(std::move(title)), message_(std::move(message)) {}

//! @details The flags replace the ones set before.
//!
//! @param flags The kind of message box (MessageDialog::Flags::ERROR_ICON, MessageDialog::Flags::WARNING or
//!              MessageDialog::Flags::INFORMATION) and the order of the buttons
//!              (MessageDialog::Flags::BUTTONS_LEFT_TO_RIGHT or MessageDialog::Flags::BUTTONS_RIGHT_TO_LEFT), combined
//!              with |
//! @return *this.
MessageDialog &MessageDialog::setFlags(MessageDialog::Flags flags) {
    flags_ = flags;
    return *this;
}

//! @details The title is shown in the message box's title bar.
//!
//! @param title The title, in UTF-8
//! @return *this.
MessageDialog &MessageDialog::setTitle(std::string title) {
    title_ = std::move(title);
    return *this;
}

//! @details The message is the text of the message box.
//!
//! @param message The message, in UTF-8
//! @return *this.
MessageDialog &MessageDialog::setMessage(std::string message) {
    message_ = std::move(message);
    return *this;
}

//! @details The button is added after the ones already added; setFlags sets the direction in which they are laid
//! out.
//!
//! @param id The value show returns when the user picks the button
//! @param text The label, in UTF-8
//! @param flags MessageDialog::ButtonFlags::RETURN_KEY_DEFAULT to pick the button with the Return key,
//!              MessageDialog::ButtonFlags::ESCAPE_KEY_DEFAULT to pick it with the Escape key, or `{}` for neither
//! @return *this.
MessageDialog &MessageDialog::addButton(int id, std::string text, MessageDialog::ButtonFlags flags) {
    buttons_.push_back(Button{id, std::move(text), flags});
    return *this;
}

//! @details Add new buttons with addButton.
//!
//! @return *this.
MessageDialog &MessageDialog::clearButtons() {
    buttons_.clear();
    return *this;
}

//! @details The scheme gives the colors of the background, the text and the buttons. Not every platform uses it.
//!
//! @param scheme The colors
//! @return *this.
MessageDialog &MessageDialog::setColorScheme(SDL_MessageBoxColorScheme const &scheme) {
    colorScheme_ = scheme;
    return *this;
}

//! @details Removes the colors set with setColorScheme.
//!
//! @return *this.
MessageDialog &MessageDialog::clearColorScheme() {
    colorScheme_.reset();
    return *this;
}

//! @details The message box is shown over its parent window. The MessageDialog keeps the window's ID, not the window:
//! if the window is destroyed before show is called, show fails. So does setting an empty Window as the parent.
//!
//! @param parent The parent window
//! @return *this.
MessageDialog &MessageDialog::setParent(Window const &parent) {
    hasParent_ = true;
    parentID_ = parent ? parent.getID() : 0;
    return *this;
}

//! @details The message box is then shown with no parent window.
//!
//! @return *this.
MessageDialog &MessageDialog::clearParent() {
    hasParent_ = false;
    parentID_ = 0;
    return *this;
}

//! @details The flags are the ones set with the constructor or setFlags.
//!
//! @return The flags.
MessageDialog::Flags MessageDialog::getFlags() const noexcept { return flags_; }

//! @details The title is empty if none was set.
//!
//! @return The title.
std::string const &MessageDialog::getTitle() const noexcept { return title_; }

//! @details The message is empty if none was set.
//!
//! @return The message.
std::string const &MessageDialog::getMessage() const noexcept { return message_; }

//! @details The buttons are in the order they were added.
//!
//! @return The buttons.
std::vector<MessageDialog::Button> const &MessageDialog::getButtons() const noexcept { return buttons_; }

//! @details An empty optional means the system's colors are used.
//!
//! @return The colors, or an empty optional.
std::optional<SDL_MessageBoxColorScheme> const &MessageDialog::getColorScheme() const noexcept { return colorScheme_; }

//! @details A parent is set by setParent, even with an empty Window, until clearParent.
//!
//! @return true if a parent window is set.
bool MessageDialog::hasParent() const noexcept { return hasParent_; }

//! @details The ID is the one the parent window had when setParent was called.
//!
//! @return The ID; 0 if there is no parent or the parent was an empty Window.
SDL_WindowID MessageDialog::getParentID() const noexcept { return parentID_; }

//! @details The calling thread waits until the user picks a button or closes the message box. If the box is closed
//! without a button, the result is -1 where the platform reports it, so give no button the ID -1. What a message box
//! with no buttons does depends on the platform.
//!
//! show can be called before SDL is initialized, for example to report that initialization failed. It fails if no
//! message box can be shown, as with only the dummy video driver, or if the parent window was set but no longer
//! exists or was an empty Window.
//!
//! @return The ID of the button picked, -1 if the box was closed without one, or std::nullopt on failure (call
//!         SDL_GetError for the reason).
//! @warning Call show on the main thread, or, if there is a parent window, on the thread that created it.
std::optional<int> MessageDialog::show() const noexcept {
    Window parent;
    if (hasParent_) {
        if (parentID_ != 0) {
            parent = Window::fromID(parentID_);
        }
        if (!parent) {
            SDL_InvalidParamError("window");
            return std::nullopt;
        }
    }
    if (buttons_.size() > static_cast<std::size_t>(INT_MAX)) {
        SDL_SetError("Invalid number of buttons");
        return std::nullopt;
    }
    try {
        std::vector<SDL_MessageBoxButtonData> buttons;
        buttons.reserve(buttons_.size());
        for (Button const &button : buttons_) {
            SDL_MessageBoxButtonData buttonData{};
            buttonData.flags = static_cast<SDL_MessageBoxButtonFlags>(button.flags);
            buttonData.buttonID = button.id;
            buttonData.text = button.text.c_str();
            buttons.push_back(buttonData);
        }
        SDL_MessageBoxData data{};
        data.flags = static_cast<SDL_MessageBoxFlags>(flags_);
        data.window = parent.get();
        data.title = title_.c_str();
        data.message = message_.c_str();
        data.numbuttons = static_cast<int>(buttons.size());
        data.buttons = buttons.empty() ? nullptr : buttons.data();
        data.colorScheme = colorScheme_ ? &*colorScheme_ : nullptr;
        int buttonId = -1;
        if (!SDL_ShowMessageBox(&data, &buttonId)) {
            return std::nullopt;
        }
        return buttonId;
    } catch (std::bad_alloc const &) {
        SDL_OutOfMemory();
        return std::nullopt;
    }
}

//! @details The calling thread waits until the user closes the message box. It can be called before SDL is
//! initialized, for example to report that initialization failed. It fails if no message box can be shown, as with
//! only the dummy video driver.
//!
//! @param flags The kind of message box: MessageDialog::Flags::ERROR_ICON, MessageDialog::Flags::WARNING or
//!              MessageDialog::Flags::INFORMATION
//! @param title The title, in UTF-8
//! @param message The message, in UTF-8
//! @return true on success, false on failure; call SDL_GetError for the reason.
//! @warning Call it on the main thread.
bool MessageDialog::showSimple(MessageDialog::Flags flags, std::string const &title,
                               std::string const &message) noexcept {
    return SDL_ShowSimpleMessageBox(static_cast<SDL_MessageBoxFlags>(flags), title.c_str(), message.c_str(), nullptr);
}

//! @details The calling thread waits until the user closes the message box. It fails if no message box can be shown,
//! as with only the dummy video driver, or if parent is empty.
//!
//! @param flags The kind of message box: MessageDialog::Flags::ERROR_ICON, MessageDialog::Flags::WARNING or
//!              MessageDialog::Flags::INFORMATION
//! @param title The title, in UTF-8
//! @param message The message, in UTF-8
//! @param parent The parent window; must not be empty
//! @return true on success, false on failure; call SDL_GetError for the reason.
//! @warning Call it on the thread that created the parent window.
bool MessageDialog::showSimple(MessageDialog::Flags flags, std::string const &title, std::string const &message,
                               Window const &parent) noexcept {
    if (!parent) {
        return SDL_InvalidParamError("window");
    }
    return SDL_ShowSimpleMessageBox(static_cast<SDL_MessageBoxFlags>(flags), title.c_str(), message.c_str(),
                                    parent.get());
}

} // namespace Sdlx
