#include "app/ModernPictures.h"

#include "app/Capture.h"
#include "app/Files.h"
#include "data/Picture.h"
#include "platform/Platform.h"
#include "scene/FrameSnapshot.h"

#include <array>

namespace reborn::app
{

namespace
{
render::modern::Relief reliefOf(data::HillReliefSetting relief)
{
    using render::modern::Relief;
    switch (relief)
    {
    case data::HillReliefSetting::Off:
        return Relief::Off;
    case data::HillReliefSetting::Smooth:
        return Relief::Smooth;
    case data::HillReliefSetting::Fine:
        return Relief::Fine;
    case data::HillReliefSetting::Strong:
        return Relief::Strong;
    }
    return Relief::Off;
}

render::modern::Sea seaOf(data::SeaSetting setting)
{
    using render::modern::Sea;
    switch (setting)
    {
    case data::SeaSetting::Off:
        return Sea::Off;
    case data::SeaSetting::Soft:
        return Sea::Soft;
    case data::SeaSetting::Waves:
        return Sea::Waves;
    case data::SeaSetting::Strong:
        return Sea::Strong;
    }
    return Sea::Off;
}

render::modern::Smoke smokeOf(data::SmokeSetting setting)
{
    using render::modern::Smoke;
    switch (setting)
    {
    case data::SmokeSetting::Off:
        return Smoke::Off;
    case data::SmokeSetting::Soft:
        return Smoke::Soft;
    case data::SmokeSetting::Strong:
        return Smoke::Strong;
    }
    return Smoke::Off;
}

render::modern::GroundShadows groundShadowsOf(data::GroundShadowsSetting setting)
{
    using render::modern::GroundShadows;
    switch (setting)
    {
    case data::GroundShadowsSetting::Off:
        return GroundShadows::Off;
    case data::GroundShadowsSetting::Soft:
        return GroundShadows::Soft;
    case data::GroundShadowsSetting::Strong:
        return GroundShadows::Strong;
    }
    return GroundShadows::Off;
}
} // namespace

void setModernSettings(render::modern::ModernRenderer& modern, const FlightPictures& pictures,
                       const data::ProgramSettings& settings, const data::ProgramSettings* before)
{
    modern.setLook(settings.look == data::LookSetting::Flat ? render::modern::Look::Flat
                                                            : render::modern::Look::Smooth);
    modern.setFieldOfView(settings.fieldOfView);
    modern.setNightLights(settings.nightLights);
    modern.setFade(settings.detailFade);
    modern.setRenderScale(settings.renderScale);
    modern.setGroundDistance(settings.groundDistance);
    std::array<char, 512> problem{};
    if ((before == nullptr || before->hillRelief != settings.hillRelief) &&
        !modern.setRelief(reliefOf(settings.hillRelief), problem.data(), problem.size()))
    {
        platform::log((std::string("The relief of the hills cannot be drawn: ") + problem.data()).c_str());
    }
    problem.fill('\0');
    if ((before == nullptr || before->sea != settings.sea) &&
        !modern.setSea(seaOf(settings.sea), problem.data(), problem.size()))
    {
        platform::log((std::string("The look of the sea cannot be drawn: ") + problem.data()).c_str());
    }
    problem.fill('\0');
    if ((before == nullptr || before->smoke != settings.smoke) &&
        !modern.setSmoke(smokeOf(settings.smoke), problem.data(), problem.size()))
    {
        platform::log((std::string("The soft smoke cannot be drawn: ") + problem.data()).c_str());
    }
    problem.fill('\0');
    if ((before == nullptr || before->groundShadows != settings.groundShadows) &&
        !modern.setGroundShadows(groundShadowsOf(settings.groundShadows), problem.data(), problem.size()))
    {
        platform::log((std::string("The shadows on the ground cannot be drawn: ") + problem.data()).c_str());
    }
    // The objects' distance and detail; the cells' objects' detail the settings' or the game's.
    render::modern::ObjectSettings objects;
    objects.distance = settings.objectDistance;
    objects.detail = settings.detail;
    objects.cellDetail = settings.objectDetail == data::ProgramSettings::kObjectDetailGame ? pictures.objectDetail()
                                                                                           : settings.objectDetail;
    modern.setObjectSettings(objects);
}

bool gathersDraws(const Options& options)
{
    return options.gathering.empty() ? platform::drawsAreDear() : options.gathering == "on";
}

void setUpModern(render::modern::ModernRenderer& modern, const FlightPictures& pictures,
                 const data::ProgramSettings& settings, bool gathers)
{
    if (pictures.tables() != nullptr)
    {
        modern.setTables(*pictures.tables());
    }
    setModernSettings(modern, pictures, settings);
    modern.setMapFiles(pictures.mapFiles());
    modern.setOverlay(pictures.overlay(), pictures.overlayData());
    modern.setGathering(gathers, render::modern::ModernRenderer::kSmallDraw);
    // The kinds' models as the classic renderer read them (built into meshes here), the map's files of the cells'
    // objects.
    modern.setObjectModels(pictures.objectModels(), pictures.mapFiles());

    // The sun's picture: its frame indices and where they are drawn (a picture of runs has gaps), at its hot spot
    // (forms 1 and 2; form 0 has none, as the original draws it).
    const std::span<const uint8_t> sun = pictures.sunPicture();
    std::vector<uint8_t> bytes(sun.begin(), sun.end());
    data::Picture picture;
    if (bytes.empty() || picture.open(bytes) != data::PictureError::None)
    {
        modern.setSunPicture({});
        return;
    }
    const size_t pixels = size_t{picture.width()} * picture.height();
    std::vector<uint8_t> indices(pixels);
    std::vector<uint8_t> drawn(pixels);
    if (!picture.expand(indices, drawn))
    {
        modern.setSunPicture({});
        return;
    }
    render::modern::SunPicture given;
    given.indices = indices;
    given.drawn = drawn;
    given.width = picture.width();
    given.height = picture.height();
    const bool hot = picture.form() != data::PictureForm::Plain;
    given.hotX = hot ? picture.hotX() : 0;
    given.hotY = hot ? picture.hotY() : 0;
    modern.setSunPicture(given);
    modern.setSunMixed(true);
}

ModernPictures::ModernPictures(FlightPictures& classic, std::string folder)
    : classic_(classic), folder_(std::move(folder))
{
}

ModernPictures::~ModernPictures()
{
    if (made_)
    {
        modern_->destroy();
    }
    display_.close();
}

bool ModernPictures::open(const Options& options, const data::ProgramSettings& settings,
                          const std::string& manifestText)
{
    settings_ = settings;
    gathers_ = gathersDraws(options);
    countsDraws_ = !options.gathering.empty();
    if (options.windowWidth != 0)
    {
        width_ = options.windowWidth;
        height_ = options.windowHeight;
    }
    manifestText_ = manifestText;
    manifest_ = std::make_unique<data::FrameManifest>();
    if (manifest_->parse(manifestText_) != data::FrameManifestError::None)
    {
        platform::log((options.pictureSteps + ": the manifest cannot be read (line " +
                       std::to_string(manifest_->errorLine()) + ")")
                          .c_str());
        return false;
    }
    done_.assign(manifest_->count(), false);

    // A small hidden window for its GL context: the pictures are drawn off it at their own size.
    platform::WindowSettings window;
    window.context = options.glEs2 ? platform::GlContext::Es2 : platform::GlContext::Core33;
    window.title = "Su-27 Flanker Reborn: the modern pictures";
    window.width = 320;
    window.height = 240;
    window.hidden = true;
    window.resizable = false;
    window.samples = 0;
    window.swapInterval = platform::SwapInterval::Off;
    if (!display_.open(window, false))
    {
        return false;
    }
    if (options.packedDepth)
    {
        if (!display_.gl.features.packedDepthStencil)
        {
            platform::log("--packed-depth: this context has no depth packed with a stencil");
            return false;
        }
        display_.gl.features.stencilApart = false;
        platform::log("The pictures' depth: 24 bits, packed with the stencil");
    }
    modern_ = std::make_unique<render::modern::ModernRenderer>();
    if (options.smallOverlay)
    {
        modern_->setGroundCells(true);
        modern_->setOverlaySettings(render::modern::kSmallOverlay);
    }
    std::array<char, 1024> log{};
    if (!modern_->create(display_.gl, log.data(), log.size()))
    {
        platform::log((std::string("The modern renderer cannot be made: ") + log.data()).c_str());
        return false;
    }
    made_ = true;
    rgba_.resize(static_cast<size_t>(width_) * static_cast<size_t>(height_) * 4);
    list_ = "# The modern pictures of reborn (render/modern), " + std::to_string(width_) + " x " +
            std::to_string(height_) + ", the look " +
            (settings.look == data::LookSetting::Flat ? std::string("flat") : std::string("smooth")) + "\n";
    overlayList_ = "# The same with the 2D overlay\n";
    platform::log(("The modern pictures: " + std::to_string(width_) + " x " + std::to_string(height_) + ", the look " +
                   (settings.look == data::LookSetting::Flat ? "flat" : "smooth") + ", the field of view " +
                   (settings.fieldOfView == 0 ? std::string("the original's")
                                              : std::to_string(settings.fieldOfView) + " degrees"))
                      .c_str());
    return true;
}

void ModernPictures::firstPicture(sim::World& world)
{
    classic_.firstPicture(world);
}

void ModernPictures::picture(sim::World& world)
{
    classic_.picture(world);
}

void ModernPictures::pictureEnd(sim::World& world, bool coloursChanged)
{
    classic_.pictureEnd(world, coloursChanged);
    if (!made_ || !error_.empty())
    {
        return;
    }
    const scene::FrameSnapshot& snapshot = classic_.snapshot();
    // The pictures the classic frames are written at: the first picture of a step the manifest names, its view drawn.
    bool wanted = false;
    std::string_view view;
    for (size_t i = 0; i < manifest_->count(); ++i)
    {
        if (!done_[i] && manifest_->entry(i).step == snapshot.step && snapshot.viewDrawn)
        {
            done_[i] = true;
            wanted = true;
            view = manifest_->entry(i).view;
        }
    }
    if (!wanted)
    {
        return;
    }
    if (!setUp_)
    {
        setUpModern(*modern_, classic_, settings_, gathers_);
        setUp_ = true;
    }
    std::array<char, 64> name{};
    const size_t length = data::frameFileName(snapshot.step, view, name);
    const std::string file = std::string(name.data(), length > 4 ? length - 4 : length) + "-modern.bmp";
    // The world alone (compared with classic flat's world), then with the 2D overlay over it (compared with classic
    // flat's final picture in the overlay's pixels).
    const std::string overlayFile = file.substr(0, file.size() - 4) + "-overlay.bmp";
    std::string error;
    modern_->setBackground(classic_.background(), classic_.backgroundVersion());
    for (const bool withOverlay : {false, true})
    {
        if (withOverlay)
        {
            modern_->setOverlay(classic_.overlay(), classic_.overlayData());
        }
        else
        {
            modern_->setOverlay(nullptr, nullptr);
        }
        const std::string& picture = withOverlay ? overlayFile : file;
        if (!modern_->capture(snapshot, 0, width_, height_, rgba_))
        {
            error_ = picture + ": the modern picture cannot be drawn: the driver draws no picture off the window";
            return;
        }
        objectDraws_ += withOverlay ? 0 : modern_->report().objectDraws;
        if (!writeWholeFile(pathIn(folder_, picture), bmpFromBottomUpRgba(rgba_, width_, height_), error))
        {
            error_ = error;
            return;
        }
        std::string& list = withOverlay ? overlayList_ : list_;
        list += "step " + std::to_string(snapshot.step) + (view.empty() ? "" : " view " + std::string(view)) +
                " file " + picture + "\n";
    }
    ++written_;
}

bool ModernPictures::finish(std::string& error)
{
    if (!error_.empty())
    {
        error = error_;
        return false;
    }
    if (countsDraws_)
    {
        platform::log(("The objects' draws in " + std::to_string(written_) + " pictures: " +
                       std::to_string(objectDraws_) + ", the small ones " + (gathers_ ? "together" : "each by itself"))
                          .c_str());
    }
    return writeWholeFile(pathIn(folder_, "modern.txt"), std::vector<uint8_t>(list_.begin(), list_.end()), error) &&
           writeWholeFile(pathIn(folder_, "modern-overlay.txt"),
                          std::vector<uint8_t>(overlayList_.begin(), overlayList_.end()), error);
}

} // namespace reborn::app
