#include "sim/Hits.h"

#include "core/X86.h"
#include "sim/Aircraft.h"
#include "sim/Effect.h"
#include "sim/GroundObjects.h"
#include "sim/MapCells.h"
#include "sim/Trail.h"
#include "sim/World.h"

namespace reborn::sim
{

using namespace core;
using namespace core::fixed;

namespace
{
// The effects' kinds.
constexpr uint32_t kPuff = 0x104;         // a shell in the air
constexpr uint32_t kBurst = 0x105;        // a bomblet, a runway bomb
constexpr uint32_t kMissileBlast = 0x106; // a missile on the ground; a destroyed object's explosion
constexpr uint32_t kShipBlast = 0x107;    // a destroyed ship's explosion
constexpr uint32_t kFlash = 0x10A;        // a missile at an aircraft
constexpr uint32_t kPiece = 0x10B;        // a piece torn off
constexpr uint32_t kBlast = 0x10C;        // a bomb, a rocket
constexpr uint32_t kGroundFlash = 0x10D;  // a shell low over the ground, a small runway bomb
constexpr uint32_t kSpreadFire = 0x111;   // an incendiary bomb
constexpr uint32_t kBurning = 0x112;      // a burning object
constexpr uint32_t kAircraftFire = 0x136; // fire at an aircraft hit

constexpr int32_t kNeverMoves = Effect::kNeverMoves;
constexpr int32_t kPieceDrag = 0xCCC;
constexpr int32_t kFullScale = 14;                // a scale's 1 is 1 << 14
constexpr int32_t kShellInAir = 0x280;            // from this height on a shell's puff is in the air
constexpr int32_t kBlastOnGround = 0xC80;         // a blast up to this height is on the ground
constexpr int32_t kFullBlastDamage = 0x5DC;       // a blast's scale: its damage of this
constexpr int32_t kFullFragmentsRadius = 0x4B;    // a rocket's: its radius of this
constexpr int32_t kFullBombletRadius = 100;       // a bomblet's: its radius of this
constexpr int32_t kSmallPenetrator = 100;         // the damage up to which a runway bomb's flash is small
constexpr int32_t kLongestScaledAircraft = 0x780; // the half length up to which an aircraft's fire is scaled by it
constexpr int32_t kOwnCrashDamage = 1000;         // the player hit by its own aircraft's explosion

// An aircraft's destruction: its smoke trail's and its pieces' trails' colour, width's shift and width.
constexpr uint8_t kSmokeColour = 8;
constexpr uint8_t kSmokeWidthShift = 1;
constexpr int32_t kSmokeWidth = 4;
constexpr uint8_t kPieceColour = 7;
constexpr uint8_t kPieceWidthShift = 4;
constexpr int32_t kPieceWidth = 0x10;
constexpr int32_t kPieceSteps = 0x1E0;

constexpr uint32_t kRunwayKind = 0x148;
constexpr int32_t kRunwayHeldDemo = 0xF00; // the steps a runway hit is busy: in the FM10 files, and after them
constexpr int32_t kRunwayHeld = 0x2580;
constexpr uint16_t kKindShip = 0x200;      // the kind's flags: a ship
constexpr uint16_t kKindTarget = 0x8;      // the kind's flags: a target by itself (the debriefing tells it)
constexpr uint16_t kKindBurns = 0x400;     // it burns before it explodes
constexpr uint8_t kRecordDestroyed = 0x80; // a unit record destroyed
constexpr uint32_t kDestructionDelay = 2;
constexpr int32_t kSmallObject = 0x3C;   // the radius up to which a destruction's effects are scaled by it
constexpr int32_t kPlumeAge = 0x10;      // a plume's first age
constexpr int32_t kShipPlumeAge = -0x80; // a ship's: 8 s later

const data::ObjectKind& kindOf(const World& world, uint32_t kind)
{
    static const data::ObjectKind none{};

    return kind < world.game.kinds.size() ? world.game.kinds[kind] : none;
}

void addStill(World& world, uint32_t kind, const Vector3i& at, int32_t steps, int32_t scale)
{
    if (Effect* effect = world.newEffect())
    {
        effect->makeStill(world, kind, at, steps, scale);
        world.objects.add(*effect);
    }
}

void addMoving(World& world, uint32_t kind, const Vector3i& at, const Vector3s& velocity, int32_t steps, int32_t drag,
               int32_t scale)
{
    if (Effect* effect = world.newEffect())
    {
        effect->makeMoving(world, kind, at, velocity, steps, drag, scale);
        world.objects.add(*effect);
    }
}

// A piece torn off the object: from its place with its velocity and a random part, up to 100 each way along x and z
// and half `upSpread` along y (the generator asked for z, y, x).
void addPiece(World& world, const SimObject& object, int32_t upSpread, int32_t steps)
{
    const auto draw = [&world](int32_t spread)
    { return x86::sub(int32_t{static_cast<int16_t>(world.random.draw(spread))}, spread / 2); };
    const int32_t z = draw(200);
    const int32_t y = draw(upSpread);
    const int32_t x = draw(200);
    const Vector3s velocity{static_cast<int16_t>(object.velocity.x + x), static_cast<int16_t>(object.velocity.y + y),
                            static_cast<int16_t>(object.velocity.z + z)};

    addMoving(world, kPiece, object.pose.position, velocity, steps, kPieceDrag, 0);
}

// `value` of `whole` as a scale; from `whole` on 0: drawn as the model is.
int32_t scaleOf(int32_t value, int32_t whole)
{
    return value < whole ? x86::idiv(x86::Dividend<int32_t>{x86::shl(value, kFullScale)}, whole).quotient : 0;
}

// The warhead's effects; the sound's number (0: none).
uint8_t addEffects(World& world, const SimObject& source, Vector3i& at, const data::Warhead& warhead,
                   const SimObject* hit)
{
    switch (warhead.kind)
    {
    case kWarheadShell:
    case kWarheadHeavyShell:
        if (hit != nullptr)
        {
            addPiece(world, *hit, 100, 0x50);
        }

        if (at.y < kShellInAir)
        {
            addStill(world, kGroundFlash, at, 0x20, 0);
        }
        else
        {
            addStill(world, kPuff, at, 4, 0);
        }

        return kSoundSmallHit;

    case kWarheadAirToAir:
    case kWarheadAirToAir4:
        addStill(world, kFlash, at, 0xB0, 0);

        if (hit != nullptr)
        {
            addMoving(world, kAircraftFire, hit->pose.position, hit->velocity, 0x18, kNeverMoves, 0);

            for (int32_t i = 0; i < 4; ++i)
            {
                addPiece(world, *hit, 200, 0xA0);
            }
        }

        return kSoundMissileHit;

    case kWarheadBlast:
        if (at.y <= kBlastOnGround)
        {
            at.y = 0;
        }

        addStill(world, source.isMissile() ? kMissileBlast : kBlast, at, 0xD8,
                 scaleOf(warhead.damage, kFullBlastDamage));

        return kSoundBlast;

    case kWarheadFragmentation:
        addStill(world, kBlast, at, 0x100, scaleOf(warhead.radius, kFullFragmentsRadius));
        return kSoundSmallHit;

    case kWarheadPenetrating:
        if (warhead.damage <= kSmallPenetrator)
        {
            addStill(world, kGroundFlash, at, 0xE0, 0);
        }
        else
        {
            addStill(world, kBurst, at, 0x20, 0);
        }

        return kSoundBlast;

    case kWarheadIncendiary:
        if (Effect* effect = world.newEffect())
        {
            const Vector3s& nose = source.pose.axes.axis[0];

            effect->makeAlong(world, kSpreadFire, {at.x, 0, at.z}, 0, {nose.x, 0, nose.z}, 0xA0, 0);
            world.objects.add(*effect);
        }

        return kSoundBlast;

    case kWarheadBomblet:
        addStill(world, kBurst, at, 0x20, scaleOf(warhead.radius, kFullBombletRadius));
        return kSoundBlast;

    case kWarheadAircraft:
    {
        // At the source, whatever the point; its size by the whole kind's half length.
        const int32_t halfLength = kindOf(world, source.kind).halfLength;
        const int32_t scale = halfLength <= kLongestScaledAircraft ? x86::mul(halfLength, 4) : 0;

        addStill(world, kFlash, source.pose.position, 0x130, 0);

        if (source.health > 0)
        {
            addStill(world, kBurning, source.pose.position, 0x18, scale);
        }
        else
        {
            addMoving(world, kBurning, source.pose.position, source.velocity, 0x18, kNeverMoves, scale);
        }

        return kSoundSmallHit;
    }

    default:
        return 0;
    }
}

// The hit's sound: heard up to a distance by its damage, halved for every halving of the distance down to twice the
// damage.
void queueSound(World& world, const Vector3i& at, int32_t damage, uint8_t sound)
{
    const Vector3i away = sub(at, world.player.pose.position);
    int32_t distance = x86::sar(approxLength3(away.x, away.y, away.z), 11);
    const int32_t twice = x86::mul(damage, 2);

    if (x86::sar(distance, 4) >= twice)
    {
        return;
    }

    uint8_t halvings = 0;

    while (twice < distance)
    {
        distance = x86::sar(distance, 1);
        ++halvings;
    }

    world.sounds.queue(sound, halvings);
}

// An aircraft's health is gone: its destruction begins 2 steps later (the one place it starts from).
void aircraftDestroyed(World& world, const SimObject& object)
{
    AircraftDestructionEvent* event = world.newAircraftDestruction();

    if (event == nullptr)
    {
        return; // no store: counted
    }

    event->going = true;
    event->aircraft = object.id;
    event->stage = AircraftDestructionEvent::kFire;
    world.events.schedule(*event, kDestructionDelay, world.clock);
}

// The stage a ground object's destruction starts at: the incendiary's waits, a kind that burns starts with the fire.
uint8_t firstStage(const World& world, const SimObject& object, int16_t warheadKind)
{
    if (warheadKind == kWarheadIncendiary)
    {
        return DestructionEvent::kWait;
    }

    return (kindOf(world, object.kind).flags & kKindBurns) != 0 ? DestructionEvent::kFire
                                                                : DestructionEvent::kExplosion;
}

void beginDestruction(World& world, GroundObject& object, uint8_t stage)
{
    DestructionEvent* event = world.newDestruction();

    if (event == nullptr)
    {
        return; // this code's limit: the object stays as it is, without health (counted)
    }

    holdGroundObject(object);
    event->object = &object;

    // A player joining a network game is told of what was hit before: the wreck alone.
    event->stage = world.networkOn() && !world.networkRunning() ? uint8_t{DestructionEvent::kWreck} : stage;
    world.events.schedule(*event, kDestructionDelay, world.clock);
}
} // namespace

void HitStore::reset()
{
    mapHitCount = 0;
    craterCount = 0;

    for (DestructionEvent& event : destructions)
    {
        event.object = nullptr;
    }

    for (AircraftDestructionEvent& event : aircraftDestructions)
    {
        event.going = false;
    }

    plumes.reset();
    seats.reset();
}

void explode(World& world, SimObject& source, Vector3i& at, const data::Warhead& warhead, SimObject* hit)
{
    if (warhead.damage <= 0)
    {
        return;
    }

    const uint8_t sound = addEffects(world, source, at, warhead, hit);

    if (sound != 0)
    {
        queueSound(world, at, warhead.damage, sound);
    }

    const uint16_t wreck = kindOf(world, source.kind & 0x1FF).wreck;

    if (x86::sar(at.y, 5) < warhead.radius && wreck != 0)
    {
        // At the source, not at the point; facing heading 0 (the original's: what its memory held, trace.md).
        const Vector3i& place = source.pose.position;

        if (world.groundStore != nullptr)
        {
            const int32_t height = world.ground != nullptr ? world.ground->height(place.z, place.x).height : 0;

            world.groundStore->cells.addObject(wreck, place, 0, height);
        }

        world.keepCrater({wreck, place, 0, world.clock});
    }

    if ((source.flags & kObjectRemote) != 0)
    {
        return;
    }

    NetworkGame* const network = world.networkRunning() ? world.network : nullptr;

    if (network != nullptr)
    {
        network->wentOff(source);
    }

    world.debrief(data::kDebriefExploded | data::kDebriefWithId, source);

    if (hit != nullptr && (hit->flags & kObjectOnGround) == 0)
    {
        damageObject(world, *hit, warhead.damage, source.id);

        if (network != nullptr)
        {
            network->damaged(*hit, warhead.damage, source.id);
        }

        return;
    }

    if (network != nullptr)
    {
        network->damagedAround(at, warhead, source.id);
    }

    damageAround(world, at, warhead, source.id);
    world.keepMapHit({at, warhead.damage, warhead.radius, world.clock});

    for (SimObject* object = world.objects.first(); object != nullptr; object = object->next())
    {
        if ((object->flags & kObjectMoving) == 0 || (object->flags & kObjectAircraft) == 0 || object->health <= 0)
        {
            continue;
        }

        const Vector3i away = sub(object->pose.position, at);

        if (approxLength3(away.x, away.y, away.z) >= x86::mul(int32_t{warhead.radius} + 10, 0x20))
        {
            continue;
        }

        const bool own = &source == &world.player && object == &source;
        const int16_t damage = own ? int16_t{kOwnCrashDamage} : warhead.damage;

        damageObject(world, *object, damage, source.id);

        if (network != nullptr)
        {
            network->damaged(*object, damage, source.id);
        }
    }
}

void damageObject(World& world, SimObject& object, int32_t damage, uint16_t fromId)
{
    if (object.health <= 0)
    {
        world.debrief(data::kDebriefHitWreck, object);
        return;
    }

    object.health = x86::sub(object.health, damage);

    if (object.health > 0)
    {
        world.messages.send({0, object.id, kMessageDamaged, static_cast<int16_t>(damage)});
        world.debrief(data::kDebriefHit | data::kDebriefWithId | data::kDebriefDamaged, object, fromId);

        return;
    }

    if ((object.flags & kObjectAircraft) != 0)
    {
        aircraftDestroyed(world, object);
    }

    if (world.objects.isOwn(object.id))
    {
        world.messages.send({0, object.id, kMessageDestroyed, 0});
    }
    else
    {
        // Another computer's (a network game): its own computer lets it fall.
        object.flags &= ~kDestroyedClears;
    }

    world.debrief(data::kDebriefHit | data::kDebriefWithId | data::kDebriefDestroyed, object, fromId);
}

void damageAround(World& world, const Vector3i& at, const data::Warhead& warhead, uint16_t fromId)
{
    if (world.groundStore == nullptr)
    {
        return;
    }

    const int32_t reach = warhead.radius;
    bool anyHit = false;
    GroundQuery query(world.groundStore->cells, world.game.kinds, at, x86::mul(reach + 200, 0x20), 0);

    while (query.next())
    {
        GroundObject* object = holdGroundObject(world, query);

        if (object == nullptr)
        {
            continue; // this code's limit (GroundStore::passingNotMade)
        }

        const Vector3i away = sub(object->pose.position, at);
        const int32_t radii = kindOf(world, object->kind & 0x1FF).radius + reach;

        if ((object->record.flags & kRecordDestroyed) != 0 ||
            approxLength3(away.x, 0, away.z) >= x86::mul(radii, 0x20) || object->health <= 0)
        {
            releaseGroundObject(*object);
            continue;
        }

        anyHit = true;
        object->health = x86::sub(object->health, int32_t{warhead.damage});

        if (object->kind == kRunwayKind)
        {
            const int32_t slot = world.airfields.nearest(object->pose.position);

            if (slot >= 0)
            {
                world.airfields.holdRunway(static_cast<size_t>(slot), world.clock,
                                           world.version == data::MissionVersion::FM10 ? kRunwayHeldDemo : kRunwayHeld);
            }
        }

        uint16_t what = data::kDebriefHitAround;

        if (object->health <= 0)
        {
            what |= data::kDebriefDestroyed;

            if ((object->flags & (kObjectSteps | kObjectFlightModel)) != 0)
            {
                world.messages.send({0, object->id, kMessageDestroyed, 0});
                what |= data::kDebriefWithId;
            }

            beginDestruction(world, *object, firstStage(world, *object, warhead.kind));
        }
        else
        {
            what |= data::kDebriefDamaged;

            if ((object->flags & kObjectSteps) != 0)
            {
                world.messages.send({0, object->id, kMessageDamaged, warhead.damage});
                what |= data::kDebriefWithId;
            }
        }

        if ((object->flags & kObjectMarked) != 0)
        {
            what |= data::kDebriefMarked;
        }
        else if ((kindOf(world, object->kind & 0x1FF).flags & kKindTarget) != 0)
        {
            what |= data::kDebriefTargetKind;
        }

        world.debrief(what, *object, fromId);
        releaseGroundObject(*object);
    }

    if (anyHit && world.networkOn() && world.network->isHost())
    {
        world.network->groundHit(at, warhead, fromId);
    }
}

uint32_t AircraftDestructionEvent::run(World& world)
{
    SimObject* object = world.objects.find(aircraft);
    const uint32_t delay = object != nullptr ? runStage(world, *object) : 0;

    going = delay != 0;

    return delay;
}

uint32_t AircraftDestructionEvent::runStage(World& world, SimObject& object)
{
    const int16_t halfLength = kindOf(world, object.kind).halfLength;
    Vector3i& at = object.pose.position;

    switch (stage++)
    {
    case kFire:
        addMoving(world, kBurning, at, object.velocity, 0x18, 0, x86::mul(int32_t{halfLength}, 2));

        if (SmokePlume* plume = world.newPlume())
        {
            plume->makeFollowing(world, &object, halfLength);
            world.objects.add(*plume);
        }

        return 0x30;

    case kSmoke:
    {
        // The more health it lost below 0, the sooner it explodes (by chance).
        const int32_t drawn = world.random.draw(x86::sub(int32_t{1}, object.health)) & 0xFFFF;
        int32_t wait = 15 - drawn;

        if (wait < 3)
        {
            wait = 2;
        }

        if (Trail* trail = world.newTrail())
        {
            // (The original asks for a missile's trail too: dropped at once, an aircraft is none.)
            trail->make(world, &object, kSmokeColour, kSmokeWidthShift, kSmokeWidth, kTrailMissile | kTrailShort);
            world.objects.add(*trail);
        }

        return static_cast<uint32_t>(wait) << 4;
    }

    case kExplosion:
        explode(world, object, at, world.game.weapons.crashWarhead, nullptr);
        addMoving(world, kBurning, at, object.velocity, 0x18, kNeverMoves,
                  halfLength > kLongestScaledAircraft ? 0 : x86::mul(int32_t{halfLength}, 8));

        return 0x14;

    case kPieces:
    {
        // Its four pieces fly off along its right, its nose, its left and its tail, by 1/256 of each axis.
        const Aircraft* own = asAircraft(&object);

        if (own == nullptr)
        {
            return 0; // (only an aircraft has this event)
        }

        const std::array<int16_t, data::kAircraftPieces>& kinds =
            world.game.tables.aircraftTypes[own->typeIndex].ai.pieceKinds;
        const Axes& axes = object.pose.axes;
        const Vector3s velocity = object.velocity;

        for (size_t i = 0; i < kinds.size(); ++i)
        {
            const Vector3s& axis = axes.axis[(i & 1) != 0 ? 0 : 2];

            const auto part = [i](int16_t from, int16_t axisPart)
            {
                const int16_t way = i < 2 ? axisPart : static_cast<int16_t>(-axisPart);

                return static_cast<int16_t>(from + x86::sar(int32_t{way}, 8));
            };

            Effect* piece = world.newEffect();

            if (piece != nullptr)
            {
                piece->makeMoving(world, static_cast<uint32_t>(int32_t{kinds[i]}), at,
                                  {part(velocity.x, axis.x), part(velocity.y, axis.y), part(velocity.z, axis.z)},
                                  kPieceSteps, kPieceDrag, 0);
                world.objects.add(*piece);
            }

            if (Trail* trail = world.newTrail())
            {
                trail->makeAt(world, piece, {0, 0, 0}, kPieceColour, kPieceWidthShift, kPieceWidth, kTrailShort);
                world.objects.add(*trail);
            }
        }

        // It leaves the world at this step's end.
        ++world.finishedCount;
        object.flags &= ~uint32_t{kObjectAlive};

        return 0;
    }

    default:
        return 0;
    }
}

uint32_t DestructionEvent::run(World& world)
{
    if (object == nullptr)
    {
        return 0;
    }

    const uint32_t delay = runStage(world);

    if (delay == 0)
    {
        // The original's slip: the object is never let go, so a map's object stays the ground object of its entry, the
        // wreck. (One whose entry is gone too is met by nothing any more: its slot is free again.)
        if (object->cellIndex < 0)
        {
            releaseGroundObject(*object);
        }

        object = nullptr;
    }

    return delay;
}

uint32_t DestructionEvent::runStage(World& world)
{
    const data::ObjectKind& kind = kindOf(world, object->kind & 0x1FF);
    const uint16_t wreck = kind.wreck;

    if (object->id != 0)
    {
        object->flags &= ~(kObjectAlive | kObjectNotRemovable);
        world.objects.remove(*object);
        object->record.flags = static_cast<uint8_t>(object->record.flags | kRecordDestroyed);
        object->record.kind = wreck;
        detachCell(world, *object);

        // (The original keeps its record for a flight saved as a mission; this program saves none.)
    }

    const Vector3i& at = object->pose.position;
    const int32_t size = kind.radius <= kSmallObject ? x86::shl(int32_t{kind.radius}, 8) : 0;
    const bool ship = (kind.flags & kKindShip) != 0;

    switch (stage++)
    {
    case kWait:
        return 0x18;

    case kFire:
        addStill(world, kBurning, at, 0x18, x86::sar(size, 1));
        return 0x14;

    case kPlume:
        if (SmokePlume* plume = world.newPlume())
        {
            plume->makeAt(world, at, x86::shl(int32_t{kind.radius}, 5), ship ? kShipPlumeAge : kPlumeAge);
            world.objects.add(*plume);
        }

        if (world.corrections.has(data::Correction::Destruction))
        {
            ++stage;
        }

        [[fallthrough]]; // the stage is the explosion's now: the next run makes a second one (corrected, the wreck)

    case kExplosion:
        if ((kind.flags & data::kKindDetailBits) != 0)
        {
            return 0xC;
        }

        addStill(world, ship ? kShipBlast : kMissileBlast, at, 0xD8, size);

        return 0x20;

    case kWreck:
        if (object->kind != wreck)
        {
            object->kind = wreck;

            if (wreck == 0)
            {
                leaveCell(world, *object);
            }
            else
            {
                updateCell(world, *object);
            }
        }

        return 0;

    default:
        return 0;
    }
}

} // namespace reborn::sim
