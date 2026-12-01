// A message-box builder over SDL_ShowMessageBox and SDL_ShowSimpleMessageBox.
#pragma once
#include "Window.h"

#include <SDL3/SDL.h>

#include <optional>
#include <string>
#include <vector>

namespace Sdlx
{

//! A copyable value describing a native message box; show() displays it.
//!
//! The parent window is stored as a window ID, so the builder stays copyable and a stale parent is rejected by lookup.
//! It describes an SDL_MessageBoxData for SDL_ShowMessageBox.
class MessageDialog
{
  public:
    //! One button of the message box (an SDL_MessageBoxButtonData).
    struct Button
    {
        int id = 0;                          //!< The value show() returns when the user picks this button.
        std::string text;                    //!< The UTF-8 label.
        SDL_MessageBoxButtonFlags flags = 0; //!< SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT / _ESCAPEKEY_DEFAULT.
    };

    //! Creates an empty dialog.
    MessageDialog() = default;

    //! Creates a dialog with flags, title and message.
    MessageDialog(SDL_MessageBoxFlags flags, std::string title, std::string message);

    //! Sets the flags.
    MessageDialog &setFlags(SDL_MessageBoxFlags flags);

    //! Sets the title.
    MessageDialog &setTitle(std::string title);

    //! Sets the message.
    MessageDialog &setMessage(std::string message);

    //! Appends a button; the order is kept.
    MessageDialog &addButton(int id, std::string text, SDL_MessageBoxButtonFlags flags = 0);

    //! Removes all buttons.
    MessageDialog &clearButtons();

    //! Sets a custom color scheme.
    MessageDialog &setColorScheme(SDL_MessageBoxColorScheme const &scheme);

    //! Removes the custom color scheme; the system colors are used.
    MessageDialog &clearColorScheme();

    //! Sets the parent window by recording its ID.
    MessageDialog &setParent(Window const &parent);

    //! Removes the parent.
    MessageDialog &clearParent();

    //! Gets the flags.
    SDL_MessageBoxFlags getFlags() const noexcept;

    //! Gets the title.
    std::string const &getTitle() const noexcept;

    //! Gets the message.
    std::string const &getMessage() const noexcept;

    //! Gets the buttons.
    std::vector<Button> const &getButtons() const noexcept;

    //! Gets the custom color scheme.
    std::optional<SDL_MessageBoxColorScheme> const &getColorScheme() const noexcept;

    //! Tells whether a parent was set.
    bool hasParent() const noexcept;

    //! Gets the parent window ID.
    SDL_WindowID getParentID() const noexcept;

    //! Shows the message box and blocks until it closes (wraps SDL_ShowMessageBox).
    [[nodiscard]] std::optional<int> show() const noexcept;

    //! Shows a simple message box with one OK button and blocks until it closes (wraps SDL_ShowSimpleMessageBox).
    static bool showSimple(SDL_MessageBoxFlags flags, std::string const &title, std::string const &message) noexcept;

    //! Shows a simple message box with one OK button, attached to a parent window, and blocks until it closes (wraps
    //! SDL_ShowSimpleMessageBox).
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
