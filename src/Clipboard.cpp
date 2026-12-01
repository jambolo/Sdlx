#include "Clipboard.h"

#include "Callbacks.h"
#include "Take.h"

#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace Sdlx
{

namespace
{

struct ProviderRecord
{
    Clipboard::DataProvider provider;
    std::vector<Uint8> last;
};

const void *SDLCALL s_provide(void *userdata, char const *mime_type, size_t *size) noexcept
{
    auto rec = detail::findCallback(userdata);
    if (!rec)
    {
        *size = 0;
        return nullptr;
    }
    auto *record = static_cast<ProviderRecord *>(rec.get());
    try
    {
        record->last = record->provider(std::string(mime_type ? mime_type : ""));
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        *size = 0;
        return nullptr;
    }
    *size = record->last.size();
    return record->last.empty() ? nullptr : record->last.data();
}

void SDLCALL s_cleanup(void *userdata) noexcept
{
    (void)detail::unregisterCallback(userdata);
}

} // namespace

//! @details nullptr or "" clears the clipboard data and destroys an installed provider.
//!
//! @param	text	The UTF-8 text, or nullptr.
//! @return true on success; false on failure (see SDL_GetError).
bool Clipboard::setText(char const *text) noexcept
{
    return SDL_SetClipboardText(text);
}

//! @return The text; empty if there is none or on failure.
std::string Clipboard::getText() noexcept
{
    return detail::takeString(SDL_GetClipboardText());
}

//! @return true if there is text.
bool Clipboard::hasText() noexcept
{
    return SDL_HasClipboardText();
}

//! @param	text	The UTF-8 text, or nullptr (treated as "").
//! @return true on success; false on failure (see SDL_GetError).
bool Clipboard::setPrimarySelectionText(char const *text) noexcept
{
    return SDL_SetPrimarySelectionText(text);
}

//! @return The text; empty if there is none or on failure.
std::string Clipboard::getPrimarySelectionText() noexcept
{
    return detail::takeString(SDL_GetPrimarySelectionText());
}

//! @return true if there is text.
bool Clipboard::hasPrimarySelectionText() noexcept
{
    return SDL_HasPrimarySelectionText();
}

//! @details The provider is destroyed (on the calling thread) when the clipboard is replaced (setData, setText),
//! cleared (clear, setText(nullptr)), when video quits, or at SDL_Quit, so its destructor should make no SDL call.
//! Refusals ("Invalid parameters", no video) destroy the provider without calling it.
//!
//! @param	provider	The data provider; must not be empty.
//! @param	mimeTypes	The offered MIME types; must not be empty.
//! @return true on success; false on failure (see SDL_GetError).
//! @warning   The provider must not set or clear the clipboard from inside a call.
// The provider lives in a record in the callback registry and SDL gets its key; SDL's cleanup callback unregisters
// it. Past the pre-checks, SDL keeps the key even when the call fails.
bool Clipboard::setData(DataProvider provider, std::vector<std::string> const &mimeTypes) noexcept
{
    if (!provider || mimeTypes.empty())
    {
        return SDL_SetError("Invalid parameters");
    }
    if (SDL_WasInit(SDL_INIT_VIDEO) == 0)
    {
        return SDL_SetError("Video subsystem has not been initialized");
    }
    try
    {
        std::vector<char const *> pointers;
        pointers.reserve(mimeTypes.size());
        for (auto const &type : mimeTypes)
        {
            pointers.push_back(type.c_str());
        }
        auto record = std::make_shared<ProviderRecord>();
        record->provider = std::move(provider);
        void *key = detail::registerCallback(record);
        if (key == nullptr)
        {
            return false;
        }
        return SDL_SetClipboardData(s_provide, s_cleanup, key, pointers.data(), pointers.size());
    }
    catch (std::bad_alloc const &)
    {
        return SDL_OutOfMemory();
    }
}

//! @return true on success; false on failure (see SDL_GetError).
bool Clipboard::clear() noexcept
{
    return SDL_ClearClipboardData();
}

//! @details The data is followed by 4 zero bytes not counted in size (so text is NUL-terminated).
//!
//! @param	mimeType	The MIME type; must not be nullptr.
//! @param	size		Receives the data size in bytes; 0 on failure.
//! @return The data; empty on failure or when the type is not offered.
SdlPtr<Uint8[]> Clipboard::getData(char const *mimeType, std::size_t &size) noexcept
{
    size = 0;
    if (mimeType == nullptr)
    {
        SDL_InvalidParamError("mime_type");
        return SdlPtr<Uint8[]>();
    }
    return SdlPtr<Uint8[]>(static_cast<Uint8 *>(SDL_GetClipboardData(mimeType, &size)));
}

//! @param	mimeType	The MIME type; must not be nullptr.
//! @return true if the type is offered.
bool Clipboard::hasData(char const *mimeType) noexcept
{
    if (mimeType == nullptr)
    {
        SDL_InvalidParamError("mime_type");
        return false;
    }
    return SDL_HasClipboardData(mimeType);
}

//! @return The MIME types; empty if none or on failure.
std::vector<std::string> Clipboard::getMimeTypes() noexcept
{
    size_t n = 0;
    return detail::takeStrings(SDL_GetClipboardMimeTypes(&n), n);
}

} // namespace Sdlx
