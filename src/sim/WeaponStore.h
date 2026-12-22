// The weapons in the air of a flight, beside the world (as the trails' and the effects' stores): LoadOptions::
// weaponStore, World::newShell and its like.
#pragma once

#include "sim/DropBody.h"
#include "sim/GuidedBody.h"
#include "sim/Shell.h"

#include <array>
#include <cstddef>

namespace reborn::sim
{

// Slots for the objects of one class: a slot is used again once its object has left the world, nothing holds it and no
// trail in the world follows it (World looks at both).
template <typename T, size_t kCount>
struct WeaponSlots
{
    std::array<T, kCount> slots{};
    std::array<bool, kCount> made{};
};

struct WeaponStore
{
    // This code's limits (the original's: its memory). A gun fires a shell each step and a shell lives 9 s.
    static constexpr size_t kMaxShells = 2048;
    static constexpr size_t kMaxDropBodies = 256;
    static constexpr size_t kMaxGuidedBodies = 256;

    // A new flight: every slot free.
    void reset();

    WeaponSlots<Shell, kMaxShells> shells;
    WeaponSlots<DropBody, kMaxDropBodies> dropBodies;
    WeaponSlots<GuidedBody, kMaxGuidedBodies> guidedBodies;
};

} // namespace reborn::sim
