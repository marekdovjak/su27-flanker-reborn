// The messages to the player's aircraft and the radar warning (.claude/docs/sim.md "The radar warning").
#include "core/FixedMath.h"
#include "core/X86.h"
#include "sim/PlayerAircraft.h"
#include "sim/Sensors.h"
#include "sim/Trail.h"
#include "sim/World.h"

namespace reborn::sim
{

namespace x86 = core::x86;
using namespace core::fixed;

namespace
{
constexpr int32_t kRadarRemembered = 0x60; // a radar that locked on or emits at us is kept so many steps
constexpr int32_t kLampLit = 0x28;         // a radar warning's lamp is lit so many steps
constexpr int32_t kLampCheck = 0x30;       // the lamps are looked at again at least so often
constexpr int32_t kSectorWidth = 0x492;    // the directions' lamps: 12 sectors of the turn, the two behind held
constexpr int32_t kFirstSector = 2;
constexpr int32_t kLastSector = 0xB;
constexpr int32_t kKindLamps = 10; // a radar's kind n lights lamp 10 + n (11..15)
constexpr int32_t kLockedSteps = 0x30;
constexpr int32_t kLaunchSteps = 0x50;  // the launch's warning
constexpr int32_t kLaunchNear = 0x3200; // a launch at a wingman nearer than this warns the player
// A burning engine's smoke: its trail's colour, width's shift and width.
constexpr uint8_t kFireSmokeColour = 8;
constexpr uint8_t kFireSmokeWidthShift = 1;
constexpr int32_t kFireSmokeWidth = 9;
constexpr int32_t kHitDraws = 16; // the systems one hit reaches at most, from FM15 on
} // namespace

void PlayerAircraft::fail(World& world, uint32_t systems)
{
    const uint32_t added = systems & ~failures;

    failures |= systems;

    if ((added & kFailAutopilot) != 0)
    {
        autopilot.bankGain = static_cast<int16_t>(x86::shl(int32_t{autopilot.bankGain}, 2));
        autopilot.pitchGain = static_cast<int16_t>(x86::shl(int32_t{autopilot.pitchGain}, 2));
    }

    if ((added & kFailHydraulics) != 0 && (switches.on & Switches::kAirbrake) != 0)
    {
        switches.toggle(Switches::kAirbrake, world.clock, world.game.tables.switchTravel);
    }

    for (size_t engine = 0; engine < 2; ++engine)
    {
        if ((added & (engine == 0 ? kFailLeftEngine : kFailRightEngine)) == 0 || !engines.fail(engine) ||
            world.engineTrails[engine] != nullptr)
        {
            continue;
        }

        // On fire: smoke from its nozzle until it burns out.
        if (Trail* trail = world.newTrail())
        {
            trail->makeAt(world, this, world.game.tables.engineNozzles[engine], kFireSmokeColour, kFireSmokeWidthShift,
                          kFireSmokeWidth, 0);
            world.engineTrails[engine] = trail;
            world.objects.add(*trail);
        }
    }

    if ((added & kFailRadar) != 0)
    {
        fireControl.radarOff(world);
        fireControl.flags = static_cast<uint16_t>(fireControl.flags & ~FireControl::kRadarSearching);
    }

    if ((added & kFailEos) != 0)
    {
        fireControl.eosOff(world);
        fireControl.flags = static_cast<uint16_t>(fireControl.flags & ~FireControl::kEosSearching);
    }

    if ((added & kFailRadarWarning) != 0)
    {
        radarWarning.lamps = 0;
    }

    if ((added & kFailJammer) != 0)
    {
        ecm = static_cast<uint8_t>((ecm & kEcmLevel & ~(kEcmKey | kEcmPod)) | kEcmPodChanged | kEcmKeyChanged);
    }

    if ((added & kFailDecoys) != 0)
    {
        decoys.count = 0;
    }

    // Any but the pitot's and the flight control system's sounds the master warning.
    if ((added & kFailWithWarning) != 0)
    {
        warnings.set(Warnings::kMaster, Warnings::kMasterSteps);
    }
}

void PlayerAircraft::hitSystems(World& world, int32_t damage)
{
    if (health <= 0)
    {
        return;
    }

    ++shake.hits;
    shake.pictures = damage < CockpitShake::kStrongDamage ? CockpitShake::kLight : CockpitShake::kStrong;
    shake.strongHit = shake.strongHit || damage >= CockpitShake::kStrongDamage;

    uint32_t failed = 0;
    int32_t left = damage;

    for (int32_t draws = 1;; ++draws)
    {
        const size_t system = static_cast<uint16_t>(world.random.draw(static_cast<int32_t>(World::kSystems)));
        int16_t& strength = world.systemStrengths[system];

        strength = static_cast<int16_t>(x86::sub(int32_t{strength}, left));
        left = -int32_t{strength};

        const bool toNothing = left == 0 && world.corrections.has(data::Correction::SystemFailure);

        if (left > 0 || toNothing)
        {
            strength = 0;
            failed |= 1u << system;
        }

        if (strength > 0 || toNothing || (world.version > data::MissionVersion::FM12 && draws == kHitDraws))
        {
            break;
        }

        // (With no strength left anywhere the original draws without end in the older files: here it stops.)
        bool any = false;

        for (const int16_t other : world.systemStrengths)
        {
            any = any || other > 0;
        }

        if (!any && world.version <= data::MissionVersion::FM12)
        {
            break;
        }
    }

    fail(world, failed);
}

void PlayerAircraft::receive(World& world, const Message& message)
{
    const SimObject* sender = world.objects.find(message.from);
    const bool wingmansHit = message.kind == kMessageDamaged && world.corrections.has(data::Correction::WingmanHit);

    if (id != message.to && (sender != nullptr || wingmansHit))
    {
        // A wingman's message forwarded to the player: the radio says it with the wingman's number; a launch at a
        // wingman near by warns the player too. Any other kind goes on as the player's own. (A hit names no sender: a
        // wingman's in formation with the player goes on below and damages the player's own systems, the original's
        // slip; corrected, the radio says it as the wingman's.)
        SimObject* const receiver = world.objects.find(message.to);

        if (receiver == nullptr)
        {
            return;
        }

        // (Only an aircraft forwards: the original reads the number of whatever object the message names.)
        const Aircraft* const wingman = asAircraft(receiver);
        const uint32_t member = uint32_t{wingman != nullptr ? wingman->number : uint8_t{0}} + 1;

        switch (message.kind)
        {
        case kMessageLocked:
            world.radio.say(member, (sender->flags & kObjectMoving) != 0 ? kCallLockedByAir : kCallLockedByGround);
            return;

        case kMessageDamaged:
            world.radio.say(member, kCallHit);
            return;

        case kMessageLaunched:
        {
            world.radio.say(member, kCallLaunchSeen);

            const Vector3i apart = sub(receiver->pose.position, pose.position);

            if (approxLength3(apart.x, apart.y, apart.z) >= kLaunchNear)
            {
                return;
            }

            break;
        }

        case kMessageTracked:
            if (sender->side != side)
            {
                world.radio.say(member, kCallSighted);
            }

            return;

        default:
            break;
        }
    }

    switch (message.kind)
    {
    case kMessageLocked:
    case kMessageSearched:
    case kMessageEmission:
        break;

    case kMessageDestroyed:
        flags &= ~kDestroyedClears;
        world.radio.timer = 0;
        cockpit = static_cast<uint16_t>(cockpit & ~kCockpitMessages);
        startFalling();
        eject(world);
        tellWingman(world, kMessageTakeTheLead, 0); // again: ejecting has told it already (the original's)

        return;

    case kMessageDamaged:
        hitSystems(world, message.arg);
        return;

    case kMessageLaunched:
        if ((failures & kFailLaunchWarning) == 0)
        {
            warnings.set(Warnings::kLaunch, kLaunchSteps);
        }

        return;

    case kMessageFree:
        freeWingman(world, static_cast<uint16_t>(message.arg));
        return;

    default:
        return;
    }

    if (sender == nullptr)
    {
        return;
    }

    // A lock or a beam keeps its radar for a while (at most 10 of them); a search's paint does not.
    RadarWarning& rw = radarWarning;
    int32_t index = 0;

    while (index < rw.radarCount && rw.radar[static_cast<size_t>(index)] != sender->id)
    {
        ++index;
    }

    if (message.kind != kMessageSearched && index < static_cast<int32_t>(RadarWarning::kRadars))
    {
        if (rw.radarCount == index)
        {
            rw.radar[static_cast<size_t>(index)] = sender->id;
            ++rw.radarCount;
        }

        rw.radarUntil[static_cast<size_t>(index)] =
            static_cast<int32_t>(x86::add(world.clock, uint32_t{kRadarRemembered}));
    }

    if ((failures & kFailRadarWarning) != 0)
    {
        return;
    }

    // The lamp of its direction from the nose (12 sectors from the heading, the two behind held to the nearest).
    const Vector3i offset = sub(sender->pose.position, pose.position);
    Vector3s direction{};

    scaleTo14(offset, direction);
    normalize(direction);

    const TrigTables& trig = world.game.trigTables();
    const int32_t c = cosine(trig, static_cast<int16_t>(heading));
    const int32_t s = sine(trig, static_cast<int16_t>(heading));
    const auto mulShort = [](int32_t a, int32_t b) { return static_cast<int16_t>(x86::sar(x86::mul(a, b), 14)); };
    const int16_t across = static_cast<int16_t>(mulShort(direction.x, s) + mulShort(direction.z, c));
    const int16_t along = static_cast<int16_t>(mulShort(direction.x, c) - mulShort(direction.z, s));
    int32_t sector = (arctangent(trig, across, along) + 0x2000) / kSectorWidth;

    if (sector < kFirstSector)
    {
        sector = kFirstSector;
    }
    else if (sector >= kLastSector)
    {
        sector = kLastSector;
    }

    const size_t lamp = static_cast<size_t>(sector - 1);
    const int32_t until = static_cast<int32_t>(x86::add(world.clock, uint32_t{kLampLit}));

    if (x86::sub(until, rw.checkAt) <= 0)
    {
        rw.checkAt = until;
    }

    rw.lampUntil[lamp] = until;
    rw.lamps |= 1u << lamp;

    if (message.arg == 0)
    {
        return;
    }

    // The radar's kind: its lamp, and lamp 0's time (its bit only for a lock or a beam: the original's way, so a search
    // keeps the lamp of a lock that is over; corrected, its time as its bit).
    if (message.kind != kMessageSearched || !world.corrections.has(data::Correction::WarningLamp))
    {
        rw.lampUntil[0] = until;
    }

    const int32_t kindLamp = message.arg + kKindLamps;

    if (kindLamp >= 0xB && kindLamp < 0x10)
    {
        rw.lampUntil[static_cast<size_t>(kindLamp)] = until;
        rw.lamps |= 1u << kindLamp;
    }

    if (message.kind == kMessageSearched)
    {
        warnings.set(Warnings::kCaution, Warnings::kCautionSteps);
        return;
    }

    rw.lamps |= 1;
    warnings.set(Warnings::kLocked, kLockedSteps);
}

void PlayerAircraft::radarWarningStep(const World& world)
{
    RadarWarning& rw = radarWarning;
    const int32_t clock = static_cast<int32_t>(world.clock);

    if (x86::sub(rw.checkAt, clock) > 0)
    {
        return;
    }

    rw.checkAt = x86::add(clock, kLampCheck);

    if ((failures & kFailRadarWarning) == 0)
    {
        for (size_t n = 0; n < RadarWarning::kLamps; ++n)
        {
            const uint32_t bit = 1u << n;

            if ((rw.lamps & bit) == 0)
            {
                continue;
            }

            const int32_t at = rw.lampUntil[n];

            if (x86::sub(at, clock) <= 0)
            {
                rw.lamps &= ~bit;
            }
            else if (x86::sub(at, rw.checkAt) <= 0)
            {
                rw.checkAt = at;
            }
        }
    }

    int32_t kept = 0;

    for (int32_t index = 0; index < rw.radarCount; ++index)
    {
        const size_t from = static_cast<size_t>(index);

        if (x86::sub(rw.radarUntil[from], clock) <= 0)
        {
            continue;
        }

        rw.radar[static_cast<size_t>(kept)] = rw.radar[from];
        rw.radarUntil[static_cast<size_t>(kept)] = rw.radarUntil[from];
        ++kept;
    }

    for (int32_t index = kept; index < rw.radarCount; ++index)
    {
        rw.radar[static_cast<size_t>(index)] = 0;
    }

    rw.radarCount = kept;
}

} // namespace reborn::sim
