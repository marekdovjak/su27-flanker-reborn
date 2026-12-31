// The tower view F3 (.claude/docs/scene.md "The tower view"): the camera at the top of the nearest tower within 6.5 km
// of the subject when it was chosen (else beside the subject's path), looking at the subject; numpad * and / halve the
// way to the subject or give a halving back, while the way left stays longer than 0x500.
#include "core/X86.h"
#include "scene/Views.h"
#include "sim/GroundObjects.h"
#include "sim/MapCells.h"
#include "sim/World.h"

namespace reborn::scene
{

namespace x86 = core::x86;
namespace fixed = core::fixed;
using fixed::Vector3i;
using fixed::Vector3s;

namespace
{
constexpr int32_t kTowerReach = 0x32C80;    // 6.5 km from the subject
constexpr uint16_t kTowerKindFlag = 0x20;   // a kind with a tower to look from (the airfields' towers, a lighthouse)
constexpr int32_t kTowerHeightRadii = 0x20; // its top: so many of its kind's radius above its place
constexpr int32_t kBesideLowest = 0x40;     // the place beside the subject's path at least this high
constexpr int16_t kZoomMost = 10;           // the halvings of the way at most
constexpr int32_t kZoomNearest = 0x500;     // a halving that leaves the way this short or shorter is given back
} // namespace

void Views::towerEnter(sim::World& world)
{
    // The first time: its place found (later enters keep it).
    if (tower.zoom < 0)
    {
        towerNext(world);
        tower.zoom = 0;
    }
}

void Views::towerNext(sim::World& world)
{
    const sim::SimObject* const watched = subject.get();

    if (watched == nullptr)
    {
        return;
    }

    const fixed::Pose& at = watched->pose;
    sim::NearestGround found;

    if (world.groundStore != nullptr)
    {
        found = sim::findNearestGround(world.groundStore->cells, world.game.kinds, at.position.z, at.position.x,
                                       kTowerReach, kTowerKindFlag, 0);
    }

    if (found.entry == nullptr)
    {
        // None near: beside the subject's path, a step of its axis ahead and a little below it.
        const Vector3s& ahead = at.axes.axis[0];
        const Vector3s& up = at.axes.axis[1];

        tower.place = {x86::sub(x86::add(at.position.x, int32_t{ahead.x}), x86::sar(int32_t{up.x}, 5)),
                       x86::sub(x86::add(at.position.y, int32_t{ahead.y}), x86::sar(int32_t{up.y}, 5)),
                       x86::sub(x86::add(at.position.z, int32_t{ahead.z}), x86::sar(int32_t{up.z}, 5))};

        if (tower.place.y < kBesideLowest)
        {
            tower.place.y = kBesideLowest;
        }

        return;
    }

    // A map's own object without a ground object of its own stands at its entry's place (the original makes one for
    // the while, at that place).
    const uint32_t kind = found.object != nullptr ? found.object->kind : found.entry->kind;

    tower.place = found.object != nullptr ? found.object->pose.position : found.position;

    const int32_t radius = (kind & 0x1FFu) < world.game.kinds.size() ? world.game.kinds[kind & 0x1FFu].radius : 0;

    tower.place.y = x86::add(tower.place.y, x86::mul(radius, kTowerHeightRadii));
}

void Views::towerCommand(uint8_t key)
{
    if (key == sim::kKeyNumStar)
    {
        if (tower.zoom < kZoomMost)
        {
            tower.zoom = static_cast<int16_t>(tower.zoom + 1);
        }
    }
    else if (key == sim::kKeyNumSlash && tower.zoom > 0)
    {
        tower.zoom = static_cast<int16_t>(tower.zoom - 1);
    }
}

void Views::towerDraw()
{
    const sim::SimObject* const watched = subject.get();

    if (watched == nullptr)
    {
        return;
    }

    const Vector3i& to = watched->drawn.position;
    Vector3i way{};
    Vector3s direction{};
    int16_t nearer = 0;

    for (;;)
    {
        way = fixed::sub(to, tower.place);
        fixed::scaleTo14(way, direction);

        if (tower.zoom < 1)
        {
            break;
        }

        const auto shift = static_cast<uint32_t>(tower.zoom) & 0x1Fu;

        way = {x86::sar(way.x, shift), x86::sar(way.y, shift), x86::sar(way.z, shift)};

        if (fixed::approxLength3(way.x, way.y, way.z) > kZoomNearest)
        {
            nearer = tower.zoom;
            break;
        }

        // Too near: that halving given back for good.
        tower.zoom = static_cast<int16_t>(tower.zoom - 1);
    }

    const Vector3i eye = fixed::sub(to, way);

    camera.pose.axes = fixed::lookAlong(direction, Vector3s{0, -0x4000, 0}, 0xFF, camera.pose.axes.axis[1]);
    camera.pose.position = eye;
    eyeHeight = eye.y;

    CameraSubject& relative = camera.subject;

    relative.id = watched->id;
    relative.offset = fixed::sub(eye, to);
    relative.look = camera.pose.axes;
    relative.watches = true;
    relative.place = tower.place;
    relative.nearer = nearer;
    drawn = true;
}

} // namespace reborn::scene
