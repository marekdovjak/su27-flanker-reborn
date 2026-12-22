// The ground units' steps (.claude/docs/ai.md "A combat unit", "A SAM site"): the contacts given to the fire channels,
// a mount or a launcher chosen for each target, the shot, the wait; a SAM site's radars and launchers linked.
#include "core/X86.h"
#include "sim/GroundObjects.h"
#include "sim/Sensors.h"
#include "sim/World.h"

namespace reborn::sim
{

using namespace core;
using namespace core::fixed;

namespace
{
constexpr uint16_t kTargetKindFlag = 0x8;    // the kind's flag a SAM site's search for its units asks for
constexpr int32_t kSearchRadarReach = 0xC80; // a SAM site's search radar is the nearest ground object within it
constexpr int32_t kSystemReach = 160000;     // its radars and launchers within it
constexpr int32_t kSiteRadars = 5;           // the original's limits (its lists hold 6 and 12)
constexpr int32_t kSiteLaunchers = 11;

constexpr uint32_t kSideContactsClock = 0x7F; // a site without a search radar looks when these bits are 0
constexpr uint32_t kTidyClock = 0xFF;         // a site looks at what it has left

constexpr int32_t kNearestReach = 3200000; // a mount or a launcher farther than 100 km is not chosen
constexpr int32_t kMostTries = 0xA0;       // the steps a mount tries to fire at a target
constexpr int32_t kLauncherHeld = 0x30;    // the steps a site's launcher stays on its target after the launch

uint32_t systemOf(const World& world, const GroundObject& unit)
{
    return world.game.groundUnits.types[unit.type].system;
}

const data::UnitMountData& placeOf(const World& world, const UnitMount& mount)
{
    return world.game.groundUnits.mounts[mount.mount];
}

int32_t reachOf(const World& world, const UnitMount& mount)
{
    return world.game.groundUnits.mountTypes[placeOf(world, mount).mountType].reach;
}

// A target already held taken out of the contacts.
void strike(SensorContacts& contacts, const SimObject* held)
{
    for (int32_t i = 0; i < contacts.count; ++i)
    {
        SensorContact& contact = contacts.contact[static_cast<size_t>(i)];
        contact.object = contact.object == held ? nullptr : contact.object;
    }
}

// A contact is taken with a chance of 1 in the skill + 1 (the draw is made for each one left).
template <typename Give>
void drawContacts(World& world, const SensorContacts& contacts, int32_t skill, Give give)
{
    const int32_t chance = x86::add(skill, 1);
    for (int32_t i = 0; i < contacts.count; ++i)
    {
        const SensorContact& contact = contacts.contact[static_cast<size_t>(i)];
        if (contact.object != nullptr && static_cast<int16_t>(world.random.draw(chance)) == 0)
        {
            give(contact);
        }
    }
}

// The try to fire at the target in its phase Fire, by the mount given.
void tryToFire(World& world, GroundObject& unit, UnitMount& mount, int32_t& launchDelay, SimObject* guide,
               ChannelTarget& target)
{
    SimObject* shot = nullptr;
    if (const int32_t wait = mount.fire(world, unit, launchDelay, guide, shot); wait != 0)
    {
        target.phase = ChannelTarget::Phase::Flying;
        target.timer = wait;
        target.shot.set(shot);
        return;
    }
    target.timer = x86::add(target.timer, 1);
    if (target.timer > kMostTries)
    {
        target.phase = ChannelTarget::Phase::Wait;
        target.timer = 0;
    }
}
} // namespace

StepResult GroundObject::step(World& world)
{
    switch (unitClass)
    {
    case GroundClass::Combat:
        return combatStep(world);
    case GroundClass::EarlyWarningRadar:
    {
        // Its search whatever its health; an early-warning type's contacts go to its side's table (the 76N6's type has
        // not the flag: its contacts go nowhere).
        SensorContacts contacts;
        sensorScan(world, sensor, *this, contacts);
        return StepResult::Going;
    }
    case GroundClass::SamSite:
        return samSiteStep(world);
    default:
        // A plain ground object takes no step; the launchers and the radars under a SAM site are its.
        return StepResult::Going;
    }
}

void GroundObject::freeTarget(World& world, ChannelTarget& target, data::MissionVersion sharedBefore)
{
    if (target.mount >= 0 && (target.mountOwner == id || world.version < sharedBefore))
    {
        if (unitClass != GroundClass::SamSite)
        {
            world.unitMount(firstMount + static_cast<size_t>(target.mount)).giveTarget(nullptr);
        }
        else if (GroundObject* launcher = launchers[static_cast<size_t>(target.mount)]; launcher != nullptr)
        {
            world.unitMount(launcher->firstMount).giveTarget(nullptr);
        }
    }
    target.clear(world);
}

UnitChannel* GroundObject::channelFor(World& world, int32_t distance)
{
    const auto& types = world.game.groundUnits.radarTypes;
    UnitChannel* last = nullptr;
    for (size_t i = 0; i < channelCount; ++i)
    {
        UnitChannel& channel = world.unitChannel(firstChannel + i);
        if (channel.freePlace() == nullptr)
        {
            continue;
        }
        last = &channel;
        if ((types[channel.type].handOffRange & ~1) > distance)
        {
            return last;
        }
    }
    // None reaches it: the last free one within twice its range, when it is of the last channel's type.
    if (last == nullptr || last->type != world.unitChannel(firstChannel + channelCount - size_t{1}).type ||
        x86::mul(types[last->type].handOffRange, 2) <= distance)
    {
        return nullptr;
    }
    return last;
}

void GroundObject::combatScan(World& world)
{
    SensorContacts contacts;
    if (!sensorScan(world, sensor, *this, contacts) || contacts.count == 0)
    {
        return;
    }
    for (size_t i = 0; i < channelCount; ++i)
    {
        for (ChannelTarget& target : world.unitChannel(firstChannel + i).targets)
        {
            if (!target.used())
            {
                continue;
            }
            if (target.timer < 0)
            {
                freeTarget(world, target, data::MissionVersion::FM12);
            }
            else
            {
                strike(contacts, target.target.get());
            }
        }
    }
    drawContacts(world, contacts, skill,
                 [&](const SensorContact& contact)
                 {
                     if (UnitChannel* channel = channelFor(world, x86::sar(contact.distance, 7)); channel != nullptr)
                     {
                         channel->engage(world, *this, *contact.object);
                     }
                 });
}

bool GroundObject::chooseMount(World& world, uint8_t radarType, ChannelTarget& target)
{
    const auto mountAt = [&](int32_t i) -> UnitMount& { return world.unitMount(firstMount + static_cast<size_t>(i)); };
    const auto directed = [&](int32_t i)
    { return mountAt(i).ready() && placeOf(world, mountAt(i)).radarType == radarType; };
    Vector3i away = fixed::sub(target.target.get()->pose.position, pose.position);
    const int32_t distance = static_cast<int16_t>(x86::sar(approxLength3(away.x, away.y, away.z), 15));

    // The mounts to choose among, from `first` up to `end`: those of one reach, from the first ready one that reaches
    // the target on; none reaches it: up to the last ready one, when the target is within twice its reach.
    const int32_t count = mountCount;
    int32_t first = 0;
    while (first < count && !(directed(first) && (reachOf(world, mountAt(first)) & ~1) > distance))
    {
        ++first;
    }
    int32_t end = first;
    if (first < count)
    {
        while (end < count && reachOf(world, mountAt(end)) == reachOf(world, mountAt(first)))
        {
            ++end;
        }
    }
    else
    {
        do
        {
            --first;
        } while (first >= 0 && !directed(first));
        if (first < 0 || distance >= x86::mul(reachOf(world, mountAt(first)), 2))
        {
            return false;
        }
        end = first + 1;
        while (first > 0 && reachOf(world, mountAt(first - 1)) == reachOf(world, mountAt(end - 1)))
        {
            --first;
        }
    }

    // The nearest to the target. (Each one's place is taken off what the ones before it left: the original's slip.)
    int32_t nearest = kNearestReach;
    int32_t chosen = -1;
    for (int32_t i = first; i < end; ++i)
    {
        if (!directed(i))
        {
            continue;
        }
        const Vector3s place = toOuter(pose.axes, placeOf(world, mountAt(i)).place);
        away = fixed::sub(away, Vector3i{place.x, place.y, place.z});
        if (const int32_t length = approxLength3(away.x, away.y, away.z); length < nearest)
        {
            chosen = i;
            nearest = length;
        }
    }
    if (chosen < 0)
    {
        return false;
    }
    target.mount = chosen;
    target.mountOwner = id;
    target.phase = ChannelTarget::Phase::Fire;
    mountAt(chosen).giveTarget(target.target.get());
    return true;
}

void GroundObject::combatTargetStep(World& world, const UnitChannel& channel, ChannelTarget& target)
{
    if (!target.tracked)
    {
        freeTarget(world, target, data::MissionVersion::FM15);
        return;
    }
    if (world.version > data::MissionVersion::FM12 && target.mount >= 0 && target.mountOwner != id)
    {
        return;
    }
    switch (target.phase)
    {
    case ChannelTarget::Phase::Choose:
        target.timer = 0;
        if (!chooseMount(world, channel.type, target))
        {
            target.clear(world);
        }
        break;
    case ChannelTarget::Phase::Fire:
        tryToFire(world, *this, world.unitMount(firstMount + static_cast<size_t>(target.mount)), launchDelay, nullptr,
                  target);
        break;
    case ChannelTarget::Phase::Flying:
    case ChannelTarget::Phase::Wait:
        target.timer = x86::sub(target.timer, 1);
        break;
    }
}

StepResult GroundObject::combatStep(World& world)
{
    // A gun shows its fire for the step of its shell. (The original's drawing puts it out once drawn.)
    for (size_t i = 0; i < mountCount; ++i)
    {
        Antenna& antenna = world.unitMount(firstMount + i).antenna;
        antenna.bits = static_cast<uint16_t>(antenna.bits & ~Antenna::kGunFiring);
    }
    if (health <= 0)
    {
        return StepResult::Going;
    }
    combatScan(world);
    for (size_t i = 0; i < channelCount; ++i)
    {
        world.unitChannel(firstChannel + i).track(world, *this);
    }
    if (launchDelay >= 0)
    {
        launchDelay = x86::sub(launchDelay, 1);
    }
    for (size_t i = 0; i < channelCount; ++i)
    {
        UnitChannel& channel = world.unitChannel(firstChannel + i);
        for (ChannelTarget& target : channel.targets)
        {
            if (target.used())
            {
                combatTargetStep(world, channel, target);
            }
        }
    }
    return StepResult::Going;
}

template <typename Visit>
void GroundObject::eachSiteTarget(World& world, Visit visit)
{
    for (int32_t i = 0; i < radarCount; ++i)
    {
        GroundObject*& radar = radars[static_cast<size_t>(i)];
        if (radar == nullptr)
        {
            continue;
        }
        const bool there = (radar->flags & kObjectAlive) != 0;
        if (radar->channelCount > 0)
        {
            UnitChannel& channel = world.unitChannel(radar->firstChannel);
            for (int32_t n = 0; n < channel.slots; ++n)
            {
                ChannelTarget& target = channel.targets[static_cast<size_t>(n)];
                if (!there)
                {
                    freeTarget(world, target, data::MissionVersion::FM15);
                }
                else if (target.used())
                {
                    visit(*radar, target);
                }
            }
        }
        if (!there)
        {
            radar = nullptr;
        }
    }
}

void GroundObject::samSiteScan(World& world)
{
    SensorContacts contacts;
    if (searchRadar == nullptr)
    {
        // Without a search radar its side's contacts every 128 steps: the enemy aircraft still in the world whose
        // reported place is within half its sensor's track range and beyond its nearest.
        const SideContacts* table = world.contacts.peek(side);
        const uint8_t sensorType = world.game.groundUnits.types[type].sensor;
        if ((world.clock & kSideContactsClock) != 0 || table == nullptr ||
            sensorType >= world.game.groundUnits.radarTypes.size())
        {
            return;
        }
        const data::RadarTypeData& radar = world.game.groundUnits.radarTypes[sensorType];
        const int32_t range = x86::sar(radar.trackRange, 1);
        int32_t left = table->count;
        for (size_t i = 0; i < SideContacts::kEntries && left != 0; ++i)
        {
            const SideContact& entry = table->entries[i];
            if (entry.id == 0)
            {
                continue;
            }
            --left;
            SimObject* object = world.objects.find(entry.id);
            if (object == nullptr || object->side == side || (object->flags & kObjectAircraft) == 0)
            {
                continue;
            }
            const Vector3i to = fixed::sub(entry.position, pose.position);
            const int32_t distance = approxLength3(to.x, to.y, to.z);
            if (distance < range && radar.trackMinimum < distance)
            {
                contacts.contact[static_cast<size_t>(contacts.count++)] = {object, x86::sar(distance, 8),
                                                                           x86::sar(object->pose.position.y, 8)};
            }
            if (contacts.count >= static_cast<int32_t>(SensorContacts::kMost))
            {
                break;
            }
        }
    }
    else
    {
        sensorScan(world, searchRadar->sensor, *searchRadar, contacts);
    }
    if (contacts.count == 0)
    {
        return;
    }
    eachSiteTarget(world,
                   [&](GroundObject&, ChannelTarget& target)
                   {
                       if (target.timer < 0)
                       {
                           freeTarget(world, target, data::MissionVersion::FM15);
                       }
                       else
                       {
                           strike(contacts, target.target.get());
                       }
                   });
    // Each to the first radar with a free place that takes it.
    drawContacts(world, contacts, skill,
                 [&](const SensorContact& contact)
                 {
                     for (int32_t i = 0; i < radarCount; ++i)
                     {
                         const GroundObject* radar = radars[static_cast<size_t>(i)];
                         if (radar == nullptr || radar->channelCount == 0)
                         {
                             continue;
                         }
                         UnitChannel& channel = world.unitChannel(radar->firstChannel);
                         if (channel.freePlace() != nullptr && channel.engage(world, *radar, *contact.object))
                         {
                             break;
                         }
                     }
                 });
}

void GroundObject::link(World& world)
{
    linked = true;
    const uint32_t system = systemOf(world, *this);
    const NearestGround nearest = findNearestGround(world.groundStore->cells, world.game.kinds, pose.position.z,
                                                    pose.position.x, kSearchRadarReach, kTargetKindFlag, 0);
    if (GroundObject* found = nearest.object;
        found != nullptr && found->side == side && systemOf(world, *found) == system)
    {
        if (found->unitClass == GroundClass::SearchRadar)
        {
            searchRadar = found;
        }
        if (found->unitClass == GroundClass::SearchTrackRadar)
        {
            searchRadar = found;
            if (radarCount < kSiteRadars)
            {
                radars[static_cast<size_t>(radarCount++)] = found;
            }
        }
    }
    GroundQuery query(world.groundStore->cells, world.game.kinds, pose.position, kSystemReach, kTargetKindFlag);
    while (query.next())
    {
        GroundObject* unit = query.object();
        if (unit == nullptr)
        {
            continue; // a map's own object: no unit
        }
        const GroundClass c = unit->unitClass;
        if (c != GroundClass::Launcher && c != GroundClass::TrackRadar && c != GroundClass::LauncherRadar)
        {
            continue;
        }
        if (unit->side != side || systemOf(world, *unit) != system)
        {
            continue;
        }
        if ((c == GroundClass::Launcher || c == GroundClass::LauncherRadar) && launcherCount < kSiteLaunchers)
        {
            launchers[static_cast<size_t>(launcherCount++)] = unit;
        }
        if ((c == GroundClass::TrackRadar || c == GroundClass::LauncherRadar) && radarCount < kSiteRadars)
        {
            radars[static_cast<size_t>(radarCount++)] = unit;
        }
    }
}

bool GroundObject::chooseLauncher(World& world, const GroundObject& radar, ChannelTarget& target)
{
    int32_t nearest = kNearestReach;
    int32_t chosen = -1;
    for (int32_t i = 0; i < launcherCount; ++i)
    {
        GroundObject*& launcher = launchers[static_cast<size_t>(i)];
        if (launcher != nullptr && (launcher->flags & kObjectAlive) == 0)
        {
            launcher = nullptr;
        }
        if (launcher == nullptr || launcher->mountCount == 0 || !world.unitMount(launcher->firstMount).ready())
        {
            continue;
        }
        // (From the launcher to the radar, not to the target: the original's.)
        const Vector3i away = fixed::sub(radar.pose.position, launcher->pose.position);
        if (const int32_t distance = approxLength3(away.x, away.y, away.z); distance < nearest)
        {
            chosen = i;
            nearest = distance;
        }
    }
    if (chosen < 0)
    {
        return false;
    }
    target.mount = chosen;
    target.mountOwner = id;
    target.phase = ChannelTarget::Phase::Fire;
    world.unitMount(launchers[static_cast<size_t>(chosen)]->firstMount).giveTarget(target.target.get());
    return true;
}

void GroundObject::siteTargetStep(World& world, GroundObject& radar, ChannelTarget& target)
{
    if (!target.tracked)
    {
        freeTarget(world, target, data::MissionVersion::FM15);
        return;
    }
    if (world.version > data::MissionVersion::FM12 && target.mountOwner != 0 && target.mountOwner != id)
    {
        return;
    }
    // (A launcher let go meanwhile, by another target's step: the original reads through nothing there.)
    GroundObject* const launcher =
        target.mount >= 0 ? launchers[static_cast<size_t>(target.mount)] : static_cast<GroundObject*>(nullptr);
    switch (target.phase)
    {
    case ChannelTarget::Phase::Choose:
        target.timer = 0;
        if (!chooseLauncher(world, radar, target))
        {
            target.clear(world);
        }
        break;
    case ChannelTarget::Phase::Fire:
        if (launcher != nullptr && (launcher->flags & kObjectAlive) != 0)
        {
            tryToFire(world, *launcher, world.unitMount(launcher->firstMount), launchDelay, &radar, target);
            break;
        }
        // The launcher is gone: another one.
        if (target.mount >= 0)
        {
            launchers[static_cast<size_t>(target.mount)] = nullptr;
        }
        target.phase = ChannelTarget::Phase::Choose;
        target.mount = -1;
        target.mountOwner = 0;
        target.timer = 0;
        break;
    case ChannelTarget::Phase::Flying:
        if (launcher != nullptr)
        {
            UnitMount& mount = world.unitMount(launcher->firstMount);
            const int32_t waited = mount.wait;
            mount.wait = x86::add(mount.wait, 1);
            if (waited <= kLauncherHeld)
            {
                break;
            }
            mount.giveTarget(nullptr);
        }
        target.timer = x86::sub(target.timer, kLauncherHeld);
        target.phase = ChannelTarget::Phase::Wait;
        target.mount = -1;
        break;
    case ChannelTarget::Phase::Wait:
        target.timer = x86::sub(target.timer, 1);
        break;
    }
}

StepResult GroundObject::samSiteStep(World& world)
{
    if (!linked)
    {
        link(world);
    }
    if (launchDelay >= 0)
    {
        launchDelay = x86::sub(launchDelay, 1);
    }
    if (launcherCount != 0)
    {
        samSiteScan(world);
    }
    for (int32_t i = 0; i < radarCount; ++i)
    {
        if (const GroundObject* radar = radars[static_cast<size_t>(i)]; radar != nullptr && radar->channelCount > 0)
        {
            world.unitChannel(radar->firstChannel).track(world, *radar);
        }
    }
    eachSiteTarget(world, [&](GroundObject& radar, ChannelTarget& target) { siteTargetStep(world, radar, target); });
    if ((world.clock & kTidyClock) != 0)
    {
        return StepResult::Going;
    }
    if (searchRadar != nullptr && (searchRadar->flags & kObjectAlive) == 0)
    {
        searchRadar = nullptr;
    }
    int32_t empty = 0;
    for (int32_t i = 0; i < launcherCount; ++i)
    {
        empty += launchers[static_cast<size_t>(i)] == nullptr ? 1 : 0;
    }
    if (empty == launcherCount)
    {
        launcherCount = 0;
    }
    empty = 0;
    for (int32_t i = 0; i < radarCount; ++i)
    {
        empty += radars[static_cast<size_t>(i)] == nullptr ? 1 : 0;
    }
    if (empty != radarCount)
    {
        return StepResult::Going;
    }
    // No radar left (or none linked): it lets everything go and is finished.
    radarCount = 0;
    searchRadar = nullptr;
    for (int32_t i = 0; i < launcherCount; ++i)
    {
        launchers[static_cast<size_t>(i)] = nullptr;
    }
    return StepResult::Finished;
}

} // namespace reborn::sim
