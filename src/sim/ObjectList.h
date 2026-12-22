// The object list in the original's order, the objects that never step, the table of ids and the messages
// (.claude/docs/sim.md "The object list"). The objects are the caller's: the list only links them.
#pragma once

#include "sim/SimObject.h"

#include <array>
#include <cstddef>

namespace reborn::sim
{

class DebriefingLog;

class ObjectList
{
public:
    static constexpr size_t kBuckets = 256;
    static constexpr uint16_t kIdNumberMask = 0x0FFF; // the number part of an id; the top 4 bits the computer's

    // Empties the list, the table and the counters (a new flight).
    void clear();

    // Adds the object: alive, the next id, at the head of the object list when it steps, takes the 128 Hz step or is
    // another computer's, else at the head of the objects that never step; into the table of ids.
    void add(SimObject& object);
    // Takes it out of every list and the table: its health and id 0, alive and its low bits cleared. Nothing for an
    // object marked kObjectNotRemovable.
    void remove(SimObject& object);
    // The object of the id in the table (either list), or null.
    SimObject* find(uint16_t id) const;

    // The object list's first object (the last added); SimObject::next() walks it.
    SimObject* first() const
    {
        return head_;
    }
    // The first of the objects that never step (the last added).
    SimObject* firstStill() const
    {
        return stillHead_;
    }
    size_t count() const;

    // Every object ever added (never counted down).
    uint32_t added() const
    {
        return added_;
    }
    uint16_t lastId() const
    {
        return lastId_;
    }

    // Every target and weapon added, and every target removed with health left, is told to `log` (null: to none).
    void setDebriefing(DebriefingLog* log)
    {
        debriefing_ = log;
    }

    // The bucket of an id: ((id >> 8) + id) & 0xFF, the shift arithmetic on 16 bits.
    static size_t bucketOf(uint16_t id);

private:
    void unlinkFrom(SimObject*& head, SimObject& object);

    SimObject* head_ = nullptr;
    SimObject* stillHead_ = nullptr;
    std::array<SimObject*, kBuckets> buckets_{};
    DebriefingLog* debriefing_ = nullptr;
    uint32_t added_ = 0;
    uint16_t lastId_ = 0;
    uint16_t idStep_ = 1;    // what the next id adds (a network game's own)
    uint16_t ownIdBase_ = 0; // this computer's top 4 bits (0 alone)
};

// The messages of a step: a stack, the last sent delivered first, at the step's end. This code's limit:
// kCapacity messages in one step (the original's has none); one more is lost and counted.
class MessageQueue
{
public:
    static constexpr size_t kCapacity = 512;
    static constexpr uint16_t kEveryObject = 0xFFFF;

    void clear();
    void send(const Message& message);
    bool empty() const
    {
        return count_ == 0;
    }
    // The last one sent, taken off.
    Message take();
    uint32_t lost() const
    {
        return lost_;
    }

private:
    std::array<Message, kCapacity> messages_{};
    size_t count_ = 0;
    uint32_t lost_ = 0;
};

} // namespace reborn::sim
