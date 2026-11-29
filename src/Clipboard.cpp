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

bool Clipboard::setText(char const *text) noexcept
{
    return SDL_SetClipboardText(text);
}

std::string Clipboard::getText() noexcept
{
    return detail::takeString(SDL_GetClipboardText());
}

bool Clipboard::hasText() noexcept
{
    return SDL_HasClipboardText();
}

bool Clipboard::setPrimarySelectionText(char const *text) noexcept
{
    return SDL_SetPrimarySelectionText(text);
}

std::string Clipboard::getPrimarySelectionText() noexcept
{
    return detail::takeString(SDL_GetPrimarySelectionText());
}

bool Clipboard::hasPrimarySelectionText() noexcept
{
    return SDL_HasPrimarySelectionText();
}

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

bool Clipboard::clear() noexcept
{
    return SDL_ClearClipboardData();
}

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

bool Clipboard::hasData(char const *mimeType) noexcept
{
    if (mimeType == nullptr)
    {
        SDL_InvalidParamError("mime_type");
        return false;
    }
    return SDL_HasClipboardData(mimeType);
}

std::vector<std::string> Clipboard::getMimeTypes() noexcept
{
    size_t n = 0;
    return detail::takeStrings(SDL_GetClipboardMimeTypes(&n), n);
}

} // namespace Sdlx
