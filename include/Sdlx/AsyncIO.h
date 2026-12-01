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
//!
//! An AsyncIOOutcome is move-only because it may own a buffer. It wraps SDL_AsyncIOOutcome and also carries the
//! vector and the user value given when the task was started.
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
//!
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
//! @warning    Start tasks through Sdlx only: the result of a task started by a raw SDL call on get() may be handed
//!             the vector and the user value of another task.
//! @warning    release() of a queue leaks the vectors and user values of its untaken results.
class AsyncIOQueue
{
  public:
    //! Makes an empty queue. It makes no SDL call.
    AsyncIOQueue() noexcept = default;

    //! Creates a queue (wraps SDL_CreateAsyncIOQueue).
    [[nodiscard]] static AsyncIOQueue create();

    //! Adopts a queue, for example one made by SDL_CreateAsyncIOQueue.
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
    //! The queue this AsyncIOQueue shared is let go of, as the destructor does.
    //!
    //! @param	other	The queue to copy.
    //! @return This AsyncIOQueue.
    AsyncIOQueue &operator=(AsyncIOQueue const &other) noexcept = default;

    //! Move-assigns a queue; the source is left empty.
    //!
    //! The queue this AsyncIOQueue shared is let go of, as the destructor does.
    //!
    //! @param	other	The queue to move from.
    //! @return This AsyncIOQueue.
    AsyncIOQueue &operator=(AsyncIOQueue &&other) noexcept = default;

    //! Lets go of this copy. The last copy destroys the queue with SDL_DestroyAsyncIOQueue, which blocks until every
    //! task on the queue finishes.
    ~AsyncIOQueue() = default;

    //! Returns the SDL queue.
    SDL_AsyncIOQueue *get() const noexcept;

    //! Tells whether the AsyncIOQueue holds a live queue.
    explicit operator bool() const noexcept;

    //! Disowns the queue for every copy, so that no copy destroys it, and empties this copy.
    SDL_AsyncIOQueue *release() noexcept;

    //! Lets go of this copy; it is empty afterwards.
    void reset() noexcept;

    //! Exchanges two queues.
    void swap(AsyncIOQueue &other) noexcept;

    //! Takes a finished result without blocking (wraps SDL_GetAsyncIOResult).
    std::optional<AsyncIOOutcome> getResult();

    //! Takes a finished result, waiting for one (wraps SDL_WaitAsyncIOResult).
    std::optional<AsyncIOOutcome> waitResult(Sint32 timeoutMS);

    //! Wakes the threads waiting on the queue (wraps SDL_SignalAsyncIOQueue).
    void signal() const noexcept;

  private:
    std::shared_ptr<detail::SharedBlock<SDL_AsyncIOQueue>> shared_; // The share; null if empty.
};

//! A move-only asynchronous file handle bound to an AsyncIOQueue.
//!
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
//! @warning    Start tasks through Sdlx only: the result of a task started by a raw SDL call on get() may be handed
//!             the vector and the user value of another task.
//! @warning    Do not adopt a handle another AsyncIO owns.
class AsyncIO
{
  public:
    //! Makes an empty AsyncIO.
    AsyncIO() noexcept;

    //! Opens a file (wraps SDL_AsyncIOFromFile).
    AsyncIO(char const *file, char const *mode, AsyncIOQueue const &queue);

    //! Adopts a handle, for example one made by SDL_AsyncIOFromFile.
    AsyncIO(SDL_AsyncIO *asyncio, AsyncIOQueue const &queue) noexcept;

    //! Moves a handle; the source is left empty.
    AsyncIO(AsyncIO &&other) noexcept;

    //! Requests a close of the current handle as the destructor does, then takes over the handle of another.
    AsyncIO &operator=(AsyncIO &&other) noexcept;

    //! Not allowed: an AsyncIO can be moved but not copied.
    AsyncIO(AsyncIO const &) = delete;

    //! Not allowed: an AsyncIO can be moved but not copied.
    AsyncIO &operator=(AsyncIO const &) = delete;

    //! Requests a close with SDL_CloseAsyncIO, without flushing.
    ~AsyncIO();

    //! Returns the SDL handle.
    SDL_AsyncIO *get() const noexcept;

    //! Tells whether the AsyncIO holds a live handle.
    explicit operator bool() const noexcept;

    //! Returns the queue the handle is bound to.
    AsyncIOQueue getQueue() const;

    //! Gives up the handle and the queue copy, and leaves the AsyncIO empty.
    SDL_AsyncIO *release() noexcept;

    //! Requests a close with SDL_CloseAsyncIO as the destructor does, and leaves the AsyncIO empty.
    void reset() noexcept;

    //! Exchanges two handles.
    void swap(AsyncIO &other) noexcept;

    //! Returns the size of the file (wraps SDL_GetAsyncIOSize).
    Sint64 getSize() const;

    //! Starts reading into a caller buffer (wraps SDL_ReadAsyncIO).
    bool read(void *buffer, Uint64 offset, Uint64 size, std::any userValue = {});

    //! Starts reading into a vector (wraps SDL_ReadAsyncIO).
    bool read(std::vector<Uint8> &&buffer, Uint64 offset, std::any userValue = {});

    //! Starts writing from a caller buffer (wraps SDL_WriteAsyncIO).
    bool write(void const *buffer, Uint64 offset, Uint64 size, std::any userValue = {});

    //! Starts writing a vector (wraps SDL_WriteAsyncIO).
    bool write(std::vector<Uint8> &&buffer, Uint64 offset, std::any userValue = {});

    //! Requests a close (wraps SDL_CloseAsyncIO).
    bool close(bool flush, std::any userValue = {});

  private:
    SDL_AsyncIO *handle_ = nullptr; // The handle, nullptr if empty.
    std::uint64_t session_ = 0;     // The SDL session the handle was made in.
    AsyncIOQueue queue_;            // The queue the handle is bound to.
};

//! Loads a whole file asynchronously (wraps SDL_LoadFileAsync).
bool loadFileAsync(char const *file, AsyncIOQueue const &queue, std::any userValue = {});

} // namespace Sdlx
