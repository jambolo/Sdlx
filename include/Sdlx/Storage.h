// A wrapper of an SDL storage container, and a base class for custom storages.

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
//
//! SDL calls these functions on the thread that calls the Storage function. The paths arrive already validated by SDL:
//! they are `/`-separated, relative, and never nullptr. close is called once, when SDL closes the storage; then the
//! object is deleted. Every default behaves exactly as SDL does when the operation is not provided.
//!
//! @warning    The functions run behind noexcept trampolines, so a function that throws terminates the program. Catch
//!             inside it.
class StorageInterface
{
  public:
    //! Creates the interface.
    StorageInterface() = default;

    StorageInterface(StorageInterface const &) = delete;
    StorageInterface &operator=(StorageInterface const &) = delete;

    //! Destructor. Pure, so the class is abstract; it is defined, as the default.
    virtual ~StorageInterface() = 0;

    //! Releases what the storage holds. Called once, when SDL closes the storage; the object is deleted right after.
    //! The default does nothing and returns true.
    //!
    //! @return true on success; SDL_CloseStorage returns it.
    virtual bool close();

    //! Returns whether the storage is ready for access. The default returns true.
    virtual bool ready();

    //! Enumerates a directory. The default sets the error "That operation is not supported" and returns false.
    //!
    //! @param	path		The directory
    //! @param	callback	SDL's callback, to call once per entry
    //! @param	userdata	The value to pass to callback
    //! @return true on success.
    //! @warning   Call callback(userdata, dirname, fname) only before this function returns.
    virtual bool enumerateDirectory(char const *path, SDL_EnumerateDirectoryCallback callback, void *userdata);

    //! Gets information about a path. The default sets the error "That operation is not supported" and returns false.
    //!
    //! @param	path	The path
    //! @param	info	The information to fill; it may be nullptr
    //! @return true on success.
    virtual bool getPathInfo(char const *path, SDL_PathInfo *info);

    //! Reads a file. The default sets the error "That operation is not supported" and returns false.
    //!
    //! @param	path		The path of the file
    //! @param	destination	The buffer to read into
    //! @param	length		The size of the file in bytes
    //! @return true on success.
    virtual bool readFile(char const *path, void *destination, Uint64 length);

    //! Writes a file. The default sets the error "That operation is not supported" and returns false.
    //!
    //! @param	path	The path of the file
    //! @param	source	The bytes to write
    //! @param	length	The number of bytes
    //! @return true on success.
    virtual bool writeFile(char const *path, void const *source, Uint64 length);

    //! Creates a directory. The default sets the error "That operation is not supported" and returns false.
    //!
    //! @param	path	The path of the directory
    //! @return true on success.
    virtual bool createDirectory(char const *path);

    //! Removes a file or an empty directory. The default sets the error "That operation is not supported" and returns
    //! false.
    //!
    //! @param	path	The path
    //! @return true on success.
    virtual bool removePath(char const *path);

    //! Renames a path. The default sets the error "That operation is not supported" and returns false.
    //!
    //! @param	oldpath	The current path
    //! @param	newpath	The new path
    //! @return true on success.
    virtual bool renamePath(char const *oldpath, char const *newpath);

    //! Copies a file. The default sets the error "That operation is not supported" and returns false.
    //!
    //! @param	oldpath	The path of the file
    //! @param	newpath	The path of the copy
    //! @return true on success.
    virtual bool copyFile(char const *oldpath, char const *newpath);

    //! Returns the space remaining in bytes. The default sets the error "That operation is not supported" and returns
    //! 0.
    virtual Uint64 getSpaceRemaining();
};

//! A wrapper for an SDL_Storage: an owner, a borrowed handle, or empty.
//
//! An empty Storage (default-constructed, moved-from, reset, closed, or a failed factory) refers to no storage. An
//! owner refers to a storage and closes it with SDL_CloseStorage when it is destroyed, reset, move-assigned or
//! close()d. A borrowed handle (see borrow) refers to a storage it never closes.
//!
//! Nothing but the owner closes a storage, and storages survive SDL_Quit, so an owner needs no observation. A Storage
//! works with SDL never initialized, as far as the backend does.
//!
//! Sdlx makes the checks that SDL makes only when parameter checking is compiled in: an empty Storage, a nullptr path,
//! a path with a backslash or a relative component, and the like. A failed check sets SDL's own message and makes no
//! SDL call. No exception crosses the API: a failed factory gives an empty Storage, and the other functions return a
//! failure value; the reason is in SDL_GetError.
//!
//! All paths are UTF-8, `/`-separated and relative to the root of the storage.
//!
//! @warning    Use a storage from one thread at a time.
class Storage
{
  public:
    //! Adopts a storage. The Storage is empty if storage is nullptr.
    //!
    //! @param	storage	The storage to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_CloseStorage.
    explicit Storage(SDL_Storage *storage = nullptr) noexcept;

    //! Opens the read-only title storage. On failure, the Storage is empty.
    //!
    //! @param	override	The root of the storage, or nullptr for the application's base path
    [[nodiscard]] static Storage openTitle(char const *override = nullptr) noexcept;

    //! Opens the read-only title storage, with properties. On failure, the Storage is empty.
    //!
    //! @param	override	The root of the storage, or nullptr for the application's base path
    //! @param	props		The properties for the backend
    [[nodiscard]] static Storage openTitle(char const *override, Properties const &props) noexcept;

    //! Opens the user storage. The generic backend creates the preference directory. On failure, the Storage is empty.
    //!
    //! @param	org	The name of your organization
    //! @param	app	The name of your application; nullptr gives an empty Storage
    [[nodiscard]] static Storage openUser(char const *org, char const *app) noexcept;

    //! Opens the user storage, with properties. On failure, the Storage is empty.
    //!
    //! @param	org		The name of your organization
    //! @param	app		The name of your application; nullptr gives an empty Storage
    //! @param	props	The properties for the backend
    [[nodiscard]] static Storage openUser(char const *org, char const *app, Properties const &props) noexcept;

    //! Opens a storage on the local filesystem. On failure, the Storage is empty.
    //!
    //! @param	path	The base path
    //! @warning   nullptr or "" opens the filesystem root. A relative path is relative to the current directory. The
    //!            directory need not exist.
    [[nodiscard]] static Storage openFile(char const *path) noexcept;

    //! Opens a storage with custom operations. The storage owns the object; it is deleted after close is called. If
    //! iface is nullptr, or SDL fails to open the storage, the Storage is empty (the object is then deleted without
    //! close being called).
    //!
    //! @param	iface	The operations of the storage
    [[nodiscard]] static Storage open(std::unique_ptr<StorageInterface> iface) noexcept;

    //! Refers to a storage without owning it. The Storage never closes it. It is empty if storage is nullptr.
    //!
    //! @param	storage	The storage. It may be nullptr.
    //! @warning   No observation is possible: the storage must stay open while the handle is used.
    [[nodiscard]] static Storage borrow(SDL_Storage *storage) noexcept;

    //! Destructor. Closes the storage if this Storage owns it; the result is ignored.
    ~Storage();

    Storage(Storage const &) = delete;
    Storage &operator=(Storage const &) = delete;

    //! Move constructor. The source is left empty.
    //!
    //! @param	other	The Storage to move from
    Storage(Storage &&other) noexcept;

    //! Move-assignment operator. The storage this Storage owned is closed.
    //!
    //! @param	other	The Storage to move from
    Storage &operator=(Storage &&other) noexcept;

    //! Returns the storage, or nullptr if the Storage is empty.
    //!
    //! @warning   The returned pointer is borrowed. Do not close it.
    SDL_Storage *get() const noexcept { return storage_; }

    //! Returns true if this Storage owns its storage.
    bool owns() const noexcept { return owns_; }

    //! Releases the storage and returns it, or nullptr if there is none. The Storage is left empty and does not close
    //! it.
    //!
    //! @warning   The caller must SDL_CloseStorage an owned storage.
    SDL_Storage *release() noexcept;

    //! Gains ownership of a new storage, closing the old one if this Storage owns it. The result of the close is
    //! ignored.
    //!
    //! @param	storage	The storage to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_CloseStorage.
    void reset(SDL_Storage *storage = nullptr) noexcept;

    //! Closes the storage if this Storage owns it, and leaves the Storage empty, even when the close fails. A borrowed
    //! handle is forgotten; an empty Storage is left as it is.
    //!
    //! @return The result of SDL_CloseStorage; true if nothing was closed.
    bool close() noexcept;

    //! Exchanges the storages of two Storages.
    //!
    //! @param	other	The Storage to exchange with
    void swap(Storage &other) noexcept;

    //! Exchanges the storages of two Storages. Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The Storages to exchange
    friend void swap(Storage &a, Storage &b) noexcept { a.swap(b); }

    //! Returns true if the Storage refers to a storage.
    explicit operator bool() const noexcept { return storage_ != nullptr; }

    //! Returns whether the storage is ready for access.
    bool isReady() const noexcept;

    //! Waits until the storage is ready, polling every millisecond.
    //!
    //! @param	timeoutMS	The time to wait in milliseconds; 0 checks once, a negative value waits without limit
    //! @return true if the storage is ready; false on timeout (the error is "The storage is not ready") or if the
    //!         Storage is empty.
    //! @warning   SDL has no readiness event. A backend that needs the event loop never becomes ready while the
    //!            calling thread waits here.
    bool waitUntilReady(Sint32 timeoutMS) const noexcept;

    //! Gets the size of a file.
    //!
    //! @param	path	The path of the file
    //! @param	length	Set to the size in bytes, 0 on failure. It may be nullptr.
    //! @return true on success.
    bool getFileSize(char const *path, Uint64 *length) const noexcept;

    //! Gets information about a path.
    //!
    //! @param	path	The path
    //! @param	info	Set to the information, zeroed on failure. It may be nullptr.
    //! @return true on success.
    bool getPathInfo(char const *path, SDL_PathInfo *info = nullptr) const noexcept;

    //! Reads a file into a buffer.
    //!
    //! @param	path		The path of the file
    //! @param	destination	The buffer. It may be nullptr only if length is 0.
    //! @param	length		The size of the file in bytes; it must be exact
    //! @return true on success.
    bool readFile(char const *path, void *destination, Uint64 length) const noexcept;

    //! Reads a whole file.
    //!
    //! @param	path	The path of the file
    //! @return The bytes, or nullopt on failure.
    //! @warning   A file that changes size between the query and the read fails, or reads a prefix.
    [[nodiscard]] std::optional<std::vector<Uint8>> readFile(char const *path) const noexcept;

    //! Writes a file, creating it or truncating it. The parent directories are not created.
    //!
    //! @param	path	The path of the file
    //! @param	source	The bytes. It may be nullptr only if length is 0.
    //! @param	length	The number of bytes
    //! @return true on success.
    bool writeFile(char const *path, void const *source, Uint64 length) noexcept;

    //! Writes a file, creating it or truncating it. The parent directories are not created.
    //!
    //! @param	path	The path of the file
    //! @param	data	The bytes
    //! @return true on success.
    bool writeFile(char const *path, std::vector<Uint8> const &data) noexcept;

    //! Creates a directory. It is not recursive.
    //!
    //! @param	path	The path of the directory
    //! @return true on success.
    bool createDirectory(char const *path) noexcept;

    //! The callback of enumerateDirectory.
    using EnumerateCallback = std::function<SDL_EnumerationResult(char const *dirname, char const *fname)>;

    //! Enumerates a directory. The callback runs synchronously on the calling thread, before the function returns.
    //!
    //! @param	path		The directory; nullptr or "" is the root
    //! @param	callback	It returns SDL_ENUM_CONTINUE to go on, SDL_ENUM_SUCCESS to stop with true, SDL_ENUM_FAILURE
    //!                     to stop with false
    //! @return true on success.
    //! @warning   The callback must not throw: it runs behind a noexcept trampoline.
    bool enumerateDirectory(char const *path, EnumerateCallback const &callback) const noexcept;

    //! Removes a file or an empty directory.
    //!
    //! @param	path	The path
    //! @return true on success.
    bool removePath(char const *path) noexcept;

    //! Renames a path.
    //!
    //! @param	oldpath	The current path
    //! @param	newpath	The new path
    //! @return true on success.
    bool renamePath(char const *oldpath, char const *newpath) noexcept;

    //! Copies a file.
    //!
    //! @param	oldpath	The path of the file
    //! @param	newpath	The path of the copy
    //! @return true on success.
    bool copyFile(char const *oldpath, char const *newpath) noexcept;

    //! Returns the space remaining in bytes, or 0 on failure.
    Uint64 getSpaceRemaining() const noexcept;

    //! Lists the paths in a directory that match a pattern.
    //!
    //! @param	path	The directory; nullptr or "" is the root
    //! @param	pattern	The glob pattern; nullptr matches everything
    //! @param	flags	SDL_GLOB_CASEINSENSITIVE or 0
    //! @return The paths, relative to path and `/`-separated; empty on failure.
    [[nodiscard]] std::vector<std::string> globDirectory(char const *path = nullptr, char const *pattern = nullptr,
                                                         SDL_GlobFlags flags = 0) const noexcept;

  private:
    //! Creates a handle.
    //!
    //! @param	storage	The storage
    //! @param	owns	Whether the handle owns it
    Storage(SDL_Storage *storage, bool owns) noexcept;

    SDL_Storage *storage_ = nullptr; //!< The storage; nullptr if empty.
    bool owns_ = false;              //!< Whether this Storage closes the storage.
};

} // namespace Sdlx
