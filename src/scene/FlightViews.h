// The views of a flight whose pictures nobody draws (reborn-headless, reborn --headless without --pictures): the view
// keys and the pan as in a drawn flight, for what the views leave the steps (.claude/docs/sim.md "What the simulation
// reads from the picture"): the look angles the fire control reads, and whether the cockpit's radar screen shows (the
// ground point).
#pragma once

#include "scene/Overlay2D.h"
#include "scene/Views.h"
#include "sim/HeadlessFlight.h"

namespace reborn::scene
{

class FlightViews final : public sim::PictureListener
{
public:
    void firstPicture(sim::World& world) override;
    void picture(sim::World& world) override;
    void pictureEnd(sim::World& world, bool coloursChanged) override;

    Views views;
    // The cockpit's items as last chosen: only the radar screen's choice is read (nothing is drawn).
    CockpitShown shown;
};

} // namespace reborn::scene
