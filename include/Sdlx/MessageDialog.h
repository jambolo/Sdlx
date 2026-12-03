// A message-box builder.
#pragma once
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
    //! One button of a message box.
    //!
    //! @see SDL_MessageBoxButtonData
    struct Button {
        int id = 0;                          //!< The value show returns when the user picks this button.
        std::string text;                    //!< The label, in UTF-8.
        SDL_MessageBoxButtonFlags flags = 0; //!< SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT or _ESCAPEKEY_DEFAULT, or 0.
    };

    MessageDialog() = default;

    //! Creates a MessageDialog with a title and a message.
    MessageDialog(SDL_MessageBoxFlags flags, std::string title, std::string message);

    //! Sets the kind of message box and the order of its buttons.
    MessageDialog &setFlags(SDL_MessageBoxFlags flags);

    //! Sets the title.
    MessageDialog &setTitle(std::string title);

    //! Sets the message.
    MessageDialog &setMessage(std::string message);

    //! Adds a button.
    MessageDialog &addButton(int id, std::string text, SDL_MessageBoxButtonFlags flags = 0);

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
    SDL_MessageBoxFlags getFlags() const noexcept;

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
    static bool showSimple(SDL_MessageBoxFlags flags, std::string const &title, std::string const &message) noexcept;

    //! Shows a message box with an OK button over a parent window and waits until it closes.
    //!
    //! @see SDL_ShowSimpleMessageBox
    static bool showSimple(SDL_MessageBoxFlags flags, std::string const &title, std::string const &message,
                           Window const &parent) noexcept;

  private:
    SDL_MessageBoxFlags flags_ = 0;
    std::string title_;
    std::string message_;
    std::vector<Button> buttons_;
    std::optional<SDL_MessageBoxColorScheme> colorScheme_;
    bool hasParent_ = false;
    SDL_WindowID parentID_ = 0;
};

} // namespace Sdlx
