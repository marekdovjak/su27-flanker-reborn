#include "sim/RemoteAircraft.h"

#include "core/X86.h"
#include "sim/Atmosphere.h"
#include "sim/World.h"

namespace reborn::sim
{

namespace x86 = core::x86;
namespace fixed = core::fixed;
using fixed::Vector3i;
using fixed::Vector3s;

namespace
{
constexpr int32_t kMostChange = 0x18;     // the velocity's change in a step, its length
constexpr int32_t kTurnsAbove = 0x78;     // the speed above which the change turns it
constexpr int32_t kAirPeriod = 0xF;       // the steps between two looks at the air
constexpr int32_t kHighestAir = 20000;    // metres
constexpr int32_t kRollRateFineShift = 3; // the roll rate of a 128 Hz step

int16_t low16(int32_t value)
{
    return static_cast<int16_t>(value);
}

// One component of the change of velocity: an eighth of the way to `ahead` and the state's velocity instead of the own,
// everything in 16 bits.
int16_t pull(int32_t ahead, int32_t at, int16_t own, int16_t states)
{
    const int32_t way = low16(low16(ahead) - low16(at));

    return low16((way >> 3) - own + states);
}

int16_t quarter(int16_t to, int16_t from)
{
    return low16(low16(to - from) >> 2);
}

Vector3s quarter(const Vector3s& to, const Vector3s& from)
{
    return {quarter(to.x, from.x), quarter(to.y, from.y), quarter(to.z, from.z)};
}

Vector3i quarter(const Vector3i& to, const Vector3i& from)
{
    const Vector3i way = fixed::sub(to, from);

    return {x86::sar(way.x, 2), x86::sar(way.y, 2), x86::sar(way.z, 2)};
}

Vector3s added(const Vector3s& a, const Vector3s& b)
{
    return {low16(a.x + b.x), low16(a.y + b.y), low16(a.z + b.z)};
}

// `component` << 14 / speed: what the change is of the way made in a step.
int32_t share(int16_t component, int32_t speed)
{
    return x86::idiv(x86::Dividend<int32_t>{x86::shl(int32_t{component}, 14)}, speed).quotient;
}
} // namespace

void RemoteAircraft::begin()
{
    id = 0;
    side = 0;
    kind = 0;
    flags = 0;
    health = 0;
    reportedTo = 0;
    ecm = 0;
    changed = 0;
    pose = {fixed::identityAxes(), {0, 0, 0}};
    poseFine = fixed::identityPoseFine();
    drawn = pose;
    velocity = {};
    speed = 0;
    aircraftVelocity = {};
    group = {};
    groupExtra = {};
    typeIndex = 0;
    route = nullptr;
    waypointCount = 0;
    waypoint = 0;
    number = 0;
    name = {};
    pilotOutToSend = false;
    created = 0;
    leader = nullptr;
    joinId = 0;
    tailId = 0;
    targetId = 0;
    flightFlags = 0;
    alpha = 0;
    beta = 0;
    indicatedSpeed = 0;
    mach = 0;
    rates = {};
    switches = {};
    stations = {};
    state = {};
    lagSteps = 0;
    stepsSince = 0;
    airIn = 0;
}

void RemoteAircraft::stateRead(int32_t lag)
{
    stepsSince = 0;
    lagSteps = lag;
    indicatedSpeed = low16(speed);

    for (size_t i = 0; i < state.axis.size(); ++i)
    {
        state.axisFine[i] = fixed::toFine(state.axis[i]);
    }
}

StepResult RemoteAircraft::step(World& world)
{
    // Where the state's aircraft is by now (its velocity a step at a time: the sum wraps as the original's).
    const int32_t steps = low16(low16(lagSteps) + low16(stepsSince));
    const Vector3i ahead{x86::add(state.position.x, x86::mul(int32_t{state.velocity.x}, steps)),
                         x86::add(state.position.y, x86::mul(int32_t{state.velocity.y}, steps)),
                         x86::add(state.position.z, x86::mul(int32_t{state.velocity.z}, steps))};
    Vector3s change{pull(ahead.x, pose.position.x, velocity.x, state.velocity.x),
                    pull(ahead.y, pose.position.y, velocity.y, state.velocity.y),
                    pull(ahead.z, pose.position.z, velocity.z, state.velocity.z)};

    do
    {
        change = {low16(change.x >> 1), low16(change.y >> 1), low16(change.z >> 1)};
    } while (low16(static_cast<int32_t>(fixed::length(change))) > kMostChange);

    velocity = added(velocity, change);

    if (speed <= kTurnsAbove)
    {
        rates.y = 0;
        rates.z = 0;
    }
    else
    {
        change.y = low16(change.y + 1);

        const Vector3s own = fixed::toInner(pose.axes, change);

        if (low16(static_cast<int32_t>(fixed::length(own))) < speed)
        {
            rates.y = low16((-(share(own.z, speed) + rates.y) >> 2) + rates.y);
            rates.z = low16(((share(own.y, speed) - rates.z) >> 2) + rates.z);
        }
    }

    if (--airIn < 0)
    {
        int32_t height = x86::sar(pose.position.y, 5);

        height = height < 1 ? 1 : (height < kHighestAir ? height : kHighestAir);
        mach = airAt(world.atmosphere, height, speed).mach;
        airIn = kAirPeriod;
    }

    if (++stepsSince > kStepsWithoutState)
    {
        flags &= ~uint32_t{kObjectNotRemovable};
        return StepResult::Finished;
    }

    return (flags & kObjectAlive) == 0 ? StepResult::Finished : StepResult::Going;
}

void RemoteAircraft::oldStep(World&)
{
    pose.position = {x86::add(pose.position.x, int32_t{velocity.x}), x86::add(pose.position.y, int32_t{velocity.y}),
                     x86::add(pose.position.z, int32_t{velocity.z})};
    pose.axes.axis[0] = added(pose.axes.axis[0], quarter(state.axis[0], pose.axes.axis[0]));

    const Vector3s turn = quarter(state.axis[1], pose.axes.axis[1]);

    pose.axes.axis[1] = added(pose.axes.axis[1], turn);
    fixed::orthonormalize(pose.axes);
    rates.x = low16(fixed::dot14(turn, pose.axes.axis[2]));
}

void RemoteAircraft::flightModelStep(World&)
{
    poseFine.position = {x86::add(poseFine.position.x, int32_t{velocity.x}),
                         x86::add(poseFine.position.y, int32_t{velocity.y}),
                         x86::add(poseFine.position.z, int32_t{velocity.z})};
    poseFine.axes.axis[0] = fixed::add(poseFine.axes.axis[0], quarter(state.axisFine[0], poseFine.axes.axis[0]));

    const Vector3i turn = quarter(state.axisFine[1], poseFine.axes.axis[1]);

    poseFine.axes.axis[1] = fixed::add(poseFine.axes.axis[1], turn);
    static_cast<void>(fixed::orthonormalizeFine(poseFine.axes));
    rates.x = low16(x86::sar(fixed::dotFine(turn, poseFine.axes.axis[2]), kRollRateFineShift));
    pose.axes = fixed::fromFine(poseFine.axes);
    pose.position = fixed::positionFromFine(poseFine.position);
}

void RemoteAircraft::receive(World&, const Message& message)
{
    // Its own computer flies it to the ground: here it is no target of the mission any more, and no longer alive.
    if (message.kind == kMessageDestroyed)
    {
        flags &= ~(kDestroyedClears | kObjectAlive);
    }
}

} // namespace reborn::sim
