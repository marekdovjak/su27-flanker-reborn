// The views' cameras and the time of day against the reference frames' inputs (the desktop, with REBORN_GAME_DIR and
// REBORN_TRACES_DIR holding frames/; without them the case says so and passes): each flight of frames/flights.txt flown
// headless with the scene (a picture after each step), and at each step its run1 manifest names the snapshot's inputs
// and palette written as a frame and compared with the recorded frame by data's comparison, run2 the pair whose
// disagreements are noise (.claude/docs/scene.md "Tests").
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/FrameCompare.h"
#include "data/FrameManifest.h"
#include "scene/Scene.h"
#include "sim/HeadlessFlight.h"
#include "sim/World.h"
#include "unit/FrameFlightLimit.h"

#include <doctest/doctest.h>

#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace reborn;

namespace
{
#if defined(REBORN_GAME_DIR_STRING) && defined(REBORN_TRACES_DIR_STRING)
const char* const kGameDir = REBORN_GAME_DIR_STRING;
const char* const kTracesDir = REBORN_TRACES_DIR_STRING;
#else
const char* const kGameDir = nullptr;
const char* const kTracesDir = nullptr;
#endif

// The game folder as a path, empty without it (a path of a null pointer is undefined: GCC warns, -Wnonnull, where it
// sees the null).
std::filesystem::path gameDir()
{
    return kGameDir == nullptr ? std::filesystem::path() : std::filesystem::path(kGameDir);
}

std::optional<std::vector<uint8_t>> readFile(const std::filesystem::path& path)
{
    std::FILE* file = std::fopen(path.string().c_str(), "rb");

    if (file == nullptr)
    {
        return std::nullopt;
    }

    std::vector<uint8_t> bytes;
    uint8_t buffer[65536];
    size_t got = 0;

    while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0)
    {
        bytes.insert(bytes.end(), buffer, buffer + got);
    }

    std::fclose(file);

    return bytes;
}

class Folder final : public sim::GameFiles
{
public:
    std::span<const uint8_t> file(std::string_view name) override
    {
        auto found = files_.find(std::string(name));

        if (found == files_.end())
        {
            std::optional<std::vector<uint8_t>> bytes = readFile(gameDir() / std::string(name));

            found = files_.emplace(std::string(name), bytes ? std::move(*bytes) : std::vector<uint8_t>()).first;
        }

        return found->second;
    }

private:
    std::map<std::string, std::vector<uint8_t>> files_;
};

class Host final : public sim::FlightHost
{
public:
    void log(std::string_view line) override
    {
        lines += std::string(line) + "\n";
    }

    std::span<uint8_t> memory(size_t size) override
    {
        blocks_.push_back(std::make_unique<uint8_t[]>(size));
        return {blocks_.back().get(), size};
    }

    std::string lines;

private:
    std::vector<std::unique_ptr<uint8_t[]>> blocks_;
};

class MemorySink final : public data::TraceSink
{
public:
    bool write(std::span<const uint8_t> bytes) override
    {
        bytes_.insert(bytes_.end(), bytes.begin(), bytes.end());
        return true;
    }

    std::vector<uint8_t> bytes_;
};

// A flight of frames/flights.txt.
struct FlightLine
{
    std::string name;
    std::string file;
    bool play = false;
    int64_t steps = -1;
    uint32_t seed = 0;
    std::string keys;
    bool outside = false;
};

std::vector<FlightLine> readFlights(const std::filesystem::path& path)
{
    std::vector<FlightLine> flights;
    const std::optional<std::vector<uint8_t>> bytes = readFile(path);

    if (!bytes)
    {
        return flights;
    }

    std::istringstream text(std::string(bytes->begin(), bytes->end()));
    std::string line;

    while (std::getline(text, line))
    {
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }

        if (line.empty() || line[0] == '#')
        {
            continue;
        }

        std::istringstream words(line);
        FlightLine flight;

        words >> flight.name >> flight.file;
        flight.play = flight.file.size() > 4 && flight.file.substr(flight.file.size() - 4) == ".TRK";

        std::string word;

        while (words >> word)
        {
            if (word == "fly")
            {
                // A track's file flown live as a mission, its step records not read.
                flight.play = false;

                continue;
            }

            const size_t equals = word.find('=');
            const std::string key = word.substr(0, equals);
            const std::string value = equals == std::string::npos ? std::string() : word.substr(equals + 1);

            if (key == "steps")
            {
                flight.steps = std::stoll(value);
            }
            else if (key == "seed")
            {
                flight.seed = static_cast<uint32_t>(std::stoul(value, nullptr, 16));
            }
            else if (key == "keys")
            {
                flight.keys = value;
            }
            else if (key == "view")
            {
                // view=outside:F2@0: the view and the key script that chooses it.
                flight.outside = true;

                const size_t colon = value.find(':');
                const std::string script = colon == std::string::npos ? std::string() : value.substr(colon + 1);

                flight.keys = flight.keys.empty() ? script : flight.keys + "," + script;
            }
        }

        flights.push_back(flight);
    }

    return flights;
}

// What one input did over a flight's frames.
struct InputTally
{
    uint32_t compared = 0;
    uint32_t differ = 0;
    std::string first; // the first difference: the run, the step, theirs, ours
};

struct FlightResult
{
    std::string name;
    std::string error;
    uint32_t frames = 0;             // frames of the runs compared (both runs count)
    uint32_t agreedSteps = 0;        // the frames compared are those before it (FrameFlightLimit.h)
    bool notYet = false;             // no frame before it
    uint32_t framesAfterRefresh = 0; // the time of day refreshed at the picture's end: what it drew with not known
    InputTally palette;              // the palette made from the frame's own time of day, fade and glare
    InputTally ourPalette;           // the palette of our own flight
    uint32_t paletteAtRefresh = 0;   // of those lit as at the run's refresh and fade, whose cadence is the wall clock's
    std::map<std::string, InputTally> inputs;    // ours against the run's, the inputs that do not follow the wall clock
    std::map<std::string, InputTally> atRefresh; // the time of day refreshed at the run's own refresh step
    std::map<std::string, InputTally> cadence;   // the inputs that follow the wall clock: how often ours agree
};

void tally(InputTally& t, const std::string& run, uint32_t step, int64_t theirs, int64_t ours)
{
    ++t.compared;

    if (theirs != ours)
    {
        ++t.differ;

        if (t.first.empty())
        {
            t.first = run + " step " + std::to_string(step) + " theirs " + std::to_string(theirs) + " ours " +
                      std::to_string(ours);
        }
    }
}

// The inputs of a picture that the pictures' cadence does not move: compared exactly.
const char* const kExactInputs[] = {"step",
                                    "view",
                                    "view.left",
                                    "view.top",
                                    "view.right",
                                    "view.bottom",
                                    "view.width",
                                    "view.height",
                                    "camera.position.x",
                                    "camera.position.y",
                                    "camera.position.z",
                                    "camera.pose.axis0.x",
                                    "camera.pose.axis0.y",
                                    "camera.pose.axis0.z",
                                    "camera.pose.axis1.x",
                                    "camera.pose.axis1.y",
                                    "camera.pose.axis1.z",
                                    "camera.pose.axis2.x",
                                    "camera.pose.axis2.y",
                                    "camera.pose.axis2.z",
                                    "camera.corner.left",
                                    "camera.corner.top",
                                    "camera.corner.right",
                                    "camera.corner.bottom",
                                    "camera.corner.distance",
                                    "sun.fade.target",
                                    "sun.glare",
                                    "eye.height",
                                    "prediction",
                                    "prediction.ms"};
// The inputs the wall clock moves (the refresh's moment, the pictures' count): how often ours agree, reported only.
const char* const kCadenceInputs[] = {
    "time.steps",      "camera.flags.step", "time_of_day.countdown", "sun.fade.level", "sun.light",   "ambient",
    "sun.direction.x", "sun.direction.y",   "sun.direction.z",       "sun.height",     "camera.flags"};

// The scene of a flight, comparing the frames its manifest names with each of the two runs.
class Pictures final : public sim::PictureListener
{
public:
    Pictures(const std::filesystem::path& folder, const data::FrameManifest& manifest, FlightResult& result)
        : folder_(folder), manifest_(manifest), result_(result)
    {
        snapshot_ = std::make_unique<scene::FrameSnapshot>();
    }

    void firstPicture(sim::World& world) override
    {
        scene_.attach(world, snapshot_.get());
        scene_.firstPicture(world);
    }

    void picture(sim::World& world) override
    {
        scene_.picture(world);
    }

    void pictureEnd(sim::World& world, bool coloursChanged) override
    {
        scene_.pictureEnd(world, coloursChanged);

        for (size_t i = 0; i < manifest_.count(); ++i)
        {
            if (manifest_.entry(i).step == snapshot_->step)
            {
                compare(world, manifest_.entry(i));
            }
        }
    }

private:
    void compare(const sim::World& world, const data::FrameManifestEntry& entry)
    {
        char name[64];
        const size_t length = data::frameFileName(entry.step, entry.view, name);
        const std::string fileName = entry.file.empty() ? std::string(name, length) : std::string(entry.file);

        // Ours, as the recorder would write them.
        data::FrameInputs inputs;

        scene::addFrameInputs(*snapshot_, inputs);

        const std::vector<uint8_t> pixels(640 * 480, 0);
        const data::TraceProperty properties[] = {{"writer", "reborn-tests"},
                                                  {"flight", world.playing ? "track" : "mission"},
                                                  {"flight.file", "-"},
                                                  {"mode", data::missionVersionText(world.version)}};
        data::FrameHeadSpec head{640, 480, pixels, &snapshot_->palette, properties, &inputs};
        MemorySink sink;
        data::FrameWriter writer(sink);

        writer.begin(head);
        writer.finish();

        data::FrameReader ours;

        if (ours.open(sink.bytes_) != data::FrameError::None)
        {
            result_.error = "our frame cannot be read";
            return;
        }

        const auto ourValue = [&ours](const char* input)
        {
            const std::optional<data::FrameInput> found = ours.input(input);

            return found ? found->value.asInt() : int64_t{-1};
        };

        for (const char* run : {"run1", "run2"})
        {
            const std::optional<std::vector<uint8_t>> bytes = readFile(folder_ / run / fileName);

            if (!bytes)
            {
                continue;
            }

            data::FrameReader theirs;

            if (theirs.open(*bytes) != data::FrameError::None)
            {
                result_.error = std::string(run) + "/" + fileName + " cannot be read";
                continue;
            }

            ++result_.frames;

            const auto theirValue = [&theirs](const char* input) -> std::optional<int64_t>
            {
                const std::optional<data::FrameInput> found = theirs.input(input);

                return found ? std::optional<int64_t>(found->value.asInt()) : std::nullopt;
            };

            for (const char* input : kExactInputs)
            {
                if (const std::optional<int64_t> value = theirValue(input))
                {
                    tally(result_.inputs[input], run, entry.step, *value, ourValue(input));
                }
            }

            for (const char* input : kCadenceInputs)
            {
                if (const std::optional<int64_t> value = theirValue(input))
                {
                    tally(result_.cadence[input], run, entry.step, *value, ourValue(input));
                }
            }

            // The time of day refreshed at the run's own refresh step: the state the picture drew with unless the
            // refresh came at this picture's end (the countdown full), and the day's colours of the palette.
            const std::optional<int64_t> refreshStep = theirValue("camera.flags.step");
            const std::optional<int64_t> countdown = theirValue("time_of_day.countdown");

            if (!refreshStep || !countdown)
            {
                continue;
            }

            sim::TimeOfDay timeOfDay = world.timeOfDay;

            timeOfDay.start();
            timeOfDay.refresh(static_cast<uint32_t>(*refreshStep));

            // The map and the clock (the views 10 and 11): the camera's map flag, the ground's unfilled flag cleared
            // by the map's drawing; the fixed palette.
            const std::optional<int64_t> viewNumber = theirValue("view");
            const bool fixedView = viewNumber && (*viewNumber == 10 || *viewNumber == 11);

            if (fixedView)
            {
                timeOfDay.state.cameraFlags = static_cast<uint16_t>(
                    (timeOfDay.state.cameraFlags | sim::kCameraMapView) & (*viewNumber == 10 ? ~0x4u : ~0u));
            }

            const sim::TimeOfDayState& t = timeOfDay.state;

            if (*countdown == sim::kTimeOfDayCountdown)
            {
                ++result_.framesAfterRefresh;
            }
            else
            {
                const std::pair<const char*, int64_t> values[] = {{"sun.light", t.sunLight},
                                                                  {"ambient", t.ambient},
                                                                  {"sun.direction.x", t.sunDirection.x},
                                                                  {"sun.direction.y", t.sunDirection.y},
                                                                  {"sun.direction.z", t.sunDirection.z},
                                                                  {"sun.height", t.sunHeight},
                                                                  {"camera.flags", t.cameraFlags}};

                for (const auto& [input, value] : values)
                {
                    if (const std::optional<int64_t> recorded = theirValue(input))
                    {
                        tally(result_.atRefresh[input], run, entry.step, *recorded, value);
                    }
                }
            }

            // The palette from the frame's own fade level and glare with those day colours.
            const std::optional<int64_t> level = theirValue("sun.fade.level");
            const std::optional<int64_t> glare = theirValue("sun.glare");

            if (level && glare)
            {
                std::array<data::Rgb, data::GamePalette::kColours> colours = scene_.palette.withDayColours(t);

                scene::ScreenPalette::blend(colours, scene::ScreenPalette::fadeOf(static_cast<int32_t>(*level)),
                                            static_cast<int32_t>(*glare));

                if (fixedView)
                {
                    colours = world.game.map.fixedColours;
                }

                int64_t differ = 0;
                int64_t ourDiffer = 0;

                for (size_t i = 0; i < 256; ++i)
                {
                    const data::Rgb c = theirs.colour(static_cast<uint8_t>(i));
                    const bool game = i >= data::kGameColourBase && i < data::kGameColourBase + colours.size();
                    const data::Rgb made =
                        game ? colours[i - data::kGameColourBase] : data::systemColour(static_cast<uint8_t>(i));
                    const data::Rgb own = snapshot_->palette[i];

                    differ += c.r != made.r || c.g != made.g || c.b != made.b ? 1 : 0;
                    ourDiffer += c.r != own.r || c.g != own.g || c.b != own.b ? 1 : 0;
                }

                if (ourDiffer != 0 && !fixedView &&
                    (*refreshStep != ourValue("camera.flags.step") || *level != ourValue("sun.fade.level")))
                {
                    // The pictures' cadence is the wall clock's: the refresh came at another step than ours, or the
                    // fade, a part of the way to its target (compared exactly) at each picture, is at another place:
                    // ours with the day's colours and the level of theirs.
                    ++result_.paletteAtRefresh;

                    std::array<data::Rgb, data::GamePalette::kColours> own = scene_.palette.withDayColours(t);

                    scene::ScreenPalette::blend(own, scene::ScreenPalette::fadeOf(static_cast<int32_t>(*level)),
                                                snapshot_->glare);
                    ourDiffer = 0;

                    for (size_t i = 0; i < own.size(); ++i)
                    {
                        const data::Rgb c = theirs.colour(static_cast<uint8_t>(data::kGameColourBase + i));

                        ourDiffer += c.r != own[i].r || c.g != own[i].g || c.b != own[i].b ? 1 : 0;
                    }
                }

                tally(result_.palette, run, entry.step, 0, differ);
                tally(result_.ourPalette, run, entry.step, 0, ourDiffer);
            }
        }
    }

    std::filesystem::path folder_;
    const data::FrameManifest& manifest_;
    FlightResult& result_;
    scene::Scene scene_;
    std::unique_ptr<scene::FrameSnapshot> snapshot_;
};

FlightResult runOne(const FlightLine& line, const std::filesystem::path& framesFolder)
{
    FlightResult result;

    result.name = line.name;

    const std::filesystem::path folder = framesFolder / line.name;
    const std::optional<std::vector<uint8_t>> manifestBytes = readFile(folder / "run1" / "manifest.txt");

    if (!manifestBytes)
    {
        result.error = "no run1/manifest.txt";
        return result;
    }

    // Only the frames of the steps the flight's simulation agrees to (FrameFlightLimit.h).
    result.agreedSteps = reborn::test::agreedSteps(line.name);

    const std::string manifestText = reborn::test::framesCompared(
        std::string(manifestBytes->begin(), manifestBytes->end()), line.name, result.agreedSteps);

    if (manifestText.find("\nstep ") == std::string::npos && manifestText.rfind("step ", 0) != 0)
    {
        result.notYet = true;
        return result;
    }

    auto manifest = std::make_unique<data::FrameManifest>();

    if (manifest->parse(manifestText) != data::FrameManifestError::None)
    {
        result.error = "run1/manifest.txt cannot be read";
        return result;
    }

    std::optional<std::vector<uint8_t>> file = readFile(gameDir() / "MISSION" / line.file);

    if (!file)
    {
        file = readFile(gameDir() / line.file);
    }

    if (!file)
    {
        result.error = "no " + line.file;
        return result;
    }

    Folder files;
    Host host;
    Pictures pictures(folder, *manifest, result);
    sim::FlightSetup setup;

    setup.play = line.play;
    setup.path = line.file;
    setup.file = *file;
    setup.keys = line.keys;
    setup.steps = line.steps;
    setup.seed = line.seed;
    setup.split = 0;
    setup.writer = "reborn-tests 1";
    setup.pictures = &pictures;

    // The references of the tracks below FM15 are recorded with the prediction off.
    setup.drawnPrediction = false;
    setup.mirrors = reborn::test::mirrorsFlight(line.name) ? sim::MirrorsUse::On : sim::MirrorsUse::Off;

    const sim::FlightOutcome outcome = sim::runFlight(files, setup, host);

    if (outcome.exitCode != 0)
    {
        result.error = "the flight did not run: " + host.lines;
    }

    return result;
}
} // namespace

TEST_CASE("reference frames: the views' cameras, the time of day and the palette against the recorded inputs")
{
    if (kGameDir == nullptr || kTracesDir == nullptr)
    {
        MESSAGE("skipped: no game folder or traces folder (REBORN_GAME_DIR, REBORN_TRACES_DIR)");
        return;
    }

    const std::filesystem::path framesFolder = std::filesystem::path(kTracesDir) / "frames";
    const std::vector<FlightLine> flights = readFlights(framesFolder / "flights.txt");

    if (flights.empty())
    {
        MESSAGE("skipped: no reference frames (", framesFolder.string(), "/flights.txt)");
        return;
    }

    std::vector<FlightResult> results(flights.size());
    std::vector<std::thread> threads;

    for (size_t i = 0; i < flights.size(); ++i)
    {
        threads.emplace_back([&, i]() { results[i] = runOne(flights[i], framesFolder); });
    }

    for (std::thread& thread : threads)
    {
        thread.join();
    }

    std::ostringstream report;

    const auto line = [&report](const std::string& name, const InputTally& t)
    {
        report << "  " << name << ": " << (t.compared - t.differ) << "/" << t.compared << " same";

        if (!t.first.empty())
        {
            report << " (first: " << t.first << ")";
        }

        report << "\n";
    };

    for (const FlightResult& r : results)
    {
        report << r.name << ": " << r.frames << " frames of the two runs, " << r.framesAfterRefresh
               << " drawn before a refresh";

        if (!r.error.empty())
        {
            report << " ERROR " << r.error;
        }

        report << "\n";
        line("palette from the frame's inputs", r.palette);
        line("palette of our flight", r.ourPalette);
        report << "  of those lit as at the run's own refresh and fade: " << r.paletteAtRefresh << "\n";

        for (const auto& [name, t] : r.inputs)
        {
            if (t.differ != 0)
            {
                line(name, t);
            }
        }

        for (const auto& [name, t] : r.atRefresh)
        {
            if (t.differ != 0)
            {
                line(name + " at the run's refresh", t);
            }
        }

        size_t exact = 0;
        size_t exactSame = 0;

        for (const auto& [name, t] : r.inputs)
        {
            exact += t.compared;
            exactSame += t.compared - t.differ;
        }

        size_t refreshed = 0;
        size_t refreshedSame = 0;

        for (const auto& [name, t] : r.atRefresh)
        {
            refreshed += t.compared;
            refreshedSame += t.compared - t.differ;
        }

        report << "  exact inputs " << exactSame << "/" << exact << " same; the time of day at the run's refresh "
               << refreshedSame << "/" << refreshed << " same; wall-clock inputs:";

        for (const auto& [name, t] : r.cadence)
        {
            report << " " << name << " " << (t.compared - t.differ) << "/" << t.compared;
        }

        report << "\n";
    }

    MESSAGE(report.str());

    for (const FlightResult& r : results)
    {
        if (r.notYet)
        {
            MESSAGE(r.name, ": no frame before step ", r.agreedSteps, ", where its simulation stops agreeing");
            continue;
        }

        CHECK_MESSAGE(r.error.empty(), r.name, ": ", r.error);
        CHECK_MESSAGE(r.frames > 0, r.name, ": no frame compared");
        CHECK_MESSAGE(r.palette.differ == 0, r.name, ": the palette from the inputs, ", r.palette.first);
        CHECK_MESSAGE(r.ourPalette.differ == 0, r.name, ": our palette, ", r.ourPalette.first);

        for (const auto& [name, t] : r.inputs)
        {
            CHECK_MESSAGE(t.differ == 0, r.name, ": ", name, ", ", t.first);
        }

        for (const auto& [name, t] : r.atRefresh)
        {
            CHECK_MESSAGE(t.differ == 0, r.name, ": ", name, " at the run's refresh, ", t.first);
        }
    }
}
