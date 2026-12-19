// The clipboard: text, primary-selection text, and data offered in several MIME types by a provider callable.
#pragma once
#include "Memory.h"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace Sdlx {

//! The system clipboard.
//!
//! Clipboard puts text on the system clipboard and reads it back (setText, getText). It does the same for the
//! primary selection, the text that is selected without being copied, on platforms that have one. It can also offer
//! data in several MIME types (setData), produced only when someone asks for one of them, and read data of a given
//! MIME type (getData).
//!
//! All members are static, and Clipboard can't be constructed. Every function needs the video subsystem to be
//! initialized, and fails if it isn't. Functions report failure with false or an empty result; call SDL_GetError for
//! the reason.
//!
//! @warning Call the clipboard functions only on the main thread.
class Clipboard {
  public:
    //! A function that produces the clipboard data for one MIME type.
    //!
    //! setData installs a provider with the MIME types it offers. Each time the data is requested, the provider is
    //! called with one of those types and returns the data; an empty vector means zero-length data. On a platform
    //! with no system clipboard (such as the dummy video driver), it runs on the thread that calls getData or getText.
    //! Otherwise it normally runs on the main thread, while events are pumped or inside setData. A provider that
    //! throws std::bad_alloc gives no data; any other exception terminates the program.
    //!
    //! The provider is kept until the clipboard is set again or cleared, or the video subsystem quits, so anything it
    //! refers to must live that long. Capturing the data by value is the simplest way:
    //!
    //! @code{.cpp}
    //! std::string const text = "Hello";
    //! Clipboard::setData([text](std::string const &) { return std::vector<std::uint8_t>(text.begin(), text.end()); },
    //!                    {"text/plain", "text/plain;charset=utf-8"});
    //! @endcode
    //!
    //! @warning The provider must not set or clear the clipboard while it runs.
    using DataProvider = std::function<std::vector<std::uint8_t>(std::string const &mimeType)>;

    Clipboard() = delete;

    //! Puts text on the clipboard.
    //!
    //! @see SDL_SetClipboardText
    static bool setText(char const *text) noexcept;

    //! Returns the text on the clipboard.
    //!
    //! @see SDL_GetClipboardText
    static std::string getText() noexcept;

    //! Tests whether the clipboard holds text.
    //!
    //! @see SDL_HasClipboardText
    static bool hasText() noexcept;

    //! Sets the primary selection text.
    //!
    //! @see SDL_SetPrimarySelectionText
    static bool setPrimarySelectionText(char const *text) noexcept;

    //! Returns the primary selection text.
    //!
    //! @see SDL_GetPrimarySelectionText
    static std::string getPrimarySelectionText() noexcept;

    //! Tests whether the primary selection holds text.
    //!
    //! @see SDL_HasPrimarySelectionText
    static bool hasPrimarySelectionText() noexcept;

    //! Offers data in several MIME types, produced on demand.
    //!
    //! @see SDL_SetClipboardData
    static bool setData(DataProvider provider, std::vector<std::string> const &mimeTypes) noexcept;

    //! Clears the clipboard.
    //!
    //! @see SDL_ClearClipboardData
    static bool clear() noexcept;

    //! Returns the clipboard data of a MIME type.
    //!
    //! @see SDL_GetClipboardData
    [[nodiscard]] static SdlPtr<std::uint8_t[]> getData(char const *mimeType, std::size_t &size) noexcept;

    //! Tests whether the clipboard offers a MIME type.
    //!
    //! @see SDL_HasClipboardData
    static bool hasData(char const *mimeType) noexcept;

    //! Returns the MIME types the clipboard offers.
    //!
    //! @see SDL_GetClipboardMimeTypes
    [[nodiscard]] static std::vector<std::string> getMimeTypes() noexcept;
};

} // namespace Sdlx
