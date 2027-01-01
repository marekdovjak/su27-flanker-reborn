#include "ModernFlight.h"

#include "data/Picture.h"
#include "render/gl/Gl.h"
#include "render/modern/ModernRenderer.h"
#include "render/touch/TouchPainter.h"
#include "scene/FrameSnapshot.h"

#include <new>

namespace reborn::player
{

namespace
{
constexpr uint64_t kGroundBudgetUs = 6000; // of a picture, for the ground's building
constexpr uint32_t kNearChunks = 4;        // the map's regions around the camera, made before the flight is seen

// The draws of a picture, for the log.
uint32_t drawsCounted = 0;
decltype(render::gl::Functions::drawArrays) realArrays = nullptr;
decltype(render::gl::Functions::drawElements) realElements = nullptr;

void countDraws(render::gl::Functions& f)
{
    realArrays = f.drawArrays;
    realElements = f.drawElements;

    f.drawArrays = [](render::gl::GLenum mode, render::gl::GLint first, render::gl::GLsizei count)
    {
        ++drawsCounted;
        realArrays(mode, first, count);
    };

    f.drawElements =
        [](render::gl::GLenum mode, render::gl::GLsizei count, render::gl::GLenum type, const void* indices)
    {
        ++drawsCounted;
        realElements(mode, count, type, indices);
    };
}
} // namespace

namespace
{
unsigned long long (*bridgeClock)() = nullptr;
} // namespace

uint64_t (*rendererClock(unsigned long long (*microseconds)()))()
{
    bridgeClock = microseconds;
    return [] { return static_cast<uint64_t>(bridgeClock()); };
}

data::ProgramSettings phoneSettings()
{
    data::ProgramSettings settings;

    // The least of the menu's page GRAPHICS but for the world's sharpness, which is no detail (Marek, 2026-12-29).
    settings.groundDistance = 1;
    settings.objectDistance = 1;
    settings.detail = 1;

    // Of a mission flown, for its simulation and its picture alike; should it ever cost a phone too much, lower it here
    // for both (or object-detail in User\reborn.ini on the one phone).
    settings.objectDetail = 3;

    settings.antialiasing = 0;
    settings.nightLights = false;
    settings.detailFade = false;

    // The original's pictures alone, at most 32 a second, none made between them (Marek, 2026-12-29).
    settings.smooth = data::SmoothSetting::Off;
    settings.frameLimit = 0; // that pace is the limit here

    // The pictures come farther apart than on the other platforms and the samples are made after each; between two of
    // the game's own samples a line is as good as a curve at twice their rate.
    settings.soundLatency = 100;
    settings.soundInterpolation = data::SoundInterpolation::Linear;

    return settings;
}

// What draws, in the window's thread's memory.
struct ModernFlight::Drawing
{
    render::gl::Functions functions;
    render::modern::ModernRenderer modern;
    render::touch::TouchPainter touch;
};

ModernFlight::ModernFlight(render::classic::FlightPictures& pictures, sim::FlightHost& host,
                           const data::ProgramSettings& settings, bool alike)
    : pictures_(pictures), host_(host), settings_(settings), alike_(alike)
{
    follow_.setEaseMs(settings.outsideEase);
}

void ModernFlight::fail(std::string_view a, std::string_view b)
{
    errorLength_ = 0;

    for (const std::string_view part : {a, b})
    {
        for (const char c : part)
        {
            if (c == '\0')
            {
                break;
            }

            if (errorLength_ < error_.size())
            {
                error_[errorLength_++] = c == '\n' || c == '\r' ? ' ' : c;
            }
        }
    }
}

void ModernFlight::take(int64_t sinceStepUs, uint64_t nowUs)
{
    sinceStepUs_ = alike_ ? 0 : sinceStepUs;
    turnCamera(nowUs);
    fresh_ = true;

    if (!sunTaken_)
    {
        sunTaken_ = true;
        takeSun();
    }
}

void ModernFlight::again(int64_t sinceStepUs, uint64_t nowUs)
{
    sinceStepUs_ = sinceStepUs;
    turnCamera(nowUs);
}

// The picture's moment, and the outside view's camera on to it: the fingers' look eased, the numpad's steps followed,
// as reborn's window does at each refresh.
void ModernFlight::turnCamera(uint64_t nowUs)
{
    const double since = turnedUs_ != 0 && nowUs > turnedUs_ ? static_cast<double>(nowUs - turnedUs_) : 0.0;

    turnedUs_ = nowUs;
    nowUs_ = nowUs;

    if (alike_)
    {
        return;
    }

    if (look_ != nullptr)
    {
        look_->ease(since);
    }

    const scene::FrameSnapshot& latest = pictures_.snapshot();

    if (!latest.viewDrawn)
    {
        follow_.forget();
        lag_ = {};

        return;
    }

    lag_ = follow_.follow(static_cast<uint32_t>(latest.view), latest.camera.subject.id, latest.camera.outside, since);
}

// The sun's picture: its frame indices and where they are drawn (a picture of runs has gaps), at its hot spot.
void ModernFlight::takeSun()
{
    const std::span<const uint8_t> sun = pictures_.sunPicture();
    const std::span<uint8_t> bytes = sun.empty() ? std::span<uint8_t>() : host_.memory(sun.size());

    if (bytes.empty())
    {
        return;
    }

    for (size_t i = 0; i < sun.size(); ++i)
    {
        bytes[i] = sun[i];
    }

    data::Picture picture;

    if (picture.open(bytes) != data::PictureError::None)
    {
        return;
    }

    const size_t pixels = size_t{picture.width()} * picture.height();
    const std::span<uint8_t> indices = host_.memory(pixels);
    const std::span<uint8_t> drawn = host_.memory(pixels);

    if (indices.empty() || drawn.empty() || !picture.expand(indices, drawn))
    {
        return;
    }

    const bool hot = picture.form() != data::PictureForm::Plain;

    sunIndices_ = indices;
    sunDrawn_ = drawn;
    sunWidth_ = picture.width();
    sunHeight_ = picture.height();
    sunHotX_ = hot ? picture.hotX() : 0;
    sunHotY_ = hot ? picture.hotY() : 0;
}

ModernFlight::Times ModernFlight::takeTimes()
{
    const Times times = times_;

    times_ = {};

    return times;
}

void ModernFlight::describe(bridge::Path& line) const
{
    if (drawing_ == nullptr)
    {
        return;
    }

    const render::modern::DrawReport& report = drawing_->modern.report();
    const render::modern::OverlayReport& overlay = drawing_->modern.overlayReport();

    line.add("ground ").number(report.ground.chunksWanted - report.ground.chunksPending);
    line.add(" of ").number(report.ground.chunksWanted).add(" parts, models ");
    line.number(static_cast<uint32_t>(drawing_->modern.meshes().meshCount())).add(" and ");
    line.number(static_cast<uint32_t>(report.modelsWaiting)).add(" waiting, objects ");
    line.number(report.objects.listObjects + report.objects.cellObjects).add(" in ");
    line.number(static_cast<uint32_t>(report.objectDraws)).add(" draws, depth passes ");
    line.number(static_cast<uint32_t>(report.depthPasses)).add(", 2D items ");
    line.number(static_cast<uint32_t>(overlay.items)).add(" in ");
    line.number(static_cast<uint32_t>(overlay.draws + overlay.pictures)).add(" draws, all ");
    line.number(draws_).add(" draws");
}

bool ModernFlight::make(unsigned long long (*microseconds)())
{
    using render::modern::ModernRenderer;

    drawing_ = new (std::nothrow) Drawing();

    if (drawing_ == nullptr)
    {
        fail("no memory for the modern renderer");
        return false;
    }

    const char* missing = "";

    if (!render::gl::load(drawing_->functions, &missing))
    {
        fail("OpenGL ES 2.0 has no function ", missing);
        return false;
    }

    // The mirrors' and the scaled world's depth as the picture's own (ScreenGl::MakeDepth): never a stencil apart,
    // which EKA2L1 calls complete and then draws nothing with.
    drawing_->functions.features.stencilApart = false;
    countDraws(drawing_->functions);

    std::array<char, 160> log{};
    ModernRenderer& modern = drawing_->modern;

    modern.setOverlaySettings(render::modern::kSmallOverlay);

    if (!modern.create(drawing_->functions, log.data(), log.size(), ModernRenderer::Parts::Smooth))
    {
        fail("the modern renderer cannot be made: ", {log.data(), log.size()});
        return false;
    }

    if (!drawing_->touch.create(drawing_->functions, log.data(), log.size()))
    {
        fail("the controls' drawing cannot be made: ", {log.data(), log.size()});
        return false;
    }

    modern.setClock(rendererClock(microseconds));

    if (pictures_.tables() != nullptr)
    {
        modern.setTables(*pictures_.tables());
    }

    modern.setLook(render::modern::Look::Smooth);
    modern.setFieldOfView(settings_.fieldOfView);
    modern.setNightLights(settings_.nightLights);
    modern.setFade(settings_.detailFade && !alike_);
    modern.setRenderScale(settings_.renderScale);
    modern.setSmooth(alike_ || settings_.smooth == data::SmoothSetting::Off ? render::modern::SmoothWay::Off
                     : settings_.smooth == data::SmoothSetting::Interpolate ? render::modern::SmoothWay::Interpolate
                                                                            : render::modern::SmoothWay::Predict);
    modern.setGroundDistance(settings_.groundDistance);
    modern.setGroundBudget(kGroundBudgetUs);
    modern.setGroundWhole(alike_);

    render::modern::ObjectSettings objects;

    objects.distance = settings_.objectDistance;
    objects.detail = settings_.detail;
    objects.cellDetail = pictures_.objectDetail(); // the flight's own: what is seen is what can be hit
    modern.setObjectSettings(objects);
    modern.setMirrorsInTurn(!alike_);
    modern.setScreenSteps(alike_ ? 1 : 2);
    modern.setGroundCells(true); // the phones' chip is slow over corners
    modern.setMapFiles(pictures_.mapFiles());
    modern.setModelsAsNeeded(!alike_);

    // The phones' driver takes long over every draw.
    modern.setGathering(true, render::modern::ModernRenderer::kSmallDraw);
    modern.setObjectModels(pictures_.objectModels(), pictures_.mapFiles());
    modern.setOverlay(pictures_.overlay(), pictures_.overlayData());

    render::modern::SunPicture sun;

    sun.indices = sunIndices_;
    sun.drawn = sunDrawn_;
    sun.width = sunWidth_;
    sun.height = sunHeight_;
    sun.hotX = sunHotX_;
    sun.hotY = sunHotY_;
    modern.setSunPicture(sun);

    return true;
}

bool ModernFlight::draw(unsigned long long (*microseconds)(), unsigned depthBits, unsigned stencilBits,
                        const FlightShown& last)
{
    if (errorLength_ != 0 || (drawing_ == nullptr && !make(microseconds)))
    {
        return false;
    }

    times_.shown += last.shownUs;
    times_.waited += last.chipUs != 0 ? 1 : 0;
    times_.chip += last.chipUs;
    times_.memoryUsed = last.memoryUsed > times_.memoryUsed ? last.memoryUsed : times_.memoryUsed;
    times_.memoryAll = last.memoryAll != 0 ? last.memoryAll : times_.memoryAll;

    const unsigned long long from = microseconds();

    drawsCounted = 0;

    render::modern::ModernRenderer& modern = drawing_->modern;
    const scene::FrameSnapshot& snapshot = pictures_.snapshot();

    if (fresh_)
    {
        fresh_ = false;
        modern.takeFrame(snapshot);
    }

    if (!alike_)
    {
        modern.setPictureTime(nowUs_);
    }

    modern.setOutsideLook(look_ != nullptr && !alike_ ? look_->shown() : pictures_.outsideLook(), lag_);
    modern.setBackground(pictures_.background(), pictures_.backgroundVersion());
    modern.setDepthBits(static_cast<int32_t>(depthBits));
    modern.setStencilBits(static_cast<int32_t>(stencilBits));
    modern.draw(snapshot, sinceStepUs_, kScreenWidth, screenHeight());

    const unsigned long long world = microseconds();

    drawing_->touch.draw(shapes_, kScreenWidth, screenHeight());

    const unsigned long long end = microseconds();

    draws_ = drawsCounted;

    const render::modern::DrawReport& report = modern.report();
    const render::modern::GroundReport& ground = report.ground;
    const uint32_t made = ground.chunksWanted - ground.chunksPending;

    whole_ = report.modelsWaiting == 0 && (ground.chunksPending == 0 || made >= kNearChunks);
    ++times_.pictures;
    times_.orders += end - from;
    times_.longest = end - from > times_.longest ? end - from : times_.longest;
    times_.controls += end - world;

    const auto counted = [](int64_t us) { return us > 0 ? static_cast<uint64_t>(us) : uint64_t{0}; };

    times_.ground += counted(report.groundUs);
    times_.objects += counted(report.objectsUs);
    times_.passes += counted(report.passesUs);
    times_.overlay += counted(report.overlayUs);

    return true;
}

void ModernFlight::giveBack()
{
    if (drawing_ != nullptr)
    {
        drawing_->touch.destroy();
        drawing_->modern.destroy();
        delete drawing_;
        drawing_ = nullptr;
    }
}

bool drawFlight(void* flight, unsigned long long (*microseconds)(), unsigned depthBits, unsigned stencilBits,
                const FlightShown& last)
{
    return static_cast<ModernFlight*>(flight)->draw(microseconds, depthBits, stencilBits, last);
}

void endFlight(void* flight)
{
    static_cast<ModernFlight*>(flight)->giveBack();
}

} // namespace reborn::player
