#include "app/EditorWindow.h"

#include "app/Files.h"
#include "app/Flight.h"
#include "app/NoonLight.h"
#include "app/Settings.h"
#include "data/EditorTables.h"
#include "data/FileLookup.h"
#include "data/GameText.h"
#include "data/GroundUnitTypes.h"
#include "data/Library.h"
#include "data/ObjectKinds.h"
#include "data/Palette.h"
#include "data/PictureTables.h"
#include "data/Settings.h"
#include "data/SimTables.h"
#include "data/TimeOfDay.h"
#include "render/map/MapGround.h"
#include "render/map/MapObjects.h"
#include "scene/ObjectModels.h"
#include "sim/GameData.h"
#include "sim/Ground.h"
#include "sim/TimeOfDay.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <thread>
#include <utility>
#include <vector>

namespace reborn::app
{

namespace
{
constexpr double kUnits = 32.0; // of the world in a metre
constexpr double kPi = 3.14159265358979323846;
constexpr double kReachStep = 1024.0;           // metres: a mount's reach is compared with the distance >> 15
constexpr size_t kModelBytes = 4 * 1024 * 1024; // the objects' models' files (SCE 1.5's are about 1 MB)
constexpr uint64_t kRestMs = 700;               // the work is written when nothing changed for so long

constexpr uint16_t kScanCtrl = 0x1D;
constexpr uint16_t kScanRightCtrl = platform::kScanCodeExtended | 0x1D;
constexpr uint16_t kScanCommand = platform::kScanCodeExtended | 0x5B;
constexpr uint16_t kScanRightCommand = platform::kScanCodeExtended | 0x5C;
constexpr uint16_t kScanShift = 0x2A;
constexpr uint16_t kScanRightShift = 0x36;

void log(const std::string& text)
{
    platform::log(text.c_str());
}

std::string nameOf(const std::string& path)
{
    const size_t slash = path.find_last_of("/\\");

    return slash == std::string::npos ? path : path.substr(slash + 1);
}

bool there(const std::string& path)
{
    platform::InputFile file;

    return file.open(path.c_str());
}

// The map's blocks of MAP.LBB, each read once.
class MapLibrary final : public sim::MapFiles
{
public:
    std::vector<uint8_t> bytes;
    data::Library library;

    std::span<const uint8_t> mapFile(std::string_view name) override
    {
        const std::string key(name);
        auto kept = files_.find(key);

        if (kept == files_.end())
        {
            std::vector<uint8_t> file;

            if (const std::optional<data::LibraryEntry> entry = library.find(name))
            {
                file.resize(entry->size);

                if (library.read(*entry, file) != data::LibraryRead::Ok)
                {
                    file.clear();
                }
            }

            kept = files_.emplace(key, std::move(file)).first;
        }

        return kept->second;
    }

private:
    std::map<std::string, std::vector<uint8_t>> files_;
};

// All that is read of the game, by the thread.
struct GameMap
{
    MapLibrary files;
    std::unique_ptr<sim::Ground> ground;
    render::map::MapMesh mesh;
    render::map::MapObjectSet objects; // the map's own: houses, trees, bridges
    editor::EditorFacts facts;
    std::string problem; // why there is no ground; the editor goes on without it
};

// The map's own objects with the flight's models of them; none, and a line in the log, where the models cannot be read.
void readMapObjects(const std::string& folder, const std::vector<uint8_t>& fsim, const data::PictureTables& tables,
                    const data::Library& fsLibrary, const Noon& noon, int32_t detail, GameMap& map)
{
    FolderFiles files(folder);
    const auto game = std::make_unique<sim::GameData>();
    const std::optional<data::TrigTableData> trig = data::readTrigTables(fsim);

    if (!trig || game->shapeLibrary.open(files.file(data::kShapeLibraryName)) != data::LibraryError::None)
    {
        log("The editor's map has no objects: their models cannot be read");
        return;
    }

    game->trig = *trig;
    game->fsLibrary = fsLibrary;

    std::vector<uint8_t> arena(kModelBytes);
    const auto models = std::make_unique<scene::ObjectModels>();

    if (scene::loadObjectModels(files, *game, arena, *models).error != scene::ObjectModelsError::None)
    {
        log("The editor's map has no objects: their models cannot be read");
        return;
    }

    if (detail == data::ProgramSettings::kObjectDetailGame)
    {
        const data::Settings settings = data::readSettings(files.file(data::kSettingsName));

        detail = settings.read ? settings.objectDetail : tables.objectDetail;
    }

    map.objects =
        render::map::makeMapObjects(map.files, *models, tables, noon.palette.framePalette(), noon.light, detail);
}

std::string plainName(std::string_view name)
{
    std::string text(name.size() * 3 + 1, '\0');

    text.resize(data::gameTextToUtf8(name, data::GameTextLines::One, text));

    return text;
}

// Which of the object kinds are ships (the bit the original's view F8 asks an object for).
struct ShipKinds
{
    data::ObjectKindTable kinds{};

    bool ship(int32_t kind) const
    {
        constexpr uint16_t kShip = 0x200;

        return kind > 0 && static_cast<size_t>(kind) < kinds.size() &&
               (kinds[static_cast<size_t>(kind)].flags & kShip) != 0;
    }
};

std::unique_ptr<ShipKinds> readShipKinds(const std::string& folder)
{
    // The models themselves are not asked for.
    class EveryShape final : public data::ShapeLookup
    {
    public:
        Result find(std::string_view, uint8_t& byte7) override
        {
            byte7 = 0;
            return Result::Found;
        }
    };

    auto ships = std::make_unique<ShipKinds>();
    std::vector<uint8_t> bytes;
    std::string error;
    data::Library library;

    if (!readWholeFile(pathIn(folder, data::kShapeLibraryName), bytes, error) ||
        library.open(bytes) != data::LibraryError::None)
    {
        return ships;
    }

    const std::optional<data::LibraryEntry> entry = library.find(data::kShapeListName);
    std::vector<uint8_t> list(entry ? entry->size : 0);
    EveryShape every;

    if (entry && library.read(*entry, list) == data::LibraryRead::Ok)
    {
        data::readObjectKinds(list, every, ships->kinds);
    }

    return ships;
}

editor::EditorFacts readFacts(const std::string& folder, const std::vector<uint8_t>& fsim)
{
    editor::EditorFacts facts;
    const std::unique_ptr<ShipKinds> ships = readShipKinds(folder);
    std::vector<uint8_t> exe;
    std::string error;

    if (readWholeFile(pathIn(folder, "SU27.EXE"), exe, error))
    {
        facts.rules.read(exe);

        auto objects = std::make_unique<data::EditorObjectTable>();

        if (data::readEditorObjects(exe, *objects))
        {
            for (const data::EditorObject& object : *objects)
            {
                facts.units.objects.push_back({std::string(object.nameText()), object.unitType, object.places});
            }
        }
    }

    if (const std::optional<data::GroundUnitTables> units = data::readGroundUnitTables(fsim))
    {
        for (const data::GroundUnitTypeData& type : units->types)
        {
            editor::UnitKindFacts fact;

            fact.name = plainName(type.nameText());

            for (size_t i = 0; i < type.mountCount; ++i)
            {
                const data::UnitMountData& mount = units->mounts[type.firstMount + i];
                const int32_t steps = units->mountTypes[mount.mountType].reach & ~data::kMountGun;

                fact.reach = std::max(fact.reach, steps * kReachStep);
            }

            const uint32_t kind = type.classFlags & 0xFU;

            fact.sign = ships->ship(type.kind)   ? editor::UnitSign::Ship
                        : kind >= 4 && kind <= 7 ? editor::UnitSign::Radar
                                                 : editor::UnitSign::AirDefence;

            const data::GroundUnitClass is = type.unitClass();

            fact.part = is == data::GroundUnitClass::Launcher ? editor::UnitPart::Launcher
                        : is == data::GroundUnitClass::SearchRadar || is == data::GroundUnitClass::TrackRadar ||
                                is == data::GroundUnitClass::SearchTrackRadar
                            ? editor::UnitPart::Guide
                            : editor::UnitPart::Whole;
            facts.units.units.push_back(std::move(fact));
        }
    }

    if (const std::optional<data::SimTables> tables = data::readSimTables(fsim))
    {
        for (size_t type = 0; type < facts.rules.aircraft.size() && type < tables->aircraftTypes.size(); ++type)
        {
            facts.rules.aircraft[type].kind = static_cast<uint16_t>(tables->aircraftTypes[type].kind);
        }

        for (const data::AirfieldData& field : tables->airfields)
        {
            editor::AirfieldFacts fact;

            fact.north = field.position.x / kUnits;
            fact.east = field.position.z / kUnits;
            fact.half = field.length / kUnits;
            fact.course = field.heading * kPi / 8192.0; // the other way round than an object's: along (cos, sin)
            facts.rules.airfields.push_back(fact);
        }
    }

    return facts;
}

void readGameMap(const std::string& folder, int32_t objectDetail, GameMap& map)
{
    std::vector<uint8_t> fsim;

    if (!readWholeFile(pathIn(folder, "FSIM.LBB"), fsim, map.problem))
    {
        return;
    }

    map.facts = readFacts(folder, fsim);

    const std::optional<data::GamePalette> palette = data::readGamePalette(fsim);
    const std::optional<data::PictureTables> tables = data::readPictureTables(fsim);

    if (!palette || !tables)
    {
        map.problem = "the ground's colours are not where SCE 1.5 has them";
        return;
    }

    if (!readWholeFile(pathIn(folder, data::kMapLibraryName), map.files.bytes, map.problem))
    {
        return;
    }

    if (const data::LibraryError opened = map.files.library.open(map.files.bytes); opened != data::LibraryError::None)
    {
        map.problem = std::string(data::libraryErrorText(opened));
        return;
    }

    std::vector<uint8_t> fsBytes;
    data::Library fsLibrary;
    std::string error;

    if (readWholeFile(pathIn(folder, data::kFsLibraryName), fsBytes, error))
    {
        (void)fsLibrary.open(fsBytes); // a damaged one finds nothing
    }

    const Noon noon = readNoon(fsLibrary, fsim, *palette);

    map.mesh = render::map::makeMapMesh(map.files, *tables, noon.palette.framePalette());
    readMapObjects(folder, fsim, *tables, fsLibrary, noon, objectDetail, map);
    map.ground = std::make_unique<sim::Ground>(map.files);
}
} // namespace

struct EditorWindow::Parts
{
    explicit Parts(editor::Clipboard& clipboard) : page(document, clipboard) {}

    Options options;
    MissionFolders folders;
    std::unique_ptr<GameMap> loading; // the thread's until `loaded`
    std::unique_ptr<GameMap> map;
    std::thread thread;
    std::atomic<bool> loaded{false};

    render::map::MapGround ground;
    render::map::MapObjects objects;
    const render::gl::Functions* gl = nullptr; // whose the ground is
    bool groundFailed = false;
    bool objectsDue = false; // more of them come with the next picture

    editor::MissionDocument document;
    editor::EditorPage page;
    Asks asks = Asks::Nothing;
    uint16_t shownKind = 0;
    std::string flightFile;

    // The work not saved: written when what save() gives has rested.
    std::vector<uint8_t> workBytes;
    uint64_t changedAt = 0;
    uint64_t lookedAt = 0;
    bool workDue = false;
    bool workKept = false;

    bool ctrl = false;
    bool shift = false;
    std::map<uint64_t, std::array<double, 2>> fingers; // on the page, by the finger
    std::array<uint64_t, 2> pinch{};
    double pinchFrom = 0.0;
    bool pinching = false;
    bool pinched = false; // until every finger is up nothing else begins
    bool rightHeld = false;

    std::string workPath(const char* name) const
    {
        return pathIn(pathIn(folders.player, "editor"), name);
    }

    bool makeEditorFolder() const
    {
        return !folders.player.empty() && platform::makeFolder(pathIn(folders.player, "editor").c_str());
    }
};

EditorWindow::EditorWindow(const Options& options, const MissionFolders& folders, editor::Clipboard& clipboard)
    : parts_(std::make_unique<Parts>(clipboard))
{
    Parts& p = *parts_;

    p.options = options;
    p.folders = folders;
    p.loading = std::make_unique<GameMap>();

    const data::ProgramSettings settings = loadFileSettings(options);

    p.page.camera().setPerspective(settings.mapPerspective, p.page.ground());

    p.thread = std::thread(
        [&p, detail = settings.objectDetail]
        {
            readGameMap(p.folders.game, detail, *p.loading);
            p.loaded = true;
        });
}

EditorWindow::~EditorWindow()
{
    if (parts_->thread.joinable())
    {
        parts_->thread.join();
    }

    dropGl();
}

bool EditorWindow::ready() const
{
    return parts_->map != nullptr;
}

// ---- the files

bool EditorWindow::hasLeftWork(const MissionFolders& folders)
{
    return !folders.player.empty() && there(pathIn(pathIn(folders.player, "editor"), "unsaved.mis"));
}

void EditorWindow::openNew()
{
    parts_->document.startNew();
    parts_->page.opened("", false);
    parts_->workBytes = parts_->document.save();
}

bool EditorWindow::open(const std::string& path, bool own, std::string& error)
{
    std::vector<uint8_t> bytes;

    if (!readWholeFile(path, bytes, error))
    {
        return false;
    }

    const data::MissionError opened = parts_->document.open(bytes);

    if (opened != data::MissionError::None)
    {
        error = path + ": " + std::string(data::missionErrorText(opened));
        return false;
    }

    // The player's own is saved where it is, also in a folder of the missions'; one from elsewhere is a copy.
    const std::string missions = pathIn(pathIn(parts_->folders.player, "missions"), "");
    const bool inPlace = own && !parts_->folders.player.empty() && path.starts_with(missions);

    parts_->page.opened(inPlace ? path.substr(missions.size()) : nameOf(path), inPlace);
    parts_->workBytes = parts_->document.save();
    log("The editor: " + path);

    return true;
}

bool EditorWindow::openLeftWork(std::string& error)
{
    // The mission's file, whether it is the player's own, and whether it has a recording the work does not hold.
    std::vector<uint8_t> about;
    std::string unread;

    if (!open(parts_->workPath("unsaved.mis"), false, error))
    {
        return false;
    }

    std::string file;
    bool own = false;
    bool recording = false;

    if (readWholeFile(parts_->workPath("unsaved.txt"), about, unread))
    {
        std::istringstream lines(std::string(about.begin(), about.end()));
        std::string kind;

        std::getline(lines, file);
        std::getline(lines, kind);
        own = kind == "own" && !file.empty();
        recording = own && std::getline(lines, kind) && kind == "recording";
    }

    parts_->page.opened(file, own, recording);

    // It counts as changed until it is saved: what is in the player's folder is not this.
    parts_->document.neverSaved();
    parts_->workKept = true;

    return true;
}

void EditorWindow::tell(std::string_view title, std::string_view text)
{
    parts_->page.tell(title, text);
}

void EditorWindow::tellLeftWork()
{
    tell("There is work you did not save",
         title() + " was being edited when the program ended. Save it or leave it, then open the other mission.");
}

void EditorWindow::keepWork()
{
    Parts& p = *parts_;

    p.workBytes = p.document.save();
    p.workDue = false;

    if (p.document.readOnly() || !p.document.changed())
    {
        if (p.workKept && !p.document.changed())
        {
            dropWork();
        }

        return;
    }

    const std::string about =
        p.page.file() + "\n" + (p.page.own() ? "own" : "copy") + "\n" + (p.page.recordingBehind() ? "recording\n" : "");
    std::string error;
    const std::string part = p.workPath("unsaved.new");

    if (!p.makeEditorFolder() || !writeWholeFile(part, p.workBytes, error) ||
        !platform::renameFile(part.c_str(), p.workPath("unsaved.mis").c_str()) ||
        !writeWholeFile(p.workPath("unsaved.txt"), {reinterpret_cast<const uint8_t*>(about.data()), about.size()},
                        error))
    {
        log("The editor's work is not kept: " + (error.empty() ? std::string(platform::lastError()) : error));
        return;
    }

    p.workKept = true;
}

void EditorWindow::dropWork()
{
    for (const char* name : {"unsaved.mis", "unsaved.txt"})
    {
        const std::string path = parts_->workPath(name);

        if (there(path))
        {
            platform::removeFile(path.c_str());
        }
    }

    parts_->workKept = false;
}

void EditorWindow::save(const editor::EditorAction& action)
{
    Parts& p = *parts_;
    const std::string folder = pathIn(p.folders.player, "missions");

    if (p.folders.player.empty() || !platform::makeFolder(folder.c_str()))
    {
        p.page.tell("The mission was not saved", folder + "\n\n" + platform::lastError());
        return;
    }

    const std::string path = pathIn(folder, action.name);

    if (!action.replace && there(path))
    {
        p.page.askReplace(action.name, action.what);
        return;
    }

    // Written beside it first: a full disk leaves the old one whole.
    std::vector<uint8_t> bytes = p.document.save();
    std::string error;
    const std::string part = path + ".new";

    if (!writeWholeFile(part, bytes, error) || !platform::renameFile(part.c_str(), path.c_str()))
    {
        error = error.empty() ? path + "\n\n" + platform::lastError() : error;
        log("The mission was not saved: " + error);
        p.page.tell("The mission was not saved", error);

        return;
    }

    log("Saved " + path);
    p.document.saved(std::move(bytes));
    p.page.savedAs(action.name);
    dropWork();

    using What = editor::EditorAction::What;

    p.asks = action.what == What::SaveLeave ? Asks::Leave : action.what == What::SaveShare ? Asks::Share : p.asks;
}

void EditorWindow::writeFlight()
{
    Parts& p = *parts_;
    std::string name = p.page.file().empty() ? "MISSION.MIS" : nameOf(p.page.file());
    const std::string folder = p.workPath("flight");

    p.flightFile = pathIn(folder, name);

    std::string error;

    if (!p.makeEditorFolder() || !platform::makeFolder(folder.c_str()) ||
        !writeWholeFile(p.flightFile, p.document.save(), error))
    {
        p.page.tell("The mission cannot be flown", error.empty() ? folder + "\n\n" + platform::lastError() : error);
        return;
    }

    keepWork();
    p.asks = Asks::Fly;
}

void EditorWindow::act(const editor::EditorAction& action)
{
    using What = editor::EditorAction::What;
    Parts& p = *parts_;

    switch (action.what)
    {
    case What::Nothing:
        break;

    case What::Leave:
        dropWork();
        p.asks = Asks::Leave;
        break;

    case What::Save:
    case What::SaveLeave:
    case What::SaveShare:
        save(action);
        break;

    case What::Share:
        p.asks = Asks::Share;
        break;

    case What::Fly:
        writeFlight();
        break;

    case What::Show:
        p.shownKind = action.kind;
        p.asks = Asks::Show;
        break;

    case What::MapView:
    {
        data::ProgramSettings settings = loadFileSettings(p.options);

        settings.mapPerspective = p.page.camera().perspective();

        std::string error;

        if (!keepSettings(p.options, settings, {"editor-map"}, error))
        {
            log("The settings are not kept: " + error);
        }

        break;
    }
    }
}

EditorWindow::Asks EditorWindow::takeAsks()
{
    const Asks asks = parts_->asks;

    parts_->asks = Asks::Nothing;

    return asks;
}

uint16_t EditorWindow::shownKind() const
{
    return parts_->shownKind;
}

const std::string& EditorWindow::flightFile() const
{
    return parts_->flightFile;
}

std::string EditorWindow::savedFile() const
{
    return pathIn(pathIn(parts_->folders.player, "missions"), parts_->page.file());
}

std::string EditorWindow::title() const
{
    const std::string title = plainName(parts_->document.title());

    return !title.empty() ? title : parts_->page.file().empty() ? "New mission" : parts_->page.file();
}

// ---- the page and the picture

void EditorWindow::setArea(ui::Ui& ui, const ui::Area& area) const
{
    ui.setArea(area, editor::EditorPage::kLeast, editor::EditorPage::kUsual);
}

void EditorWindow::build(ui::Ui& ui, bool touch)
{
    parts_->page.setTouch(touch);
    act(parts_->page.build(ui));
}

bool EditorWindow::refresh(uint64_t now)
{
    Parts& p = *parts_;
    bool fresh = std::exchange(p.objectsDue, false);

    if (p.map == nullptr && p.loaded)
    {
        p.thread.join();
        p.map = std::move(p.loading);

        if (!p.map->problem.empty())
        {
            log("The editor's map has no ground: " + p.map->problem);
        }

        p.page.setFacts(p.map->facts);

        editor::MapBounds bounds;

        if (!p.map->mesh.parts.empty())
        {
            bounds = {static_cast<double>(p.map->mesh.south), static_cast<double>(p.map->mesh.north),
                      static_cast<double>(p.map->mesh.west), static_cast<double>(p.map->mesh.east),
                      static_cast<double>(p.map->mesh.highest)};
        }

        sim::Ground* const ground = p.map->ground.get();

        p.page.setGround(
            [ground](double north, double east)
            {
                if (ground == nullptr || std::abs(north) > 6.0e7 || std::abs(east) > 6.0e7)
                {
                    return 0.0;
                }
                return ground
                           ->height(static_cast<int32_t>(std::lround(east * kUnits)),
                                    static_cast<int32_t>(std::lround(north * kUnits)))
                           .height /
                       kUnits;
            },
            bounds);

        fresh = true;
    }

    if (!p.page.busy() && now - p.lookedAt >= 200)
    {
        p.lookedAt = now;

        std::vector<uint8_t> bytes = p.document.save();

        if (bytes != p.workBytes)
        {
            p.workBytes = std::move(bytes);
            p.changedAt = now;
            p.workDue = true;
        }

        if (p.workDue && now - p.changedAt >= kRestMs)
        {
            keepWork();
        }
    }

    return fresh;
}

void EditorWindow::draw(const render::gl::Functions& gl, const ui::Ui& ui, int32_t width, int32_t height, bool whole)
{
    Parts& p = *parts_;

    if (p.gl == nullptr && !p.groundFailed)
    {
        std::array<char, 1024> words{};

        p.groundFailed = !p.ground.create(gl, words.data(), words.size());

        if (p.groundFailed)
        {
            log(std::string("The editor's ground cannot be drawn: ") + words.data());
        }
        else if (!p.objects.create(gl, words.data(), words.size()))
        {
            log(std::string("The editor's map is without its objects: ") + words.data());
        }

        p.gl = &gl;
    }

    if (p.map != nullptr && !p.groundFailed && !p.ground.hasMesh())
    {
        p.ground.setMesh(p.map->mesh);
        p.objects.setObjects(&p.map->objects);
    }

    if (p.groundFailed || !p.ground.hasMesh())
    {
        gl.clearColor(0.25f, 0.36f, 0.42f, 1.0f);
        gl.clear(render::gl::kColorBufferBit);

        return;
    }

    const editor::MapCamera& camera = p.page.camera();
    float x = 0.0f;
    float y = 0.0f;

    ui.toPixels(static_cast<float>(camera.middleX()), static_cast<float>(camera.middleY()), x, y);

    render::map::MapView view;

    view.north = camera.north();
    view.east = camera.east();
    view.metresPerPixel = camera.scale() / static_cast<double>(ui.unit());
    view.height = camera.height();
    view.right = x - width / 2.0;
    view.above = height / 2.0 - y;
    p.ground.draw(view, width, height);
    p.objectsDue = p.objects.draw(view, width, height, p.ground.highest(), whole);
}

void EditorWindow::dropGl()
{
    parts_->ground.destroy();
    parts_->objects.destroy();
    parts_->gl = nullptr;
    parts_->groundFailed = false;
}

// ---- the events

bool EditorWindow::event(const platform::Event& event, const ui::Ui& ui, bool& cancel)
{
    using Type = platform::EventType;
    Parts& p = *parts_;
    editor::EditorPage& page = p.page;
    float originX = 0.0f;
    float originY = 0.0f;

    ui.toPixels(0.0f, 0.0f, originX, originY);

    const double x = (event.x - originX) / ui.unit();
    const double y = (event.y - originY) / ui.unit();

    switch (event.type)
    {
    case Type::MouseDown:
        if (event.button != platform::MouseButton::Right)
        {
            return p.rightHeld;
        }

        if (page.overMap(x, y) && !page.busy())
        {
            p.rightHeld = true;
            page.beginGrab(x, y);
        }
        else
        {
            page.dropBox();
        }

        return true;

    case Type::MouseUp:
        if (event.button != platform::MouseButton::Right)
        {
            return p.rightHeld;
        }

        if (p.rightHeld)
        {
            p.rightHeld = false;
            page.endGrab();
        }

        return true;

    case Type::MouseMotion:
        if (p.rightHeld)
        {
            page.grab(x, y, 1.0);
        }

        return p.rightHeld;

    case Type::FingerDown:
        p.fingers[event.finger] = {x, y};

        if (!p.pinching && p.fingers.size() == 2)
        {
            const auto& first = p.fingers.begin()->second;
            const auto& second = p.fingers.rbegin()->second;
            const double middleX = (first[0] + second[0]) / 2.0;
            const double middleY = (first[1] + second[1]) / 2.0;

            if (page.overMap(first[0], first[1]) && page.overMap(second[0], second[1]))
            {
                p.pinch = {p.fingers.begin()->first, p.fingers.rbegin()->first};
                p.pinchFrom = std::max(std::hypot(first[0] - second[0], first[1] - second[1]), 20.0);
                page.beginGrab(middleX, middleY);
                p.pinching = true;
                p.pinched = true;
                cancel = true;
            }
        }

        return p.pinched;

    case Type::FingerMotion:
    {
        const auto finger = p.fingers.find(event.finger);

        if (finger != p.fingers.end())
        {
            finger->second = {x, y};
        }

        if (p.pinching)
        {
            const std::array<double, 2> first = p.fingers[p.pinch[0]];
            const std::array<double, 2> second = p.fingers[p.pinch[1]];
            const double apart = std::max(std::hypot(first[0] - second[0], first[1] - second[1]), 20.0);

            page.grab((first[0] + second[0]) / 2.0, (first[1] + second[1]) / 2.0, apart / p.pinchFrom);
        }

        return p.pinched;
    }

    case Type::FingerUp:
    {
        const bool taken = p.pinched;

        p.fingers.erase(event.finger);

        if (p.pinching && (event.finger == p.pinch[0] || event.finger == p.pinch[1]))
        {
            p.pinching = false;
            page.endGrab();
        }

        p.pinched = p.pinched && !p.fingers.empty();

        return taken;
    }

    case Type::FocusLost:
        p.ctrl = false;
        p.shift = false;
        p.rightHeld = false;
        p.pinching = false;
        p.pinched = false;
        p.fingers.clear();
        page.endGrab();
        keepWork();

        return false;

    case Type::KeyDown:
    case Type::KeyUp:
    {
        const bool down = event.type == Type::KeyDown;
        const uint16_t scan = event.scanCode;

        if (scan == kScanCtrl || scan == kScanRightCtrl || scan == kScanCommand || scan == kScanRightCommand)
        {
            p.ctrl = down;
            return true;
        }

        if (scan == kScanShift || scan == kScanRightShift)
        {
            p.shift = down;
            return false;
        }

        if (!down || !p.ctrl)
        {
            return false;
        }

        std::optional<editor::EditorKey> key;

        switch (scan)
        {
        case 0x2C: // Z
            key = p.shift ? editor::EditorKey::Redo : editor::EditorKey::Undo;
            break;
        case 0x15: // Y
            key = editor::EditorKey::Redo;
            break;
        case 0x2E: // C
            key = editor::EditorKey::Copy;
            break;
        case 0x2F: // V
            key = editor::EditorKey::Paste;
            break;
        case 0x1F: // S
            key = editor::EditorKey::Save;
            break;
        case 0x1E: // A
            key = editor::EditorKey::SelectAll;
            break;
        default:
            break;
        }

        if (key)
        {
            act(page.key(*key));
        }

        return key.has_value();
    }

    default:
        return false;
    }
}

// ---- a script

bool EditorWindow::script(std::string_view line, ui::Ui& ui, const std::function<void(const ui::Input&)>& feed,
                          std::string& why)
{
    using Kind = ui::Input::Kind;
    editor::EditorPage& page = parts_->page;
    std::istringstream words{std::string(line)};
    std::string word;

    words >> word;

    if (word == "look")
    {
        double north = 0.0;
        double east = 0.0;
        double scale = 0.0;

        if (!(words >> north >> east >> scale))
        {
            why = "look takes <north km> <east km> <metres a point>";
            return false;
        }

        page.camera().look(north * 1000.0, east * 1000.0, scale, page.ground());

        return true;
    }

    if (word == "put") // the map pressed at a place
    {
        double north = 0.0;
        double east = 0.0;

        if (!(words >> north >> east))
        {
            why = "put takes <north km> <east km>";
            return false;
        }

        editor::MapPoint to{north * 1000.0, east * 1000.0, 0.0};

        to.up = page.ground()(to.north, to.east);

        double x = 0.0;
        double y = 0.0;

        page.camera().toPage(to, x, y);

        if (!page.overMap(x, y))
        {
            why = "the place is not on the map's part that is seen";
            return false;
        }

        for (const Kind kind : {Kind::Move, Kind::Down, Kind::Up})
        {
            ui::Input input;

            input.kind = kind;
            ui.toPixels(static_cast<float>(x), static_cast<float>(y), input.x, input.y);
            feed(input);
        }

        return true;
    }

    if (word == "box") // a drag from one place to another; with `held` it goes on
    {
        std::array<double, 4> km{};
        std::array<double, 4> at{};
        std::string held;

        if (!(words >> km[0] >> km[1] >> km[2] >> km[3]))
        {
            why = "box takes <north km> <east km> <north km> <east km> [held]";
            return false;
        }

        words >> held;

        for (size_t i = 0; i < 4; i += 2)
        {
            editor::MapPoint to{km[i] * 1000.0, km[i + 1] * 1000.0, 0.0};

            to.up = page.ground()(to.north, to.east);
            page.camera().toPage(to, at[i], at[i + 1]);
        }

        if (!page.overMap(at[0], at[1]))
        {
            why = "the box begins where the map is not seen";
            return false;
        }

        for (const Kind kind : {Kind::Down, Kind::Move, Kind::Up})
        {
            const size_t corner = kind == Kind::Down ? 0 : 2;
            ui::Input input;

            input.kind = kind == Kind::Up && held == "held" ? Kind::None : kind;
            ui.toPixels(static_cast<float>(at[corner]), static_cast<float>(at[corner + 1]), input.x, input.y);
            feed(input);
        }

        return true;
    }

    if (word != "press" && word != "drag")
    {
        why = "the editor knows look, put, box, press and drag";
        return false;
    }

    std::string kind;
    std::string number;

    words >> kind >> number;

    const std::optional<editor::Picked> picked = page.named(kind + " " + number);
    double x = 0.0;
    double y = 0.0;

    if (!picked || !page.placeOf(*picked, x, y))
    {
        why = "nothing named " + kind + " " + number;
        return false;
    }

    if (!page.overMap(x, y))
    {
        why = kind + " " + number + " is not on the map's part that is seen";
        return false;
    }

    const auto point = [&](Kind what, double atX, double atY)
    {
        ui::Input input;

        input.kind = what;
        ui.toPixels(static_cast<float>(atX), static_cast<float>(atY), input.x, input.y);
        feed(input);
    };

    point(Kind::Move, x, y);
    point(Kind::Down, x, y);

    if (word == "drag")
    {
        double north = 0.0;
        double east = 0.0;

        if (!(words >> north >> east))
        {
            why = "drag takes <what> <number> <north km> <east km>";
            return false;
        }

        editor::MapPoint to{north * 1000.0, east * 1000.0, 0.0};

        to.up = page.ground()(to.north, to.east);

        double toX = 0.0;
        double toY = 0.0;

        page.camera().toPage(to, toX, toY);

        if (!page.overMap(toX, toY))
        {
            why = "the place to drag it to is not seen";
            return false;
        }

        for (int i = 1; i <= 8; ++i)
        {
            point(Kind::Move, x + (toX - x) * i / 8.0, y + (toY - y) * i / 8.0);
        }

        point(Kind::Up, toX, toY);

        return true;
    }

    point(Kind::Up, x, y);

    return true;
}

bool EditorWindow::scriptPlace(std::string_view line, const ui::Ui& ui, std::array<float, 4>& at, bool& drags,
                               std::string& why) const
{
    editor::EditorPage& page = parts_->page;
    std::istringstream words{std::string(line)};
    std::string word;

    words >> word;

    const auto ground = [&](float& x, float& y)
    {
        double north = 0.0;
        double east = 0.0;

        if (!(words >> north >> east))
        {
            why = word + " takes <north km> <east km>";
            return false;
        }

        editor::MapPoint to{north * 1000.0, east * 1000.0, 0.0};

        to.up = page.ground()(to.north, to.east);

        double pageX = 0.0;
        double pageY = 0.0;

        page.camera().toPage(to, pageX, pageY);

        if (!page.overMap(pageX, pageY))
        {
            why = "the place is not on the map's part that is seen";
            return false;
        }

        ui.toPixels(static_cast<float>(pageX), static_cast<float>(pageY), x, y);

        return true;
    };

    drags = word == "drag";

    if (word == "put")
    {
        return ground(at[0], at[1]);
    }

    std::string kind;
    std::string number;

    words >> kind >> number;

    const std::optional<editor::Picked> picked = page.named(kind + " " + number);
    double x = 0.0;
    double y = 0.0;

    if (!picked || !page.placeOf(*picked, x, y) || !page.overMap(x, y))
    {
        why = "nothing to press named " + kind + " " + number;
        return false;
    }

    ui.toPixels(static_cast<float>(x), static_cast<float>(y), at[0], at[1]);

    return !drags || ground(at[2], at[3]);
}

} // namespace reborn::app
