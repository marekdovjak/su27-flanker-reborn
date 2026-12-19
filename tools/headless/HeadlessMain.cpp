// reborn-headless: one flight without a window, its state trace written (.claude/docs/sim.md "A flight run
// headless"). The same runner as reborn --headless; the files through the standard library, the log to stderr.
//   reborn-headless --game <folder> (--play <track> | --mission <file>) [--trace <file>] [--steps <n>] [--seed <n>]
//                   [--split <n>] [--controls-from <trace>] [--time] [--headless]
#include "sim/HeadlessFlight.h"

#include <array>
#include <chrono>
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace
{
using namespace reborn;

bool readFile(const std::string& path, std::vector<uint8_t>& bytes)
{
    std::FILE* file = std::fopen(path.c_str(), "rb");
    if (file == nullptr)
    {
        return false;
    }
    bytes.clear();
    std::array<uint8_t, 65536> buffer{};
    size_t read = 0;
    while ((read = std::fread(buffer.data(), 1, buffer.size(), file)) > 0)
    {
        bytes.insert(bytes.end(), buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(read));
    }
    const bool ok = std::ferror(file) == 0;
    std::fclose(file);
    return ok;
}

std::string pathIn(std::string_view folder, std::string_view name)
{
    std::string path(folder);
    if (!path.empty() && path.back() != '/' && path.back() != '\\')
    {
        path += '/';
    }
    return path + std::string(name);
}

bool isAbsolute(std::string_view path)
{
    return (!path.empty() && (path[0] == '/' || path[0] == '\\')) || (path.size() > 1 && path[1] == ':');
}

void logLine(std::string_view line)
{
    std::fprintf(stderr, "%.*s\n", static_cast<int>(line.size()), line.data());
}

class FolderFiles final : public sim::GameFiles
{
public:
    explicit FolderFiles(std::string_view folder) : folder_(folder) {}

    std::span<const uint8_t> file(std::string_view name) override
    {
        const std::string key(name);
        auto found = files_.find(key);
        if (found == files_.end())
        {
            std::vector<uint8_t> bytes;
            if (!readFile(pathIn(folder_, name), bytes))
            {
                bytes.clear();
            }
            found = files_.emplace(key, std::move(bytes)).first;
        }
        return found->second;
    }

private:
    std::string folder_;
    std::map<std::string, std::vector<uint8_t>> files_;
};

class Host final : public sim::FlightHost
{
public:
    void log(std::string_view line) override
    {
        logLine(line);
    }
    std::span<uint8_t> memory(size_t size) override
    {
        blocks_.push_back(std::make_unique<uint8_t[]>(size));
        return {blocks_.back().get(), size};
    }
    uint64_t ticks() override
    {
        return static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
                .count());
    }
    uint64_t ticksPerSecond() override
    {
        return 1000000000;
    }

private:
    std::vector<std::unique_ptr<uint8_t[]>> blocks_;
};

// The trace written into its file as it goes.
class FileSink final : public data::TraceSink
{
public:
    explicit FileSink(std::FILE* file) : file_(file) {}
    bool write(std::span<const uint8_t> bytes) override
    {
        return std::fwrite(bytes.data(), 1, bytes.size(), file_) == bytes.size();
    }

private:
    std::FILE* file_;
};
} // namespace

int main(int argc, char** argv)
{
    std::vector<std::string_view> words;
    for (int i = 1; i < argc; ++i)
    {
        const std::string_view word = argv[i];
        if (word == "--help" || word == "-h")
        {
            const std::string_view usage = sim::flightArgumentsUsage();
            std::printf("Usage: reborn-headless %.*s", static_cast<int>(usage.size()), usage.data());
            return 0;
        }
        words.push_back(word);
    }
    sim::FlightArguments arguments;
    if (const sim::FlightArgumentsError error = sim::parseFlightArguments(words, arguments))
    {
        const std::string_view usage = sim::flightArgumentsUsage();
        std::fprintf(stderr, "%.*s%.*s\nUsage: reborn-headless %.*s", static_cast<int>(error.reason.size()),
                     error.reason.data(), static_cast<int>(error.word.size()), error.word.data(),
                     static_cast<int>(usage.size()), usage.data());
        return 2;
    }

    // The flight's file: the path as given, else in the game folder, else in its MISSION folder.
    const bool playing = !arguments.play.empty();
    const std::string_view name = playing ? arguments.play : arguments.mission;
    std::string path;
    std::vector<uint8_t> bytes;
    for (const std::string& candidate :
         {std::string(name), pathIn(arguments.game, name), pathIn(pathIn(arguments.game, "MISSION"), name)})
    {
        if (readFile(candidate, bytes))
        {
            path = candidate;
            break;
        }
        if (isAbsolute(name))
        {
            break;
        }
    }
    if (path.empty())
    {
        logLine(std::string(name) + ": cannot be read in the current folder, the game folder or its MISSION folder");
        return 1;
    }
    std::vector<uint8_t> controls;
    if (!arguments.controlsFrom.empty() && !readFile(std::string(arguments.controlsFrom), controls))
    {
        logLine(std::string(arguments.controlsFrom) + ": cannot be read");
        return 1;
    }
    std::vector<uint8_t> clock;
    if (!arguments.clockFrom.empty() && !readFile(std::string(arguments.clockFrom), clock))
    {
        logLine(std::string(arguments.clockFrom) + ": cannot be read");
        return 1;
    }
    std::FILE* traceFile = nullptr;
    if (!arguments.trace.empty())
    {
        traceFile = std::fopen(std::string(arguments.trace).c_str(), "wb");
        if (traceFile == nullptr)
        {
            logLine(std::string(arguments.trace) + ": cannot be written");
            return 1;
        }
    }
    FileSink sink(traceFile);
    FolderFiles files(arguments.game);
    Host host;
    const std::string writer = std::string("reborn-headless ") + REBORN_VERSION;
    sim::FlightSetup setup;
    setup.play = playing;
    setup.path = path;
    setup.file = bytes;
    setup.controlsPath = arguments.controlsFrom;
    setup.controls = controls;
    setup.keys = arguments.keys;
    setup.clockPath = arguments.clockFrom;
    setup.clock = clock;
    setup.irregularPictures = arguments.irregularPictures;
    setup.steps = arguments.steps;
    setup.seed = arguments.seed;
    setup.split = arguments.split;
    setup.writer = writer;
    setup.trace = traceFile != nullptr ? &sink : nullptr;
    setup.time = arguments.time;
    const sim::FlightOutcome outcome = sim::runFlight(files, setup, host);
    if (traceFile != nullptr)
    {
        const bool closed = std::fclose(traceFile) == 0;
        if (outcome.exitCode == 0 && !closed)
        {
            logLine(std::string(arguments.trace) + ": cannot be written");
            return 1;
        }
        if (outcome.exitCode == 0)
        {
            logLine("Wrote " + std::string(arguments.trace) + ": " + std::to_string(outcome.traceSteps) + " steps");
        }
    }
    return outcome.exitCode;
}
