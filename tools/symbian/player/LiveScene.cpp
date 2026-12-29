#include "LiveScene.h"

#include "ModernFlight.h"
#include "data/Picture.h"
#include "render/modern/ModernRenderer.h"
#include "scene/MenuScene.h"
#include "sim/World.h"

#include <new>

namespace reborn::player
{

namespace
{
// The modern picture as these phones draw it: the smooth look with its lights at night, the ground and the objects as
// far as the graphics chip and the memory have room for.
constexpr uint32_t kGroundDistance = 4;
constexpr uint32_t kObjectDistance = 2;
constexpr uint32_t kDetail = 8;
constexpr int32_t kCellDetail = 3;
constexpr uint64_t kGroundBudgetUs = 15000; // of a picture, for the ground's building
constexpr uint32_t kNearChunks = 4;         // the map's regions around the aircraft, made before the scene is seen
} // namespace

void LiveScene::QuietHost::log(std::string_view line)
{
    length_ = 0;
    for (; length_ < line.size() && length_ < text_.size(); ++length_)
    {
        text_[length_] = line[length_];
    }
}

std::span<uint8_t> LiveScene::QuietHost::memory(size_t size)
{
    uint8_t* const bytes = static_cast<uint8_t*>(io_.allocate(io_.context, static_cast<unsigned>(size)));
    if (bytes == nullptr)
    {
        return {};
    }
    for (size_t i = 0; i < size; ++i)
    {
        bytes[i] = 0;
    }
    return {bytes, size};
}

LiveScene::LiveScene(bridge::Io& io) : io_(io), files_(io_, io_.gameFolder), host_(io_) {}

LiveScene* LiveScene::load(bridge::Io& io, uint32_t msOfDay)
{
    void* const memory = io.allocate(io.context, static_cast<unsigned>(sizeof(LiveScene)));
    if (memory == nullptr)
    {
        return nullptr;
    }
    LiveScene* const scene = new (memory) LiveScene(io);
    scene->open(msOfDay);
    return scene;
}

void LiveScene::fail(std::string_view a, std::string_view b)
{
    errorLength_ = 0;
    for (const std::string_view part : {a, b})
    {
        for (const char c : part)
        {
            if (c != '\0' && errorLength_ < error_.size())
            {
                error_[errorLength_++] = c;
            }
        }
    }
}

void LiveScene::open(uint32_t msOfDay)
{
    bridge::Path path;
    path.folder(io_.gameFolder).add("MISSION\\").add(scene::kMenuSceneMission);
    const unsigned char* bytes = nullptr;
    unsigned size = 0;
    if (!io_.readFile(io_.context, path.text.data(), static_cast<unsigned>(path.length), &bytes, &size))
    {
        fail(path.view(), ": cannot be read");
        return;
    }
    const std::span<uint8_t> memory = host_.memory(size);
    for (size_t i = 0; i < memory.size(); ++i)
    {
        memory[i] = bytes[i];
    }
    if (!scene::setMenuScene(memory, msOfDay)) // in memory alone: the player's file stays as it is
    {
        fail(path.view(), ": not a mission");
        return;
    }
    setup_.path = scene::kMenuSceneMission;
    setup_.file = memory;
    setup_.keys = sim::startViewKeys("outside");
    setup_.joystickUse = sim::JoystickUse::Off;
    setup_.mirrors = sim::MirrorsUse::Off;
    using Pictures = render::classic::FlightPictures;
    pictures_.emplace(files_, host_, Pictures::PictureSize::Small);
    pictures_->keepForFrames(false);
    setup_.pictures = &*pictures_;
    run_.emplace(files_, setup_, host_);
    if (!run_->open())
    {
        fail(host_.last());
        run_->finish();
        return;
    }
    run_->world().player.side = 0; // no country's marking on it
    fail(pictures_->error());
}

bool LiveScene::step(uint32_t now)
{
    sim::FrameClock& clock = run_->world().frameClock;
    if (begun_ && static_cast<int32_t>(now - clock.nextDueMs) < 0)
    {
        return false;
    }
    begun_ = true;
    if (!run_->windowFrame(now))
    {
        fail("its mission has ended");
    }
    clock.present(now);
    if (!pictures_->error().empty())
    {
        fail(pictures_->error());
    }
    const scene::MenuSceneShot shot =
        scene::menuSceneShot(static_cast<float>(kScreenWidth), static_cast<float>(kScreenHeight), left_, right_);
    pictures_->setOutsideLook(shot.look);
    shown_ = pictures_->snapshot();
    scene::lightenMenuNight(shown_);
    moved_ = true;
    return true;
}

uint32_t LiveScene::wait(uint32_t now)
{
    if (!begun_)
    {
        return 0;
    }
    const int32_t left = static_cast<int32_t>(run_->world().frameClock.nextDueMs - now);
    return left > 0 ? static_cast<uint32_t>(left) : 0u;
}

void LiveScene::rested()
{
    run_->world().frameClock.dueFromNow = true;
}

int64_t LiveScene::timeMs()
{
    return run_->world().frameClock.timeMs;
}

LiveScene::Times LiveScene::takeTimes()
{
    const Times times = times_;
    times_ = {};
    return times;
}

void LiveScene::describe(bridge::Path& line) const
{
    if (modern_ == nullptr)
    {
        return;
    }
    const render::modern::DrawReport& report = modern_->report();
    line.add("ground ").number(report.ground.chunksWanted - report.ground.chunksPending);
    line.add(" of ").number(report.ground.chunksWanted).add(" parts, models ");
    line.number(static_cast<uint32_t>(modern_->meshes().meshCount())).add(" and ");
    line.number(static_cast<uint32_t>(report.modelsWaiting)).add(" waiting, objects ");
    line.number(report.objects.listObjects + report.objects.cellObjects).add(" in ");
    line.number(static_cast<uint32_t>(report.objectDraws)).add(" draws, passes ");
    line.number(static_cast<uint32_t>(report.depthPasses));
}

bool LiveScene::makeRenderer(const render::gl::Functions& gl, unsigned long long (*microseconds)())
{
    modern_ = new (std::nothrow) render::modern::ModernRenderer();
    if (modern_ == nullptr)
    {
        fail("no memory for the modern renderer");
        return false;
    }
    std::array<char, 160> log{};
    if (!modern_->create(gl, log.data(), log.size(), render::modern::ModernRenderer::Parts::SmoothWorld))
    {
        fail("the modern renderer cannot be made: ", {log.data(), log.size()});
        return false;
    }
    modern_->setClock(rendererClock(microseconds));
    if (pictures_->tables() != nullptr)
    {
        modern_->setTables(*pictures_->tables());
    }
    modern_->setLook(render::modern::Look::Smooth);
    modern_->setNightLights(true);
    modern_->setGroundDistance(kGroundDistance);
    modern_->setGroundBudget(kGroundBudgetUs);
    render::modern::ObjectSettings objects;
    objects.distance = kObjectDistance;
    objects.detail = kDetail;
    objects.cellDetail = kCellDetail;
    modern_->setObjectSettings(objects);
    modern_->setMapFiles(pictures_->mapFiles());
    modern_->setRange(scene::kMenuSceneNearest, scene::kMenuSceneFarthest);
    modern_->setModelsAsNeeded(true);
    modern_->setGathering(true);   // the phones' driver takes long over every draw
    modern_->setDepthShared(true); // and their chip draws in tiles
    modern_->setObjectModels(pictures_->objectModels(), pictures_->mapFiles());
    modern_->setOverlay(nullptr, nullptr); // no status line, no instruments
    setSun();
    return true;
}

// The sun's picture: its frame indices and where they are drawn, at its hot spot.
void LiveScene::setSun()
{
    const std::span<const uint8_t> sun = pictures_->sunPicture();
    const std::span<uint8_t> bytes = host_.memory(sun.size() + 1); // (opened, it may be changed)
    if (sun.empty() || bytes.empty())
    {
        return;
    }
    for (size_t i = 0; i < sun.size(); ++i)
    {
        bytes[i] = sun[i];
    }
    data::Picture picture;
    if (picture.open(bytes.first(sun.size())) != data::PictureError::None)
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
    render::modern::SunPicture given;
    given.indices = indices;
    given.drawn = drawn;
    given.width = picture.width();
    given.height = picture.height();
    given.hotX = hot ? picture.hotX() : 0;
    given.hotY = hot ? picture.hotY() : 0;
    modern_->setSunPicture(given);
}

bool LiveScene::draw(const render::gl::Functions& gl, unsigned long long (*microseconds)(), unsigned depthBits,
                     unsigned stencilBits)
{
    if (errorLength_ != 0 || (modern_ == nullptr && !makeRenderer(gl, microseconds)))
    {
        return false;
    }
    moved_ = false;
    const unsigned long long from = microseconds();
    const scene::MenuSceneShot shot =
        scene::menuSceneShot(static_cast<float>(kScreenWidth), static_cast<float>(kScreenHeight), left_, right_);
    modern_->setOutsideLook(shot.look);
    modern_->setAxis(shot.axis);
    modern_->setDepthBits(static_cast<int32_t>(depthBits));
    modern_->setStencilBits(static_cast<int32_t>(stencilBits));
    modern_->draw(shown_, 0, kScreenWidth, kScreenHeight);
    const render::modern::DrawReport& report = modern_->report();
    const render::modern::GroundReport& ground = report.ground;
    whole_ = whole_ || (report.modelsWaiting == 0 && ground.chunksWanted != 0 &&
                        (ground.chunksPending == 0 || ground.chunksWanted - ground.chunksPending >= kNearChunks));
    const unsigned long long took = microseconds() - from;
    ++times_.pictures;
    times_.all += took;
    times_.longest = took > times_.longest ? took : times_.longest;
    const auto counted = [](int64_t us) { return us > 0 ? static_cast<uint64_t>(us) : uint64_t{0}; };
    times_.ground += counted(report.groundUs);
    times_.objects += counted(report.objectsUs);
    times_.passes += counted(report.passesUs);
    return true;
}

void LiveScene::giveBack()
{
    if (modern_ != nullptr)
    {
        modern_->destroy();
        delete modern_;
        modern_ = nullptr;
        moved_ = true;
    }
}

} // namespace reborn::player
