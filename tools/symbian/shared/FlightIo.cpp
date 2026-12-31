// The portable side of the bridge (FlightIo.h).
#include "FlightIo.h"

namespace reborn::bridge
{

Path& Path::add(std::string_view part)
{
    for (const char c : part)
    {
        if (length < text.size())
        {
            text[length++] = c;
        }
    }

    return *this;
}

Path& Path::folder(std::string_view folder)
{
    add(folder);

    if (length > 0 && text[length - 1] != '\\' && text[length - 1] != '/')
    {
        add("\\");
    }

    return *this;
}

Path& Path::number(uint32_t value)
{
    std::array<char, 10> digits{};
    size_t count = 0;

    do
    {
        digits[count++] = static_cast<char>('0' + value % 10);
        value /= 10;
    } while (value != 0);

    while (count > 0)
    {
        add(std::string_view(&digits[--count], 1));
    }

    return *this;
}

Path& Path::signedNumber(int32_t value)
{
    return value < 0 ? add("-").number(0u - static_cast<uint32_t>(value)) : number(static_cast<uint32_t>(value));
}

void log(Io& io, std::string_view text)
{
    io.log(io.context, text.data(), static_cast<unsigned>(text.size()));
}

bool readFile(Io& io, std::string_view path, std::span<const uint8_t>& bytes)
{
    const unsigned char* data = nullptr;
    unsigned size = 0;

    if (!io.readFile(io.context, path.data(), static_cast<unsigned>(path.size()), &data, &size))
    {
        return false;
    }

    bytes = std::span<const uint8_t>(data, size);

    return true;
}

std::span<const uint8_t> FolderFiles::file(std::string_view name)
{
    for (size_t i = 0; i < count_; ++i)
    {
        if (names_[i].view() == name)
        {
            return files_[i];
        }
    }

    Path path;

    path.folder(folder_).add(name);

    std::span<const uint8_t> bytes;

    if (!readFile(io_, path.view(), bytes))
    {
        bytes = {};
    }

    if (count_ < kMaxFiles)
    {
        names_[count_].add(name);
        files_[count_++] = bytes;
    }

    return bytes;
}

void Host::log(std::string_view line)
{
    bridge::log(io_, line);
}

std::span<uint8_t> Host::memory(size_t size)
{
    void* block = io_.allocate(io_.context, static_cast<unsigned>(size));

    if (block == nullptr)
    {
        return {};
    }

    return std::span<uint8_t>(static_cast<uint8_t*>(block), size);
}

uint64_t Host::ticks()
{
    return io_.ticks(io_.context);
}

uint64_t Host::ticksPerSecond()
{
    return io_.ticksPerSecond;
}

bool FlightLine::split(Io& io, std::string_view text)
{
    count_ = 0;

    size_t at = 0;

    while (at < text.size())
    {
        while (at < text.size() && (text[at] == ' ' || text[at] == '\t'))
        {
            ++at;
        }

        const size_t start = at;

        while (at < text.size() && text[at] != ' ' && text[at] != '\t')
        {
            ++at;
        }

        if (at > start)
        {
            if (count_ == words_.size())
            {
                log(io, "Too many words in the flight's command line");
                return false;
            }

            words_[count_++] = text.substr(start, at - start);
        }
    }

    return true;
}

void FlightLine::remove(size_t at, size_t count)
{
    for (size_t i = at; i + count < count_; ++i)
    {
        words_[i] = words_[i + count];
    }

    count_ -= count;
}

bool FlightLine::take(std::string_view word)
{
    for (size_t i = 0; i < count_; ++i)
    {
        if (words_[i] == word)
        {
            remove(i, 1);
            return true;
        }
    }

    return false;
}

bool FlightLine::take(std::string_view word, std::string_view& value)
{
    for (size_t i = 0; i + 1 < count_; ++i)
    {
        if (words_[i] == word)
        {
            value = words_[i + 1];
            remove(i, 2);

            return true;
        }
    }

    return false;
}

bool FlightLine::has(std::string_view word) const
{
    for (size_t i = 0; i < count_; ++i)
    {
        if (words_[i] == word)
        {
            return true;
        }
    }

    return false;
}

bool FlightLine::add(Io& io, std::string_view word, std::string_view value)
{
    if (count_ + 2 > words_.size())
    {
        log(io, "Too many words in the flight's command line");
        return false;
    }

    words_[count_++] = word;
    words_[count_++] = value;

    return true;
}

bool FlightLine::arguments(Io& io, sim::FlightArguments& arguments)
{
    // The program's folders (sim.md "A flight run headless"): the game folder when none is named, a relative trace,
    // scripted controls', clock's, pictures' or manifest's path in the test folder.
    bool hasGame = false;
    size_t resolvedCount = 0;

    for (size_t i = 0; i + 1 < count_; ++i)
    {
        hasGame = hasGame || words_[i] == "--game";

        const std::string_view value = words_[i + 1];
        const bool relative = !(value.size() > 1 && value[1] == ':') && !value.empty() && value[0] != '\\';

        if ((words_[i] == "--trace" || words_[i] == "--controls-from" || words_[i] == "--clock-from" ||
             words_[i] == "--pictures" || words_[i] == "--picture-steps") &&
            relative && resolvedCount < resolved_.size())
        {
            Path& path = resolved_[resolvedCount++];

            path = Path{};
            path.add(io.testFolder).add(value);
            words_[i + 1] = path.view();
        }
    }

    if (!hasGame && !add(io, "--game", io.gameFolder))
    {
        return false;
    }

    if (const sim::FlightArgumentsError error =
            sim::parseFlightArguments(std::span<const std::string_view>(words_.data(), count_), arguments))
    {
        Path message;

        message.add(error.reason).add(error.word);
        log(io, message.view());

        return false;
    }

    return true;
}

bool findFlightFile(Io& io, const sim::FlightArguments& arguments, std::span<const uint8_t>& file, Path& found)
{
    const std::string_view name = !arguments.play.empty() ? arguments.play : arguments.mission;
    std::array<Path, 3> candidates{};

    candidates[0].add(name);
    candidates[1].folder(arguments.game).add(name);
    candidates[2].folder(arguments.game).folder("MISSION").add(name);

    const bool absolute = name.size() > 1 && name[1] == ':';

    for (const Path& candidate : candidates)
    {
        if (readFile(io, candidate.view(), file))
        {
            found = candidate;
            return true;
        }

        if (absolute)
        {
            break;
        }
    }

    Path message;

    message.add(name).add(": cannot be read in the current folder, the game folder or its MISSION folder");
    log(io, message.view());

    return false;
}

} // namespace reborn::bridge
