// TRIAL (branch modern/relief), not for main: pictures of the hills from places given in a file, and the ground's
// heights as a picture's data. By the environment:
//   REBORN_RELIEF_SHOTS    a file, a line a picture: name x z height heading pitch   (metres; the height above the
//                          ground there; heading in degrees from +z toward +x; pitch up)
//   REBORN_RELIEF_HEIGHTS  a file written: x0 z0 step columns rows (from REBORN_RELIEF_AREA) as 16-bit metres
#pragma once

#include "scene/FrameSnapshot.h"
#include "sim/Ground.h"

#include <string>
#include <vector>

namespace reborn::app
{

struct ReliefShot
{
    std::string name;
    double x = 0.0;
    double z = 0.0;
    double height = 0.0;
    double heading = 0.0;
    double pitch = 0.0;
};

std::vector<ReliefShot> reliefShots();
int reliefLevel(); // REBORN_RELIEF
void aimReliefShot(const ReliefShot& shot, sim::MapFiles& files, scene::FrameSnapshot& snapshot);
void writeReliefHeights(sim::MapFiles& files);

} // namespace reborn::app
