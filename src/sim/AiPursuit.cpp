// The AI aircraft's pursuit of another aircraft or of an object on the ground (.claude/docs/sim.md "AI aircraft"): the
// manoeuvre chosen (engage), flown (flyManoeuvre), the pull-out near the ground (lowPullUp, climbOut) and their step
// (pursue). A formation's wingman joins its leader by it (M6a); air combat flies it at its target (AiCombat.cpp), the
// rockets' attack at theirs (AiAttack.cpp).
#include "core/Pose.h"
#include "core/X86.h"
#include "sim/AiAircraft.h"
#include "sim/GameData.h"
#include "sim/Sensors.h"
#include "sim/World.h"

namespace reborn::sim
{

using namespace core;
using namespace core::fixed;
using x86::add;
using x86::mul;
using x86::sar;
using x86::shl;
using x86::sub;

namespace
{
constexpr int16_t kUp = 0x4000;
constexpr uint32_t kTypeAfterburner = 0x20;
constexpr uint16_t kCombatFlaps = Switches::kFlaps | Switches::kPart4;
constexpr uint32_t kUnguidedBits = 0x300; // a weapon type's kind: guns, bombs, rockets
constexpr int32_t kGroundCosine = 0x2D41; // 45 degrees

int16_t lowWord(int32_t value)
{
    return static_cast<int16_t>(value);
}

int32_t quotient(int32_t a, int32_t b)
{
    return x86::idiv(x86::Dividend<int32_t>{a}, b).quotient;
}

// The magnitude's low 16 bits (-0x8000 stays negative).
int16_t magnitude16(int32_t v)
{
    return lowWord(v < 0 ? x86::neg(v) : v);
}

// The pose an object is measured and kept by: an aircraft's flight pose (the player's flight path), else its pose.
const Pose& keptPose(const SimObject& object)
{
    if ((object.flags & kObjectAircraft) != 0)
    {
        return static_cast<const Aircraft&>(object).flightPose();
    }

    return object.pose;
}

// One component of the formation's slot in its leader's axes: (aside - up / 4 - nose) / 8, 16-bit as the original.
int32_t slotComponent(int16_t aside, int16_t up, int16_t nose)
{
    return int32_t{static_cast<int16_t>(lowWord(aside - static_cast<int16_t>(up >> 2) - nose) >> 3)};
}
} // namespace

int32_t AiAircraft::measureAspect(const SimObject& other)
{
    Vector3i offset = sub(other.pose.position, pose.position);

    targetDistance = approxLength3(offset.x, offset.y, offset.z);

    if (mode == kAiFormation && leader != nullptr)
    {
        // The slot behind its leader: 128 m back, 32 m low, 64 m aside.
        const Axes& axes = leader->pose.axes;

        offset.x = add(offset.x, slotComponent(axes.axis[2].x, axes.axis[1].x, axes.axis[0].x));
        offset.y = add(offset.y, slotComponent(axes.axis[2].y, axes.axis[1].y, axes.axis[0].y));
        offset.z = add(offset.z, slotComponent(axes.axis[2].z, axes.axis[1].z, axes.axis[0].z));
    }

    Vector3s direction{};

    scaleTo14(offset, direction);
    normalize(direction);
    targetCos = dot14(direction, pose.axes.axis[0]);
    aspectCos = dot14(direction, keptPose(other).axes.axis[0]);
    targetRange = add(sar(targetDistance, 8), 1);

    const Vector3s relative{lowWord(other.velocity.x - velocity.x), lowWord(other.velocity.y - velocity.y),
                            lowWord(other.velocity.z - velocity.z)};

    rangeRate = dot14(relative, direction);

    return sar(offset.y, 8);
}

void AiAircraft::engage(World& world, const SimObject& other)
{
    if ((other.flags & kObjectOnGround) != 0)
    {
        engageGround(world, other);
        return;
    }

    const data::AircraftTypeData& type = world.game.tables.aircraftTypes[typeIndex];
    const uint32_t now = world.clock;
    const std::array<int16_t, 7>& travel = world.game.tables.switchTravel;
    const int16_t aspectHeight = lowWord(measureAspect(other));
    const Pose& otherPose = keptPose(other);
    const int16_t facing = lowWord(dot14(pose.axes.axis[0], otherPose.axes.axis[0]));
    const int16_t corner = pitchLimit <= 0x99 ? kUp : lowWord(quotient(0x264000, pitchLimit));

    if (manoeuvreTime <= 0)
    {
        // A new manoeuvre: the combat flaps by the angle of attack, the speed by the range and the angles.
        manoeuvre = 0;
        reaimIn = 0;

        if (mach >= 0xE66)
        {
            switches.clear(kCombatFlaps, now, travel);
        }
        else if (alpha > 0x199)
        {
            switches.set(kCombatFlaps, now, travel);
        }
        else if (alpha < 0x13E)
        {
            switches.clear(kCombatFlaps, now, travel);
        }

        aiFlags &= ~kAiAfterburner;
        switches.clear(Switches::kAfterburner, now, travel);
        switches.clear(Switches::kAirbrake, now, travel);

        const uint32_t flagsNow = aiFlags & ~kAiClosingIn;

        aiFlags = flagsNow;

        const int32_t range = targetRange;

        if (range > 0x753)
        {
            manoeuvre = kManoeuvrePursuit;
            wantedSpeed = maxSpeed;
        }
        else if (targetCos > 0x376C && range > 0x2EE)
        {
            wantedSpeed = add(type.ai.cornerSpeed, 400);
        }
        else if (targetCos > 0x376C && aspectCos > 0x376C)
        {
            if (range < 0xFA)
            {
                aiFlags = flagsNow | kAiClosingIn;
            }

            int16_t closing = lowWord(quotient(sub(mul(range, 2), 0x5A), 3));

            if (closing >= 400)
            {
                closing = 400;
            }

            wantedSpeed = add(add(int32_t{closing}, speed), rangeRate);
        }
        else
        {
            const int16_t low = lowWord(sar(pose.position.y, 12) + static_cast<int16_t>(type.ai.cornerSpeed) - 0x14);
            const int16_t high = lowWord(low + 0x14);

            if (low > speed)
            {
                if ((type.flags & kTypeAfterburner) != 0)
                {
                    aiFlags = flagsNow | kAiAfterburner;
                    switches.set(Switches::kAfterburner, now, travel);
                }
            }
            else if (high > speed)
            {
                aiFlags = flagsNow & ~kAiAfterburner;
                switches.clear(Switches::kAfterburner, now, travel);
            }

            wantedSpeed = add(shl(int32_t{0xC}, skillShift & 0x1F), int32_t{high});
        }

        int32_t wanted = wantedSpeed;

        if (maxSpeed < wanted)
        {
            wanted = maxSpeed;
        }

        wantedSpeed = wanted;

        if (add(speed, 0x3C) < wanted)
        {
            if ((type.flags & kTypeAfterburner) != 0)
            {
                aiFlags |= kAiAfterburner;
                switches.set(Switches::kAfterburner, now, travel);
            }
        }
        else if (sub(speed, 0x3C) > wanted)
        {
            switches.set(Switches::kAirbrake, now, travel);
        }

        manoeuvreTime = 0x20;

        if (mode != kAiFormation)
        {
            // Behind a target coming at it: a break aside (by the target's nose) or under it.
            const int16_t heightApart = magnitude16(aspectHeight);

            manoeuvreTime = reactionTime;

            if (aspectCos < -0x2000 && other.speed > 0x28)
            {
                if (targetCos > 0x2000)
                {
                    const int16_t reach =
                        lowWord(sar(mul(int32_t{lowWord(sar(sub(int32_t{0x9C}, rangeRate), 2))}, int32_t{corner}), 14));

                    if (missileTime <= 0 && reach > targetRange && facing >= -0x3DD1)
                    {
                        manoeuvre = magnitude16(otherPose.axes.axis[0].z) < magnitude16(otherPose.axes.axis[0].x)
                                        ? kManoeuvreMirrorZ
                                        : kManoeuvreMirrorX;
                    }
                }
                else if ((targetCos < 0 ? x86::neg(targetCos) : targetCos) < 0x2000 && heightApart < 0x3E &&
                         targetRange < 0xFA && add(groundRegion(world), 0xFA00) < pose.position.y)
                {
                    manoeuvre = kManoeuvreUnder;
                }
            }
        }

        if (manoeuvre == 0)
        {
            const int32_t cosine = targetCos;

            if (cosine < -0x2000 && aspectCos < -0x2000)
            {
                if (targetRange > 0x2EE)
                {
                    manoeuvre = kManoeuvrePursuit;
                }
                else
                {
                    manoeuvre = kManoeuvreLiftCross;

                    if (cosine < -0x3DD1)
                    {
                        reaimIn = 0x50;
                        manoeuvreTime = 0x50;
                    }
                }
            }
            else if (cosine > 0x2D41 && aspectCos > 0)
            {
                manoeuvre = kManoeuvrePursuit;
            }
            else if (cosine > 0 && aspectCos < sar(cosine, 1))
            {
                manoeuvre = kManoeuvrePursuitOffAngle;
            }
            else if (sar(cosine, 1) <= aspectCos && lowWord(sar(mul(int32_t{corner}, 125), 14)) < targetRange &&
                     aspectCos > 0x2000)
            {
                manoeuvre = kManoeuvrePursuitOffAngle;
            }
            else
            {
                manoeuvre = kManoeuvreBehind;
            }
        }

        switch (manoeuvre)
        {
        case kManoeuvreUnder:
        case kManoeuvreMirrorX:
        case kManoeuvreMirrorZ:
            manoeuvreTime = add(reactionTime, 0x70);
            break;
        case kManoeuvreStraightUp:
            manoeuvreTime = 0x40;
            break;
        default:
            break;
        }
    }

    if (mode != kAiFormation && manoeuvre != kManoeuvreLiftAway && manoeuvre != kManoeuvreClimbOut && targetCos > 0)
    {
        // Closer than its turn's radius: an overshoot, the lift away from it.
        const int32_t quarter = static_cast<int16_t>(facing >> 2);
        const int32_t factor = sar(mul(int32_t{corner}, 62), 14);
        int16_t radius = lowWord(sar(mul(sub(int32_t{0x4000}, quarter), factor), 14));

        if (radius <= 0x19)
        {
            radius = 0x19;
        }

        radius = lowWord(radius - static_cast<int16_t>(sar(rangeRate, 4)));

        if (radius > targetRange)
        {
            manoeuvre = kManoeuvreLiftAway;
            manoeuvreTime = 0x20;
            reaimIn = 0;
            missileTime = 0;
            lockTime = 0;
            radarIn = 0;
            manoeuvreTime = add(reactionTime, 0x20);
        }
    }
}

void AiAircraft::engageGround(World& world, const SimObject& other)
{
    measure(other);

    if (manoeuvreTime > 0)
    {
        return;
    }

    const int32_t height = pose.position.y;

    manoeuvreTime = 0x20;
    reaimIn = 0;
    manoeuvre = 0;
    wantedSpeed = add(world.game.tables.aircraftTypes[typeIndex].ai.cornerSpeed, int32_t{lowWord(sar(height, 12))});
    aiFlags &= ~kAiNoGroundCheck;

    // Seen from the target: the pursuit low over the ground.
    const auto seen = [this, &world, &other] { return lineOfSight(world, other.pose.position, pose.position); };
    const int32_t slot = stations.selectedWeapon;

    if (slot >= 0 && (world.game.weapons.types[static_cast<size_t>(slot)].kind & kUnguidedBits) != 0 &&
        add(groundRegion(world), 8000) > height)
    {
        // An unguided weapon's dive only from above 150 m with the target ahead in sight; below 250 m over the
        // ground, else the climb out.
        if (targetCos > kGroundCosine && pose.position.y > 0x12C0 && seen())
        {
            manoeuvre = kManoeuvrePursuit;
            aiFlags |= kAiNoGroundCheck;
        }
        else
        {
            manoeuvre = kManoeuvreClimbOut;
        }

        return;
    }

    if (targetCos < kGroundCosine)
    {
        // More than 45 degrees off: the level pursuit when far, else the wings levelled.
        if (targetRange > 1000)
        {
            manoeuvre = kManoeuvrePursuitLevel;
        }
        else if (pose.axes.axis[1].y != kUp)
        {
            manoeuvre = kManoeuvreLevelOff;
        }

        return;
    }

    manoeuvre = kManoeuvrePursuit;

    // (Over the land, the region's height not 0: the original's test of it as a flag.)
    if (groundRegion(world) != 0 && seen())
    {
        aiFlags |= kAiNoGroundCheck;
    }
}

int32_t AiAircraft::groundRegion(World& world) const
{
    return world.ground != nullptr
               ? world.ground->regionHeight(pose.position.z, pose.position.x, RegionDetail::Cell).height
               : 0;
}

void AiAircraft::flyManoeuvre(World& world, const SimObject& other)
{
    const data::AircraftTypeData& type = world.game.tables.aircraftTypes[typeIndex];
    const TrigTables trig = world.game.trigTables();

    if (reaimIn <= 0)
    {
        // The aim: the other's offset (its slot in formation), raised when far; then by the manoeuvre.
        Vector3i aim = sub(other.pose.position, pose.position);

        reaimIn = 0x10;

        if (mode == kAiFormation && manoeuvre != kManoeuvreTurnAway)
        {
            const Axes& axes = other.pose.axes;

            aim.x = add(aim.x, slotComponent(axes.axis[2].x, axes.axis[1].x, axes.axis[0].x));
            aim.y = add(aim.y, slotComponent(axes.axis[2].y, axes.axis[1].y, axes.axis[0].y));
            aim.z = add(aim.z, slotComponent(axes.axis[2].z, axes.axis[1].z, axes.axis[0].z));
        }

        const int16_t over = lowWord(static_cast<int16_t>(targetRange) - 500);
        int32_t raise = 0;

        if (over > 0)
        {
            // (A target that does not move: an eighth as much.)
            raise = shl(int32_t{over}, 5 - static_cast<int32_t>(((~other.flags) & kObjectMoving) >> 11));
        }

        if (raise >= 0xFA00)
        {
            raise = 0xFA00;
        }

        aim.y = add(aim.y, raise);

        if (aim.y >= 0x1F400)
        {
            aim.y = 0x1F400;
        }

        switch (manoeuvre)
        {
        case kManoeuvreBehind:
            if (other.speed > 0x64)
            {
                aim.x = sub(aim.x, shl(int32_t{other.velocity.x}, 7));
                aim.y = sub(aim.y, shl(int32_t{other.velocity.y}, 7));
                aim.z = sub(aim.z, shl(int32_t{other.velocity.z}, 7));
            }
            else
            {
                aim.x = sub(aim.x, int32_t{other.pose.axes.axis[0].x});
                aim.y = sub(aim.y, int32_t{other.pose.axes.axis[0].y});
                aim.z = sub(aim.z, int32_t{other.pose.axes.axis[0].z});
            }

            break;

        case kManoeuvreUnder:
            aim.y = sub(aim.y, 96000);
            break;

        case kManoeuvreStraightUp:
            aim.y = 320000;
            break;

        case kManoeuvreMirrorX:
            aim.x = x86::neg(aim.x);
            break;

        case kManoeuvreBeamNoseSide:
        case kManoeuvreBeamPure:
        case kManoeuvreBeamLevelA:
        case kManoeuvreBeamLevelB:
        case kManoeuvreBeamClimbA:
        case kManoeuvreBeamClimbB:
        {
            // Across the line from it, to a side.
            aim.y = 0;

            Vector3s away{};

            scaleTo14(aim, away);
            normalize(away);
            away = {lowWord(-int32_t{away.x}), lowWord(-int32_t{away.y}), lowWord(-int32_t{away.z})};

            Vector3s across{away.z, 0, lowWord(-int32_t{away.x})};

            if (manoeuvre == kManoeuvreBeamLevelB || manoeuvre == kManoeuvreBeamClimbB ||
                ((manoeuvre == kManoeuvreBeam14 || manoeuvre == kManoeuvreBeamNoseSide ||
                  manoeuvre == kManoeuvreBeamPure) &&
                 dot14(across, pose.axes.axis[0]) < 0))
            {
                across.x = lowWord(-int32_t{across.x});
                across.z = lowWord(-int32_t{across.z});
            }

            aim.y = 0x2000;

            if (manoeuvre != kManoeuvreBeamPure)
            {
                aim.x = add(int32_t{away.x}, mul(int32_t{across.x}, 2));
                aim.z = add(int32_t{away.z}, mul(int32_t{across.z}, 2));
            }
            else
            {
                aim.x = across.x;
                aim.z = across.z;
            }

            if (manoeuvre == kManoeuvreBeamLevelA || manoeuvre == kManoeuvreBeamLevelB)
            {
                aim.y = 0;
            }

            break;
        }

        case kManoeuvreStraightAway:
            aim = {x86::neg(aim.x), x86::neg(aim.y), x86::neg(aim.z)};
            break;

        case kManoeuvreMirrorZ:
            aim.z = x86::neg(aim.z);
            break;

        default:
            break;
        }

        scaleTo14(aim, toPoint);
        normalize(toPoint);

        if (manoeuvre > kManoeuvreLiftCross)
        {
            wantedUp = toPoint;
        }
        else
        {
            reaimIn = 0x50;

            if (manoeuvre == kManoeuvreTurnAway)
            {
                toPoint = {lowWord(-int32_t{toPoint.x}), 0, lowWord(-int32_t{toPoint.z})};
                normalize(toPoint);
                wantedUp = toPoint;
            }
            else if (manoeuvre == kManoeuvreLiftAway)
            {
                wantedUp = {lowWord(-int32_t{toPoint.x}), lowWord(-int32_t{toPoint.y}), lowWord(-int32_t{toPoint.z})};
            }
            else if (manoeuvre == kManoeuvreLiftCross)
            {
                wantedUp = cross14(toPoint, pose.axes.axis[0]);
            }
        }
    }

    const int32_t flown = manoeuvre;

    if (flown == kManoeuvreBeam14 || flown == kManoeuvreBeamNoseSide || flown == kManoeuvreBeamPure ||
        flown == kManoeuvreBeamLevelB || flown == kManoeuvreBeamClimbB || flown == kManoeuvreBeamLevelA ||
        flown == kManoeuvreBeamClimbA || flown == kManoeuvreStraightAway)
    {
        if (lowWord(dot14(toPoint, pose.axes.axis[0])) > 0x3FC0)
        {
            manoeuvreTime = 0;
        }

        wantedRates.z = lowWord(pitchLimit);
    }
    else if (flown == kManoeuvreTurnAway || (flown >= kManoeuvrePursuitOffAngle && flown <= kManoeuvrePursuitLevel))
    {
        const int16_t ahead = lowWord(dot14(toPoint, pose.axes.axis[0]));

        if (ahead > 0x3FC1)
        {
            // Lined up: steered by the closure (and the other aircraft's turn) into the wanted up and pitch rate.
            wantedUp = {lowWord(other.velocity.x - velocity.x), lowWord(other.velocity.y - velocity.y),
                        lowWord(other.velocity.z - velocity.z)};

            if ((other.flags & kObjectAircraft) != 0)
            {
                const Aircraft& aircraft = static_cast<const Aircraft&>(other);
                const Vector3s ahead8{lowWord(shl(int32_t{other.velocity.x}, 3)),
                                      lowWord(shl(int32_t{other.velocity.y}, 3)),
                                      lowWord(shl(int32_t{other.velocity.z}, 3))};
                const Vector3s bend = cross14(ahead8, Vector3s{0, aircraft.rates.y, aircraft.rates.z});

                wantedUp = {lowWord(wantedUp.x + bend.x), lowWord(wantedUp.y + bend.y), lowWord(wantedUp.z + bend.z)};
            }

            const Vector3s across = cross14(toPoint, wantedUp);
            const int16_t rate =
                lowWord(quotient(shl(int32_t{lowWord(static_cast<int32_t>(length(across)))}, 6), targetRange));

            if (rate > 0x47)
            {
                wantedRates.z = static_cast<int16_t>(rate >> 1);
            }
            else
            {
                wantedUp = {0, kUp, 0};
            }
        }

        // (Not lined up the angles add to the last step's pitch rate: the original's.)
        const int16_t above = lowWord(dot14(toPoint, pose.axes.axis[1]));

        wantedRates.z = lowWord(wantedRates.z + lowWord(shl(arctangent(trig, above, ahead), 2)));

        const int16_t aside = lowWord(dot14(toPoint, pose.axes.axis[2]));

        wantedRates.y = lowWord(wantedRates.y + lowWord(shl(arctangent(trig, -int32_t{aside}, ahead), 2)));
    }
    else
    {
        wantedRates.z = lowWord(pitchLimit);
    }

    if ((reaimIn & 7) == 0)
    {
        if (manoeuvre == kManoeuvreTurnAway || manoeuvre == kManoeuvrePursuitLevel)
        {
            wantedUp.y = lowWord(-int32_t{pose.axes.axis[0].y});
        }
        else if (manoeuvre > kManoeuvreLiftAway)
        {
            // Above its ceiling the climb capped and the nose pitched down; low over the terrain the up pulls up.
            int16_t ceiling = lowWord(
                lowWord(static_cast<int16_t>(type.ai.ceiling) - static_cast<int16_t>(sar(pose.position.y, 8))) << 3);
            const int16_t capped = lowWord(lowWord(static_cast<int16_t>(type.ai.acceleration) - 4) << 11);

            if (ceiling >= capped)
            {
                ceiling = capped;
            }

            if (ceiling < pose.axes.axis[0].y)
            {
                wantedUp = {lowWord(-int32_t{pose.axes.axis[0].z}), 0, pose.axes.axis[0].x};

                if (lowWord(dot14(wantedUp, toPoint)) < 0)
                {
                    wantedUp = {lowWord(-int32_t{wantedUp.x}), lowWord(-int32_t{wantedUp.y}),
                                lowWord(-int32_t{wantedUp.z})};
                }

                pose.axes.axis[0].y = lowWord(pose.axes.axis[0].y - 0x100);
                poseFine.axes.axis[0].y = sub(poseFine.axes.axis[0].y, 0x800);

                if (world.version > data::MissionVersion::FM12)
                {
                    orthonormalize(pose.axes);
                    orthonormalizeFine(poseFine.axes);
                }
            }

            const int32_t height = pose.position.y;

            if (static_cast<int32_t>(static_cast<uint32_t>(mul(type.ai.ceiling, 0xC0)) & 0xFFFFFF00u) <= height)
            {
                if (-int32_t{pose.axes.axis[0].y} < wantedUp.y)
                {
                    wantedUp.y = lowWord(-int32_t{pose.axes.axis[0].y});
                }
            }
            else
            {
                const int32_t climb = add(sub(groundRegion(world), height), 0x2580);

                if (climb > 0)
                {
                    wantedUp.y = lowWord(climb);
                }
            }
        }
    }

    normalize(wantedUp);
    rollToWantedUp(world);
}

int32_t AiAircraft::lowPullUp(World& world, int32_t ground)
{
    const data::AircraftTypeData& type = world.game.tables.aircraftTypes[typeIndex];
    const int16_t above = lowWord(sar(sub(pose.position.y, ground), 5));
    const int16_t turn = lowWord(quotient(shl(speed, 10), pitchLimit));
    const int32_t radius = lowWord(turn + static_cast<int16_t>(turn >> 2));
    const int16_t level =
        lowWord(0x4000 - static_cast<int16_t>(sar(mul(int32_t{pose.axes.axis[0].y}, pose.axes.axis[0].y), 14)));
    const uint32_t root =
        squareRoot(static_cast<uint32_t>(mul(int32_t{lowWord(sar(mul(int32_t{level}, radius), 14))}, radius)));
    const int16_t lost = lowWord(sar(sub(radius, static_cast<int32_t>(root)), 1));
    const int16_t bank =
        lowWord(arctangent(world.game.trigTables(), -int32_t{pose.axes.axis[2].y}, pose.axes.axis[1].y));
    const int32_t bankAngle = magnitude16(bank);
    const int16_t rollSteps = lowWord(quotient(mul(bankAngle, 3), sar(type.ai.rollRate, 1)));
    const int16_t sink = lowWord(sar(x86::neg(mul(int32_t{rollSteps}, int32_t{velocity.y})), 5));

    if (add(add(int32_t{sink}, int32_t{lost}), 100) > above)
    {
        toPoint = {pose.axes.axis[0].x, 0, pose.axes.axis[0].z};
        normalize(toPoint);

        return kManoeuvreClimbOut;
    }

    return 0;
}

int32_t AiAircraft::climbOut(World& world)
{
    const data::AircraftTypeData& type = world.game.tables.aircraftTypes[typeIndex];

    switch (turnStep)
    {
    case 1:
        if (levelOff(world) != 0)
        {
            ++turnStep;
        }

        break;

    case 2:
        // Upright over its nose, pulling until it climbs at its type's steepest.
        wantedUp = {pose.axes.axis[0].x, kUp, pose.axes.axis[0].z};
        normalize(wantedUp);
        rollToWantedUp(world);
        wantedRates.z = lowWord(pitchLimit);

        if (type.ai.climbSine < pose.axes.axis[0].y)
        {
            if (mode == kAiAirCombat || mode == kAiFormation)
            {
                turnStep = 1;
                return 1;
            }

            ++turnStep;

            return 0;
        }

        break;

    case 3:
        if (add(groundRegion(world), 80000) < pose.position.y)
        {
            ++turnStep;
            return 0;
        }

        break;

    case 4:
        if (levelOff(world) != 0)
        {
            turnStep = 1;
            return 1;
        }

        break;

    default:
        break;
    }

    return 0;
}

int32_t AiAircraft::pursue(World& world, const SimObject* other)
{
    aiFlags |= kAiPursuing;

    if (manoeuvre != 0)
    {
        if (manoeuvre == kManoeuvreClimbOut)
        {
            manoeuvreTime = add(manoeuvreTime, 1);

            if (climbOut(world) != 0)
            {
                manoeuvreTime = 0;
            }
        }
        else if (manoeuvre == kManoeuvreLevelOff)
        {
            manoeuvreTime = add(manoeuvreTime, 1);

            if (levelOff(world) != 0)
            {
                manoeuvreTime = 0;
            }
        }
        else
        {
            // (Only the climb-out and the level-off are flown without an object.)
            if (other == nullptr)
            {
                return manoeuvreTime == 0 ? 1 : 0;
            }

            flyManoeuvre(world, *other);

            if ((aiFlags & kAiClosingIn) == 0 && (world.clock & 1) != 0 && pose.axes.axis[0].y < 0)
            {
                // Diving near the ground (within 3.5 km over it): the pull-out checked.
                int32_t ground = 0;

                if ((aiFlags & kAiNoGroundCheck) == 0)
                {
                    ground = groundRegion(world);
                }

                if (sub(pose.position.y, ground) < 0x1B580 && lowPullUp(world, ground) != 0)
                {
                    aiFlags &= ~kAiAfterburner;
                    switches.clear(Switches::kAfterburner, world.clock, world.game.tables.switchTravel);
                    manoeuvre = kManoeuvreClimbOut;
                    manoeuvreTime = 0x10;
                    wantedSpeed = world.game.tables.aircraftTypes[typeIndex].ai.cornerSpeed;
                }
            }
        }
    }

    return manoeuvreTime == 0 ? 1 : 0;
}

} // namespace reborn::sim
