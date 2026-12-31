#include "sim/SmokePlume.h"

#include "core/X86.h"
#include "sim/World.h"

namespace reborn::sim
{

namespace x86 = core::x86;
namespace fixed = core::fixed;

void SmokePlume::construct(const World& world, SimObject* object, int32_t ofSize)
{
    const data::ObjectKind& kind0 = world.game.kinds[0];

    id = 0;
    side = 0;
    kind = 0;
    flags = kObjectSteps;
    health = static_cast<uint16_t>(kind0.health);
    reportedTo = 0;
    ecm = 0;
    pose = {fixed::identityAxes(), {0, 0, 0}};
    drawn = pose;
    poseFine = fixed::identityPoseFine();
    velocity = {0, 0, 0};
    speed = 0;
    aircraftVelocity = {0, 0, 0};
    followed = object;
    size = static_cast<int16_t>(x86::sar(int32_t{static_cast<int16_t>(ofSize)}, 2));
    age = 0;
}

void SmokePlume::makeAt(const World& world, const fixed::Vector3i& at, int32_t ofSize, int32_t firstAge)
{
    construct(world, nullptr, ofSize);
    age = firstAge;
    pose.position = at;
    drawn.position = at;
    poseFine.position = fixed::positionToFine(at);
}

void SmokePlume::makeFollowing(const World& world, SimObject* object, int32_t ofSize)
{
    construct(world, object, ofSize);
}

StepResult SmokePlume::step(World&)
{
    age = x86::add(age, 1);

    const bool finished = followed == nullptr ? age >= kAgeEnd : (followed->flags & kObjectAlive) == 0;

    return finished ? StepResult::Finished : StepResult::Going;
}

} // namespace reborn::sim
