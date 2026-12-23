#include "scene/FlightViews.h"

#include "sim/World.h"

namespace reborn::scene
{

void FlightViews::firstPicture(sim::World& world)
{
    world.viewKeys = &views;
    views.frame(world);
}

void FlightViews::picture(sim::World& world)
{
    views.frame(world);
    chooseCockpitItems(views, shown, world);
    world.radarScreenShown = radarScreenShown(views, shown, world);
}

void FlightViews::pictureEnd(sim::World&, bool) {}

} // namespace reborn::scene
