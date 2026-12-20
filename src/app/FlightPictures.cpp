#include "app/FlightPictures.h"

#include "app/Files.h"
#include "data/Frame.h"
#include "data/Library.h"
#include "data/Mission.h"
#include "data/Picture.h"
#include "data/Settings.h"
#include "platform/Platform.h"
#include "render/classic/OverlayDraw.h"
#include "scene/Overlay2D.h"
#include "sim/GameData.h"
#include "sim/World.h"

#include <array>

namespace reborn::app
{

namespace
{
constexpr std::string_view kFsimName = "FSIM.LBB";
constexpr std::string_view kSunPictureName = "sun.img";
constexpr size_t kModelArena = 4 * 1024 * 1024; // the objects' models' files (SCE 1.5's are about 1 MB)

// The world's pictures and primitives start in an empty frame: what lies outside the view is the 2D overlay's.
class VectorSink final : public data::TraceSink
{
public:
    bool write(std::span<const uint8_t> bytes) override
    {
        bytes_.insert(bytes_.end(), bytes.begin(), bytes.end());
        return true;
    }
    std::vector<uint8_t> bytes_;
};
} // namespace

// The primitives of a picture as the frame's records; the drawing state the last ones leave (what the 2D overlay
// starts from: the last polygon's second colour, fill mode and pattern, the last symbol's bitmap mode).
class FlightPictures::Recorder final : public render::classic::PrimitiveSink
{
public:
    explicit Recorder(std::vector<Record>& records) : records_(records) {}

    scene::OverlayState end{};

    void add(const render::classic::Primitive& primitive) override
    {
        if (primitive.kind == render::classic::PrimitiveKind::Polygon)
        {
            end.colour2 = primitive.colour2;
            end.fill = primitive.fill;
            for (size_t i = 0; i < 8; ++i)
            {
                end.pattern[i] = static_cast<uint8_t>(primitive.pattern >> (8 * i));
            }
        }
        else if (primitive.kind == render::classic::PrimitiveKind::Symbol ||
                 primitive.kind == render::classic::PrimitiveKind::Text)
        {
            end.bitmapMode = primitive.bitmapMode;
        }
        data::FrameValues values;
        std::array<uint8_t, 4 * render::classic::kFramePrimitiveMaxPoints> points{};
        size_t pointBytes = 0;
        if (!render::classic::framePrimitiveRecord(primitive, values, points, pointBytes))
        {
            return;
        }
        Record r;
        r.kind = static_cast<uint16_t>(primitive.kind);
        r.record.assign(values.bytes().begin(), values.bytes().end());
        r.points.assign(points.begin(), points.begin() + static_cast<std::ptrdiff_t>(pointBytes));
        records_.push_back(std::move(r));
    }

private:
    std::vector<Record>& records_;
};

// The map's blocks of the flight's map library, each read once and kept while the flight runs.
class FlightPictures::MapFiles final : public sim::MapFiles
{
public:
    explicit MapFiles(const data::Library& library) : library_(library) {}

    std::span<const uint8_t> mapFile(std::string_view name) override
    {
        auto found = blocks_.find(std::string(name));
        if (found == blocks_.end())
        {
            std::vector<uint8_t> bytes;
            if (const std::optional<data::LibraryEntry> entry = library_.find(name))
            {
                bytes.resize(entry->size);
                if (library_.read(*entry, bytes) != data::LibraryRead::Ok)
                {
                    bytes.clear();
                }
            }
            found = blocks_.emplace(std::string(name), std::move(bytes)).first;
        }
        return found->second;
    }

private:
    const data::Library& library_;
    std::map<std::string, std::vector<uint8_t>> blocks_;
};

FlightPictures::FlightPictures(std::string folder, std::string writer, std::string flightFile, sim::GameFiles& files,
                               sim::FlightHost& host)
    : folder_(std::move(folder)), writer_(std::move(writer)), flightFile_(std::move(flightFile)), files_(files),
      host_(host), snapshot_(std::make_unique<scene::FrameSnapshot>()),
      overlayData_(std::make_unique<scene::OverlayData>()), overlay_(std::make_unique<scene::OverlayList>()),
      target_(static_cast<size_t>(kWidth) * kHeight), world_(static_cast<size_t>(kWidth) * kHeight)
{
}

FlightPictures::~FlightPictures() = default;

bool FlightPictures::setSteps(std::string manifestText, std::string& error)
{
    manifestText_ = std::move(manifestText);
    manifest_ = std::make_unique<data::FrameManifest>();
    if (manifest_->parse(manifestText_) != data::FrameManifestError::None)
    {
        error = "the manifest cannot be read (line " + std::to_string(manifest_->errorLine()) + ")";
        return false;
    }
    done_.assign(manifest_->count(), false);
    manifestOut_ = "# The frames of reborn's pictures (the classic renderer's world)\n";
    return true;
}

void FlightPictures::log(void* context, std::string_view message)
{
    (void)context;
    platform::log(("The world's picture: " + std::string(message)).c_str());
}

void FlightPictures::firstPicture(sim::World& world)
{
    // The overlay's data (its cockpit pictures added to the scene's) before the scene's first picture.
    const scene::OverlayDataError overlayError = overlayData_->load(files_, world.game, host_, scene_.cockpitPictures);
    if (overlayError != scene::OverlayDataError::None)
    {
        error_ = std::string(scene::overlayDataErrorText(overlayError)) + ": " + std::string(overlayData_->file());
    }
    scene_.attach(world, snapshot_.get());
    scene_.firstPicture(world);

    // The renderer's data: FSIM.LBB's tables, the flight's map, the sun's picture mapped to the game's colours.
    const std::optional<data::PictureTables> tables = data::readPictureTables(files_.file(kFsimName));
    if (!tables)
    {
        error_ = "FSIM.LBB holds not the picture's tables";
        return;
    }
    mapFiles_ = std::make_unique<MapFiles>(world.demoMap ? world.game.demoMapLibrary : world.game.mapLibrary);
    blocks_ = std::make_unique<render::classic::TerrainBlocks>(*mapFiles_);
    if (const std::optional<data::LibraryEntry> entry = world.game.fsLibrary.find(kSunPictureName))
    {
        sun_.resize(entry->size);
        data::Picture picture;
        if (world.game.fsLibrary.read(*entry, sun_) != data::LibraryRead::Ok ||
            picture.open(sun_) != data::PictureError::None)
        {
            sun_.clear();
        }
        else
        {
            picture.remap(world.game.palette, data::PictureLight{});
        }
    }
    // The objects' kinds and models (SHPLIB.LBB's), as the original's start-up loads them.
    modelBytes_.assign(kModelArena, 0);
    models_ = std::make_unique<render::classic::ObjectModels>();
    const render::classic::ObjectModelsResult models =
        render::classic::loadObjectModels(files_, world.game, modelBytes_, *models_);
    if (models.error != render::classic::ObjectModelsError::None)
    {
        error_ = "the objects' models cannot be read (SHPLIB.LBB)";
        return;
    }
    if (models.refused != 0)
    {
        platform::log(("The world's picture: " + std::to_string(models.refused) +
                       " objects' models are damaged, the first of kind " + std::to_string(models.firstRefused))
                          .c_str());
    }
    draw_ = std::make_unique<render::classic::WorldDraw>(*tables, *blocks_, sun_, models_.get());
    // The cells' objects kept: the settings' object detail (su27.ini in the game folder), else FSIM.LBB's.
    const data::Settings settings = data::readSettings(files_.file(data::kSettingsName));
    objectDetail_ = settings.read ? settings.objectDetail : tables->objectDetail;
    draw_->setLog(&FlightPictures::log, this);
}

void FlightPictures::picture(sim::World& world)
{
    // The scene's picture without its overlay: the overlay starts from the state the 3D world leaves, so it is made
    // here after the world (at every picture: the cockpit's shown items go on from picture to picture).
    scene_.picture(world);
    bool wanted = false;
    if (draw_ && manifest_ && snapshot_->viewDrawn)
    {
        for (size_t i = 0; i < manifest_->count(); ++i)
        {
            if (!done_[i] && manifest_->entry(i).step == snapshot_->step)
            {
                done_[i] = true;
                wanted = true;
                view_ = std::string(manifest_->entry(i).view); // the frame named by the manifest's view
            }
        }
    }
    // A window's flight draws every picture; only those the manifest names are written.
    const bool drawn = wanted || (everyPicture_ && draw_);
    scene::OverlayState start{};
    render::classic::Rasteriser raster;
    raster.setTarget({target_.data(), static_cast<uint32_t>(target_.size()), kWidth});
    records_.clear();
    Recorder recorder(records_);
    if (drawn && !snapshot_->viewDrawn)
    {
        target_.assign(target_.size(), 0); // no subject: nothing of the world
    }
    if (drawn && snapshot_->viewDrawn)
    {
        // The world drawn as the original's DrawScene draws it into the 3D world's frame.
        const scene::ViewCamera& c = snapshot_->camera;
        const sim::TimeOfDayState& t = snapshot_->timeOfDay;
        render::classic::WorldView view;
        view.pose = c.pose;
        view.left = c.rect.left;
        view.top = c.rect.top;
        view.width = c.rect.width;
        view.height = c.rect.height;
        view.right = c.rect.right;
        view.bottom = c.rect.bottom;
        view.cornerLeft = c.corners.left;
        view.cornerTop = c.corners.top;
        view.cornerRight = c.corners.right;
        view.cornerBottom = c.corners.bottom;
        view.cornerDistance = c.corners.distance;
        view.cameraFlags = t.cameraFlags;
        view.sunDirection = t.sunDirection;
        view.sunLight = t.sunLight;
        view.ambient = t.ambient;
        view.sunHeight = t.sunHeight;
        view.cloudLayer = world.cloudLayer;
        view.cloudHeight = world.atmosphere.cloudHeight;
        view.objects = std::span<const scene::DrawnObject>(snapshot_->objects.data(), snapshot_->objectCount);
        view.hiddenId = snapshot_->view == scene::ViewKind::Cockpit ? scene_.views.subjectId : uint16_t{0};
        view.clock = world.clock;
        view.objectDetail = objectDetail_;

        target_.assign(target_.size(), 0);
        render::classic::Painter painter(raster, &recorder);
        draw_->draw(view, painter);
        worldItems_ = static_cast<int32_t>(records_.size());
        world_ = target_;
        start = recorder.end;
    }
    if (overlayData_->loaded)
    {
        scene::buildOverlay(*overlay_, start, *overlayData_, scene_.cockpitPictures, scene_.views, scene_.cockpitShown,
                            world);
        if (drawn)
        {
            // The overlay over the world: each item recorded as its call, then drawn.
            std::array<render::classic::Corner, 4> corners{};
            for (size_t i = 0; i < overlay_->count(); ++i)
            {
                const scene::OverlayItem& item = overlay_->item(i);
                recorder.add(render::classic::overlayPrimitive(item, corners));
                render::classic::drawOverlayItem(raster, item);
            }
        }
    }
    pending_ = wanted;
}

void FlightPictures::pictureEnd(sim::World& world, bool coloursChanged)
{
    scene_.pictureEnd(world, coloursChanged);
    if (pending_)
    {
        pending_ = false;
        writeFrame(world);
    }
}

void FlightPictures::writeFrame(const sim::World& world)
{
    using data::TraceType;
    data::FrameInputs inputs;
    scene::addFrameInputs(*snapshot_, inputs);
    // The renderer's camera: its scale, half sizes and view centre; the world's primitives.
    const render::classic::Camera& camera = draw_->camera();
    inputs.add("view.centre.x", TraceType::I16, camera.view.originX);
    inputs.add("view.centre.y", TraceType::I16, camera.view.originY);
    inputs.add("camera.scale.x", TraceType::I16, camera.scale.x);
    inputs.add("camera.scale.y", TraceType::I16, camera.scale.y);
    inputs.add("camera.scale.z", TraceType::I16, camera.scale.z);
    inputs.add("camera.half.width", TraceType::I16, camera.halfWidth);
    inputs.add("camera.half.height", TraceType::I16, camera.halfHeight);
    inputs.add("world.items", TraceType::U32, worldItems_);

    const data::TraceProperty properties[] = {{"writer", writer_},
                                              {"flight", world.playing ? "track" : "mission"},
                                              {"flight.file", flightFile_},
                                              {"mode", data::missionVersionText(world.version)}};
    const data::FrameHeadSpec head{kWidth, kHeight, target_, &snapshot_->palette, properties, &inputs};
    VectorSink sink;
    data::FrameWriter writer(sink);
    writer.begin(head);
    writer.writeWorld(world_);
    writer.writeKinds(render::classic::framePrimitiveKinds());
    for (const Record& r : records_)
    {
        writer.writeItem(r.kind, r.record, r.points);
    }
    const data::FrameWriteError result = writer.finish();
    char name[64];
    const size_t length = data::frameFileName(snapshot_->step, view_, name);
    const std::string fileName(name, length);
    if (result != data::FrameWriteError::None)
    {
        error_ = fileName + ": the frame cannot be made: " + std::string(data::frameWriteErrorText(result));
        return;
    }
    std::string error;
    if (!writeWholeFile(pathIn(folder_, fileName), sink.bytes_, error))
    {
        error_ = error;
        return;
    }
    manifestOut_ += "step " + std::to_string(snapshot_->step) + (view_.empty() ? "" : " view " + view_) + "\n";
    ++written_;
}

bool FlightPictures::writeShownFrame(const sim::World& world, const std::string& path, std::string& error) const
{
    data::FrameInputs inputs;
    scene::addFrameInputs(*snapshot_, inputs);
    const data::TraceProperty properties[] = {{"writer", writer_},
                                              {"flight", world.playing ? "track" : "mission"},
                                              {"flight.file", flightFile_},
                                              {"mode", data::missionVersionText(world.version)}};
    const data::FrameHeadSpec head{kWidth, kHeight, target_, &snapshot_->palette, properties, &inputs};
    VectorSink sink;
    data::FrameWriter writer(sink);
    writer.begin(head);
    const data::FrameWriteError result = writer.finish();
    if (result != data::FrameWriteError::None)
    {
        error = path + ": the frame cannot be made: " + std::string(data::frameWriteErrorText(result));
        return false;
    }
    return writeWholeFile(path, sink.bytes_, error);
}

bool FlightPictures::finish(std::string& error)
{
    if (!error_.empty())
    {
        error = error_;
        return false;
    }
    if (!manifest_)
    {
        return true;
    }
    std::string written;
    const std::span<const uint8_t> bytes(reinterpret_cast<const uint8_t*>(manifestOut_.data()), manifestOut_.size());
    if (!writeWholeFile(pathIn(folder_, "manifest.txt"), bytes, written))
    {
        error = written;
        return false;
    }
    return true;
}

} // namespace reborn::app
