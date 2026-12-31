// The modern renderer in the program (.claude/docs/app.md "The modern picture", "The modern pictures"): set up from
// the flight's pictures (FSIM.LBB's tables, the sun's picture) and the settings (the look, the field of view); and a
// flight's modern pictures (--pictures with --renderer modern): the flight run as headless, the classic frames written
// as --pictures writes them, and at the same pictures the modern picture of the same snapshot drawn in a hidden
// window's GL at --size and written beside them as RGB BMPs (the world alone, and with the 2D overlay over it), with
// their manifests.
#pragma once

#include "app/CommandLine.h"
#include "app/Display.h"
#include "app/FlightPictures.h"
#include "data/FrameManifest.h"
#include "data/ProgramSettings.h"
#include "render/modern/ModernRenderer.h"
#include "sim/HeadlessFlight.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace reborn::app
{

// Whether the modern picture's small draws are put together: --gathering, else as this platform's drivers want it.
bool gathersDraws(const Options& options);
// The renderer given the flight's tables and sun's picture (once the first picture read them), the settings' look
// and field of view, and whether it puts the small draws together.
void setUpModern(render::modern::ModernRenderer& modern, const FlightPictures& pictures,
                 const data::ProgramSettings& settings, bool gathers);
// Of it what the settings alone change: from the next picture on. With the settings set `before`, the looks that need
// programs and textures of their own (the hills' and the sea's) are set only where they are others now: one that the
// graphics driver refused is not tried again at each change of another setting.
void setModernSettings(render::modern::ModernRenderer& modern, const FlightPictures& pictures,
                       const data::ProgramSettings& settings, const data::ProgramSettings* before = nullptr);

class ModernPictures final : public sim::PictureListener
{
public:
    // Over the flight's classic pictures (which write the frames); the modern pictures into `folder`.
    ModernPictures(FlightPictures& classic, std::string folder);
    ~ModernPictures();

    // The hidden window (the options' context), the renderer, the pictures' size (--size, else 640 x 480) and the
    // manifest's text; false with the reason logged.
    bool open(const Options& options, const data::ProgramSettings& settings, const std::string& manifestText);

    void firstPicture(sim::World& world) override;
    void picture(sim::World& world) override;
    void pictureEnd(sim::World& world, bool coloursChanged) override;

    // After the flight: the modern pictures' manifest (modern.txt) written; false with the reason in error (also when
    // a picture could not be drawn or written).
    bool finish(std::string& error);

    uint32_t written() const
    {
        return written_;
    }

private:
    FlightPictures& classic_;
    std::string folder_;
    data::ProgramSettings settings_{};
    Display display_;
    std::unique_ptr<render::modern::ModernRenderer> modern_;
    bool made_ = false;
    bool setUp_ = false;
    bool gathers_ = false;
    bool countsDraws_ = false; // --gathering given: the objects' draws logged, so that a comparison shows it at work
    int32_t width_ = 640;
    int32_t height_ = 480;
    std::string manifestText_;
    std::unique_ptr<data::FrameManifest> manifest_;
    std::vector<bool> done_;
    std::vector<uint8_t> rgba_;
    std::string list_;        // modern.txt: the world alone
    std::string overlayList_; // modern-overlay.txt: with the 2D overlay
    std::string error_;
    uint32_t written_ = 0;
    uint64_t objectDraws_ = 0; // of the pictures of the world alone
};

} // namespace reborn::app
