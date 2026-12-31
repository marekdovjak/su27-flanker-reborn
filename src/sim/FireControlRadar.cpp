// The fire control's radar modes (.claude/docs/avionics.md "The radar and the EOS"): the search and its contacts, the
// close combat's lock, the track, the ground radar's cursor and point.
#include "sim/FireControl.h"

#include "core/Pose.h"
#include "core/X86.h"
#include "sim/Effect.h"
#include "sim/GroundRay.h"
#include "sim/SeekerPick.h"
#include "sim/Sensors.h"
#include "sim/World.h"

namespace reborn::sim
{

using namespace core;
using namespace core::fixed;
using core::fixed::detail::cosine16;
using core::fixed::detail::magnitude;
using core::fixed::detail::sine16;
using x86::add;
using x86::mul;
using x86::neg;
using x86::sar;
using x86::shl;

namespace
{
constexpr uint32_t kLockPeriod = 0xF;   // a lock is taken only every 16th step
constexpr uint32_t kSightPeriod = 0x1F; // the ground between is looked at every 32nd
constexpr int16_t kCursorStepX = 0xE3;
constexpr int16_t kCursorStepY = 0x71;
constexpr int16_t kCursorLimitX = 0x555;
constexpr int16_t kCursorLimitY = 0x9C7;
constexpr int16_t kEosLowest = -0x1C7; // without the radar the search looks no lower
constexpr int16_t kGroundCursorStep = 4;
constexpr int16_t kGroundCursorTop = -0x8D;
constexpr int16_t kGroundCursorStart = -0x1C7;

constexpr int32_t kSearchNearest = 0x2580;
constexpr int32_t kEosNearest = 0x1900;
constexpr int32_t kTrackNearest = 0x12C0;
constexpr int32_t kSlowest = 0x28; // a slower or a faster target the radar does not see
constexpr int32_t kFastest = 0x514;
constexpr int32_t kLowest = 0x1E0; // nor one lower
constexpr int32_t kBlipScale = 0x493E;
constexpr int16_t kBeamFrom = 0xDAC; // a target's aspect beam-on, where the radar loses it (above FM11)
constexpr int16_t kBeamTo = 5000;
constexpr int16_t kTrackCone = 0x3FE9;
constexpr uint32_t kTrackPeriod = 0x20;
constexpr int16_t kEosTrackLowest = -0x2A9;
constexpr int32_t kEosFar = 96000; // farther the EOS alone gives no distance
constexpr uint16_t kRadarKindBits = 0xF;

constexpr int32_t kNoRange = 0x270FC; // the slant range of a nose that does not point at the ground, the longest
constexpr int32_t kRangeLevel = -0x35A;
constexpr int32_t kLockRadius = 32000; // the ground radar's object within this of its point
constexpr uint16_t kLockKindFlag = 0x200;

int32_t divide(int32_t a, int32_t b)
{
    return x86::idiv(x86::Dividend<int32_t>{a}, b).quotient;
}

// |value| in 16 bits (-0x8000 stays).
int16_t magnitude16(int16_t value)
{
    return static_cast<int16_t>(value < 0 ? -int32_t{value} : int32_t{value});
}

// value held within ±limit, compared in 32 bits.
int32_t within(int32_t value, int32_t limit)
{
    return value < -limit ? -limit : value > limit ? limit : value;
}

bool due(const World& world, uint32_t clock)
{
    return static_cast<int16_t>(static_cast<uint16_t>(world.clock) - static_cast<uint16_t>(clock)) > 0;
}

bool canSee(World& world, const SimObject& object)
{
    return lineOfSight(world, world.player.pose.position, object.pose.position);
}
} // namespace

void FireControl::radarStep(World& world)
{
    switch (radarMode)
    {
    case kRadarSearch:
        search(world);
        break;
    case kRadarCloseCombat:
        closeCombat(world);
        break;
    case kRadarTrack:
        track(world);
        break;
    case kRadarGroundStart:
        groundStart(world);
        break;
    case kRadarGroundCursor:
        groundCursor(world);
        break;
    case kRadarGroundLocked:
        groundLocked(world);
        break;
    default:
        break;
    }
}

void FireControl::search(World& world)
{
    if ((flags & kSearching) == 0 || (flags & kGunMode) != 0)
    {
        return;
    }

    PlayerInput& input = world.input;
    const data::PlayerRadar& radar = world.game.weapons.radar;

    if ((input.keys & kButtonContact) != 0)
    {
        currentContact = static_cast<int16_t>(currentContact + 1);
    }

    input.keys = static_cast<uint16_t>(input.keys & ~kButtonContact);

    if (contactCount <= currentContact)
    {
        currentContact = 0;
    }

    if ((input.keys & kButtonLock) != 0 && (world.clock & kLockPeriod) == 0 && contactCount > 0)
    {
        SimObject* const object = contacts[static_cast<size_t>(currentContact)].object.get();

        if (object != nullptr && (object->flags & kObjectAlive) != 0)
        {
            flags = static_cast<uint16_t>(flags | ((flags & kRadarSearching) != 0 ? kRadarOn : kEosOn));
            target.set(object);
            scanClock = world.clock;
            radarMode = kRadarTrack;
            contactCount = 0;
            currentContact = 0;
            setAimMode(world);

            for (int32_t i = 0; i < radar.contactLimit && i < static_cast<int32_t>(kMaxContacts); ++i)
            {
                contacts[static_cast<size_t>(i)].object.set(nullptr);
            }

            input.keys = static_cast<uint16_t>(input.keys & ~kButtonLock);
            world.player.hudSymbols |= kHudSymbolNoRange;

            if (world.version > data::MissionVersion::FM12)
            {
                directionTo(world, *target.get());
            }

            return;
        }
    }

    if ((input.buttons & kButtonCursors) != 0)
    {
        if ((input.buttons & kButtonCursorLeft) != 0)
        {
            cursorX = static_cast<int16_t>(cursorX - kCursorStepX);
        }

        if ((input.buttons & kButtonCursorRight) != 0)
        {
            cursorX = static_cast<int16_t>(cursorX + kCursorStepX);
        }

        if ((input.buttons & kButtonCursorUp) != 0)
        {
            cursorY = static_cast<int16_t>(cursorY - kCursorStepY);
        }

        if ((input.buttons & kButtonCursorDown) != 0)
        {
            cursorY = static_cast<int16_t>(cursorY + kCursorStepY);
        }

        input.buttons = static_cast<uint16_t>(input.buttons & ~kButtonCursors);
        cursorX = static_cast<int16_t>(within(cursorX, kCursorLimitX));
        cursorY = static_cast<int16_t>(within(cursorY, kCursorLimitY));
    }

    if ((flags & kRadarSearching) == 0 && cursorY < kEosLowest)
    {
        cursorY = kEosLowest;
    }

    if (!due(world, scanClock))
    {
        return;
    }

    const int32_t limit = radar.contactLimit < static_cast<int32_t>(kMaxContacts) ? radar.contactLimit
                                                                                  : static_cast<int32_t>(kMaxContacts);

    for (int32_t i = 0; i < limit; ++i)
    {
        contacts[static_cast<size_t>(i)].object.set(nullptr);
    }

    const bool byRadar = (flags & kRadarSearching) != 0;

    // The radar's zone keeps its height above the horizon: the cursor's elevation less the pitch, within the zone.
    const int32_t tilt =
        static_cast<int16_t>(within(x86::sub(int32_t{cursorY}, world.player.pitch), radar.searchHalfHeight));
    int16_t found = 0;

    // (Every moving object, the player's own aircraft too: the original's slip.)
    for (SimObject* object = world.objects.first(); object != nullptr && found < limit; object = object->next())
    {
        if ((object->flags & kObjectMoving) == 0)
        {
            continue;
        }

        directionTo(world, *object);

        Contact& contact = contacts[static_cast<size_t>(found)];
        int16_t blipX = 0;
        int16_t blipY = 0;

        if (byRadar ? !radarSees(world, *object, tilt, blipX, blipY) : !eosSees(world, *object, blipX, blipY))
        {
            continue;
        }

        if (byRadar)
        {
            world.messages.send({world.player.id, object->id, kMessageSearched, 0});
        }

        contact.object.set(object);
        contact.blipX = blipX;
        contact.blipY = blipY;
        found = static_cast<int16_t>(found + 1);
    }

    contactCount = found;
    scanClock = x86::add(world.clock, static_cast<uint32_t>(radar.searchPeriod));

    // The radar screen's contacts, which the original's search writes too (scene.md "The radar screen"). No step reads
    // them.
    world.radarScreenContacts.update(world);
}

bool FireControl::radarSees(World& world, const SimObject& object, int32_t tilt, int16_t& blipX, int16_t& blipY)
{
    const data::PlayerRadar& radar = world.game.weapons.radar;
    const int16_t halfWidth = static_cast<int16_t>(radar.searchHalfWidth >> 1);

    levelAngles(world);

    const int16_t across = static_cast<int16_t>(azimuth - cursorX);

    if ((object.flags & kObjectSeenByRadar) == 0 || magnitude16(across) > halfWidth)
    {
        return false;
    }

    const int32_t up = x86::sub(int32_t{elevation} - tilt, world.player.pitch);

    if ((up < 0 ? neg(up) : up) > radar.scanHalfHeight)
    {
        return false;
    }

    if (sim::radarReach(world, object, radar.searchRange, direction, false) < distance || distance < kSearchNearest ||
        object.speed < kSlowest || object.pose.position.y <= kLowest || object.speed > kFastest ||
        !canSee(world, object))
    {
        return false;
    }

    blipY = static_cast<int16_t>(sar(distance, 8));
    blipX = static_cast<int16_t>(divide(shl(int32_t{across}, 14), halfWidth));

    return true;
}

bool FireControl::eosSees(World& world, const SimObject& object, int16_t& blipX, int16_t& blipY)
{
    const data::PlayerRadar& radar = world.game.weapons.radar;
    const int16_t halfWidth = static_cast<int16_t>(radar.searchHalfWidth >> 1);

    bodyAngles(world);

    const int16_t across = static_cast<int16_t>(azimuth - cursorX);
    const int16_t up = static_cast<int16_t>(elevation - cursorY);

    if ((object.flags & kObjectSeenByInfrared) == 0 || distance > infraredRange(object, direction) ||
        distance < kEosNearest || magnitude16(across) > halfWidth || magnitude16(up) > radar.scanHalfHeight ||
        !canSee(world, object))
    {
        return false;
    }

    blipY = static_cast<int16_t>(divide(mul(int32_t{up}, kBlipScale), radar.scanHalfHeight));
    blipX = static_cast<int16_t>(divide(shl(int32_t{across}, 14), halfWidth));

    return true;
}

void FireControl::track(World& world)
{
    if ((flags & kSearching) == 0)
    {
        return;
    }

    const data::PlayerRadar& radar = world.game.weapons.radar;
    PlayerAircraft& player = world.player;

    const auto lost = [&]
    {
        eosOff(world);
        radarOff(world);
    };

    if (target.get() == nullptr || (target.get()->flags & kObjectAlive) == 0)
    {
        lost();
        return;
    }

    const bool lockKey = (world.input.keys & kButtonLock) != 0;

    world.input.keys = static_cast<uint16_t>(world.input.keys & ~kButtonLock);

    if (lockKey)
    {
        lost();
        return;
    }

    const SimObject& object = *target.get();

    directionTo(world, object);
    bodyAngles(world);

    if (magnitude16(azimuth) > radar.searchHalfWidth || elevation > radar.searchHalfHeight ||
        ((world.clock & kSightPeriod) == 0 && !canSee(world, object)))
    {
        lost();
        return;
    }

    const TrigTables& trig = world.game.trigTables();
    const Vector3s relative{static_cast<int16_t>(object.velocity.x - player.velocity.x),
                            static_cast<int16_t>(object.velocity.y - player.velocity.y),
                            static_cast<int16_t>(object.velocity.z - player.velocity.z)};

    closingSpeed = static_cast<int16_t>(dot14(relative, direction));
    crossingRate = static_cast<int16_t>(length(cross14(direction, relative)));
    crossingRate = static_cast<int16_t>(divide(shl(int32_t{crossingRate}, 14), distance));

    const int32_t c = cosine16(trig, player.heading);
    const int32_t s = sine16(trig, player.heading);
    const int32_t vx = object.velocity.x;
    const int32_t vz = object.velocity.z;

    aspect = static_cast<int16_t>(
        arctangent(trig, sar(mul(vx, s), 14) + sar(mul(vz, c), 14), sar(mul(vz, s), 14) - sar(mul(vx, c), 14)));

    if ((flags & kRadarSearching) != 0)
    {
        trackByRadar(world);
    }

    // The EOS beside it (the pick may have changed the target: its heat, its own range the one before's).
    const SimObject& followed = *target.get();

    if ((flags & kEosSearching) != 0 && (followed.flags & kObjectSeenByInfrared) != 0 &&
        infraredRange(followed, direction) > distance && elevation >= kEosTrackLowest)
    {
        flags = static_cast<uint16_t>(flags | kEosOn);

        if ((world.clock & kSightPeriod) == 0)
        {
            world.messages.send({player.id, followed.id, kMessageTracked, 0});
        }
    }
    else
    {
        flags = static_cast<uint16_t>(flags & ~kEosOn);
    }

    if (followed.side == player.side)
    {
        player.hudSymbols |= kHudSymbolOwnSide;
    }

    if ((flags & kSensorOn) == 0)
    {
        lost();
        return;
    }

    zoneAzimuth = static_cast<int16_t>(divide(shl(int32_t{azimuth}, 14), radar.searchHalfWidth));
    zoneElevation = static_cast<int16_t>(divide(shl(int32_t{elevation}, 14), radar.searchHalfHeight));

    if (((flags & kRadarOn) == 0 && distance > kEosFar) || followed.kind == kKindDecoyPuff ||
        followed.kind == kKindDecoy)
    {
        player.hudSymbols |= kHudSymbolNoRange;
        closingSpeed = 0;
        aspect = 0;
    }
}

void FireControl::trackByRadar(World& world)
{
    const data::PlayerRadar& radar = world.game.weapons.radar;
    const SimObject& object = *target.get();

    if (world.version > data::MissionVersion::FM11 && magnitude16(aspect) > kBeamFrom && magnitude16(aspect) < kBeamTo)
    {
        flags = static_cast<uint16_t>(flags & ~kRadarOn);
    }

    if (sim::radarReach(world, object, radar.trackRange, direction, true) < distance ||
        elevation < -int32_t{radar.searchHalfHeight} || distance < kTrackNearest || object.speed < kSlowest ||
        object.speed > kFastest || object.pose.position.y < kLowest)
    {
        flags = static_cast<uint16_t>(flags & ~kRadarOn);
        return;
    }

    if (!due(world, scanClock))
    {
        return;
    }

    scanClock = x86::add(world.clock, kTrackPeriod);

    SimObject* const picked =
        seekerPick(world, kObjectSeenByRadar, kTrackCone, distance, world.player, target.get(), direction);

    if (picked == nullptr)
    {
        flags = static_cast<uint16_t>(flags & ~kRadarOn);
        return;
    }

    if ((flags & kEosOn) == 0 || static_cast<int16_t>(world.random.draw(3)) == 0)
    {
        target.set(picked);
        flags = static_cast<uint16_t>(flags | kRadarOn);
    }

    world.messages.send(
        {world.player.id, target.id(), kMessageLocked, static_cast<int16_t>(radar.kind & kRadarKindBits)});
}

void FireControl::closeCombat(World& world)
{
    PlayerInput& input = world.input;

    if ((flags & kSearching) == 0 || (flags & kGunMode) != 0 || (input.keys & kButtonLock) == 0 ||
        (world.clock & kLockPeriod) != 0 || !due(world, scanClock))
    {
        return;
    }

    const data::PlayerRadar& radar = world.game.weapons.radar;

    // Every moving object, though one is locked already: the last that fits is kept (the original's slip; corrected,
    // the first, its speed within the search's bounds).
    const bool first = world.corrections.has(data::Correction::LockSearch);
    const auto speedFits = [first](int32_t speed)
    { return first ? speed >= kSlowest && speed <= kFastest : speed > kSlowest && speed < kFastest; };

    for (SimObject* object = world.objects.first(); object != nullptr; object = object->next())
    {
        if ((object->flags & kObjectMoving) == 0)
        {
            continue;
        }

        directionTo(world, *object);

        if (distance > radar.closeCombatRange || distance < kEosNearest)
        {
            continue;
        }

        bodyAngles(world);

        if (world.keys.masterMode == kMasterCloseCombat)
        {
            if (magnitude16(azimuth) > radar.closeCombatHalfWidth || elevation > radar.closeCombatTop ||
                elevation < radar.closeCombatBottom)
            {
                continue;
            }
        }
        else
        {
            if ((world.player.failures & kFailHelmet) != 0)
            {
                return;
            }

            const int16_t lookAzimuth = input.lookAzimuth;
            const int16_t lookElevation = input.lookElevation;

            if (magnitude16(lookAzimuth) > radar.helmetLookLimit ||
                magnitude16(lookElevation) > radar.helmetLookLimit ||
                magnitude(int32_t{azimuth} - lookAzimuth) > radar.helmetLockCone ||
                magnitude(int32_t{elevation} - lookElevation) > radar.helmetLockCone)
            {
                continue;
            }
        }

        if (!canSee(world, *object))
        {
            continue;
        }

        if ((flags & kRadarSearching) == 0)
        {
            if ((object->flags & kObjectSeenByInfrared) != 0)
            {
                flags = static_cast<uint16_t>(flags | kEosOn);
            }
        }
        else if ((object->flags & kObjectSeenByRadar) != 0 && speedFits(object->speed) &&
                 object->pose.position.y > kLowest)
        {
            flags = static_cast<uint16_t>(flags | kRadarOn);
        }

        if ((flags & kSensorOn) != 0)
        {
            target.set(object);
            radarMode = kRadarTrack;
            setAimMode(world);
            input.keys = static_cast<uint16_t>(input.keys & ~kButtonLock);
            world.player.hudSymbols |= kHudSymbolNoRange;

            if (first)
            {
                break;
            }
        }
    }

    scanClock = x86::add(world.clock, static_cast<uint32_t>(radar.closeCombatPeriod));
}

void FireControl::groundRangeAhead(const World& world)
{
    const PlayerAircraft& player = world.player;
    const int16_t down = player.pose.axes.axis[0].y;

    if (down > kRangeLevel)
    {
        distance = kNoRange;
        return;
    }

    distance = neg(divShift14WideShortDivisor(player.pose.position.y, down).value);

    if (distance > kNoRange)
    {
        distance = kNoRange;
    }
}

void FireControl::groundStart(World& world)
{
    groundStep = 2;
    cursorX = 0;
    cursorY = kGroundCursorStart;
    radarOff(world);
    radarMode = kRadarGroundCursor;
    groundCursor(world);
}

void FireControl::groundCursor(World& world)
{
    groundRangeAhead(world);

    if ((flags & kRadarSearching) == 0)
    {
        groundStep = 2;
        return;
    }

    if (groundStep == 0)
    {
        groundPointAngles(world);

        if (pointSeen == 0 && world.corrections.has(data::Correction::GroundPoint))
        {
            // The beam meets no ground: the original holds the point of the last time it did.
            groundStep = 1;

            return;
        }

        radarMode = kRadarGroundLocked;

        return;
    }

    const uint16_t buttons = world.input.buttons;

    if ((buttons & kButtonCursors) == 0)
    {
        return;
    }

    if ((buttons & kButtonCursorUp) != 0)
    {
        cursorY = static_cast<int16_t>(cursorY - kGroundCursorStep);
    }

    if ((buttons & kButtonCursorDown) != 0)
    {
        cursorY = static_cast<int16_t>(cursorY + kGroundCursorStep);
    }

    if ((buttons & kButtonCursorLeft) != 0)
    {
        cursorX = static_cast<int16_t>(cursorX - kGroundCursorStep);
    }

    if ((buttons & kButtonCursorRight) != 0)
    {
        cursorX = static_cast<int16_t>(cursorX + kGroundCursorStep);
    }

    const data::PlayerRadar& radar = world.game.weapons.radar;

    cursorX = groundStep == 2 ? int16_t{0} : static_cast<int16_t>(within(cursorX, radar.groundHalfWidth));

    if (cursorY < -int32_t{radar.groundHalfHeight})
    {
        cursorY = static_cast<int16_t>(-int32_t{radar.groundHalfHeight});
    }
    else if (cursorY > kGroundCursorTop)
    {
        cursorY = kGroundCursorTop;
    }

    groundPointAngles(world);
}

void FireControl::groundLocked(World& world)
{
    PlayerInput& input = world.input;
    const PlayerAircraft& player = world.player;
    const data::PlayerRadar& radar = world.game.weapons.radar;

    groundRangeAhead(world);
    groundPointAngles(world);

    if ((world.clock & kLockPeriod) == 0)
    {
        if (magnitude16(pointAzimuth) <= radar.groundHalfWidth &&
            magnitude16(pointElevation) <= radar.groundHalfHeight &&
            sim::lineOfSight(world, player.pose.position, point))
        {
            pointSeen = 1;
        }
        else
        {
            radarOff(world);
            pointSeen = 0;
        }
    }

    if ((flags & kRadarSearching) == 0)
    {
        groundStart(world);
        return;
    }

    if (groundStep != 0)
    {
        radarMode = kRadarGroundCursor;
        radarOff(world);

        return;
    }

    const bool lockKey = (input.keys & kButtonLock) != 0;

    input.keys = static_cast<uint16_t>(input.keys & ~kButtonLock);

    if ((flags & kRadarOn) != 0)
    {
        const SimObject* const object = target.get();

        if (object != nullptr)
        {
            point.x = object->pose.position.x;
            point.z = object->pose.position.z;
        }

        if (lockKey)
        {
            radarOff(world);
        }

        return;
    }

    if (lockKey)
    {
        GroundObject* object = nullptr;

        if (world.groundStore != nullptr)
        {
            object = heldGroundObject(world, findNearestGround(world.groundStore->cells, world.game.kinds, point.z,
                                                               point.x, kLockRadius, kLockKindFlag, 0));
        }

        target.set(object);

        if (object != nullptr)
        {
            flags = static_cast<uint16_t>(flags | kRadarOn);
            setAimMode(world);
        }

        return;
    }

    if ((input.buttons & kButtonCursors) == 0)
    {
        return;
    }

    // The point moved across the ground, level along the nose and to its side.
    Vector3s ahead{player.pose.axes.axis[0].x, 0, player.pose.axes.axis[0].z};

    normalize(ahead);

    const int32_t x = ahead.x >> 6;
    const int32_t z = ahead.z >> 6;

    if ((input.buttons & kButtonCursorLeft) != 0)
    {
        point.x = add(point.x, z);
        point.z = x86::sub(point.z, x);
    }

    if ((input.buttons & kButtonCursorRight) != 0)
    {
        point.x = x86::sub(point.x, z);
        point.z = add(point.z, x);
    }

    if ((input.buttons & kButtonCursorUp) != 0)
    {
        point.x = x86::sub(point.x, x);
        point.z = x86::sub(point.z, z);
    }

    if ((input.buttons & kButtonCursorDown) != 0)
    {
        point.x = add(point.x, x);
        point.z = add(point.z, z);
    }
}

void FireControl::radarScreenPicture(World& world)
{
    if (world.radarScreenShown && world.keys.masterMode == kMasterGround && (flags & kRadarSearching) != 0 &&
        (world.player.failures & kFailRadarScreen) == 0)
    {
        groundPointAngles(world);
    }
}

void FireControl::groundPointAngles(World& world)
{
    const PlayerAircraft& player = world.player;
    const TrigTables& trig = world.game.trigTables();

    if (radarMode == kRadarGroundCursor)
    {
        const int16_t across = static_cast<int16_t>(cursorX - static_cast<int16_t>(player.heading));
        const int32_t level = cosine16(trig, cursorY);
        const Vector3s ray{static_cast<int16_t>(sar(mul(cosine(trig, across), level), 14)),
                           static_cast<int16_t>(sine(trig, cursorY)),
                           static_cast<int16_t>(sar(mul(sine(trig, across), level), 14))};

        pointSeen = rayToGround(point, player.pose.position, ray) ? int16_t{1} : int16_t{0};
    }

    Vector3s away;

    scaleTo14(fixed::sub(point, player.pose.position), away);

    const Vector3s inBody = toInner(player.pose.axes, away);

    pointAzimuth = static_cast<int16_t>(arctangent(trig, inBody.z, inBody.x));
    pointElevation = static_cast<int16_t>(
        arctangent(trig, inBody.y, static_cast<int32_t>(length2(int32_t{inBody.x}, int32_t{inBody.z}))));
}

} // namespace reborn::sim
