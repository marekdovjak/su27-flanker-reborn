// The pictures of a flight in reborn: render/classic's FlightPictures (the scene, the 2D overlay, the classic world
// drawn; at the steps a manifest names, with --pictures and --headless, written as recorded frames) with the
// program's files and log (.claude/docs/app.md "The flight's pictures"); in a window every picture drawn, for the
// frame presenter (app.md "A flight in the window").
#pragma once

#include "render/classic/FlightPictures.h"
#include "sim/HeadlessFlight.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reborn::app
{

class FlightPictures final : public sim::PictureListener, private render::classic::PictureFiles
{
public:
    static constexpr uint16_t kWidth = render::classic::FlightPictures::kWidth;
    static constexpr uint16_t kHeight = render::classic::FlightPictures::kHeight;

    // The frames written into `folder` at the manifest's steps (none without one); the game's files for FSIM.LBB's
    // tables.
    FlightPictures(std::string folder, std::string writer, std::string flightFile, sim::GameFiles& files,
                   sim::FlightHost& host);

    // The manifest's text (data's FrameManifest); false with the reason in error.
    bool setSteps(const std::string& manifestText, std::string& error);

    void firstPicture(sim::World& world) override
    {
        pictures_.firstPicture(world);
    }

    void picture(sim::World& world) override
    {
        pictures_.picture(world);
    }

    void pictureEnd(sim::World& world, bool coloursChanged) override
    {
        pictures_.pictureEnd(world, coloursChanged);
    }

    // Every picture drawn (a window's flight while classic flat is shown), not only those the manifest names.
    void drawEveryPicture(bool every = true)
    {
        pictures_.drawEveryPicture(every);
    }

    // The look over the outside view given before a frame and read back after it (render/classic's
    // FlightPictures::setOutsideLook).
    void setOutsideLook(const scene::OutsideLook& look)
    {
        pictures_.setOutsideLook(look);
    }

    scene::OutsideLook outsideLook() const
    {
        return pictures_.outsideLook();
    }

    // The map's cursor and click (render/classic's FlightPictures::setMapPointer); the map's or the clock's kept
    // picture and its version (FlightPictures::background).
    void setMapPointer(int32_t x, int32_t y, bool click)
    {
        pictures_.setMapPointer(x, y, click);
    }

    std::span<const uint8_t> background() const
    {
        return pictures_.background();
    }

    uint32_t backgroundVersion() const
    {
        return pictures_.backgroundVersion();
    }

    // Classic smooth's pictures (render/classic's FlightPictures::drawSmooth, drawSmoothAtSteps, smoothShown, ...).
    bool drawSmooth(bool every = true)
    {
        return pictures_.drawSmooth(every);
    }

    bool drawSmoothAtSteps(bool steps = true)
    {
        return pictures_.drawSmoothAtSteps(steps);
    }

    render::classic::FlightPictures::SmoothShown smoothShown() const
    {
        return pictures_.smoothShown();
    }

    const render::classic::SmoothPicture* smoothPicture() const
    {
        return pictures_.smoothPicture();
    }

    std::span<const uint8_t> smoothFrame() const
    {
        return pictures_.smoothFrame();
    }

    uint32_t smoothVersion() const
    {
        return pictures_.smoothVersion();
    }

    bool drawLatestSmooth(const sim::World& world)
    {
        return pictures_.drawLatestSmooth(world);
    }

    // The latest picture drawn now if it was not when it was made (render/classic's FlightPictures::drawLatest).
    bool drawLatest(const sim::World& world)
    {
        return pictures_.drawLatest(world);
    }

    bool latestDrawn() const
    {
        return pictures_.latestDrawn();
    }

    // The latest frame snapshot (after the first picture) and the picture's tables (null before).
    const scene::FrameSnapshot& snapshot() const
    {
        return pictures_.snapshot();
    }

    const data::PictureTables* tables() const
    {
        return pictures_.tables();
    }

    // The 2D overlay's list of the latest picture and its data (render/classic's FlightPictures::overlay).
    const scene::OverlayList* overlay() const
    {
        return pictures_.overlay();
    }

    const scene::OverlayData* overlayData() const
    {
        return pictures_.overlayData();
    }

    // The sun's picture mapped (empty before the first picture or without it).
    sim::MapFiles* mapFiles() const
    {
        return pictures_.mapFiles();
    }

    std::span<const uint8_t> sunPicture() const
    {
        return pictures_.sunPicture();
    }

    // The objects' kinds and models and the cells' objects' detail of the game (null before).
    const scene::ObjectModels* objectModels() const
    {
        return pictures_.objectModels();
    }

    int32_t objectDetail() const
    {
        return pictures_.objectDetail();
    }

    // The last picture drawn (kWidth x kHeight frame indices) and the frame's palette after its end.
    std::span<const uint8_t> frame() const
    {
        return pictures_.frame();
    }

    const data::FramePalette& palette() const
    {
        return pictures_.palette();
    }

    // The step whose state the last picture drew (the trace's number of the last step run before it).
    uint32_t step() const
    {
        return pictures_.step();
    }

    // The last picture drawn written as a frame (its 8-bit picture, its palette, the scene's inputs; no world's
    // picture, no primitives) at the path; false with the reason in error.
    bool writeShownFrame(const sim::World& world, const std::string& path, std::string& error);
    // The latest picture (drawn now if it was not) as a whole frame (the world's picture and the primitives, as
    // --pictures writes them) into `bytes`; false with the reason in error (the flight goes on).
    bool latestFrame(const sim::World& world, std::vector<uint8_t>& bytes, std::string& error);

    // What failed so far (the overlay's data, the renderer's tables, a frame not written); empty: nothing.
    const std::string& error()
    {
        error_ = std::string(pictures_.error());
        return error_;
    }

    // After the flight: the frames' manifest and digests written (with a manifest); false with the reason in error
    // (also when a frame could not be written).
    bool finish(std::string& error);

    uint32_t framesWritten() const
    {
        return pictures_.framesWritten();
    }

    std::string_view frameView() const
    {
        return pictures_.frameView();
    }

private:
    bool write(std::string_view name, std::span<const uint8_t> bytes) override;

    std::string folder_;
    std::string writer_;
    std::string flightFile_;
    render::classic::FlightPictures pictures_;
    std::string error_;
};

} // namespace reborn::app
