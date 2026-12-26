// An object's state in a packet (.claude/docs/network.md "Objects' states"): the parts of it another computer is still
// to get written behind its id, and read there into its copy, or into a new object of the class the state names.
#pragma once

#include "core/Types.h"
#include "net/Bytes.h"
#include "sim/SimObject.h"

namespace reborn::sim
{
class World;
class Aircraft;
class GroundObject;
class Weapon;
class Effect;
class EjectionSeat;
class RemoteAircraft;
} // namespace reborn::sim

namespace reborn::net
{

class ObjectStates
{
public:
    // No state is longer: an aircraft's whole one with its twelve stations and its name.
    static constexpr size_t kMostBytes = 112;

    // What a state read into an object says.
    enum class Read : uint8_t
    {
        Refused, // broken, or of a type this program does not know
        Gone,    // its computer has it no more
        Done,
    };

    // A new flight.
    void begin()
    {
        poseIn_ = 0;
        poseClock_ = 0;
    }

    // The parts of `object` in SimObject::changed, which then says what the next state is to hold (an aircraft always
    // has its place to send, whole every 7th time). False when the room is too small: nothing written, all still to
    // send.
    bool write(sim::World& world, sim::SimObject& object, ByteWriter& out);

    // The state at `in`, sent `lagSteps` steps before now, into `object`.
    static Read read(sim::World& world, sim::SimObject& object, ByteReader& in, int32_t lagSteps);

    // The object of a whole state at `in`, read, with no id and in no list yet: another computer's aircraft, a ground
    // unit it steps, a weapon, an effect or a seat of its. Null for a state that is not whole, a class that is never
    // sent, a state refused, or no free slot.
    static sim::SimObject* make(sim::World& world, ByteReader& in, int32_t lagSteps);

private:
    void writeAircraft(sim::World& world, sim::Aircraft& aircraft, ByteWriter& out);

    // The aircraft's places are whole when this has counted down to 0: once a step, one count for all of them.
    int32_t poseIn_ = 0;
    uint32_t poseClock_ = 0;
};

} // namespace reborn::net
