#include "scene/FlightViews.h"

#include "scene/RadarScreen.h"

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
    screenContactsPicture(views, shown, chooseCockpitItems(views, shown, world), world);
    drawMirrors(views, shown.instruments, world, mirrors);
    world.radarScreenShown = radarScreenShown(views, shown, world);

    if (world.radarScreenShown)
    {
        // The screen's drawing clamps the keys' zoom, as the original clamps its own (scene.md "The radar screen").
        clampRadarZoom(world);
    }
}

void FlightViews::pictureEnd(sim::World&, bool) {}

} // namespace reborn::scene
