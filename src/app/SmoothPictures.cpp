#include "app/SmoothPictures.h"

#include "app/Capture.h"
#include "app/Files.h"
#include "data/FrameManifest.h"
#include "platform/Platform.h"
#include "render/classic/SmoothPicture.h"
#include "scene/FrameSnapshot.h"

#include <array>

namespace reborn::app
{
namespace
{
using Shown = render::classic::FlightPictures::SmoothShown;
constexpr int32_t kWidth = FlightPictures::kWidth;
constexpr int32_t kHeight = FlightPictures::kHeight;
} // namespace

SmoothPictures::SmoothPictures(FlightPictures& classic, std::string folder)
    : classic_(classic), folder_(std::move(folder))
{
}

SmoothPictures::~SmoothPictures()
{
    display_.close();
}

bool SmoothPictures::open(const Options& options)
{
    if (!classic_.drawSmoothAtSteps(true))
    {
        platform::log(classic_.error().c_str());
        return false;
    }

    // A small hidden window for its GL context: the pictures are drawn off it, in the original's window's size.
    platform::WindowSettings window;

    window.context = options.glEs2 ? platform::GlContext::Es2 : platform::GlContext::Core33;
    window.title = "Su-27 Flanker Reborn: classic smooth's pictures";
    window.width = 320;
    window.height = 240;
    window.hidden = true;
    window.resizable = false;
    window.samples = 0;
    window.swapInterval = platform::SwapInterval::Off;

    if (!display_.open(window, true) || !display_.makeSmooth())
    {
        return false;
    }

    rgba_.resize(static_cast<size_t>(kWidth) * kHeight * 4);
    colours_.resize((size_t{1} << 24) / 64);
    list_ = "# Classic smooth's pictures of reborn (render/classic), 640 x 480\n";
    frameList_ = "# Those shown as the 8-bit frame, drawn through GL\n";
    eightBitList_ = "# The same 8-bit frames through their palette, converted on the CPU\n";
    platform::log("Classic smooth's pictures: 640 x 480");

    return true;
}

void SmoothPictures::firstPicture(sim::World& world)
{
    classic_.firstPicture(world);
}

void SmoothPictures::picture(sim::World& world)
{
    classic_.picture(world);
}

void SmoothPictures::pictureEnd(sim::World& world, bool coloursChanged)
{
    classic_.pictureEnd(world, coloursChanged);

    if (!error_.empty() || classic_.smoothVersion() == seen_)
    {
        return;
    }

    // A smooth picture made at this picture: one the manifest names (its frame written beside it, by its name).
    seen_ = classic_.smoothVersion();

    const scene::FrameSnapshot& snapshot = classic_.snapshot();
    const std::string_view view = classic_.frameView();
    std::array<char, 64> name{};
    const size_t length = data::frameFileName(snapshot.step, view, name);
    const std::string stem(name.data(), length > 4 ? length - 4 : length);
    const std::string file = stem + "-smooth.bmp";
    const std::string line =
        "step " + std::to_string(snapshot.step) + (view.empty() ? "" : " view " + std::string(view)) + " file ";
    const Shown shown = classic_.smoothShown();

    if (shown == Shown::Gl && classic_.smoothPicture() != nullptr)
    {
        display_.smooth.draw(*classic_.smoothPicture());
        onFrame_ = false;
        ++byGl_;
    }
    else if (shown == Shown::Frame)
    {
        display_.presenter.setPicture(classic_.smoothFrame(), kWidth, kHeight);
        display_.presenter.setPalette(classic_.palette());
        onFrame_ = true;
        ++byFrame_;
    }
    else
    {
        ++kept_; // the picture shown before stays
    }

    if (!(onFrame_ ? display_.presenter.capture(rgba_) : display_.smooth.capture(rgba_)))
    {
        error_ = file + ": classic smooth's picture cannot be drawn: the driver draws no picture off the window";
        return;
    }

    std::string error;

    if (!writeWholeFile(pathIn(folder_, file), bmpFromBottomUpRgba(rgba_, kWidth, kHeight), error))
    {
        error_ = error;
        return;
    }

    list_ += line + file + "\n";

    if (!onFrame_)
    {
        // Its colours counted: a picture drawn wholly in one colour would be a picture that drew nothing.
        for (uint64_t& word : colours_)
        {
            word = 0;
        }

        uint32_t colours = 0;

        for (size_t i = 0; i + 3 < rgba_.size(); i += 4)
        {
            const uint32_t rgb = uint32_t{rgba_[i]} << 16 | uint32_t{rgba_[i + 1]} << 8 | rgba_[i + 2];
            uint64_t& word = colours_[rgb / 64];
            const uint64_t bit = uint64_t{1} << (rgb % 64);

            colours += (word & bit) == 0 ? 1u : 0u;
            word |= bit;
        }

        if (byGl_ + kept_ == 1 || colours < fewestColours_)
        {
            fewestColours_ = colours;
            fewestStep_ = snapshot.step;
        }
    }
    else
    {
        // The 8-bit frame through its palette on the CPU, bottom row first as GL reads: what the window must show.
        const std::span<const uint8_t> frame = classic_.smoothFrame();
        const data::FramePalette& palette = classic_.palette();
        std::vector<uint8_t> converted(rgba_.size());

        for (int32_t y = 0; y < kHeight; ++y)
        {
            for (int32_t x = 0; x < kWidth; ++x)
            {
                const data::Rgb c = palette[frame[static_cast<size_t>(kHeight - 1 - y) * kWidth + x]];
                uint8_t* out = converted.data() + (static_cast<size_t>(y) * kWidth + x) * 4;

                out[0] = c.r;
                out[1] = c.g;
                out[2] = c.b;
                out[3] = 255;
            }
        }

        const std::string eightBit = stem + "-smooth-8bit.bmp";

        if (!writeWholeFile(pathIn(folder_, eightBit), bmpFromBottomUpRgba(converted, kWidth, kHeight), error))
        {
            error_ = error;
            return;
        }

        frameList_ += line + file + "\n";
        eightBitList_ += line + eightBit + "\n";
    }

    ++written_;
}

bool SmoothPictures::finish(std::string& error)
{
    if (!error_.empty())
    {
        error = error_;
        return false;
    }

    if (!writeWholeFile(pathIn(folder_, "smooth.txt"), std::vector<uint8_t>(list_.begin(), list_.end()), error) ||
        !writeWholeFile(pathIn(folder_, "smooth-frame.txt"), std::vector<uint8_t>(frameList_.begin(), frameList_.end()),
                        error) ||
        !writeWholeFile(pathIn(folder_, "smooth-8bit.txt"),
                        std::vector<uint8_t>(eightBitList_.begin(), eightBitList_.end()), error))
    {
        return false;
    }

    platform::log(("Wrote " + std::to_string(written_) + " classic smooth pictures into " + folder_ +
                   " (smooth.txt): " + std::to_string(byGl_) + " drawn by GL, " + std::to_string(byFrame_) +
                   " the 8-bit frame, " + std::to_string(kept_) + " kept; the fewest colours of a GL picture " +
                   std::to_string(fewestColours_) + " (step " + std::to_string(fewestStep_) + ")")
                      .c_str());

    return true;
}

} // namespace reborn::app
