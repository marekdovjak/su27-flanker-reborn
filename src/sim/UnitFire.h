// How a ground unit fires (.claude/docs/ai.md "A ground unit's fire"): the targets its fire channels track, its weapon
// mounts (launchers and guns) with their aim and launch, a mount's reload. The unit's step gives them their targets
// (sim/GroundUnitSteps.cpp).
#pragma once

#include "core/Pose.h"
#include "data/GroundUnitTypes.h"
#include "sim/Events.h"
#include "sim/ObjectHold.h"

#include <array>
#include <cstddef>

namespace reborn::sim
{

class World;
class GroundObject;

// The turning part of a unit's model: its state words (bits: tracking 1, a launcher's missiles 0x1FE, a gun firing
// 0x200; heading; pitch) and the clock it last turned at. The picture turns it (scene.md "The model's state words").
struct Antenna
{
    static constexpr uint16_t kMissiles = 0x1FE;
    static constexpr uint16_t kGunFiring = 0x200;

    uint16_t bits = kMissiles;
    int16_t heading = 0;
    int16_t pitch = 0;
    int16_t clock = 0;
};

// A target of a fire channel, with the mount that fires at it.
struct ChannelTarget
{
    enum class Phase : uint8_t
    {
        Choose, // a mount to be chosen for it
        Fire,   // the mount fires as soon as it can
        Flying, // the shot is on its way
        Wait,   // the time left until it may be taken again
    };

    bool used() const
    {
        return target.get() != nullptr;
    }

    // A new target, tracked, nothing chosen for it yet; or none (`clear`). The shot of the one before is told that its
    // guide lost its target and is let go.
    void take(World& world, SimObject& object);
    void clear(World& world);

    ObjectHold target;
    ObjectHold shot; // the last one fired at it: a guided body, or a gun's last shell
    int32_t seen = 0;
    bool tracked = false;    // false: freed at its unit's next step
    int32_t mount = -1;      // of its unit's mounts, or of its SAM site's launchers; -1 none
    uint16_t mountOwner = 0; // the id of the unit or the site whose step chose the mount
    Phase phase = Phase::Choose;
    int32_t timer = 0;

private:
    void set(World& world, SimObject* object);
};

// A fire channel: a radar or a sight that tracks up to its type's targets at once.
struct UnitChannel
{
    static constexpr size_t kMostTargets = 6;

    // The first place without a target; null: none.
    ChannelTarget* freePlace();
    // Where it looks (1.14): at its first target, whatever the others (the original's slip: each later one within 60
    // degrees adds the first one's direction again); `between` (Correction::AntennaAim): between it and those. False
    // without a target.
    bool aim(const GroundObject& owner, core::fixed::Vector3s& direction, bool between = false) const;
    // The track, every 0x20 steps: which targets it still sees; the radar warning to them and to the player in its
    // beam.
    void track(World& world, const GroundObject& owner);
    // Takes the object as a target when it has none yet, or sees it within its beam away from the ones it has.
    bool engage(World& world, const GroundObject& owner, SimObject& object);

    uint8_t type = data::kNoRadarType;
    int32_t countdown = 0; // steps to the next track
    int32_t slots = 0;     // the targets it holds at once (its type's)
    Antenna antenna{};
    std::array<ChannelTarget, kMostTargets> targets{};
};

// A weapon mount: a launcher or a gun.
struct UnitMount
{
    bool ready() const
    {
        return rounds != 0 && target.get() == nullptr;
    }

    // Its target given or taken away (null).
    void giveTarget(SimObject* object);
    // A try to fire at its target (it has one): the steps its channel then waits, 0 while nothing left or a gun's burst
    // still goes. `launchDelay` is shared by the launchers of the unit or the site; `guide` guides what a launcher
    // fires (null: its unit); `shot` is what was fired last.
    int32_t fire(World& world, GroundObject& owner, int32_t& launchDelay, SimObject* guide, SimObject*& shot);

    // Where its gun has to point and where its muzzle is; the shell's time of flight and 3 steps, 0 when the gun may
    // not point there.
    int32_t aimGun(const World& world, const GroundObject& owner, core::fixed::Vector3s& direction,
                   core::fixed::Vector3i& muzzle) const;
    // Where its launcher has to point (its last try's distance the lead); the lead in steps, 0 within 256 m.
    int32_t aimLauncher(const World& world, const GroundObject& owner, core::fixed::Vector3s& direction) const;
    bool isGun(const World& world) const;

    uint16_t mount = 0; // its mount in the tables (data::GroundUnitTables::mounts)
    int32_t rounds = 0;
    int32_t countdown = 0; // steps to its next try
    int32_t wait = 0;      // a SAM site's: the steps since its launch
    int32_t burst = 0;     // the shells of the burst so far
    int32_t distance = 0;  // to its target at its last try
    ObjectHold target;
    Antenna antenna{};

private:
    // The target as a try sees it.
    struct Sight
    {
        int32_t closing = 0; // its speed along the line to it (below 0: it comes nearer)
        int32_t aspect = 0;  // the line against its nose
    };

    int32_t launch(World& world, GroundObject& owner, int32_t& launchDelay, SimObject* guide, const Sight& sight,
                   SimObject*& shot);
    int32_t fireGun(World& world, GroundObject& owner, SimObject*& shot);
    void reloadLater(World& world, const GroundObject& owner);
};

// A mount full again, its type's time after its last round went.
class MountReload final : public Event
{
public:
    uint32_t run(World& world) override;

    EventType type() const override
    {
        return EventType::MountReload;
    }

    uint16_t unit = 0;  // its unit's id: nothing happens once it has left the world
    size_t mount = 0;   // in the world's list
    bool going = false; // false: the slot is free
};

} // namespace reborn::sim
