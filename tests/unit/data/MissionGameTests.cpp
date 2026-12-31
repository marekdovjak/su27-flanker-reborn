// The game's own missions and tracks (the desktop, with the game folder given to CMake as REBORN_GAME_DIR; without it
// the cases say so and pass): every *.MIS and *.TRK of the folder and its subfolders reads, and with the reference
// traces (REBORN_TRACES_DIR) the step records of AIR1.TRK and SWEEP1.TRK reach their references' last step
// (.claude/docs/mission.md "Tests").
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/Mission.h"
#include "data/MissionSummary.h"
#include "data/MissionWriter.h"
#include "data/Trace.h"
#include "data/TrackSteps.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

using namespace reborn::data;

namespace
{
#if defined(REBORN_GAME_DIR_STRING)
const char* const kGameDir = REBORN_GAME_DIR_STRING;
#else
const char* kGameDir = nullptr; // not const: MSVC 14.44 (VS 2022) warns C4127 on a constant test
#endif

#if defined(REBORN_TRACES_DIR_STRING)
const char* const kTracesDir = REBORN_TRACES_DIR_STRING;
#else
const char* kTracesDir = nullptr; // not const: MSVC 14.44 (VS 2022) warns C4127 on a constant test
#endif

// A path in the game folder (empty without one).
std::filesystem::path gamePath(std::string_view relative)
{
    return kGameDir == nullptr ? std::filesystem::path() : std::filesystem::path(kGameDir) / relative;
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

    const bool failed = std::ferror(file) != 0;

    std::fclose(file);

    if (failed)
    {
        return std::nullopt;
    }

    return bytes;
}

std::string upper(std::string text)
{
    for (char& c : text)
    {
        if (c >= 'a' && c <= 'z')
        {
            c = static_cast<char>(c - 'a' + 'A');
        }
    }

    return text;
}

// The game folder's missions or tracks (by the extension, in any case), in every subfolder.
std::vector<std::filesystem::path> gameFiles(std::string_view extension)
{
    std::vector<std::filesystem::path> files;

    if (kGameDir == nullptr)
    {
        return files;
    }

    for (const auto& entry : std::filesystem::recursive_directory_iterator(gamePath("")))
    {
        if (entry.is_regular_file() && upper(entry.path().extension().string()) == extension)
        {
            files.push_back(entry.path());
        }
    }

    return files;
}

struct Reference
{
    uint32_t steps = 0;
    uint32_t firstClock = 0;
    std::string seed;
};

std::optional<Reference> readReference(std::string_view flight)
{
    if (kTracesDir == nullptr)
    {
        return std::nullopt;
    }

    const std::optional<std::vector<uint8_t>> bytes =
        readFile(std::filesystem::path(std::string(kTracesDir == nullptr ? "" : kTracesDir)) /
                 (std::string(flight) + "-a.trace"));

    if (!bytes)
    {
        return std::nullopt;
    }

    TraceReader reader;

    REQUIRE(reader.open(*bytes) == TraceError::None);

    Reference reference;

    reference.steps = reader.stepCount();
    reference.seed = std::string(reader.property("seed").value_or(""));

    const std::optional<size_t> clock = reader.stepFields().find("clock");

    REQUIRE(clock.has_value());

    TraceCursor cursor = reader.steps();
    TraceStep step;

    REQUIRE(cursor.next(step));
    reference.firstClock = static_cast<uint32_t>(traceValue(reader.stepFields().field(*clock), step.values).asInt());

    return reference;
}

struct ReadTrack
{
    std::vector<uint8_t> bytes;
    Mission mission;
    TrackSteps steps;
};

void readTrack(ReadTrack& track, const std::filesystem::path& path)
{
    const std::optional<std::vector<uint8_t>> bytes = readFile(path);

    REQUIRE(bytes.has_value());
    track.bytes = *bytes;
    REQUIRE(track.mission.open(track.bytes, MissionStart::Play) == MissionError::None);
    REQUIRE(track.mission.isTrack());
    REQUIRE(track.steps.open(track.bytes, track.mission.stepsOffset()) == TrackError::None);
}
} // namespace

TEST_CASE("mission (game): every mission of the game folder reads, played and flown")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("REBORN_GAME_DIR not given: the game's missions are not read");
        return;
    }

    const std::vector<std::filesystem::path> files = gameFiles(".MIS");

    CHECK(files.size() >= 52); // the CD's own MISSION folder

    size_t versions[4] = {};
    size_t pastEnd = 0;
    size_t records = 0;
    size_t tracks = 0;

    for (const std::filesystem::path& path : files)
    {
        INFO(path.string());

        const std::optional<std::vector<uint8_t>> bytes = readFile(path);

        REQUIRE(bytes.has_value());

        for (const MissionStart start : {MissionStart::Play, MissionStart::Fly})
        {
            Mission mission;
            const MissionError error = mission.open(*bytes, start);

            CHECK_MESSAGE(error == MissionError::None, missionErrorText(error), " at byte ", mission.badOffset());

            if (start == MissionStart::Play)
            {
                // A mission saved over a longer track keeps its tail (the original never cuts a file it writes):
                // played, such a mission is the track's steps.
                if (mission.isTrack())
                {
                    TrackSteps steps;

                    CHECK(steps.open(*bytes, mission.stepsOffset()) == TrackError::None);
                    ++tracks;
                }

                ++versions[static_cast<size_t>(mission.version())];
                pastEnd += mission.recordsEnd() == MissionRecordsEnd::PastEnd ? 1 : 0;
                records += mission.recordCount();
            }
        }
    }

    MESSAGE(files.size(), " missions: ", versions[0], " FM10, ", versions[1], " FM11, ", versions[2], " FM12, ",
            versions[3], " FM15; ", records, " records; ", pastEnd, " whose records end in a record past the end; ",
            tracks, " with a track's steps after their records");
}

TEST_CASE("mission (game): every track of the game folder reads to its last step record")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("REBORN_GAME_DIR not given: the game's tracks are not read");
        return;
    }

    const std::vector<std::filesystem::path> files = gameFiles(".TRK");

    CHECK(files.size() >= 22); // the CD's demo tracks

    size_t versions[4] = {};
    size_t records = 0;
    size_t endRecords = 0;
    size_t cutShort = 0;

    for (const std::filesystem::path& path : files)
    {
        INFO(path.string());

        ReadTrack track;

        readTrack(track, path);
        ++versions[static_cast<size_t>(track.mission.version())];
        records += track.steps.recordCount();
        endRecords += track.steps.end() == TrackEnd::EndRecord ? 1 : 0;
        cutShort += track.steps.end() == TrackEnd::CutShort ? 1 : 0;
        CHECK(track.mission.recordsEnd() == MissionRecordsEnd::Zero);

        TrackCursor cursor = track.steps.records();
        TrackRecord record;
        uint32_t count = 0;
        uint32_t last = 0;

        while (cursor.next(record))
        {
            CHECK(record.step >= last);
            last = record.step;
            ++count;
        }

        CHECK(count == track.steps.recordCount());
        CHECK(last == track.steps.lastStep());
    }

    MESSAGE(files.size(), " tracks: ", versions[0], " FM10, ", versions[1], " FM11, ", versions[2], " FM12, ",
            versions[3], " FM15; ", records, " step records; ", endRecords, " ended by a record, ", cutShort,
            " cut short in their last record");
}

TEST_CASE("mission (game): AIR1.TRK and SWEEP1.TRK against their references")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("REBORN_GAME_DIR not given: the demo tracks are not read");
        return;
    }

    for (const std::string_view flight : {"AIR1", "SWEEP1"})
    {
        INFO(flight);

        ReadTrack track;

        readTrack(track, gamePath("MISSION/" + std::string(flight) + ".TRK"));
        CHECK(track.mission.version() == MissionVersion::FM10);

        const std::optional<Reference> reference = readReference(flight);

        if (!reference)
        {
            MESSAGE("REBORN_TRACES_DIR not given or without ", flight, ": its reference is not compared");
            continue;
        }

        // The head: the seed is its stamp, the clock after the first step its clock + 1.
        CHECK(reference->seed == std::to_string(track.mission.head().stamp));
        CHECK(reference->firstClock == track.mission.head().clock + 1);

        // The records reach the reference's last step; the track ends where the reference does: the file's end as
        // the step after the last starts, or its own Escape key in the last step.
        const uint32_t lastStep = reference->steps - 1;

        CHECK(track.steps.lastStep() >= lastStep);

        bool escapeInLastStep = false;
        TrackCursor cursor = track.steps.records();
        TrackRecord record;

        while (cursor.next(record))
        {
            for (size_t i = 0; i < record.keyCount; ++i)
            {
                if (record.step < lastStep)
                {
                    CHECK(record.keys[i] != 0x01); // no Escape before
                }

                escapeInLastStep = escapeInLastStep || (record.step == lastStep && record.keys[i] == 0x01);
            }
        }

        if (track.steps.end() == TrackEnd::FileEnd && track.steps.lastStep() == reference->steps)
        {
            CHECK_FALSE(escapeInLastStep);
        }
        else
        {
            CHECK(escapeInLastStep);
        }

        const std::string escape = escapeInLastStep ? ", Escape in its last" : "";

        MESSAGE(flight, ": ", track.steps.recordCount(), " step records up to step ", track.steps.lastStep(),
                ", the reference ", reference->steps, " steps", escape);
    }
}

TEST_CASE("mission (game): the live flights' missions flown")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("REBORN_GAME_DIR not given: the missions are not read");
        return;
    }

    for (const std::string_view name : {"T_FREEF.MIS", "T_FTOFF.MIS"})
    {
        INFO(name);

        const std::optional<std::vector<uint8_t>> bytes = readFile(gamePath("MISSION/" + std::string(name)));

        REQUIRE(bytes.has_value());

        Mission mission;

        REQUIRE(mission.open(*bytes, MissionStart::Fly) == MissionError::None);
        CHECK(mission.version() == MissionVersion::FM10);
        CHECK(mission.readAs() == MissionVersion::FM15);

        MissionRecordCursor cursor = mission.records();
        MissionRecord record;
        uint32_t groups = 0;

        while (cursor.next(record))
        {
            if (record.is(MissionRecordType::FlightGroup))
            {
                const MissionFlightGroup group = record.flightGroup();

                MESSAGE(name, ": flight group ", groups, " side ", int(group.group.side), " type ",
                        int(group.group.type), " pilot ", int(group.group.pilots[0]), ", ", int(group.group.waypoints),
                        " waypoints, starting waypoint as flown ", group.startWaypoint);
                ++groups;
            }
        }

        CHECK(groups >= 1);
    }
}

namespace
{
class VectorSink final : public TraceSink
{
public:
    bool write(std::span<const uint8_t> more) override
    {
        bytes.insert(bytes.end(), more.begin(), more.end());
        return true;
    }

    std::vector<uint8_t> bytes;
};

bool sameBytes(std::span<const uint8_t> a, std::span<const uint8_t> b)
{
    return std::equal(a.begin(), a.end(), b.begin(), b.end());
}
} // namespace

TEST_CASE("mission (game): every mission written from its structures is its file, byte for byte")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("REBORN_GAME_DIR not given: the game's missions are not written");
        return;
    }

    size_t same = 0;
    size_t damaged = 0;
    size_t tails = 0;

    for (const std::filesystem::path& path : gameFiles(".MIS"))
    {
        INFO(path.string());

        const std::optional<std::vector<uint8_t>> bytes = readFile(path);

        REQUIRE(bytes.has_value());

        Mission mission;

        REQUIRE(mission.open(*bytes, MissionStart::Play) == MissionError::None);

        if (mission.recordsEnd() == MissionRecordsEnd::PastEnd)
        {
            ++damaged;
            continue;
        }

        VectorSink sink;
        MissionWriter writer(sink);

        writeMission(writer, mission, mission.version());
        CHECK(writer.ok());
        sink.bytes.insert(sink.bytes.end(), mission.afterRecords().begin(), mission.afterRecords().end());
        CHECK(sink.bytes == *bytes);
        same += sink.bytes == *bytes ? 1 : 0;
        tails += mission.afterRecords().empty() ? 0 : 1;

        // Opened to be flown and written as FM15: the flight reads the same of the copy as of the file.
        Mission flown;

        REQUIRE(flown.open(*bytes, MissionStart::Fly) == MissionError::None);

        VectorSink copySink;
        MissionWriter copyWriter(copySink);

        writeMission(copyWriter, flown, MissionVersion::FM15);
        CHECK(copyWriter.ok());

        Mission copy;

        REQUIRE(copy.open(copySink.bytes, MissionStart::Fly) == MissionError::None);
        CHECK(copy.recordCount() == flown.recordCount());

        MissionRecordCursor a = flown.records();
        MissionRecordCursor b = copy.records();
        MissionRecord one;
        MissionRecord other;

        while (a.next(one) && b.next(other))
        {
            CHECK(one.type == other.type);
            CHECK(sameBytes(one.body, other.body));
        }
    }

    CHECK(same >= 52);
    MESSAGE(same, " missions the same byte for byte, ", tails, " of them with something behind their records; ",
            damaged, " damaged, not written");
}

TEST_CASE("mission (game): the summary of every mission and track, the four damaged ones named")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("REBORN_GAME_DIR not given: the game's missions are not read");
        return;
    }

    size_t damaged = 0;
    size_t untitled = 0;
    size_t nobody = 0;
    size_t missions = 0;
    size_t together = 0;
    size_t against = 0;

    for (const std::filesystem::path& path : gameFiles(".MIS"))
    {
        INFO(path.string());

        const std::optional<std::vector<uint8_t>> bytes = readFile(path);

        REQUIRE(bytes.has_value());

        const MissionSummary summary = summariseMission(*bytes, MissionFileKind::Mission);

        if (summary.joinable)
        {
            // The game names its missions for two by it: NC_ the players together, NO_ one against the other.
            const std::string start = upper(path.stem().string()).substr(0, 3);

            CHECK((start != "NC_" || !summary.against()));
            CHECK((start != "NO_" || summary.against()));
            MESSAGE(path.filename().string(), ": ", missionSideName(summary.side), " and ",
                    missionSideName(summary.otherSide), ", ", summary.title());
            (summary.against() ? against : together) += 1;
        }

        const std::string name = upper(path.stem().string());
        const bool known = upper(path.parent_path().filename().string()) == "HMASP" &&
                           (name == "MISSION4" || name == "MISSION5" || name == "POWERUP" || name == "WARMUP");

        CHECK(summary.sound() == !known);
        CHECK((summary.state == MissionSummary::State::RecordsLost) == known);
        damaged += known ? 1 : 0;
        untitled += summary.title().empty() ? 1 : 0;
        nobody += summary.sound() && summary.playerAircraft == 0 ? 1 : 0;
        ++missions;
    }

    CHECK((damaged == 0 || damaged == 4)); // a folder without the added missions has none

    size_t tracks = 0;
    uint32_t longest = 0;

    for (const std::filesystem::path& path : gameFiles(".TRK"))
    {
        INFO(path.string());

        const std::optional<std::vector<uint8_t>> bytes = readFile(path);

        REQUIRE(bytes.has_value());

        const MissionSummary summary = summariseMission(*bytes, MissionFileKind::Track);

        CHECK(summary.sound());
        CHECK(summary.trackSteps > 0);
        longest = summary.trackSteps > longest ? summary.trackSteps : longest;
        ++tracks;
    }

    MESSAGE(missions, " missions: ", damaged, " damaged, ", untitled, " without a title, ", nobody,
            " in which nobody is the player, for two ", together, " together and ", against, " against each other; ",
            tracks, " tracks, the longest ", longest / 16, " s");
}
