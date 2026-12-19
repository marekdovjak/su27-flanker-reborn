// The world of one flight: the clock, the generators, the object list, the events, the airfields, the player's
// aircraft; a mission loaded into it and its 1/16 s step in the original's order (.claude/docs/sim.md).
#pragma once

#include "core/Random.h"
#include "data/Mission.h"
#include "sim/Airfields.h"
#include "sim/Events.h"
#include "sim/FlightGroup.h"
#include "sim/GameData.h"
#include "sim/Ground.h"
#include "sim/Input.h"
#include "sim/Keys.h"
#include "sim/ObjectList.h"
#include "sim/PlayerAircraft.h"
#include "sim/TrackPlayer.h"

#include <array>
#include <string_view>

namespace reborn::sim
{

// Why the flight ends (World::flightEnd), the original's codes; 0 while it goes on. Only kFlightQuit and
// kFlightTrackEnded end it: the others are cleared at the frame's end (World::endFrame) and the flight goes on.
enum FlightEndCode : int32_t
{
    kFlightOn = 0,
    kFlightCrashed = 2,
    kFlightCollided = 3,
    kFlightEjected = 4,
    kFlightRouteReset = 5,
    kFlightMidAir = 6,
    kFlightQuit = 7,        // Escape, Ctrl+Q: the end dialog
    kFlightMissionDone = 8, // no object left and nothing of the mission to come
    kFlightEnd9 = 9,
    kFlightTrackEnded = 11, // a track played reached its end
};

// How a mission is flown.
struct LoadOptions
{
    data::MissionStart start = data::MissionStart::Play;
    uint32_t seed = 0; // a mission flown: the stamp the original takes from the system's time
    uint8_t split = 0; // FM15: the 1/128 s part of every step, 0..7 (`forced N`)
    // A track played: its step records (TrackSteps::open on the mission's file from Mission::stepsOffset()). The
    // bytes must live while the world is used. Without them the flight has no records (the keys and controls are the
    // pilot's: handleKey and the keyboard's controls).
    const data::TrackSteps* track = nullptr;
};

enum class LoadError : uint8_t
{
    None,
    NoDemoMap,       // an FM10 track and no MAP0.LBB (the original's fatal error 3)
    WeaponType,      // a station's weapon type past the table (fatal error 6)
    TooManyGroups,   // more flight groups than this code keeps
    TooManyFailures, // more failure records than this code keeps
};

std::string_view loadErrorText(LoadError error);

// What the load made and what it did not make yet (the AI and the ground come with M6).
struct LoadResult
{
    LoadError error = LoadError::None;
    uint32_t flightGroups = 0;
    uint32_t units = 0; // ground and sea units and static objects: read, not made yet
    uint32_t failures = 0;
    uint32_t otherRecords = 0; // target marks, map hits, craters, callsigns: read, not applied yet
    uint32_t cloudLayers = 0;
};

class World
{
public:
    static constexpr size_t kMaxFlightGroups = 256;
    static constexpr size_t kMaxFailures = 64;
    static constexpr size_t kClouds = 7;
    static constexpr size_t kSystems = 15;

    explicit World(const GameData& gameData);
    World(const World&) = delete;
    World& operator=(const World&) = delete;

    // The mission into the world, as the original's mission read does: the version and the map, the head applied, the
    // records read (the flight groups scheduled, the player's made when its time has come). The mission's bytes must
    // live while the world is used.
    LoadResult load(const data::Mission& mission, const LoadOptions& options);

    // The main loop's part before its steps: with no object left the clock jumps to the step before the mission's
    // next event, or kFlightMissionDone when nothing of the mission is to come (the steps run all the same).
    void beginFrame();
    // A key of the frame (the pilot's, or a script's) through the key handler, before the frame's steps.
    void handleKey(uint8_t key);
    // One 1/16 s step in the original's order: a track's records and its controls (else the pilot's controls read),
    // the events due, the 128 Hz steps before the objects (FM15), the objects' steps, those of the objects they made,
    // the finished removed, the messages delivered, the older modes' step, the clock, the 128 Hz steps after. False
    // when the track played ended in its records: then nothing else of the step runs (kFlightTrackEnded).
    bool step();
    // The main loop's part after its steps: the flight ends with kFlightQuit (the end dialog) or kFlightTrackEnded;
    // any other code is cleared and the flight goes on. True when it ends.
    bool endFrame();

    // The clock set to the time the original's Clock::set leaves: through milliseconds and back, a whole number of
    // 1/8 s (the mission head's clock).
    void setClock(uint32_t steps);

    // The game's data.
    const GameData& game;

    // The flight.
    data::MissionVersion version = data::MissionVersion::FM15;
    bool playing = false;   // a track played
    bool demoMap = false;   // MAP0.LBB in the map's slot (FM10 tracks)
    bool predictOn = false; // the files below FM15: the pictures predict between the steps
    uint32_t clock = 0;
    uint8_t split = 0;
    int16_t fmStepsDue = 0;
    int16_t fmStepsLeft = 0;
    core::random::SimRandom random;
    core::random::CloudRandom clouds;
    int32_t flightEnd = kFlightOn;

    data::MissionHeadRecord head{};
    uint16_t lenientLanding = 0;
    uint16_t viewKeysAllowed = 0;
    uint16_t flyOnAllowed = 0;
    uint8_t playerSide = 0;
    bool bareKindFlag = false;
    std::array<int16_t, kSystems> systemStrengths{};
    int32_t aircraftToCome = 0;
    uint8_t groupNumber = 0;
    bool playerPlaced = false;

    // The weather.
    bool hasAtmosphere = false;
    data::WeatherRecord atmosphere{};
    data::WeatherRecord missionAtmosphere{};
    struct Cloud
    {
        uint32_t kind = 0;
        core::fixed::Vector3i position{};
    };
    bool cloudLayer = false;
    std::array<Cloud, kClouds> cloudObjects{};

    // The ground under the world (the map's blocks); none: the ground is 0 everywhere. The caller's, set after the
    // load (its map is MAP0.LBB when demoMap, else MAP.LBB).
    Ground* ground = nullptr;

    ObjectList objects;
    MessageQueue messages;
    EventList events;
    Airfields airfields;
    PlayerAircraft player;
    PlayerInput input;
    KeyState keys;
    TrackPlayer track;

    // What the load and the steps could not do yet (this code's, not the original's).
    uint32_t aiAircraftNotMade = 0;
    uint32_t finishedCount = 0;
    bool fatal = false; // a fault the original ends the program with (a weapon type past the table)

    // Called by the flight groups.
    FlightGroup* newFlightGroup();
    FailureEvent* newFailure();

private:
    void applyHeader(const data::MissionHeadRecord& missionHead);
    void readUnit(const data::UnitRecord& unit);
    void createCloudLayer(uint32_t seed);
    void flightModelSteps(int16_t& count);

    std::array<FlightGroup, kMaxFlightGroups> groups_{};
    size_t groupCount_ = 0;
    std::array<FailureEvent, kMaxFailures> failures_{};
    size_t failureCount_ = 0;
};

} // namespace reborn::sim
