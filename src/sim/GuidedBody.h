// A body that steers itself after a target: the original's missiles (.claude/docs/weapons.md "Missiles"). Its motor
// table gives its speed, its type's seeker keeps, changes or loses the target, its guidance word says where it aims.
#pragma once

#include "sim/ObjectHold.h"
#include "sim/Weapon.h"

namespace reborn::sim
{

class GuidedBody final : public Weapon
{
public:
    enum State : uint16_t
    {
        kAtSun = 0x1,    // its infrared seeker took the sun
        kLost = 0x2,     // no guidance: straight on
        kToWarn = 0x4,   // the target is still to be told
        kWentOff = 0x8,  // gone off: its smoke stays a while
        kAtPoint = 0x10, // the target is a map's own object
    };

    // From an aircraft: at `offset` in its axes with its axes and velocity, pushed ahead or dropped. From the ground:
    // along `axis`, or straight up by its guidance. `owner` guides it (null: the launcher).
    void make(const World& world, SimObject& launcher, const core::fixed::Vector3s& offset,
              const core::fixed::Vector3s& axis, SimObject& at, uint8_t slot, SimObject* guide);

    // Another computer's, its type and its target read: its motor from its table's first entry.
    void stateRead(const World& world);

    StepResult step(World& world) override;
    // The guide's word that the target is lost (kMessageGuidanceLost), for the kinds that need the guide.
    void receive(World& world, const Message& message) override;

    const GuidedBody* guidedBody() const override
    {
        return this;
    }

    bool isMissile() const override
    {
        return true;
    }

    // Its motor's table entry at its age still drives it.
    bool burning(const World& world) const;
    // Once it has gone off: the steps its smoke still stays, 0 in the last (the picture's); else -1.
    int32_t smokeLeft() const;
    // Its motor's entry, counted from its table's first.
    int32_t motorEntry(const World& world) const;

    int32_t age = 0;
    int32_t terrainIn = 0; // steps to the next look at the terrain ahead
    uint16_t state = 0;
    ObjectHold target;
    ObjectHold owner;
    int32_t targetDistance = 0;
    int32_t holdHeight = 0; // the height a cruising one holds
    int32_t motor = 0;      // its motor table's entry: a byte offset in the motor tables

private:
    // What the look at the target gives.
    struct Sight
    {
        core::fixed::Vector3i away{};      // to the target
        core::fixed::Vector3s direction{}; // the same, a unit vector
        int32_t distance = 0;
        int32_t closing = 0;    // the distance's loss since the step before
        int32_t noseCosine = 0; // of the direction off the nose
        int32_t aspect = 0;     // of the target's nose off its own
    };

    enum class Seen : uint8_t
    {
        Kept,
        Lost,
        Sun,
    };

    Sight look();
    Seen seek(World& world, const Sight& sight);
    void pickAnother(World& world, uint32_t seen, int16_t cone, const Sight& sight);
    void lose(World& world);
    void aim(World& world, Sight& sight);
    void climb(int32_t guidance, core::fixed::Vector3i& away) const;
    void turnTo(const World& world, Sight& sight);
    void straighten(const World& world, Sight& sight);
    void fly(const World& world, core::fixed::Vector3s along);
    void walkMotor(const World& world);
    void changeSpeed(const World& world);
    void burnOut(World& world);
    StepResult finish();
};

} // namespace reborn::sim
