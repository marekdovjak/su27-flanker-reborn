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

Approach Airfields::approach(size_t slot, const TrigTables& trig) const
{
    const data::AirfieldData& airfield = slots_[slot];
    const int16_t sin = static_cast<int16_t>(sine(trig, airfield.heading));
    const int16_t cos = static_cast<int16_t>(cosine(trig, airfield.heading));

    const auto out = [&airfield, sin, cos](int32_t distance)
    {
        return Vector3i{x86::sub(airfield.position.x, mulShift14Wide(distance, cos)), airfield.position.y,
                        x86::sub(airfield.position.z, mulShift14Wide(distance, sin))};
    };

    Approach approach;

    approach.touchdown = out(airfield.length);
    approach.threshold = out(x86::sub(airfield.length, 0x2580));
    approach.entry = out(640000);
    approach.beyond = out(x86::neg(x86::add(airfield.length, 64000)));
    approach.along = {cos, 0, sin};
    approach.across = {x86::neg(sin), 0, cos};
    approach.glide = {x86::neg(cos), 0x359, x86::neg(sin)};
    normalize(approach.glide);
    approach.heading = airfield.heading;

    return approach;
}

bool Airfields::claimRunway(World& world, size_t slot, int32_t steps)
{
    data::AirfieldData& airfield = slots_[slot];
    const Vector3i down = touchdown(slot, world.game.trigTables());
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

    airfield.busyUntil = x86::add(clock, steps);

    if (world.networkRunning())
    {
        world.network->runwayTaken(slot, airfield.busyUntil);
    }

    return true;
}

void Airfields::holdRunway(size_t slot, uint32_t clock, int32_t steps)
{
    slots_[slot].busyUntil = x86::add(static_cast<int32_t>(clock), steps);
}

int32_t Airfields::nearestWithin(const Vector3i& point) const
{
    const int32_t found = nearest(point);

    if (found < 0 || roughDistance(slots_[static_cast<size_t>(found)].position, point) >= kNearEnough)
    {
        return -1;
    }

    return found;
}

bool Airfields::place(World& world, Vector3i& position, int16_t& heading, int32_t count, Vector3s& step)
{
    const int32_t found = nearest(position);

    if (found < 0)
    {
        return false;
    }

    const TrigTables trig = world.game.trigTables();
    const Vector3i down = touchdown(static_cast<size_t>(found), trig);

    if (!claimRunway(world, static_cast<size_t>(found), kRunwayClaim))
    {
        return false;
    }

    const data::AirfieldData& airfield = slots_[static_cast<size_t>(found)];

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

void Airfields::moveBeside(Vector3i& position, int16_t heading, uint8_t player, const TrigTables& trig)
{
    const int32_t rows = (player + 1) / 2;
    const int32_t out = (player % 2 != 0 ? rows : -rows) * kBeside;
    const int16_t along = x86::neg(heading); // the runway's own heading

    position.x = x86::sub(position.x, mulShift14Wide(out, static_cast<int16_t>(sine(trig, along))));
    position.z = x86::add(position.z, mulShift14Wide(out, static_cast<int16_t>(cosine(trig, along))));
}

} // namespace reborn::sim
