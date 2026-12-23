// A flight's classic smooth pictures (--pictures with --renderer classic-smooth, .claude/docs/app.md "The classic
// smooth pictures"): the flight run as headless, the classic frames written as --pictures writes them, and at the same
// pictures the original's OpenGL driver's picture of the same step (render-classic.md "Classic smooth: the picture
// drawn") drawn in a hidden window's GL and written beside them as RGB BMPs, with their manifest; the pictures shown as
// the 8-bit frame also converted on the CPU, for the test that the window shows them pixel for pixel.
#pragma once

#include "app/CommandLine.h"
#include "app/Display.h"
#include "app/FlightPictures.h"
#include "sim/HeadlessFlight.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reborn::app
{

class SmoothPictures final : public sim::PictureListener
{
public:
    // Over the flight's classic pictures (which write the frames); the smooth pictures into `folder`.
    SmoothPictures(FlightPictures& classic, std::string folder);
    ~SmoothPictures();

    // The hidden window (the options' context) and the renderers; false with the reason logged.
    bool open(const Options& options);

    void firstPicture(sim::World& world) override;
    void picture(sim::World& world) override;
    void pictureEnd(sim::World& world, bool coloursChanged) override;

    // After the flight: the manifests written (smooth.txt; smooth-frame.txt and smooth-8bit.txt for the pictures
    // shown as the 8-bit frame) and the summary logged; false with the reason in error (also when a picture could not
    // be drawn or written).
    bool finish(std::string& error);

private:
    FlightPictures& classic_;
    std::string folder_;
    Display display_;
    uint32_t seen_ = 0;
    bool onFrame_ = false;
    std::vector<uint8_t> rgba_;
    std::vector<uint64_t> colours_; // a bit per RGB: the colours of a picture counted
    std::string list_;              // smooth.txt
    std::string frameList_;         // smooth-frame.txt: those shown as the 8-bit frame, through GL
    std::string eightBitList_;      // smooth-8bit.txt: the same converted on the CPU
    std::string error_;
    uint32_t written_ = 0;
    uint32_t byGl_ = 0;
    uint32_t byFrame_ = 0;
    uint32_t kept_ = 0;
    uint32_t fewestColours_ = 0;
    uint32_t fewestStep_ = 0;
};

} // namespace reborn::app
