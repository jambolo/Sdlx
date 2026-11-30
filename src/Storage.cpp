#include "Storage.h"

#include "Take.h"

#include <chrono>
#include <cstring>
#include <new>
#include <thread>
#include <utility>

namespace Sdlx
{

StorageInterface::~StorageInterface() = default;

bool StorageInterface::close()
{
    return true;
}

bool StorageInterface::ready()
{
    return true;
}

bool StorageInterface::enumerateDirectory(char const *, SDL_EnumerateDirectoryCallback, void *)
{
    return SDL_Unsupported();
}

bool StorageInterface::getPathInfo(char const *, SDL_PathInfo *)
{
    return SDL_Unsupported();
}

bool StorageInterface::readFile(char const *, void *, Uint64)
{
    return SDL_Unsupported();
}

bool StorageInterface::writeFile(char const *, void const *, Uint64)
{
    return SDL_Unsupported();
}

bool StorageInterface::createDirectory(char const *)
{
    return SDL_Unsupported();
}

bool StorageInterface::removePath(char const *)
{
    return SDL_Unsupported();
}

bool StorageInterface::renamePath(char const *, char const *)
{
    return SDL_Unsupported();
}

bool StorageInterface::copyFile(char const *, char const *)
{
    return SDL_Unsupported();
}

Uint64 StorageInterface::getSpaceRemaining()
{
    SDL_Unsupported();
    return 0;
}

namespace
{

// Replicates SDL's ValidateStoragePath, which SDL runs only when parameter checking is compiled in.
bool validatePath(char const *path)
{
    if (std::strchr(path, '\\') != nullptr)
    {
        return SDL_SetError("Windows-style path separators ('\\') not permitted, use '/' instead.");
    }
    char const *prev = path;
    char const *ptr = nullptr;
    while ((ptr = std::strchr(prev, '/')) != nullptr)
    {
        if (std::strncmp(prev, "./", 2) == 0 || std::strncmp(prev, "../", 3) == 0)
        {
            return SDL_SetError("Relative paths not permitted");
        }
        prev = ptr + 1;
    }
    if (std::strcmp(prev, ".") == 0 || std::strcmp(prev, "..") == 0)
    {
        return SDL_SetError("Relative paths not permitted");
    }
    return true;
}

// Checks that the storage is not empty.
bool checkStorage(SDL_Storage *storage)
{
    if (storage == nullptr)
    {
        return SDL_SetError("Invalid storage container");
    }
    return true;
}

// Checks a path argument: not nullptr if required, and valid if present.
bool checkPath(char const *path, char const *name, bool required)
{
    if (path == nullptr)
    {
        return required ? SDL_InvalidParamError(name) : true;
    }
    return validatePath(path);
}

bool SDLCALL closeTrampoline(void *userdata) noexcept
{
    auto *object = static_cast<StorageInterface *>(userdata);
    bool const result = object->close();
    delete object;
    return result;
}

bool SDLCALL readyTrampoline(void *userdata) noexcept
{
    return static_cast<StorageInterface *>(userdata)->ready();
}

bool SDLCALL enumerateTrampoline(void *userdata, char const *path, SDL_EnumerateDirectoryCallback callback,
                                 void *callbackUserdata) noexcept
{
    return static_cast<StorageInterface *>(userdata)->enumerateDirectory(path, callback, callbackUserdata);
}

bool SDLCALL infoTrampoline(void *userdata, char const *path, SDL_PathInfo *info) noexcept
{
    return static_cast<StorageInterface *>(userdata)->getPathInfo(path, info);
}

bool SDLCALL readFileTrampoline(void *userdata, char const *path, void *destination, Uint64 length) noexcept
{
    return static_cast<StorageInterface *>(userdata)->readFile(path, destination, length);
}

bool SDLCALL writeFileTrampoline(void *userdata, char const *path, void const *source, Uint64 length) noexcept
{
    return static_cast<StorageInterface *>(userdata)->writeFile(path, source, length);
}

bool SDLCALL mkdirTrampoline(void *userdata, char const *path) noexcept
{
    return static_cast<StorageInterface *>(userdata)->createDirectory(path);
}

bool SDLCALL removeTrampoline(void *userdata, char const *path) noexcept
{
    return static_cast<StorageInterface *>(userdata)->removePath(path);
}

bool SDLCALL renameTrampoline(void *userdata, char const *oldpath, char const *newpath) noexcept
{
    return static_cast<StorageInterface *>(userdata)->renamePath(oldpath, newpath);
}

bool SDLCALL copyTrampoline(void *userdata, char const *oldpath, char const *newpath) noexcept
{
    return static_cast<StorageInterface *>(userdata)->copyFile(oldpath, newpath);
}

Uint64 SDLCALL spaceRemainingTrampoline(void *userdata) noexcept
{
    return static_cast<StorageInterface *>(userdata)->getSpaceRemaining();
}

SDL_EnumerationResult SDLCALL enumerateCallbackTrampoline(void *userdata, char const *dirname,
                                                          char const *fname) noexcept
{
    return (*static_cast<Storage::EnumerateCallback const *>(userdata))(dirname, fname);
}

} // namespace

Storage::Storage(SDL_Storage *storage) noexcept : storage_(storage), owns_(storage != nullptr) {}

Storage::Storage(SDL_Storage *storage, bool owns) noexcept : storage_(storage), owns_(owns && storage != nullptr) {}

Storage Storage::openTitle(char const *override) noexcept
{
    return Storage(SDL_OpenTitleStorage(override, 0));
}

Storage Storage::openTitle(char const *override, Properties const &props) noexcept
{
    return Storage(SDL_OpenTitleStorage(override, props.get()));
}

Storage Storage::openUser(char const *org, char const *app) noexcept
{
    if (app == nullptr)
    {
        SDL_InvalidParamError("app");
        return Storage();
    }
    return Storage(SDL_OpenUserStorage(org, app, 0));
}

Storage Storage::openUser(char const *org, char const *app, Properties const &props) noexcept
{
    if (app == nullptr)
    {
        SDL_InvalidParamError("app");
        return Storage();
    }
    return Storage(SDL_OpenUserStorage(org, app, props.get()));
}

Storage Storage::openFile(char const *path) noexcept
{
    return Storage(SDL_OpenFileStorage(path));
}

Storage Storage::open(std::unique_ptr<StorageInterface> iface) noexcept
{
    if (!iface)
    {
        SDL_InvalidParamError("iface");
        return Storage();
    }
    SDL_StorageInterface adapter;
    SDL_INIT_INTERFACE(&adapter);
    adapter.close = closeTrampoline;
    adapter.ready = readyTrampoline;
    adapter.enumerate = enumerateTrampoline;
    adapter.info = infoTrampoline;
    adapter.read_file = readFileTrampoline;
    adapter.write_file = writeFileTrampoline;
    adapter.mkdir = mkdirTrampoline;
    adapter.remove = removeTrampoline;
    adapter.rename = renameTrampoline;
    adapter.copy = copyTrampoline;
    adapter.space_remaining = spaceRemainingTrampoline;
    SDL_Storage *storage = SDL_OpenStorage(&adapter, iface.get());
    if (storage == nullptr)
    {
        return Storage();
    }
    iface.release();
    return Storage(storage);
}

Storage Storage::borrow(SDL_Storage *storage) noexcept
{
    return Storage(storage, false);
}

Storage::~Storage()
{
    if (owns_ && storage_ != nullptr)
    {
        SDL_CloseStorage(storage_);
    }
}

Storage::Storage(Storage &&other) noexcept : storage_(other.storage_), owns_(other.owns_)
{
    other.storage_ = nullptr;
    other.owns_ = false;
}

Storage &Storage::operator=(Storage &&other) noexcept
{
    if (this != &other)
    {
        SDL_Storage *const storage = other.storage_;
        bool const owns = other.owns_;
        other.storage_ = nullptr;
        other.owns_ = false;
        if (owns_ && storage_ != nullptr)
        {
            SDL_CloseStorage(storage_);
        }
        storage_ = storage;
        owns_ = owns;
    }
    return *this;
}

SDL_Storage *Storage::release() noexcept
{
    SDL_Storage *const storage = storage_;
    storage_ = nullptr;
    owns_ = false;
    return storage;
}

void Storage::reset(SDL_Storage *storage) noexcept
{
    SDL_Storage *const old = storage_;
    bool const owned = owns_;
    storage_ = storage;
    owns_ = storage != nullptr;
    if (owned && old != nullptr)
    {
        SDL_CloseStorage(old);
    }
}

bool Storage::close() noexcept
{
    SDL_Storage *const storage = storage_;
    bool const owned = owns_;
    storage_ = nullptr;
    owns_ = false;
    if (owned && storage != nullptr)
    {
        return SDL_CloseStorage(storage);
    }
    return true;
}

void Storage::swap(Storage &other) noexcept
{
    std::swap(storage_, other.storage_);
    std::swap(owns_, other.owns_);
}

bool Storage::isReady() const noexcept
{
    if (!checkStorage(storage_))
    {
        return false;
    }
    return SDL_StorageReady(storage_);
}

bool Storage::waitUntilReady(Sint32 timeoutMS) const noexcept
{
    if (!checkStorage(storage_))
    {
        return false;
    }
    auto const start = std::chrono::steady_clock::now();
    for (;;)
    {
        if (SDL_StorageReady(storage_))
        {
            return true;
        }
        if (timeoutMS >= 0 && std::chrono::steady_clock::now() - start >= std::chrono::milliseconds(timeoutMS))
        {
            return SDL_SetError("The storage is not ready");
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

bool Storage::getFileSize(char const *path, Uint64 *length) const noexcept
{
    if (length != nullptr)
    {
        *length = 0;
    }
    if (!checkStorage(storage_) || !checkPath(path, "path", true))
    {
        return false;
    }
    return SDL_GetStorageFileSize(storage_, path, length);
}

bool Storage::getPathInfo(char const *path, SDL_PathInfo *info) const noexcept
{
    if (info != nullptr)
    {
        SDL_zerop(info);
    }
    if (!checkStorage(storage_) || !checkPath(path, "path", true))
    {
        return false;
    }
    return SDL_GetStoragePathInfo(storage_, path, info);
}

bool Storage::readFile(char const *path, void *destination, Uint64 length) const noexcept
{
    if (!checkStorage(storage_) || !checkPath(path, "path", true))
    {
        return false;
    }
    if (length > 0 && destination == nullptr)
    {
        return SDL_InvalidParamError("destination");
    }
    return SDL_ReadStorageFile(storage_, path, destination, length);
}

std::optional<std::vector<Uint8>> Storage::readFile(char const *path) const noexcept
{
    if (!checkStorage(storage_) || !checkPath(path, "path", true))
    {
        return std::nullopt;
    }
    Uint64 size = 0;
    if (!SDL_GetStorageFileSize(storage_, path, &size))
    {
        return std::nullopt;
    }
    if (size > static_cast<Uint64>(std::vector<Uint8>().max_size()))
    {
        SDL_SetError("Read size exceeds SDL_SIZE_MAX");
        return std::nullopt;
    }
    std::vector<Uint8> data;
    try
    {
        data.resize(static_cast<std::size_t>(size));
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return std::nullopt;
    }
    if (!SDL_ReadStorageFile(storage_, path, data.data(), size))
    {
        return std::nullopt;
    }
    return data;
}

bool Storage::writeFile(char const *path, void const *source, Uint64 length) noexcept
{
    if (!checkStorage(storage_) || !checkPath(path, "path", true))
    {
        return false;
    }
    if (length > 0 && source == nullptr)
    {
        return SDL_InvalidParamError("source");
    }
    return SDL_WriteStorageFile(storage_, path, source, length);
}

bool Storage::writeFile(char const *path, std::vector<Uint8> const &data) noexcept
{
    return writeFile(path, data.data(), static_cast<Uint64>(data.size()));
}

bool Storage::createDirectory(char const *path) noexcept
{
    if (!checkStorage(storage_) || !checkPath(path, "path", true))
    {
        return false;
    }
    return SDL_CreateStorageDirectory(storage_, path);
}

bool Storage::enumerateDirectory(char const *path, EnumerateCallback const &callback) const noexcept
{
    if (!checkStorage(storage_) || !checkPath(path, "path", false))
    {
        return false;
    }
    if (!callback)
    {
        return SDL_InvalidParamError("callback");
    }
    return SDL_EnumerateStorageDirectory(storage_, path, enumerateCallbackTrampoline,
                                         const_cast<EnumerateCallback *>(&callback));
}

bool Storage::removePath(char const *path) noexcept
{
    if (!checkStorage(storage_) || !checkPath(path, "path", true))
    {
        return false;
    }
    return SDL_RemoveStoragePath(storage_, path);
}

bool Storage::renamePath(char const *oldpath, char const *newpath) noexcept
{
    if (!checkStorage(storage_) || !checkPath(oldpath, "oldpath", true) || !checkPath(newpath, "newpath", true))
    {
        return false;
    }
    return SDL_RenameStoragePath(storage_, oldpath, newpath);
}

bool Storage::copyFile(char const *oldpath, char const *newpath) noexcept
{
    if (!checkStorage(storage_) || !checkPath(oldpath, "oldpath", true) || !checkPath(newpath, "newpath", true))
    {
        return false;
    }
    return SDL_CopyStorageFile(storage_, oldpath, newpath);
}

Uint64 Storage::getSpaceRemaining() const noexcept
{
    if (!checkStorage(storage_))
    {
        return 0;
    }
    return SDL_GetStorageSpaceRemaining(storage_);
}

std::vector<std::string> Storage::globDirectory(char const *path, char const *pattern,
                                                SDL_GlobFlags flags) const noexcept
{
    if (!checkStorage(storage_) || !checkPath(path, "path", false))
    {
        return {};
    }
    int count = 0;
    return detail::takeStrings(SDL_GlobStorageDirectory(storage_, path, pattern, flags, &count), count);
}

} // namespace Sdlx
