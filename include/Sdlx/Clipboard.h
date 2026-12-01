// The clipboard: text, primary-selection text, and data offered in several MIME types by a provider callable.
#pragma once
#include "Memory.h"

#include <SDL3/SDL.h>

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace Sdlx {

//! Static access to the system clipboard.
//!
//! Every member needs the video subsystem to be initialized; otherwise it fails with the error
//! "Video subsystem has not been initialized".
//! @warning The clipboard functions are main-thread only; this class does not enforce it.
class Clipboard {
  public:
    //! Provides the clipboard data for one of the offered MIME types; an empty vector means zero-length data.
    //!
    //! The provider runs on the thread that requests the data (with SDL's internal store, e.g. the dummy driver, the
    //! thread calling getData or getText; with a native driver normally the main thread, while events are pumped or
    //! inside setData). A provider that throws terminates the program.
    //! @warning The provider must not set or clear the clipboard from inside a call; the returned buffer would be freed
    //! before it is copied.
    using DataProvider = std::function<std::vector<Uint8>(std::string const &mimeType)>;

    //! Not constructible: all members are static.
    Clipboard() = delete;

    //! Sets the clipboard text.
    //!
    //! @see SDL_SetClipboardText
    static bool setText(char const *text) noexcept;

    //! Gets the clipboard text.
    //!
    //! @see SDL_GetClipboardText
    static std::string getText() noexcept;

    //! Reports whether the clipboard has non-empty text.
    //!
    //! @see SDL_HasClipboardText
    static bool hasText() noexcept;

    //! Sets the primary selection text, separate from the clipboard data.
    //!
    //! @see SDL_SetPrimarySelectionText
    static bool setPrimarySelectionText(char const *text) noexcept;

    //! Gets the primary selection text.
    //!
    //! @see SDL_GetPrimarySelectionText
    static std::string getPrimarySelectionText() noexcept;

    //! Reports whether the primary selection has non-empty text.
    //!
    //! @see SDL_HasPrimarySelectionText
    static bool hasPrimarySelectionText() noexcept;

    //! Offers data in several MIME types, produced on demand by a provider.
    //!
    //! @see SDL_SetClipboardData
    static bool setData(DataProvider provider, std::vector<std::string> const &mimeTypes) noexcept;

    //! Clears the clipboard data and destroys an installed provider.
    //!
    //! @see SDL_ClearClipboardData
    static bool clear() noexcept;

    //! Gets the clipboard data for a MIME type.
    //!
    //! @see SDL_GetClipboardData
    [[nodiscard]] static SdlPtr<Uint8[]> getData(char const *mimeType, std::size_t &size) noexcept;

    //! Reports whether the clipboard offers a MIME type.
    //!
    //! @see SDL_HasClipboardData
    static bool hasData(char const *mimeType) noexcept;

    //! Gets the MIME types the clipboard offers.
    //!
    //! @see SDL_GetClipboardMimeTypes
    [[nodiscard]] static std::vector<std::string> getMimeTypes() noexcept;
};

} // namespace Sdlx
