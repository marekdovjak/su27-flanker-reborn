#include "sim/Stations.h"

#include "core/X86.h"

namespace reborn::sim
{

bool Stations::load(const std::array<uint32_t, kCount>& extra, const data::SimTables& tables)
{
    *this = Stations();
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
            if (static_cast<int32_t>(weapon.shotKind) == weapon.pylonKind || weapon.pylonKind == 0xCE)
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
    constexpr uint32_t kFamily = 0x7F0; // a weapon kind's category and guidance
    if (weapon >= tables.weaponTypes.size() || !tables.weaponTypes[weapon].present)
    {
        return -1;
    }
    const size_t last = count < kCount ? count : kCount;
    const auto loaded = [&](size_t n) { return station[n].weapon >= 0 && static_cast<uint16_t>(station[n].count) != 0; };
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

} // namespace reborn::sim
