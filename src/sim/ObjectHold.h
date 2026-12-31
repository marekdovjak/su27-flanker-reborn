// A counted reference to an object of the world: while one holds it, a removed object (its id 0, not alive) keeps its
// place and its state (.claude/docs/avionics.md "The fire control"): the fire control's contacts, lock and aim point
// hold their objects so, as the original's counted references do.
#pragma once

#include "sim/SimObject.h"

namespace reborn::sim
{

class ObjectHold
{
public:
    // Holds `object` (null: nothing) and lets go of the one held before.
    void set(SimObject* object)
    {
        if (object == object_)
        {
            return;
        }

        if (object != nullptr)
        {
            object->holds = static_cast<uint16_t>(object->holds + 1);
        }

        SimObject* const before = object_;

        object_ = object;

        if (before != nullptr)
        {
            before->holds = static_cast<uint16_t>(before->holds - 1);

            if (before->holds == 0)
            {
                before->released();
            }
        }
    }

    SimObject* get() const
    {
        return object_;
    }

    // Its id: 0 for nothing, a removed object or a map's own.
    uint16_t id() const
    {
        return object_ != nullptr ? object_->id : uint16_t{0};
    }

private:
    SimObject* object_ = nullptr;
};

} // namespace reborn::sim
