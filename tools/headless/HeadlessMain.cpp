// reborn-headless: one flight without a window, its state trace written (.claude/docs/sim.md "A flight run
// headless"). The same runner as reborn --headless; the files through the standard library, the log to stderr.
//   reborn-headless --game <folder> (--play <track> | --mission <file>) [--trace <file>] [--steps <n>] [--seed <n>]
//                   [--split <n>] [--controls-from <trace>] [--time] [--headless]
//                   [--pictures <folder> --picture-steps <manifest> [--small-pictures]]
//                   [--find-random <most>] (with --pictures: the drawing's random numbers of the recorded frames beside
//                   the manifest searched for, scene.md "The drawing's random numbers")
//   --trace -: into the standard output, read by `trace-diff <reference> -` as the flight goes
#include "data/Frame.h"
#include "data/FrameManifest.h"
#include "data/Mission.h"
#include "data/Trace.h"
#include "net/Session.h"
#include "render/classic/FlightPictures.h"
#include "render/classic/Primitives.h"
#include "scene/FlightViews.h"
#include "sim/HeadlessFlight.h"
#include "sim/Hits.h"
#include "sim/World.h"

#include "../trace-diff/TraceFile.h"

#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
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

    // Its size first, so a large file takes its memory once (a 32-bit program has no room for it grown by doubling).
    if (std::fseek(file, 0, SEEK_END) == 0)
    {
        const long size = std::ftell(file);

        if (size > 0)
        {
            bytes.reserve(static_cast<size_t>(size));
        }

        std::rewind(file);
    }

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

// Collects a trace's bytes.
class BytesSink final : public data::TraceSink
{
public:
    explicit BytesSink(std::vector<uint8_t>& bytes) : bytes_(bytes) {}
    bool write(std::span<const uint8_t> bytes) override
    {
        bytes_.insert(bytes_.end(), bytes.begin(), bytes.end());
        return true;
    }

private:
    std::vector<uint8_t>& bytes_;
};

// A trace the flight takes its clock or its controls from, without its objects, which it does not look at: they are
// nearly all of a reference's gigabyte. The same head, controls and step values as a trace of its own.
bool withoutObjects(const std::string& path, std::vector<uint8_t>& bytes)
{
    tools::TraceFile file(tools::TraceFile::Take::StepValues);

    if (!file.open(path))
    {
        return false;
    }

    const data::TraceReader& reader = file.reader();
    std::vector<data::TraceProperty> properties;

    for (uint16_t i = 0; i < reader.propertyCount(); ++i)
    {
        properties.push_back(reader.property(i));
    }

    std::vector<data::TraceControl> controls;

    for (uint32_t i = 0; i < reader.controlCount(); ++i)
    {
        controls.push_back(reader.control(i));
    }

    std::vector<data::TraceFieldSpec> fields;
    const data::TraceFieldTable& table = reader.stepFields();

    for (uint16_t i = 0; i < table.count(); ++i)
    {
        fields.push_back({table.field(i).name, static_cast<data::TraceType>(table.field(i).type), table.field(i).size});
    }

    bytes.clear();

    BytesSink sink(bytes);
    data::TraceWriter writer(sink);

    writer.begin({properties, controls, fields, {}});

    data::TraceStep step;

    while (file.next(step))
    {
        for (uint16_t i = 0; i < table.count(); ++i)
        {
            writer.stepValues().setBytes(i, step.values.subspan(table.field(i).offset, table.field(i).size));
        }

        writer.beginStep(step.number, 0);
        writer.endStep();
    }

    if (file.problem().empty() && reader.end() != data::TraceEnd::Unfinished)
    {
        writer.finish(reader.end(), reader.endReason());
    }

    return file.problem().empty() && writer.error() == data::TraceWriteError::None;
}

// That trace; one that is damaged or is none whole, for the flight to say what is wrong with it.
bool readTrace(const std::string& path, std::vector<uint8_t>& bytes)
{
    return withoutObjects(path, bytes) || readFile(path, bytes);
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

// --find-random: the count of the drawing's random numbers drawn before each recorded frame beside the manifest, so
// that every polygon of the 3D world is the recording's. Each picture's numbers are counted here and the
// original's pictures between two frames known (its inputs `picture`), so the search goes outward from the count
// expected, at most `most` to each side; a count found that no other in the reach matches is what the next expects
// from.
class RecordedRandom final : public render::classic::RandomSearch
{
public:
    RecordedRandom(std::string_view manifest, uint32_t most) : most_(most)
    {
        const size_t slash = manifest.find_last_of("/\\");

        folder_ = slash == std::string_view::npos ? std::string(".") : std::string(manifest.substr(0, slash));
    }

    void drawn(uint32_t numbers) override
    {
        numbers_ += numbers;
        ++pictures_;
    }

    uint32_t find(render::classic::FlightPictures& pictures, const sim::World& world, uint32_t step,
                  std::string_view view, std::optional<uint32_t> known) override
    {
        std::array<char, 64> name{};
        const size_t length = data::frameFileName(step, view, name);
        std::vector<uint8_t> bytes;
        data::FrameReader frame;

        if (!readFile(pathIn(folder_, std::string_view(name.data(), length)), bytes) ||
            frame.open(bytes) != data::FrameError::None || !polygonsOf(frame))
        {
            logLine("step " + std::to_string(step) + ": no recorded frame with its world's primitives");
            return at_;
        }

        const std::optional<data::FrameInput> picture = frame.input("picture");
        const uint32_t recorded = picture ? static_cast<uint32_t>(picture->value.asInt()) : 0;
        const uint32_t between = recorded - recordedBefore_;

        recordedBefore_ = recorded;

        const uint64_t onward = pictures_ == 0 ? 0 : numbers_ * between / pictures_;

        numbers_ = 0;
        pictures_ = 0;

        const uint32_t expected = known ? *known : at_ + static_cast<uint32_t>(onward);

        turnCraters(pictures, world, expected, 8);

        uint32_t best = expected;
        uint32_t fewest = UINT32_MAX;
        uint32_t same = 0;

        for (uint32_t i = 0; i <= 2 * most_ && same < (known ? 1u : 2u); ++i)
        {
            const uint32_t away = (i + 1) / 2;

            if ((i & 1) != 0 && away > expected)
            {
                continue;
            }

            const uint32_t count = (i & 1) != 0 ? expected - away : expected + away;
            const uint32_t differ = differing(pictures.worldWith(world, count), fewest);

            if (differ < fewest)
            {
                fewest = differ;
                best = count;
            }

            same += differ == 0 ? 1u : 0u;
        }

        if (same == 0 && world.hitStore != nullptr && world.hitStore->craterCount != 0)
        {
            turnCraters(pictures, world, best, 1); // near ones show a heading finer
            fewest = differing(pictures.worldWith(world, best), UINT32_MAX - 1);
            same = fewest == 0 ? 1u : 0u;
        }

        std::string line = "craters ";

        for (const std::vector<int16_t>& headings : headings_)
        {
            line += (line.size() > 8 ? "," : "") +
                    (headings.empty() ? "0" : std::to_string(static_cast<uint16_t>(headings[headings.size() / 2])));
        }

        logLine(line + " # to step " + std::to_string(step));
        logLine("random " + std::to_string(step) + " " + std::to_string(best) + " # " + std::to_string(fewest) +
                " polygons differ, " +
                (same == 1   ? "the only count"
                 : same == 0 ? "none the same"
                             : "not the only count") +
                ", expected " + std::to_string(expected));
        at_ = same == 1 || known ? best : expected;

        return best;
    }

private:
    using Corners = std::vector<int16_t>;

    // The recorded world's polygons: each one's corners (x, y).
    bool polygonsOf(const data::FrameReader& frame)
    {
        wanted_.clear();

        const std::optional<data::FrameInput> items = frame.input("world.items");

        if (!items || !frame.hasItems())
        {
            return false;
        }

        const uint32_t count = static_cast<uint32_t>(items->value.asInt());
        data::FrameItemCursor cursor = frame.items();
        data::FrameItem item;

        while (cursor.next(item) && item.index < count)
        {
            if (frame.kind(item.kind).name != "polygon")
            {
                continue;
            }

            Corners corners;

            for (uint16_t i = 0; i < item.pointCount; ++i)
            {
                const std::span<const uint8_t> point = item.point(i);

                corners.push_back(static_cast<int16_t>(point[0] | point[1] << 8));
                corners.push_back(static_cast<int16_t>(point[2] | point[3] << 8));
            }

            wanted_.push_back(std::move(corners));
        }

        return true;
    }

    // The headings of the flight's craters, which the original takes from what its memory held: for each crater those
    // that draw its polygons nearest to the recorded ones, of those that did so in the frames before (from far a crater
    // looks the same at many).
    void turnCraters(render::classic::FlightPictures& pictures, const sim::World& world, uint32_t count, int32_t fine)
    {
        constexpr int32_t kCoarse = 0x40;
        constexpr size_t kMostKept = 256;
        const size_t craters = world.hitStore != nullptr ? world.hitStore->craterCount : 0;

        if (craters == 0)
        {
            return;
        }

        headings_.resize(craters > headings_.size() ? craters : headings_.size());

        const auto turnToKnown = [&](size_t i)
        { pictures.turnCrater(world, i, headings_[i].empty() ? int16_t{0} : headings_[i][headings_[i].size() / 2]); };

        for (size_t i = 0; i < craters; ++i)
        {
            turnToKnown(i);
        }

        for (size_t i = 0; i < craters; ++i)
        {
            uint64_t nearest = UINT64_MAX;
            uint64_t farthest = 0;
            std::vector<int16_t> best;

            const auto look = [&](int32_t heading)
            {
                pictures.turnCrater(world, i, static_cast<int16_t>(heading));

                const uint64_t away = distance(pictures.worldWith(world, count));

                farthest = away > farthest ? away : farthest;

                if (away < nearest)
                {
                    nearest = away;
                    best.clear();
                }

                if (away == nearest)
                {
                    best.push_back(static_cast<int16_t>(heading));
                }

                return away;
            };

            std::vector<int32_t> around = {headings_[i].begin(), headings_[i].end()};
            int32_t reach = 8;

            if (around.empty())
            {
                std::vector<std::pair<int32_t, uint64_t>> looks;

                for (int32_t h = INT16_MIN; h <= INT16_MAX; h += kCoarse)
                {
                    looks.emplace_back(h, look(h));
                }

                for (const auto& [heading, away] : looks)
                {
                    if (away - nearest <= (farthest - nearest) / 8)
                    {
                        around.push_back(heading);
                    }
                }

                reach = kCoarse - fine;
            }

            if (nearest != farthest || !headings_[i].empty()) // (else it is not seen)
            {
                best.clear();
                nearest = UINT64_MAX;

                int32_t from = INT32_MIN;

                for (const int32_t heading : around) // in rising order, each looked at once
                {
                    for (int32_t h = heading - reach; h <= heading + reach; h += fine)
                    {
                        if (h >= from)
                        {
                            look(h);
                            from = h + fine;
                        }
                    }
                }

                if (best.size() > kMostKept)
                {
                    best.resize(kMostKept);
                }

                headings_[i] = best;
            }

            turnToKnown(i);
        }
    }

    // How far the corners of the polygons drawn are from the recorded ones', in all (those of another number of corners
    // left out).
    uint64_t distance(std::span<const render::classic::Primitive> drawn) const
    {
        uint64_t away = 0;
        size_t at = 0;

        for (const render::classic::Primitive& primitive : drawn)
        {
            if (primitive.kind != render::classic::PrimitiveKind::Polygon || at == wanted_.size())
            {
                continue;
            }

            const Corners& corners = wanted_[at++];

            for (size_t i = 0; corners.size() == 2 * primitive.points.size() && i < primitive.points.size(); ++i)
            {
                away += static_cast<uint64_t>(std::abs(corners[2 * i] - primitive.points[i].x)) +
                        static_cast<uint64_t>(std::abs(corners[2 * i + 1] - primitive.points[i].y));
            }
        }

        return away;
    }

    // How many of the polygons drawn are not the recorded ones (all when their number is not); at most `most` + 1.
    uint32_t differing(std::span<const render::classic::Primitive> drawn, uint32_t most) const
    {
        size_t at = 0;
        uint32_t differ = 0;

        for (const render::classic::Primitive& primitive : drawn)
        {
            if (primitive.kind != render::classic::PrimitiveKind::Polygon)
            {
                continue;
            }

            if (at == wanted_.size())
            {
                return UINT32_MAX;
            }

            const Corners& corners = wanted_[at++];
            bool same = corners.size() == 2 * primitive.points.size();

            for (size_t i = 0; same && i < primitive.points.size(); ++i)
            {
                same = corners[2 * i] == primitive.points[i].x && corners[2 * i + 1] == primitive.points[i].y;
            }

            differ += same ? 0u : 1u;

            if (differ > most)
            {
                return differ;
            }
        }

        return at == wanted_.size() ? differ : UINT32_MAX;
    }

    std::vector<Corners> wanted_;
    std::vector<std::vector<int16_t>> headings_; // each crater's still possible ones; empty: not seen
    std::string folder_;
    uint32_t most_;
    uint32_t at_ = 0;
    uint32_t recordedBefore_ = 0;
    uint64_t numbers_ = 0;
    uint32_t pictures_ = 0;
};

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

// The pictures' frames, each a whole file in the folder of --pictures.
class PictureFolder final : public render::classic::PictureFiles
{
public:
    explicit PictureFolder(std::string_view folder) : folder_(folder) {}
    bool write(std::string_view name, std::span<const uint8_t> bytes) override
    {
        std::FILE* file = std::fopen(pathIn(folder_, name).c_str(), "wb");

        if (file == nullptr)
        {
            return false;
        }

        const bool written = std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();

        return std::fclose(file) == 0 && written;
    }

private:
    std::string folder_;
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
    uint32_t findRandom = 0;

    for (int i = 1; i < argc; ++i)
    {
        const std::string_view word = argv[i];

        if (word == "--help" || word == "-h")
        {
            const std::string_view usage = sim::flightArgumentsUsage();

            std::printf("Usage: reborn-headless %.*s", static_cast<int>(usage.size()), usage.data());

            return 0;
        }

        // (A developer's aid of this program alone; the flight's arguments are the headless flight's.)
        if (word == "--find-random" && i + 1 < argc)
        {
            findRandom = static_cast<uint32_t>(std::strtoul(argv[++i], nullptr, 10));
            continue;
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

    if (!arguments.controlsFrom.empty() && !readTrace(std::string(arguments.controlsFrom), controls))
    {
        logLine(std::string(arguments.controlsFrom) + ": cannot be read");
        return 1;
    }

    std::vector<uint8_t> joystickCalibration;

    if (!arguments.joystickCalibration.empty() &&
        !readFile(std::string(arguments.joystickCalibration), joystickCalibration))
    {
        logLine(std::string(arguments.joystickCalibration) + ": cannot be read");
        return 1;
    }

    std::vector<uint8_t> clock;

    if (!arguments.clockFrom.empty() && !readTrace(std::string(arguments.clockFrom), clock))
    {
        logLine(std::string(arguments.clockFrom) + ": cannot be read");
        return 1;
    }

    std::FILE* traceFile = nullptr;

    if (!arguments.trace.empty())
    {
        // "-": into the standard output, for trace-diff to compare as it comes; no file of a gigabyte.
        if (arguments.trace == "-")
        {
            traceFile = stdout;
            tools::useForBytes(stdout);
        }
        else
        {
            traceFile = std::fopen(std::string(arguments.trace).c_str(), "wb");
        }

        if (traceFile == nullptr)
        {
            logLine(std::string(arguments.trace) + ": cannot be written");
            return 1;
        }
    }

    std::FILE* debriefingFile = nullptr;

    if (!arguments.debriefing.empty())
    {
        debriefingFile = std::fopen(std::string(arguments.debriefing).c_str(), "wb");

        if (debriefingFile == nullptr)
        {
            logLine(std::string(arguments.debriefing) + ": cannot be written");
            return 1;
        }
    }

    // The track written straight through, each record as it comes (as the original's file stream writes it).
    std::FILE* trackFile = nullptr;

    if (!arguments.record.empty())
    {
        trackFile = std::fopen(std::string(arguments.record).c_str(), "wb");

        if (trackFile == nullptr)
        {
            logLine(std::string(arguments.record) + ": cannot be written");
            return 1;
        }

        std::setvbuf(trackFile, nullptr, _IONBF, 0);
    }

    FileSink sink(traceFile);
    FileSink debriefingSink(debriefingFile);
    FileSink trackSink(trackFile);
    FolderFiles files(arguments.game);
    Host host;
    const std::string writer = std::string("reborn-headless ") + REBORN_VERSION;
    sim::FlightSetup setup;

    setup.play = playing;
    setup.path = path;
    setup.file = bytes;
    setup.controlsPath = arguments.controlsFrom;
    setup.controls = controls;

    // --view <view>: the view's key at the first step, before the script's own keys.
    const std::string keys =
        arguments.viewKeys.empty()
            ? std::string(arguments.keys)
            : (arguments.keys.empty() ? std::string(arguments.viewKeys)
                                      : std::string(arguments.viewKeys) + "," + std::string(arguments.keys));

    setup.keys = keys;
    setup.joystick = arguments.joystick;
    setup.mirrors = arguments.mirrors;
    setup.joystickCalibrationPath = arguments.joystickCalibration;
    setup.joystickCalibration = joystickCalibration;
    setup.clockPath = arguments.clockFrom;
    setup.clock = clock;
    setup.irregularPictures = arguments.irregularPictures;
    setup.steps = arguments.steps;
    setup.seed = arguments.seed;
    setup.split = arguments.split;
    setup.rates = arguments.rates;
    setup.corrections = arguments.corrections;
    setup.objectDetail = arguments.objectDetail;
    setup.writer = writer;
    setup.trace = traceFile != nullptr ? &sink : nullptr;
    setup.debriefing = debriefingFile != nullptr ? &debriefingSink : nullptr;
    setup.track = trackFile != nullptr ? &trackSink : nullptr;
    setup.time = arguments.time;

    // A recorded network game: the session takes its packets from the track.
    std::unique_ptr<net::Session> session;

    if (data::Mission mission;
        playing && mission.open(bytes, data::MissionStart::Play) == data::MissionError::None && mission.isNetworkGame())
    {
        session = std::make_unique<net::Session>();
        session->play(mission.networkPlayer());
        setup.network = session.get();
    }

    // --pictures: the classic renderer's pictures at the manifest's steps, drawn as the reference frames are recorded
    // (the drawn poses without the older files' prediction).
    std::unique_ptr<render::classic::FlightPictures> pictures;
    PictureFolder folder(arguments.pictures);
    std::vector<uint8_t> manifest;
    std::unique_ptr<RecordedRandom> random;

    if (!arguments.pictures.empty())
    {
        if (!readFile(std::string(arguments.pictureSteps), manifest))
        {
            logLine(std::string(arguments.pictureSteps) + ": cannot be read");
            return 1;
        }

        const size_t slash = path.find_last_of("/\\");
        using Size = render::classic::FlightPictures::PictureSize;

        pictures = std::make_unique<render::classic::FlightPictures>(
            files, host, arguments.smallPictures ? Size::Small : Size::Full);
        pictures->setProperties(writer, slash == std::string::npos ? std::string_view(path)
                                                                   : std::string_view(path).substr(slash + 1));

        if (arguments.time)
        {
            pictures->timePictures();
        }

        if (!pictures->setSteps(std::string_view(reinterpret_cast<const char*>(manifest.data()), manifest.size()),
                                folder))
        {
            logLine(std::string(arguments.pictureSteps) + ": " + std::string(pictures->error()));
            return 1;
        }

        if (findRandom != 0)
        {
            random = std::make_unique<RecordedRandom>(arguments.pictureSteps, findRandom);
            pictures->setRandomSearch(random.get());
        }

        setup.pictures = pictures.get();
        setup.drawnPrediction = false;
    }

    // Without them the views alone: what they leave the steps.
    scene::FlightViews views;

    if (setup.pictures == nullptr)
    {
        setup.pictures = &views;
    }

    const sim::FlightOutcome outcome = sim::runFlight(files, setup, host);

    if (pictures && outcome.exitCode == 0)
    {
        if (!pictures->finish())
        {
            logLine(std::string(pictures->error()));
            return 1;
        }

        logLine("Wrote " + std::to_string(pictures->framesWritten()) + " pictures into " +
                std::string(arguments.pictures));
    }

    if (trackFile != nullptr)
    {
        const bool closed = std::fclose(trackFile) == 0;

        if (outcome.exitCode == 0 && !closed)
        {
            logLine(std::string(arguments.record) + ": cannot be written");
            return 1;
        }

        if (outcome.exitCode == 0)
        {
            logLine("Wrote " + std::string(arguments.record) + ": the flight as a track");
        }
    }

    if (debriefingFile != nullptr)
    {
        const bool closed = std::fclose(debriefingFile) == 0;

        if (outcome.exitCode == 0 && !closed)
        {
            logLine(std::string(arguments.debriefing) + ": cannot be written");
            return 1;
        }

        if (outcome.exitCode == 0)
        {
            logLine("Wrote " + std::string(arguments.debriefing) + ": the flight's debriefing");
        }
    }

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
