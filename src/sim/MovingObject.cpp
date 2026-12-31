#include "sim/MovingObject.h"

#include "core/X86.h"
#include "sim/World.h"

namespace reborn::sim
{

namespace x86 = core::x86;
namespace fixed = core::fixed;

void MovingObject::constructMoving(const World& world, uint32_t objectKind)
{
    const data::ObjectKind& table = world.game.kinds[objectKind & 0x1FF];

    id = 0;
    side = 0;
    kind = objectKind;
    flags = (static_cast<uint32_t>(table.flags) & ~uint32_t{data::kKindOwnBits}) | kObjectMovingParts;
    health = static_cast<uint16_t>(table.health);
    reportedTo = 0;
    ecm = 0;
    changed = 0;
    pose = {fixed::identityAxes(), {0, 0, 0}};
    drawn = pose;
    poseFine = fixed::identityPoseFine();
    velocity = {0, 0, 0};
    speed = 0;
    aircraftVelocity = {0, 0, 0};
    created = world.clock;
}

void MovingObject::placed()
{
    poseFine.axes = fixed::toFine(pose.axes);
    poseFine.position = fixed::positionToFine(pose.position);
    drawn = pose;
}

void MovingObject::oldStep(World&)
{
    pose.position = {x86::add(pose.position.x, int32_t{velocity.x}), x86::add(pose.position.y, int32_t{velocity.y}),
                     x86::add(pose.position.z, int32_t{velocity.z})};
}

void MovingObject::flightModelStep(World&)
{
    poseFine.position = {x86::add(poseFine.position.x, int32_t{velocity.x}),
                         x86::add(poseFine.position.y, int32_t{velocity.y}),
                         x86::add(poseFine.position.z, int32_t{velocity.z})};
    pose.position = fixed::positionFromFine(poseFine.position);
}

} // namespace reborn::sim
