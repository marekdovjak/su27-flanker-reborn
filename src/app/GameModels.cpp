#include "app/GameModels.h"

#include "data/FileLookup.h"
#include "data/Library.h"

#include <optional>
#include <span>

namespace reborn::app
{

namespace
{
constexpr size_t kModelBytes = 4 * 1024 * 1024; // the models' files (SCE 1.5's are about 1 MB)
}

std::unique_ptr<GameModels> readGameModels(sim::GameFiles& files, std::string& problem)
{
    const std::span<const uint8_t> fsim = files.file("FSIM.LBB");
    const std::optional<data::GamePalette> palette = data::readGamePalette(fsim);
    std::optional<data::PictureTables> tables = data::readPictureTables(fsim);
    const std::optional<data::TrigTableData> trig = data::readTrigTables(fsim);

    if (!palette || !tables || !trig)
    {
        problem = "FSIM.LBB: the models' colours are not where SCE 1.5 has them";
        return nullptr;
    }

    const auto game = std::make_unique<sim::GameData>();

    game->trig = *trig;

    if (const data::LibraryError opened = game->shapeLibrary.open(files.file(data::kShapeLibraryName));
        opened != data::LibraryError::None)
    {
        problem = std::string(data::kShapeLibraryName) + ": " + std::string(data::libraryErrorText(opened));
        return nullptr;
    }

    (void)game->fsLibrary.open(files.file(data::kFsLibraryName)); // a damaged one finds nothing

    auto out = std::make_unique<GameModels>();

    out->tables = *tables;
    out->trig = *trig;
    out->noon = readNoon(game->fsLibrary, fsim, *palette);
    out->arena.resize(kModelBytes);

    const scene::ObjectModelsResult read = scene::loadObjectModels(files, *game, out->arena, out->models);

    if (read.error != scene::ObjectModelsError::None)
    {
        problem = std::string(data::kShapeLibraryName) + ": the models cannot be read";
        return nullptr;
    }

    out->models.trig = &out->trig;

    return out;
}

} // namespace reborn::app
