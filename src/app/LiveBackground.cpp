#include "app/LiveBackground.h"

#include "app/Files.h"
#include "app/Flight.h"
#include "app/FlightPictures.h"
#include "app/ModernPictures.h"
#include "platform/Platform.h"
#include "render/modern/ModernRenderer.h"
#include "scene/FrameSnapshot.h"
#include "scene/OutsideLook.h"
#include "sim/World.h"

#include <array>
#include <atomic>
#include <ctime>
#include <string>
#include <thread>
#include <vector>

namespace reborn::app
{

namespace
{
constexpr const char* kMission = "T_FTOFF.MIS"; // one Su-27, its engines running, at the start of its runway
constexpr size_t kClockAt = 8;                  // the file's u32: the time of day in 1/16 s
constexpr size_t kBareKindAt = 17;              // the head's "bare kind" flag: the display aircraft's own paint
constexpr int64_t kDayMs = 24 * 60 * 60 * 1000;

// The view, in degrees and in parts of the original's distance: from ahead and to the left, low.
constexpr double kHeading = -72.0;
constexpr double kPitch = -12.0;
constexpr double kDistance = 0.59;
constexpr double kFarthest = 1.6;
// The aircraft seen so, in parts of the picture's height at kDistance: its width with some air, and how far its middle
// lies left of the view's axis.
constexpr float kWide = 0.98f;
constexpr float kLeftOfAxis = 0.095f;

constexpr uint64_t kComesInMs = 700;
constexpr uint64_t kClockLookedAtMs = 5000;
constexpr int64_t kMostBehindMs = 90 * 1000; // a sleep, or the clock of the device set
constexpr uint64_t kLeastLifeMs = 60 * 1000; // a mission that ends sooner is not begun again

constexpr uint32_t kNearChunks = 4;        // the map's regions around the aircraft, made before the scene is seen
constexpr uint32_t kSettling = 60;         // pictures first not measured: the ground comes in parts, the models once
constexpr uint32_t kMeasured = 45;         // pictures
constexpr uint64_t kSlowPictureUs = 50000; // on average: fewer than 20 a second

// The game's nights are darker than an aircraft can be seen in: this one has a moon and the airfield's lamps, the light
// on the objects never below these, the sky's and the ground's colours lightened together until their mean is this
// (0..255). From dusk to dawn alone: the day is above all of them.
constexpr int16_t kNightAmbient = 5600;
constexpr int16_t kNightLight = 9800;
constexpr int32_t kNightMean = 24;
constexpr size_t kDayFirst = 170; // the frame's colours that darken with the time of day
constexpr size_t kDayLast = 223;

void lightenNight(scene::FrameSnapshot& snapshot)
{
    sim::TimeOfDayState& day = snapshot.timeOfDay;
    day.ambient = day.ambient < kNightAmbient ? kNightAmbient : day.ambient;
    day.sunLight = day.sunLight < kNightLight ? kNightLight : day.sunLight;
    int32_t sum = 0;
    for (size_t i = kDayFirst; i < kDayLast; ++i)
    {
        const data::Rgb& colour = snapshot.palette[i];
        sum += colour.r + colour.g + colour.b;
    }
    constexpr int32_t kWanted = kNightMean * 3 * static_cast<int32_t>(kDayLast - kDayFirst);
    if (sum <= 0 || sum >= kWanted)
    {
        return;
    }
    const auto lighter = [sum](uint8_t part)
    {
        const int32_t value = part * kWanted / sum;
        return static_cast<uint8_t>(value > 255 ? 255 : value);
    };
    for (size_t i = kDayFirst; i < kDayLast; ++i)
    {
        data::Rgb& colour = snapshot.palette[i];
        colour = {lighter(colour.r), lighter(colour.g), lighter(colour.b)};
    }
}

int64_t deviceMsOfDay()
{
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    return ((local.tm_hour * 60 + local.tm_min) * 60 + local.tm_sec) * int64_t{1000};
}

// The run's memory; its log only for a scene that cannot be loaded.
class QuietHost final : public sim::FlightHost
{
public:
    void log(std::string_view line) override
    {
        last = line;
    }
    std::span<uint8_t> memory(size_t size) override
    {
        blocks_.push_back(std::make_unique<uint8_t[]>(size));
        return {blocks_.back().get(), size};
    }
    std::string last;

private:
    std::vector<std::unique_ptr<uint8_t[]>> blocks_;
};
} // namespace

struct LiveBackground::Scene
{
    explicit Scene(const std::string& folder) : files(folder) {}

    FolderFiles files;
    QuietHost host;
    std::string path;
    std::vector<uint8_t> bytes;
    sim::FlightSetup setup;
    std::unique_ptr<FlightPictures> pictures;
    std::unique_ptr<sim::FlightRun> run;
    std::string error;
    bool first = true;

    void open(int64_t msOfDay)
    {
        if (!readWholeFile(path, bytes, error))
        {
            return;
        }
        if (bytes.size() <= kBareKindAt)
        {
            error = path + ": not a mission";
            return;
        }
        // In memory alone: the player's file stays as it is.
        const uint32_t clock = static_cast<uint32_t>(msOfDay * 16 / 1000);
        for (size_t i = 0; i < 4; ++i)
        {
            bytes[kClockAt + i] = static_cast<uint8_t>(clock >> (8 * i));
        }
        bytes[kBareKindAt] = 0; // the common Su-27: the display one has a flag in its paint
        setup.path = path;
        setup.file = bytes;
        setup.keys = sim::startViewKeys("outside");
        setup.joystickUse = sim::JoystickUse::Off;
        setup.mirrors = sim::MirrorsUse::Off;
        pictures = std::make_unique<FlightPictures>("", "", kMission, files, host);
        setup.pictures = pictures.get();
        run = std::make_unique<sim::FlightRun>(files, setup, host);
        if (!run->open())
        {
            error = host.last;
            run->finish();
        }
        else
        {
            run->world().player.side = 0; // no country's marking on it
            error = pictures->error();
        }
    }
};

struct LiveBackground::Parts
{
    std::unique_ptr<Scene> scene;   // the one shown
    std::unique_ptr<Scene> loading; // by the thread, until `loaded`
    std::thread thread;
    std::atomic<bool> loaded{false};
    std::unique_ptr<render::modern::ModernRenderer> modern;
    scene::FrameSnapshot shown; // the scene's latest picture, its night lightened

    Options options;
    data::ProgramSettings settings;
    std::optional<int> minute;
    bool gaveUp = false;
    uint64_t startedUs = 0;
    uint64_t shownFrom = 0;
    bool near = false; // the ground around the aircraft is made: the scene comes in from then on
    uint64_t sceneFrom = 0;
    uint64_t clockLookedAt = 0;
    uint32_t settling = 0;
    uint32_t measured = 0;
    uint64_t measuredUs = 0;

    void join()
    {
        if (thread.joinable())
        {
            thread.join();
        }
    }
};

LiveBackground::LiveBackground() : parts_(std::make_unique<Parts>()) {}

LiveBackground::~LiveBackground()
{
    parts_->join();
}

void LiveBackground::start(const Options& options, const data::ProgramSettings& settings, std::optional<int> minute)
{
    if (parts_->gaveUp || parts_->scene != nullptr || parts_->loading != nullptr)
    {
        return;
    }
    setSettings(settings);
    load(options, minute);
}

void LiveBackground::setSettings(const data::ProgramSettings& settings)
{
    Parts& p = *parts_;
    p.settings = settings;
    p.settings.fieldOfView = 0; // the picture is composed for the original's
    if (p.modern != nullptr && p.scene != nullptr)
    {
        setModernSettings(*p.modern, *p.scene->pictures, p.settings);
    }
}

void LiveBackground::load(const Options& options, std::optional<int> minute)
{
    Parts& p = *parts_;
    p.join();
    p.options = options;
    p.minute = minute;
    p.startedUs = platform::microseconds();
    p.loading = std::make_unique<Scene>(options.gameFolder);
    p.loading->path = pathIn(pathIn(options.gameFolder, "MISSION"), kMission);
    p.loaded = false;
    const int64_t ms = minute ? *minute * int64_t{60000} : deviceMsOfDay();
    p.thread = std::thread(
        [&p, ms]()
        {
            p.loading->open(ms);
            p.loaded = true;
        });
}

void LiveBackground::wait()
{
    parts_->join();
}

void LiveBackground::stop()
{
    Parts& p = *parts_;
    p.join();
    dropGl();
    p.loading.reset();
    p.scene.reset();
}

void LiveBackground::dropGl()
{
    Parts& p = *parts_;
    if (p.modern != nullptr)
    {
        p.modern->destroy();
        p.modern.reset();
    }
}

void LiveBackground::makeGl(const render::gl::Functions& gl)
{
    Parts& p = *parts_;
    if (p.scene != nullptr && makeModern(gl, *p.scene))
    {
        p.near = false; // comes in again once its ground is there
    }
}

bool LiveBackground::makeModern(const render::gl::Functions& gl, Scene& scene)
{
    Parts& p = *parts_;
    if (p.modern == nullptr)
    {
        p.modern = std::make_unique<render::modern::ModernRenderer>();
        std::array<char, 1024> log{};
        if (!p.modern->create(gl, log.data(), log.size()))
        {
            p.modern.reset();
            giveUp(log.data());
            return false;
        }
        p.settling = 0;
        p.measured = 0;
        p.measuredUs = 0;
    }
    setUpModern(*p.modern, *scene.pictures, p.settings);
    p.modern->setOverlay(nullptr, nullptr); // no status line, no instruments
    return true;
}

void LiveBackground::giveUp(const char* why)
{
    platform::log((std::string("The menu's live background is off: ") + why).c_str());
    stop();
    parts_->gaveUp = true;
}

void LiveBackground::take(const render::gl::Functions& gl, uint64_t now)
{
    Parts& p = *parts_;
    p.join();
    if (!p.loading->error.empty())
    {
        giveUp(p.loading->error.c_str());
        return;
    }
    const uint64_t loadedUs = platform::microseconds();
    // The renderer keeps pointers into the scene before until it has the new one's.
    if (!makeModern(gl, *p.loading))
    {
        return;
    }
    p.scene = std::move(p.loading);
    p.sceneFrom = now;
    p.near = false;
    p.clockLookedAt = now;
    platform::log(("The menu's live background: loaded in " + std::to_string((loadedUs - p.startedUs) / 1000) +
                   " ms, its models made in " + std::to_string((platform::microseconds() - loadedUs) / 1000) + " ms")
                      .c_str());
}

bool LiveBackground::refresh(const render::gl::Functions& gl, uint64_t now)
{
    Parts& p = *parts_;
    if (p.loading != nullptr && p.loaded)
    {
        take(gl, now);
    }
    if (p.scene == nullptr)
    {
        return false;
    }
    Scene& scene = *p.scene;
    sim::FrameClock& clock = scene.run->world().frameClock;
    if (!p.minute && p.loading == nullptr && now - p.clockLookedAt >= kClockLookedAtMs)
    {
        p.clockLookedAt = now;
        int64_t behind = (deviceMsOfDay() - clock.timeMs) % kDayMs;
        behind = behind < 0 ? behind + kDayMs : behind;
        if (behind > kMostBehindMs && behind < kDayMs - kMostBehindMs)
        {
            load(p.options, std::nullopt); // the scene shown stays until the other one is there
        }
    }
    const uint32_t ms = static_cast<uint32_t>(now);
    if (!scene.first && static_cast<int32_t>(ms - clock.nextDueMs) < 0)
    {
        return !p.near || now - p.shownFrom < kComesInMs;
    }
    scene.first = false;
    const bool goesOn = scene.run->windowFrame(ms);
    clock.present(ms);
    if (!goesOn && p.loading == nullptr)
    {
        if (now - p.sceneFrom < kLeastLifeMs)
        {
            giveUp("its mission has ended");
            return true;
        }
        load(p.options, p.minute);
    }
    return true;
}

float LiveBackground::shown(uint64_t now) const
{
    if (parts_->scene == nullptr || (!parts_->near && !parts_->minute))
    {
        return 0.0f;
    }
    const uint64_t since = now - parts_->shownFrom;
    return parts_->minute || since >= kComesInMs ? 1.0f : static_cast<float>(since) / static_cast<float>(kComesInMs);
}

void LiveBackground::draw(int32_t width, int32_t height, const Room& room, int32_t depthBits, int32_t stencilBits,
                          bool whole)
{
    Parts& p = *parts_;
    if (p.scene == nullptr)
    {
        return;
    }
    // Farther away where the room is narrower than the aircraft, and the aircraft's middle in the room's.
    const float needs = kWide * static_cast<float>(height);
    const float has = room.right - room.left;
    double farther = has > 0.0f && has < needs ? static_cast<double>(needs / has) : 1.0;
    farther = farther * kDistance > kFarthest ? kFarthest / kDistance : farther;
    scene::OutsideLook look;
    look.heading = kHeading / 360.0 * scene::kAngleTurn;
    look.pitch = kPitch / 360.0 * scene::kAngleTurn;
    look.zoom = kDistance * farther;
    p.scene->pictures->setOutsideLook(look);
    p.modern->setOutsideLook(look);
    p.modern->setAxis((room.left + room.right - static_cast<float>(width)) / 2.0f +
                      kLeftOfAxis * static_cast<float>(height) / static_cast<float>(farther));
    p.modern->setDepthBits(depthBits);
    p.modern->setStencilBits(stencilBits);
    p.modern->setGroundWhole(whole);
    p.shown = p.scene->pictures->snapshot();
    lightenNight(p.shown);
    p.modern->draw(p.shown, 0, width, height);
    // The ground comes a part a picture, the nearest first: seen once what lies around the aircraft is there.
    const render::modern::GroundReport& ground = p.modern->report().ground;
    if (!p.near && ground.chunksWanted != 0 &&
        (ground.chunksPending == 0 || ground.chunksWanted - ground.chunksPending >= kNearChunks))
    {
        p.near = true;
        p.shownFrom = platform::milliseconds();
        platform::log(("The menu's live background: seen " + std::to_string(p.shownFrom - p.sceneFrom) +
                       " ms after it was loaded")
                          .c_str());
    }
}

void LiveBackground::tookUs(uint64_t us)
{
    Parts& p = *parts_;
    if (p.scene == nullptr || p.measured >= kMeasured)
    {
        return;
    }
    if (p.settling < kSettling)
    {
        ++p.settling;
        return;
    }
    p.measuredUs += us;
    if (++p.measured == kMeasured)
    {
        const uint64_t average = p.measuredUs / kMeasured;
        platform::log(("The menu's live background: a picture takes " + std::to_string(average / 1000) + "." +
                       std::to_string(average / 100 % 10) + " ms (" + std::to_string(kMeasured) + " pictures' average)")
                          .c_str());
        if (average > kSlowPictureUs)
        {
            giveUp(("a picture takes " + std::to_string(average / 1000) + " ms on this device").c_str());
        }
    }
}

} // namespace reborn::app
