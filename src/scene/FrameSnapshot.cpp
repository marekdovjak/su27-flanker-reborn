#include "scene/FrameSnapshot.h"

#include "sim/AiAircraft.h"
#include "sim/DropBody.h"
#include "sim/Effect.h"
#include "sim/EjectionSeat.h"
#include "sim/GroundObjects.h"
#include "sim/GuidedBody.h"
#include "sim/RemoteAircraft.h"
#include "sim/Shell.h"
#include "sim/SmokePlume.h"
#include "sim/Trail.h"
#include "sim/World.h"

namespace reborn::scene
{

namespace
{
namespace x86 = core::x86;

// The model's state word 0 (an aircraft's lamps): the bits its parts' visibility tests.
constexpr uint16_t kLampChute = 0x4;
constexpr uint16_t kLampIntact = 0x1;
constexpr uint16_t kLampMoving = 0x10;
constexpr uint16_t kLampDown = 0x102; // destroyed, or the pilot ejected
constexpr uint16_t kLampGun = 0x20;   // the gun fired since the last picture that drew the aircraft
// An AI aircraft's angle of attack shows (word 14) above this speed.
constexpr int32_t kAiAlphaSpeed = 0x5A;
// The afterburner's word: 4000 + 500 x its part's share of its travel.
constexpr int32_t kAfterburnerWordBase = 4000;
constexpr int32_t kAfterburnerWordRange = 500;
// The seat's heading of its way is kept in a full turn's 14 bits.
constexpr int32_t kSeatHeadingMask = 0x3FFF;

// A ground unit's antenna (Antenna_turn): it turns at most 0x100 a step since it last turned (at most 0x7F steps)
// towards where it looks; bit 0 tracking (on), off also clears the gun's firing bit 0x200.
constexpr uint16_t kAntennaTracking = 0x1;
constexpr uint16_t kAntennaGunFiring = 0x200;
constexpr uint16_t kAntennaMostSteps = 0x7F;
constexpr int32_t kAntennaTurn = 0x100;
constexpr int16_t kAntennaSearchPitch = 0x1C7; // where an antenna without a target looks: heading 0, this pitch

// The part's travel as a share of its whole (<< 14).
int16_t travelShare(const sim::Switches& switches, const data::SimTables& tables, size_t part)
{
    const int32_t whole = tables.switchTravel[part];
    const auto q = x86::idiv(int64_t{x86::shl(int32_t{switches.travel[part]}, 14)}, whole);

    return static_cast<int16_t>(q.quotient);
}

// Aircraft_drawState: word 0 the chute's lamp, words 4, 5, 6 and 9 the parts 0, 1, 2 and 6 as shares of their travel,
// word 12 its number + 0x68, words 10 and 11 its side's kinds, from word 18 the stores' pylons of stations 1 on.
void aircraftWords(const sim::World& world, const sim::Aircraft& aircraft, const sim::Switches& switches,
                   std::array<int16_t, kModelStateWords>& states)
{
    const data::SimTables& tables = world.game.tables;

    states = {};
    states[0] = static_cast<int16_t>((switches.on & sim::Switches::kChute) != 0 ? kLampChute : 0);
    states[4] = travelShare(switches, tables, 0);
    states[5] = travelShare(switches, tables, 1);
    states[6] = travelShare(switches, tables, 2);
    states[9] = travelShare(switches, tables, 6);
    states[12] = static_cast<int16_t>(aircraft.number + 0x68);

    const size_t side = aircraft.side < 8 ? aircraft.side : 0;

    states[10] = tables.sideKinds[0][side];
    states[11] = tables.sideKinds[1][side];

    const int16_t stations = aircraft.typeIndex < tables.aircraftTypes.size()
                                 ? tables.aircraftTypes[aircraft.typeIndex].stationCount
                                 : int16_t{0};

    for (int32_t n = 1; n < stations && n < static_cast<int32_t>(aircraft.stations.station.size()) &&
                        static_cast<size_t>(17 + n) < states.size();
         ++n)
    {
        const int32_t weapon = aircraft.stations.station[static_cast<size_t>(n)].weapon;
        const bool known = weapon >= 0 && static_cast<size_t>(weapon) < tables.weaponTypes.size() &&
                           tables.weaponTypes[static_cast<size_t>(weapon)].present;

        states[static_cast<size_t>(17 + n)] =
            known ? static_cast<int16_t>(tables.weaponTypes[static_cast<size_t>(weapon)].pylonKind) : int16_t{0};
    }
}

// |a| of a 16-bit difference as the original computes it (in 32 bits, then cut to 16).
int32_t abs16(uint16_t a)
{
    const int16_t s = static_cast<int16_t>(a);
    const int16_t sign = static_cast<int16_t>(s >> 15);

    return static_cast<int16_t>((a ^ static_cast<uint16_t>(sign)) - static_cast<uint16_t>(sign));
}

int16_t turnTowards(int16_t from, uint16_t difference, uint16_t steps, uint16_t most)
{
    if (abs16(difference) < static_cast<int32_t>(most))
    {
        return static_cast<int16_t>(from + static_cast<int16_t>(difference));
    }

    if (static_cast<int16_t>(difference) < 0)
    {
        return static_cast<int16_t>(from + steps * -kAntennaTurn);
    }

    return static_cast<int16_t>(from + most);
}

// The antenna turned towards the heading and pitch and its three words written at `count`; false when they do not
// fit (then nothing turned).
bool turnAntennaInto(uint32_t clock, sim::Antenna& antenna, int16_t toHeading, int16_t toPitch, bool on,
                     std::span<int16_t> states, size_t& count)
{
    if (count + 3 > states.size())
    {
        return false;
    }

    const std::array<int16_t, 3> words = turnAntenna(clock, antenna, toHeading, toPitch, on);

    for (const int16_t word : words)
    {
        states[count++] = word;
    }

    return true;
}

// Where a direction in the world's axes points, as a unit's drawing turns an antenna there: its heading (the
// direction's in 14 bits, plus the unit's heading) and its pitch.
void aimAngles(const sim::World& world, const sim::GroundObject& owner, const core::fixed::Vector3s& direction,
               int16_t& heading, int16_t& pitch)
{
    const core::fixed::TrigTables trig = world.game.trigTables();
    const int32_t across = core::fixed::arctangent(trig, x86::neg(int32_t{direction.z}), direction.x) & 0x3FFF;

    heading = static_cast<int16_t>(across + static_cast<int16_t>(owner.heading));

    const int32_t level = static_cast<int32_t>(core::fixed::length2(direction.x, direction.z));

    pitch = static_cast<int16_t>(core::fixed::arctangent(trig, direction.y, level));
}

// A mount's antenna (WeaponMount_drawState): with a target the aim of its gun (whether the gun may fire there or
// not) or of its launcher, on; without one heading 0, the search's pitch, off.
bool mountWords(sim::World& world, const sim::GroundObject& owner, sim::UnitMount& mount, std::span<int16_t> states,
                size_t& count)
{
    int16_t heading = 0;
    int16_t pitch = kAntennaSearchPitch;
    const bool on = mount.target.get() != nullptr;

    if (on)
    {
        core::fixed::Vector3s direction{};

        if (mount.isGun(world))
        {
            core::fixed::Vector3i muzzle{};

            mount.aimGun(world, owner, direction, muzzle);
        }
        else
        {
            mount.aimLauncher(world, owner, direction);
        }

        aimAngles(world, owner, direction, heading, pitch);
    }

    return turnAntennaInto(world.clock, mount.antenna, heading, pitch, on, states, count);
}

// A fire channel's antenna (FireChannel_drawState): at its targets' aim (UnitChannel::aim), without one heading 0, the
// search's pitch; off.
bool channelWords(sim::World& world, const sim::GroundObject& owner, sim::UnitChannel& channel,
                  std::span<int16_t> states, size_t& count)
{
    int16_t heading = 0;
    int16_t pitch = kAntennaSearchPitch;
    core::fixed::Vector3s direction{};

    if (channel.aim(owner, direction, world.corrections.has(data::Correction::AntennaAim)))
    {
        aimAngles(world, owner, direction, heading, pitch);
    }

    return turnAntennaInto(world.clock, channel.antenna, heading, pitch, false, states, count);
}

// A sensor's antenna (GroundSensor_drawState): where it searches, off.
bool sensorWords(sim::World& world, sim::UnitSensor& sensor, std::span<int16_t> states, size_t& count)
{
    return turnAntennaInto(world.clock, sensor.antenna, 0, kAntennaSearchPitch, false, states, count);
}

bool sideWord(const sim::World& world, const sim::GroundObject& object, std::span<int16_t> states, size_t& count)
{
    if (count >= states.size())
    {
        return false;
    }

    states[count++] = world.game.tables.sideKinds[2][object.side < 8 ? object.side : 0];

    return true;
}
} // namespace

namespace
{
// The map's cells the flight changed: their lists as the picture draws them (CellObjects_draw: the list's used
// entries in order, a unit's state words by its drawState, which turns its antennae: only in a picture that draws the
// world).
void takeCells(sim::World& world, FrameSnapshot& snapshot)
{
    snapshot.cellCount = 0;
    snapshot.cellEntryCount = 0;
    snapshot.unitWordCount = 0;
    snapshot.cellsLeftOut = 0;

    if (world.groundStore == nullptr)
    {
        return;
    }

    const sim::MapCells& cells = world.groundStore->cells;

    cells.forEachChanged(
        [&](uint16_t z, uint16_t x, const sim::CellList& list)
        {
            if (snapshot.cellCount == FrameSnapshot::kMaxCells ||
                snapshot.cellEntryCount + static_cast<size_t>(list.count < 0 ? 0 : list.count) >
                    FrameSnapshot::kMaxCellEntries)
            {
                ++snapshot.cellsLeftOut;
                return;
            }
            DrawnCell& cell = snapshot.cells[snapshot.cellCount++];
            cell.z = z;
            cell.x = x;
            cell.first = static_cast<uint32_t>(snapshot.cellEntryCount);
            cell.count = 0;
            int32_t left = list.count;
            for (int32_t i = 0; i < list.capacity && left > 0; ++i)
            {
                const sim::CellEntry& entry = cells.entry(list, i);
                if (entry.kind == 0)
                {
                    continue;
                }
                --left;
                DrawnCellEntry& out = snapshot.cellEntries[snapshot.cellEntryCount++];
                ++cell.count;
                out.z = entry.z;
                out.x = entry.x;
                out.y = entry.y;
                out.kind = entry.kind;
                out.heading = entry.heading;
                out.stateCount = 0;
                out.firstState = static_cast<uint32_t>(snapshot.unitWordCount);
                if (entry.object != nullptr && snapshot.worldDrawn)
                {
                    const std::span<int16_t> room(snapshot.unitWords.data() + snapshot.unitWordCount,
                                                  snapshot.unitWords.size() - snapshot.unitWordCount);
                    const size_t words = unitStateWords(world, *entry.object, room);
                    out.stateCount = static_cast<uint16_t>(words);
                    snapshot.unitWordCount += words;
                }
            }
        });
}
} // namespace

bool bodyStateWords(const sim::World& world, const sim::SimObject& body, DrawnObject& object)
{
    if (const sim::Weapon* weapon = body.weapon())
    {
        if (const sim::DropBody* drop = weapon->dropBody())
        {
            object.states[0] = drop->state;
            object.stateCount = 1;
        }
        else if (const sim::GuidedBody* guided = weapon->guidedBody())
        {
            object.states[1] = static_cast<int16_t>(guided->age);
            object.stateCount = 2;
            object.stepsLeft = guided->smokeLeft();
        }
        else
        {
            object.states[0] = -1;
            object.states[1] = static_cast<int16_t>(x86::sub(world.clock, weapon->created));
            object.stateCount = 2;
        }

        return true;
    }

    if (const sim::Effect* effect = body.effect())
    {
        if (effect->droppedStore)
        {
            object.stateCount = 3;
            return true;
        }

        object.states[1] = static_cast<int16_t>(effect->age);
        object.stateCount = 2;
        object.modelScale = static_cast<int16_t>(effect->scale);
        object.stepsLeft = effect->lifetime > effect->age ? effect->lifetime - effect->age : 0;

        return true;
    }

    if (const sim::EjectionSeat* seat = body.ejectionSeat())
    {
        const core::fixed::TrigTables trig = world.game.trigTables();
        const core::fixed::Vector3s way = core::fixed::toInner(seat->pose.axes, seat->velocity);

        object.states[0] = seat->parachuteToCome ? int16_t{1} : int16_t{0};
        object.states[1] =
            static_cast<int16_t>(core::fixed::arctangent(trig, -int32_t{way.y}, -int32_t{way.x}) & kSeatHeadingMask);

        const int32_t across = static_cast<int32_t>(core::fixed::length2(int32_t{way.x}, int32_t{way.y}));

        object.states[2] = static_cast<int16_t>(core::fixed::arctangent(trig, int32_t{way.z}, across));
        object.states[3] = static_cast<int16_t>(seat->age);
        object.stateCount = 4;

        return true;
    }

    return false;
}

core::fixed::Vector3i cloudPlace(const DrawnCloud& cloud, const core::fixed::Vector3i& eye, int32_t right,
                                 int32_t ahead)
{
    // The eye's square by its low bits cleared (past the world's edge it wraps), the cloud's place in it.
    const auto along = [](int32_t at, int32_t from, int32_t squares)
    {
        const int32_t square = x86::sub(from, from & (kCloudSquareSide - 1));

        return x86::add(x86::add(square, x86::mul(squares, kCloudSquareSide)), at & (kCloudSquareSide - 1));
    };

    return {along(cloud.position.x, eye.x, right), cloud.position.y, along(cloud.position.z, eye.z, ahead)};
}

DrawnObject cloudObject(const DrawnCloud& cloud, const core::fixed::Vector3i& eye, int32_t right, int32_t ahead)
{
    DrawnObject object;

    object.kind = cloud.kind;
    object.drawn.axes = core::fixed::identityAxes();
    object.drawn.position = cloudPlace(cloud, eye, right, ahead);
    object.pose = object.drawn;

    return object;
}

void takeSnapshot(sim::World& world, const Views& views, int32_t glare, uint32_t step, uint32_t picture,
                  FrameSnapshot& snapshot)
{
    // What was fired since the picture before shows: since its clock (the player's: since the last that drew it).
    const uint32_t clockBefore = snapshot.stepClock;
    const uint32_t playerClockBefore = snapshot.playerShownClock;

    snapshot.step = step;
    snapshot.picture = picture;
    snapshot.timeMs = world.frameClock.timeMs;
    snapshot.timeSteps = static_cast<int32_t>(world.frameClock.steps);
    snapshot.stepClock = world.clock;
    snapshot.stepsPerSecond = world.rates.stepsPerSecond;
    snapshot.speed = world.frameClock.speed;
    snapshot.viewDrawn = views.drawn;
    snapshot.worldDrawn = views.worldDrawn;
    snapshot.view = views.current;
    snapshot.camera = views.camera;
    snapshot.eyeHeight = views.eyeHeight;
    snapshot.fadeTarget = views.gLoad;
    snapshot.glare = glare;
    snapshot.prediction = world.predictOn && world.drawnPrediction;
    snapshot.predictionMs = snapshot.prediction ? world.frameClock.predictAheadMs : 0;
    snapshot.timeOfDay = world.timeOfDay.state;
    snapshot.cloudLayer = world.cloudLayer;
    snapshot.cloudHeight = world.atmosphere.cloudHeight;

    static_assert(kClouds == sim::World::kClouds);

    for (size_t i = 0; i < kClouds; ++i)
    {
        snapshot.clouds[i] = {world.cloudObjects[i].kind, world.cloudObjects[i].position};
    }

    snapshot.objectCount = 0;
    snapshot.objectsLeftOut = 0;
    snapshot.trailCount = 0;
    snapshot.trailsLeftOut = 0;
    snapshot.plumeCount = 0;
    snapshot.plumesLeftOut = 0;

    if (views.current != ViewKind::Cockpit || views.subject.get() != &world.player)
    {
        snapshot.playerShownClock = world.clock;
    }

    std::array<const sim::SimObject*, FrameSnapshot::kMaxTrails> followed{};
    std::array<const sim::SimObject*, FrameSnapshot::kMaxPlumes> plumeFollowed{};

    for (const sim::SimObject* object = world.objects.first(); object != nullptr; object = object->next())
    {
        if (snapshot.objectCount == FrameSnapshot::kMaxObjects)
        {
            ++snapshot.objectsLeftOut;
            continue;
        }

        DrawnObject& out = snapshot.objects[snapshot.objectCount++];

        out.id = object->id;
        out.kind = object->kind;
        out.flags = object->flags;
        out.side = object->side;
        out.drawn = object->drawn;

        // The step's own pose where the frame predicted the drawn one (kObjectFlightModel); the player's velocity its
        // aircraft's, the others' theirs (both world units a step).
        const bool predicted = (object->flags & sim::kObjectFlightModel) != 0;

        out.pose = predicted ? object->pose : object->drawn;
        out.velocity = object == &world.player ? world.player.aircraftVelocity : object->velocity;
        out.afterGround = false;
        out.stepsLeft = -1;
        out.states = {};
        out.stateCount = 0;
        out.modelTurned = false;
        out.turnHeading = 0;
        out.turnPitch = 0;
        out.modelScale = 0;
        out.trail = -1;
        out.plume = -1;
        out.farMark = (object->flags & sim::kObjectAircraft) != 0 || object->isMissile();

        if (object == &world.player)
        {
            out.stateCount = playerStateWords(world, out.states);

            if (world.player.stations.gunFired > playerClockBefore)
            {
                out.states[0] = static_cast<int16_t>(out.states[0] | kLampGun);
            }
        }
        else if (const sim::AiAircraft* aircraft = world.asAiAircraft(object))
        {
            aiStateWords(world, *aircraft, out);

            if (aircraft->stations.gunFired > clockBefore)
            {
                out.states[0] = static_cast<int16_t>(out.states[0] | kLampGun);
            }
        }
        else if (const sim::RemoteAircraft* remote = object->remoteAircraft())
        {
            remoteStateWords(world, *remote, out);

            if (remote->stations.gunFired > clockBefore)
            {
                out.states[0] = static_cast<int16_t>(out.states[0] | kLampGun);
            }
        }
        else if (bodyStateWords(world, *object, out))
        {
            // An effect is drawn after the ground, but for a store let go.
            out.afterGround = object->effect() != nullptr && !object->effect()->droppedStore;
        }
        else if (const sim::SmokePlume* plume = object->plume())
        {
            out.afterGround = true;

            if (snapshot.plumeCount == FrameSnapshot::kMaxPlumes)
            {
                ++snapshot.plumesLeftOut;
                continue;
            }

            DrawnPlume& p = snapshot.plumes[snapshot.plumeCount];

            out.plume = static_cast<int16_t>(snapshot.plumeCount++);

            const sim::SimObject* source = plume->followed;

            p.position = source != nullptr ? source->pose.position : plume->pose.position;
            p.age = plume->age;
            p.size = plume->size;
            p.rising = source != nullptr;
            p.velocity = source != nullptr ? source->velocity : core::fixed::Vector3s{};
            p.axes = source != nullptr ? source->pose.axes : core::fixed::identityAxes();
            p.followed = -1;

            const bool follows = source != nullptr && (source->flags & sim::kObjectAlive) != 0;

            plumeFollowed[static_cast<size_t>(out.plume)] = follows ? source : nullptr;
        }
        else if (const sim::Trail* trail = object->trail())
        {
            // A trail is drawn after the ground (World_draw's last objects: the smoke, the trails, the effects).
            out.afterGround = true;

            if (snapshot.trailCount == FrameSnapshot::kMaxTrails)
            {
                ++snapshot.trailsLeftOut;
                continue;
            }

            DrawnTrail& t = snapshot.trails[snapshot.trailCount];

            out.trail = static_cast<int16_t>(snapshot.trailCount++);
            t.position = trail->pose.position;
            t.kind = trail->kindFlags;
            t.widthShift = trail->widthShift;
            t.colour = trail->colour;
            t.steps = trail->steps;
            t.age = trail->age;
            t.width = trail->width;
            t.head = trail->head;
            t.tail = trail->tail;
            t.points = trail->points;
            t.offset = (trail->kindFlags & sim::kTrailOffset) != 0 ? trail->offset : core::fixed::Vector3s{};
            t.followed = -1;

            // (An object out of the world is followed no more: the trail's step lets it age.)
            const bool follows = trail->followed != nullptr && (trail->followed->flags & sim::kObjectAlive) != 0;

            followed[static_cast<size_t>(out.trail)] = follows ? trail->followed : nullptr;
        }
    }

    // The followed objects' places in the snapshot (a trail or a plume may stand before its object in the list).
    if (snapshot.trailCount + snapshot.plumeCount > 0)
    {
        size_t at = 0;

        for (const sim::SimObject* object = world.objects.first(); object != nullptr && at < snapshot.objectCount;
             object = object->next(), ++at)
        {
            for (size_t i = 0; i < snapshot.trailCount; ++i)
            {
                if (followed[i] == object)
                {
                    snapshot.trails[i].followed = static_cast<int16_t>(at);
                }
            }

            for (size_t i = 0; i < snapshot.plumeCount; ++i)
            {
                if (plumeFollowed[i] == object)
                {
                    snapshot.plumes[i].followed = static_cast<int16_t>(at);
                }
            }
        }
    }

    takeCells(world, snapshot);
}

const DrawnCell* FrameSnapshot::changedCell(uint16_t z, uint16_t x) const
{
    for (size_t i = 0; i < cellCount; ++i)
    {
        if (cells[i].z == z && cells[i].x == x)
        {
            return &cells[i];
        }
    }

    return nullptr;
}

double stepTimeUs(const FrameSnapshot& snapshot)
{
    const uint32_t perSecond = snapshot.stepsPerSecond == 0 ? 16u : snapshot.stepsPerSecond;

    return static_cast<double>(snapshot.stepClock) * 1000000.0 / static_cast<double>(perSecond);
}

double stepLengthUs(const FrameSnapshot& snapshot)
{
    const uint32_t perSecond = snapshot.stepsPerSecond == 0 ? 16u : snapshot.stepsPerSecond;

    return 1000000.0 / static_cast<double>(perSecond);
}

uint8_t playerStateWords(const sim::World& world, std::array<int16_t, kModelStateWords>& states)
{
    const sim::PlayerAircraft& p = world.player;

    aircraftWords(world, p, p.switches, states);

    // The player's: moving and intact (ejected: moving and down), the controls, the leading edge, the engine, the
    // angle of attack, the Mach number.
    uint16_t lamps = static_cast<uint16_t>(states[0]);

    if ((p.cockpit & sim::kCockpitEjected) != 0)
    {
        lamps |= 0x112;
    }
    else
    {
        lamps |= 0x11;
    }

    states[0] = static_cast<int16_t>(lamps);
    states[1] = static_cast<int16_t>(x86::shl(int32_t{p.controls.roll}, 2));
    states[2] = static_cast<int16_t>(x86::shl(int32_t{p.controls.pitch}, 2));
    states[3] = static_cast<int16_t>(x86::shl(int32_t{p.controls.rudder}, 2));
    states[16] = static_cast<int16_t>(x86::idiv(int64_t{x86::shl(p.leadingEdge, 14)}, int32_t{0x222}).quotient);
    states[13] = static_cast<int16_t>(p.engines.rpm[0]);
    states[14] = p.speed > 0x28 ? p.alpha : int16_t{0};
    states[15] = p.regime == 0 ? p.alpha : int16_t{0x400};
    states[17] = p.mach;

    return static_cast<uint8_t>(kModelStateWords);
}

void aiStateWords(const sim::World& world, const sim::AiAircraft& aircraft, DrawnObject& object)
{
    const data::SimTables& tables = world.game.tables;

    // The drawing moves the switches' parts on to the clock (Switches_advance) before it reads them.
    sim::Switches switches = aircraft.switches;

    switches.advance(world.clock, tables.switchTravel);

    std::array<int16_t, kModelStateWords>& states = object.states;

    aircraftWords(world, aircraft, switches, states);

    uint16_t lamps = static_cast<uint16_t>(states[0]);

    if (aircraft.speed != 0)
    {
        lamps = static_cast<uint16_t>(lamps | kLampMoving); // its low byte
    }

    if ((aircraft.flags & sim::kObjectTarget) != 0)
    {
        lamps = static_cast<uint16_t>(lamps | kLampIntact);
    }
    else
    {
        lamps = static_cast<uint16_t>(lamps | kLampDown);
    }

    states[0] = static_cast<int16_t>(lamps);
    states[1] = static_cast<int16_t>(-static_cast<int16_t>(x86::shl(int32_t{aircraft.rates.x}, 3)));
    states[2] = static_cast<int16_t>(
        -static_cast<int16_t>(static_cast<int16_t>(x86::shl(int32_t{aircraft.rates.z}, 5)) + aircraft.alpha));
    states[3] = static_cast<int16_t>(x86::shl(int32_t{aircraft.rates.y}, 6));

    const int32_t burnerTravel = x86::mul(int32_t{switches.travel[5]}, kAfterburnerWordRange);
    const auto burner = x86::idiv(int64_t{burnerTravel}, int32_t{tables.switchTravel[5]});

    states[13] = static_cast<int16_t>(static_cast<int16_t>(burner.quotient) + kAfterburnerWordBase);
    states[16] = travelShare(switches, tables, 4);
    states[14] = aircraft.speed > kAiAlphaSpeed ? aircraft.alpha : int16_t{0};
    states[15] = aircraft.alpha;
    states[17] = aircraft.mach;

    // A tail gunner with rounds: its turret turned to its gun's lead at a target behind it, else straight back.
    int16_t azimuth = 0;
    int16_t elevation = 0;

    if (aircraft.typeIndex < tables.aircraftTypes.size() && aircraft.turretAim(world, azimuth, elevation))
    {
        states[26] = azimuth;
        states[27] = elevation;
    }

    object.stateCount = static_cast<uint8_t>(kModelStateWords);

    // The model turned by the sideslip, then the angle of attack.
    object.modelTurned = true;
    object.turnHeading = aircraft.beta;
    object.turnPitch = aircraft.alpha;
}

void remoteStateWords(const sim::World& world, const sim::RemoteAircraft& aircraft, DrawnObject& object)
{
    const data::SimTables& tables = world.game.tables;
    sim::Switches switches = aircraft.switches;

    switches.advance(world.clock, tables.switchTravel);

    std::array<int16_t, kModelStateWords>& states = object.states;

    aircraftWords(world, aircraft, switches, states);

    uint16_t lamps = static_cast<uint16_t>(states[0]);

    if (aircraft.speed != 0)
    {
        lamps = static_cast<uint16_t>(lamps | kLampMoving);
    }

    lamps =
        static_cast<uint16_t>(lamps | ((aircraft.flightFlags & sim::kFlightPilotOut) == 0 ? kLampIntact : kLampDown));
    states[0] = static_cast<int16_t>(lamps);
    states[1] = static_cast<int16_t>(x86::mul(int32_t{aircraft.rates.x}, -8));
    states[2] = static_cast<int16_t>(x86::mul(int32_t{aircraft.rates.z}, -0x20));
    states[3] = static_cast<int16_t>(x86::shl(int32_t{aircraft.rates.y}, 5));

    const int32_t burnerTravel = x86::mul(int32_t{switches.travel[5]}, kAfterburnerWordRange);
    const auto burner = x86::idiv(int64_t{burnerTravel}, int32_t{tables.switchTravel[5]});

    states[13] = static_cast<int16_t>(static_cast<int16_t>(burner.quotient) + kAfterburnerWordBase);
    states[16] = travelShare(switches, tables, 4);
    states[14] = aircraft.speed > kAiAlphaSpeed ? aircraft.alpha : int16_t{0};
    states[15] = aircraft.alpha;
    states[17] = aircraft.mach;
    object.stateCount = static_cast<uint8_t>(kModelStateWords);

    // The model pitched by the angle of attack.
    object.modelTurned = true;
    object.turnHeading = 0;
    object.turnPitch = aircraft.alpha;
}

std::array<int16_t, 3> turnAntenna(uint32_t clock, sim::Antenna& antenna, int16_t toHeading, int16_t toPitch, bool on)
{
    uint16_t steps = static_cast<uint16_t>(static_cast<int16_t>(clock) - antenna.clock);

    if (steps > kAntennaMostSteps - 1)
    {
        steps = kAntennaMostSteps;
    }

    const uint16_t most = static_cast<uint16_t>(steps * kAntennaTurn);
    uint16_t d = static_cast<uint16_t>((toHeading - antenna.heading) & 0x3FFF);

    if (d > 0x2000)
    {
        d = static_cast<uint16_t>(d + 0xC000);
    }

    antenna.heading = turnTowards(antenna.heading, d, steps, most);
    d = static_cast<uint16_t>(toPitch - antenna.pitch);
    antenna.pitch = turnTowards(antenna.pitch, d, steps, most);
    antenna.clock = static_cast<int16_t>(clock);

    if (on)
    {
        antenna.bits = static_cast<uint16_t>(antenna.bits | kAntennaTracking);
    }
    else
    {
        antenna.bits = static_cast<uint16_t>(antenna.bits & ~(kAntennaTracking | kAntennaGunFiring));
    }

    const std::array<int16_t, 3> words{static_cast<int16_t>(antenna.bits), antenna.heading, antenna.pitch};

    // The gun's fire shown once.
    antenna.bits = static_cast<uint16_t>(antenna.bits & ~kAntennaGunFiring);

    return words;
}

size_t unitStateWords(sim::World& world, sim::GroundObject& object, std::span<int16_t> states)
{
    using sim::GroundClass;
    size_t count = 0;
    bool fits = true;

    switch (object.unitClass)
    {
    case GroundClass::Combat:
        // Every mount's, the sensor's, every channel's that holds more than one target, the side's, three zeros.
        for (uint16_t i = 0; i < object.mountCount && fits; ++i)
        {
            fits = mountWords(world, object, world.unitMount(object.firstMount + i), states, count);
        }

        fits = fits && sensorWords(world, object.sensor, states, count);

        for (uint16_t i = 0; i < object.channelCount && fits; ++i)
        {
            sim::UnitChannel& channel = world.unitChannel(object.firstChannel + i);

            if (channel.slots > 1)
            {
                fits = channelWords(world, object, channel, states, count);
            }
        }

        fits = fits && sideWord(world, object, states, count);

        for (int i = 0; i < 3 && fits; ++i)
        {
            fits = count < states.size();

            if (fits)
            {
                states[count++] = 0;
            }
        }

        break;

    case GroundClass::Launcher:
        fits = object.mountCount > 0 && mountWords(world, object, world.unitMount(object.firstMount), states, count) &&
               sideWord(world, object, states, count);
        break;

    case GroundClass::LauncherRadar:
    {
        // The mount's words, then the channel's in their place but the first, which stays the mount's.
        const size_t start = count;

        fits = object.mountCount > 0 && object.channelCount > 0 &&
               mountWords(world, object, world.unitMount(object.firstMount), states, count);

        if (fits)
        {
            const int16_t first = states[start];

            count = start;
            fits = channelWords(world, object, world.unitChannel(object.firstChannel), states, count);
            states[start] = first;
        }

        fits = fits && sideWord(world, object, states, count);

        break;
    }

    case GroundClass::SearchRadar:
    case GroundClass::EarlyWarningRadar:
        fits = sensorWords(world, object.sensor, states, count) && sideWord(world, object, states, count);
        break;

    case GroundClass::TrackRadar:
    case GroundClass::SearchTrackRadar:
        // (A search-and-track radar's sensor gives no words.)
        fits = object.channelCount > 0 &&
               channelWords(world, object, world.unitChannel(object.firstChannel), states, count) &&
               sideWord(world, object, states, count);
        break;

    case GroundClass::Object:
    case GroundClass::SamSite:
    case GroundClass::Remote:
        break;
    }

    return fits ? count : 0;
}

namespace
{
// The view's rectangle, the camera, its corners, its flags and the light the world drew with.
void addCameraInputs(const FrameSnapshot& s, data::FrameInputs& inputs)
{
    using data::TraceType;
    const sim::TimeOfDayState& t = s.timeOfDay;
    const ViewCamera& c = s.camera;

    inputs.add("view.left", TraceType::I16, c.rect.left);
    inputs.add("view.top", TraceType::I16, c.rect.top);
    inputs.add("view.right", TraceType::I16, c.rect.right);
    inputs.add("view.bottom", TraceType::I16, c.rect.bottom);
    inputs.add("view.width", TraceType::I16, c.rect.width);
    inputs.add("view.height", TraceType::I16, c.rect.height);
    inputs.add("camera.position.x", TraceType::I32, c.pose.position.x);
    inputs.add("camera.position.y", TraceType::I32, c.pose.position.y);
    inputs.add("camera.position.z", TraceType::I32, c.pose.position.z);

    const char* const axisNames[3][3] = {{"camera.pose.axis0.x", "camera.pose.axis0.y", "camera.pose.axis0.z"},
                                         {"camera.pose.axis1.x", "camera.pose.axis1.y", "camera.pose.axis1.z"},
                                         {"camera.pose.axis2.x", "camera.pose.axis2.y", "camera.pose.axis2.z"}};

    for (size_t k = 0; k < 3; ++k)
    {
        const core::fixed::Vector3s& axis = c.pose.axes.axis[k];

        inputs.add(axisNames[k][0], TraceType::I16, axis.x);
        inputs.add(axisNames[k][1], TraceType::I16, axis.y);
        inputs.add(axisNames[k][2], TraceType::I16, axis.z);
    }

    inputs.add("camera.corner.left", TraceType::I16, c.corners.left);
    inputs.add("camera.corner.top", TraceType::I16, c.corners.top);
    inputs.add("camera.corner.right", TraceType::I16, c.corners.right);
    inputs.add("camera.corner.bottom", TraceType::I16, c.corners.bottom);
    inputs.add("camera.corner.distance", TraceType::I16, c.corners.distance);
    inputs.add("camera.flags", TraceType::U16, t.cameraFlags);
    inputs.add("sun.light", TraceType::I16, t.sunLight);
    inputs.add("ambient", TraceType::I16, t.ambient);
    inputs.add("sun.direction.x", TraceType::I16, t.sunDirection.x);
    inputs.add("sun.direction.y", TraceType::I16, t.sunDirection.y);
    inputs.add("sun.direction.z", TraceType::I16, t.sunDirection.z);
}
} // namespace

bool addFrameInputs(const FrameSnapshot& s, data::FrameInputs& inputs)
{
    using data::TraceType;

    // The time of day the picture drew with; its refresh's step and countdown after the picture's end.
    const sim::TimeOfDayState& t = s.timeOfDay;
    const sim::TimeOfDayState& after = s.timeOfDayAfter;

    inputs.add("step", TraceType::U32, s.step);
    inputs.add("picture", TraceType::U32, s.picture);
    inputs.add("time.ms", TraceType::U64, s.timeMs);
    inputs.add("time.steps", TraceType::I32, s.timeSteps);
    inputs.add("view", TraceType::U8, static_cast<uint8_t>(s.view));

    if (s.worldDrawn)
    {
        addCameraInputs(s, inputs);
    }

    inputs.add("camera.flags.step", TraceType::U32, after.refreshTime);
    inputs.add("time_of_day.countdown", TraceType::U32, after.countdown);
    inputs.add("sun.fade.level", TraceType::I32, s.fadeLevel);
    inputs.add("sun.fade.target", TraceType::I16, s.fadeTarget);
    inputs.add("sun.glare", TraceType::I32, s.glare);
    inputs.add("sun.height", TraceType::I32, t.sunHeight);
    inputs.add("eye.height", TraceType::I32, s.eyeHeight);
    inputs.add("prediction", TraceType::U8, s.prediction ? 1 : 0);
    inputs.add("prediction.ms", TraceType::I32, s.predictionMs);

    return inputs.ok();
}

} // namespace reborn::scene
