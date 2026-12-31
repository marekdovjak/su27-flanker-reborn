#include "sim/GameData.h"

#include "data/FileLookup.h"
#include "data/PeImage.h"
#include "data/PictureTables.h"
#include "data/Settings.h"

#include <optional>

namespace reborn::sim
{

namespace
{
constexpr std::string_view kFsimName = "FSIM.LBB";

// A data file found as the original's loader finds it: its bytes in `into`, or in the folder's file.
enum class Fetch : uint8_t
{
    Found,
    Missing,
    Damaged,
};

Fetch fetch(const data::FileLookup& lookup, GameFiles& files, std::string_view name, std::span<uint8_t> into,
            std::span<const uint8_t>& bytes)
{
    const data::FileLookup::Found found = lookup.find(name);

    if (found.library == nullptr)
    {
        bytes = files.file(name);
        return bytes.empty() ? Fetch::Missing : Fetch::Found;
    }

    if (found.entry.size > into.size())
    {
        return Fetch::Damaged;
    }

    if (found.library->read(found.entry, into) != data::LibraryRead::Ok)
    {
        return Fetch::Damaged;
    }

    bytes = into.first(found.entry.size);

    return Fetch::Found;
}

class Shapes final : public data::ShapeLookup
{
public:
    Shapes(const data::FileLookup& lookup, GameFiles& files, std::span<uint8_t> into)
        : lookup_(lookup), files_(files), into_(into)
    {
    }

    Result find(std::string_view fileName, uint8_t& byte7) override
    {
        std::span<const uint8_t> bytes;
        const Fetch fetched = fetch(lookup_, files_, fileName, into_, bytes);

        if (fetched == Fetch::Missing)
        {
            return Result::Missing;
        }

        if (fetched == Fetch::Damaged || bytes.size() < 8)
        {
            return Result::Damaged;
        }

        byte7 = bytes[7];

        return Result::Found;
    }

private:
    const data::FileLookup& lookup_;
    GameFiles& files_;
    std::span<uint8_t> into_;
};

// FSIM.LBB's object detail before the settings (its low 2 bits); 3 when it does not read.
int32_t defaultObjectDetail(std::span<const uint8_t> fsim)
{
    const std::optional<data::PeImage> image = data::PeImage::parse(fsim);

    if (!image)
    {
        return 3;
    }

    const std::optional<std::span<const uint8_t>> bytes = image->bytesAt(data::kObjectDetailAddress, 1);

    return bytes ? static_cast<int32_t>((*bytes)[0] & 3) : 3;
}
} // namespace

std::string_view gameDataErrorText(GameDataError error)
{
    switch (error)
    {
    case GameDataError::None:
        return "no error";
    case GameDataError::NoFsim:
        return "cannot be read";
    case GameDataError::FsimTables:
        return "does not hold the simulation's tables of SCE 1.5";
    case GameDataError::NoShapeLibrary:
        return "cannot be read or is damaged";
    case GameDataError::NoShapeList:
        return "is in no library and not in the game folder";
    case GameDataError::ShapeListDamaged:
        return "is damaged";
    case GameDataError::ShapeDamaged:
        return "a model of it is damaged";
    case GameDataError::PictureTables:
        return "does not hold the palette, the time of day's or the views' tables of SCE 1.5";
    case GameDataError::NoTimeKey:
        return "cannot be had or has not the size of a key of the time of day";
    }

    return "unknown error";
}

GameDataResult loadGameData(GameFiles& files, GameData& game, std::span<uint8_t> scratch)
{
    GameDataResult result;

    const auto fail = [&](GameDataError error, std::string_view file)
    {
        result.error = error;
        result.file = file;

        return result;
    };

    const std::span<const uint8_t> fsim = files.file(kFsimName);

    if (fsim.empty())
    {
        return fail(GameDataError::NoFsim, kFsimName);
    }

    const std::optional<data::TrigTableData> trig = data::readTrigTables(fsim);
    const std::optional<data::SimTables> tables = data::readSimTables(fsim);
    const std::optional<data::GroundUnitTables> groundUnits = data::readGroundUnitTables(fsim);
    const std::optional<data::WeaponTables> weapons = data::readWeaponTables(fsim);

    if (!trig || !tables || !groundUnits || !weapons)
    {
        return fail(GameDataError::FsimTables, kFsimName);
    }

    game.trig = *trig;
    game.tables = *tables;
    game.groundUnits = *groundUnits;
    game.weapons = *weapons;

    const std::optional<data::GamePalette> palette = data::readGamePalette(fsim);
    const std::optional<data::TimeOfDayTables> timeOfDay = data::readTimeOfDayTables(fsim);
    const std::optional<data::ViewTables> views = data::readViewTables(fsim);
    const std::optional<data::MapTables> map = data::readMapTables(fsim);

    if (!palette || !timeOfDay || !views || !map)
    {
        return fail(GameDataError::PictureTables, kFsimName);
    }

    game.palette = *palette;
    game.timeOfDay = *timeOfDay;
    game.views = *views;
    game.map = *map;

    // The cells' objects the simulation keeps: as the original's start sets its object detail (data.md "The
    // settings").
    const data::Settings settings = data::readSettings(files.file(data::kSettingsName));

    game.objectDetail = settings.read ? settings.objectDetail : defaultObjectDetail(fsim);
    game.flyWithJoystick = settings.read && settings.flyWithJoystick;
    game.mirrorsOption = settings.read && settings.mirrors;
    game.callsign = settings.callsign;

    game.mapLibrary.open(files.file(data::kMapLibraryName));
    game.demoMapLibrary.open(files.file(data::kDemoMapLibraryName));
    game.fsLibrary.open(files.file(data::kFsLibraryName));

    if (game.shapeLibrary.open(files.file(data::kShapeLibraryName)) != data::LibraryError::None)
    {
        return fail(GameDataError::NoShapeLibrary, data::kShapeLibraryName);
    }

    // The kinds load with SHPLIB.LBB in the map's slot for the while (the original's start-up).
    data::FileLookup lookup;

    lookup.setSlot(data::FileLookup::kMapSlot, &game.shapeLibrary);
    lookup.setSlot(data::FileLookup::kFsSlot, &game.fsLibrary);

    const size_t half = scratch.size() / 2;
    std::span<const uint8_t> list;
    const Fetch fetched = fetch(lookup, files, data::kShapeListName, scratch.first(half), list);

    if (fetched == Fetch::Missing)
    {
        return fail(GameDataError::NoShapeList, data::kShapeListName);
    }

    if (fetched == Fetch::Damaged)
    {
        return fail(GameDataError::ShapeListDamaged, data::kShapeListName);
    }

    Shapes shapes(lookup, files, scratch.subspan(half));
    const data::ObjectKindsResult kinds = data::readObjectKinds(list, shapes, game.kinds);

    if (kinds.error == data::ObjectKindsError::ShapeDamaged)
    {
        return fail(GameDataError::ShapeDamaged, data::kShapeListName);
    }

    if (kinds.error != data::ObjectKindsError::None)
    {
        return fail(GameDataError::ShapeListDamaged, data::kShapeListName);
    }

    result.kindsKept = kinds.kept;

    // The time of day's keys, each found as the original's loader finds it (FS.LBB).
    for (size_t i = 0; i < data::kTimeKeys; ++i)
    {
        const std::string_view name = data::timeKeyName(game.timeOfDay.keys[i]);
        std::span<const uint8_t> bytes;
        std::optional<data::TimeKeyRecord> key;

        if (fetch(lookup, files, name, scratch.first(half), bytes) == Fetch::Found)
        {
            key = data::readTimeKey(bytes);
        }

        if (!key)
        {
            return fail(GameDataError::NoTimeKey, name);
        }

        game.timeKeys[i] = *key;
    }

    // The rear-view mirrors' files, by their names in FSIM.LBB (FS.LBB's), loaded whether they are shown or not.
    if (const std::optional<std::array<data::MirrorName, data::kMirrors>> names = data::readMirrorNames(fsim))
    {
        for (size_t i = 0; i < data::kMirrors; ++i)
        {
            std::span<const uint8_t> bytes;

            game.mirrors[i].reset();

            if (fetch(lookup, files, (*names)[i].view(), scratch.first(half), bytes) == Fetch::Found)
            {
                game.mirrors[i] = data::readMirrorFile(bytes);
            }
        }
    }

    return result;
}

} // namespace reborn::sim
