#include "Storage.h"

#include "Take.h"

#include <chrono>
#include <cstring>
#include <new>
#include <thread>
#include <utility>

namespace Sdlx
{

//! @details The destructor is pure, so the class is abstract.
StorageInterface::~StorageInterface() = default;

//! @details Called once, when SDL closes the storage; the object is deleted right after. The default does nothing
//! and returns true.
//!
//! @return true on success; SDL_CloseStorage returns it.
bool StorageInterface::close()
{
    return true;
}

//! @details The default returns true.
//!
//! @return true if the storage is ready.
bool StorageInterface::ready()
{
    return true;
}

//! @details The default sets the error "That operation is not supported" and returns false.
//!
//! @param	path		The directory
//! @param	callback	SDL's callback, to call once per entry
//! @param	userdata	The value to pass to callback
//! @return true on success.
//! @warning   Call callback(userdata, dirname, fname) only before this function returns.
bool StorageInterface::enumerateDirectory(char const *, SDL_EnumerateDirectoryCallback, void *)
{
    return SDL_Unsupported();
}

//! @details The default sets the error "That operation is not supported" and returns false.
//!
//! @param	path	The path
//! @param	info	The information to fill; it may be nullptr
//! @return true on success.
bool StorageInterface::getPathInfo(char const *, SDL_PathInfo *)
{
    return SDL_Unsupported();
}

//! @details The default sets the error "That operation is not supported" and returns false.
//!
//! @param	path		The path of the file
//! @param	destination	The buffer to read into
//! @param	length		The size of the file in bytes
//! @return true on success.
bool StorageInterface::readFile(char const *, void *, Uint64)
{
    return SDL_Unsupported();
}

//! @details The default sets the error "That operation is not supported" and returns false.
//!
//! @param	path	The path of the file
//! @param	source	The bytes to write
//! @param	length	The number of bytes
//! @return true on success.
bool StorageInterface::writeFile(char const *, void const *, Uint64)
{
    return SDL_Unsupported();
}

//! @details The default sets the error "That operation is not supported" and returns false.
//!
//! @param	path	The path of the directory
//! @return true on success.
bool StorageInterface::createDirectory(char const *)
{
    return SDL_Unsupported();
}

//! @details The default sets the error "That operation is not supported" and returns false.
//!
//! @param	path	The path
//! @return true on success.
bool StorageInterface::removePath(char const *)
{
    return SDL_Unsupported();
}

//! @details The default sets the error "That operation is not supported" and returns false.
//!
//! @param	oldpath	The current path
//! @param	newpath	The new path
//! @return true on success.
bool StorageInterface::renamePath(char const *, char const *)
{
    return SDL_Unsupported();
}

//! @details The default sets the error "That operation is not supported" and returns false.
//!
//! @param	oldpath	The path of the file
//! @param	newpath	The path of the copy
//! @return true on success.
bool StorageInterface::copyFile(char const *, char const *)
{
    return SDL_Unsupported();
}

//! @details The default sets the error "That operation is not supported" and returns 0.
//!
//! @return The space remaining in bytes, or 0 on failure.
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

//! @details The Storage is empty if storage is nullptr.
//!
//! @param	storage	The storage to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_CloseStorage.
Storage::Storage(SDL_Storage *storage) noexcept : storage_(storage), owns_(storage != nullptr) {}

// Makes an owner or a borrowed handle; it is empty if storage is nullptr.
Storage::Storage(SDL_Storage *storage, bool owns) noexcept : storage_(storage), owns_(owns && storage != nullptr) {}

//! @details On failure, the Storage is empty; call SDL_GetError for the reason.
//!
//! @param	override	The root of the storage, or nullptr for the application's base path
//! @return The storage.
Storage Storage::openTitle(char const *override) noexcept
{
    return Storage(SDL_OpenTitleStorage(override, 0));
}

//! @details On failure, the Storage is empty; call SDL_GetError for the reason.
//!
//! @param	override	The root of the storage, or nullptr for the application's base path
//! @param	props		The properties for the backend
//! @return The storage.
Storage Storage::openTitle(char const *override, Properties const &props) noexcept
{
    return Storage(SDL_OpenTitleStorage(override, props.get()));
}

//! @details The generic backend creates the preference directory. On failure, the Storage is empty; call
//! SDL_GetError for the reason.
//!
//! @param	org	The name of your organization
//! @param	app	The name of your application; nullptr gives an empty Storage
//! @return The storage.
Storage Storage::openUser(char const *org, char const *app) noexcept
{
    if (app == nullptr)
    {
        SDL_InvalidParamError("app");
        return Storage();
    }
    return Storage(SDL_OpenUserStorage(org, app, 0));
}

//! @details The generic backend creates the preference directory. On failure, the Storage is empty; call
//! SDL_GetError for the reason.
//!
//! @param	org		The name of your organization
//! @param	app		The name of your application; nullptr gives an empty Storage
//! @param	props	The properties for the backend
//! @return The storage.
Storage Storage::openUser(char const *org, char const *app, Properties const &props) noexcept
{
    if (app == nullptr)
    {
        SDL_InvalidParamError("app");
        return Storage();
    }
    return Storage(SDL_OpenUserStorage(org, app, props.get()));
}

//! @details On failure, the Storage is empty; call SDL_GetError for the reason.
//!
//! @param	path	The base path
//! @return The storage.
//! @warning   nullptr or "" opens the filesystem root. A relative path is relative to the current directory. The
//!            directory need not exist.
Storage Storage::openFile(char const *path) noexcept
{
    return Storage(SDL_OpenFileStorage(path));
}

//! @details The storage owns the object; it is deleted after close is called. If iface is nullptr, or SDL fails to
//! open the storage, the Storage is empty (the object is then deleted without close being called).
//!
//! @param	iface	The operations of the storage
//! @return The storage.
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

//! @details The Storage never closes the storage. It is empty if storage is nullptr.
//!
//! @param	storage	The storage. It may be nullptr.
//! @return A borrowed handle.
//! @warning   No observation is possible: the storage must stay open while the handle is used.
Storage Storage::borrow(SDL_Storage *storage) noexcept
{
    return Storage(storage, false);
}

//! @details Wraps SDL_CloseStorage if the storage is owned.
Storage::~Storage()
{
    if (owns_ && storage_ != nullptr)
    {
        SDL_CloseStorage(storage_);
    }
}

//! @details The other Storage is left empty.
//!
//! @param	other	The Storage to move from
Storage::Storage(Storage &&other) noexcept : storage_(other.storage_), owns_(other.owns_)
{
    other.storage_ = nullptr;
    other.owns_ = false;
}

//! @details Closes the storage this Storage owned with SDL_CloseStorage, ignoring the result. The other Storage is
//! left empty.
//!
//! @param	other	The Storage to move from
//! @return This Storage.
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

//! @details The Storage is left empty and does not close the storage.
//!
//! @return The storage, or nullptr.
//! @warning   The caller must SDL_CloseStorage an owned storage.
SDL_Storage *Storage::release() noexcept
{
    SDL_Storage *const storage = storage_;
    storage_ = nullptr;
    owns_ = false;
    return storage;
}

//! @details Wraps SDL_CloseStorage for the old storage if this Storage owned it, ignoring the result. Does nothing
//! if this is an owner of the storage already.
//!
//! @param	storage	The storage to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_CloseStorage.
void Storage::reset(SDL_Storage *storage) noexcept
{
    // Closing first would leave this Storage owning a freed pointer.
    if (storage != nullptr && owns_ && storage == storage_)
    {
        return;
    }
    SDL_Storage *const old = storage_;
    bool const owned = owns_;
    storage_ = storage;
    owns_ = storage != nullptr;
    if (owned && old != nullptr)
    {
        SDL_CloseStorage(old);
    }
}

//! @details The Storage is left empty even when the close fails. A borrowed handle is forgotten without an SDL call;
//! an empty Storage is left as it is.
//!
//! @return The result of SDL_CloseStorage; true if nothing was closed.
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

//! @param	other	The Storage to exchange with
void Storage::swap(Storage &other) noexcept
{
    std::swap(storage_, other.storage_);
    std::swap(owns_, other.owns_);
}

//! @return true if the storage is ready; false if it is not or the Storage is empty.
bool Storage::isReady() const noexcept
{
    if (!checkStorage(storage_))
    {
        return false;
    }
    return SDL_StorageReady(storage_);
}

//! @details Calls SDL_StorageReady until it returns true.
//!
//! @param	timeoutMS	The time to wait in milliseconds; 0 checks once, a negative value waits without limit
//! @return true if the storage is ready; false on timeout (the error is "The storage is not ready") or if the
//!         Storage is empty.
//! @warning   SDL has no readiness event. A backend that needs the event loop never becomes ready while the
//!            calling thread waits here.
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

//! @param	path	The path of the file
//! @param	length	Set to the size in bytes, 0 on failure. It may be nullptr.
//! @return true on success.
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

//! @param	path	The path
//! @param	info	Set to the information, zeroed on failure. It may be nullptr.
//! @return true on success.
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

//! @param	path		The path of the file
//! @param	destination	The buffer. It may be nullptr only if length is 0.
//! @param	length		The size of the file in bytes; it must be exact
//! @return true on success.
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

//! @details Wraps SDL_GetStorageFileSize and SDL_ReadStorageFile.
//!
//! @param	path	The path of the file
//! @return The bytes, or nullopt on failure.
//! @warning   A file that changes size between the query and the read fails, or reads a prefix.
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

//! @details The parent directories are not created.
//!
//! @param	path	The path of the file
//! @param	source	The bytes. It may be nullptr only if length is 0.
//! @param	length	The number of bytes
//! @return true on success.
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

//! @details The parent directories are not created.
//!
//! @param	path	The path of the file
//! @param	data	The bytes
//! @return true on success.
bool Storage::writeFile(char const *path, std::vector<Uint8> const &data) noexcept
{
    return writeFile(path, data.data(), static_cast<Uint64>(data.size()));
}

//! @details It is not recursive.
//!
//! @param	path	The path of the directory
//! @return true on success.
bool Storage::createDirectory(char const *path) noexcept
{
    if (!checkStorage(storage_) || !checkPath(path, "path", true))
    {
        return false;
    }
    return SDL_CreateStorageDirectory(storage_, path);
}

//! @details The callback runs synchronously on the calling thread, before the function returns.
//!
//! @param	path		The directory; nullptr or "" is the root
//! @param	callback	It returns SDL_ENUM_CONTINUE to go on, SDL_ENUM_SUCCESS to stop with true, SDL_ENUM_FAILURE
//!                     to stop with false
//! @return true on success.
//! @warning   A callback that throws terminates the program.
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

//! @param	path	The path
//! @return true on success.
bool Storage::removePath(char const *path) noexcept
{
    if (!checkStorage(storage_) || !checkPath(path, "path", true))
    {
        return false;
    }
    return SDL_RemoveStoragePath(storage_, path);
}

//! @param	oldpath	The current path
//! @param	newpath	The new path
//! @return true on success.
bool Storage::renamePath(char const *oldpath, char const *newpath) noexcept
{
    if (!checkStorage(storage_) || !checkPath(oldpath, "oldpath", true) || !checkPath(newpath, "newpath", true))
    {
        return false;
    }
    return SDL_RenameStoragePath(storage_, oldpath, newpath);
}

//! @param	oldpath	The path of the file
//! @param	newpath	The path of the copy
//! @return true on success.
bool Storage::copyFile(char const *oldpath, char const *newpath) noexcept
{
    if (!checkStorage(storage_) || !checkPath(oldpath, "oldpath", true) || !checkPath(newpath, "newpath", true))
    {
        return false;
    }
    return SDL_CopyStorageFile(storage_, oldpath, newpath);
}

//! @return The space remaining in bytes, or 0 on failure.
Uint64 Storage::getSpaceRemaining() const noexcept
{
    if (!checkStorage(storage_))
    {
        return 0;
    }
    return SDL_GetStorageSpaceRemaining(storage_);
}

//! @param	path	The directory; nullptr or "" is the root
//! @param	pattern	The glob pattern; nullptr matches everything
//! @param	flags	SDL_GLOB_CASEINSENSITIVE or 0
//! @return The paths, relative to path and `/`-separated; empty on failure.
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
