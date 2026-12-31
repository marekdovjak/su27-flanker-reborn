#include "platform/sdl/GivenFiles.h"

#include <SDL3/SDL.h>

#include <atomic>
#include <deque>
#include <mutex>
#include <string_view>
#include <utility>

namespace reborn::platform
{

#if defined(SDL_PLATFORM_ANDROID)
// AndroidFiles.cpp: the next one the application's Java part has read.
bool takeAndroidFile(HeldFile& file);
#endif

namespace
{
constexpr size_t kMostHeld = 64;                       // files at once
constexpr size_t kMostHeldBytes = 4 * kMostGivenBytes; // of all of them
constexpr size_t kReadAtOnce = size_t{256} * 1024;

struct Held
{
    std::mutex lock;
    std::deque<HeldFile> files;
    size_t bytes = 0;
    uint32_t leftOut = 0; // no room for them
    bool leftOutDropped = false;
    int reading = 0;
};

Held held;
std::atomic<bool> drops{false};

std::string lastPart(std::string_view path)
{
    while (path.size() > 1 && (path.back() == '/' || path.back() == '\\'))
    {
        path.remove_suffix(1); // a folder's
    }

#if defined(_WIN32)
    const size_t slash = path.find_last_of("/\\:");
#else
    const size_t slash = path.rfind('/');
#endif

    return std::string(slash == std::string_view::npos ? path : path.substr(slash + 1));
}

// Room taken for a file of so many bytes, before it is read: a thousand files dropped are not read for nothing.
bool takeRoom(size_t bytes, bool dropped)
{
    const std::lock_guard<std::mutex> own(held.lock);

    if (held.files.size() >= kMostHeld || held.bytes + bytes > kMostHeldBytes)
    {
        ++held.leftOut;
        held.leftOutDropped = dropped;

        return false;
    }

    held.bytes += bytes;

    return true;
}

// The whole file, at most `room` bytes of it: what grew meanwhile is too large.
GivenState readAll(const char* path, size_t room, std::vector<uint8_t>& bytes, std::string& error)
{
    SDL_IOStream* const stream = SDL_IOFromFile(path, "rb");

    if (stream == nullptr)
    {
        error = SDL_GetError();
        return GivenState::Unreadable;
    }

    size_t size = 0;
    size_t got = 0;

    do
    {
        bytes.resize(size + kReadAtOnce);
        got = SDL_ReadIO(stream, bytes.data() + size, kReadAtOnce);
        size += got;
    } while (got != 0 && size <= room);

    const bool failed = got == 0 && SDL_GetIOStatus(stream) == SDL_IO_STATUS_ERROR;

    error = failed ? SDL_GetError() : "";
    SDL_CloseIO(stream);
    bytes.resize(size);
    bytes.shrink_to_fit();

    return failed ? GivenState::Unreadable : size > room ? GivenState::TooLarge : GivenState::Whole;
}
} // namespace

void wantDrops(bool wanted)
{
    drops = wanted;
}

bool dropsWanted()
{
    return drops;
}

void holdFileAt(const char* path, bool dropped)
{
    HeldFile file;

    file.dropped = dropped;
    file.name = lastPart(path);

    SDL_PathInfo info{};
    size_t room = 0;

    if (!SDL_GetPathInfo(path, &info))
    {
        file.error = SDL_GetError();
    }
    else if (info.type == SDL_PATHTYPE_DIRECTORY)
    {
        file.state = GivenState::Folder;
    }
    else if (info.type != SDL_PATHTYPE_FILE)
    {
        file.error = "not a file"; // a device or a pipe is never opened
    }
    else if (info.size > kMostGivenBytes)
    {
        file.state = GivenState::TooLarge;
    }
    else
    {
        room = static_cast<size_t>(info.size);
    }

    if (!takeRoom(room, dropped))
    {
        return;
    }

    if (file.error.empty() && file.state == GivenState::Unreadable)
    {
        file.state = readAll(path, room, file.bytes, file.error);
    }

    if (file.state != GivenState::Whole)
    {
        file.bytes = {};
    }

    const std::lock_guard<std::mutex> own(held.lock);

    held.bytes -= room - file.bytes.size();
    held.files.push_back(std::move(file));
}

void countReading(int by)
{
    const std::lock_guard<std::mutex> own(held.lock);

    held.reading += by;
}

bool nextGivenFile(GivenFile& file)
{
    static HeldFile taken; // what `file` points into

    taken = {};

    bool any = false;

    {
        const std::lock_guard<std::mutex> own(held.lock);

        if (held.reading > 0)
        {
            return false;
        }

        if (!held.files.empty())
        {
            taken = std::move(held.files.front());
            held.files.pop_front();
            held.bytes -= taken.bytes.size();
            any = true;
        }
        else if (held.leftOut != 0)
        {
            taken.state = GivenState::NoRoom;
            taken.count = std::exchange(held.leftOut, 0u);
            taken.dropped = held.leftOutDropped;
            any = true;
        }
    }

#if defined(SDL_PLATFORM_ANDROID)
    any = any || takeAndroidFile(taken);
#endif

    file = {taken.dropped, taken.state, taken.count, taken.name.c_str(), taken.error.c_str(), taken.bytes};
    return any;
}

} // namespace reborn::platform
