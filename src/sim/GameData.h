// What the simulation reads of the player's game files once, before any flight: FSIM.LBB's tables, the object kinds
// of SHPLIB.LBB and the libraries a flight may need (.claude/docs/sim.md "The game's data"). The files' bytes are the
// caller's (GameFiles).
#pragma once

#include "data/FsimTables.h"
#include "data/GroundUnitTypes.h"
#include "data/Library.h"
#include "data/MapTables.h"
#include "data/MirrorFile.h"
#include "data/ObjectKinds.h"
#include "data/Settings.h"
#include "data/Palette.h"
#include "data/SimTables.h"
#include "data/TimeOfDay.h"
#include "data/ViewTables.h"
#include "data/WeaponTables.h"

#include <array>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::sim
{

// The game folder's files as the program reads them: the whole file of a name, empty when it cannot be had. The bytes
// must live as long as the GameData made from them.
class GameFiles
{
public:
    virtual std::span<const uint8_t> file(std::string_view name) = 0;

protected:
    ~GameFiles() = default;
};

enum class GameDataError : uint8_t
{
    None,
    NoFsim,           // FSIM.LBB cannot be had
    FsimTables,       // FSIM.LBB holds not the tables (not SCE 1.5's)
    NoShapeLibrary,   // SHPLIB.LBB cannot be had or is damaged (the original ends the start)
    NoShapeList,      // shplib.bin is in no library and not in the folder (the original's fatal error 5)
    ShapeListDamaged, // shplib.bin's CRC is wrong, or its records are damaged
    ShapeDamaged,     // a model's CRC is wrong (the original's fatal error 5)
    PictureTables,    // FSIM.LBB holds not the palette, the time of day's, the views' or the map's tables
    NoTimeKey,        // a key of the time of day (c*.bin) cannot be had or has the wrong size (fatal error 5)
};

std::string_view gameDataErrorText(GameDataError error);

struct GameData
{
    data::TrigTableData trig{};
    data::SimTables tables{};
    data::ObjectKindTable kinds{};
    data::GroundUnitTables groundUnits{}; // the ground unit types, their radar types and mounts
    data::WeaponTables weapons{};         // the weapon types whole, the motor tables, the radar, the approach
    // The cells' objects kept (0..3): su27.ini's object detail when the game folder has it, else FSIM.LBB's.
    int32_t objectDetail = 3;
    // su27.ini's option to fly with the joystick (data.md "The settings"; 0 in FSIM.LBB without the file).
    bool flyWithJoystick = false;
    // su27.ini's option of the rear-view mirrors (data.md "The settings"; off without the file), and the mirrors'
    // files as the original's start loads them (scene.md "The mirrors"): none where a file cannot be had or read.
    bool mirrorsOption = false;
    std::array<std::optional<data::MirrorFile>, data::kMirrors> mirrors{};
    // The player's callsign as su27.ini gives it (data.md "The settings"): a track recorded writes it.
    std::array<uint8_t, data::kCallsignSize> callsign{};
    // What the picture's part of the simulation's frame reads (the time of day, the views).
    data::GamePalette palette{};
    data::TimeOfDayTables timeOfDay{};
    std::array<data::TimeKeyRecord, data::kTimeKeys> timeKeys{}; // the keys' files, by the table's entries
    data::ViewTables views{};
    data::MapTables map{}; // the map's and the clock's (their fixed palette, symbols, digits, face, label)
    // The libraries, open when their files could be had and read (a closed one finds nothing).
    data::Library mapLibrary;     // MAP.LBB
    data::Library demoMapLibrary; // MAP0.LBB: the map of the FM10 tracks
    data::Library fsLibrary;      // FS.LBB
    data::Library shapeLibrary;   // SHPLIB.LBB

    core::fixed::TrigTables trigTables() const
    {
        return trig.tables();
    }
};

struct GameDataResult
{
    GameDataError error = GameDataError::None;
    std::string_view file; // the file an error is about
    size_t kindsKept = 0;  // the object kinds whose model was found
};

// Reads everything from the files. The game must be SCE 1.5 (the program checks it first). `scratch` holds one file of
// a library at a time (a library's file is at most 65,535 bytes).
GameDataResult loadGameData(GameFiles& files, GameData& game, std::span<uint8_t> scratch);

} // namespace reborn::sim
