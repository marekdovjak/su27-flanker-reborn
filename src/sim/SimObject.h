// An object of the world: what every object of the original's object list has, and the steps it takes
// (.claude/docs/sim.md "Objects").
#pragma once

#include "core/FixedMath.h"
#include "core/Pose.h"
#include "core/Types.h"

namespace reborn::sim
{

class World;
class ObjectList;
class GroundObject;
class Trail;
class Effect;
class Weapon;
class SmokePlume;
class EjectionSeat;
class RemoteAircraft;

// An object's flags (SimObject::flags) as the original keeps them; bits 0..10 come from the object's kind.
enum ObjectFlag : uint32_t
{
    kObjectTarget = 0x8,            // a mission's target: the debriefing reports it
    kObjectWeapon = 0x100,          // a weapon
    kObjectOnGround = 0x800,        // a ground object: kept in its map cell
    kObjectMoving = 0x1000,         // it moves
    kObjectSteps = 0x2000,          // it takes the 1/16 s step
    kObjectFlightModel = 0x4000,    // it takes the 128 Hz step (FM15), the older step below FM15, the drawn prediction
    kObjectAlive = 0x8000,          // in the world (set when added)
    kObjectAircraft = 0x10000,      // an aircraft
    kObjectPlayer = 0x20000,        // the player's aircraft (set from FM15 on)
    kObjectMarked = 0x40000,        // a mission's target marked for a side (a target mark)
    kObjectRemote = 0x80000,        // another computer's object (the network game)
    kObjectSent = 0x100000,         // the other computers know it (a network game)
    kObjectNotRemovable = 0x200000, // removing it does nothing
};

// The parts of an object the other computers of a network game are still to get (SimObject::changed; the first byte of
// its state there: .claude/docs/network.md "Objects' states"). Nothing of the steps reads them.
enum StatePart : uint8_t
{
    kStateIdentity = 0x1,   // what it is: the class, the kind, the side, the health, the flags
    kStateEcm = 0x2,        // its jamming and the sides that know it
    kStatePose = 0x4,       // its place, velocity and axes
    kStateSwitches = 0x10,  // an aircraft's switches
    kStateTarget = 0x10,    // a guided body's target
    kStateStations = 0x20,  // an aircraft's stations
    kStatePoseShort = 0x40, // an aircraft's place since the last, its velocity and axes
    kStatePoseWhole = 0x80, // an aircraft's whole place and axes
    kStateAll = 0xFF,
};

// An object's jamming (SimObject::ecm): the level is the sum of the jammers on, in the low 6 bits; two bits mark a
// change to send (the network game).
enum EcmBit : uint8_t
{
    kEcmKey = 0x1, // the player's jammer key
    kEcmPod = 0x2, // a jammer pod carried
    kEcmLevel = 0x3F,
    kEcmPodChanged = 0x40,
    kEcmKeyChanged = 0x80,
    kEcmByKey = 0x81, // what the player's key turns over
};

// What a moving object's construction sets: moving, steps, a flight model.
inline constexpr uint32_t kObjectMovingParts = kObjectMoving | kObjectSteps | kObjectFlightModel;
// Cleared with kObjectAlive when an object is removed: the bits of its kind's own that mark its state.
inline constexpr uint32_t kObjectLowBits = 0xFF;
inline constexpr uint8_t kMostSides = 8; // the tables by side have so many places (a mission's sides are 0..4)

// The result of an object's 1/16 s step.
enum class StepResult : int32_t
{
    Going = 0,
    Finished = 1,   // the object is done: it is removed at the step's end
    FlightOver = 2, // the player's flight ends (World::flightEnd says how)
};

// A message from one object to another (or to every object), delivered at the end of the step it is sent in.
struct Message
{
    uint16_t from = 0;
    uint16_t to = 0; // 0xFFFF: every object
    int16_t kind = 0;
    int16_t arg = 0;
};

// How far a drawn position moves `aheadMs` on by a velocity per 1/16 s (or 1/8 unit per 128 Hz step: the same count):
// each component velocity * ms * 16 / 1000 in 32 bits.
core::fixed::Vector3i predictedShift(const core::fixed::Vector3s& velocity, int32_t aheadMs);

class SimObject
{
public:
    SimObject() = default;
    SimObject(const SimObject&) = delete;
    SimObject& operator=(const SimObject&) = delete;

    // The 1/16 s step of an object with kObjectSteps.
    virtual StepResult step(World& world);
    // The older modes' move, once a 1/16 s step below FM15, of an object with kObjectFlightModel.
    virtual void oldStep(World& world);
    // The 128 Hz step (FM15) of an object with kObjectFlightModel.
    virtual void flightModelStep(World& world);
    // A message to it (the step's end).
    virtual void receive(World& world, const Message& message);
    // Once a frame after its steps, for an object with kObjectFlightModel: the drawn pose is the pose, its position
    // `aheadMs` on by the velocity while the flight runs (the files below FM15 predict the pictures between the steps).
    virtual void predictDrawn(int32_t aheadMs, bool running);

    // A ground object or unit (sim/GroundObjects.h), else null.
    virtual GroundObject* groundObject()
    {
        return nullptr;
    }

    virtual const GroundObject* groundObject() const
    {
        return nullptr;
    }

    // A trail (sim/Trail.h), else null.
    virtual const Trail* trail() const
    {
        return nullptr;
    }

    // An effect (sim/Effect.h), else null.
    virtual const Effect* effect() const
    {
        return nullptr;
    }

    // A shell, a rocket, a bomb or a missile (sim/Weapon.h), else null.
    virtual const Weapon* weapon() const
    {
        return nullptr;
    }

    // A smoke plume (sim/SmokePlume.h), else null.
    virtual const SmokePlume* plume() const
    {
        return nullptr;
    }

    // An ejection seat or its parachute (sim/EjectionSeat.h), else null.
    virtual const EjectionSeat* ejectionSeat() const
    {
        return nullptr;
    }

    // Another computer's aircraft (sim/RemoteAircraft.h), else null.
    virtual const RemoteAircraft* remoteAircraft() const
    {
        return nullptr;
    }

    // A missile (M6c step 5's): its explosion on the ground and its trail are its own.
    virtual bool isMissile() const
    {
        return false;
    }

    // What its radar guides a body of its own to (sim/GuidedBody.h; only whether there is one is read), else null.
    virtual SimObject* radarTarget(World&)
    {
        return nullptr;
    }

    // The last counted reference to it is gone (sim/ObjectHold.h).
    virtual void released() {}

    // The next object of the object list (null after the last).
    SimObject* next() const
    {
        return next_;
    }

    uint16_t id = 0;                  // given when added; objects refer to each other by it
    uint8_t side = 0;                 // 0..4
    uint32_t kind = 0;                // its low 9 bits index the kinds
    uint32_t flags = 0;               // ObjectFlag
    int32_t health = 0;               // a hit takes the warhead's damage off; at 0 or less it is destroyed
    uint8_t reportedTo = 0;           // the sides whose contacts hold it, a bit each (sim/SideContacts.h)
    uint8_t ecm = 0;                  // its jamming: the level in the low 6 bits (EcmBit); the radars see it less far
    uint8_t changed = 0;              // what the other computers are still to get of it (StatePart)
    core::fixed::Pose pose{};         // where the simulation has it (1.14 axes, world units)
    core::fixed::PoseFine poseFine{}; // the same << 3
    core::fixed::Vector3s velocity{}; // 1/8 unit per 128 Hz step (the older modes add it once a 1/16 s step)
    int32_t speed = 0;
    core::fixed::Vector3s aircraftVelocity{}; // an aircraft's velocity in units per 1/16 s
    core::fixed::Pose drawn{};                // where the picture draws it (predictDrawn)
    uint16_t holds = 0;                       // the counted references to it (sim/ObjectHold.h)

protected:
    // Never destroyed through a SimObject (the world owns its objects by their own types).
    ~SimObject() = default;

private:
    friend class ObjectList;
    SimObject* next_ = nullptr;   // the object list, or the list of the objects that never step
    SimObject* idNext_ = nullptr; // the chain of its bucket of ids
};

} // namespace reborn::sim
