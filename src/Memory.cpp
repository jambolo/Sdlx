#include "Callbacks.h"
#include "Take.h"

#include <cstdint>
#include <mutex>
#include <unordered_map>

namespace
{
struct Registry
{
    std::mutex mutex;
    std::unordered_map<void *, std::shared_ptr<void>> callables;
    std::uintptr_t next = 1;
};

// Never destroyed, so registrations with static storage duration can still unregister at process exit.
Registry &registry() noexcept
{
    static auto &s_registry = *new Registry;
    return s_registry;
}
} // namespace

namespace Sdlx::detail
{

//! @details A non-null pointer is always freed.
//!
//! @param	text	The string, or nullptr.
//! @return The copy; empty if text is nullptr (no SDL call) or on failure (SDL_OutOfMemory was called).
std::string takeString(char *text) noexcept
{
    std::unique_ptr<void, SdlDeleter> owner(text);
    std::string result;
    if (text == nullptr)
    {
        return result;
    }
    try
    {
        result = text;
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        result.clear();
    }
    return result;
}

//! @details A non-null pointer is always freed.
//!
//! @param	items	The array, or nullptr (no SDL call).
//! @return The copies of the entries before the first null; empty if items is nullptr or on failure (SDL_OutOfMemory
//!         was called).
std::vector<std::string> takeStrings(char **items) noexcept
{
    std::unique_ptr<void, SdlDeleter> owner(items);
    std::vector<std::string> result;
    if (items == nullptr)
    {
        return result;
    }
    try
    {
        for (std::size_t i = 0; items[i] != nullptr; ++i)
        {
            result.emplace_back(items[i]);
        }
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        result.clear();
    }
    return result;
}

//! @details SDL is given the key as userdata instead of a pointer to the callable, so a callback that SDL runs after
//! the callable was unregistered finds nothing.
//!
//! @param	callable	The callable to store.
//! @return The key: non-null, unique and never reused in the process. nullptr if callable is nullptr
//!         (SDL_InvalidParamError) or on allocation failure (SDL_OutOfMemory).
void *registerCallback(std::shared_ptr<void> callable) noexcept
{
    if (!callable)
    {
        SDL_InvalidParamError("callable");
        return nullptr;
    }
    try
    {
        Registry &r = registry();
        std::lock_guard<std::mutex> lock(r.mutex);
        void *key = reinterpret_cast<void *>(r.next);
        r.callables.emplace(key, std::move(callable));
        ++r.next;
        return key;
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return nullptr;
    }
}

//! @details Calls no SDL function and sets no error.
//!
//! @param	key		The key registerCallback returned.
//! @return A copy of the stored pointer; nullptr if the key is not registered (including nullptr).
std::shared_ptr<void> findCallback(void *key) noexcept
{
    Registry &r = registry();
    std::lock_guard<std::mutex> lock(r.mutex);
    auto it = r.callables.find(key);
    if (it == r.callables.end())
    {
        return nullptr;
    }
    return it->second;
}

//! @details Never waits: a call in progress keeps the callable alive through its own copy.
//!
//! @param	key		The key registerCallback returned.
//! @return true if the key was registered, false otherwise.
bool unregisterCallback(void *key) noexcept
{
    std::shared_ptr<void> removed;
    {
        Registry &r = registry();
        std::lock_guard<std::mutex> lock(r.mutex);
        auto it = r.callables.find(key);
        if (it == r.callables.end())
        {
            return false;
        }
        removed = std::move(it->second);
        r.callables.erase(it);
    }
    return true; // removed drops here, after the lock is released
}

//! @details The token's get() is the key, as registerCallback returns it; when the last copy of the token goes, the key
//! is unregistered, as unregisterCallback does.
//!
//! @param	callable	The callable to store.
//! @return The token; empty if callable is nullptr (SDL_InvalidParamError) or on allocation failure (SDL_OutOfMemory;
//!         nothing stays registered).
std::shared_ptr<void> registerCallbackToken(std::shared_ptr<void> callable) noexcept
{
    void *key = registerCallback(std::move(callable));
    if (key == nullptr)
    {
        return nullptr;
    }
    try
    {
        return std::shared_ptr<void>(key, [](void *k) noexcept { unregisterCallback(k); });
    }
    catch (std::bad_alloc const &)
    {
        // The constructor already called the deleter, which unregistered the key.
        SDL_OutOfMemory();
        return nullptr;
    }
}

} // namespace Sdlx::detail
