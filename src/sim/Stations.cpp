#include "sim/Stations.h"

#include "core/X86.h"
#include "sim/World.h"

namespace reborn::sim
{

namespace
{
constexpr int32_t kPylonOfOne = 0xCE; // guns and rockets on a pylon of this kind: the station empties with a shot
} // namespace

bool Stations::load(const std::array<uint32_t, kCount>& extra, const data::SimTables& tables)
{
    station = {};
    emptied = 0;
    gunFired = 0;

    for (size_t n = 0; n < kCount; ++n)
    {
        const uint32_t index = extra[n] >> 16;

        if (index > kMaxWeaponType)
        {
            return false;
        }

        if (index == 0)
        {
            continue;
        }

        if (!tables.weaponTypes[index].present)
        {
            return false; // the original would read through a null pointer
        }

        Station& s = station[n];

        s.weapon = static_cast<int32_t>(index);
        s.count = static_cast<int16_t>(extra[n] & 0xFFFF);

        if (s.count != 0)
        {
            continue;
        }

        const data::WeaponTypeData& weapon = tables.weaponTypes[index];

        switch ((static_cast<int32_t>(weapon.kind) >> 8) - 1)
        {
        case 0: // a gun
        case 2: // rockets
            if (static_cast<int32_t>(weapon.shotKind) == weapon.pylonKind || weapon.pylonKind == kPylonOfOne)
            {
                s.weapon = -1;
            }

            if (n == 0)
            {
                emptied |= 1;
            }

            if (s.weapon >= 0)
            {
                continue;
            }

            break;

        case 1: // a bomb: its shot read as 32 bits
            if (weapon.shotKindWhole != weapon.pylonKind)
            {
                continue;
            }

            s.weapon = -1;
            break;

        case 3:  // a missile
        case 7:  // 8
        case 15: // 0x10
            s.weapon = -1;
            break;

        default:
            continue;
        }

        emptied = static_cast<uint16_t>(emptied | (1u << n));
    }

    return true;
}

int32_t Stations::storesDrag(size_t count, const data::SimTables& tables) const
{
    int32_t drag = 0;

    for (size_t i = 0; i < count && i < kCount; ++i)
    {
        if (station[i].weapon >= 0)
        {
            drag += static_cast<int32_t>(tables.weaponTypes[static_cast<size_t>(station[i].weapon)].drag) *
                    static_cast<int32_t>(static_cast<uint16_t>(station[i].count));
        }
    }

    return drag;
}

int32_t Stations::storesMass(size_t count, const data::SimTables& tables) const
{
    int32_t mass = 0;

    for (size_t i = 0; i < count && i < kCount; ++i)
    {
        if (station[i].weapon >= 0)
        {
            const int32_t weight = core::x86::mul(tables.weaponTypes[static_cast<size_t>(station[i].weapon)].mass,
                                                  static_cast<int32_t>(static_cast<uint16_t>(station[i].count)));

            mass = core::x86::add(mass, core::x86::shl(weight, 10));
        }
    }

    return mass;
}

int32_t Stations::select(uint32_t weapon, size_t count, const data::SimTables& tables) const
{
    if (weapon >= tables.weaponTypes.size() || !tables.weaponTypes[weapon].present)
    {
        return -1;
    }

    const size_t last = count < kCount ? count : kCount;
    const auto loaded = [&](size_t n)
    { return station[n].weapon >= 0 && static_cast<uint16_t>(station[n].count) != 0; };

    for (size_t n = 0; n < last; ++n)
    {
        if (loaded(n) && static_cast<uint32_t>(station[n].weapon) == weapon)
        {
            return static_cast<int32_t>(n);
        }
    }

    const uint32_t family = tables.weaponTypes[weapon].kind & kFamily;

    for (size_t n = 0; n < last; ++n)
    {
        if (loaded(n) && (tables.weaponTypes[static_cast<size_t>(station[n].weapon)].kind & kFamily) == family)
        {
            return static_cast<int32_t>(n);
        }
    }

    return -1;
}

bool Stations::choose(int32_t weapon, size_t count, const data::SimTables& tables)
{
    selectedWeapon = -1;

    const int32_t n = weapon >= 0 ? select(static_cast<uint32_t>(weapon), count, tables) : -1;

    if (n < 0)
    {
        return false;
    }

    selectedStation = static_cast<int16_t>(n);
    selectedWeapon = station[static_cast<size_t>(n)].weapon;

    return true;
}

bool Stations::chooseBest(uint32_t family, size_t count, const data::SimTables& tables)
{
    int32_t best = -1;
    int16_t range = 0;

    for (size_t n = 0; n < count && n < kCount; ++n)
    {
        const Station& s = station[n];

        if (s.weapon < 0 || s.count == 0)
        {
            continue;
        }

        const data::WeaponTypeData& weapon = tables.weaponTypes[static_cast<size_t>(s.weapon)];

        if ((weapon.kind & kFamily) == family && (best < 0 || range < weapon.shotKind))
        {
            best = static_cast<int32_t>(n);
            range = weapon.shotKind;
        }
    }

    if (best < 0)
    {
        return false;
    }

    selectedStation = static_cast<int16_t>(best);
    selectedWeapon = station[static_cast<size_t>(best)].weapon;

    return true;
}

namespace
{
constexpr uint32_t kJammerPodKind = 0x1000; // a weapon type's kind: the jammer pod
constexpr uint8_t kEcmChanged = 0xC0;       // both of the jamming's change bits
constexpr int32_t kDroppedStoreSteps = 0x140;
constexpr int32_t kDroppedStoreDrag = 0x23D;
constexpr uint32_t kDroppedStoreClears = 0x10; // a flag of the pylon's kind the store does not keep
} // namespace

uint32_t Stations::jettison(World& world, Aircraft& aircraft, int16_t& rounds)
{
    namespace x86 = core::x86;
    namespace fixed = core::fixed;
    uint32_t dropped = 0;

    rounds = 0;

    int16_t limit = 3;
    const data::StationLayout& layout = world.game.weapons.stationLayouts[aircraft.typeIndex];

    for (int16_t n = 1; n < layout.count && static_cast<size_t>(n) < kCount; ++n)
    {
        Station& s = station[static_cast<size_t>(n)];

        if (s.weapon < 0)
        {
            ++limit;
            continue;
        }

        if (n >= limit)
        {
            break;
        }

        const data::WeaponTypeData& weapon = world.game.tables.weaponTypes[static_cast<size_t>(s.weapon)];
        const int16_t pylonKind = static_cast<int16_t>(weapon.pylonKind);

        if (weapon.kind == kJammerPodKind)
        {
            aircraft.ecm = static_cast<uint8_t>((aircraft.ecm & ~(kEcmPod | kEcmPodChanged)) | kEcmChanged);
        }

        rounds = static_cast<int16_t>(rounds + s.count);
        s.count = 0;
        dropped |= 1u << n;

        const fixed::Vector3s offset = fixed::toOuter(aircraft.pose.axes, layout.places[static_cast<size_t>(n)]);
        const fixed::Vector3i at{x86::add(aircraft.pose.position.x, int32_t{offset.x}),
                                 x86::add(aircraft.pose.position.y, int32_t{offset.y}),
                                 x86::add(aircraft.pose.position.z, int32_t{offset.z})};
        const fixed::Axes& axes = aircraft.pose.axes;
        const fixed::Vector3s moving{static_cast<int16_t>(aircraft.velocity.x - x86::sar(int32_t{axes.axis[1].x}, 10)),
                                     static_cast<int16_t>(aircraft.velocity.y - x86::sar(int32_t{axes.axis[1].y}, 10)),
                                     static_cast<int16_t>(aircraft.velocity.z - x86::sar(int32_t{axes.axis[1].z}, 10))};

        if (Effect* store = world.newEffect(); store != nullptr)
        {
            store->makeMoving(world, static_cast<uint32_t>(int32_t{pylonKind}), at, moving, kDroppedStoreSteps,
                              kDroppedStoreDrag, 0);
            store->droppedStore = true;
            store->flags = (store->flags & ~kDroppedStoreClears) | kObjectWeapon;
            world.objects.add(*store);
        }

        if (&aircraft == &world.player)
        {
            world.player.releaseStore(weapon);
        }

        s.weapon = -1;
        emptied = static_cast<uint16_t>(emptied | (1u << n));

        if (n % 2 == 0)
        {
            break;
        }
    }

    return dropped;
}

void Stations::spend(World& world, Aircraft& aircraft, int32_t weapon)
{
    if (&aircraft == &world.player)
    {
        world.player.releaseStore(world.game.tables.weaponTypes[static_cast<size_t>(weapon)]);
    }
}

void Stations::release(World& world, Aircraft& aircraft, int32_t n, SimObject* target)
{
    if (static_cast<size_t>(n) >= kCount)
    {
        return; // (the original would read past its stations: its callers give one that is loaded)
    }

    Station& s = station[static_cast<size_t>(n)];

    if (s.weapon < 0 || s.count == 0)
    {
        return;
    }

    s.count = static_cast<int16_t>(s.count - 1);

    const uint8_t slot = static_cast<uint8_t>(s.weapon);
    const data::WeaponType& weapon = world.game.weapons.types[slot];
    const core::fixed::Vector3s& place =
        world.game.weapons.stationLayouts[aircraft.typeIndex].places[static_cast<size_t>(n)];

    switch (static_cast<data::WeaponCategory>(core::x86::sar(static_cast<int32_t>(weapon.kind), 8)))
    {
    case data::WeaponCategory::Gun:
    case data::WeaponCategory::Rocket:
        if (Shell* shell = world.newShell(); shell != nullptr)
        {
            shell->make(world, aircraft, place, slot);
            world.objects.add(*shell);
        }

        spend(world, aircraft, s.weapon);

        // Whatever the count left: a shot that is the store itself, or the pylon that shows nothing, empties it.
        if (int32_t{weapon.shotKind} == weapon.pylonKind || weapon.pylonKind == kPylonOfOne)
        {
            s.weapon = -1;
        }

        if (n == 0)
        {
            emptied = static_cast<uint16_t>(emptied | 1u);
            gunFired = world.clock + 1u;
        }

        if (s.weapon >= 0)
        {
            return;
        }

        break;

    case data::WeaponCategory::Bomb:
        if (DropBody* body = world.newDropBody(); body != nullptr)
        {
            body->make(world, aircraft, place, slot, target);

            if (world.viewKeys != nullptr)
            {
                world.viewKeys->weaponReleased(world, aircraft, *body);
            }

            world.objects.add(*body);
        }

        spend(world, aircraft, s.weapon);

        if (s.count != 0 || weapon.pylonKind != weapon.shotKindWhole())
        {
            return;
        }

        s.weapon = -1;
        break;

    default:
        return;
    }

    emptied = static_cast<uint16_t>(emptied | (1u << n));
}

void Stations::launch(World& world, Aircraft& aircraft, int32_t n, SimObject* target)
{
    constexpr uint8_t kLaunchTrailColour = 0xF;

    if (static_cast<size_t>(n) >= kCount)
    {
        return; // (the original would read past its stations: its callers never ask)
    }

    Station& s = station[static_cast<size_t>(n)];

    if (s.weapon < 0 || s.count == 0)
    {
        return;
    }

    const uint8_t slot = static_cast<uint8_t>(s.weapon);

    if ((world.game.weapons.types[slot].kind & 0xFFFFFF00u) != 0x400)
    {
        return;
    }

    // (Without a target nothing is made: the original reads through it; its callers give one.)
    if (GuidedBody* body = target != nullptr ? world.newGuidedBody() : nullptr; body != nullptr)
    {
        const core::fixed::Vector3s& place =
            world.game.weapons.stationLayouts[aircraft.typeIndex].places[static_cast<size_t>(n)];

        body->make(world, aircraft, place, aircraft.pose.axes.axis[0], *target, slot, nullptr);

        if (world.viewKeys != nullptr)
        {
            world.viewKeys->weaponReleased(world, aircraft, *body);
        }

        world.objects.add(*body);

        if (Trail* trail = world.newTrail(); trail != nullptr)
        {
            trail->make(world, body, kLaunchTrailColour, 0, 0, kTrailMissile | kTrailShort);
            world.objects.add(*trail);
        }
    }

    spend(world, aircraft, s.weapon);
    s.count = static_cast<int16_t>(s.count - 1);

    if (s.count == 0)
    {
        s.weapon = -1;
        emptied = static_cast<uint16_t>(emptied | (1u << n));
    }
}

} // namespace reborn::sim
