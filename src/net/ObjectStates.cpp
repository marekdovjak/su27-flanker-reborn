#include "net/ObjectStates.h"

#include "core/X86.h"
#include "sim/DebriefingLog.h"
#include "sim/RemoteAircraft.h"
#include "sim/World.h"

#include <array>

namespace reborn::net
{

namespace x86 = core::x86;
namespace fixed = core::fixed;
using fixed::Vector3i;
using fixed::Vector3s;
using sim::SimObject;
using sim::World;

namespace
{
constexpr uint8_t kHeadingPlaces = 7;       // an aircraft's place is whole every so many times
constexpr int32_t kTargetPointReach = 0xA0; // a body's point on the ground is a map's object within this
constexpr uint8_t kPilotOut = 0x80;         // the byte after an aircraft's switches: its pilot has left it
constexpr uint16_t kStationBits = 0x0FFF;

// A decoy's trail (as sim/Effect.cpp makes it where the decoy is thrown) and a guided body's (sim/Stations.cpp).
constexpr uint8_t kDecoyTrailColour = 7;
constexpr uint8_t kDecoyTrailWidthShift = 4;
constexpr int32_t kDecoyTrailWidth = 0x10;
constexpr uint8_t kDecoyTrailFlags = 3;

uint8_t low8(int32_t value)
{
    return static_cast<uint8_t>(value);
}

int16_t low16(int32_t value)
{
    return static_cast<int16_t>(value);
}

// The low half `low` into `value`, the high one moved as the original moves it: by a carry the wrong way when the low
// one crosses its sign (the aircraft's step uses the low halves only).
int32_t withLow(int32_t value, int16_t low)
{
    return x86::add(value, int32_t{low} - int32_t{low16(value)});
}

// ---- The parts of a state's bytes ----

struct Angles
{
    uint16_t heading = 0; // 14 bits
    int16_t pitch = 0;
    int16_t roll = 0;
};

Angles anglesOf(const World& world, const fixed::Axes& axes)
{
    const fixed::TrigTables trig = world.game.trigTables();
    const Vector3s& nose = axes.axis[0];
    const int32_t level = static_cast<int32_t>(fixed::length2(nose.x, nose.z));

    return {static_cast<uint16_t>(fixed::arctangent(trig, -int32_t{nose.z}, nose.x) & 0x3FFF),
            low16(fixed::arctangent(trig, nose.y, level)),
            low16(fixed::arctangent(trig, -int32_t{axes.axis[2].y}, axes.axis[1].y))};
}

fixed::Axes axesOf(const World& world, const Angles& angles)
{
    return fixed::axesFromAngles(world.game.trigTables(), static_cast<int16_t>(angles.heading), angles.pitch,
                                 angles.roll);
}

void put(ByteWriter& out, const Vector3i& v)
{
    out.put<int32_t>(v.x);
    out.put<int32_t>(v.y);
    out.put<int32_t>(v.z);
}

void put(ByteWriter& out, const Vector3s& v)
{
    out.put<int16_t>(v.x);
    out.put<int16_t>(v.y);
    out.put<int16_t>(v.z);
}

void put(ByteWriter& out, const Angles& a)
{
    out.put<uint16_t>(a.heading);
    out.put<int16_t>(a.pitch);
    out.put<int16_t>(a.roll);
}

Vector3i getVector3i(ByteReader& in)
{
    const int32_t x = in.get<int32_t>();
    const int32_t y = in.get<int32_t>();

    return {x, y, in.get<int32_t>()};
}

Vector3s getVector3s(ByteReader& in)
{
    const int16_t x = in.get<int16_t>();
    const int16_t y = in.get<int16_t>();

    return {x, y, in.get<int16_t>()};
}

Angles getAngles(ByteReader& in)
{
    const uint16_t heading = in.get<uint16_t>();
    const int16_t pitch = in.get<int16_t>();

    return {heading, pitch, in.get<int16_t>()};
}

// What every object's state begins with.
struct Common
{
    uint8_t parts = 0;
    uint8_t objectClass = 0;
    uint32_t kind = 0;
    uint8_t side = 0;
    int32_t health = 0;
    uint32_t flags = 0;
    Vector3i position{};
    Vector3s velocity{};
    Angles angles{};
    uint8_t ecm = 0;
    uint8_t reportedTo = 0;

    bool has(uint8_t part) const
    {
        return (parts & part) != 0;
    }

    // The kind and the side are places in the game's tables everywhere: no object has another.
    bool inTables(const World& world) const
    {
        return !has(sim::kStateIdentity) || (kind < world.game.kinds.size() && side < sim::kMostSides);
    }
};

Common getCommon(ByteReader& in)
{
    Common c;

    c.parts = in.get<uint8_t>();

    if (c.has(sim::kStateIdentity))
    {
        c.objectClass = in.get<uint8_t>();
        c.kind = in.get<uint32_t>();
        c.side = in.get<uint8_t>();
        c.health = in.get<int32_t>();
        c.flags = in.get<uint32_t>();
    }

    if (c.has(sim::kStatePose))
    {
        c.position = getVector3i(in);
        c.velocity = getVector3s(in);
        c.angles = getAngles(in);
    }

    if (c.has(sim::kStateEcm))
    {
        c.ecm = in.get<uint8_t>();
        c.reportedTo = in.get<uint8_t>();
    }

    return c;
}

void putCommon(const World& world, const SimObject& object, uint8_t parts, ByteWriter& out)
{
    out.put<uint8_t>(parts);

    if ((parts & sim::kStateIdentity) != 0)
    {
        out.put<uint8_t>(low8(sim::DebriefingLog::classOf(world, object)));
        out.put<uint32_t>(object.kind);
        out.put<uint8_t>(object.side);
        out.put<int32_t>(object.health);
        out.put<uint32_t>(object.flags);
    }

    if ((parts & sim::kStatePose) != 0)
    {
        put(out, object.pose.position);
        put(out, object.velocity);
        put(out, anglesOf(world, object.pose.axes));
    }

    if ((parts & sim::kStateEcm) != 0)
    {
        out.put<uint8_t>(object.ecm);
        out.put<uint8_t>(object.reportedTo);
    }
}

// The flags of a state, without those that would make another class of the object than it is.
uint32_t flagsFor(const SimObject& object, uint32_t flags)
{
    constexpr uint32_t kOfClass = sim::kObjectAircraft | sim::kObjectPlayer | sim::kObjectOnGround;
    const uint32_t may = object.remoteAircraft() != nullptr ? sim::kObjectAircraft | sim::kObjectPlayer
                         : object.groundObject() != nullptr ? uint32_t{sim::kObjectOnGround}
                                                            : 0u;
    const uint32_t must = object.remoteAircraft() != nullptr ? uint32_t{sim::kObjectAircraft} : 0u;

    return (flags & (~kOfClass | may)) | must | sim::kObjectRemote | sim::kObjectNotRemovable;
}

void setCommon(const World& world, SimObject& object, const Common& c)
{
    if (c.has(sim::kStateIdentity))
    {
        object.kind = c.kind;
        object.side = c.side;
        object.health = c.health;
        object.flags = flagsFor(object, c.flags);
    }

    if (c.has(sim::kStatePose))
    {
        object.pose = {axesOf(world, c.angles), c.position};
        object.drawn = object.pose;
        object.poseFine.axes = fixed::toFine(object.pose.axes);
        object.poseFine.position = fixed::positionToFine(object.pose.position);
        object.velocity = c.velocity;
        object.speed = low16(static_cast<int32_t>(fixed::length(c.velocity)));
    }

    if (c.has(sim::kStateEcm))
    {
        object.ecm = c.ecm;
        object.reportedTo = c.reportedTo;
    }
}

void put(ByteWriter& out, const sim::Collision& collision)
{
    out.put<uint8_t>(collision.flags);
    out.put<int16_t>(collision.countdown);
}

// The looks of a check read are all due at the next one; a late state's check is put off by its steps.
sim::Collision getCollision(ByteReader& in, int32_t lagSteps, bool putOff)
{
    sim::Collision collision;

    collision.init(in.get<uint8_t>(), 0);
    collision.countdown = in.get<int16_t>();

    if (putOff && lagSteps > 0)
    {
        collision.countdown = low16(collision.countdown + lagSteps);
    }

    return collision;
}

bool isWeapon(const World& world, uint8_t slot)
{
    return slot != 0 && slot < sim::Stations::kMaxWeaponType && slot < world.game.weapons.types.size() &&
           world.game.weapons.types[slot].present;
}

Vector3i fineOf(const Vector3s& v)
{
    return {x86::shl(int32_t{v.x}, 14), x86::shl(int32_t{v.y}, 14), x86::shl(int32_t{v.z}, 14)};
}

// ---- The classes ----

ObjectStates::Read readUnit(World& world, sim::GroundObject& unit, const Common& c, ByteReader& in)
{
    const uint8_t type = c.has(sim::kStateIdentity) ? in.get<uint8_t>() : unit.type;

    // (The kind 0 is a free place in a map cell's list.)
    if (in.failed() || type >= world.game.groundUnits.types.size() || (c.has(sim::kStateIdentity) && c.kind == 0))
    {
        return ObjectStates::Read::Refused;
    }

    setCommon(world, unit, c);

    if (c.has(sim::kStateIdentity))
    {
        unit.type = type;

        const Vector3s& nose = unit.pose.axes.axis[0];

        unit.heading = -(fixed::arctangent(world.game.trigTables(), -int32_t{nose.z}, nose.x) & 0x3FFF);
    }

    return ObjectStates::Read::Done;
}

void putShell(const sim::Shell& shell, ByteWriter& out)
{
    out.put<uint32_t>(shell.created);
    out.put<int32_t>(shell.lifetime);
    out.put<uint8_t>(shell.weaponType);
    put(out, shell.collision);
    out.put<uint16_t>(shell.shooterId);
}

ObjectStates::Read readShell(World& world, sim::Shell& shell, const Common& c, ByteReader& in, int32_t lagSteps)
{
    if (c.has(sim::kStateIdentity))
    {
        in.skip(sizeof(uint32_t)); // the clock it was made at

        const uint32_t created = in.get<uint32_t>();
        const int32_t lifetime = in.get<int32_t>();
        const uint8_t slot = in.get<uint8_t>();
        const sim::Collision collision = getCollision(in, lagSteps, true);
        const uint16_t shooter = in.get<uint16_t>();

        if (in.failed() || !isWeapon(world, slot))
        {
            return ObjectStates::Read::Refused;
        }

        shell.created = created;
        shell.lifetime = lifetime;
        shell.weaponType = slot;
        shell.collision = collision;
        shell.shooterId = shooter;
    }

    if (in.failed())
    {
        return ObjectStates::Read::Refused;
    }

    setCommon(world, shell, c);
    shell.velocityFine = fineOf(shell.velocity);

    return ObjectStates::Read::Done;
}

void putDropBody(const sim::DropBody& body, ByteWriter& out)
{
    out.put<int16_t>(body.direction.x);
    out.put<int16_t>(body.direction.z);
    out.put<uint16_t>(body.shooterId);
    out.put<int32_t>(body.fallFine);
    out.put<int32_t>(body.releaseX);
    out.put<int32_t>(body.releaseZ);
    put(out, body.collision);
    out.put<uint8_t>(body.weaponType);
    out.put<uint8_t>(low8(body.state));
    out.put<int16_t>(low16(body.deceleration));
    out.put<int16_t>(low16(body.levelSteps));
    out.put<int16_t>(low16(body.age));
}

ObjectStates::Read readDropBody(World& world, sim::DropBody& body, const Common& c, ByteReader& in, int32_t lagSteps)
{
    if (!c.has(sim::kStateIdentity))
    {
        if (in.failed())
        {
            return ObjectStates::Read::Refused;
        }

        setCommon(world, body, c);

        return ObjectStates::Read::Done;
    }

    const uint32_t created = in.get<uint32_t>();
    const int16_t directionX = in.get<int16_t>();
    const int16_t directionZ = in.get<int16_t>();
    const uint16_t shooter = in.get<uint16_t>();
    const int32_t fallFine = in.get<int32_t>();
    const int32_t releaseX = in.get<int32_t>();
    const int32_t releaseZ = in.get<int32_t>();
    const sim::Collision collision = getCollision(in, lagSteps, false);
    const uint8_t slot = in.get<uint8_t>();
    const uint8_t state = in.get<uint8_t>();
    const int16_t deceleration = in.get<int16_t>();
    const int16_t levelSteps = in.get<int16_t>();
    const int16_t age = in.get<int16_t>();

    if (in.failed() || !isWeapon(world, slot))
    {
        return ObjectStates::Read::Refused;
    }

    setCommon(world, body, c);
    body.created = created;
    body.direction = {directionX, 0, directionZ};
    body.shooterId = shooter;
    body.fallFine = fallFine;
    body.releaseX = releaseX;
    body.releaseZ = releaseZ;
    body.collision = collision;
    body.weaponType = slot;
    body.state = state;
    body.deceleration = deceleration;
    body.levelSteps = levelSteps;
    body.age = age;
    body.stateRead(world);

    return ObjectStates::Read::Done;
}

void putGuidedBody(const sim::GuidedBody& body, uint8_t parts, ByteWriter& out)
{
    if ((parts & sim::kStateIdentity) != 0)
    {
        out.put<uint16_t>(body.shooterId);
        put(out, body.collision);
        out.put<int32_t>(body.targetDistance);
        out.put<uint32_t>(body.owner.id());
        out.put<uint8_t>(body.weaponType);
        out.put<uint8_t>(low8(body.state));
        out.put<int16_t>(low16(body.terrainIn));
        out.put<int16_t>(low16(body.age));
        out.put<int16_t>(low16(body.holdHeight));

        if ((body.state & sim::GuidedBody::kAtPoint) == 0)
        {
            out.put<uint32_t>(body.target.id());
        }
        else
        {
            const SimObject* const target = body.target.get();

            out.put<int32_t>(target != nullptr ? target->pose.position.x : 0);
            out.put<int32_t>(target != nullptr ? target->pose.position.z : 0);
        }
    }
    else if ((parts & sim::kStateTarget) != 0)
    {
        out.put<uint8_t>(low8(body.state));
        out.put<uint32_t>(body.target.id());
        out.put<int16_t>(low16(body.age));
    }
}

SimObject* objectOf(const World& world, uint32_t id)
{
    return world.objects.find(static_cast<uint16_t>(id));
}

ObjectStates::Read readGuidedBody(World& world, sim::GuidedBody& body, const Common& c, ByteReader& in,
                                  int32_t lagSteps)
{
    if (!c.has(sim::kStateIdentity))
    {
        const bool another = c.has(sim::kStateTarget);
        const uint8_t state = another ? in.get<uint8_t>() : uint8_t{0};
        const uint32_t target = another ? in.get<uint32_t>() : 0u;
        const int16_t age = another ? in.get<int16_t>() : int16_t{0};

        if (in.failed())
        {
            return ObjectStates::Read::Refused;
        }

        setCommon(world, body, c);

        if (another)
        {
            body.state = state;
            body.target.set(objectOf(world, target));
            body.age = age;
        }

        return ObjectStates::Read::Done;
    }

    const uint32_t created = in.get<uint32_t>();
    const uint16_t shooter = in.get<uint16_t>();
    const sim::Collision collision = getCollision(in, lagSteps, true);
    const int32_t targetDistance = in.get<int32_t>();
    const uint32_t owner = in.get<uint32_t>();
    const uint8_t slot = in.get<uint8_t>();
    const uint8_t state = in.get<uint8_t>();
    const int16_t terrainIn = in.get<int16_t>();
    const int16_t age = in.get<int16_t>();
    const int16_t holdHeight = in.get<int16_t>();
    SimObject* target = nullptr;

    if ((state & sim::GuidedBody::kAtPoint) == 0)
    {
        target = objectOf(world, in.get<uint32_t>());
    }
    else
    {
        const int32_t x = in.get<int32_t>();
        const int32_t z = in.get<int32_t>();

        if (!in.failed() && isWeapon(world, slot) && world.groundStore != nullptr)
        {
            target = sim::heldGroundObject(world, sim::findNearestGround(world.groundStore->cells, world.game.kinds, z,
                                                                         x, kTargetPointReach, 0, 0));
        }
    }

    if (in.failed() || !isWeapon(world, slot) || target == nullptr)
    {
        return ObjectStates::Read::Refused;
    }

    setCommon(world, body, c);
    body.created = created;
    body.shooterId = shooter;
    body.collision = collision;
    body.targetDistance = targetDistance;
    body.weaponType = slot;
    body.state = state;
    body.terrainIn = terrainIn;
    body.age = age;
    body.holdHeight = holdHeight;
    body.target.set(target);
    body.owner.set(objectOf(world, owner));
    body.stateRead(world);

    return ObjectStates::Read::Done;
}

void putEffect(const sim::Effect& effect, ByteWriter& out)
{
    out.put<int16_t>(low16(effect.age));
    out.put<int16_t>(low16(effect.lifetime));
    out.put<int16_t>(low16(effect.scale));
    out.put<int16_t>(low16(effect.drag));
    put(out, effect.velocityFine);
}

ObjectStates::Read readEffect(const World& world, sim::Effect& effect, const Common& c, ByteReader& in)
{
    if (c.has(sim::kStateIdentity))
    {
        const uint32_t created = in.get<uint32_t>();
        const int16_t age = in.get<int16_t>();
        const int16_t lifetime = in.get<int16_t>();
        const int16_t scale = in.get<int16_t>();
        const int16_t drag = in.get<int16_t>();
        const Vector3i velocityFine = getVector3i(in);

        if (in.failed())
        {
            return ObjectStates::Read::Refused;
        }

        effect.created = created;
        effect.age = age;
        effect.lifetime = lifetime;
        effect.scale = scale;
        effect.drag = drag;
        effect.velocityFine = velocityFine;
    }

    if (in.failed())
    {
        return ObjectStates::Read::Refused;
    }

    setCommon(world, effect, c);

    if (c.has(sim::kStateIdentity))
    {
        // It ends here by its own time.
        effect.flags &= ~uint32_t{sim::kObjectNotRemovable};
    }

    return ObjectStates::Read::Done;
}

ObjectStates::Read readSeat(const World& world, sim::EjectionSeat& seat, const Common& c, ByteReader& in)
{
    const uint32_t created = c.has(sim::kStateIdentity) ? in.get<uint32_t>() : seat.created;

    if (in.failed())
    {
        return ObjectStates::Read::Refused;
    }

    setCommon(world, seat, c);

    if (c.has(sim::kStateIdentity))
    {
        seat.created = created;
        seat.stateRead();
    }

    return ObjectStates::Read::Done;
}

struct StationRead
{
    uint8_t weapon = 0;
    int16_t count = 0;
};

ObjectStates::Read readAircraft(const World& world, sim::RemoteAircraft& aircraft, const Common& c, ByteReader& in,
                                int32_t lagSteps)
{
    const data::SimTables& tables = world.game.tables;
    const bool whole = c.has(sim::kStateIdentity);
    uint32_t created = 0;
    uint8_t number = 0;
    uint8_t type = 0;
    std::array<char, sim::Aircraft::kNameLength> name{};
    size_t nameLength = 0;

    if (whole)
    {
        created = in.get<uint32_t>();
        number = in.get<uint8_t>();
        type = in.get<uint8_t>();

        const uint16_t length = in.get<uint16_t>();

        for (const uint8_t c8 : in.take(length))
        {
            if (nameLength < name.size())
            {
                name[nameLength++] = static_cast<char>(c8);
            }
        }
    }

    const bool switched = c.has(sim::kStateSwitches);
    const uint8_t switchesOn = switched ? in.get<uint8_t>() : uint8_t{0};
    const uint8_t pilot = switched ? in.get<uint8_t>() : uint8_t{0};
    const bool stocked = c.has(sim::kStateStations);
    const uint16_t mask = stocked ? in.get<uint16_t>() : uint16_t{0};
    std::array<StationRead, sim::Stations::kCount> stations{};

    for (size_t i = 0; i < stations.size(); ++i)
    {
        if (((mask >> i) & 1) != 0)
        {
            stations[i].weapon = in.get<uint8_t>();
            stations[i].count = in.get<int16_t>();
        }
    }

    // A whole state has its place in the common parts.
    const bool placedShort = !whole && c.has(sim::kStatePoseShort);
    const bool placedWhole = !whole && !placedShort && c.has(sim::kStatePoseWhole);
    Angles angles;
    Vector3i position{};
    Vector3s place{};
    Vector3s velocity{};
    int16_t alpha = aircraft.alpha;

    if (placedShort || placedWhole)
    {
        angles = getAngles(in);
    }

    if (placedWhole)
    {
        position = getVector3i(in);
    }

    if (placedShort)
    {
        place = getVector3s(in);
        velocity = getVector3s(in);

        if ((aircraft.flags & sim::kObjectPlayer) == 0)
        {
            alpha = in.get<int16_t>();
        }
    }

    if (in.failed() || (whole && type >= tables.aircraftTypes.size()))
    {
        return ObjectStates::Read::Refused;
    }

    setCommon(world, aircraft, c);

    if (whole)
    {
        aircraft.created = created;
        aircraft.number = number;
        aircraft.typeIndex = type;

        if (nameLength != 0 && name[0] != '\0')
        {
            aircraft.setName({name.data(), nameLength});
        }

        aircraft.state.position = aircraft.pose.position;
        aircraft.state.velocity = aircraft.velocity;
        aircraft.state.axis = {aircraft.pose.axes.axis[0], aircraft.pose.axes.axis[1]};
    }

    if (switched)
    {
        if (whole)
        {
            aircraft.switches.reset(switchesOn, world.clock, tables.switchTravel);
        }
        else
        {
            aircraft.switches.moveAll(switchesOn, world.clock, tables.switchTravel);
        }

        if ((pilot & kPilotOut) != 0)
        {
            aircraft.flightFlags |= sim::kFlightPilotOut;
        }
    }

    if ((mask & 1) != 0)
    {
        aircraft.stations.gunFired = x86::add(world.clock, 1u); // the picture shows the gun firing
    }

    for (size_t i = 0; i < stations.size(); ++i)
    {
        if (((mask >> i) & 1) != 0)
        {
            const uint8_t weapon = stations[i].weapon;

            aircraft.stations.station[i] = {isWeapon(world, weapon) ? int32_t{weapon} : -1, stations[i].count};
        }
    }

    if (placedShort || placedWhole)
    {
        const fixed::Axes axes = axesOf(world, angles);

        aircraft.state.axis = {axes.axis[0], axes.axis[1]};
    }

    if (placedWhole)
    {
        aircraft.state.position = position;
    }

    if (placedShort)
    {
        Vector3i& at = aircraft.state.position;

        at = {withLow(at.x, place.x), withLow(at.y, place.y), withLow(at.z, place.z)};
        aircraft.state.velocity = velocity;
        aircraft.speed = low16(static_cast<int32_t>(fixed::length(velocity)));
        aircraft.alpha = alpha;
    }

    aircraft.stateRead(lagSteps);

    return ObjectStates::Read::Done;
}

ObjectStates::Read readInto(World& world, SimObject& object, const Common& c, ByteReader& in, int32_t lagSteps)
{
    if (object.remoteAircraft() != nullptr)
    {
        return readAircraft(world, static_cast<sim::RemoteAircraft&>(object), c, in, lagSteps);
    }

    if (sim::GroundObject* const unit = object.groundObject(); unit != nullptr && unit->isUnit())
    {
        return readUnit(world, *unit, c, in);
    }

    if (const sim::Weapon* const weapon = object.weapon())
    {
        return weapon->shell() != nullptr ? readShell(world, static_cast<sim::Shell&>(object), c, in, lagSteps)
               : weapon->dropBody() != nullptr
                   ? readDropBody(world, static_cast<sim::DropBody&>(object), c, in, lagSteps)
                   : readGuidedBody(world, static_cast<sim::GuidedBody&>(object), c, in, lagSteps);
    }

    if (object.effect() != nullptr)
    {
        return readEffect(world, static_cast<sim::Effect&>(object), c, in);
    }

    if (object.ejectionSeat() != nullptr)
    {
        return readSeat(world, static_cast<sim::EjectionSeat&>(object), c, in);
    }

    return ObjectStates::Read::Refused;
}

// An empty object of a class another computer sends.
SimObject* emptyOf(World& world, uint16_t objectClass)
{
    const auto begun = [&world](auto* object) -> SimObject*
    {
        if (object != nullptr)
        {
            object->begin(world);
        }

        return object;
    };

    switch (objectClass)
    {
    case data::kDebriefPlayer:
    case data::kDebriefAiAircraft:
        return world.newRemoteAircraft();

    case data::kDebriefMissile:
        return begun(world.newGuidedBody());

    case data::kDebriefBomb:
        return begun(world.newDropBody());

    case data::kDebriefShell:
        return begun(world.newShell());

    case data::kDebriefEffect:
    case data::kDebriefDroppedStore:
    {
        sim::Effect* const effect = world.newEffect();

        if (effect != nullptr)
        {
            effect->begin(world);
            effect->droppedStore = objectClass == data::kDebriefDroppedStore;
        }

        return effect;
    }

    case data::kDebriefEjectionSeat:
        return begun(world.newSeat());

    case data::kDebriefLauncher:
    case data::kDebriefCombatUnit:
    case data::kDebriefTrackRadar:
    case data::kDebriefLauncherRadar:
    case data::kDebriefSearchRadar:
    case data::kDebriefSearchTrackRadar:
    case data::kDebriefEarlyWarningRadar:
    {
        sim::GroundObject* const unit = world.newGroundObject();

        if (unit != nullptr)
        {
            unit->unitClass = sim::GroundClass::Remote;
        }

        return unit;
    }

    default:
        return nullptr;
    }
}
} // namespace

void ObjectStates::writeAircraft(World& world, sim::Aircraft& aircraft, ByteWriter& out)
{
    // What the steps have changed since is asked for with the rest.
    uint8_t parts = aircraft.changed;
    uint16_t stations = static_cast<uint16_t>(aircraft.stations.emptied & kStationBits);

    if ((parts & sim::kStateStations) != 0)
    {
        stations = kStationBits;
    }
    else if (stations != 0)
    {
        parts |= sim::kStateStations;
    }

    if ((aircraft.switches.moving & sim::Switches::kChanged) != 0 || aircraft.pilotOutToSend)
    {
        parts |= sim::kStateSwitches;
    }

    constexpr uint8_t kEcmChanges = sim::kEcmPodChanged | sim::kEcmKeyChanged;

    if ((aircraft.ecm & kEcmChanges) != 0)
    {
        aircraft.ecm = static_cast<uint8_t>(aircraft.ecm & sim::kEcmLevel);
        parts |= sim::kStateEcm;
    }

    const uint8_t pilot = aircraft.pilotOutToSend ? kPilotOut : uint8_t{0};

    aircraft.stations.emptied = 0;
    aircraft.switches.moving = static_cast<uint16_t>(aircraft.switches.moving & ~sim::Switches::kChanged);

    putCommon(world, aircraft, parts, out);

    const bool whole = (parts & sim::kStateIdentity) != 0;

    if (whole)
    {
        out.put<uint32_t>(aircraft.created);
        aircraft.flags |= sim::kObjectSent;
        out.put<uint8_t>(aircraft.number);
        out.put<uint8_t>(static_cast<uint8_t>(aircraft.typeIndex));

        const std::string_view name = aircraft.nameText();

        out.put<uint16_t>(static_cast<uint16_t>(name.size()));

        for (const char letter : name)
        {
            out.put<uint8_t>(static_cast<uint8_t>(letter));
        }
    }

    if ((parts & sim::kStateSwitches) != 0)
    {
        out.put<uint8_t>(low8(aircraft.switches.on));
        out.put<uint8_t>(pilot);
        aircraft.pilotOutToSend = false;
    }

    if ((parts & sim::kStateStations) != 0)
    {
        out.put<uint16_t>(stations);

        for (size_t i = 0; i < aircraft.stations.station.size(); ++i)
        {
            if (((stations >> i) & 1) != 0)
            {
                const sim::Station& station = aircraft.stations.station[i];

                out.put<uint8_t>(station.weapon < 0 ? uint8_t{0} : low8(station.weapon));
                out.put<int16_t>(station.count);
            }
        }
    }

    if (!whole && (parts & (sim::kStatePoseShort | sim::kStatePoseWhole)) != 0)
    {
        put(out, anglesOf(world, aircraft.pose.axes));

        const Vector3i& at = aircraft.pose.position;

        if ((parts & sim::kStatePoseShort) == 0)
        {
            put(out, at);
        }
        else
        {
            put(out, Vector3s{low16(at.x), low16(at.y), low16(at.z)});
            put(out, aircraft.velocity);

            if ((aircraft.flags & sim::kObjectPlayer) == 0)
            {
                out.put<int16_t>(aircraft.alpha);
            }
        }
    }

    if (poseClock_ != world.clock)
    {
        poseClock_ = world.clock;

        if (--poseIn_ < 0)
        {
            poseIn_ = kHeadingPlaces - 1;
        }
    }

    aircraft.changed = poseIn_ == 0 ? sim::kStatePoseWhole : sim::kStatePoseShort;
}

bool ObjectStates::write(World& world, SimObject& object, ByteWriter& out)
{
    if (out.left() < kMostBytes)
    {
        return false;
    }

    if (sim::Aircraft* const aircraft = sim::asAircraft(&object))
    {
        writeAircraft(world, *aircraft, out);
        return true;
    }

    const uint8_t parts = object.changed;

    putCommon(world, object, parts, out);

    const bool whole = (parts & sim::kStateIdentity) != 0;

    if (const sim::GroundObject* const ground = object.groundObject())
    {
        if (whole && ground->isUnit())
        {
            object.flags |= sim::kObjectSent;
            out.put<uint8_t>(ground->type);
        }
    }
    else if (const sim::Weapon* const weapon = object.weapon())
    {
        if (whole)
        {
            out.put<uint32_t>(weapon->created);
        }

        if (const sim::GuidedBody* const guided = weapon->guidedBody())
        {
            putGuidedBody(*guided, parts, out);
        }
        else if (whole && weapon->shell() != nullptr)
        {
            putShell(*weapon->shell(), out);
        }
        else if (whole && weapon->dropBody() != nullptr)
        {
            putDropBody(*weapon->dropBody(), out);
        }
    }
    else if (whole && object.effect() != nullptr)
    {
        out.put<uint32_t>(object.effect()->created);
        putEffect(*object.effect(), out);
    }
    else if (whole && object.ejectionSeat() != nullptr)
    {
        out.put<uint32_t>(object.ejectionSeat()->created);
    }

    object.changed = 0;

    return true;
}

ObjectStates::Read ObjectStates::read(World& world, SimObject& object, ByteReader& in, int32_t lagSteps)
{
    const Common c = getCommon(in);

    if (in.failed())
    {
        return Read::Refused;
    }

    if (c.parts == 0)
    {
        return Read::Gone;
    }

    if (!c.inTables(world))
    {
        return Read::Refused;
    }

    return readInto(world, object, c, in, lagSteps);
}

SimObject* ObjectStates::make(World& world, ByteReader& in, int32_t lagSteps)
{
    const Common c = getCommon(in);

    if (in.failed() || c.parts != sim::kStateAll || !c.inTables(world))
    {
        return nullptr;
    }

    SimObject* const object = emptyOf(world, static_cast<uint16_t>(data::kDebriefObject | c.objectClass));

    if (object == nullptr)
    {
        return nullptr;
    }

    if (readInto(world, *object, c, in, lagSteps) != Read::Done)
    {
        object->flags = 0; // the slot is free again

        if (object->groundObject() != nullptr)
        {
            --world.groundStore->objectCount; // (the last given: these are not asked whether they are free)
        }

        return nullptr;
    }

    // A guided object of another computer's aircraft: the views that follow its owner's releases are told, as the
    // original's reader tells them (not of a dropped one, of which only its release at its own computer tells).
    if (const sim::Weapon* const weapon = object->weapon(); weapon != nullptr && weapon->guidedBody() != nullptr)
    {
        const SimObject* const owner = static_cast<const sim::GuidedBody&>(*object).owner.get();

        if (world.viewKeys != nullptr && owner != nullptr)
        {
            world.viewKeys->weaponReleased(world, *owner, *object);
        }
    }

    if (object->effect() != nullptr && object->kind == sim::kKindDecoy)
    {
        if (sim::Trail* const trail = world.newTrail())
        {
            trail->make(world, object, kDecoyTrailColour, kDecoyTrailWidthShift, kDecoyTrailWidth, kDecoyTrailFlags);
            world.objects.add(*trail);
        }
    }

    return object;
}

} // namespace reborn::net
