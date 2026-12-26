// What the simulation tells a network game and asks of it (.claude/docs/network.md): the world has none alone
// (World::network null) and flies then as it always did. The session (net/Session.h) is the one that is.
#pragma once

#include "core/Pose.h"
#include "core/Types.h"

#include <cstddef>
#include <span>

namespace reborn::data
{
class Mission;
struct Warhead;
} // namespace reborn::data

namespace reborn::sim
{

class SimObject;
class World;
struct Message;

class NetworkGame
{
public:
    // The network is on: the own objects go to the other players.
    virtual bool on() const = 0;
    // A recorded network game is played: everything as it was flown, but nothing goes out and what came is the
    // track's (packetPlayed).
    virtual bool plays() const = 0;
    // The flight runs for this player: what the steps do to the others' objects goes to them.
    virtual bool running() const = 0;
    virtual bool isHost() const = 0;
    virtual uint8_t ownPlayer() const = 0; // 0 the host

    // A flight begins: its world before the load, then after it (the mission's file; null when it came from the host).
    virtual void begin(World& world) = 0;
    virtual void loaded(const data::Mission* file) = 0;
    // A frame of the flight begins at the computer's clock `nowMs`.
    virtual void frameStarts(uint32_t nowMs) = 0;
    // A step's start, after its controls and before its events: what has come is taken into the world.
    virtual void stepBegins() = 0;
    // A frame's end, the drawn poses predicted: the own objects' states and everything told since go out.
    virtual void frameEnds() = 0;

    // Told while on(): an object with something to tell (SimObject::changed) is in the object list; an object the
    // others know (kObjectSent) leaves it (its id still its own).
    virtual void objectAdded(SimObject& object) = 0;
    virtual void objectRemoved(const SimObject& object) = 0;

    // Told while running(): a message to another computer's object.
    virtual void sendMessage(const Message& message) = 0;
    // An own weapon went off; the damage it did to a moving object; the damage it does to the ground objects around.
    virtual void wentOff(const SimObject& source) = 0;
    virtual void damaged(const SimObject& object, int16_t damage, uint16_t fromId) = 0;
    virtual void damagedAround(const core::fixed::Vector3i& at, const data::Warhead& warhead, uint16_t fromId) = 0;
    // A runway taken until the clock `busyUntil`; a ground object marked as a target; the sides that know an object.
    virtual void runwayTaken(size_t slot, int32_t busyUntil) = 0;
    virtual void targetMarked(const SimObject& object) = 0;
    virtual void knownSidesChanged(const SimObject& object) = 0;

    // The host's: a hit on ground objects, whoever's, kept for the players who join later.
    virtual void groundHit(const core::fixed::Vector3i& at, const data::Warhead& warhead, uint16_t fromId) = 0;

    // A packet of a recorded network game, read at its step; it was taken in at `timeMs` of the flight.
    virtual void packetPlayed(int32_t sender, uint32_t timeMs, std::span<const uint8_t> bytes) = 0;

protected:
    ~NetworkGame() = default;
};

} // namespace reborn::sim
