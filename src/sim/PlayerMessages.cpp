// The messages to the player's aircraft and the radar warning (.claude/docs/sim.md "The radar warning").
#include "core/FixedMath.h"
#include "core/X86.h"
#include "sim/PlayerAircraft.h"
#include "sim/Sensors.h"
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
} // namespace

void PlayerAircraft::receive(World& world, const Message& message)
{
    const SimObject* sender = world.objects.find(message.from);
    if (id != message.to && sender != nullptr)
    {
        // A wingman's message forwarded to the player (the radio's calls, a launch near it): M6b.
        return;
    }
    switch (message.kind)
    {
    case kMessageLocked:
    case kMessageSearched:
    case kMessageEmission:
        break;
    default:
        // (Destroyed, a hit, a launch at it, a wingman free again: M6b..d.)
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
    // The radar's kind: its lamp, and lamp 0's time (its bit only for a lock or a beam: the original's way).
    rw.lampUntil[0] = until;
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
