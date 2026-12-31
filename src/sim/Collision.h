// A moving object's collision check: what it looks at and the steps until each look (.claude/docs/sim.md "The
// collision check"), and the box test of two objects it ends in (.claude/docs/weapons.md "The collision's box test").
#pragma once

#include "core/Pose.h"
#include "core/Types.h"

namespace reborn::sim
{

class World;
class SimObject;

// What the check looks at (Collision::flags).
enum CollisionFlag : uint8_t
{
    kCollideTerrain = 0x1,     // the ground's relief; without it only the sea level (height 0)
    kCollideCellObjects = 0x2, // the map cells' objects
    kCollideObjects = 0x4,     // the moving objects
    kCollideSkipKinds = 0x8,   // the cells' objects of the kinds with flag 0x2000 left out
};

// What a check met.
enum class CollisionHit : uint8_t
{
    None = 0,
    Ground = 1,     // the ground: the object put onto it
    CellObject = 2, // a ground object
    Object = 4,     // a moving object (Collision::hitObject)
};

struct Collision
{
    int16_t countdown = 0; // steps until the next check
    uint8_t flags = 0;     // CollisionFlag
    uint8_t groundIn = 0;  // the checks until the next look at each
    uint8_t cellObjectsIn = 0;
    uint8_t objectsIn = 0;

    // The flags, the countdown, every look at the next check.
    void init(uint8_t withFlags, uint8_t steps);

    // The looks that are due: the ground objects near a low object, the moving objects, the ground; what it hit (the
    // object put onto the ground or where it met the other's box), else the countdown to the next look due.
    CollisionHit check(World& world, SimObject& object);

    // The moving object the last check hit.
    uint16_t hitObject = 0;
};

// The height the look for the cells' objects goes by (they are looked for below 200 m): the original's above the sea,
// so past an object on higher ground one flies through; corrected (`high-ground`) above the ground under the object.
int32_t cellObjectsLookHeight(int32_t height, int32_t groundHeight, bool corrected);

// The way `from` -> `to` against the box |x| <= half.x, |y| <= half.y, |z| <= half.z: where it enters (0x4000 = the
// whole way; 0 from inside), below 0 when it passes by: -0x4000 with both ends past the same side, else less the way at
// which it has passed the first side it started beyond.
int32_t segmentInBox(const core::fixed::Vector3i& half, const core::fixed::Vector3i& from,
                     const core::fixed::Vector3i& to);

// The box test: each of the mover's points (the player's five, any other's own place) moved by a step of its velocity
// against the object's (x 8), in the object's axes, against the box of the object's kind. Met within an eighth of that
// way: the mover put there along its own velocity and 0; else the steps until the soonest of them, at least 1.
int32_t boxTest(const World& world, SimObject& mover, const SimObject& object);

} // namespace reborn::sim
