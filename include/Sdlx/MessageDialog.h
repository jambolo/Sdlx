// A message-box builder.
#pragma once
#include "Enums.h"
#include "Window.h"

#include <SDL3/SDL.h>

#include <optional>
#include <string>
#include <vector>

namespace Sdlx {

//! A modal message box with a title, a message and buttons.
//!
//! Describe the message box with the constructor and the set and add functions, which return the MessageDialog so
//! that calls can be chained, then call show, which waits until the user picks a button and returns its ID. showSimple
//! shows a message box with only an OK button, without making a MessageDialog.
//!
//! A MessageDialog is a plain value: it can be copied and moved, and can be shown any number of times. It refers to
//! its parent window by the window's ID, so it does not keep the window alive; if the window is destroyed, show fails.
//!
//! @see SDL_MessageBoxData, SDL_ShowMessageBox
class MessageDialog {
  public:
    //! The kind of a message dialog and the order of its buttons.
    //!
    //! @see SDL_MessageBoxFlags
    enum class Flags : SDL_MessageBoxFlags {
        //! An error dialog.
        ERROR_ICON = SDL_MESSAGEBOX_ERROR,
        //! A warning dialog.
        WARNING = SDL_MESSAGEBOX_WARNING,
        //! An informational dialog.
        INFORMATION = SDL_MESSAGEBOX_INFORMATION,
        //! The buttons are placed left to right.
        BUTTONS_LEFT_TO_RIGHT = SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT,
        //! The buttons are placed right to left.
        BUTTONS_RIGHT_TO_LEFT = SDL_MESSAGEBOX_BUTTONS_RIGHT_TO_LEFT,
    };

    //! The keys that choose a message dialog button.
    //!
    //! @see SDL_MessageBoxButtonFlags
    enum class ButtonFlags : SDL_MessageBoxButtonFlags {
        //! The button is chosen when Return is pressed.
        RETURN_KEY_DEFAULT = SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT,
        //! The button is chosen when Escape is pressed.
        ESCAPE_KEY_DEFAULT = SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT,
    };

    //! One button of a message box.
    //!
    //! @see SDL_MessageBoxButtonData
    struct Button {
        int id = 0;          //!< The value show returns when the user picks this button.
        std::string text;    //!< The label, in UTF-8.
        ButtonFlags flags{}; //!< Which keys choose the button, if any.
    };

    MessageDialog() = default;

    //! Creates a MessageDialog with a title and a message.
    MessageDialog(Flags flags, std::string title, std::string message);

    //! Sets the kind of message box and the order of its buttons.
    MessageDialog &setFlags(Flags flags);

    //! Sets the title.
    MessageDialog &setTitle(std::string title);

    //! Sets the message.
    MessageDialog &setMessage(std::string message);

    //! Adds a button.
    MessageDialog &addButton(int id, std::string text, ButtonFlags flags = {});

    //! Removes every button.
    MessageDialog &clearButtons();

    //! Sets the colors of the message box.
    MessageDialog &setColorScheme(SDL_MessageBoxColorScheme const &scheme);

    //! Goes back to the system's colors.
    MessageDialog &clearColorScheme();

    //! Sets the parent window.
    MessageDialog &setParent(Window const &parent);

    //! Removes the parent window.
    MessageDialog &clearParent();

    //! Returns the flags.
    Flags getFlags() const noexcept;

    //! Returns the title.
    std::string const &getTitle() const noexcept;

    //! Returns the message.
    std::string const &getMessage() const noexcept;

    //! Returns the buttons.
    std::vector<Button> const &getButtons() const noexcept;

    //! Returns the colors set with setColorScheme.
    std::optional<SDL_MessageBoxColorScheme> const &getColorScheme() const noexcept;

    //! Tests whether a parent window is set.
    bool hasParent() const noexcept;

    //! Returns the ID of the parent window.
    SDL_WindowID getParentID() const noexcept;

    //! Shows the message box and waits until it closes.
    //!
    //! @see SDL_ShowMessageBox
    [[nodiscard]] std::optional<int> show() const noexcept;

    //! Shows a message box with an OK button and waits until it closes.
    //!
    //! @see SDL_ShowSimpleMessageBox
    static bool showSimple(Flags flags, std::string const &title, std::string const &message) noexcept;

    //! Shows a message box with an OK button over a parent window and waits until it closes.
    //!
    //! @see SDL_ShowSimpleMessageBox
    static bool showSimple(Flags flags, std::string const &title, std::string const &message,
                           Window const &parent) noexcept;

  private:
    Flags flags_{};
    std::string title_;
    std::string message_;
    std::vector<Button> buttons_;
    std::optional<SDL_MessageBoxColorScheme> colorScheme_;
    bool hasParent_ = false;
    SDL_WindowID parentID_ = 0;
};

//! Lets MessageDialog::Flags values be combined with the bitwise operators.
template <> struct IsBitmask<MessageDialog::Flags> : std::true_type {};

//! Lets MessageDialog::ButtonFlags values be combined with the bitwise operators.
template <> struct IsBitmask<MessageDialog::ButtonFlags> : std::true_type {};

} // namespace Sdlx
