#include "sim/RadarScreenContacts.h"

#include "core/X86.h"
#include "sim/FireControl.h"
#include "sim/SideContacts.h"
#include "sim/World.h"

namespace reborn::sim
{

namespace
{
using core::fixed::approxLength3;

// One entry from an object the fire control holds: its id, its place, its heading from its velocity, and the marks of
// a contact of the player's own side or of another.
void fillFromObject(const World& world, RadarScreenContact& entry, const SimObject& object, uint8_t ownSide)
{
    entry.id = object.id;
    entry.position = object.pose.position;
    entry.heading = static_cast<int16_t>(contactHeading(world, object));
    entry.marks = static_cast<int16_t>(kContactHeading | kContactFireControl |
                                       (object.side == ownSide ? kContactOwnSide : kContactOtherSide));
}
} // namespace

void RadarScreenContacts::seen(World& world)
{
    clock = world.clock;
}

bool RadarScreenContacts::due(const World& world) const
{
    return static_cast<int32_t>(clock - world.clock) <= 0;
}

void RadarScreenContacts::picture(World& world, bool chosen, bool drawn)
{
    if (chosen)
    {
        seen(world);
    }
    if (!drawn || (world.player.failures & kFailRadarScreen) != 0)
    {
        return;
    }
    // The master modes whose screen is the map with the contacts (scene's drawing of the screen has the same choice).
    const int16_t mode = world.keys.masterMode;
    const bool contactsDrawn = mode == kMasterLongRange || mode == kMasterCloseCombat || mode == kMasterBoresight ||
                               mode == kMasterHelmet;
    if (contactsDrawn && due(world))
    {
        update(world);
    }
}

void RadarScreenContacts::update(World& world)
{
    clock = core::x86::add(world.clock, kPeriod);
    const PlayerAircraft& player = world.player;
    const FireControl& fire = player.fireControl;
    const uint8_t side = player.side;
    const bool searching =
        (fire.flags & (FireControl::kRadarSearching | FireControl::kEosSearching)) != 0;
    int32_t found = searching ? fire.contactCount : 0;
    current = 0;
    if (found > 0)
    {
        current = fire.currentContact;
        for (int32_t i = 0; i < found && static_cast<size_t>(i) < kEntries; ++i)
        {
            const SimObject* const object = fire.contacts[static_cast<size_t>(i)].object.get();
            if (object != nullptr)
            {
                fillFromObject(world, entries[static_cast<size_t>(i)], *object, side);
            }
        }
    }
    else if (const SimObject* const target = fire.target.get(); target != nullptr)
    {
        found = 1;
        fillFromObject(world, entries[0], *target, side);
    }
    // Then the side's reported contacts, in the table's order.
    const SideContacts* const reported = world.contacts.peek(side);
    if (reported != nullptr)
    {
        int32_t left = reported->count;
        for (size_t i = 0; i < SideContacts::kEntries && left != 0; ++i)
        {
            const SideContact& contact = reported->entries[i];
            if (contact.id == 0)
            {
                continue;
            }
            // The original counts the entry off before the two tests below, so an entry it leaves out still counts.
            --left;
            if (player.id == contact.id)
            {
                continue;
            }
            if (approxLength3(contact.position.x - player.pose.position.x, contact.position.y - player.pose.position.y,
                              contact.position.z - player.pose.position.z) > kReported)
            {
                continue;
            }
            bool listed = false;
            for (int32_t n = 0; n < found; ++n)
            {
                if (entries[static_cast<size_t>(n)].id == contact.id)
                {
                    listed = true;
                    break;
                }
            }
            if (listed || static_cast<size_t>(found) >= kEntries)
            {
                continue;
            }
            RadarScreenContact& entry = entries[static_cast<size_t>(found)];
            entry.id = contact.id;
            entry.position = contact.position;
            entry.heading = static_cast<int16_t>(contact.heading);
            entry.marks = static_cast<int16_t>(contact.marks);
            ++found;
            if (static_cast<size_t>(found) == kEntries)
            {
                break;
            }
        }
    }
    count = found;
}

} // namespace reborn::sim
