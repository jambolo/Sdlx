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
class MessageDialog
{
  public:
    //! One button of the message box.
    struct Button
    {
        int id = 0;                          //!< The value show() returns when the user picks this button.
        std::string text;                    //!< The UTF-8 label.
        SDL_MessageBoxButtonFlags flags = 0; //!< SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT / _ESCAPEKEY_DEFAULT.
    };

    //! Creates an empty dialog.
    MessageDialog() = default;

    //! Creates a dialog with flags, title and message.
    //! @param flags The SDL_MessageBoxFlags (type and button layout).
    //! @param title The UTF-8 title.
    //! @param message The UTF-8 message.
    MessageDialog(SDL_MessageBoxFlags flags, std::string title, std::string message);

    //! Sets the flags.
    //! @param flags The SDL_MessageBoxFlags.
    //! @return *this.
    MessageDialog &setFlags(SDL_MessageBoxFlags flags);

    //! Sets the title.
    //! @param title The UTF-8 title.
    //! @return *this.
    MessageDialog &setTitle(std::string title);

    //! Sets the message.
    //! @param message The UTF-8 message.
    //! @return *this.
    MessageDialog &setMessage(std::string message);

    //! Appends a button; the order is kept.
    //! @param id The value show() returns when the button is picked.
    //! @param text The UTF-8 label.
    //! @param flags The SDL_MessageBoxButtonFlags.
    //! @return *this.
    MessageDialog &addButton(int id, std::string text, SDL_MessageBoxButtonFlags flags = 0);

    //! Removes all buttons.
    //! @return *this.
    MessageDialog &clearButtons();

    //! Sets a custom color scheme.
    //! @param scheme The color scheme.
    //! @return *this.
    MessageDialog &setColorScheme(SDL_MessageBoxColorScheme const &scheme);

    //! Removes the custom color scheme; the system colors are used.
    //! @return *this.
    MessageDialog &clearColorScheme();

    //! Sets the parent window by recording its ID.
    //!
    //! An empty Window records a parent that show() refuses.
    //! @param parent The parent window.
    //! @return *this.
    MessageDialog &setParent(Window const &parent);

    //! Removes the parent.
    //! @return *this.
    MessageDialog &clearParent();

    //! Gets the flags.
    //! @return The flags.
    SDL_MessageBoxFlags getFlags() const noexcept;

    //! Gets the title.
    //! @return The title.
    std::string const &getTitle() const noexcept;

    //! Gets the message.
    //! @return The message.
    std::string const &getMessage() const noexcept;

    //! Gets the buttons.
    //! @return The buttons in order.
    std::vector<Button> const &getButtons() const noexcept;

    //! Gets the custom color scheme.
    //! @return The scheme, or an empty optional for the system colors.
    std::optional<SDL_MessageBoxColorScheme> const &getColorScheme() const noexcept;

    //! Tells whether a parent was set.
    //! @return true if setParent was called and not cleared.
    bool hasParent() const noexcept;

    //! Gets the parent window ID.
    //! @return The ID; 0 when there is no parent or the parent was empty.
    SDL_WindowID getParentID() const noexcept;

    //! Shows the message box and blocks until it closes.
    //!
    //! Returns the chosen button's ID, -1 when the box closed without a button (where the platform reports it; give
    //! no button the ID -1 to tell them apart), or std::nullopt on failure (see SDL_GetError). A box with no buttons
    //! is platform-defined. Call on the main thread or the parent window's thread. May be called before SDL_Init.
    //! With no usable message system (e.g. only the dummy video driver) it fails with "No message system available".
    //! A parent that is empty or no longer alive is refused with "Parameter 'window' is invalid".
    //! @return The chosen button ID, -1, or std::nullopt on failure.
    [[nodiscard]] std::optional<int> show() const noexcept;

    //! Shows a simple message box with one OK button and blocks until it closes.
    //! @param flags The SDL_MessageBoxFlags.
    //! @param title The UTF-8 title.
    //! @param message The UTF-8 message.
    //! @return true on success; false on failure (see SDL_GetError).
    static bool showSimple(SDL_MessageBoxFlags flags, std::string const &title, std::string const &message) noexcept;

    //! Shows a simple message box with one OK button, attached to a parent window, and blocks until it closes.
    //! @param flags The SDL_MessageBoxFlags.
    //! @param title The UTF-8 title.
    //! @param message The UTF-8 message.
    //! @param parent The parent window; an empty one is refused with "Parameter 'window' is invalid".
    //! @return true on success; false on failure (see SDL_GetError).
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
