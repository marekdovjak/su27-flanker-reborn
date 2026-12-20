// The pictures of a flight: the scene told of each picture, its 2D overlay made at each, and at the steps a manifest
// names (--pictures with --headless) the classic renderer's world (the sky, the sun, the ground) and the overlay drawn
// and written as a recorded frame: its inputs, the final picture, the 3D world's picture and the primitives of both as
// the reference recorder writes them, for frame-diff (.claude/docs/app.md "The flight's pictures"); in a window every
// picture drawn, for the frame presenter (app.md "A flight in the window").
#pragma once

#include "data/FrameManifest.h"
#include "data/PictureTables.h"
#include "render/classic/ObjectModels.h"
#include "render/classic/Primitives.h"
#include "render/classic/WorldDraw.h"
#include "scene/Overlay.h"
#include "scene/OverlayData.h"
#include "scene/Scene.h"
#include "sim/HeadlessFlight.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reborn::app
{

class FlightPictures final : public sim::PictureListener
{
public:
    static constexpr uint16_t kWidth = 640;
    static constexpr uint16_t kHeight = 480;

    // The frames written into `folder` at the manifest's steps (none without one); the game's files for FSIM.LBB's
    // tables.
    FlightPictures(std::string folder, std::string writer, std::string flightFile, sim::GameFiles& files,
                   sim::FlightHost& host);
    ~FlightPictures();

    // The manifest's text (data's FrameManifest); false with the reason in error.
    bool setSteps(std::string manifestText, std::string& error);

    void firstPicture(sim::World& world) override;
    void picture(sim::World& world) override;
    void pictureEnd(sim::World& world, bool coloursChanged) override;

    // Every picture drawn (a window's flight), not only those the manifest names.
    void drawEveryPicture()
    {
        everyPicture_ = true;
    }
    // The last picture drawn (kWidth x kHeight frame indices) and the frame's palette after its end.
    std::span<const uint8_t> frame() const
    {
        return target_;
    }
    const data::FramePalette& palette() const
    {
        return snapshot_->palette;
    }
    // The step whose state the last picture drew (the trace's number of the last step run before it).
    uint32_t step() const
    {
        return snapshot_->step;
    }
    // The last picture drawn written as a frame (its 8-bit picture, its palette, the scene's inputs; no world's
    // picture, no primitives) at the path; false with the reason in error.
    bool writeShownFrame(const sim::World& world, const std::string& path, std::string& error) const;
    // What failed so far (the overlay's data, the renderer's tables, a frame not written); empty: nothing.
    const std::string& error() const
    {
        return error_;
    }

    // After the flight: the frames' manifest written (manifest.txt in the folder, with a manifest); false with the
    // reason in error (also when a frame could not be written).
    bool finish(std::string& error);

    uint32_t framesWritten() const
    {
        return written_;
    }

private:
    struct Record
    {
        uint16_t kind = 0;
        std::vector<uint8_t> record;
        std::vector<uint8_t> points;
    };
    class Recorder;
    class MapFiles;

    void writeFrame(const sim::World& world);
    static void log(void* context, std::string_view message);

    std::string folder_;
    std::string writer_;
    std::string flightFile_;
    sim::GameFiles& files_;
    sim::FlightHost& host_;
    std::string manifestText_;
    std::unique_ptr<data::FrameManifest> manifest_;
    std::vector<bool> done_;

    scene::Scene scene_;
    std::unique_ptr<scene::FrameSnapshot> snapshot_;
    std::unique_ptr<scene::OverlayData> overlayData_;
    std::unique_ptr<scene::OverlayList> overlay_;
    scene::OverlayState worldEnd_{}; // the drawing state the world's last primitives left
    std::unique_ptr<MapFiles> mapFiles_;
    std::unique_ptr<render::classic::TerrainBlocks> blocks_;
    std::vector<uint8_t> modelBytes_; // the objects' models' files
    std::unique_ptr<render::classic::ObjectModels> models_;
    std::unique_ptr<render::classic::WorldDraw> draw_;
    std::vector<uint8_t> sun_;
    std::vector<uint8_t> target_; // the final picture
    std::vector<uint8_t> world_;  // the 3D world's picture
    std::vector<Record> records_;
    bool pending_ = false;
    std::string view_; // the manifest's view of the picture being written
    bool everyPicture_ = false;
    int32_t worldItems_ = 0;
    int32_t objectDetail_ = 0; // su27.ini's, else FSIM.LBB's
    std::string error_;
    std::string manifestOut_;
    uint32_t written_ = 0;
};

} // namespace reborn::app
