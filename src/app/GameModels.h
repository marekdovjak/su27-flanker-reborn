// The objects' models with what they are drawn in, read of the game's files for a picture outside a flight
// (.claude/docs/encyclopedia.md "The picture").
#pragma once

#include "app/NoonLight.h"
#include "data/FsimTables.h"
#include "data/PictureTables.h"
#include "scene/ObjectModels.h"
#include "sim/GameData.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace reborn::app
{

struct GameModels
{
    scene::ObjectModels models{};
    data::PictureTables tables{};
    data::TrigTableData trig{};
    Noon noon{};
    std::vector<uint8_t> arena; // the models' bytes
};

// Null when they cannot be read, the reason in `problem`. The files are needed only meanwhile.
std::unique_ptr<GameModels> readGameModels(sim::GameFiles& files, std::string& problem);

} // namespace reborn::app
