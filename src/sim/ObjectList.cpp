#include "sim/ObjectList.h"

#include "core/X86.h"
#include "sim/DebriefingLog.h"
#include "sim/NetworkGame.h"

namespace reborn::sim
{

using namespace core;

void ObjectList::clear()
{
    *this = ObjectList();
}

size_t ObjectList::bucketOf(uint16_t id)
{
    const int16_t value = static_cast<int16_t>(id);

    return static_cast<size_t>(x86::add(x86::sar(value, 8), value)) & (kBuckets - 1);
}

void ObjectList::link(SimObject& object, uint16_t id)
{
    object.flags |= kObjectAlive;

    // (A ground object's map cell entry is made before: addGroundObject, sim/GroundObjects.h.)
    if ((object.flags & (kObjectSteps | kObjectFlightModel | kObjectRemote)) == 0)
    {
        object.next_ = stillHead_;
        stillHead_ = &object;
    }
    else
    {
        object.next_ = head_;
        head_ = &object;
    }

    ++added_;

    const size_t bucket = bucketOf(id);

    object.idNext_ = buckets_[bucket];
    buckets_[bucket] = &object;
    object.id = id;

    if (debriefing_ != nullptr)
    {
        debriefing_->added(object);
    }
}

void ObjectList::add(SimObject& object)
{
    lastId_ = static_cast<uint16_t>(((lastId_ + idStep_) & kIdNumberMask) | ownIdBase_);
    link(object, lastId_);

    if (network_ != nullptr && object.changed != 0 && network_->on())
    {
        network_->objectAdded(object);
    }
}

void ObjectList::addWithId(SimObject& object, uint16_t id)
{
    link(object, id);
}

void ObjectList::removeIfDead(SimObject& object)
{
    object.flags &= ~uint32_t{kObjectNotRemovable};

    if ((object.flags & kObjectAlive) == 0)
    {
        remove(object);
    }
}

void ObjectList::unlinkFrom(SimObject*& head, SimObject& object)
{
    if (head == &object)
    {
        head = object.next_;
        return;
    }

    for (SimObject* before = head; before != nullptr; before = before->next_)
    {
        if (before->next_ == &object)
        {
            before->next_ = object.next_;
            return;
        }
    }
}

void ObjectList::remove(SimObject& object)
{
    if ((object.flags & kObjectNotRemovable) != 0)
    {
        return;
    }

    if (debriefing_ != nullptr)
    {
        debriefing_->removed(object);
    }

    object.health = 0;
    object.flags &= ~(kObjectAlive | kObjectLowBits);
    unlinkFrom(head_, object);
    unlinkFrom(stillHead_, object);

    if (network_ != nullptr && (object.flags & kObjectSent) != 0 && network_->on())
    {
        network_->objectRemoved(object);
    }

    SimObject** link = &buckets_[bucketOf(object.id)];

    while (*link != nullptr && *link != &object)
    {
        link = &(*link)->idNext_;
    }

    if (*link != nullptr)
    {
        *link = object.idNext_;
    }

    object.id = 0;
    object.idNext_ = nullptr;

    // Its next_ stays: a walk of the list that removes it goes on from it, as the original's does.
}

SimObject* ObjectList::find(uint16_t id) const
{
    SimObject* object = buckets_[bucketOf(id)];

    while (object != nullptr && object->id != id)
    {
        object = object->idNext_;
    }

    return object;
}

size_t ObjectList::count() const
{
    size_t count = 0;

    for (const SimObject* object = head_; object != nullptr; object = object->next())
    {
        ++count;
    }

    return count;
}

void MessageQueue::clear()
{
    count_ = 0;
    lost_ = 0;
}

void MessageQueue::send(const Message& message)
{
    if (network_ != nullptr && message.to != 0 && message.to != kEveryObject && network_->running() &&
        (message.to >> 12) != network_->ownPlayer())
    {
        network_->sendMessage(message);
        return;
    }

    queue(message);
}

void MessageQueue::queue(const Message& message)
{
    if (count_ == kCapacity)
    {
        ++lost_;
        return;
    }

    messages_[count_++] = message;
}

Message MessageQueue::take()
{
    return messages_[--count_];
}

} // namespace reborn::sim
