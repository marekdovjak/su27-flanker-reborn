// The world of one flight: the clock, the generators, the object list, the events, the airfields, the player's
// aircraft; a mission loaded into it and its 1/16 s step in the original's order (.claude/docs/sim.md).
#pragma once

#include "core/Random.h"
#include "data/Corrections.h"
#include "data/Mission.h"
#include "data/TrackWriter.h"
#include "sim/AiAircraft.h"
#include "sim/Airfields.h"
#include "sim/DebriefingLog.h"
#include "sim/Effect.h"
#include "sim/Events.h"
#include "sim/FlightGroup.h"
#include "sim/FrameClock.h"
#include "sim/GameData.h"
#include "sim/Ground.h"
#include "sim/GroundObjects.h"
#include "sim/Hits.h"
#include "sim/Input.h"
#include "sim/Keys.h"
#include "sim/MapCells.h"
#include "sim/NetworkGame.h"
#include "sim/ObjectList.h"
#include "sim/PlayerAircraft.h"
#include "sim/RadarScreenContacts.h"
#include "sim/Radio.h"
#include "sim/Rates.h"
#include "sim/SideContacts.h"
#include "sim/SoundRequests.h"
#include "sim/TimeOfDay.h"
#include "sim/TrackPlayer.h"
#include "sim/Trail.h"
#include "sim/Weapon.h"
#include "sim/WeaponStore.h"

#include <array>
#include <string_view>

namespace reborn::sim
{

class RemoteAircraft;
struct RemoteStore;

// Why the flight ends (World::flightEnd), the original's codes; 0 while it goes on. Only kFlightQuit,
// kFlightOtherQuit and kFlightTrackEnded end it: the others are cleared at the frame's end (World::endFrame) and the
// flight goes on.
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
    kFlightOtherQuit = 10,  // a network game's host has left it, or the connection is lost
    kFlightTrackEnded = 11, // a track played reached its end
};

// How a mission is flown.
struct LoadOptions
{
    data::MissionStart start = data::MissionStart::Play;
    uint32_t seed = 0; // a mission flown: the stamp the original takes from the system's time
    // A mission flown: the original's bugs fixed (corrections.md). A track played has its own.
    data::Corrections corrections{};
    // The map's objects the simulation keeps, by their detail level: 0 to 3, or data::kGameObjectDetail for the
    // game's own (su27.ini, as the original; what every comparison with it flies with). The caller gives a track
    // played its own (data::recordedObjectDetail).
    int32_t objectDetail = data::kGameObjectDetail;
    // FM15: the flight-model sub-steps every step runs after its objects, 0 .. the sub-steps - 1 (`forced N`, as the
    // references are recorded); kSplitFromClock: the part of the time past the step, as the clock gives it.
    int8_t split = 0;
    static constexpr int8_t kSplitFromClock = -1;
    // A track played: its step records (TrackSteps::open on the mission's file from Mission::stepsOffset()). The
    // bytes must live while the world is used. Without them the flight has no records (the keys and controls are the
    // pilot's: handleKey and the keyboard's controls).
    const data::TrackSteps* track = nullptr;
    // The map's blocks the world's cells read (the library in the map's slot: usesDemoMap), and the ground under the
    // flight (craters are placed on it). None: every sub-block is absent, the ground 0 (World::ground may be set after
    // the load too).
    MapFiles* mapFiles = nullptr;
    Ground* ground = nullptr;
    // The ground objects' lists and the map's cells (reset by the load; the caller's, while the world is used). None:
    // a mission with ground objects, target marks, map hits or craters does not load (TooManyGroundObjects).
    GroundStore* groundStore = nullptr;
    // The AI aircraft's pool (reset by the load; the caller's, while the world is used). None: no AI aircraft is
    // made (each counted in World::aiAircraftNotMade).
    AiStore* aiStore = nullptr;
    // The trails' slots (reset by the load; the caller's, while the world is used). None: no trail is made (each
    // counted in World::trailsNotMade).
    TrailStore* trailStore = nullptr;
    // The effects' slots (reset by the load; the caller's, while the world is used). None: no effect is made (each
    // counted in World::effectsNotMade).
    EffectStore* effectStore = nullptr;
    // The weapons' slots (reset by the load; the caller's, while the world is used). None: no weapon is made (each
    // counted in World::weaponsNotMade).
    WeaponStore* weaponStore = nullptr;
    // What the hits keep (reset by the load; the caller's, while the world is used). None: no hit and no crater is
    // kept, no ground object is destroyed, no smoke plume and no ejection seat is made (each counted in
    // World::hitsNotKept, destructionsNotMade, plumesNotMade and seatsNotMade).
    HitStore* hitStore = nullptr;
    // What the flight keeps for its debriefing (begun by the load; the caller's, while the world is used). None:
    // nothing is kept.
    DebriefingLog* debriefing = nullptr;
    // A network game (sim/NetworkGame.h) and the other computers' aircraft (reset by the load; both the caller's, while
    // the world is used). None: the flight is alone.
    NetworkGame* network = nullptr;
    RemoteStore* remoteStore = nullptr;
};

// What a player who joins a network game loads (.claude/docs/network.md "Joining"): the host's head, title and weather,
// and the own flight group (its first pilot byte FlightGroup::kPilotPlayer); the rest comes from the host as states.
struct JoinedMission
{
    data::MissionHeadRecord head{};
    std::string_view title;
    const data::WeatherRecord* weather = nullptr; // null: the game's own
    data::MissionFlightGroup group{};
};

// The map in the map's slot for a mission read so: MAP0.LBB for an FM10 track played, else MAP.LBB.
bool usesDemoMap(const data::Mission& mission, data::MissionStart start);

enum class LoadError : uint8_t
{
    None,
    NoDemoMap,            // an FM10 track and no MAP0.LBB (the original's fatal error 3)
    WeaponType,           // a station's weapon type past the table (fatal error 6)
    TooManyGroups,        // more flight groups than this code keeps
    TooManyFailures,      // more failure records than this code keeps
    TooManyGroundObjects, // more ground objects, units' channels or mounts than this code keeps, or no ground store
    TooManyTargetMarks,   // more target marks than this code keeps
    UnknownCorrections,   // a track recorded with corrections that this program does not have
};

std::string_view loadErrorText(LoadError error);

// What the load made of the mission's records.
struct LoadResult
{
    LoadError error = LoadError::None;
    uint32_t flightGroups = 0;
    uint32_t units = 0;         // unit records read (ground and sea units, static objects, wrecks)
    uint32_t groundObjects = 0; // the ground objects and units made of them (a SAM site counts)
    uint32_t failures = 0;
    uint32_t targetMarks = 0;
    uint32_t mapHits = 0;
    uint32_t craters = 0;
    uint32_t otherRecords = 0; // callsigns: the player's name in a network game's recording, else only read
    uint32_t cloudLayers = 0;
};

// What runs between a frame's steps: told after each step (the trace's record, the script's keys of the next step into
// the key queue); false stops the frame and the flight there (a step limit).
class FrameListener
{
public:
    virtual bool afterStep(World& world) = 0;

protected:
    ~FrameListener() = default;
};

// How a frame ended.
enum class FrameEnd : uint8_t
{
    Going,       // the flight goes on
    FlightEnded, // the frame's end ended it (the quit's end dialog, a track's end)
    Stopped,     // the listener stopped it
};

// The original's key queue: the keys of the window between two pictures, read at the top of the frame's loop (a key
// pushed into a full queue is dropped; a key 0 reads as the queue's end).
class KeyQueue
{
public:
    static constexpr size_t kSlots = 64;

    bool push(uint8_t key); // false: the queue was full, the key dropped
    uint8_t pop();          // 0: empty

    bool empty() const
    {
        return read_ == write_;
    }

private:
    std::array<uint8_t, kSlots> slots_{};
    size_t read_ = 0;
    size_t write_ = 0;
};

class World
{
public:
    static constexpr size_t kMaxFlightGroups = 256;
    static constexpr size_t kMaxFailures = 64;
    static constexpr size_t kClouds = 7;
    static constexpr size_t kSystems = 15;
    static constexpr size_t kMaxTargetMarks = 256;

    explicit World(const GameData& gameData, const SimRates& simRates = {});
    World(const World&) = delete;
    World& operator=(const World&) = delete;

    // The mission into the world, as the original's mission read does: the version and the map, the head applied, the
    // records read (the flight groups scheduled, the player's made when its time has come). The mission's bytes must
    // live while the world is used.
    LoadResult load(const data::Mission& mission, const LoadOptions& options);
    // The same for a player who joins a network game, as of FM15 (the title and the group's bytes only during the
    // call).
    LoadResult loadJoined(const JoinedMission& mission, const LoadOptions& options);

    // A frame of the original's main loop, once a picture (.claude/docs/sim.md "The time loop"): the part before its
    // steps (beginFrame), the time on by the picture's advance (ms; the clock's input), then while the steps the time
    // reaches are not all run: the key queue read through the key handler, one step, the listener; at the step the time
    // reached, the flight-model sub-steps its part has grown by; then the frame's end (endFrame).
    FrameEnd runFrame(int64_t advanceMs, FrameListener* listener = nullptr);
    // runFrame after its beginFrame: for a caller that makes the advance after the frame's start (an empty world's jump
    // sets the time).
    FrameEnd runSteps(int64_t advanceMs, FrameListener* listener = nullptr);

    // The main loop's part before its steps: with no object left the clock jumps to the step before the mission's
    // next event, or kFlightMissionDone when nothing of the mission is to come (the steps run all the same).
    void beginFrame();
    // A key of the frame (the pilot's, or a script's) through the key handler, before the frame's steps.
    void handleKey(uint8_t key);
    // The key queue read through the key handler, as at the top of the frame's loop (a view key of the window while a
    // track plays drops the track's own).
    void readKeys();
    // One 1/16 s step in the original's order: a track's records and its controls (else the pilot's controls read),
    // the events due, the 128 Hz steps before the objects (FM15), the objects' steps, those of the objects they made,
    // the finished removed, the messages delivered, the older modes' step, the clock, the 128 Hz steps after. False
    // when the track played ended in its records: then nothing else of the step runs (kFlightTrackEnded).
    bool step();
    // The main loop's part after its steps: the flight ends with kFlightQuit (the end dialog) or kFlightTrackEnded;
    // any other code is cleared and the flight goes on. True when it ends.
    bool endFrame();
    // The drawn poses (the original's main loop after its steps): every object with kObjectFlightModel predicts its
    // drawn pose by the clock's prediction (0 from FM15 on, or with drawnPrediction off) while the flight runs.
    void predictDrawnPoses();
    // A picture's end (the original's per-picture part after the view's drawing): the time of day's countdown and its
    // refresh by the steps' time. True when the refresh changed the day's colours (the picture's palette is made
    // again then). The flight's first picture is the load's.
    bool endPicture();

    // The clock set to the time the original's Clock::set leaves: through milliseconds and back, a whole number of
    // 1/8 s (the mission head's clock).
    void setClock(uint32_t steps);

    // The game's data.
    const GameData& game;
    // The rates (the original's by default).
    const SimRates rates;
    // The original's bugs fixed in this flight (corrections.md), set by the load: none in the faithful game.
    data::Corrections corrections{};
    // The map's objects the flight keeps, 0 to 3, set by the load: the simulation's cells and every picture go by it.
    // `ownObjectDetail`: the same when the load named it, data::kGameObjectDetail when it is the game's own: what a
    // recording of the flight keeps (data::kObjectDetailRecord).
    int32_t objectDetail = 3;
    int32_t ownObjectDetail = data::kGameObjectDetail;

    // The flight.
    data::MissionVersion version = data::MissionVersion::FM15;
    bool playing = false;   // a track played
    bool demoMap = false;   // MAP0.LBB in the map's slot (FM10 tracks)
    bool predictOn = false; // the files below FM15: the pictures predict between the steps
    uint32_t clock = 0;
    uint8_t split = 0;      // the sub-steps the steps run after their objects: the clock's part, or forced
    int8_t forcedSplit = 0; // LoadOptions::split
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
    // The ground objects, their units' parts and the map's cells' objects as the simulation keeps them: the load's
    // LoadOptions::groundStore (none: no ground object).
    GroundStore* groundStore = nullptr;
    // The AI aircraft: the load's LoadOptions::aiStore (none: no AI aircraft).
    AiStore* aiStore = nullptr;
    // The trails: the load's LoadOptions::trailStore (none: no trail).
    TrailStore* trailStore = nullptr;
    // The effects: the load's LoadOptions::effectStore (none: no effect).
    EffectStore* effectStore = nullptr;
    // The weapons in the air: the load's LoadOptions::weaponStore (none: no weapon).
    WeaponStore* weaponStore = nullptr;
    WentOff wentOff; // the last weapon that went off (the tests': never read by the steps)
    // The debriefing's events: the load's LoadOptions::debriefing (none: not kept); written only.
    DebriefingLog* debriefing = nullptr;

    void debrief(int what, SimObject& object, uint16_t value = 0)
    {
        if (debriefing != nullptr)
        {
            debriefing->add(static_cast<uint16_t>(what), object, value);
        }
    }

    // What the hits keep: the load's LoadOptions::hitStore (none: nothing).
    HitStore* hitStore = nullptr;
    // The player's two smoke trails while the T key has them on (the first, the second); null when off or let go.
    std::array<Trail*, 2> playerSmoke{};
    // The trail of each of the player's engines on fire, from its failure to its burning out (one cut by the speed is
    // still the engine's: it gets no other).
    std::array<Trail*, 2> engineTrails{};
    // The network game: the load's LoadOptions::network and remoteStore (none: alone).
    NetworkGame* network = nullptr;
    RemoteStore* remoteStore = nullptr;

    bool networkOn() const
    {
        return network != nullptr && network->on();
    }

    bool networkRunning() const
    {
        return network != nullptr && network->running();
    }

    // The time is the players' together: no pause and no acceleration (whoever plays a recorded game may).
    bool timeShared() const
    {
        return networkRunning() && !network->plays();
    }

    bool sendStatesNow = false;    // the steps changed what the others must know at once; the network game clears it
    bool otherPlayerFound = false; // the mission's group of the other player has been read
    MessageQueue messages;
    EventList events;
    // The sides' contacts: a table per side, made as a unit or a flight group of the side is read.
    SideContactsTables contacts;
    Airfields airfields;
    PlayerAircraft player;
    // What the player's wingmen say (the picture shows it; ai.md "The player's orders, the radio and the tail gunner").
    WingmenRadio radio;
    PlayerInput input;
    // The flight's joystick (sim.md "The joystick"), set before the load: the player's placing chooses its reader by
    // it.
    JoystickSetup joystick;
    KeyState keys;
    KeyQueue keyQueue;
    SoundRequests sounds;  // what the steps ask of the sound: written only, never read by the steps
    FrameClock frameClock; // the time and the pictures' pacing: never read by the steps
    TrackPlayer track;
    // A track being written of the flight (a mission flown; FlightSetup::track): the keys read before each step, the
    // controls and look angles at its start, its end (mission.md "Writing a track"). None: not recorded.
    data::TrackStepWriter* recorder = nullptr;
    // The picture's part of the simulation's frame (sim.md "What the simulation reads from the picture").
    TimeOfDay timeOfDay;
    ViewKeys* viewKeys = nullptr; // the views' keys handed on (the scene's views); none: dropped
    // The cockpit's radar screen is drawn at this picture (the scene's choice): the ground radar's point is computed
    // then and only then (avionics.md "What the picture writes").
    bool radarScreenShown = false;
    // The cockpit has the original's rear-view mirrors (FlightSetup::mirrors, decided at the load): the cockpit's
    // pictures of their set, the mirrors drawn where they show (scene.md "The mirrors"); their drawing moves the AI
    // aircraft's parts in them on, as the view's does.
    bool mirrors = false;
    // The picture's: the sides' markings in one colour each in place of the flags (FlightSetup::sideColours).
    bool sideColours = false;
    // The views': F5 and F7 follow a missile of another side that flies at the player (a video's; not the original's).
    bool watchIncoming = false;
    // The contacts that screen shows: the radar's search step writes them, as the original's, and the picture that
    // draws them takes them again when their clock has run out (scene.md "The radar screen").
    RadarScreenContacts radarScreenContacts;
    // A view key of the window (the key queue) came while a track played: the track's own view keys are dropped.
    bool trackViewKeysDropped = false;
    // The cursor buttons do not turn the view (the original's flag: in ДВБ and ЗЕМЛЯ they move the radar's cursor).
    bool viewKeysBlocked = false;
    // The drawn poses predicted between the steps below FM15 (the original's; off: drawn where the simulation has
    // them, as the reference frames of AIR1 are recorded).
    bool drawnPrediction = true;

    // What the load and the steps could not do (this code's, not the original's): AI aircraft past AiStore's limit,
    // or without a store; the same of the trails.
    uint32_t aiAircraftNotMade = 0;
    uint32_t trailsNotMade = 0;  // trails past TrailStore's limit, or without a store
    uint32_t effectsNotMade = 0; // effects past EffectStore's limit, or without a store
    uint32_t weaponsNotMade = 0; // weapons past WeaponStore's limits, or without a store
    uint32_t hitsNotKept = 0;    // hits and craters past HitStore's limits, or without a store; the same below
    uint32_t destructionsNotMade = 0;
    uint32_t plumesNotMade = 0;
    uint32_t seatsNotMade = 0;
    uint32_t remoteAircraftNotMade = 0; // other computers' aircraft past RemoteStore's limit, or without a store
    uint32_t finishedCount = 0;
    bool fatal = false; // a fault the original ends the program with (a weapon type past the table)

    // Called by the flight groups.
    FlightGroup* newFlightGroup();
    FailureEvent* newFailure();
    // Called by the flight groups: a new AI aircraft of the AI store's (null when it is full or there is no store).
    AiAircraft* newAiAircraft();
    // A free slot of the trail store's (one whose trail has left the world and is not the player's smoke), null when
    // all are used or there is no store (counted in trailsNotMade).
    Trail* newTrail();
    // A free slot of the effect store's (one whose effect has left the world and that no trail in the world follows and
    // no counted reference holds),
    // null when all are used or there is no store (counted in effectsNotMade).
    Effect* newEffect();
    // A free slot of the weapon store's, by the same rule as an effect's; null when all are used or there is no store
    // (counted in weaponsNotMade).
    Shell* newShell();
    DropBody* newDropBody();
    GuidedBody* newGuidedBody();
    // Called by the hits and the ejections: a free slot of the hit store's for a destruction (one with no object), a
    // smoke plume or an ejection seat (one that has left the world), null when all are used or there is no store; a hit
    // or a crater kept as the newest (each counted when there is no room or no store).
    DestructionEvent* newDestruction();
    AircraftDestructionEvent* newAircraftDestruction();
    SmokePlume* newPlume();
    EjectionSeat* newSeat();
    // Called by the network game: a free slot of the remote store's, begun; null when all are used or there is no
    // store.
    RemoteAircraft* newRemoteAircraft();
    void keepMapHit(const MapHit& hit);
    void keepCrater(const Crater& crater);
    // The AI aircraft an object is, null for any other object.
    const AiAircraft* asAiAircraft(const SimObject* object) const;
    AiAircraft* asAiAircraft(const SimObject* object);
    // Called by the ground objects: a new one of the ground store's (null when its list is full or there is no
    // store); `count` channels or mounts in a row, the first's index (false when full). The rest: with a store only.
    GroundObject* newGroundObject();
    bool newUnitChannels(size_t count, uint16_t& first);
    bool newUnitMounts(size_t count, uint16_t& first);

    UnitChannel& unitChannel(size_t index)
    {
        return groundStore->channels[index];
    }

    const UnitChannel& unitChannel(size_t index) const
    {
        return groundStore->channels[index];
    }

    UnitMount& unitMount(size_t index)
    {
        return groundStore->mounts[index];
    }

    const UnitMount& unitMount(size_t index) const
    {
        return groundStore->mounts[index];
    }

    // The mount's place in that list; a free slot for a reload (null when all wait: counted in the store).
    size_t unitMountIndex(const UnitMount& mount) const
    {
        return static_cast<size_t>(&mount - groundStore->mounts.data());
    }

    MountReload* newMountReload();
    // A free slot for a claim's event (null when every one waits: counted in the store).
    TargetClaim* newTargetClaim();

    size_t groundObjectCount() const
    {
        return groundStore != nullptr ? groundStore->objectCount : 0;
    }

    GroundObject& groundObject(size_t index)
    {
        return groundStore->objects[index];
    }

private:
    // Whether an object made before may be made anew: out of the world, held by nothing and followed by no trail of
    // the world (the original's counted reference keeps an object while a trail follows it).
    bool isFree(const SimObject& object) const;
    template <typename T, size_t kCount>
    T* newWeapon(WeaponSlots<T, kCount> WeaponStore::* kindSlots);

    // The parts the two loads share: the caller's stores taken and reset, the debriefing begun, the first picture.
    void takeStores(const LoadOptions& options);
    // A track's own corrections; false for ones that this program does not have.
    bool readCorrectionsRecord(const data::MissionRecord& record);
    void beginDebriefing(const LoadOptions& options, const data::MissionHeadRecord& missionHead,
                         std::string_view title);
    void startPictures();
    void applyHeader(const data::MissionHeadRecord& missionHead);
    void createCloudLayer(uint32_t seed);
    void flightModelSteps(int16_t& count);
    void catchUpSubSteps();

    std::array<FlightGroup, kMaxFlightGroups> groups_{};
    size_t groupCount_ = 0;
    std::array<FailureEvent, kMaxFailures> failures_{};
    size_t failureCount_ = 0;
    std::array<TargetMark, kMaxTargetMarks> marks_{};
    size_t markCount_ = 0;
};

} // namespace reborn::sim
