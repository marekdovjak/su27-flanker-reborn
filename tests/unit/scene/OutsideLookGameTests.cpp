// The outside view by the mouse and touch on the game's flights (the desktop, with REBORN_GAME_DIR; without it the case
// says so and passes; .claude/docs/scene.md "The outside view by the mouse and touch"): T_FTOFF.MIS on its runway and
// T_FREEF.MIS in the air flown headless in the outside view with the scene, a look given before every picture that
// turns the camera round, drives it far below its object and zooms it in and out: every picture's eye above the
// ground's height under it (and the original's lowest) unless the camera is raised as far as the original raises it;
// the look's pitch raised by the views where it was too low; and the flight's trace the same as without the look
// (picture-only).
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/Library.h"
#include "data/Trace.h"
#include "scene/Scene.h"
#include "sim/Ground.h"
#include "sim/HeadlessFlight.h"
#include "sim/World.h"

#include <doctest/doctest.h>

#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace reborn;

namespace
{
#if defined(REBORN_GAME_DIR_STRING)
const char* const kGameDir = REBORN_GAME_DIR_STRING;
#else
const char* const kGameDir = nullptr;
#endif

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

// The map's blocks of the world's map library, each read once: the pictures' own, apart from the simulation's.
class LibraryMapFiles final : public sim::MapFiles
{
public:
    explicit LibraryMapFiles(const data::Library& library) : library_(library) {}
    std::span<const uint8_t> mapFile(std::string_view name) override
    {
        const std::string key(name);
        auto kept = files_.find(key);

        if (kept == files_.end())
        {
            std::vector<uint8_t> bytes;

            if (const std::optional<data::LibraryEntry> entry = library_.find(name))
            {
                bytes.resize(entry->size);

                if (library_.read(*entry, bytes) != data::LibraryRead::Ok)
                {
                    bytes.clear();
                }
            }

            kept = files_.emplace(key, std::move(bytes)).first;
        }

        return kept->second;
    }

private:
    const data::Library& library_;
    std::map<std::string, std::vector<uint8_t>> files_;
};

struct LookResult
{
    uint32_t outside = 0;      // pictures drawn in the outside view with the look
    uint32_t belowFloor = 0;   // their eye below the ground's height and the margin, not raised to the most
    uint32_t raisedLook = 0;   // pictures whose look's pitch the views raised
    uint32_t aboveTerrain = 0; // pictures whose floor was the ground's (above the original's lowest)
    std::string first;
};

// The scene with a look given before each picture, and the eye checked after it.
class LookedPictures final : public sim::PictureListener
{
public:
    LookedPictures(bool withLook, LookResult& result) : withLook_(withLook), result_(result)
    {
        snapshot_ = std::make_unique<scene::FrameSnapshot>();
    }

    void firstPicture(sim::World& world) override
    {
        files_ = std::make_unique<LibraryMapFiles>(world.demoMap ? world.game.demoMapLibrary : world.game.mapLibrary);
        ground_ = std::make_unique<sim::Ground>(*files_);
        checkGround_ = std::make_unique<sim::Ground>(*files_);
        scene_.attach(world, snapshot_.get());
        scene_.views.lookGround = ground_.get();
        scene_.firstPicture(world);
    }

    void picture(sim::World& world) override
    {
        scene::OutsideLook given;

        if (withLook_)
        {
            // Round and round, far below its object, nearer and farther.
            given.heading = scene::wrapAngle(static_cast<double>(pictures_) * 97.0);
            given.pitch = -6144.0;
            given.zoom = 0.2 + static_cast<double>(pictures_ % 40) * 0.1;
            scene_.views.outsideLook = given;
        }

        ++pictures_;
        scene_.picture(world);

        const scene::FrameSnapshot& s = *snapshot_;

        if (!withLook_ || !s.viewDrawn || s.view != scene::ViewKind::Outside)
        {
            return;
        }

        ++result_.outside;

        const scene::OutsideLook& limited = scene_.views.outsideLook;
        const int32_t basePitch = s.camera.outside.pitch - 10 - s.camera.outside.lookPitch;

        if (limited.pitch > -4096.0 - basePitch + 0.5)
        {
            ++result_.raisedLook;
        }

        const core::fixed::Vector3i& eye = s.camera.pose.position;
        const sim::GroundHeight ground = checkGround_->height(eye.z, eye.x);
        const int32_t terrain = ground.height + scene::kLookAboveGround;
        const int32_t floor = terrain > scene::kOutsideLowest ? terrain : scene::kOutsideLowest;

        if (terrain > scene::kOutsideLowest)
        {
            ++result_.aboveTerrain;
        }

        const int32_t pitch = s.camera.outside.pitch - 10;

        if (eye.y < floor && pitch < scene::kOutsidePitchMost)
        {
            ++result_.belowFloor;

            if (result_.first.empty())
            {
                result_.first = "picture " + std::to_string(pictures_) + ": eye " + std::to_string(eye.y) + " floor " +
                                std::to_string(floor) + " pitch " + std::to_string(pitch);
            }
        }
    }

    void pictureEnd(sim::World& world, bool coloursChanged) override
    {
        scene_.pictureEnd(world, coloursChanged);
    }

private:
    bool withLook_;
    LookResult& result_;
    uint32_t pictures_ = 0;
    scene::Scene scene_;
    std::unique_ptr<scene::FrameSnapshot> snapshot_;
    std::unique_ptr<LibraryMapFiles> files_;
    std::unique_ptr<sim::Ground> ground_;
    std::unique_ptr<sim::Ground> checkGround_;
};

// The flight's trace with the look or without; false with the host's log when it did not run.
bool fly(const std::string& mission, const std::string& keys, bool withLook, LookResult& result,
         std::vector<uint8_t>& trace, std::string& log)
{
    std::optional<std::vector<uint8_t>> file = readFile(gameDir() / "MISSION" / mission);

    if (!file)
    {
        file = readFile(gameDir() / mission);
    }

    if (!file)
    {
        log = "no " + mission;
        return false;
    }

    Folder files;
    Host host;
    MemorySink sink;
    LookedPictures pictures(withLook, result);
    sim::FlightSetup setup;

    setup.path = mission;
    setup.file = *file;
    setup.keys = keys;
    setup.steps = 600;
    setup.split = 0;
    setup.writer = "reborn-tests 1";
    setup.trace = &sink;
    setup.pictures = &pictures;

    const sim::FlightOutcome outcome = sim::runFlight(files, setup, host);

    log = host.lines;
    trace = std::move(sink.bytes_);

    return outcome.exitCode == 0;
}
} // namespace

TEST_CASE("outside look: the game's flights turned and zoomed, the eye above the ground, the trace unmoved")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    struct Flight
    {
        const char* mission;
        const char* keys;
        uint32_t outside; // at least so many pictures outside, so many with the look raised
        uint32_t raised;
    };

    // On the runway (a ground unit: its least distance and its camera's shift; the look raised at every picture), and
    // in the air without a pilot down to the ground (its last pictures raised).
    const Flight flights[] = {{"T_FTOFF.MIS", "F2@0", 500, 500}, {"T_FREEF.MIS", "F2@0", 300, 10}};

    for (const Flight& flight : flights)
    {
        LookResult looked;
        LookResult plain;
        std::vector<uint8_t> lookedTrace;
        std::vector<uint8_t> plainTrace;
        std::string log;

        REQUIRE_MESSAGE(fly(flight.mission, flight.keys, true, looked, lookedTrace, log), log);
        REQUIRE_MESSAGE(fly(flight.mission, flight.keys, false, plain, plainTrace, log), log);
        MESSAGE(std::string(flight.mission), ": ", looked.outside, " outside pictures, ", looked.raisedLook,
                " with the look raised, ", looked.aboveTerrain, " over ground above the lowest, ", looked.belowFloor,
                " below the floor ", looked.first);
        CHECK(looked.outside >= flight.outside);
        CHECK(looked.raisedLook >= flight.raised);
        CHECK(looked.belowFloor == 0);
        CHECK(lookedTrace.size() > 1000);
        CHECK(lookedTrace == plainTrace);
    }
}
