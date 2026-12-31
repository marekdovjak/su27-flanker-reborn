// The AI aircraft's flying building blocks (level the wings, roll to the wanted up, climb to a height, turn to a point,
// fly to a point) and the route that flies them (.claude/docs/sim.md "AI aircraft").
#include "core/Pose.h"
#include "core/X86.h"
#include "sim/AiAircraft.h"
#include "sim/GameData.h"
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
constexpr int16_t kRolled = 0x88;            // a roll within this is done
constexpr int16_t kNoseNearlyLevel = 0x3A00; // levelOff: the wings levelled when the nose is this near the horizon
constexpr int32_t kLinedUp = 0x3FFC;         // turnTo: the point straight ahead
constexpr int32_t kNearlyLinedUp = 0x3F48;   // turnTo: only a yaw toward the point
constexpr int32_t kHalfLean = 0x3E80;        // turnTo: within this the lean halved
constexpr int32_t kOnTrack = 0x3CA7;         // flyTo: the nose set onto the point
constexpr int32_t kLevelTurnRate = 0x4E7A;   // a level turn's rate times the speed
constexpr int32_t kMostFlyToSteps = 0xA0;
constexpr int16_t kHalfTurnMost = 0x3FFE;
constexpr int32_t kClimbClose = 0x140; // climbTo: the height left that ends the climb

enum TurnStepValue : int32_t
{
    kStepLevel = 1,
    kStepBank = 2,
    kStepTurn = 3,
    kStepRollOut = 4,
};

enum FlyToStep : int32_t
{
    kFlyStraight = 0,
    kFlyBehind = 1,
    kFlyTurn = 2,
    kFlyTrack = 3,
};

int32_t quotient(int32_t a, int32_t b)
{
    return x86::idiv(x86::Dividend<int32_t>{a}, b).quotient;
}

// The magnitude in 16 bits, as the original compares it.
int16_t magnitude16(int32_t v)
{
    return static_cast<int16_t>(v < 0 ? -v : v);
}

// The files above FM11: levelOff's direction from the up axis when the nose is vertical, turnTo's newer bank.
bool fromFm12(const World& world)
{
    return world.version > data::MissionVersion::FM11;
}

// The files above FM12 make the axes orthonormal after the AI sets them directly.
void renormalize(const World& world, AiAircraft& aircraft)
{
    if (world.version > data::MissionVersion::FM12)
    {
        orthonormalize(aircraft.pose.axes);
        orthonormalizeFine(aircraft.poseFine.axes);
    }
}

// The fine up axis straight up.
void fineUpright(AiAircraft& aircraft)
{
    aircraft.poseFine.axes.axis[1] = {0, 0x20000, 0};
}

// Half the difference of the direction to the point and the nose (16 bits each), and its length up to 0x3FFE.
Vector3s halfTurn(const AiAircraft& aircraft, int16_t& length)
{
    const Vector3s& nose = aircraft.pose.axes.axis[0];
    const Vector3s delta{static_cast<int16_t>(static_cast<int16_t>(aircraft.toPoint.x - nose.x) >> 1),
                         static_cast<int16_t>(static_cast<int16_t>(aircraft.toPoint.y - nose.y) >> 1),
                         static_cast<int16_t>(static_cast<int16_t>(aircraft.toPoint.z - nose.z) >> 1)};
    int16_t len = static_cast<int16_t>(core::fixed::length(delta));

    if (len >= kHalfTurnMost)
    {
        len = kHalfTurnMost;
    }

    length = len;

    return delta;
}

// The horizontal direction from the aircraft to the point, normalised; the offset kept.
Vector3i toward(AiAircraft& aircraft, const Vector3i& point)
{
    const Vector3i offset{sub(point.x, aircraft.pose.position.x), 0, sub(point.z, aircraft.pose.position.z)};

    scaleTo14(offset, aircraft.toPoint);
    normalize(aircraft.toPoint);

    return offset;
}
} // namespace

int32_t AiAircraft::levelOff(World& world)
{
    const Axes& a = pose.axes;

    if (fromFm12(world) && a.axis[0].x == 0 && a.axis[0].z == 0)
    {
        toPoint = {a.axis[1].x, 0, a.axis[1].z};
    }
    else
    {
        toPoint = {a.axis[0].x, 0, a.axis[0].z};
    }

    normalize(toPoint);

    const int16_t ahead = static_cast<int16_t>(dot14(toPoint, pose.axes.axis[0]));

    wantedUp = ahead > kNoseNearlyLevel ? Vector3s{0, kUp, 0} : toPoint;

    const int16_t roll = static_cast<int16_t>(rollToWantedUp(world));
    const int16_t above = static_cast<int16_t>(dot14(toPoint, pose.axes.axis[1]));

    wantedRates.z = static_cast<int16_t>(shl(arctangent(world.game.trigTables(), above, ahead), 2));

    if (wantedRates.z != 0 || magnitude16(roll) >= kRolled)
    {
        return 0;
    }

    pose.axes.axis[1] = {0, kUp, 0};
    pose.axes.axis[0] = toPoint;
    fineUpright(*this);
    poseFine.axes.axis[0] = toFine(toPoint);
    renormalize(world, *this);
    wantedRates.x = 0;

    return 1;
}

int32_t AiAircraft::rollToWantedUp(World& world)
{
    const Axes& a = pose.axes;

    // The wanted up without its part along the nose.
    Vector3s up = wantedUp;
    const int32_t along = static_cast<int16_t>(-static_cast<int16_t>(dot14(up, a.axis[0])));

    up.x = static_cast<int16_t>(up.x + sar(mul(int32_t{a.axis[0].x}, along), 14));
    up.y = static_cast<int16_t>(up.y + sar(mul(int32_t{a.axis[0].y}, along), 14));
    up.z = static_cast<int16_t>(up.z + sar(mul(int32_t{a.axis[0].z}, along), 14));
    normalize(up);

    const Vector3s cross = cross14(a.axis[1], up);
    const int32_t cosine = dot14(a.axis[1], up);
    int16_t roll = static_cast<int16_t>(arctangent(world.game.trigTables(), dot14(cross, a.axis[0]), cosine));

    if (roll < -0x1000)
    {
        roll = -0x1000;
    }
    else if (roll >= 0x1000)
    {
        roll = 0x1000;
    }

    const int32_t angle = roll;
    const int32_t rate = angle * 4;
    const int32_t most = world.game.tables.aircraftTypes[typeIndex].ai.rollRate;

    if (-most > rate)
    {
        wantedRates.x = static_cast<int16_t>(-most);
    }
    else
    {
        wantedRates.x = static_cast<int16_t>(most < rate ? most : rate);
    }

    return angle;
}

int32_t AiAircraft::climbTo(World& world, int32_t height, int32_t pitch)
{
    const data::AircraftAiData& ai = world.game.tables.aircraftTypes[typeIndex].ai;

    switch (turnStep)
    {
    case kStepLevel:
        if (levelOff(world) != 0)
        {
            ++turnStep;
        }

        break;

    case kStepBank:
    {
        // Upright.
        wantedUp = {0, kUp, 0};

        const int32_t roll = rollToWantedUp(world);

        if ((roll < 0 ? -roll : roll) < kRolled)
        {
            ++turnStep;
        }

        break;
    }

    case kStepTurn:
    {
        // Pitch toward the climb (or the dive) for the height left, until the vertical speed's pull-out reaches it.
        if ((aiFlags & kAiFollowsTerrain) != 0 && height < wantedHeight)
        {
            height = wantedHeight;
        }

        toPoint = {pose.axes.axis[0].x, 0, pose.axes.axis[0].z};

        const int32_t left = sub(height, pose.position.y);

        normalize(toPoint);

        const int16_t vy = velocity.y;
        const int32_t pullOut = quotient(mul(mul(int32_t{pose.axes.axis[0].y}, vy), 3), 5);

        wantedRates.z = vy > 0 ? int16_t{0x1E} : static_cast<int16_t>(pitchLimit);

        const int32_t leftMagnitude = left < 0 ? x86::neg(left) : left;

        // (A pitch limit whose low 16 bits are 0 divides by zero: the original's fault, never met.)
        if (quotient(pullOut, wantedRates.z) < leftMagnitude && leftMagnitude >= kClimbClose)
        {
            int32_t angle = 0;

            if (static_cast<int32_t>(static_cast<uint32_t>(left) & 0xFFFFFFE0u) < -32000)
            {
                angle = -1000;
            }
            else
            {
                angle = sar(left, 5);

                if (angle >= 1000)
                {
                    angle = 1000;
                }
            }

            angle = shl(angle, 5);

            if (pitch == 0)
            {
                pitch = ai.climbSine;
            }

            if (angle < ai.diveSine)
            {
                angle = ai.diveSine;
            }
            else if (angle >= pitch)
            {
                angle = pitch;
            }

            toPoint.y = static_cast<int16_t>(angle);
            normalize(toPoint);

            int16_t length = 0;
            const Vector3s delta = halfTurn(*this, length);
            int32_t rate = length;

            if (delta.y <= 0)
            {
                rate = -rate;
            }

            wantedRates.z = static_cast<int16_t>(rate * 2);
        }
        else
        {
            ++turnStep;
        }

        break;
    }

    case kStepRollOut:
    {
        // Pitch back to level, upright.
        toPoint = {pose.axes.axis[0].x, 0, pose.axes.axis[0].z};
        normalize(toPoint);

        int16_t length = 0;
        const Vector3s delta = halfTurn(*this, length);
        int32_t rate = length;

        if (delta.y <= 0)
        {
            rate = -rate;
        }

        pose.axes.axis[1] = {0, kUp, 0};
        wantedRates.z = static_cast<int16_t>(rate * 2);
        fineUpright(*this);

        if (magnitude16(wantedRates.z) <= 4)
        {
            rates.z = 0;
            wantedRates.z = 0;
            pose.axes.axis[0] = toPoint;
            poseFine.axes.axis[0] = toFine(toPoint);
            renormalize(world, *this);
            turnStep = kStepLevel;

            return 1;
        }

        renormalize(world, *this);

        break;
    }

    default:
        break;
    }

    return 0;
}

int32_t AiAircraft::turnTo(World& world, const Vector3i& point)
{
    const data::AircraftAiData& ai = world.game.tables.aircraftTypes[typeIndex].ai;
    const Vector3i offset = toward(*this, point);

    trimAlpha = sar(sub(int32_t{800}, int32_t{indicatedSpeed}), 2);

    Axes& a = pose.axes;

    switch (turnStep)
    {
    case kStepLevel:
        if (levelOff(world) != 0)
        {
            ++turnStep;
        }

        break;

    case kStepBank:
    {
        // Bank toward the point.
        if (fromFm12(world))
        {
            const int32_t ahead = dot14(a.axis[0], toPoint);

            if (ahead > kLinedUp)
            {
                turnStep = kStepRollOut;
                return 0;
            }

            if (ahead > kNearlyLinedUp)
            {
                const int32_t aside = dot14(toPoint, a.axis[2]);

                wantedRates.y =
                    static_cast<int16_t>(shl(arctangent(world.game.trigTables(), x86::neg(aside), ahead), 2));

                return 0;
            }

            int32_t lean = ai.turnFactor;

            if (ahead <= kHalfLean)
            {
                lean = sar(lean, 1);
            }

            if (lean != 0)
            {
                // The point within one and a half turns' radius: no turn, upright.
                const int32_t radius = sar(mul(mul(lean, speed), speed), 15);
                const int32_t distance = approxLength3(offset.x, offset.y, offset.z);

                if (quotient(mul(radius, 3), 2) > distance)
                {
                    nearPoint = 2;
                    turnStep = kStepRollOut;
                    wantedUp = {0, kUp, 0};

                    return 0;
                }
            }

            const int16_t noseZ = a.axis[0].z;

            wantedUp.y = static_cast<int16_t>(lean);
            wantedUp.x = static_cast<int16_t>(sar(-int32_t{noseZ}, 1));
            wantedUp.z = static_cast<int16_t>(sar(int32_t{a.axis[0].x}, 1));

            const Vector3s toSide{static_cast<int16_t>(-noseZ), 0, a.axis[0].x};

            if (dot14(toPoint, toSide) < 0)
            {
                wantedUp.x = static_cast<int16_t>(sar(int32_t{a.axis[0].z}, 1));
                wantedUp.y = static_cast<int16_t>(lean);
                wantedUp.z = static_cast<int16_t>(sar(-int32_t{a.axis[0].x}, 1));
            }
        }
        else
        {
            const int16_t noseZ = static_cast<int16_t>(-a.axis[0].z);

            wantedUp = {noseZ, static_cast<int16_t>(ai.turnFactor), a.axis[0].x};

            const Vector3s toSide{noseZ, 0, a.axis[0].x};

            if (dot14(toPoint, toSide) < 0)
            {
                wantedUp = {a.axis[0].z, static_cast<int16_t>(ai.turnFactor), static_cast<int16_t>(-a.axis[0].x)};
            }
        }

        normalize(wantedUp);

        if (magnitude16(static_cast<int16_t>(rollToWantedUp(world))) < kRolled)
        {
            poseFine.axes.axis[0].y = 0;
            a.axis[0].y = 0;
            ++turnStep;
            renormalize(world, *this);
        }

        break;
    }

    case kStepTurn:
    {
        // The level turn at this bank, the nose kept level, until the turn needed is less than its pitch rate or the
        // point comes within the turn.
        poseFine.axes.axis[0].y = 0;
        a.axis[0].y = 0;
        renormalize(world, *this);
        velocity.y = 0;

        int16_t length = 0;

        halfTurn(*this, length);

        int16_t needed = static_cast<int16_t>(length * 2);
        int32_t perSpeed = speed;

        if (perSpeed <= 1)
        {
            perSpeed = 1;
        }

        perSpeed = quotient(kLevelTurnRate, perSpeed);

        const int16_t upY = a.axis[1].y;

        // (An up axis level, y 0, divides by zero: the original's fault, never met in a bank.)
        const int16_t pitchRate = static_cast<int16_t>(
            static_cast<int16_t>(static_cast<int16_t>(shl(quotient(0x200000, upY), 2)) - (upY >> 5)));

        wantedRates.z = static_cast<int16_t>(sar(mul(int32_t{pitchRate}, perSpeed), 9));
        wantedRates.y = static_cast<int16_t>(sar(mul(int32_t{static_cast<int16_t>(a.axis[2].y >> 5)}, perSpeed), 9));

        if (needed > 0x4000)
        {
            needed = 0x4000;
        }

        int32_t reach =
            quotient(mul(mul(int32_t{needed}, speed), 3), static_cast<int32_t>(length2(wantedRates.y, wantedRates.z)));

        reach = sar(reach, 1);

        if (approxLength3(offset.x, offset.y, offset.z) < reach)
        {
            nearPoint = 2;
        }

        if (wantedRates.z > needed || nearPoint == 2)
        {
            wantedUp = {0, kUp, 0};
            ++turnStep;
        }

        break;
    }

    case kStepRollOut:
        if (magnitude16(static_cast<int16_t>(rollToWantedUp(world))) < kRolled)
        {
            a.axis[1] = {0, kUp, 0};
            a.axis[0].y = 0;
            fineUpright(*this);
            poseFine.axes.axis[0].y = 0;
            renormalize(world, *this);
            turnStep = kStepLevel;
            wantedRates.x = 0;

            if (dot14(a.axis[0], toPoint) > 0 && nearPoint != 2)
            {
                return 1;
            }

            nearPoint = 1;

            return 2;
        }

        break;

    default:
        break;
    }

    return 0;
}

int32_t AiAircraft::flyTo(World& world, const Vector3i& point)
{
    trimAlpha = sar(sub(int32_t{800}, int32_t{indicatedSpeed}), 2);

    switch (manoeuvre)
    {
    case kFlyStraight:
        if (manoeuvreTime > 0)
        {
            if (climbTo(world, point.y, 0) != 0)
            {
                manoeuvre = kFlyTurn;
            }
        }
        else
        {
            // Aimed again: the point behind turns, else the steps to it (at most 0xA0) until the next aim.
            const Vector3i offset = toward(*this, point);

            if (static_cast<int16_t>(dot14(pose.axes.axis[0], toPoint)) <= 0)
            {
                ++manoeuvre;
            }
            else
            {
                uint16_t steps = static_cast<uint16_t>(quotient(approxLength3(offset.x, offset.y, offset.z), speed));

                if (steps >= kMostFlyToSteps)
                {
                    steps = kMostFlyToSteps;
                }

                manoeuvreTime = steps;
            }
        }

        break;

    case kFlyBehind:
        if (climbTo(world, pose.position.y, 0) != 0)
        {
            manoeuvre = kFlyStraight;
            return -1;
        }

        break;

    case kFlyTurn:
    {
        const int16_t turned = static_cast<int16_t>(turnTo(world, point));

        if (turned == 1)
        {
            ++manoeuvre;
            return -2;
        }

        if (turned == 2)
        {
            manoeuvre = kFlyStraight;
            return -1;
        }

        break;
    }

    case kFlyTrack:
    {
        // Every 16th step the nose set onto the point while it is far ahead; then there.
        if (slowIn > 0)
        {
            break;
        }

        const Vector3i offset = toward(*this, point);
        const int32_t beyond = sub(approxLength3(offset.x, offset.y, offset.z), shl(speed, 5));

        pose.axes.axis[1] = {0, kUp, 0};
        fineUpright(*this);

        const int16_t ahead = static_cast<int16_t>(dot14(pose.axes.axis[0], toPoint));

        if (beyond > 0 && ahead > kOnTrack)
        {
            pose.axes.axis[0] = toPoint;
            poseFine.axes.axis[0] = toFine(toPoint);
            renormalize(world, *this);

            break;
        }

        manoeuvre = kFlyStraight;
        renormalize(world, *this);

        return -1;
    }

    default:
        break;
    }

    return 0;
}

int32_t AiAircraft::modeRoute(World& world)
{
    int32_t result = 0;

    aiFlags |= kAiFollowsTerrain;

    const Waypoint& point = route[waypoint];

    if (modeStep == 1)
    {
        const int32_t turned = turnTo(world, point.position);

        if (turned == 1)
        {
            ++modeStep;
            manoeuvreTime = 0x10;
            startHeight = point.position.y;
        }
        else if (turned == 2)
        {
            result = -1;
        }
    }
    else if (modeStep == 2)
    {
        result = flyTo(world, point.position);
    }

    if (result == -1)
    {
        // A waypoint that locks the altitude: no terrain following, the collision check on the ground and its
        // objects; one that unlocks it the other way.
        if (point.kind == kAiPointLockAltitude)
        {
            aiFlags |= kAiAltitudeLocked;
            collision.flags = static_cast<uint8_t>(collision.flags | kCollideTerrain | kCollideCellObjects);

            return result;
        }

        if (point.kind == kAiPointUnlockAltitude)
        {
            unlockAltitude();
        }
    }

    return result;
}

} // namespace reborn::sim
