// Asynchronous file I/O: queues, file handles, results and loading a whole file.

#include "AsyncIO.h"

#include "ErrorSaver.h"
#include "Lifetime.h"

#include <chrono>
#include <mutex>
#include <new>
#include <unordered_map>
#include <utility>

namespace Sdlx
{

namespace
{

// What Sdlx remembers about one started task. The queue is compared, never dereferenced; nullptr marks an orphan.
// SDL's userdata for a task is its record's key, never a pointer, so a task started by a raw SDL call gets no
// record, and its userdata may be misread as the key of another task's record.
struct Record
{
    SDL_AsyncIOQueue *queue;
    std::uint64_t session;
    std::vector<Uint8> buffer;
    std::any userValue;
};

struct Registry
{
    std::mutex mutex;
    std::unordered_map<std::uintptr_t, Record> records;
    std::uintptr_t next = 1;
};

// The registry is never destroyed: results may be taken during static destruction.
Registry &registry()
{
    static Registry *s_registry = new Registry;
    return *s_registry;
}

// Its address marks an outcome SDL did not fill in. It is never dereferenced.
char s_sentinel;

// Registers a record for a task about to start. A buffer, if given, moves into the record, and *data is set to the
// record's buffer. The user value moves in. Returns the key, or 0 with SDL's out-of-memory error.
std::uintptr_t addRecord(SDL_AsyncIOQueue *queue, std::vector<Uint8> *buffer, std::any &userValue, void **data)
{
    try
    {
        Registry &reg = registry();
        std::lock_guard<std::mutex> lock(reg.mutex);
        // Reserve first so that nothing can fail after the values moved.
        reg.records.reserve(reg.records.size() + 1);
        std::uintptr_t const key = reg.next;
        auto const result = reg.records.emplace(key, Record{queue, detail::currentSession(), {}, {}});
        ++reg.next;
        Record &record = result.first->second;
        if (buffer != nullptr)
        {
            record.buffer = std::move(*buffer);
            if (data != nullptr)
            {
                *data = record.buffer.data();
            }
        }
        record.userValue = std::move(userValue);
        return key;
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return 0;
    }
}

// Removes and returns the record of a key, if any. The caller destroys it outside the lock.
std::optional<Record> takeRecord(std::uintptr_t key)
{
    if (key == 0)
    {
        return std::nullopt;
    }
    Registry &reg = registry();
    std::lock_guard<std::mutex> lock(reg.mutex);
    auto const found = reg.records.find(key);
    if (found == reg.records.end())
    {
        return std::nullopt;
    }
    std::optional<Record> record(std::move(found->second));
    reg.records.erase(found);
    return record;
}

// Turns an SDL outcome into an AsyncIOOutcome, taking the record of its key.
AsyncIOOutcome convert(SDL_AsyncIOOutcome const &outcome)
{
    AsyncIOOutcome result;
    result.type = outcome.type;
    result.result = outcome.result;
    result.offset = outcome.offset;
    result.bytesRequested = outcome.bytes_requested;
    result.bytesTransferred = outcome.bytes_transferred;
    result.pointer = outcome.buffer;
    std::optional<Record> record = takeRecord(reinterpret_cast<std::uintptr_t>(outcome.userdata));
    if (record.has_value())
    {
        result.buffer = std::move(record->buffer);
        result.userValue = std::move(record->userValue);
    }
    if (outcome.type == SDL_ASYNCIO_TASK_READ && outcome.asyncio == nullptr)
    {
        result.data.reset(static_cast<Uint8 *>(outcome.buffer));
    }
    return result;
}

// Takes one result, getting or waiting for it. A hidden close of SDL_LoadFileAsync is discarded and the take retried.
std::optional<AsyncIOOutcome> takeResult(SDL_AsyncIOQueue *queue, bool wait, Sint32 timeoutMS)
{
    if (queue == nullptr)
    {
        SDL_InvalidParamError("queue");
        return std::nullopt;
    }
    bool const bounded = wait && timeoutMS >= 0;
    auto const deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(bounded ? timeoutMS : 0);
    bool first = true;
    for (;;)
    {
        Sint32 timeout = timeoutMS;
        if (!first && bounded)
        {
            auto const remaining =
                std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now());
            if (remaining.count() <= 0)
            {
                return std::nullopt;
            }
            timeout = static_cast<Sint32>(remaining.count());
        }
        first = false;
        SDL_AsyncIOOutcome outcome;
        SDL_zero(outcome);
        outcome.asyncio = reinterpret_cast<SDL_AsyncIO *>(&s_sentinel);
        bool const got = wait ? SDL_WaitAsyncIOResult(queue, &outcome, timeout) : SDL_GetAsyncIOResult(queue, &outcome);
        if (got)
        {
            return std::optional<AsyncIOOutcome>(convert(outcome));
        }
        if (outcome.asyncio != nullptr)
        {
            return std::nullopt;
        }
        // A hidden close was consumed: retry.
    }
}

// Destroys a queue once every task Sdlx started on it has been taken.
void SDLCALL destroyQueue(SDL_AsyncIOQueue *queue)
{
    for (;;)
    {
        bool pending = false;
        {
            Registry &reg = registry();
            std::lock_guard<std::mutex> lock(reg.mutex);
            std::uint64_t const session = detail::currentSession();
            for (auto const &entry : reg.records)
            {
                if (entry.second.queue == queue && entry.second.session == session)
                {
                    pending = true;
                    break;
                }
            }
        }
        if (!pending)
        {
            break;
        }
        SDL_AsyncIOOutcome outcome;
        SDL_zero(outcome);
        outcome.asyncio = reinterpret_cast<SDL_AsyncIO *>(&s_sentinel);
        if (SDL_WaitAsyncIOResult(queue, &outcome, -1))
        {
            AsyncIOOutcome discarded = convert(outcome); // destroyed here, outside the lock
        }
    }
    SDL_DestroyAsyncIOQueue(queue);
}

// Requests a close. When fallback is true and no record can be made, the close goes without one.
bool requestClose(SDL_AsyncIO *handle, bool flush, SDL_AsyncIOQueue *queue, std::any &&userValue, bool fallback)
{
    std::uintptr_t const key = addRecord(queue, nullptr, userValue, nullptr);
    if (key == 0 && !fallback)
    {
        return false;
    }
    bool const ok = SDL_CloseAsyncIO(handle, flush, queue, reinterpret_cast<void *>(key));
    if (!ok)
    {
        takeRecord(key);
    }
    return ok;
}

} // namespace

//! @return The new queue, or an empty AsyncIOQueue on failure (call SDL_GetError for the reason).
AsyncIOQueue AsyncIOQueue::create()
{
    return AsyncIOQueue(SDL_CreateAsyncIOQueue());
}

//! @param	queue	The queue, or nullptr for an empty AsyncIOQueue.
//! @warning   Ownership is transferred. Do not call SDL_DestroyAsyncIOQueue, and never adopt a queue that another
//!            AsyncIOQueue owns.
// The last copy destroys the queue with destroyQueue, which first drains the results of the tasks Sdlx started on it.
AsyncIOQueue::AsyncIOQueue(SDL_AsyncIOQueue *queue) noexcept
{
    if (queue != nullptr)
    {
        detail::Shared<SDL_AsyncIOQueue> shared(queue, destroyQueue);
        shared_ = std::move(shared);
    }
}

//! @return The queue, or nullptr if empty or after SDL_Quit.
SDL_AsyncIOQueue *AsyncIOQueue::get() const noexcept
{
    return detail::sharedGet(shared_);
}

//! @return true if get() is not nullptr.
AsyncIOQueue::operator bool() const noexcept
{
    return get() != nullptr;
}

//! @return The queue, or nullptr if empty or after SDL_Quit. The caller must destroy it with SDL_DestroyAsyncIOQueue.
//! @warning   The vectors and user values of the queue's untaken results leak.
// The queue's records are orphaned: destroyQueue no longer waits for them.
SDL_AsyncIOQueue *AsyncIOQueue::release() noexcept
{
    SDL_AsyncIOQueue *raw = detail::sharedRelease(shared_);
    if (raw != nullptr)
    {
        Registry &reg = registry();
        std::lock_guard<std::mutex> lock(reg.mutex);
        for (auto &entry : reg.records)
        {
            if (entry.second.queue == raw)
            {
                entry.second.queue = nullptr;
            }
        }
    }
    return raw;
}

//! @details The last copy destroys the queue with SDL_DestroyAsyncIOQueue, as the destructor does.
void AsyncIOQueue::reset() noexcept
{
    shared_.reset();
}

//! @param	other	The queue to exchange with.
void AsyncIOQueue::swap(AsyncIOQueue &other) noexcept
{
    shared_.swap(other.shared_);
}

//! @details The hidden close that SDL requests for loadFileAsync is not reported.
//!
//! @return The result, or std::nullopt if none is ready. On an empty queue the error is "Parameter 'queue' is
//!         invalid".
std::optional<AsyncIOOutcome> AsyncIOQueue::getResult()
{
    return takeResult(get(), false, 0);
}

//! @details It may return std::nullopt before the timeout, for example after signal(). The hidden close that SDL
//! requests for loadFileAsync is not reported.
//!
//! @param	timeoutMS	The longest time to wait in milliseconds; -1 waits forever.
//! @return The result, or std::nullopt if none arrived. On an empty queue the error is "Parameter 'queue' is
//!         invalid".
// SDL's wait returns false both when it consumes a hidden close and on a timeout, a signal or a spurious wake; only the
// first is retried, with the time left.
std::optional<AsyncIOOutcome> AsyncIOQueue::waitResult(Sint32 timeoutMS)
{
    return takeResult(get(), true, timeoutMS);
}

//! @details An empty queue makes no SDL call.
void AsyncIOQueue::signal() const noexcept
{
    SDL_AsyncIOQueue *queue = get();
    if (queue != nullptr)
    {
        SDL_SignalAsyncIOQueue(queue);
    }
}

//! @details It makes no SDL call.
AsyncIO::AsyncIO() noexcept
{
}

//! @details On failure the AsyncIO is empty; call SDL_GetError for the reason. A null file or mode, or an empty queue,
//! fails with "Parameter 'file' is invalid", "Parameter 'mode' is invalid" or "Parameter 'queue' is invalid".
//!
//! @param	file	The path of the file.
//! @param	mode	The open mode: "r", "w", "r+" or "w+".
//! @param	queue	The queue the tasks of this handle finish on; not empty.
AsyncIO::AsyncIO(char const *file, char const *mode, AsyncIOQueue const &queue)
{
    if (file == nullptr)
    {
        SDL_InvalidParamError("file");
        return;
    }
    if (mode == nullptr)
    {
        SDL_InvalidParamError("mode");
        return;
    }
    if (!queue)
    {
        SDL_InvalidParamError("queue");
        return;
    }
    std::uint64_t const session = detail::currentSession();
    if (session == 0)
    {
        return;
    }
    SDL_AsyncIO *handle = SDL_AsyncIOFromFile(file, mode);
    if (handle == nullptr)
    {
        return;
    }
    handle_ = handle;
    session_ = session;
    queue_ = queue;
}

//! @details If queue is empty the handle is not taken and the error is "Parameter 'queue' is invalid".
//!
//! @param	asyncio		The handle, or nullptr for an empty AsyncIO.
//! @param	queue		The queue the handle's tasks finish on; not empty.
AsyncIO::AsyncIO(SDL_AsyncIO *asyncio, AsyncIOQueue const &queue) noexcept
{
    if (asyncio == nullptr)
    {
        return;
    }
    if (!queue)
    {
        SDL_InvalidParamError("queue");
        return;
    }
    std::uint64_t const session = detail::currentSession();
    if (session == 0)
    {
        return;
    }
    handle_ = asyncio;
    session_ = session;
    queue_ = queue;
}

//! @param	other	The AsyncIO to move from.
AsyncIO::AsyncIO(AsyncIO &&other) noexcept
    : handle_(other.handle_), session_(other.session_), queue_(std::move(other.queue_))
{
    other.handle_ = nullptr;
    other.session_ = 0;
    other.queue_.reset();
}

//! @details The close of the current handle is requested with SDL_CloseAsyncIO, without flushing. The source is left
//! empty.
//!
//! @param	other	The AsyncIO to move from.
//! @return This AsyncIO.
AsyncIO &AsyncIO::operator=(AsyncIO &&other) noexcept
{
    if (this != &other)
    {
        reset();
        handle_ = other.handle_;
        session_ = other.session_;
        queue_ = std::move(other.queue_);
        other.handle_ = nullptr;
        other.session_ = 0;
        other.queue_.reset();
    }
    return *this;
}

//! @details The result arrives on the queue as an SDL_ASYNCIO_TASK_CLOSE outcome with an empty user value. The SDL
//! error string is left unchanged. An empty AsyncIO, or one after SDL_Quit, makes no SDL call.
AsyncIO::~AsyncIO()
{
    reset();
}

//! @return The handle, or nullptr if empty or after SDL_Quit.
SDL_AsyncIO *AsyncIO::get() const noexcept
{
    return handle_ != nullptr && detail::isCurrentSession(session_) ? handle_ : nullptr;
}

//! @return true if get() is not nullptr.
AsyncIO::operator bool() const noexcept
{
    return get() != nullptr;
}

//! @return A copy of the queue, or an empty AsyncIOQueue if the AsyncIO is empty.
AsyncIOQueue AsyncIO::getQueue() const
{
    return get() != nullptr ? queue_ : AsyncIOQueue();
}

//! @return The handle, or nullptr if empty or after SDL_Quit. The caller must close it with SDL_CloseAsyncIO.
//! @warning   The handle's tasks still finish on its queue, which the AsyncIO no longer keeps.
SDL_AsyncIO *AsyncIO::release() noexcept
{
    SDL_AsyncIO *handle = get();
    handle_ = nullptr;
    session_ = 0;
    queue_.reset();
    return handle;
}

void AsyncIO::reset() noexcept
{
    SDL_AsyncIO *handle = get();
    if (handle != nullptr)
    {
        ErrorSaver saver;
        requestClose(handle, false, queue_.get(), std::any(), true);
    }
    handle_ = nullptr;
    session_ = 0;
    queue_.reset();
}

//! @param	other	The AsyncIO to exchange with.
void AsyncIO::swap(AsyncIO &other) noexcept
{
    std::swap(handle_, other.handle_);
    std::swap(session_, other.session_);
    queue_.swap(other.queue_);
}

//! @return The size in bytes, or -1 on failure (call SDL_GetError for the reason). An empty AsyncIO fails with
//!         "Parameter 'asyncio' is invalid".
Sint64 AsyncIO::getSize() const
{
    SDL_AsyncIO *handle = get();
    if (handle == nullptr)
    {
        SDL_InvalidParamError("asyncio");
        return -1;
    }
    return SDL_GetAsyncIOSize(handle);
}

//! @details The result arrives on the queue. An empty AsyncIO fails with "Parameter 'asyncio' is invalid", and a null
//! buffer, even for a size of 0, with "Parameter 'ptr' is invalid".
//!
//! @param	buffer		The buffer; not nullptr.
//! @param	offset		The file offset to read from.
//! @param	size		The number of bytes to read.
//! @param	userValue	A value handed back in the result.
//! @return true if the task started (call SDL_GetError for the reason otherwise).
//! @warning   The buffer must stay valid until the task's result is taken from the queue.
bool AsyncIO::read(void *buffer, Uint64 offset, Uint64 size, std::any userValue)
{
    SDL_AsyncIO *handle = get();
    if (handle == nullptr)
    {
        return SDL_InvalidParamError("asyncio");
    }
    if (buffer == nullptr)
    {
        return SDL_InvalidParamError("ptr");
    }
    SDL_AsyncIOQueue *queue = queue_.get();
    std::uintptr_t const key = addRecord(queue, nullptr, userValue, nullptr);
    if (key == 0)
    {
        return false;
    }
    if (!SDL_ReadAsyncIO(handle, buffer, offset, size, queue, reinterpret_cast<void *>(key)))
    {
        takeRecord(key);
        return false;
    }
    return true;
}

//! @details The vector moves into the task and comes back in the result's buffer with its size unchanged. On failure
//! it stays in the argument. An empty AsyncIO fails with "Parameter 'asyncio' is invalid", and an empty vector with
//! "Parameter 'ptr' is invalid".
//!
//! @param	buffer		The vector; not empty. It reads buffer.size() bytes.
//! @param	offset		The file offset to read from.
//! @param	userValue	A value handed back in the result.
//! @return true if the task started (call SDL_GetError for the reason otherwise).
bool AsyncIO::read(std::vector<Uint8> &&buffer, Uint64 offset, std::any userValue)
{
    SDL_AsyncIO *handle = get();
    if (handle == nullptr)
    {
        return SDL_InvalidParamError("asyncio");
    }
    if (buffer.empty())
    {
        return SDL_InvalidParamError("ptr");
    }
    SDL_AsyncIOQueue *queue = queue_.get();
    Uint64 const size = buffer.size();
    void *data = nullptr;
    std::uintptr_t const key = addRecord(queue, &buffer, userValue, &data);
    if (key == 0)
    {
        return false;
    }
    if (!SDL_ReadAsyncIO(handle, data, offset, size, queue, reinterpret_cast<void *>(key)))
    {
        std::optional<Record> record = takeRecord(key);
        if (record.has_value())
        {
            buffer = std::move(record->buffer);
        }
        return false;
    }
    return true;
}

//! @details The result arrives on the queue. An empty AsyncIO fails with "Parameter 'asyncio' is invalid", and a null
//! buffer, even for a size of 0, with "Parameter 'ptr' is invalid".
//!
//! @param	buffer		The data; not nullptr.
//! @param	offset		The file offset to write at.
//! @param	size		The number of bytes to write.
//! @param	userValue	A value handed back in the result.
//! @return true if the task started (call SDL_GetError for the reason otherwise).
//! @warning   The buffer must stay valid until the task's result is taken from the queue.
bool AsyncIO::write(void const *buffer, Uint64 offset, Uint64 size, std::any userValue)
{
    SDL_AsyncIO *handle = get();
    if (handle == nullptr)
    {
        return SDL_InvalidParamError("asyncio");
    }
    if (buffer == nullptr)
    {
        return SDL_InvalidParamError("ptr");
    }
    SDL_AsyncIOQueue *queue = queue_.get();
    std::uintptr_t const key = addRecord(queue, nullptr, userValue, nullptr);
    if (key == 0)
    {
        return false;
    }
    if (!SDL_WriteAsyncIO(handle, const_cast<void *>(buffer), offset, size, queue, reinterpret_cast<void *>(key)))
    {
        takeRecord(key);
        return false;
    }
    return true;
}

//! @details The vector moves into the task and comes back in the result's buffer. On failure it stays in the
//! argument. An empty AsyncIO fails with "Parameter 'asyncio' is invalid", and an empty vector with "Parameter 'ptr'
//! is invalid".
//!
//! @param	buffer		The data; not empty. It writes buffer.size() bytes.
//! @param	offset		The file offset to write at.
//! @param	userValue	A value handed back in the result.
//! @return true if the task started (call SDL_GetError for the reason otherwise).
bool AsyncIO::write(std::vector<Uint8> &&buffer, Uint64 offset, std::any userValue)
{
    SDL_AsyncIO *handle = get();
    if (handle == nullptr)
    {
        return SDL_InvalidParamError("asyncio");
    }
    if (buffer.empty())
    {
        return SDL_InvalidParamError("ptr");
    }
    SDL_AsyncIOQueue *queue = queue_.get();
    Uint64 const size = buffer.size();
    void *data = nullptr;
    std::uintptr_t const key = addRecord(queue, &buffer, userValue, &data);
    if (key == 0)
    {
        return false;
    }
    if (!SDL_WriteAsyncIO(handle, data, offset, size, queue, reinterpret_cast<void *>(key)))
    {
        std::optional<Record> record = takeRecord(key);
        if (record.has_value())
        {
            buffer = std::move(record->buffer);
        }
        return false;
    }
    return true;
}

//! @details On success the AsyncIO is empty and the result arrives on the queue as an SDL_ASYNCIO_TASK_CLOSE outcome.
//! On failure the AsyncIO is unchanged, so its destructor requests the close again. An empty AsyncIO fails with
//! "Parameter 'asyncio' is invalid".
//!
//! @param	flush		true to flush the file to disk before closing.
//! @param	userValue	A value handed back in the result.
//! @return true if the close was requested (call SDL_GetError for the reason otherwise).
bool AsyncIO::close(bool flush, std::any userValue)
{
    SDL_AsyncIO *handle = get();
    if (handle == nullptr)
    {
        return SDL_InvalidParamError("asyncio");
    }
    if (!requestClose(handle, flush, queue_.get(), std::move(userValue), false))
    {
        return false;
    }
    handle_ = nullptr;
    session_ = 0;
    queue_.reset();
    return true;
}

//! @details The result arrives on the queue as an SDL_ASYNCIO_TASK_READ outcome whose data holds the file followed by
//! a '\0' and whose bytesRequested is the file size. The hidden close SDL requests is not reported on the queue. A
//! null file fails with "Parameter 'file' is invalid", and an empty queue with "Parameter 'queue' is invalid".
//!
//! @param	file		The path of the file.
//! @param	queue		The queue the result arrives on; not empty.
//! @param	userValue	A value handed back in the result.
//! @return true if the task started (call SDL_GetError for the reason otherwise).
bool loadFileAsync(char const *file, AsyncIOQueue const &queue, std::any userValue)
{
    if (file == nullptr)
    {
        return SDL_InvalidParamError("file");
    }
    if (!queue)
    {
        return SDL_InvalidParamError("queue");
    }
    SDL_AsyncIOQueue *raw = queue.get();
    std::uintptr_t const key = addRecord(raw, nullptr, userValue, nullptr);
    if (key == 0)
    {
        return false;
    }
    if (!SDL_LoadFileAsync(file, raw, reinterpret_cast<void *>(key)))
    {
        takeRecord(key);
        return false;
    }
    return true;
}

} // namespace Sdlx
