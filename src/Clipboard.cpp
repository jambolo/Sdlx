#include "Clipboard.h"

#include "Callbacks.h"
#include "Take.h"

#include <cstdint>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace Sdlx {

namespace {

struct ProviderRecord {
    Clipboard::DataProvider provider;
    std::vector<std::uint8_t> last;
};

const void *SDLCALL s_provide(void *userdata, char const *mime_type, size_t *size) noexcept {
    auto rec = detail::findCallback(userdata);
    if (!rec) {
        *size = 0;
        return nullptr;
    }
    auto *record = static_cast<ProviderRecord *>(rec.get());
    try {
        record->last = record->provider(std::string(mime_type ? mime_type : ""));
    } catch (std::bad_alloc const &) {
        SDL_OutOfMemory();
        *size = 0;
        return nullptr;
    }
    *size = record->last.size();
    return record->last.empty() ? nullptr : record->last.data();
}

void SDLCALL s_cleanup(void *userdata) noexcept { (void)detail::unregisterCallback(userdata); }

} // namespace

//! @details The text replaces whatever the clipboard held, including data offered with setData. nullptr or an empty
//! string clears the clipboard.
//!
//! @param text The UTF-8 text, or nullptr
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Clipboard::setText(char const *text) noexcept { return SDL_SetClipboardText(text); }

//! @details The text is UTF-8. If the clipboard holds data offered with setData in a text MIME type, the provider
//! may be called to produce it.
//!
//! @return The text; empty if there is none or on failure.
std::string Clipboard::getText() noexcept { return detail::takeString(SDL_GetClipboardText()); }

//! @details Empty text counts as no text.
//!
//! @return true if the clipboard holds text that is not empty.
bool Clipboard::hasText() noexcept { return SDL_HasClipboardText(); }

//! @details The primary selection is separate from the clipboard. On X11 and Wayland it is the text selected in
//! any application; on other platforms the text is only kept, for getPrimarySelectionText to return.
//!
//! @param text The UTF-8 text, or nullptr for an empty string
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Clipboard::setPrimarySelectionText(char const *text) noexcept { return SDL_SetPrimarySelectionText(text); }

//! @details The text is UTF-8.
//!
//! @return The text; empty if there is none or on failure.
std::string Clipboard::getPrimarySelectionText() noexcept { return detail::takeString(SDL_GetPrimarySelectionText()); }

//! @details Empty text counts as no text.
//!
//! @return true if the primary selection holds text that is not empty.
bool Clipboard::hasPrimarySelectionText() noexcept { return SDL_HasPrimarySelectionText(); }

//! @details The data replaces whatever the clipboard held. None of it is produced now: the provider is called with
//! one of the MIME types when that type is requested, by another application or by getData (see DataProvider for
//! the thread it runs on).
//!
//! The provider is kept until the clipboard is set again or cleared, or the video subsystem quits. It is then
//! destroyed on the thread that made that change, so its destructor should make no SDL call. If the provider or the
//! list of MIME types is empty, or the video subsystem is not initialized, setData fails and destroys the provider
//! without calling it.
//!
//! @param provider The function that produces the data; must not be empty
//! @param mimeTypes The MIME types offered; must not be empty
//! @return true on success, false on failure; call SDL_GetError for the reason.
//! @warning   The provider must not set or clear the clipboard while it runs.
// The provider lives in a record in the callback registry and SDL gets its key; SDL's cleanup callback unregisters
// it. Past the pre-checks, SDL keeps the key even when the call fails.
bool Clipboard::setData(DataProvider provider, std::vector<std::string> const &mimeTypes) noexcept {
    if (!provider || mimeTypes.empty()) {
        return SDL_SetError("Invalid parameters");
    }
    if (SDL_WasInit(SDL_INIT_VIDEO) == 0) {
        return SDL_SetError("Video subsystem has not been initialized");
    }
    try {
        std::vector<char const *> pointers;
        pointers.reserve(mimeTypes.size());
        for (auto const &type : mimeTypes) {
            pointers.push_back(type.c_str());
        }
        auto record = std::make_shared<ProviderRecord>();
        record->provider = std::move(provider);
        void *key = detail::registerCallback(record);
        if (key == nullptr) {
            return false;
        }
        return SDL_SetClipboardData(s_provide, s_cleanup, key, pointers.data(), pointers.size());
    } catch (std::bad_alloc const &) {
        return SDL_OutOfMemory();
    }
}

//! @details Clears the text and any data offered with setData, and destroys the provider that setData installed.
//!
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Clipboard::clear() noexcept { return SDL_ClearClipboardData(); }

//! @details If the data was offered by this application with setData, the provider may be called to produce it. The
//! data is followed by four zero bytes that size does not count, so text data can be read as a NUL-terminated
//! string.
//!
//! @param mimeType The MIME type; must not be nullptr
//! @param size Receives the size of the data, in bytes; 0 on failure
//! @return The data; empty on failure or if the type is not offered.
SdlPtr<std::uint8_t[]> Clipboard::getData(char const *mimeType, std::size_t &size) noexcept {
    size = 0;
    if (mimeType == nullptr) {
        SDL_InvalidParamError("mime_type");
        return SdlPtr<std::uint8_t[]>();
    }
    return SdlPtr<std::uint8_t[]>(static_cast<std::uint8_t *>(SDL_GetClipboardData(mimeType, &size)));
}

//! @details Use it before getData to choose a type the clipboard can provide.
//!
//! @param mimeType The MIME type; must not be nullptr
//! @return true if the type is offered.
bool Clipboard::hasData(char const *mimeType) noexcept {
    if (mimeType == nullptr) {
        SDL_InvalidParamError("mime_type");
        return false;
    }
    return SDL_HasClipboardData(mimeType);
}

//! @details Use one of them with getData to read the data in that type.
//!
//! @return The MIME types; empty if there are none or on failure.
std::vector<std::string> Clipboard::getMimeTypes() noexcept {
    size_t n = 0;
    return detail::takeStrings(SDL_GetClipboardMimeTypes(&n), n);
}

} // namespace Sdlx
