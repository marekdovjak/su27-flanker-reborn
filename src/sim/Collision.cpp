#include "sim/Collision.h"

#include "core/FixedMath.h"
#include "core/Pose.h"
#include "core/X86.h"
#include "sim/GroundObjects.h"
#include "sim/MapCells.h"
#include "sim/World.h"

#include <array>
#include <cstddef>
#include <span>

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

constexpr int32_t kWholeWay = 0x4000;   // a step of the box test (8 steps of the velocity)
constexpr int32_t kWithinAStep = 0x800; // an eighth of it

// A look's counter at its end: at most 2 left is the next check, else 2 less.
void lookAgain(uint8_t& in)
{
    in = in <= 2 ? uint8_t{1} : static_cast<uint8_t>(in - 2);
}

// The map cells' objects within (speed + 4 x its radius + 600) x 8 of a moving object below 0x1900: the steps to the
// nearest one ahead of it (at most kNearestCellObject). One within a step of its speed is looked at by the box test of
// the two (a map's own object as a passing ground object): its steps, or 0 and the look ends there: hit. With
// kCollideSkipKinds the kinds of flag 0x2000 are left out.
int32_t nearCellObjects(World& world, SimObject& object, int32_t ownRadius, uint8_t checkFlags)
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
                      x86::mul(x86::add(x86::add(object.speed, x86::mul(ownRadius, 4)), 600), 8), 0,
                      world.corrections.has(data::Correction::HighGround));

    while (query.next())
    {
        CellEntry& entry = query.entry();
        const GroundObject* found = query.object();

        if (found != nullptr)
        {
            entry.kind = static_cast<uint16_t>(found->kind);
            entry.health = static_cast<int16_t>(found->health);
        }

        const uint32_t kind = entry.kind & 0x1FF;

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
            GroundObject* held = holdGroundObject(world, query);

            if (held == nullptr)
            {
                continue; // this code's limit (GroundStore::passingNotMade)
            }

            const int32_t steps = boxTest(world, object, *held);

            releaseGroundObject(*held);

            if (steps == 0)
            {
                return 0;
            }

            if (nearest > steps)
            {
                nearest = steps;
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

// One side pair of the box: which side of it a coordinate lies beyond.
enum BoxSide : uint8_t
{
    kBelow = 1,
    kAbove = 2,
};

uint8_t sideOf(int32_t at, int32_t half)
{
    if (at > half)
    {
        return kAbove;
    }

    return x86::neg(half) > at ? static_cast<uint8_t>(kBelow) : uint8_t{0};
}
} // namespace

int32_t segmentInBox(const Vector3i& half, const Vector3i& from, const Vector3i& to)
{
    // The axes in the order the ends are looked at: z, x, y; both ends past one side end it before the next axis.
    constexpr std::array<int32_t Vector3i::*, 3> kLooked = {&Vector3i::z, &Vector3i::x, &Vector3i::y};
    constexpr std::array<int32_t Vector3i::*, 3> kMoved = {&Vector3i::x, &Vector3i::y, &Vector3i::z};
    Vector3i startSides{};
    Vector3i endSides{};

    for (const auto axis : kLooked)
    {
        startSides.*axis = sideOf(from.*axis, half.*axis);
        endSides.*axis = sideOf(to.*axis, half.*axis);

        if ((startSides.*axis & endSides.*axis) != 0)
        {
            return -kWholeWay;
        }
    }

    if ((startSides.x | startSides.y | startSides.z) == 0)
    {
        return 0;
    }

    // Which axes the point of entry is looked at on at the end: those the end lies below the box on, until a side
    // crossed later than the others names the two others (the original's slip: nothing does when none is crossed after
    // the start).
    std::array<bool, 3> looked = {(endSides.x & kBelow) != 0, (endSides.y & kBelow) != 0, (endSides.z & kBelow) != 0};
    int32_t enter = 0;
    int32_t leave = kWholeWay;

    for (size_t i = 0; i < kMoved.size(); ++i)
    {
        const auto axis = kMoved[i];

        if (startSides.*axis == 0)
        {
            continue;
        }

        const int32_t side = (startSides.*axis & kBelow) != 0 ? x86::neg(half.*axis) : half.*axis;
        const int32_t crossed =
            x86::idiv(x86::Dividend<int32_t>{x86::shl(x86::sub(side, from.*axis), 14)}, x86::sub(to.*axis, from.*axis))
                .quotient;

        if (crossed > enter)
        {
            enter = crossed;
            looked = {i != 0, i != 1, i != 2};
        }

        if (crossed < leave)
        {
            leave = crossed;
        }
    }

    for (size_t i = 0; i < kMoved.size(); ++i)
    {
        const auto axis = kMoved[i];

        if (!looked[i])
        {
            continue;
        }

        const int32_t at = x86::add(x86::sar(x86::mul(x86::sub(to.*axis, from.*axis), enter), 14), from.*axis);

        if (sideOf(at, half.*axis) != 0)
        {
            return x86::neg(leave);
        }
    }

    return enter;
}

int32_t boxTest(const World& world, SimObject& mover, const SimObject& object)
{
    // The box by the whole kind (the original's index, not its low 9 bits); none past the table.
    static const data::ObjectKind none{};
    const data::ObjectKind& kind = object.kind < world.game.kinds.size() ? world.game.kinds[object.kind] : none;
    const Vector3i half{kind.halfLength, kind.halfHeight, kind.halfWidth};

    const auto way = [](int16_t own, int16_t other) { return x86::mul(int32_t{own} - int32_t{other}, 8); };
    const Pose inverse = invertRigid(object.pose);
    const Vector3i step = toOuter(inverse.axes, Vector3i{way(mover.velocity.x, object.velocity.x),
                                                         way(mover.velocity.y, object.velocity.y),
                                                         way(mover.velocity.z, object.velocity.z)});
    const Pose local = compose(inverse, mover.pose);
    static constexpr std::array<Vector3s, 1> kCentre{};
    const std::span<const Vector3s> points = &mover == &world.player
                                                 ? std::span<const Vector3s>(world.game.tables.collisionPoints)
                                                 : std::span<const Vector3s>(kCentre);
    int32_t nearest = kWholeWay;

    for (const Vector3s& point : points)
    {
        const Vector3i from = toOuter(local, point);
        int32_t met = segmentInBox(half, from, core::fixed::add(step, from));

        if (met < 0)
        {
            met = x86::neg(met);
        }
        else if (met < kWithinAStep)
        {
            const int32_t share = x86::mul(met, 8);
            const auto moved = [share](int16_t v) { return x86::sar(x86::mul(int32_t{v}, share), 14); };

            mover.pose.position =
                core::fixed::add(mover.pose.position,
                                 Vector3i{moved(mover.velocity.x), moved(mover.velocity.y), moved(mover.velocity.z)});
            mover.poseFine.position = positionToFine(mover.pose.position);

            return 0;
        }

        nearest = met < nearest ? met : nearest;
    }

    nearest = x86::sar(nearest, 11);

    return nearest <= 0 ? 1 : nearest;
}

void Collision::init(uint8_t withFlags, uint8_t steps)
{
    flags = withFlags;
    countdown = steps;
    objectsIn = 1;
    cellObjectsIn = 1;
    groundIn = 1;
}

int32_t cellObjectsLookHeight(int32_t height, int32_t groundHeight, bool corrected)
{
    return corrected ? x86::sub(height, groundHeight) : height;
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
            int32_t height = at.y;

            if (world.corrections.has(data::Correction::HighGround) && world.ground != nullptr)
            {
                // (Corrected: a unit a mission puts on a mountain is looked for too.)
                const GroundHeight under = world.ground->height(at.z, at.x);

                height =
                    cellObjectsLookHeight(height, under.fault == x86::DivisionFault::None ? under.height : 0, true);
            }

            if (height < kLowObjectBelow)
            {
                const int32_t steps = nearCellObjects(world, object, ownRadius, flags);

                if (steps == 0)
                {
                    return CollisionHit::CellObject;
                }

                cellObjectsIn = static_cast<uint8_t>(steps);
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
                // Within the two radii: the box test of the two.
                steps = boxTest(world, object, *other);

                if (steps == 0)
                {
                    hitObject = other->id;
                    return CollisionHit::Object;
                }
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
