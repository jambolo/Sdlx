// A storage container, and a base class for custom storages.

#pragma once

#include "Properties.h"

#include <SDL3/SDL.h>

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Sdlx
{

//! The operations of a custom storage. Subclass it, override what the storage supports, and open it with
//! Storage::open.
//!
//! The functions are called on the thread that calls the Storage function. The paths arrive already validated: they are
//! `/`-separated, relative, and never nullptr. close is called once, when the storage is closed; then the object is
//! deleted. Every default behaves as a storage without that operation does.
//!
//! @warning    A function that throws terminates the program. Catch inside it.
//! @see SDL_StorageInterface, SDL_OpenStorage
class StorageInterface
{
  public:
    //! Creates the interface.
    StorageInterface() = default;

    //! Not allowed: a StorageInterface can't be copied.
    StorageInterface(StorageInterface const &) = delete;

    //! Not allowed: a StorageInterface can't be copied.
    StorageInterface &operator=(StorageInterface const &) = delete;

    //! Destroys the interface.
    virtual ~StorageInterface() = 0;

    //! Releases what the storage holds.
    virtual bool close();

    //! Returns whether the storage is ready for access.
    virtual bool ready();

    //! Enumerates a directory.
    virtual bool enumerateDirectory(char const *path, SDL_EnumerateDirectoryCallback callback, void *userdata);

    //! Gets information about a path.
    virtual bool getPathInfo(char const *path, SDL_PathInfo *info);

    //! Reads a file.
    virtual bool readFile(char const *path, void *destination, Uint64 length);

    //! Writes a file.
    virtual bool writeFile(char const *path, void const *source, Uint64 length);

    //! Creates a directory.
    virtual bool createDirectory(char const *path);

    //! Removes a file or an empty directory.
    virtual bool removePath(char const *path);

    //! Renames a path.
    virtual bool renamePath(char const *oldpath, char const *newpath);

    //! Copies a file.
    virtual bool copyFile(char const *oldpath, char const *newpath);

    //! Returns the space remaining in bytes.
    virtual Uint64 getSpaceRemaining();
};

//! A storage container: an owner, a borrowed handle, or empty.
//!
//! An empty Storage (default-constructed, moved-from, reset, closed, or a failed factory) refers to no storage. An
//! owner refers to a storage and closes it when it is destroyed, reset, move-assigned or close()d. A borrowed handle
//! (see borrow) refers to a storage it never closes.
//!
//! Nothing but the owner closes a storage, and storages survive SDL_Quit, so an owner's storage stays open until the
//! owner closes it. A Storage works with SDL never initialized, as far as the backend does.
//!
//! The arguments are always checked: an empty Storage, a nullptr path, a path with a backslash or a relative component,
//! and the like are refused. A failed check sets the error and makes no SDL call. No exception crosses the API: a
//! failed factory gives an empty Storage, and the other functions return a failure value; the reason is in
//! SDL_GetError.
//!
//! All paths are UTF-8, `/`-separated and relative to the root of the storage.
//!
//! @warning    Use a storage from one thread at a time.
//! @see SDL_Storage, SDL_CloseStorage
class Storage
{
  public:
    //! Adopts a storage.
    explicit Storage(SDL_Storage *storage = nullptr) noexcept;

    //! Opens the read-only title storage.
    //!
    //! @see SDL_OpenTitleStorage
    [[nodiscard]] static Storage openTitle(char const *override = nullptr) noexcept;

    //! Opens the read-only title storage, with properties.
    //!
    //! @see SDL_OpenTitleStorage
    [[nodiscard]] static Storage openTitle(char const *override, Properties const &props) noexcept;

    //! Opens the user storage.
    //!
    //! @see SDL_OpenUserStorage
    [[nodiscard]] static Storage openUser(char const *org, char const *app) noexcept;

    //! Opens the user storage, with properties.
    //!
    //! @see SDL_OpenUserStorage
    [[nodiscard]] static Storage openUser(char const *org, char const *app, Properties const &props) noexcept;

    //! Opens a storage on the local filesystem.
    //!
    //! @see SDL_OpenFileStorage
    [[nodiscard]] static Storage openFile(char const *path) noexcept;

    //! Opens a storage with custom operations.
    //!
    //! @see SDL_OpenStorage
    [[nodiscard]] static Storage open(std::unique_ptr<StorageInterface> iface) noexcept;

    //! Refers to a storage without owning it.
    [[nodiscard]] static Storage borrow(SDL_Storage *storage) noexcept;

    //! Closes the storage if this Storage owns it; the result is ignored.
    ~Storage();

    //! Not allowed: a Storage can be moved but not copied.
    Storage(Storage const &) = delete;

    //! Not allowed: a Storage can be moved but not copied.
    Storage &operator=(Storage const &) = delete;

    //! Move constructor.
    Storage(Storage &&other) noexcept;

    //! Move-assignment operator.
    Storage &operator=(Storage &&other) noexcept;

    //! Returns the storage, or nullptr if the Storage is empty.
    //!
    //! @return The storage, or nullptr.
    //! @warning   The returned pointer is borrowed. Do not close it.
    SDL_Storage *get() const noexcept { return storage_; }

    //! Returns true if this Storage owns its storage.
    //!
    //! @return true for an owner; false if empty or borrowed.
    bool owns() const noexcept { return owns_; }

    //! Releases the storage and returns it, or nullptr if there is none.
    SDL_Storage *release() noexcept;

    //! Gains ownership of a new storage, closing the old one if this Storage owns it.
    void reset(SDL_Storage *storage = nullptr) noexcept;

    //! Closes the storage if this Storage owns it, and leaves the Storage empty.
    //!
    //! @see SDL_CloseStorage
    bool close() noexcept;

    //! Exchanges the storages of two Storages.
    void swap(Storage &other) noexcept;

    //! Exchanges the storages of two Storages. Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The Storages to exchange
    friend void swap(Storage &a, Storage &b) noexcept { a.swap(b); }

    //! Returns true if the Storage refers to a storage.
    //!
    //! @return true if get() is not nullptr.
    explicit operator bool() const noexcept { return storage_ != nullptr; }

    //! Returns whether the storage is ready for access.
    //!
    //! @see SDL_StorageReady
    bool isReady() const noexcept;

    //! Waits until the storage is ready, polling every millisecond.
    bool waitUntilReady(Sint32 timeoutMS) const noexcept;

    //! Gets the size of a file.
    //!
    //! @see SDL_GetStorageFileSize
    bool getFileSize(char const *path, Uint64 *length) const noexcept;

    //! Gets information about a path.
    //!
    //! @see SDL_GetStoragePathInfo
    bool getPathInfo(char const *path, SDL_PathInfo *info = nullptr) const noexcept;

    //! Reads a file into a buffer.
    //!
    //! @see SDL_ReadStorageFile
    bool readFile(char const *path, void *destination, Uint64 length) const noexcept;

    //! Reads a whole file.
    [[nodiscard]] std::optional<std::vector<Uint8>> readFile(char const *path) const noexcept;

    //! Writes a file, creating it or truncating it.
    //!
    //! @see SDL_WriteStorageFile
    bool writeFile(char const *path, void const *source, Uint64 length) noexcept;

    //! Writes a file from a vector, creating it or truncating it.
    //!
    //! @see SDL_WriteStorageFile
    bool writeFile(char const *path, std::vector<Uint8> const &data) noexcept;

    //! Creates a directory.
    //!
    //! @see SDL_CreateStorageDirectory
    bool createDirectory(char const *path) noexcept;

    //! The callback of enumerateDirectory.
    using EnumerateCallback = std::function<SDL_EnumerationResult(char const *dirname, char const *fname)>;

    //! Enumerates a directory.
    //!
    //! @see SDL_EnumerateStorageDirectory
    bool enumerateDirectory(char const *path, EnumerateCallback const &callback) const noexcept;

    //! Removes a file or an empty directory.
    //!
    //! @see SDL_RemoveStoragePath
    bool removePath(char const *path) noexcept;

    //! Renames a path.
    //!
    //! @see SDL_RenameStoragePath
    bool renamePath(char const *oldpath, char const *newpath) noexcept;

    //! Copies a file.
    //!
    //! @see SDL_CopyStorageFile
    bool copyFile(char const *oldpath, char const *newpath) noexcept;

    //! Returns the space remaining in bytes, or 0 on failure.
    //!
    //! @see SDL_GetStorageSpaceRemaining
    Uint64 getSpaceRemaining() const noexcept;

    //! Lists the paths in a directory that match a pattern.
    //!
    //! @see SDL_GlobStorageDirectory
    [[nodiscard]] std::vector<std::string> globDirectory(char const *path = nullptr, char const *pattern = nullptr,
                                                         SDL_GlobFlags flags = 0) const noexcept;

  private:
    Storage(SDL_Storage *storage, bool owns) noexcept;

    SDL_Storage *storage_ = nullptr; // The storage; nullptr if empty.
    bool owns_ = false;              // Whether this Storage closes the storage.
};

} // namespace Sdlx
