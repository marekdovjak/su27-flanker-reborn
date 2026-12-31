#include "sim/SideContacts.h"

#include "core/FixedMath.h"
#include "core/X86.h"
#include "sim/World.h"

namespace reborn::sim
{

namespace x86 = core::x86;

uint16_t contactHeading(const World& world, const SimObject& object)
{
    return static_cast<uint16_t>(
        core::fixed::arctangent(world.game.trigTables(), -int32_t{object.velocity.z}, object.velocity.x) & 0x3FFF);
}

void SideContacts::report(World& world, SimObject& object, uint16_t marks)
{
    // Its entry among those in use: refreshed (a refreshed entry keeps its old heading when the marks have none:
    // the original's way).
    const uint16_t id = object.id;
    const uint8_t known = static_cast<uint8_t>(1u << (side & 7));
    int32_t left = count;

    for (size_t i = 0; i < kEntries && left > 0; ++i)
    {
        SideContact& entry = entries[i];

        if (entry.id == id)
        {
            entry.seen = world.clock;
            entry.position = object.pose.position;
            entry.marks = static_cast<uint16_t>(entry.marks | marks);
            object.reportedTo = static_cast<uint8_t>(object.reportedTo | known);

            if ((marks & kContactHeading) != 0)
            {
                entry.heading = contactHeading(world, object);
            }

            return;
        }

        if (entry.id != 0)
        {
            --left;
        }
    }

    if (count >= static_cast<int32_t>(kEntries))
    {
        return;
    }

    // A new one: the first free entry (count below the room guarantees one). A host's table tells the other
    // players.
    for (SideContact& entry : entries)
    {
        if (entry.id != 0)
        {
            continue;
        }

        ++count;
        entry.id = id;
        entry.seen = world.clock;
        entry.position = object.pose.position;
        entry.marks = marks;
        object.reportedTo = static_cast<uint8_t>(object.reportedTo | known);
        entry.heading = (marks & kContactHeading) != 0 ? contactHeading(world, object) : uint16_t{0};

        if ((side & kRefreshed) == 0 && world.networkRunning())
        {
            world.network->knownSidesChanged(object);
        }

        return;
    }
}

uint32_t SideContactsEvent::run(World& world)
{
    SideContacts& t = *table;
    int32_t left = t.count;

    if (left == 0)
    {
        return SideContacts::kAge;
    }

    const uint8_t known = static_cast<uint8_t>(1u << (t.side & 7));
    int32_t dropped = 0;

    if ((t.side & SideContacts::kRefreshed) != 0)
    {
        // A network client's table: each entry from its object while the object is still known to the side.
        for (size_t i = 0; i < SideContacts::kEntries && left != 0; ++i)
        {
            SideContact& entry = t.entries[i];

            if (entry.id == 0)
            {
                continue;
            }

            --left;

            const SimObject* object = world.objects.find(entry.id);

            if (object == nullptr || (object->reportedTo & known) == 0)
            {
                entry.id = 0;
                ++dropped;

                continue;
            }

            entry.seen = world.clock;
            entry.position = object->pose.position;
            entry.heading = (entry.marks & kContactHeading) != 0 ? contactHeading(world, *object) : uint16_t{0};
        }

        t.count -= dropped;

        return SideContacts::kAge;
    }

    // The entries not reported for kAge steps dropped (their objects no longer known to the side); it runs again when
    // the oldest left is due.
    const int32_t oldest = static_cast<int32_t>(x86::sub(world.clock, SideContacts::kAge));
    uint32_t next = SideContacts::kAge;

    for (size_t i = 0; i < SideContacts::kEntries && left != 0; ++i)
    {
        SideContact& entry = t.entries[i];

        if (entry.id == 0)
        {
            continue;
        }

        --left;

        const int32_t due = x86::sub(static_cast<int32_t>(entry.seen), oldest);

        if (due < 1)
        {
            SimObject* object = world.objects.find(entry.id);

            entry.id = 0;

            if (object != nullptr)
            {
                object->reportedTo = static_cast<uint8_t>(object->reportedTo & ~known);

                if (world.networkRunning())
                {
                    world.network->knownSidesChanged(*object);
                }
            }

            ++dropped;
        }
        else if (due < static_cast<int32_t>(next))
        {
            next = static_cast<uint32_t>(due);
        }
    }

    t.count -= dropped;

    return next;
}

SideContacts* SideContactsTables::peek(uint8_t side)
{
    SideContacts& t = tables_[side & 7];

    return t.made ? &t : nullptr;
}

const SideContacts* SideContactsTables::peek(uint8_t side) const
{
    const SideContacts& t = tables_[side & 7];

    return t.made ? &t : nullptr;
}

SideContacts& SideContactsTables::forSide(World& world, uint8_t side)
{
    SideContacts& t = tables_[side & 7];

    if (!t.made)
    {
        t.made = true;
        t.side = side;
        t.count = 0;
        t.entries = {};
        t.event.table = &t;
        world.events.schedule(t.event, SideContacts::kAge, world.clock);
    }

    return t;
}

} // namespace reborn::sim
