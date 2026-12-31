#include "sim/World.h"

#include "core/X86.h"
#include "sim/RemoteAircraft.h"

#include <utility>

namespace reborn::sim
{

using namespace core;

namespace
{
constexpr int32_t kCloudHeightLow = 64000;
constexpr int32_t kCloudHeightHigh = 0x1F400;
constexpr uint32_t kCloudSquare = 0xFFFFF;
} // namespace

bool usesDemoMap(const data::Mission& mission, data::MissionStart start)
{
    return start == data::MissionStart::Play && mission.readAs() == data::MissionVersion::FM10;
}

std::string_view loadErrorText(LoadError error)
{
    switch (error)
    {
    case LoadError::None:
        return "no error";
    case LoadError::NoDemoMap:
        return "an FM10 track needs MAP0.LBB, which cannot be read";
    case LoadError::WeaponType:
        return "a station holds a weapon type past the table";
    case LoadError::TooManyGroups:
        return "more flight groups than this program keeps";
    case LoadError::TooManyFailures:
        return "more failure records than this program keeps";
    case LoadError::TooManyGroundObjects:
        return "more ground objects, or more of their fire channels or weapon mounts, than this program keeps (or no "
               "room given for them)";
    case LoadError::TooManyTargetMarks:
        return "more target marks than this program keeps";
    case LoadError::UnknownCorrections:
        return "the track was recorded with corrections of the simulation that this program does not have";
    }

    return "unknown error";
}

World::World(const GameData& gameData, const SimRates& simRates) : game(gameData), rates(simRates)
{
    frameClock.setRates(rates);
    frameClock.setTables(game.tables.frameLevels, game.tables.fastTimeStep);

    DayColours dayColours{};

    for (size_t i = 0; i < data::kDayColours; ++i)
    {
        const data::Rgb& c = game.palette.colours[data::kDayColoursFirst + i];

        dayColours[3 * i] = c.r;
        dayColours[3 * i + 1] = c.g;
        dayColours[3 * i + 2] = c.b;
    }

    timeOfDay.setData(&game.timeOfDay, game.timeKeys.data(), &game.trig, dayColours);
    timeOfDay.start();
    airfields.reset(game.tables);
    clouds.seed(game.tables.cloudGenerator);

    // The atmosphere and the engines as FSIM.LBB holds them before any flight (the original keeps both from one flight
    // to the next; here every flight is a program's first).
    atmosphere = game.tables.atmosphere;
    player.engines.start(game.tables.flight);

    // The player's aircraft is made once, at the program's start, as an aircraft of type 0.
    const uint32_t kind = game.tables.aircraftTypes[0].kind;

    player.kind = kind;

    const data::ObjectKind& objectKind = game.kinds[kind & 0x1FF];

    player.flags = static_cast<uint32_t>(objectKind.flags) & ~uint32_t{data::kKindOwnBits};
    player.health = objectKind.health;
    player.pose.axes = fixed::identityAxes();

    // What the original's player's aircraft holds until a flight group places it (its trace when no group places
    // a player, sim.md "The player's aircraft"): no engine's step chosen, both engines spinning (FSIM.LBB's data), the
    // fine path's three axes' y 2.0 (its constructor), the decoys full (FSIM.LBB's data), the landing's phase 0.
    player.engines.state = {EngineState::None, EngineState::None};
    player.engines.spinning = {1, 1};

    for (fixed::Vector3i& axis : player.pathFine.axis)
    {
        axis = {0, fixed::kOne17, 0};
    }

    player.decoys.fill(PlayerDecoys::kFull);
    player.navigation.landingPhase = 0;
}

FlightGroup* World::newFlightGroup()
{
    return groupCount_ < groups_.size() ? &groups_[groupCount_++] : nullptr;
}

FailureEvent* World::newFailure()
{
    return failureCount_ < failures_.size() ? &failures_[failureCount_++] : nullptr;
}

AiAircraft* World::newAiAircraft()
{
    return aiStore != nullptr ? aiStore->newAircraft() : nullptr;
}

Trail* World::newTrail()
{
    if (trailStore != nullptr)
    {
        for (size_t i = 0; i < trailStore->trails.size(); ++i)
        {
            Trail& trail = trailStore->trails[i];
            const bool free =
                !trailStore->made[i] ||
                (trail.id == 0 && (trail.flags & kObjectAlive) == 0 && trail.holds == 0 && &trail != playerSmoke[0] &&
                 &trail != playerSmoke[1] && &trail != engineTrails[0] && &trail != engineTrails[1]);

            if (free)
            {
                trailStore->made[i] = true;
                return &trail;
            }
        }
    }

    ++trailsNotMade;

    return nullptr;
}

Effect* World::newEffect()
{
    if (effectStore != nullptr)
    {
        for (size_t i = 0; i < effectStore->effects.size(); ++i)
        {
            Effect& effect = effectStore->effects[i];

            if (!effectStore->made[i] || isFree(effect))
            {
                effectStore->made[i] = true;
                return &effect;
            }
        }
    }

    ++effectsNotMade;

    return nullptr;
}

bool World::isFree(const SimObject& object) const
{
    if (object.id != 0 || (object.flags & kObjectAlive) != 0 || object.holds != 0)
    {
        return false;
    }

    if (trailStore != nullptr)
    {
        for (size_t t = 0; t < trailStore->trails.size(); ++t)
        {
            const Trail& trail = trailStore->trails[t];

            if (trailStore->made[t] && trail.followed == &object && (trail.flags & kObjectAlive) != 0)
            {
                return false;
            }
        }
    }

    return true;
}

template <typename T, size_t kCount>
T* World::newWeapon(WeaponSlots<T, kCount> WeaponStore::* kindSlots)
{
    if (weaponStore != nullptr)
    {
        WeaponSlots<T, kCount>& slots = weaponStore->*kindSlots;

        for (size_t i = 0; i < kCount; ++i)
        {
            if (!slots.made[i] || isFree(slots.slots[i]))
            {
                slots.made[i] = true;
                return &slots.slots[i];
            }
        }
    }

    ++weaponsNotMade;

    return nullptr;
}

Shell* World::newShell()
{
    return newWeapon(&WeaponStore::shells);
}

DropBody* World::newDropBody()
{
    return newWeapon(&WeaponStore::dropBodies);
}

GuidedBody* World::newGuidedBody()
{
    return newWeapon(&WeaponStore::guidedBodies);
}

MountReload* World::newMountReload()
{
    for (MountReload& reload : groundStore->reloads)
    {
        if (!reload.going)
        {
            reload.going = true;
            return &reload;
        }
    }

    ++groundStore->reloadsNotMade;

    return nullptr;
}

TargetClaim* World::newTargetClaim()
{
    for (TargetClaim& claim : groundStore->claims)
    {
        if (!claim.going)
        {
            claim.going = true;
            return &claim;
        }
    }

    ++groundStore->claimsNotMade;

    return nullptr;
}

DestructionEvent* World::newDestruction()
{
    if (hitStore != nullptr)
    {
        for (DestructionEvent& event : hitStore->destructions)
        {
            if (event.object == nullptr)
            {
                return &event;
            }
        }
    }

    ++destructionsNotMade;

    return nullptr;
}

AircraftDestructionEvent* World::newAircraftDestruction()
{
    if (hitStore != nullptr)
    {
        for (AircraftDestructionEvent& event : hitStore->aircraftDestructions)
        {
            if (!event.going)
            {
                return &event;
            }
        }
    }

    ++destructionsNotMade;

    return nullptr;
}

SmokePlume* World::newPlume()
{
    if (hitStore != nullptr)
    {
        PlumeStore& store = hitStore->plumes;

        for (size_t i = 0; i < store.plumes.size(); ++i)
        {
            SmokePlume& plume = store.plumes[i];

            if (!store.made[i] || (plume.id == 0 && (plume.flags & kObjectAlive) == 0))
            {
                store.made[i] = true;
                return &plume;
            }
        }
    }

    ++plumesNotMade;

    return nullptr;
}

EjectionSeat* World::newSeat()
{
    if (hitStore != nullptr)
    {
        SeatStore& store = hitStore->seats;

        for (size_t i = 0; i < store.seats.size(); ++i)
        {
            EjectionSeat& seat = store.seats[i];

            if (!store.made[i] || (seat.id == 0 && (seat.flags & kObjectAlive) == 0 && seat.holds == 0))
            {
                store.made[i] = true;
                return &seat;
            }
        }
    }

    ++seatsNotMade;

    return nullptr;
}

RemoteAircraft* World::newRemoteAircraft()
{
    if (remoteStore != nullptr)
    {
        for (size_t i = 0; i < remoteStore->aircraft.size(); ++i)
        {
            RemoteAircraft& aircraft = remoteStore->aircraft[i];

            if (!remoteStore->made[i] || isFree(aircraft))
            {
                remoteStore->made[i] = true;
                aircraft.begin();

                return &aircraft;
            }
        }
    }

    ++remoteAircraftNotMade;

    return nullptr;
}

void World::keepMapHit(const MapHit& hit)
{
    if (hitStore == nullptr || hitStore->mapHitCount == hitStore->mapHits.size())
    {
        ++hitsNotKept;
        return;
    }

    hitStore->mapHits[hitStore->mapHitCount++] = hit;
}

void World::keepCrater(const Crater& crater)
{
    if (hitStore == nullptr || hitStore->craterCount == hitStore->craters.size())
    {
        ++hitsNotKept;
        return;
    }

    hitStore->craters[hitStore->craterCount++] = crater;
}

const AiAircraft* World::asAiAircraft(const SimObject* object) const
{
    return aiStore != nullptr ? aiStore->find(object) : nullptr;
}

AiAircraft* World::asAiAircraft(const SimObject* object)
{
    // The store is the world's own (an AI aircraft found in it can be changed).
    return const_cast<AiAircraft*>(std::as_const(*this).asAiAircraft(object));
}

GroundObject* World::newGroundObject()
{
    return groundStore != nullptr ? groundStore->newObject() : nullptr;
}

bool World::newUnitChannels(size_t count, uint16_t& first)
{
    return groundStore != nullptr && groundStore->newChannels(count, first);
}

bool World::newUnitMounts(size_t count, uint16_t& first)
{
    return groundStore != nullptr && groundStore->newMounts(count, first);
}

void World::setClock(uint32_t steps)
{
    clock = frameClock.set(steps);
}

void World::applyHeader(const data::MissionHeadRecord& missionHead)
{
    head = missionHead;
    setClock(head.clock);
    random.seed(head.stamp);
    lenientLanding = head.options & data::kOptionLenientTouchdown;
    viewKeysAllowed = (head.options & data::kOptionNoViewKeys) == 0 ? uint16_t{1} : uint16_t{0};
    flyOnAllowed = (head.options & data::kOptionFlyOn) != 0 ? uint16_t{1} : uint16_t{0};
    playerSide = head.playerSide;
    bareKindFlag = head.bareKindFlag == 1;

    const uint8_t level = head.damageLevel >= 3 ? uint8_t{3} : head.damageLevel;

    for (size_t i = 0; i < kSystems; ++i)
    {
        systemStrengths[i] = static_cast<int16_t>((i < 13 ? 10 : 30) << level);
    }

    player.health = 0x50 << level;
}

void World::createCloudLayer(uint32_t seed)
{
    if (cloudLayer || atmosphere.clouds != 1)
    {
        return;
    }

    int32_t height = kCloudHeightLow;

    if (atmosphere.cloudHeight >= kCloudHeightLow)
    {
        height = atmosphere.cloudHeight;

        if (height > kCloudHeightHigh - 1)
        {
            height = kCloudHeightHigh;
        }
    }

    atmosphere.cloudHeight = height;
    cloudLayer = true;
    clouds.seed(seed);

    for (Cloud& cloud : cloudObjects)
    {
        cloud.kind = game.tables.cloudKinds[clouds.next() & 7];
        cloud.position.y = height;
        cloud.position.x = static_cast<int32_t>(clouds.next() & kCloudSquare);
        cloud.position.z = static_cast<int32_t>(clouds.next() & kCloudSquare);
    }
}

void World::takeStores(const LoadOptions& options)
{
    ownObjectDetail = options.objectDetail >= 0 ? options.objectDetail & 3 : data::kGameObjectDetail;
    objectDetail = ownObjectDetail >= 0 ? ownObjectDetail : game.objectDetail;

    if (options.network != nullptr && options.network->on())
    {
        // The others see the player's aircraft by the callsign.
        std::array<char, data::kCallsignSize> name{};
        size_t length = 0;

        while (length + 1 < name.size() && game.callsign[length] != 0)
        {
            name[length] = static_cast<char>(game.callsign[length]);
            ++length;
        }

        player.setName({name.data(), length});
    }

    frameClock.predict = predictOn;

    if (options.ground != nullptr)
    {
        ground = options.ground;
    }

    groundStore = options.groundStore;

    if (groundStore != nullptr)
    {
        groundStore->reset(options.mapFiles, &game.kinds, objectDetail);
    }

    aiStore = options.aiStore;

    if (aiStore != nullptr)
    {
        aiStore->reset();
    }

    trailStore = options.trailStore;

    if (trailStore != nullptr)
    {
        trailStore->reset();
    }

    effectStore = options.effectStore;

    if (effectStore != nullptr)
    {
        effectStore->reset();
    }

    weaponStore = options.weaponStore;

    if (weaponStore != nullptr)
    {
        weaponStore->reset();
    }

    wentOff = {};
    hitStore = options.hitStore;

    if (hitStore != nullptr)
    {
        hitStore->reset();
    }

    playerSmoke = {};
    engineTrails = {};
    network = options.network;
    remoteStore = options.remoteStore;

    if (remoteStore != nullptr)
    {
        remoteStore->reset();
    }

    objects.setNetwork(network);
    messages.setNetwork(network);

    if (network != nullptr)
    {
        objects.setOwnIds(static_cast<uint16_t>(network->ownPlayer() << 12));
    }

    sendStatesNow = false;
    otherPlayerFound = false;
}

LoadResult World::load(const data::Mission& mission, const LoadOptions& options)
{
    LoadResult result;

    playing = options.start == data::MissionStart::Play;
    corrections = playing ? data::Corrections{} : options.corrections;
    version = mission.readAs();

    data::MissionHeadRecord missionHead = mission.head();

    // The files below FM15 have no split: the part is 0 there (the pictures predict between the steps).
    forcedSplit = version == data::MissionVersion::FM15 ? options.split : int8_t{0};
    split = forcedSplit > 0 ? static_cast<uint8_t>(forcedSplit % rates.flightModelSubSteps) : uint8_t{0};

    if (!playing)
    {
        missionHead.stamp = options.seed;
    }
    else
    {
        if (version == data::MissionVersion::FM10)
        {
            // An FM10 track: its map library MAP0.LBB replaces the first one.
            if (!game.demoMapLibrary.isOpen())
            {
                result.error = LoadError::NoDemoMap;
                return result;
            }

            demoMap = true;
        }

        if (version < data::MissionVersion::FM15)
        {
            airfields.useOlderAirfield(game.tables);
            predictOn = true;
            forcedSplit = 0;
            split = 0;
        }
    }

    takeStores(options);
    applyHeader(missionHead);
    beginDebriefing(options, missionHead, mission.title());

    data::MissionRecordCursor cursor = mission.records();
    data::MissionRecord record;

    while (cursor.next(record))
    {
        switch (static_cast<data::MissionRecordType>(record.type))
        {
        case data::MissionRecordType::FlightGroup:
        {
            FlightGroup* group = newFlightGroup();

            if (group == nullptr)
            {
                result.error = LoadError::TooManyGroups;
                return result;
            }

            group->read(*this, record.flightGroup());
            ++result.flightGroups;

            if (fatal)
            {
                result.error = LoadError::WeaponType;
                return result;
            }

            break;
        }

        case data::MissionRecordType::Unit:
        {
            const size_t before = groundObjectCount();

            if (!readUnitRecord(*this, record.as<data::UnitRecord>()))
            {
                result.error = LoadError::TooManyGroundObjects;
                return result;
            }

            ++result.units;
            result.groundObjects += static_cast<uint32_t>(groundObjectCount() - before);

            break;
        }

        case data::MissionRecordType::Failure:
        {
            FailureEvent* failure = newFailure();

            if (failure == nullptr)
            {
                result.error = LoadError::TooManyFailures;
                return result;
            }

            failure->read(*this, record.as<data::FailureRecord>());
            ++result.failures;

            break;
        }

        case data::MissionRecordType::Weather:
        {
            const bool hadLayer = cloudLayer;

            atmosphere = record.as<data::WeatherRecord>();
            missionAtmosphere = atmosphere;
            hasAtmosphere = true;
            createCloudLayer(head.stamp);
            result.cloudLayers += !hadLayer && cloudLayer ? 1u : 0u;

            break;
        }

        case data::MissionRecordType::TargetMark:
        {
            // Read, kept, and run when the mission's objects are in place.
            if (groundStore == nullptr)
            {
                result.error = LoadError::TooManyGroundObjects;
                return result;
            }

            if (markCount_ == marks_.size())
            {
                result.error = LoadError::TooManyTargetMarks;
                return result;
            }

            TargetMark& mark = marks_[markCount_++];

            mark.record = record.as<data::TargetMarkRecord>();
            events.schedule(mark, TargetMark::kDelay, clock);
            ++result.targetMarks;

            break;
        }

        case data::MissionRecordType::MapHit:
        {
            // Applied as it is read, and kept (the original writes the list back into a flight saved as a mission).
            const data::MapHitRecord hit = record.as<data::MapHitRecord>();

            if (groundStore == nullptr)
            {
                result.error = LoadError::TooManyGroundObjects;
                return result;
            }

            groundStore->cells.applyHit({hit.x, hit.y, hit.z}, hit.damage, hit.radius);
            keepMapHit({{hit.x, hit.y, hit.z}, hit.damage, hit.radius, hit.clock});
            ++result.mapHits;

            break;
        }

        case data::MissionRecordType::Crater:
        {
            // Placed as it is read, on the ground, and kept.
            const data::CraterRecord crater = record.as<data::CraterRecord>();

            if (groundStore == nullptr)
            {
                result.error = LoadError::TooManyGroundObjects;
                return result;
            }

            const int32_t height = ground != nullptr ? ground->height(crater.z, crater.x).height : 0;

            groundStore->cells.addObject(crater.kind, {crater.x, crater.y, crater.z}, crater.heading, height);
            keepCrater({crater.kind, {crater.x, crater.y, crater.z}, crater.heading, crater.clock});
            ++result.craters;

            break;
        }

        case data::MissionRecordType::Callsign:
            // Whoever recorded the track; in a network game's the others called the player so.
            if (network != nullptr && network->plays())
            {
                player.setName(record.callsign());
            }

            ++result.otherRecords;
            break;

        default:
            // (A track flown as a mission has the flight's corrections, not its own.)
            if (playing && record.type == data::kCorrectionsRecord && !readCorrectionsRecord(record))
            {
                result.error = LoadError::UnknownCorrections;
                return result;
            }

            break;
        }
    }

    if (playing && options.track != nullptr)
    {
        track.begin(*options.track, clock);
    }

    startPictures();

    return result;
}

bool World::readCorrectionsRecord(const data::MissionRecord& record)
{
    if (record.body.size() != sizeof(uint32_t))
    {
        return false;
    }

    corrections = {};

    for (size_t i = 0; i < sizeof(uint32_t); ++i)
    {
        corrections.bits |= uint32_t{record.body[i]} << (8 * i);
    }

    return (corrections.bits & ~data::kAllCorrections.bits) == 0;
}

LoadResult World::loadJoined(const JoinedMission& mission, const LoadOptions& options)
{
    LoadResult result;

    playing = false;
    corrections = options.corrections;
    version = data::MissionVersion::FM15;
    forcedSplit = options.split;
    split = forcedSplit > 0 ? static_cast<uint8_t>(forcedSplit % rates.flightModelSubSteps) : uint8_t{0};
    takeStores(options);
    applyHeader(mission.head);
    beginDebriefing(options, mission.head, mission.title);

    if (mission.weather != nullptr)
    {
        atmosphere = *mission.weather;
        missionAtmosphere = atmosphere;
        hasAtmosphere = true;
        createCloudLayer(head.stamp);
        result.cloudLayers = cloudLayer ? 1u : 0u;
    }

    FlightGroup* const group = newFlightGroup();

    group->read(*this, mission.group);
    result.flightGroups = 1;

    if (fatal)
    {
        result.error = LoadError::WeaponType;
        return result;
    }

    startPictures();

    return result;
}

void World::beginDebriefing(const LoadOptions& options, const data::MissionHeadRecord& missionHead,
                            std::string_view title)
{
    debriefing = options.debriefing;

    if (debriefing != nullptr)
    {
        debriefing->begin(*this, missionHead, title);
    }

    objects.setDebriefing(debriefing);
}

void World::startPictures()
{
    // The flight's start runs at the normal speed (its pace and the drawn poses' prediction look at it), and its first
    // picture places the sun before it is drawn: the time of day's first refresh.
    frameClock.resume();
    timeOfDay.start();
    endPicture();
}

void World::beginFrame()
{
    // (The players of a network game share the time: no jump there.)
    if (objects.first() != nullptr || networkRunning())
    {
        return;
    }

    if (!events.missionPending())
    {
        flightEnd = kFlightMissionDone;
        return;
    }

    const uint32_t due = x86::sub(events.firstDue(), 1u);

    if (clock < due)
    {
        setClock(due);
        clock = due;
    }
}

void World::handleKey(uint8_t key)
{
    sim::handleKey(*this, key);
}

bool World::endFrame()
{
    if (flightEnd == kFlightQuit || flightEnd == kFlightOtherQuit || flightEnd == kFlightTrackEnded)
    {
        return true;
    }

    flightEnd = kFlightOn;

    return false;
}

bool KeyQueue::push(uint8_t key)
{
    slots_[write_] = key;

    const size_t next = (write_ + 1) % kSlots;

    if (next == read_)
    {
        return false;
    }

    write_ = next;

    return true;
}

uint8_t KeyQueue::pop()
{
    if (read_ == write_)
    {
        return 0;
    }

    const uint8_t key = slots_[read_];

    read_ = (read_ + 1) % kSlots;

    return key;
}

void World::catchUpSubSteps()
{
    // The step the time reached: the sub-steps its part has grown by since its steps ran.
    const int32_t subSteps = rates.flightModelSubSteps;

    if (split != 0 && fmStepsDue != 0 && subSteps - split < fmStepsDue)
    {
        fmStepsLeft = static_cast<int16_t>(fmStepsDue + split - subSteps);
        fmStepsDue = static_cast<int16_t>(subSteps - split);

        if (version > data::MissionVersion::FM12)
        {
            flightModelSteps(fmStepsLeft);
        }
    }
}

FrameEnd World::runFrame(int64_t advanceMs, FrameListener* listener)
{
    beginFrame();
    return runSteps(advanceMs, listener);
}

FrameEnd World::runSteps(int64_t advanceMs, FrameListener* listener)
{
    frameClock.advance(advanceMs);

    // The part the steps use: the clock's, or the one forced (the references); always 0 below FM15.
    if (!predictOn)
    {
        split = forcedSplit >= 0 ? static_cast<uint8_t>(forcedSplit % rates.flightModelSubSteps)
                                 : static_cast<uint8_t>(frameClock.part);
    }

    const uint32_t target = frameClock.steps;

    for (;;)
    {
        readKeys();

        if (target < clock)
        {
            break;
        }

        if (target == clock)
        {
            catchUpSubSteps();
            break;
        }

        if (!step())
        {
            return FrameEnd::FlightEnded;
        }

        if (listener != nullptr && !listener->afterStep(*this))
        {
            return FrameEnd::Stopped;
        }
    }

    predictDrawnPoses();

    if (networkRunning())
    {
        network->frameEnds();
    }

    return endFrame() ? FrameEnd::FlightEnded : FrameEnd::Going;
}

void World::readKeys()
{
    for (uint8_t key = keyQueue.pop(); key != 0; key = keyQueue.pop())
    {
        if (track.playing() && isTrackViewKey(key))
        {
            trackViewKeysDropped = true;
        }

        // A track being written takes every key before it is handled but three pressed (their let go are taken): S
        // (the pause) without the view modifiers, A (the time accelerated) and T (the trims cleared) with them
        // (mission.md "Writing a track").
        if (recorder != nullptr && !track.playing() &&
            ((keys.modifiers & kModCommand) != 0 ? key != kKeyA && key != kKeyT : key != kKeyS))
        {
            recorder->key(key);
        }

        handleKey(key);
    }
}

void World::predictDrawnPoses()
{
    const int32_t ahead = drawnPrediction ? frameClock.predictAheadMs : 0;
    const bool running = frameClock.speed != 0;

    for (SimObject* object = objects.first(); object != nullptr; object = object->next())
    {
        if ((object->flags & kObjectFlightModel) != 0)
        {
            object->predictDrawn(ahead, running);
        }
    }
}

bool World::endPicture()
{
    return timeOfDay.pictureEnd(frameClock.steps);
}

void World::flightModelSteps(int16_t& count)
{
    while (count != 0)
    {
        for (SimObject* object = objects.first(); object != nullptr; object = object->next())
        {
            if ((object->flags & kObjectFlightModel) != 0)
            {
                object->flightModelStep(*this);
            }
        }

        count = static_cast<int16_t>(count - 1);
    }
}

bool World::step()
{
    if (track.playing())
    {
        if (!track.readRecords(*this))
        {
            return false;
        }

        input.setRecorded(track.controls());
        input.lookAzimuth = track.lookAzimuth();
        input.lookElevation = track.lookElevation();
    }
    else if (player.health > 0 && (player.cockpit & kCockpitEjected) == 0)
    {
        input.updateTrims();
    }

    if (recorder != nullptr)
    {
        recorder->controls({static_cast<int16_t>(input.keys), static_cast<int16_t>(input.buttons), input.pitch,
                            input.roll, input.rudder, input.throttle},
                           input.lookAzimuth, input.lookElevation);
    }

    if (networkRunning())
    {
        network->stepBegins();
    }

    events.runDue(*this);

    if (version > data::MissionVersion::FM12)
    {
        flightModelSteps(fmStepsDue);
    }

    SimObject* const firstBefore = objects.first();

    for (SimObject* object = firstBefore; object != nullptr; object = object->next())
    {
        if ((object->flags & kObjectSteps) == 0)
        {
            continue;
        }

        const StepResult result = object->step(*this);

        if (result == StepResult::Finished)
        {
            ++finishedCount;
            object->flags &= ~uint32_t{kObjectAlive};
        }
        else if (result == StepResult::FlightOver)
        {
            if (flightEnd == kFlightRouteReset)
            {
                player.waypoint = 0;
                flightEnd = kFlightOn;

                continue;
            }

            if (flightEnd == kFlightOn)
            {
                flightEnd = kFlightCrashed;
            }

            if (flightEnd == kFlightCollided || flightEnd == kFlightCrashed || flightEnd == kFlightMidAir ||
                flightEnd == kFlightEnd9)
            {
                ++finishedCount;
                object->flags &= ~uint32_t{kObjectAlive};
            }
        }
    }

    // The objects the steps made (at the list's head) step too; only their "finished" counts.
    for (SimObject* object = objects.first(); object != firstBefore; object = object->next())
    {
        if ((object->flags & kObjectSteps) != 0 && object->step(*this) == StepResult::Finished)
        {
            ++finishedCount;
            object->flags &= ~uint32_t{kObjectAlive};
        }
    }

    if (finishedCount != 0)
    {
        for (SimObject* object = objects.first(); object != nullptr;)
        {
            SimObject* const next = object->next();

            if ((object->flags & kObjectAlive) == 0)
            {
                objects.remove(*object);
            }

            object = next;
        }

        finishedCount = 0;
    }

    while (!messages.empty())
    {
        const Message message = messages.take();

        if (message.to == MessageQueue::kEveryObject)
        {
            for (SimObject* object = objects.first(); object != nullptr; object = object->next())
            {
                object->receive(*this, message);
            }
        }
        else if (SimObject* object = objects.find(message.to); object != nullptr)
        {
            object->receive(*this, message);
        }
    }

    if (version < data::MissionVersion::FM15)
    {
        for (SimObject* object = objects.first(); object != nullptr; object = object->next())
        {
            if ((object->flags & kObjectFlightModel) != 0)
            {
                object->oldStep(*this);
            }
        }
    }

    const int16_t subSteps = rates.flightModelSubSteps;

    fmStepsLeft = static_cast<int16_t>(fmStepsLeft + subSteps);
    clock = x86::add(clock, 1u);

    if (recorder != nullptr)
    {
        recorder->stepEnd();
    }

    fmStepsDue = static_cast<int16_t>(subSteps - split);
    fmStepsLeft = static_cast<int16_t>(fmStepsLeft - fmStepsDue);

    if (version > data::MissionVersion::FM12)
    {
        flightModelSteps(fmStepsLeft);
    }

    return true;
}

StepResult SimObject::step(World&)
{
    return StepResult::Going;
}

void SimObject::oldStep(World&) {}

void SimObject::flightModelStep(World&) {}

void SimObject::receive(World&, const Message&) {}

core::fixed::Vector3i predictedShift(const core::fixed::Vector3s& velocity, int32_t aheadMs)
{
    // velocity * ms * 16 / 1000, the product in 32 bits (the original's ms is a 16-bit value).
    const int32_t ms = static_cast<int16_t>(aheadMs);
    const auto shift = [ms](int16_t v)
    { return core::x86::idiv(int64_t{core::x86::shl(core::x86::mul(int32_t{v}, ms), 4)}, int32_t{1000}).quotient; };

    return {shift(velocity.x), shift(velocity.y), shift(velocity.z)};
}

void SimObject::predictDrawn(int32_t aheadMs, bool running)
{
    drawn = pose;

    if (running)
    {
        drawn.position = core::fixed::add(drawn.position, predictedShift(velocity, aheadMs));
    }
}

} // namespace reborn::sim
