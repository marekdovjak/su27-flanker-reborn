#include "sim/Airfields.h"

#include "core/X86.h"
#include "sim/World.h"

namespace reborn::sim
{

using namespace core;
using namespace core::fixed;

int32_t roughDistance(const Vector3i& a, const Vector3i& b)
{
    return approxLength3(x86::sub(b.x, a.x), x86::sub(b.y, a.y), x86::sub(b.z, a.z));
}

void Airfields::reset(const data::SimTables& tables)
{
    slots_ = tables.airfields;
}

void Airfields::useOlderAirfield(const data::SimTables& tables)
{
    slots_[data::kAirfieldSlots - 1] = tables.olderAirfield;
}

int32_t Airfields::nearest(const Vector3i& point) const
{
    int32_t best = INT32_MAX;
    int32_t found = -1;
    for (size_t i = 0; i < slots_.size(); ++i)
    {
        const int32_t distance = roughDistance(slots_[i].position, point);
        if (distance < best)
        {
            if (distance < kNearEnough)
            {
                return static_cast<int32_t>(i);
            }
            found = static_cast<int32_t>(i);
            best = distance;
        }
    }
    return found;
}

Vector3i Airfields::touchdown(size_t slot, const TrigTables& trig) const
{
    const data::AirfieldData& airfield = slots_[slot];
    const int32_t sin = static_cast<int16_t>(sine(trig, airfield.heading));
    const int32_t cos = static_cast<int16_t>(cosine(trig, airfield.heading));
    return {x86::sub(airfield.position.x, mulShift14Wide(airfield.length, cos)), airfield.position.y,
            x86::sub(airfield.position.z, mulShift14Wide(airfield.length, sin))};
}

bool Airfields::place(World& world, Vector3i& position, int16_t& heading, int32_t count, Vector3s& step)
{
    const int32_t found = nearest(position);
    if (found < 0)
    {
        return false;
    }
    data::AirfieldData& airfield = slots_[static_cast<size_t>(found)];
    const TrigTables trig = world.game.trigTables();
    const Vector3i down = touchdown(static_cast<size_t>(found), trig);

    // The runway is claimed when its time has come and no moving object is near its touchdown.
    const int32_t clock = static_cast<int32_t>(world.clock);
    if (x86::sub(clock, airfield.busyUntil) < 0)
    {
        return false;
    }
    for (const SimObject* object = world.objects.first(); object != nullptr; object = object->next())
    {
        if ((object->flags & kObjectMoving) != 0 && roughDistance(object->pose.position, down) < kRunwayClear &&
            object->pose.position.y < kRunwayClearHeight)
        {
            return false;
        }
    }
    airfield.busyUntil = x86::add(clock, kRunwayClaim);
    // (A network game tells the others: planned with the network game.)

    heading = x86::neg(airfield.heading);
    position = down;
    if (count > 1)
    {
        const int16_t sin = static_cast<int16_t>(sine(trig, airfield.heading));
        const int16_t cos = static_cast<int16_t>(cosine(trig, airfield.heading));
        const auto scaled = [](int32_t k, int16_t v) { return static_cast<int16_t>(mulShift14(k, v)); };
        const Vector3s across{scaled(0x380, x86::neg(sin)), 0, scaled(0x380, cos)};
        Vector3s back{scaled(0x1000, x86::neg(cos)), 0, scaled(0x1000, x86::neg(sin))};
        step = {x86::add(across.x, back.x), x86::add(across.y, back.y), x86::add(across.z, back.z)};
        back = {x86::add(back.x, x86::sar(across.x, 1)), x86::add(back.y, x86::sar(across.y, 1)),
                x86::add(back.z, x86::sar(across.z, 1))};
        while (--count > 0)
        {
            position = {x86::sub(position.x, static_cast<int32_t>(back.x)),
                        x86::sub(position.y, static_cast<int32_t>(back.y)),
                        x86::sub(position.z, static_cast<int32_t>(back.z))};
        }
    }
    return true;
}

} // namespace reborn::sim
