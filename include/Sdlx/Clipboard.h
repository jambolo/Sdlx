// The clipboard: text, primary-selection text, and data offered in several MIME types by a provider callable.
#pragma once
#include "Memory.h"

#include <SDL3/SDL.h>

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace Sdlx
{

//! Static access to the system clipboard.
//!
//! Every member needs the video subsystem to be initialized; otherwise it fails with the error
//! "Video subsystem has not been initialized".
//! @warning SDL's clipboard functions are main-thread only; this class does not enforce it.
class Clipboard
{
  public:
    //! Provides the clipboard data for one of the offered MIME types; an empty vector means zero-length data.
    //!
    //! The provider runs on the thread that requests the data (with SDL's internal store, e.g. the dummy driver,
    //! the thread calling getData or getText; with a native driver normally the main thread, while SDL pumps
    //! events or inside setData). A provider that throws terminates the program.
    //! @warning The provider must not set or clear the clipboard from inside a call; the returned buffer would
    //! be freed before SDL copies it.
    using DataProvider = std::function<std::vector<Uint8>(std::string const &mimeType)>;

    Clipboard() = delete;

    //! Sets the clipboard text; nullptr or "" clears the clipboard data and destroys an installed provider.
    //! @param text The UTF-8 text, or nullptr.
    //! @return true on success; false on failure (see SDL_GetError).
    static bool setText(char const *text) noexcept;

    //! Gets the clipboard text.
    //! @return The text; empty if there is none or on failure.
    static std::string getText() noexcept;

    //! Reports whether the clipboard has non-empty text.
    //! @return true if there is text.
    static bool hasText() noexcept;

    //! Sets the primary selection text, separate from the clipboard data.
    //! @param text The UTF-8 text, or nullptr (treated as "").
    //! @return true on success; false on failure (see SDL_GetError).
    static bool setPrimarySelectionText(char const *text) noexcept;

    //! Gets the primary selection text.
    //! @return The text; empty if there is none or on failure.
    static std::string getPrimarySelectionText() noexcept;

    //! Reports whether the primary selection has non-empty text.
    //! @return true if there is text.
    static bool hasPrimarySelectionText() noexcept;

    //! Offers data in several MIME types, produced on demand by a provider.
    //!
    //! The provider is destroyed (on the calling thread) when the clipboard is replaced (setData, setText),
    //! cleared (clear, setText(nullptr)), when video quits, or at SDL_Quit, so its destructor should make no
    //! SDL call. Refusals ("Invalid parameters", no video) destroy the provider without calling it.
    //! @param provider The data provider; must not be empty.
    //! @param mimeTypes The offered MIME types; must not be empty.
    //! @return true on success; false on failure (see SDL_GetError).
    //! @warning The provider must not set or clear the clipboard from inside a call.
    static bool setData(DataProvider provider, std::vector<std::string> const &mimeTypes) noexcept;

    //! Clears the clipboard data and destroys an installed provider.
    //! @return true on success; false on failure (see SDL_GetError).
    static bool clear() noexcept;

    //! Gets the clipboard data for a MIME type.
    //!
    //! The data is followed by 4 zero bytes not counted in size (so text is NUL-terminated).
    //! @param mimeType The MIME type; must not be nullptr.
    //! @param size Receives the data size in bytes; 0 on failure.
    //! @return The data; empty on failure or when the type is not offered.
    [[nodiscard]] static SdlPtr<Uint8[]> getData(char const *mimeType, std::size_t &size) noexcept;

    //! Reports whether the clipboard offers a MIME type.
    //! @param mimeType The MIME type; must not be nullptr.
    //! @return true if the type is offered.
    static bool hasData(char const *mimeType) noexcept;

    //! Gets the MIME types the clipboard offers.
    //! @return The MIME types; empty if none or on failure.
    [[nodiscard]] static std::vector<std::string> getMimeTypes() noexcept;
};

} // namespace Sdlx
