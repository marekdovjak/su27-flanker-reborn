#include "sim/Collision.h"

#include "core/FixedMath.h"
#include "core/Pose.h"
#include "core/X86.h"
#include "sim/GroundObjects.h"
#include "sim/MapCells.h"
#include "sim/World.h"

namespace reborn::sim
{

using namespace core;
using namespace core::fixed;

namespace
{
constexpr uint8_t kCellObjectsAgain = 0x23;
constexpr uint8_t kObjectsAgain = 0x70;
constexpr uint8_t kGroundAgain = 0x23;
constexpr int32_t kLowObjectBelow = 0x1900; // the ground objects are looked for under this height
constexpr int32_t kNearestCellObject = 8;   // the most steps a near ground object counts
constexpr int32_t kNearObject = 30000;      // nearer, a moving object's steps come from the closing speed
constexpr int32_t kNotClosing = 0x18;
constexpr uint16_t kSkippedKind = 0x2000; // the kinds kCollideSkipKinds leaves out
constexpr uint32_t kCollidable = 0x8;     // the moving objects another one can hit
constexpr int32_t kTerrainSteps = 32;     // the ground's relief is looked at along this many steps of the velocity

// A look's counter at its end: at most 2 left is the next check, else 2 less.
void lookAgain(uint8_t& in)
{
    in = in <= 2 ? uint8_t{1} : static_cast<uint8_t>(in - 2);
}

// The map cells' objects within (speed + 4 x its radius + 600) x 8 of a moving object below 0x1900: the steps to the
// nearest one ahead of it (at most kNearestCellObject). One within a step of its speed is looked at by the box test of
// the two (a hit, or its steps: M6d, sim.md "The collision check"), taken here as a near miss (1 step). With
// kCollideSkipKinds the kinds of flag 0x2000 are left out.
int32_t nearCellObjects(World& world, const SimObject& object, int32_t ownRadius, uint8_t checkFlags)
{
    int32_t nearest = kNearestCellObject;
    if (world.groundStore == nullptr)
    {
        return nearest;
    }
    Vector3s direction = object.velocity;
    normalize(direction);
    const data::ObjectKindTable& kinds = world.game.kinds;
    GroundQuery query(world.groundStore->cells, kinds, object.pose.position,
                      x86::mul(x86::add(x86::add(object.speed, x86::mul(ownRadius, 4)), 600), 8), 0);
    while (query.next())
    {
        const CellEntry& entry = query.entry();
        const GroundObject* found = query.object();
        const uint32_t kind = (found != nullptr ? found->kind : entry.kind) & 0x1FF;
        if ((checkFlags & kCollideSkipKinds) != 0 && (kinds[kind].flags & kSkippedKind) != 0)
        {
            continue;
        }
        const Vector3i at = found != nullptr ? found->pose.position : query.entryPosition();
        const int32_t radii = x86::add(int32_t{kinds[kind].radius}, ownRadius);
        const int32_t distance = x86::sar(query.distance(), 5);
        if (distance > radii)
        {
            // Ahead of it, and within the distance less a sixteenth less the radii.
            const int32_t reach = x86::add(x86::sar(distance, 4), radii);
            const Vector3s offset{static_cast<int16_t>(x86::sar(x86::sub(at.x, object.pose.position.x), 5)),
                                  static_cast<int16_t>(x86::sar(x86::sub(at.y, object.pose.position.y), 5)),
                                  static_cast<int16_t>(x86::sar(x86::sub(at.z, object.pose.position.z), 5))};
            const int32_t ahead = dot14(offset, direction);
            if (ahead <= 0 || x86::sub(x86::sub(distance, reach), ahead) > 0)
            {
                continue;
            }
        }
        const int32_t left = x86::shl(x86::sub(distance, radii), 5);
        if (left <= object.speed)
        {
            // Within a step: the box test (M6d), a near miss here.
            if (nearest > 1)
            {
                nearest = 1;
            }
            continue;
        }
        const int32_t steps = x86::idiv(x86::Dividend<int32_t>{left}, object.speed).quotient;
        if (nearest > steps)
        {
            nearest = steps;
        }
    }
    return nearest;
}
} // namespace

void Collision::init(uint8_t withFlags, uint8_t steps)
{
    flags = withFlags;
    countdown = steps;
    objectsIn = 1;
    cellObjectsIn = 1;
    groundIn = 1;
}

CollisionHit Collision::check(World& world, SimObject& object)
{
    // The player's own radius widens every reach; any other object's is 0.
    const int32_t ownRadius = &object == &world.player ? world.game.kinds[world.player.kind & 0x1FF].radius : 0;
    const Vector3i& at = object.pose.position;

    if (cellObjectsIn == 0)
    {
        cellObjectsIn = kCellObjectsAgain;
        if (object.speed > 0)
        {
            const int32_t height = at.y;
            if (height < kLowObjectBelow)
            {
                cellObjectsIn = static_cast<uint8_t>(nearCellObjects(world, object, ownRadius, flags));
            }
            else
            {
                const int16_t closing =
                    static_cast<int16_t>(static_cast<int16_t>(x86::sar(object.speed, 1)) - int32_t{object.velocity.y});
                if (closing > 0)
                {
                    const int32_t above = x86::sub(height, kLowObjectBelow);
                    if (x86::sar(above, 5) < closing)
                    {
                        const int32_t steps = x86::idiv(x86::Dividend<int32_t>{above}, int32_t{closing}).quotient;
                        if (steps < kCellObjectsAgain)
                        {
                            cellObjectsIn = static_cast<uint8_t>(steps);
                        }
                    }
                }
            }
            lookAgain(cellObjectsIn);
        }
    }

    if (objectsIn == 0)
    {
        objectsIn = kObjectsAgain;
        for (SimObject* other = world.objects.first(); other != nullptr; other = other->next())
        {
            if ((other->flags & kObjectMoving) != kObjectMoving || (other->flags & kCollidable) == 0 ||
                other == &object)
            {
                continue;
            }
            const int32_t distance =
                approxLength3(x86::sub(at.x, other->pose.position.x), x86::sub(at.y, other->pose.position.y),
                              x86::sub(at.z, other->pose.position.z));
            const int32_t reach =
                x86::shl(x86::add(int32_t{world.game.kinds[other->kind & 0x1FF].radius}, ownRadius), 5);
            int32_t steps = 0;
            if (x86::sub(distance, reach) < 0)
            {
                // Within the two radii: the box test of the two over a step and its hit (M6d, sim.md "The collision
                // check"); taken as a near miss.
                steps = 1;
            }
            else if (distance < kNearObject)
            {
                Vector3s relative{static_cast<int16_t>(object.velocity.x - other->velocity.x),
                                  static_cast<int16_t>(object.velocity.y - other->velocity.y),
                                  static_cast<int16_t>(object.velocity.z - other->velocity.z)};
                const int16_t closingSpeed = static_cast<int16_t>(approxLength3(relative.x, relative.y, relative.z));
                normalize(relative);
                const Vector3s toOther{
                    static_cast<int16_t>(static_cast<int16_t>(other->pose.position.x) - static_cast<int16_t>(at.x)),
                    static_cast<int16_t>(static_cast<int16_t>(other->pose.position.y) - static_cast<int16_t>(at.y)),
                    static_cast<int16_t>(static_cast<int16_t>(other->pose.position.z) - static_cast<int16_t>(at.z))};
                const int32_t ahead = dot14(toOther, relative);
                const int32_t gap = x86::sub(distance, x86::sar(x86::add(distance, reach), 4));
                if (ahead > 0 && x86::sub(gap, ahead) < 0 && closingSpeed > 0)
                {
                    steps = x86::idiv(x86::Dividend<int32_t>{gap}, int32_t{closingSpeed}).quotient;
                }
                else
                {
                    steps = kNotClosing;
                }
            }
            else
            {
                steps = x86::sar(distance, 11);
            }
            if (static_cast<int32_t>(objectsIn) > steps)
            {
                objectsIn = static_cast<uint8_t>(steps);
            }
        }
        lookAgain(objectsIn);
    }

    if (groundIn == 0)
    {
        groundIn = kGroundAgain;
        if ((flags & kCollideTerrain) == 0)
        {
            // The sea level: the steps until the height falls to 0 at a quarter of the speed less the climb.
            const int16_t falling =
                static_cast<int16_t>(static_cast<int16_t>(x86::sar(object.speed, 2)) - int32_t{object.velocity.y});
            if (falling > 0)
            {
                const int32_t height = at.y;
                if (x86::sar(height, 5) < falling)
                {
                    groundIn =
                        static_cast<uint8_t>(x86::idiv(x86::Dividend<int32_t>{height}, int32_t{falling}).quotient);
                    if (groundIn == 0)
                    {
                        const int32_t vy = object.velocity.y;
                        if (x86::add(at.y, vy) < 0)
                        {
                            // Onto the height 0 along its velocity (the height's low 16 bits, as the original).
                            const int32_t low = static_cast<int16_t>(at.y);
                            object.pose.position.x = x86::sub(
                                object.pose.position.x,
                                x86::idiv(x86::Dividend<int32_t>{x86::mul(int32_t{object.velocity.x}, low)}, vy)
                                    .quotient);
                            object.pose.position.z = x86::sub(
                                object.pose.position.z,
                                x86::idiv(x86::Dividend<int32_t>{x86::mul(int32_t{object.velocity.z}, low)}, vy)
                                    .quotient);
                            object.pose.position.y = 0;
                            object.poseFine.position = positionToFine(object.pose.position);
                            return CollisionHit::Ground;
                        }
                        groundIn = 1;
                    }
                }
            }
        }
        else if (world.ground != nullptr)
        {
            // The ground's relief along kTerrainSteps steps of the velocity (the AI's locked altitude): met within a
            // step's share (0x4000 / 32 = 0x200), the object is put on its point and hit.
            const Vector3i ahead{x86::add(x86::mul(int32_t{object.velocity.x}, kTerrainSteps), at.x),
                                 x86::add(x86::mul(int32_t{object.velocity.y}, kTerrainSteps), at.y),
                                 x86::add(x86::mul(int32_t{object.velocity.z}, kTerrainSteps), at.z)};
            Vector3i point{};
            const int16_t fraction = world.ground->segmentHit(at, ahead, point);
            if (fraction >= 0)
            {
                groundIn = static_cast<uint8_t>(fraction >> 9);
                if (groundIn == 0)
                {
                    object.pose.position = point;
                    object.poseFine.position = positionToFine(object.pose.position);
                    return CollisionHit::Ground;
                }
            }
        }
        lookAgain(groundIn);
    }

    const uint8_t ground = groundIn;
    countdown = ground;
    const uint8_t withCells = flags & kCollideCellObjects;
    const uint8_t withObjects = flags & kCollideObjects;
    if (withCells != 0 && cellObjectsIn < ground)
    {
        countdown = cellObjectsIn;
    }
    if (withObjects != 0 && countdown > objectsIn)
    {
        countdown = objectsIn;
    }
    const uint8_t taken = static_cast<uint8_t>(countdown);
    groundIn = static_cast<uint8_t>(ground - taken);
    if (withCells != 0)
    {
        cellObjectsIn = static_cast<uint8_t>(cellObjectsIn - taken);
    }
    if (withObjects != 0)
    {
        objectsIn = static_cast<uint8_t>(objectsIn - taken);
    }
    return CollisionHit::None;
}

} // namespace reborn::sim
