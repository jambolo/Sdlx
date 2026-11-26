// A recording custom I/O stream for tests.

#pragma once

#include <Sdlx/IOStream.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace IOStreamTestSupport
{

// What a RecordingInterface did, shared with the test, which outlives the interface
struct StreamLog
{
    std::vector<Uint8> data;         // the stream's contents
    std::size_t position = 0;        // the current position
    int closes = 0;                  // close() calls
    int destroys = 0;                // destructor calls
    bool closeResult = true;         // what close() returns
    std::vector<std::string> events; // "size", "seek", "read", "write", "flush", "close", "destroy", in order
};

// A memory stream over a StreamLog that records every call
class RecordingInterface final : public Sdlx::IOStreamInterface
{
  public:
    explicit RecordingInterface(std::shared_ptr<StreamLog> log) : log_(std::move(log)) {}

    ~RecordingInterface() override
    {
        log_->events.push_back("destroy");
        ++log_->destroys;
    }

    Sint64 size() override
    {
        log_->events.push_back("size");
        return static_cast<Sint64>(log_->data.size());
    }

    Sint64 seek(Sint64 offset, SDL_IOWhence whence) override
    {
        log_->events.push_back("seek");
        Sint64 const length = static_cast<Sint64>(log_->data.size());
        Sint64 target = 0;
        switch (whence)
        {
        case SDL_IO_SEEK_SET:
            target = offset;
            break;
        case SDL_IO_SEEK_CUR:
            target = static_cast<Sint64>(log_->position) + offset;
            break;
        case SDL_IO_SEEK_END:
            target = length + offset;
            break;
        default:
            SDL_SetError("Unknown value for 'whence'");
            return -1;
        }
        target = std::max<Sint64>(0, std::min(target, length));
        log_->position = static_cast<std::size_t>(target);
        return target;
    }

    std::size_t read(void *buffer, std::size_t size, SDL_IOStatus &status) override
    {
        log_->events.push_back("read");
        std::size_t const remaining = log_->data.size() - log_->position;
        std::size_t const count = std::min(size, remaining);
        if (count > 0)
        {
            std::memcpy(buffer, log_->data.data() + log_->position, count);
        }
        log_->position += count;
        if (count < size)
        {
            status = SDL_IO_STATUS_EOF;
        }
        return count;
    }

    std::size_t write(void const *data, std::size_t size, SDL_IOStatus &) override
    {
        log_->events.push_back("write");
        if (log_->position + size > log_->data.size())
        {
            log_->data.resize(log_->position + size);
        }
        if (size > 0)
        {
            std::memcpy(log_->data.data() + log_->position, data, size);
        }
        log_->position += size;
        return size;
    }

    bool flush(SDL_IOStatus &) override
    {
        log_->events.push_back("flush");
        return true;
    }

    bool close() override
    {
        log_->events.push_back("close");
        ++log_->closes;
        return log_->closeResult;
    }

  private:
    std::shared_ptr<StreamLog> log_;
};

inline std::unique_ptr<Sdlx::IOStreamInterface> makeRecording(std::shared_ptr<StreamLog> log)
{
    return std::make_unique<RecordingInterface>(std::move(log));
}

} // namespace IOStreamTestSupport
