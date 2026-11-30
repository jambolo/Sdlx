// An in-memory custom storage for tests.

#pragma once

#include <Sdlx/Storage.h>

#include <SDL3/SDL.h>

#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace StorageTestSupport
{

// What a storage did, shared with the test, which outlives the interface
struct StorageLog
{
    std::map<std::string, std::vector<Uint8>> files; // path -> contents
    std::set<std::string> directories;               // created directories; "" (the root) always exists implicitly
    int closes = 0;                                  // close() calls
    int destroys = 0;                                // destructor runs
    bool closeResult = true;                         // what close() returns
    int readyCalls = 0;                              // ready() calls
    int readyAfter = 0;                              // ready() is true once readyCalls >= readyAfter; negative = never
    std::vector<std::string> calls;                  // name of each other override called, in order
};

// A storage over a StorageLog that overrides every operation
class MemoryStorage final : public Sdlx::StorageInterface
{
  public:
    explicit MemoryStorage(std::shared_ptr<StorageLog> log) : log_(std::move(log)) {}

    ~MemoryStorage() override { ++log_->destroys; }

    bool close() override
    {
        ++log_->closes;
        return log_->closeResult;
    }

    bool ready() override
    {
        ++log_->readyCalls;
        return log_->readyAfter >= 0 && log_->readyCalls >= log_->readyAfter;
    }

    bool enumerateDirectory(char const *path, SDL_EnumerateDirectoryCallback callback, void *userdata) override
    {
        log_->calls.push_back("enumerateDirectory");
        std::string const dir = path;
        if (!directoryExists(dir))
            return SDL_SetError("Path not found");
        std::string const dirname = dir.empty() ? std::string() : dir + "/";
        std::vector<std::string> names;
        for (auto const &f : log_->files)
            if (parentOf(f.first) == dir)
                names.push_back(lastElement(f.first));
        for (auto const &d : log_->directories)
            if (parentOf(d) == dir)
                names.push_back(lastElement(d));
        for (auto const &name : names)
        {
            SDL_EnumerationResult const r = callback(userdata, dirname.c_str(), name.c_str());
            if (r == SDL_ENUM_SUCCESS)
                return true;
            if (r == SDL_ENUM_FAILURE)
                return false;
        }
        return true;
    }

    bool getPathInfo(char const *path, SDL_PathInfo *info) override
    {
        log_->calls.push_back("getPathInfo");
        std::string const p = path;
        SDL_PathInfo result{};
        auto const it = log_->files.find(p);
        if (it != log_->files.end())
        {
            result.type = SDL_PATHTYPE_FILE;
            result.size = it->second.size();
        }
        else if (directoryExists(p))
        {
            result.type = SDL_PATHTYPE_DIRECTORY;
            result.size = 0;
        }
        else
            return SDL_SetError("Path not found");
        if (info != nullptr)
            *info = result;
        return true;
    }

    bool readFile(char const *path, void *destination, Uint64 length) override
    {
        log_->calls.push_back("readFile");
        auto const it = log_->files.find(path);
        if (it == log_->files.end())
            return SDL_SetError("Path not found");
        if (length != it->second.size())
            return SDL_SetError("File length did not exactly match the destination length");
        if (length > 0)
            std::memcpy(destination, it->second.data(), static_cast<size_t>(length));
        return true;
    }

    bool writeFile(char const *path, void const *source, Uint64 length) override
    {
        log_->calls.push_back("writeFile");
        std::string const p = path;
        if (!directoryExists(parentOf(p)))
            return SDL_SetError("Path not found");
        std::vector<Uint8> bytes;
        if (length > 0)
        {
            auto const *s = static_cast<Uint8 const *>(source);
            bytes.assign(s, s + length);
        }
        log_->files[p] = std::move(bytes);
        return true;
    }

    bool createDirectory(char const *path) override
    {
        log_->calls.push_back("createDirectory");
        std::string const p = path;
        if (!directoryExists(parentOf(p)))
            return SDL_SetError("Path not found");
        log_->directories.insert(p);
        return true;
    }

    bool removePath(char const *path) override
    {
        log_->calls.push_back("removePath");
        std::string const p = path;
        if (log_->files.erase(p) > 0)
            return true;
        if (log_->directories.erase(p) > 0)
            return true;
        return SDL_SetError("Path not found");
    }

    bool renamePath(char const *oldpath, char const *newpath) override
    {
        log_->calls.push_back("renamePath");
        auto const it = log_->files.find(oldpath);
        if (it == log_->files.end())
            return SDL_SetError("Path not found");
        std::vector<Uint8> bytes = std::move(it->second);
        log_->files.erase(it);
        log_->files[newpath] = std::move(bytes);
        return true;
    }

    bool copyFile(char const *oldpath, char const *newpath) override
    {
        log_->calls.push_back("copyFile");
        auto const it = log_->files.find(oldpath);
        if (it == log_->files.end())
            return SDL_SetError("Path not found");
        std::vector<Uint8> const bytes = it->second;
        log_->files[newpath] = bytes;
        return true;
    }

    Uint64 getSpaceRemaining() override
    {
        log_->calls.push_back("getSpaceRemaining");
        return 1000000;
    }

  private:
    // The parent of "a/b" is "a", of "a" is ""
    static std::string parentOf(std::string const &p)
    {
        auto const slash = p.rfind('/');
        return slash == std::string::npos ? std::string() : p.substr(0, slash);
    }

    static std::string lastElement(std::string const &p)
    {
        auto const slash = p.rfind('/');
        return slash == std::string::npos ? p : p.substr(slash + 1);
    }

    bool directoryExists(std::string const &p) const { return p.empty() || log_->directories.count(p) > 0; }

    std::shared_ptr<StorageLog> log_;
};

// A storage that overrides nothing but the destructor
class DefaultStorage final : public Sdlx::StorageInterface
{
  public:
    explicit DefaultStorage(std::shared_ptr<StorageLog> log) : log_(std::move(log)) {}

    ~DefaultStorage() override { ++log_->destroys; }

  private:
    std::shared_ptr<StorageLog> log_;
};

} // namespace StorageTestSupport
