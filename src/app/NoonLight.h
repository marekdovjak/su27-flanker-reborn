// The day's colours and light at noon, which the editor's map and the encyclopedia's models are shown in.
#pragma once

#include "data/Library.h"
#include "data/Palette.h"
#include "sim/TimeOfDay.h"

#include <cstdint>
#include <span>

namespace reborn::app
{

struct Noon
{
    data::GamePalette palette{};
    sim::TimeOfDayState light{};
};

// From FS.LBB's keys of the day and FSIM.LBB; without them the game's own colours.
Noon readNoon(const data::Library& library, std::span<const uint8_t> fsim, const data::GamePalette& palette);

} // namespace reborn::app
