// The objects' models both renderers read (.claude/docs/scene.md "The picture's shared data"): every object kind's
// numbers (its radius, draw distance, flags) and its model of SHPLIB.LBB (or the game folder), found as the original's
// loader finds them and checked by data's Model, so a kind's model, a part's kind and a colour slot's kind are drawn
// from here.
#pragma once

#include "core/FixedMath.h"
#include "data/FsimTables.h"
#include "data/Model.h"
#include "data/ObjectKinds.h"
#include "sim/GameData.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::scene
{

struct ObjectModels
{
    data::ObjectKindTable kinds{};
    std::array<data::Model, data::kObjectKinds> models{};
    std::array<bool, data::kObjectKinds> present{}; // the kind's model read and checked
    const data::TrigTableData* trig = nullptr;      // the turns of the parts' commands (the game's tables)

    // The kind's model (its low 9 bits), null when the kind has none.
    const data::ModelShape* shape(uint32_t kind) const
    {
        const size_t index = kind & 0x1FF;

        if (index >= data::kObjectKinds || !present[index] || !kinds[index].hasShape)
        {
            return nullptr;
        }

        return &models[index].root();
    }
};

enum class ObjectModelsError : uint8_t
{
    None,
    NoShapeList, // shplib.bin cannot be had
    ShapeList,   // shplib.bin's records do not read, or a model is damaged as the original's loader finds it
    ArenaFull,   // the models' bytes do not fit the room given
};

struct ObjectModelsResult
{
    ObjectModelsError error = ObjectModelsError::None;
    size_t kept = 0;         // the kinds whose model reads
    size_t refused = 0;      // the kinds whose model data's checks refuse (drawn as none, the first logged)
    size_t bytes = 0;        // of the arena
    size_t firstRefused = 0; // its kind
};

// Every kind's numbers and model from the game's files (SHPLIB.LBB in the map's slot and FS.LBB, as the original's
// start-up loads them); the models' bytes are copied into `arena`, which must live while the models are used.
ObjectModelsResult loadObjectModels(sim::GameFiles& files, const sim::GameData& game, std::span<uint8_t> arena,
                                    ObjectModels& out);

// The option `side-marks = colours` (scene.md "The sides' markings"): each model a side's markings are of
// (SimTables::sideKinds) painted in one colour, blue for `ownSide`'s and red for the others', in place of its flag or
// emblem. `arena` holds the models' bytes as loadObjectModels left them. Gives the count of models painted.
size_t paintSideMarks(std::span<uint8_t> arena, const data::SimTables& tables, uint8_t ownSide,
                      const ObjectModels& models);

} // namespace reborn::scene
