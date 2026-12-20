// The portable part of the headless program on Symbian: a flight's command line read into sim's runner, the files
// and the trace through the Symbian part (HeadlessBridge.h). Built as the portable libraries are (allow-list headers).
#include "HeadlessBridge.h"

#include "render/classic/FlightPictures.h"
#include "sim/HeadlessFlight.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::headless
{

namespace
{
constexpr size_t kMaxWords = 32;
constexpr size_t kMaxPath = 256;
constexpr size_t kMaxFiles = 16;

// A path built in place: a folder, a separator, a name.
struct Path
{
    std::array<char, kMaxPath> text{};
    size_t length = 0;

    Path& add(std::string_view part)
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
    Path& folder(std::string_view folder)
    {
        add(folder);
        if (length > 0 && text[length - 1] != '\\' && text[length - 1] != '/')
        {
            add("\\");
        }
        return *this;
    }
    std::string_view view() const
    {
        return std::string_view(text.data(), length);
    }
};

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

// The game folder's files, each read once while the flight runs.
class FolderFiles final : public sim::GameFiles
{
public:
    FolderFiles(Io& io, std::string_view folder) : io_(io), folder_(folder) {}

    std::span<const uint8_t> file(std::string_view name) override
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

private:
    Io& io_;
    std::string_view folder_;
    std::array<Path, kMaxFiles> names_{};
    std::array<std::span<const uint8_t>, kMaxFiles> files_{};
    size_t count_ = 0;
};

class Host final : public sim::FlightHost
{
public:
    explicit Host(Io& io) : io_(io) {}

    void log(std::string_view line) override
    {
        headless::log(io_, line);
    }
    std::span<uint8_t> memory(size_t size) override
    {
        void* block = io_.allocate(io_.context, static_cast<unsigned>(size));
        if (block == nullptr)
        {
            return {};
        }
        return std::span<uint8_t>(static_cast<uint8_t*>(block), size);
    }
    uint64_t ticks() override
    {
        return io_.ticks(io_.context);
    }
    uint64_t ticksPerSecond() override
    {
        return io_.ticksPerSecond;
    }

private:
    Io& io_;
};

// The pictures' frames, each a whole file in the folder of --pictures.
class PictureFolder final : public render::classic::PictureFiles
{
public:
    PictureFolder(Io& io, std::string_view folder) : io_(io), folder_(folder) {}
    bool write(std::string_view name, std::span<const uint8_t> bytes) override
    {
        Path path;
        path.folder(folder_).add(name);
        return io_.writeFile(io_.context, path.view().data(), static_cast<unsigned>(path.view().size()), bytes.data(),
                             static_cast<unsigned>(bytes.size()));
    }

private:
    Io& io_;
    std::string_view folder_;
};

// A number's decimal digits added to a path or a message.
void addNumber(Path& text, uint32_t number)
{
    std::array<char, 10> digits{};
    size_t length = 0;
    do
    {
        digits[length++] = static_cast<char>('0' + number % 10);
        number /= 10;
    } while (number != 0);
    while (length > 0)
    {
        text.add(std::string_view(&digits[--length], 1));
    }
}

class TraceFile final : public data::TraceSink
{
public:
    explicit TraceFile(Io& io) : io_(io) {}
    bool write(std::span<const uint8_t> bytes) override
    {
        return io_.writeTrace(io_.context, bytes.data(), static_cast<unsigned>(bytes.size()));
    }

private:
    Io& io_;
};
} // namespace

int runFlightLine(Io& io, const char* line, unsigned length)
{
    // The words, split at spaces and tabs.
    const std::string_view text(line, length);
    std::array<std::string_view, kMaxWords> words{};
    size_t count = 0;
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
            if (count == words.size())
            {
                log(io, "Too many words in the flight's command line");
                return 2;
            }
            words[count++] = text.substr(start, at - start);
        }
    }
    // The program's folders (sim.md "A flight run headless"): the game folder when none is named, a relative trace,
    // scripted controls' or clock's file in the test folder.
    bool hasGame = false;
    std::array<Path, 5> resolved{};
    size_t resolvedCount = 0;
    for (size_t i = 0; i + 1 < count; ++i)
    {
        hasGame = hasGame || words[i] == "--game";
        const std::string_view value = words[i + 1];
        const bool relative = !(value.size() > 1 && value[1] == ':') && !value.empty() && value[0] != '\\';
        if ((words[i] == "--trace" || words[i] == "--controls-from" || words[i] == "--clock-from" ||
             words[i] == "--pictures" || words[i] == "--picture-steps") &&
            relative &&
            resolvedCount < resolved.size())
        {
            Path& path = resolved[resolvedCount++];
            path.add(io.testFolder).add(value);
            words[i + 1] = path.view();
        }
    }
    if (!hasGame)
    {
        if (count + 2 > words.size())
        {
            log(io, "Too many words in the flight's command line");
            return 2;
        }
        words[count++] = "--game";
        words[count++] = io.gameFolder;
    }
    sim::FlightArguments arguments;
    if (const sim::FlightArgumentsError error =
            sim::parseFlightArguments(std::span<const std::string_view>(words.data(), count), arguments))
    {
        Path message;
        message.add(error.reason).add(error.word);
        log(io, message.view());
        return 2;
    }

    // The flight's file: the path as given, else in the game folder, else in its MISSION folder.
    const bool playing = !arguments.play.empty();
    const std::string_view name = playing ? arguments.play : arguments.mission;
    std::array<Path, 3> candidates{};
    candidates[0].add(name);
    candidates[1].folder(arguments.game).add(name);
    candidates[2].folder(arguments.game).folder("MISSION").add(name);
    const bool absolute = name.size() > 1 && name[1] == ':';
    std::span<const uint8_t> file;
    const Path* found = nullptr;
    for (const Path& candidate : candidates)
    {
        if (readFile(io, candidate.view(), file))
        {
            found = &candidate;
            break;
        }
        if (absolute)
        {
            break;
        }
    }
    if (found == nullptr)
    {
        Path message;
        message.add(name).add(": cannot be read in the current folder, the game folder or its MISSION folder");
        log(io, message.view());
        return 1;
    }
    std::span<const uint8_t> controls;
    if (!arguments.controlsFrom.empty() && !readFile(io, arguments.controlsFrom, controls))
    {
        Path message;
        message.add(arguments.controlsFrom).add(": cannot be read");
        log(io, message.view());
        return 1;
    }
    std::span<const uint8_t> clock;
    if (!arguments.clockFrom.empty() && !readFile(io, arguments.clockFrom, clock))
    {
        Path message;
        message.add(arguments.clockFrom).add(": cannot be read");
        log(io, message.view());
        return 1;
    }
    std::span<const uint8_t> manifest;
    if (!arguments.pictureSteps.empty() && !readFile(io, arguments.pictureSteps, manifest))
    {
        Path message;
        message.add(arguments.pictureSteps).add(": cannot be read");
        log(io, message.view());
        return 1;
    }
    // --view outside: the outside view's key at the first step, before the script's own keys.
    Path keys;
    if (arguments.outsideView)
    {
        keys.add("F2@0");
        if (!arguments.keys.empty())
        {
            keys.add(",").add(arguments.keys);
        }
        if (keys.length == keys.text.size())
        {
            log(io, "The key script is too long");
            return 2;
        }
    }
    const bool tracing = !arguments.trace.empty();
    if (tracing && !io.openTrace(io.context, arguments.trace.data(), static_cast<unsigned>(arguments.trace.size())))
    {
        Path message;
        message.add(arguments.trace).add(": cannot be written");
        log(io, message.view());
        return 1;
    }

    FolderFiles files(io, arguments.game);
    Host host(io);
    TraceFile trace(io);
    sim::FlightSetup setup;
    setup.play = playing;
    setup.path = found->view();
    setup.file = file;
    setup.controlsPath = arguments.controlsFrom;
    setup.controls = controls;
    setup.keys = arguments.outsideView ? keys.view() : arguments.keys;
    setup.clockPath = arguments.clockFrom;
    setup.clock = clock;
    setup.irregularPictures = arguments.irregularPictures;
    setup.steps = arguments.steps;
    setup.seed = arguments.seed;
    setup.split = arguments.split;
    setup.rates = arguments.rates;
    setup.writer = "reborn-headless " REBORN_VERSION;
    setup.trace = tracing ? &trace : nullptr;
    setup.time = arguments.time;

    // --pictures: the classic renderer's pictures at the manifest's steps, drawn as the reference frames are recorded
    // (the drawn poses without the older files' prediction); with --time their drawing timed.
    PictureFolder folder(io, arguments.pictures);
    std::optional<render::classic::FlightPictures> made;
    const bool picturing = !arguments.pictures.empty();
    if (picturing)
    {
        render::classic::FlightPictures& pictures = made.emplace(files, host);
        const std::string_view path = found->view();
        size_t slash = path.size();
        while (slash > 0 && path[slash - 1] != '\\' && path[slash - 1] != '/')
        {
            --slash;
        }
        pictures.setProperties(setup.writer, path.substr(slash));
        if (arguments.time)
        {
            pictures.timePictures();
        }
        if (!pictures.setSteps(std::string_view(reinterpret_cast<const char*>(manifest.data()), manifest.size()),
                               folder))
        {
            Path message;
            message.add(arguments.pictureSteps).add(": ").add(pictures.error());
            log(io, message.view());
            return 1;
        }
        setup.pictures = &pictures;
        setup.drawnPrediction = false;
    }
    const sim::FlightOutcome outcome = sim::runFlight(files, setup, host);
    const bool closed = !tracing || io.closeTrace(io.context);
    if (outcome.exitCode != 0)
    {
        return outcome.exitCode;
    }
    if (picturing)
    {
        render::classic::FlightPictures& pictures = *made;
        if (!pictures.finish())
        {
            Path message;
            message.add(pictures.error());
            log(io, message.view());
            return 1;
        }
        Path message;
        message.add("Wrote ");
        addNumber(message, pictures.framesWritten());
        message.add(" pictures into ").add(arguments.pictures);
        log(io, message.view());
    }
    if (!closed)
    {
        Path message;
        message.add(arguments.trace).add(": cannot be written");
        log(io, message.view());
        return 1;
    }
    if (tracing)
    {
        Path message;
        message.add("Wrote ").add(arguments.trace).add(": ");
        addNumber(message, outcome.traceSteps);
        message.add(" steps");
        log(io, message.view());
    }
    return 0;
}

} // namespace reborn::headless
