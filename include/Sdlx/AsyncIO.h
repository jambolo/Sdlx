// Asynchronous file I/O: queues, file handles, results and loading a whole file.

#pragma once

#include "Memory.h"

#include <SDL3/SDL.h>

#include <any>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace Sdlx
{

namespace detail
{
template <typename T> struct SharedBlock;
} // namespace detail

//! The result of one finished asynchronous I/O task, as taken from an AsyncIOQueue.
//
//! An AsyncIOOutcome is move-only because it may own a buffer. It wraps SDL_AsyncIOOutcome and carries the buffer and
//! the user value that Sdlx kept for the task.
struct AsyncIOOutcome
{
    SDL_AsyncIOTaskType type = SDL_ASYNCIO_TASK_READ; //!< Read, write or close.
    SDL_AsyncIOResult result = SDL_ASYNCIO_FAILURE;   //!< Complete, failure or canceled.
    Uint64 offset = 0;                                //!< The file offset of the task.
    Uint64 bytesRequested = 0;                        //!< Bytes the task asked for (file size for loadFileAsync).
    Uint64 bytesTransferred = 0;                      //!< Bytes actually read or written.
    void *pointer = nullptr;                          //!< The buffer SDL used, as SDL reports it (nullptr for close).
    std::vector<Uint8> buffer;                        //!< A vector overload's vector, handed back unchanged in size.
    SdlPtr<Uint8[]> data;                             //!< loadFileAsync: the file, bytesTransferred bytes + '\0'.
    std::any userValue;                               //!< The value given when the task was started.
};

//! A copyable share of an SDL_AsyncIOQueue.
//
//! A queue collects the results of asynchronous I/O tasks. Copies of an AsyncIOQueue share one queue, and the last
//! copy destroys it with SDL_DestroyAsyncIOQueue. Destroying the last copy blocks until every task on the queue
//! finishes, and destroys the results nobody took. A close requested with pending tasks runs only after their results
//! are taken.
//!
//! After SDL_Quit every copy reads as empty and makes no SDL call: the queue leaks, and untaken results with their
//! buffers and user values leak.
//!
//! @warning    A caller buffer given to a raw read or write must stay valid until that task's result is taken from the
//!             queue (or the queue is destroyed, or forever after SDL_Quit).
//! @warning    A user value must not hold a copy of its own queue or an AsyncIO bound to it: the queue would never be
//!             destroyed.
//! @warning    Tasks must be started through Sdlx: a raw SDL call on get() gets no record, and its userdata may be
//!             misread as a key.
//! @warning    release() of a queue orphans its records: their vectors and user values leak.
class AsyncIOQueue
{
  public:
    //! Makes an empty queue. It makes no SDL call.
    AsyncIOQueue() noexcept = default;

    //! Creates a queue with SDL_CreateAsyncIOQueue. On failure the result is empty; call SDL_GetError for the reason.
    //!
    //! @return The new queue.
    [[nodiscard]] static AsyncIOQueue create();

    //! Adopts a queue, for example one made by SDL_CreateAsyncIOQueue.
    //!
    //! @param	queue	The queue, or nullptr for an empty AsyncIOQueue.
    explicit AsyncIOQueue(SDL_AsyncIOQueue *queue) noexcept;

    //! Copies a queue; both share the same SDL_AsyncIOQueue.
    //!
    //! @param	other	The queue to copy.
    AsyncIOQueue(AsyncIOQueue const &other) noexcept = default;

    //! Moves a queue; the source is left empty.
    //!
    //! @param	other	The queue to move from.
    AsyncIOQueue(AsyncIOQueue &&other) noexcept = default;

    //! Copy-assigns a queue; both share the same SDL_AsyncIOQueue.
    //!
    //! @param	other	The queue to copy.
    //! @return *this.
    AsyncIOQueue &operator=(AsyncIOQueue const &other) noexcept = default;

    //! Move-assigns a queue; the source is left empty.
    //!
    //! @param	other	The queue to move from.
    //! @return *this.
    AsyncIOQueue &operator=(AsyncIOQueue &&other) noexcept = default;

    //! Lets go of this copy. The last copy destroys the queue with SDL_DestroyAsyncIOQueue, which blocks until every
    //! task on the queue finishes.
    ~AsyncIOQueue() = default;

    //! Returns the SDL queue.
    //!
    //! @return The queue, or nullptr if empty or after SDL_Quit.
    SDL_AsyncIOQueue *get() const noexcept;

    //! Tells whether the AsyncIOQueue holds a live queue.
    //!
    //! @return true if get() is not nullptr.
    explicit operator bool() const noexcept;

    //! Disowns the queue for every copy: no copy destroys it. This copy becomes empty.
    //!
    //! @return The queue, or nullptr if empty or after SDL_Quit. The caller must SDL_DestroyAsyncIOQueue it.
    SDL_AsyncIOQueue *release() noexcept;

    //! Lets go of this copy; it is empty afterwards.
    void reset() noexcept;

    //! Exchanges two queues.
    //!
    //! @param	other	The queue to exchange with.
    void swap(AsyncIOQueue &other) noexcept;

    //! Takes a finished result without blocking, using SDL_GetAsyncIOResult. A hidden close of loadFileAsync is
    //! discarded.
    //!
    //! @return The result, or std::nullopt if none is ready. On an empty queue the error is "Parameter 'queue' is
    //!         invalid".
    std::optional<AsyncIOOutcome> getResult();

    //! Takes a finished result, waiting for one with SDL_WaitAsyncIOResult. It may return std::nullopt before the
    //! timeout.
    //!
    //! @param	timeoutMS	The longest time to wait in milliseconds; -1 waits forever.
    //! @return The result, or std::nullopt if none arrived. On an empty queue the error is "Parameter 'queue' is
    //!         invalid".
    std::optional<AsyncIOOutcome> waitResult(Sint32 timeoutMS);

    //! Wakes threads waiting on the queue, using SDL_SignalAsyncIOQueue. An empty queue does nothing.
    void signal() const noexcept;

  private:
    std::shared_ptr<detail::SharedBlock<SDL_AsyncIOQueue>> shared_; //!< The share; null if empty.
};

//! A move-only asynchronous file handle bound to an AsyncIOQueue.
//
//! An AsyncIO wraps an SDL_AsyncIO. Its tasks finish on the queue it is bound to; the handle keeps a copy of the
//! queue. The destructor requests a close with SDL_CloseAsyncIO, whose result arrives on the queue as an
//! SDL_ASYNCIO_TASK_CLOSE outcome with an empty user value. A close requested with pending tasks runs only after
//! their results are taken.
//!
//! After SDL_Quit the handle reads as empty and makes no SDL call: the handle and its file stay open and leak.
//!
//! @warning    A caller buffer given to a raw read or write must stay valid until that task's result is taken from the
//!             queue (or the queue is destroyed, or forever after SDL_Quit).
//! @warning    A user value must not hold a copy of its own queue or an AsyncIO bound to it: the queue would never be
//!             destroyed.
//! @warning    Tasks must be started through Sdlx: a raw SDL call on get() gets no record, and its userdata may be
//!             misread as a key.
//! @warning    Do not adopt a handle another AsyncIO owns.
class AsyncIO
{
  public:
    //! Makes an empty AsyncIO. It makes no SDL call.
    AsyncIO() noexcept;

    //! Opens a file with SDL_AsyncIOFromFile. On failure the AsyncIO is empty; call SDL_GetError for the reason.
    //!
    //! @param	file	The path of the file.
    //! @param	mode	The open mode: "r", "w", "r+" or "w+".
    //! @param	queue	The queue the tasks of this handle finish on; not empty.
    AsyncIO(char const *file, char const *mode, AsyncIOQueue const &queue);

    //! Adopts a handle, for example one made by SDL_AsyncIOFromFile. If queue is empty the handle is not taken and
    //! the error is "Parameter 'queue' is invalid".
    //!
    //! @param	asyncio		The handle, or nullptr for an empty AsyncIO.
    //! @param	queue		The queue the handle's tasks finish on; not empty.
    AsyncIO(SDL_AsyncIO *asyncio, AsyncIOQueue const &queue) noexcept;

    //! Moves a handle; the source is left empty.
    //!
    //! @param	other	The AsyncIO to move from.
    AsyncIO(AsyncIO &&other) noexcept;

    //! Closes the current handle (see the destructor), then takes the handle of another; the source is left empty.
    //!
    //! @param	other	The AsyncIO to move from.
    //! @return *this.
    AsyncIO &operator=(AsyncIO &&other) noexcept;

    //! Not copyable.
    AsyncIO(AsyncIO const &) = delete;

    //! Not copy-assignable.
    AsyncIO &operator=(AsyncIO const &) = delete;

    //! Requests a close with SDL_CloseAsyncIO, without flushing. The SDL error string is left unchanged.
    ~AsyncIO();

    //! Returns the SDL handle.
    //!
    //! @return The handle, or nullptr if empty or after SDL_Quit.
    SDL_AsyncIO *get() const noexcept;

    //! Tells whether the AsyncIO holds a live handle.
    //!
    //! @return true if get() is not nullptr.
    explicit operator bool() const noexcept;

    //! Returns the queue the handle is bound to.
    //!
    //! @return A copy of the queue, or an empty AsyncIOQueue if the AsyncIO is empty.
    AsyncIOQueue getQueue() const;

    //! Gives up the handle and the queue copy. The AsyncIO is empty afterwards.
    //!
    //! @return The handle, or nullptr if empty or after SDL_Quit. The caller must SDL_CloseAsyncIO it.
    SDL_AsyncIO *release() noexcept;

    //! Requests a close as the destructor does, and leaves the AsyncIO empty.
    void reset() noexcept;

    //! Exchanges two handles.
    //!
    //! @param	other	The AsyncIO to exchange with.
    void swap(AsyncIO &other) noexcept;

    //! Returns the size of the file with SDL_GetAsyncIOSize.
    //!
    //! @return The size in bytes, or -1 on failure (call SDL_GetError for the reason).
    Sint64 getSize() const;

    //! Starts reading into a caller buffer with SDL_ReadAsyncIO.
    //!
    //! @param	buffer		The buffer; not nullptr.
    //! @param	offset		The file offset to read from.
    //! @param	size		The number of bytes to read.
    //! @param	userValue	A value handed back in the result.
    //! @return true if the task started (call SDL_GetError for the reason otherwise).
    bool read(void *buffer, Uint64 offset, Uint64 size, std::any userValue = {});

    //! Starts reading into a vector with SDL_ReadAsyncIO. The vector moves into the task and comes back in the result
    //! with its size unchanged. On failure it stays in the argument.
    //!
    //! @param	buffer		The vector; not empty. It reads buffer.size() bytes.
    //! @param	offset		The file offset to read from.
    //! @param	userValue	A value handed back in the result.
    //! @return true if the task started (call SDL_GetError for the reason otherwise).
    bool read(std::vector<Uint8> &&buffer, Uint64 offset, std::any userValue = {});

    //! Starts writing from a caller buffer with SDL_WriteAsyncIO.
    //!
    //! @param	buffer		The data; not nullptr.
    //! @param	offset		The file offset to write at.
    //! @param	size		The number of bytes to write.
    //! @param	userValue	A value handed back in the result.
    //! @return true if the task started (call SDL_GetError for the reason otherwise).
    bool write(void const *buffer, Uint64 offset, Uint64 size, std::any userValue = {});

    //! Starts writing a vector with SDL_WriteAsyncIO. The vector moves into the task and comes back in the result. On
    //! failure it stays in the argument.
    //!
    //! @param	buffer		The data; not empty. It writes buffer.size() bytes.
    //! @param	offset		The file offset to write at.
    //! @param	userValue	A value handed back in the result.
    //! @return true if the task started (call SDL_GetError for the reason otherwise).
    bool write(std::vector<Uint8> &&buffer, Uint64 offset, std::any userValue = {});

    //! Requests a close with SDL_CloseAsyncIO. On success the AsyncIO is empty; the result arrives on the queue.
    //!
    //! @param	flush		true to flush the file to disk before closing.
    //! @param	userValue	A value handed back in the result.
    //! @return true if the close was requested (call SDL_GetError for the reason otherwise).
    bool close(bool flush, std::any userValue = {});

  private:
    SDL_AsyncIO *handle_ = nullptr; //!< The handle, nullptr if empty.
    std::uint64_t session_ = 0;     //!< The SDL session the handle was made in.
    AsyncIOQueue queue_;            //!< The queue the handle is bound to.
};

//! Loads a whole file asynchronously with SDL_LoadFileAsync. The result's data holds the file followed by a '\0', and
//! its bytesRequested is the file size. The hidden close SDL requests is not reported on the queue.
//!
//! @param	file		The path of the file.
//! @param	queue		The queue the result arrives on; not empty.
//! @param	userValue	A value handed back in the result.
//! @return true if the task started (call SDL_GetError for the reason otherwise).
bool loadFileAsync(char const *file, AsyncIOQueue const &queue, std::any userValue = {});

} // namespace Sdlx
