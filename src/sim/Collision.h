// A moving object's collision check: what it looks at and the steps until each look (.claude/docs/sim.md "The
// collision check").
#pragma once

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
    // object put onto the ground or its hit's place), else the countdown to the next look due.
    CollisionHit check(World& world, SimObject& object);

    // The moving object the last check hit.
    uint16_t hitObject = 0;
};

} // namespace reborn::sim
