#include "sim/Radio.h"

#include "sim/Aircraft.h"
#include "sim/World.h"

namespace reborn::sim
{

void WingmenRadio::addMember(uint32_t member)
{
    if (member == 0)
    {
        timer = 0;
        return;
    }

    for (Place& place : places)
    {
        if (place.member == member)
        {
            return;
        }

        if (place.member == 0)
        {
            place.member = static_cast<uint8_t>(member);
            return;
        }
    }
}

void WingmenRadio::say(uint32_t member, uint8_t call)
{
    for (Place& place : places)
    {
        if (place.member == member && (place.timer == 0 || place.call >= call))
        {
            timer = kShown;
            place.timer = kShown;
            place.call = call;

            return;
        }
    }
}

void WingmenRadio::tick()
{
    if (timer == 0)
    {
        return;
    }

    --timer;

    for (Place& place : places)
    {
        if (place.timer != 0)
        {
            --place.timer;
        }
    }
}

int32_t WingmenRadio::shown(size_t place) const
{
    if (timer <= 0 || place >= kPlaces || places[place].timer == 0)
    {
        return -1;
    }

    return places[place].call;
}

void radioJoin(World& world, Aircraft& aircraft)
{
    if ((aircraft.flightFlags & kFlightCanLead) != 0 && aircraft.topLeader() == &world.player)
    {
        world.radio.addMember(uint32_t{aircraft.number} + 1);
    }
}

void radioSay(World& world, Aircraft& aircraft, uint8_t call)
{
    if (aircraft.topLeader() == &world.player)
    {
        world.radio.say(uint32_t{aircraft.number} + 1, call);
    }
}

} // namespace reborn::sim
