// The chase view's camera (.claude/docs/scene.md "The chase view"): behind the object watched at its own angles and
// distance in the object's axes, drawn there with a lag: a quarter of the way of the axes at each picture, the position
// by a velocity that is corrected each sub-step of the clock (1/128 s) by the way left and by the object's velocity.
#include "core/X86.h"
#include "scene/Views.h"
#include "sim/Aircraft.h"
#include "sim/World.h"

namespace reborn::scene
{

namespace x86 = core::x86;
namespace fixed = core::fixed;
using fixed::Vector3i;
using fixed::Vector3s;

namespace
{
constexpr int16_t kTurn = 0x80;      // a key's turn
constexpr int16_t kTurnMost = 0x555; // the angles' limit to each side
constexpr int16_t kStraightHeading = -0x88;
constexpr int16_t kStraightPitch = -0x5B;
constexpr int32_t kNearer = 0x3333; // a key's part of the distance, of 0x4000
constexpr int32_t kFarther = 0x5000;
constexpr int16_t kLeastDistance = 0x28;
constexpr int16_t kMostDistance = 0x100;
constexpr int32_t kMostUnits = 0x4000; // the camera nearer than so many units
constexpr int32_t kGoneSteps = 0x30;
constexpr int32_t kLowest = 0x3A;      // the wanted camera's height
constexpr int32_t kLowestFine = 0x1D0; // the camera's, in 1/8 units
constexpr int32_t kCatchUp = 0x180;    // sub-steps of the faster way after a command
constexpr uint32_t kFlagWeapon = 0x100;

bool alive(const sim::SimObject* object)
{
    return object != nullptr && (object->flags & sim::kObjectAlive) != 0;
}

int16_t scaled(int16_t distance, int32_t part)
{
    return static_cast<int16_t>(x86::sar(x86::mul(int32_t{distance}, part), 14));
}

int16_t turned(int16_t angle, int16_t by)
{
    const int32_t sum = int32_t{angle} + by;

    return static_cast<int16_t>(sum > kTurnMost ? kTurnMost : sum < -kTurnMost ? -kTurnMost : sum);
}

// The clock in its sub-steps (1/128 s).
int32_t subSteps(const sim::World& world)
{
    return x86::add(world.frameClock.part, x86::shl(static_cast<int32_t>(world.frameClock.steps), 3));
}

// Where the object is for its chase camera: an aircraft's flight path, another's pose.
const fixed::Pose& poseOf(const sim::SimObject& object)
{
    return (object.flags & sim::kObjectAircraft) != 0 ? static_cast<const sim::Aircraft&>(object).flightPose()
                                                      : object.pose;
}

void approachQuarter(Vector3i& v, const Vector3i& to)
{
    v = {x86::add(v.x, x86::sar(x86::sub(to.x, v.x), 2)), x86::add(v.y, x86::sar(x86::sub(to.y, v.y), 2)),
         x86::add(v.z, x86::sar(x86::sub(to.z, v.z), 2))};
}
} // namespace

void Views::chaseCommand(sim::World& world, ViewKind view, uint8_t key)
{
    OutsideViewState& state = *objectView(view);

    switch (key)
    {
    case kCommandEnter:
    case kCommandWeapon:
        break;

    case kCommandLetGo:
        state.object.set(nullptr);
        return;

    case sim::kKeyNumStar:
        state.distance = scaled(state.distance, kNearer);
        break;

    case sim::kKeyNumSlash:
        state.distance = scaled(state.distance, kFarther);
        break;

    case sim::kKeyNumLock:
        state.object.set(nullptr);
        break;

    case sim::kKeyNum8:
        state.pitch = turned(state.pitch, -kTurn);
        break;

    case sim::kKeyNum2:
        state.pitch = turned(state.pitch, kTurn);
        break;

    case sim::kKeyNum4:
        state.heading = turned(state.heading, kTurn);
        break;

    case sim::kKeyNum6:
        state.heading = turned(state.heading, -kTurn);
        break;

    case sim::kKeyNum5:
        state.pitch = kStraightPitch;
        state.heading = kStraightHeading;
        break;

    default:
        return;
    }

    const sim::SimObject* const watched = state.object.get();

    if (!alive(watched))
    {
        objectNext(world, view);
        return;
    }

    state.distance = state.distance < kLeastDistance  ? kLeastDistance
                     : state.distance > kMostDistance ? kMostDistance
                                                      : state.distance;

    const fixed::TrigTables trig = world.game.trigTables();
    const int16_t heading = x86::add(state.heading, int16_t{4});
    const int16_t pitch = x86::add(state.pitch, int16_t{5});
    const int32_t level = static_cast<int16_t>(fixed::cosine(trig, pitch));

    outsideDirection.x = static_cast<int16_t>(
        x86::sar(x86::mul(int32_t{static_cast<int16_t>(fixed::cosine(trig, heading))}, level), 14));
    outsideDirection.y = static_cast<int16_t>(fixed::sine(trig, pitch));
    outsideDirection.z =
        static_cast<int16_t>(x86::sar(x86::mul(int32_t{static_cast<int16_t>(fixed::sine(trig, heading))}, level), 14));

    const int32_t radius = world.game.kinds[watched->kind & 0x1FF].radius;

    for (;;)
    {
        outsideDistance = x86::mul(radius, int32_t{state.distance});

        if ((watched->flags & sim::kObjectMoving) == 0)
        {
            outsideDistance = x86::shl(outsideDistance, 1);
        }
        else if ((watched->flags & kFlagWeapon) != 0)
        {
            outsideDistance = x86::sar(outsideDistance, 1);
        }

        if (outsideDistance < kMostUnits)
        {
            break;
        }

        state.distance = scaled(state.distance, kNearer);
    }

    chaseCamera.catchUpUntil = subSteps(world);

    if (key == kCommandEnter)
    {
        chaseCamera.placedAt = chaseCamera.catchUpUntil;
        chaseWanted(world, *watched, chaseCamera);

        return;
    }

    chaseCamera.catchUpUntil = x86::add(chaseCamera.catchUpUntil, kCatchUp);
}

void Views::chaseWanted(sim::World&, const sim::SimObject& watched, ChaseCamera& aim) const
{
    const fixed::Pose& pose = poseOf(watched);
    const Vector3s back = fixed::toOuter(pose.axes, outsideDirection);
    const int32_t distance = static_cast<int16_t>(outsideDistance);
    const auto away = [distance](int16_t part)
    { return int32_t{static_cast<int16_t>(x86::sar(x86::mul(int32_t{part}, distance), 14))}; };
    const int32_t height = x86::sub(pose.position.y, away(back.y));

    aim.position = fixed::positionToFine({x86::sub(pose.position.x, away(back.x)), height < kLowest ? kLowest : height,
                                          x86::sub(pose.position.z, away(back.z))});

    const Vector3s& up = pose.axes.axis[1];

    aim.ahead = fixed::toFine(pose.axes.axis[0]);
    aim.down = fixed::toFine(Vector3s{x86::neg(up.x), x86::neg(up.y), x86::neg(up.z)});
    aim.velocity = {watched.velocity.x, watched.velocity.y, watched.velocity.z};
}

void Views::chaseShow(sim::World&, const Vector3i& eye, const Vector3s& up)
{
    camera.pose.axes = fixed::lookAlong(fixed::fromFine(chaseCamera.ahead), up, 0xFF, camera.pose.axes.axis[1]);
    camera.pose.position = eye;
    drawn = true;
}

void Views::chaseDraw(sim::World& world, ViewKind view)
{
    OutsideViewState& state = *objectView(view);
    ChaseCamera& c = chaseCamera;
    const sim::SimObject* watched = state.object.get();

    if (!alive(watched))
    {
        if (watched != nullptr && goneClock == 0)
        {
            // Just gone: the camera to its place, the axis' length back, and still for a while.
            goneClock = x86::add(static_cast<int32_t>(world.clock), kGoneSteps);

            const Vector3i at = fixed::positionToFine(watched->pose.position);

            c.position = {x86::sub(at.x, c.ahead.x), x86::sub(at.y, c.ahead.y), x86::sub(at.z, c.ahead.z)};
            chaseShow(world, fixed::positionFromFine(c.position), Vector3s{0, -0x4000, 0});

            return;
        }

        if (watched != nullptr &&
            static_cast<int16_t>(static_cast<int16_t>(goneClock) - static_cast<int16_t>(world.clock)) > 0)
        {
            drawn = true;
            return;
        }

        objectNext(world, view);

        if (state.object.get() == nullptr)
        {
            return;
        }
    }

    objectFollowWeapon(world, view);
    watched = state.object.get();

    ChaseCamera aim;

    chaseWanted(world, *watched, aim);

    const int32_t now = subSteps(world);
    uint16_t left = static_cast<uint16_t>(x86::sub(now, c.placedAt));

    if (left != 0)
    {
        c.placedAt = now;
        approachQuarter(c.down, aim.down);
        approachQuarter(c.ahead, aim.ahead);

        // (The original's slip, kept: the simulation's clock in whole steps against the sub-steps' moment.)
        const bool faster =
            static_cast<int16_t>(static_cast<int16_t>(world.clock) - static_cast<int16_t>(c.catchUpUntil)) < 0;
        const uint32_t wayShift = faster ? 5 : 7;
        const uint32_t velocityShift = faster ? 4 : 5;

        for (; left != 0; --left)
        {
            const int32_t share = int32_t{static_cast<int16_t>(left)} * 2;

            const auto move = [&](int32_t& position, int32_t& velocity, int32_t toPosition, int32_t toVelocity)
            {
                const int32_t way =
                    x86::sub(x86::idiv(int64_t{x86::sub(toPosition, position)}, share).quotient, velocity);
                const int32_t slower = x86::sub(toVelocity, velocity);

                velocity = x86::add(velocity, x86::sar(way, wayShift));
                velocity = x86::add(velocity, x86::sar(slower, velocityShift));
                position = x86::add(position, velocity);
            };

            move(c.position.x, c.velocity.x, aim.position.x, aim.velocity.x);
            move(c.position.y, c.velocity.y, aim.position.y, aim.velocity.y);
            move(c.position.z, c.velocity.z, aim.position.z, aim.velocity.z);

            if (c.position.y < kLowestFine)
            {
                c.position.y = kLowestFine;
            }
        }
    }

    eyeHeight = x86::sar(c.position.y, 3);

    Vector3i eye = fixed::positionFromFine(c.position);

    if (world.drawnPrediction && world.frameClock.speed != 0)
    {
        const auto ahead = [&world](int16_t velocity)
        {
            const int32_t way = x86::shl(x86::mul(int32_t{velocity}, world.frameClock.predictAheadMs), 4);

            return x86::idiv(int64_t{way}, int32_t{1000}).quotient;
        };

        eye = {x86::add(eye.x, ahead(watched->velocity.x)), x86::add(eye.y, ahead(watched->velocity.y)),
               x86::add(eye.z, ahead(watched->velocity.z))};
    }

    chaseShow(world, eye, fixed::fromFine(c.down));

    const fixed::Pose& at = watched->drawn;

    camera.subject = CameraSubject{
        watched->id, false,
        Vector3i{x86::sub(eye.x, at.position.x), x86::sub(eye.y, at.position.y), x86::sub(eye.z, at.position.z)},
        camera.pose.axes, true};
}

} // namespace reborn::scene
