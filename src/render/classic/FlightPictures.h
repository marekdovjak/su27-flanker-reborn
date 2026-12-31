// The classic renderer's pictures of a flight, the same in every program that draws them (reborn's window and
// --pictures, reborn-headless --pictures, the Symbian headless program): the scene told of each picture, the 2D
// overlay made at each, and at the steps a frames' manifest names the world (the sky, the sun, the ground) and the
// overlay drawn and written as a recorded frame (its inputs, the final picture, the 3D world's picture and the
// primitives of both, as the reference recorder writes them), with each frame's SHA-256 (.claude/docs/render-classic.md
// "A flight's pictures"). Optionally the world's and the overlay's drawing timed. Portable: the memory and the log
// are the flight's host's, the files go to a PictureFiles.
#pragma once

#include "data/Frame.h"
#include "scene/InstrumentInputs.h"
#include "scene/OutsideLook.h"
#include "scene/Views.h"
#include "sim/HeadlessFlight.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace reborn::data
{
class FrameManifest;
struct MapTables;
struct PictureTables;
} // namespace reborn::data

namespace reborn::sim
{
class MapFiles;
class Ground;
} // namespace reborn::sim

namespace reborn::scene
{
struct ObjectModels;
class Scene;
struct FrameSnapshot;
class OverlayData;
class OverlayList;
struct OverlayState;
struct OverlayItem;
class TerrainBlocks;
} // namespace reborn::scene

namespace reborn::render::classic
{

class WorldDraw;
struct WorldView;
class Rasteriser;
struct Primitive;
class PrimitiveSink;
class SmallOverlay;
class SmoothPicture;
class SmoothDriver;
enum class PaintDriver : uint8_t;

// Where the frames go: a whole file by its name in the program's folder of pictures.
class PictureFiles
{
public:
    virtual bool write(std::string_view name, std::span<const uint8_t> bytes) = 0;

protected:
    ~PictureFiles() = default;
};

class FlightPictures;

// Asked before each picture the manifest names is drawn (FlightPictures::setRandomSearch): how many of the drawing's
// random numbers were drawn before it, found by drawing its 3D world with one count after another (worldWith).
class RandomSearch
{
public:
    // Every picture of the flight: how many numbers its world draws.
    virtual void drawn(uint32_t numbers) = 0;
    // The count of the step's picture; `known`: the manifest's, when it has one, to begin at.
    virtual uint32_t find(FlightPictures& pictures, const sim::World& world, uint32_t step, std::string_view view,
                          std::optional<uint32_t> known) = 0;

protected:
    ~RandomSearch() = default;
};

// The drawing's times over the pictures written (FlightPictures::timePictures), in the host's ticks.
struct PictureTimes
{
    uint32_t pictures = 0;
    uint64_t worldSlowest = 0; // the 3D world: its list made, sorted and drawn
    uint32_t worldSlowestStep = 0;
    uint64_t worldAll = 0;
    uint64_t overlaySlowest = 0; // the 2D overlay: its list made and drawn
    uint32_t overlaySlowestStep = 0;
    uint64_t overlayAll = 0;
};

class FlightPictures final : public sim::PictureListener
{
public:
    static constexpr uint16_t kWidth = 640;
    static constexpr uint16_t kHeight = 480;
    // The pictures' size: the original's, or classic flat drawn at 480 x 360 at once for a small screen
    // (render-classic.md "The small picture"; no classic smooth, the frames written hold the picture alone).
    enum class PictureSize : uint8_t
    {
        Full,
        Small,
    };
    // The primitives one picture may hand over (the world's and the overlay's), their corners and their texts' bytes.
    static constexpr size_t kMaxPrimitives = 32768;
    static constexpr size_t kMaxCorners = 262144;
    static constexpr size_t kMaxTextBytes = 65536;

    // The game's files for FSIM.LBB's tables; the host's memory for everything it keeps, its log for what fails.
    FlightPictures(sim::GameFiles& files, sim::FlightHost& host, PictureSize size = PictureSize::Full);
    ~FlightPictures();
    FlightPictures(const FlightPictures&) = delete;
    FlightPictures& operator=(const FlightPictures&) = delete;

    // The frames' properties: the writer ("<program> <version>") and the flight's file name (both must live).
    void setProperties(std::string_view writer, std::string_view flightFile);
    // The frames written at the steps of the manifest's text (data's FrameManifest; copied) into `files`; false with
    // the reason in error().
    bool setSteps(std::string_view manifestText, PictureFiles& files);

    // Every picture drawn (a window's flight while classic flat is shown), not only those the manifest names; with
    // false again only those. The scene and the overlay's list are made at every picture either way.
    void drawEveryPicture(bool every = true)
    {
        everyPicture_ = every;
    }

    // Whether every picture drawn also keeps what a frame's file needs (its 3D world apart, its primitives with the
    // hashes of their bytes), as it does unless told otherwise. A flight that is only shown (the Symbian player) keeps
    // them for the manifest's pictures alone; the pictures are the same.
    void keepForFrames(bool keep)
    {
        keepEvery_ = keep;
    }

    // Classic smooth (render-classic.md "Classic smooth: the picture drawn"): with true every picture made also as
    // the original's OpenGL driver makes it (a window's flight while classic smooth is shown: classic flat's 8-bit
    // picture then only where that driver shows it, the map and the clock); with false again not. The smooth
    // driver's state (the stipples, the pictures made into points, the smoke's flag) goes on from one such picture to
    // the next. false without memory for it.
    bool drawSmooth(bool every = true);
    // The pictures the manifest names also made by the smooth driver (--pictures' smooth pictures), from the same
    // random numbers as classic flat's, whose frames stay as they are; the overlay's list as classic flat's made it.
    bool drawSmoothAtSteps(bool steps = true);
    // How the latest smooth picture is shown: drawn by GL (smoothPicture()), the 8-bit frame through the palette
    // (smoothFrame(): the cockpit view's software fallback, the map, the clock, a view without a subject, a picture
    // that drew nothing), or the GL picture before kept (fewer than 6 calls drawn: no swap).
    enum class SmoothShown : uint8_t
    {
        None, // no smooth picture made yet
        Gl,
        Frame,
        Kept,
    };

    SmoothShown smoothShown() const
    {
        return smoothShown_;
    }

    const SmoothPicture* smoothPicture() const
    {
        return smoothPicture_;
    }

    std::span<const uint8_t> smoothFrame() const
    {
        return smoothFrame_;
    }

    // Counts the smooth pictures made (a new one: its value changes).
    uint32_t smoothVersion() const
    {
        return smoothVersion_;
    }

    // The latest picture made by the smooth driver now if it was not when it was made (classic smooth shown again by
    // F12 between two frames): the world from the latest snapshot, the overlay's list as that picture made it, the
    // palette after its end. false before the first picture or without the renderer's data.
    bool drawLatestSmooth(const sim::World& world);
    // The latest picture drawn now if it was not when it was made (classic flat shown again by F12 between two
    // frames): the world from the latest snapshot, the overlay's list as that picture made it (from an empty start,
    // so its items that inherit the state the world leaves may differ from the original's for this one picture).
    // false before the first picture or without the renderer's data.
    bool drawLatest(const sim::World& world);
    // The look over the outside view (the mouse's and touch's; scene.md "The outside view by the mouse and touch"):
    // given before a frame, read back after it as the views limited it. With a look not none the views also keep the
    // eye above the ground's height under it, by a ground of the pictures' own (the map's blocks the pictures read,
    // never the simulation's), made when a look is first given.
    void setOutsideLook(const scene::OutsideLook& look);
    scene::OutsideLook outsideLook() const;

    // Whether the last picture's 8-bit picture is drawn (frame() holds it).
    bool latestDrawn() const
    {
        return lastDrawn_;
    }

    // The latest frame snapshot (after the first picture).
    const scene::FrameSnapshot& snapshot() const
    {
        return *snapshot_;
    }

    // The picture's tables (FSIM.LBB's), read at the first picture; null before or when they do not read.
    const data::PictureTables* tables() const;
    // The flight's map blocks (its map library, each file read once and kept), made at the first picture; null before.
    sim::MapFiles* mapFiles() const;

    // The 2D overlay's list as the latest picture made it and the data it draws with (loaded at the first picture),
    // for the modern renderer; they live as long as this.
    const scene::OverlayList* overlay() const
    {
        return overlay_;
    }

    const scene::OverlayData* overlayData() const
    {
        return overlayData_;
    }

    // The sun's picture (sun.img of FS.LBB, mapped to the game's colours), read at the first picture; empty before
    // or without it.
    std::span<const uint8_t> sunPicture() const
    {
        return sun_;
    }

    // The objects' kinds and models (SHPLIB.LBB's) and the cells' objects' detail (su27.ini's, else FSIM.LBB's), read
    // at the first picture (null, 3 before): the modern renderer reads them too.
    const scene::ObjectModels* objectModels() const
    {
        return models_;
    }

    int32_t objectDetail() const
    {
        return objectDetail_;
    }

    // The world's and the overlay's drawing of the written pictures timed by the host's counter (none without one).
    void timePictures()
    {
        timing_ = true;
    }

    // The drawing's random numbers of the pictures written searched for (null: none, the manifest's or its own).
    void setRandomSearch(RandomSearch* search)
    {
        randomSearch_ = search;
    }

    // The heading of a crater of the flight (its place in the hits' store) in the picture being made. The original's is
    // what its memory held (weapons.md "The explosion"), the simulation's 0.
    void turnCrater(const sim::World& world, size_t crater, int16_t heading);
    // The 3D world of the picture being made drawn with the random numbers after the first `count`: its primitives in
    // their order (until the next call). Only from RandomSearch::find.
    std::span<const Primitive> worldWith(const sim::World& world, uint32_t count);

    void firstPicture(sim::World& world) override;
    void picture(sim::World& world) override;
    void pictureEnd(sim::World& world, bool coloursChanged) override;

    // The pictures' own width and height (PictureSize).
    uint16_t width() const
    {
        return width_;
    }

    uint16_t height() const
    {
        return height_;
    }

    // The map's kept picture (its world drawn last, its face stamped) or the clock's (its face), width() x height()
    // frame indices, while that view is shown (empty else); its version changes whenever it is made again. The modern
    // picture shows it under its overlay.
    std::span<const uint8_t> background() const
    {
        return backgroundView_ == scene::ViewKind::None ? std::span<const uint8_t>() : background_;
    }

    uint32_t backgroundVersion() const
    {
        return backgroundVersion_;
    }

    // The map's cursor at a place of the original's 640 x 480 screen; with `click` the left button pressed there
    // (scene::Views::mapClick). Nothing before the first picture.
    void setMapPointer(int32_t x, int32_t y, bool click);

    // The last picture drawn (width() x height() frame indices) and the frame's palette after its end.
    std::span<const uint8_t> frame() const
    {
        return target_;
    }

    const data::FramePalette& palette() const;
    // The step whose state the last picture drew (the trace's number of the last step run before it).
    uint32_t step() const;
    // The last picture drawn as a frame (its 8-bit picture, its palette, the scene's inputs; no world's picture, no
    // primitives) into the sink; false when it cannot be made (the reason in error()).
    bool writeShownFrame(const sim::World& world, data::TraceSink& sink);
    // The latest picture (drawn now if it was not: drawLatest) as a whole frame, as the manifest's frames are written
    // (the scene's inputs with the camera, the 3D world's picture, the primitives: frame-replay draws it again) into
    // the sink; false when it cannot be made, the reason in `why` (not an error of the pictures: the flight goes on).
    bool writeLatestFrame(const sim::World& world, data::TraceSink& sink, std::string_view& why);

    // What failed so far (no memory, the overlay's data, the renderer's tables, a frame not written); empty: nothing.
    std::string_view error() const
    {
        return std::string_view(error_.data(), errorLength_);
    }

    // After the flight: the frames' manifest (manifest.txt) and their digests (digests.txt) written, with a manifest;
    // the times logged when timed. False with the reason in error() (also when a frame could not be written).
    bool finish();

    uint32_t framesWritten() const
    {
        return written_;
    }

    // The manifest's view of the latest picture it named (its frame's name is made with it).
    std::string_view frameView() const
    {
        return view_;
    }

    const PictureTimes& times() const
    {
        return times_;
    }

    class Recorder;

private:
    class MapFiles;
    scene::OverlayState drawWorld(const sim::World& world, Rasteriser& raster, bool timed);
    // The world into `target` through a painter of the driver handing its calls to the sink; the drawing state the
    // world leaves is the sink's to keep.
    void drawWorldInto(const sim::World& world, Rasteriser& raster, std::span<uint8_t> target, PrimitiveSink* sink,
                       PaintDriver driver, bool timed);
    bool makeSmooth();
    // The smooth driver's picture of the picture being made: its world (the overlay's start state returned), then its
    // overlay; or the 8-bit frame given (classic flat's: the map, the clock) or none (no subject).
    scene::OverlayState drawSmoothWorld(const sim::World& world, Rasteriser& raster);
    void drawSmoothOverlay(Rasteriser& raster);
    void smoothFromFrame(bool fromTarget);
    // The world (and the map's face over it, kept), or the map's or the clock's kept picture copied.
    scene::OverlayState drawPicture(const sim::World& world, Rasteriser& raster, bool timed);
    void drawOverlay(Rasteriser& raster);
    // The rasteriser drawing into a picture of the pictures' size, the clip rectangle all of it.
    void aim(Rasteriser& raster, std::span<uint8_t> target) const;
    // A camera's rectangle of the original's frame into the view, in the pictures' size.
    void placeView(WorldView& view, const scene::ViewCamera& camera) const;
    // The map's or the clock's face at its place of the original's frame.
    void stampInto(std::span<uint8_t> target, int32_t x, int32_t y, const data::MapTables& map) const;
    // The fields of a world view the snapshot alone gives (the cells and the clock).
    void worldViewOf(WorldView& view) const;
    // The radar screen's camera picture, drawn where the overlay's marker stands.
    void drawScreenCamera(Rasteriser& raster, PaintDriver driver);
    // A rear-view mirror's picture where the overlay's item stands (scene.md "The mirrors"): the world through its
    // camera into its own picture, its primitives handed to the sink (when there is one) as drawn into another
    // buffer, then copied through its spans into the frame within the item's clip. Returned: the drawing state its
    // world left (the item's where it drew nothing), which the items after it inherit.
    scene::OverlayState drawMirror(Rasteriser& raster, const scene::OverlayItem& item, PaintDriver driver,
                                   PrimitiveSink* sink);
    // The world of a mirror through its camera into its picture (the target, the centre and the clip set first).
    void drawMirrorWorld(Rasteriser& raster, size_t index, PaintDriver driver, PrimitiveSink* sink);
    // A picture not drawn: each mirror it draws that shows the player and has not yet kept the player's model's pose
    // keeps it now (its picture drawn for that alone, the drawing's random numbers as they were).
    void keepMirrorPoses();
    template <typename T, typename... Arguments>
    T* make(Arguments&&... arguments);
    template <typename T>
    std::span<T> array(size_t count);
    void fail(std::string_view a, std::string_view b = {}, std::string_view c = {});
    bool append(std::span<char> buffer, size_t& length, std::string_view text);
    void writeFrame(const sim::World& world);
    data::FrameWriteError wholeFrame(const sim::World& world, data::FrameWriter& writer);
    bool frameHead(const sim::World& world, data::FrameWriter& writer, bool withCamera);
    void logTimes();
    static void log(void* context, std::string_view message);

    sim::GameFiles& files_;
    sim::FlightHost& host_;
    std::string_view writer_;
    std::string_view flightFile_;
    PictureFiles* output_ = nullptr;
    data::FrameManifest* manifest_ = nullptr;
    std::span<bool> done_;
    RandomSearch* randomSearch_ = nullptr;

    // Each made in the host's memory and destroyed with this.
    scene::Scene* scene_ = nullptr;
    scene::FrameSnapshot* snapshot_ = nullptr;
    scene::OverlayData* overlayData_ = nullptr;
    scene::OverlayList* overlay_ = nullptr;
    MapFiles* mapFiles_ = nullptr;
    scene::TerrainBlocks* blocks_ = nullptr;
    scene::ObjectModels* models_ = nullptr;
    WorldDraw* draw_ = nullptr;
    SmallOverlay* small_ = nullptr; // with PictureSize::Small: what draws the overlay
    Recorder* recorder_ = nullptr;
    sim::Ground* lookGround_ = nullptr;
    SmoothPicture* smoothPicture_ = nullptr;
    SmoothDriver* smoothDriver_ = nullptr;
    std::array<void (*)(void*), 17> destroy_{};
    std::array<void*, 17> made_{};
    size_t madeCount_ = 0;
    PictureSize size_ = PictureSize::Full;
    uint16_t width_ = kWidth;
    uint16_t height_ = kHeight;

    std::span<uint8_t> sun_;
    std::span<uint8_t> target_;      // the final picture
    std::span<uint8_t> world_;       // the 3D world's picture
    std::span<uint8_t> background_;  // the map's or the clock's kept picture
    std::span<uint8_t> smoothFrame_; // the smooth driver's 8-bit frame
    // The rear-view mirrors' own pictures (their files' rows rounded up to 4), and the pose of the player's model in
    // each one's camera as its first drawing of it left it (the original's mirror parts).
    std::array<std::span<uint8_t>, scene::kCockpitMirrors> mirrorPictures_{};
    std::array<core::fixed::Pose, scene::kCockpitMirrors> mirrorPlayerPose_{};
    std::array<bool, scene::kCockpitMirrors> mirrorPoseKept_{};
    scene::ViewKind backgroundView_ = scene::ViewKind::None; // whose it is (None: neither)
    uint32_t backgroundVersion_ = 0;
    std::span<uint8_t> frameBytes_;
    std::span<char> manifestOut_;
    size_t manifestLength_ = 0;
    std::span<char> digests_;
    size_t digestsLength_ = 0;

    bool pending_ = false;
    std::string_view view_; // the manifest's view of the picture being written
    bool everyPicture_ = false;
    bool keepEvery_ = true;
    bool smoothEvery_ = false;
    bool smoothSteps_ = false;
    bool smoothLatest_ = false; // the latest picture made by the smooth driver
    bool smoothGl_ = false;     // the picture being made by the smooth driver is drawn by GL
    bool smokeMarked_ = false;  // the smooth driver's smoke flag between pictures
    SmoothShown smoothShown_ = SmoothShown::None;
    uint32_t smoothVersion_ = 0;
    bool smoothFullLogged_ = false;
    bool lastDrawn_ = false; // the last picture's 8-bit picture drawn
    bool pictured_ = false;  // a picture made
    bool timing_ = false;
    int32_t worldItems_ = 0;

    // The 3D world's camera as its picture left it (the frame's inputs: the radar screen's camera draws after it).
    struct WorldCamera
    {
        int16_t originX = 0;
        int16_t originY = 0;
        core::fixed::Vector3s scale{};
        int16_t halfWidth = 0;
        int16_t halfHeight = 0;
    } worldCamera_{};

    int32_t objectDetail_ = 3;  // the flight's (sim::World::objectDetail)
    uint64_t worldTicks_ = 0;   // the last picture's
    uint64_t overlayTicks_ = 0; //
    PictureTimes times_{};
    std::array<char, 512> error_{};
    size_t errorLength_ = 0;
    uint32_t written_ = 0;
};

} // namespace reborn::render::classic
