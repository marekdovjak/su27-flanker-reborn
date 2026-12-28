// The Symbian player's portable part on the desktop (with REBORN_GAME_DIR; without it the cases say so and pass): a
// mission flown by a script of the phone's fingers and keys as its window hands them over, the time a clock of the
// test's own; its trace then replayed headless from the controls in its head: the same, byte for byte
// (.claude/docs/player.md "Flying", "Tests").
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "PlayerBridge.h"
#include "TouchLayer.h"

#include "data/Trace.h"
#include "scene/TouchControls.h"
#include "sim/HeadlessFlight.h"
#include "sim/World.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace reborn;
using player::Input;

namespace
{
#if defined(REBORN_GAME_DIR_STRING)
const char* const kGameDir = REBORN_GAME_DIR_STRING;
#else
const char* kGameDir = nullptr; // not const: MSVC 14.44 (VS 2022) warns C4127 on a constant test
#endif

bool gameThere()
{
    if (kGameDir != nullptr && std::filesystem::is_directory(kGameDir))
    {
        return true;
    }
    MESSAGE("no game folder (REBORN_GAME_DIR): the flight not run");
    return false;
}

std::optional<std::vector<uint8_t>> readFile(const std::filesystem::path& path)
{
    std::FILE* file = std::fopen(path.string().c_str(), "rb");
    if (file == nullptr)
    {
        return std::nullopt;
    }
    std::vector<uint8_t> bytes;
    uint8_t buffer[65536];
    size_t got = 0;
    while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0)
    {
        bytes.insert(bytes.end(), buffer, buffer + got);
    }
    std::fclose(file);
    return bytes;
}

// The phone: its memory and files, a clock that goes on by what is waited and by 20 ms a picture, the script's events
// when their time came.
struct Phone
{
    uint32_t now = 1000;
    std::vector<std::pair<uint32_t, Input>> script; // by the ms since the start
    size_t given = 0;
    std::vector<std::unique_ptr<uint8_t[]>> blocks;
    std::map<std::string, std::vector<uint8_t>> written;
    std::vector<uint8_t> trace;
    std::vector<std::string> lines;
    std::vector<uint32_t> layer = std::vector<uint32_t>(player::kLayerPixels);
    size_t pictures = 0;
    size_t tilesUsed = 0;
    bool allDrawnFirst = false;
    bool byHand = false;
    int locked = 0;

    static Phone& of(void* context)
    {
        return *static_cast<Phone*>(context);
    }

    bridge::Io io(const std::string& gameFolder)
    {
        bridge::Io io{};
        io.context = this;
        io.log = [](void* c, const char* text, unsigned length) { of(c).lines.emplace_back(text, length); };
        io.allocate = [](void* c, unsigned size) -> void*
        {
            of(c).blocks.push_back(std::make_unique<uint8_t[]>(size));
            return of(c).blocks.back().get();
        };
        io.readFile = [](void* c, const char* path, unsigned length, const unsigned char** bytes, unsigned* size)
        {
            std::string name(path, length);
            std::replace(name.begin(), name.end(), '\\', '/');
            const std::optional<std::vector<uint8_t>> all = ::readFile(name);
            if (!all)
            {
                return false;
            }
            of(c).blocks.push_back(std::make_unique<uint8_t[]>(all->size() + 1));
            std::copy(all->begin(), all->end(), of(c).blocks.back().get());
            *bytes = of(c).blocks.back().get();
            *size = static_cast<unsigned>(all->size());
            return true;
        };
        io.openTrace = [](void*, const char*, unsigned) { return true; };
        io.writeTrace = [](void* c, const unsigned char* bytes, unsigned size)
        {
            of(c).trace.insert(of(c).trace.end(), bytes, bytes + size);
            return true;
        };
        io.closeTrace = [](void*) { return true; };
        io.writeFile = [](void* c, const char* path, unsigned length, const unsigned char* bytes, unsigned size)
        {
            of(c).written[std::string(path, length)] = std::vector<uint8_t>(bytes, bytes + size);
            return true;
        };
        io.ticks = [](void* c) { return static_cast<unsigned long long>(of(c).now); };
        io.ticksPerSecond = 1000;
        io.gameFolder = gameFolder.c_str();
        io.testFolder = "";
        return io;
    }

    player::Screen screen()
    {
        player::Screen screen{};
        screen.context = this;
        screen.show = [](void* c, const unsigned char*, const unsigned char*, unsigned, const unsigned char* used,
                         const unsigned short* drawn)
        {
            ++of(c).pictures;
            of(c).now += 20;
            of(c).tilesUsed =
                used == nullptr ? 0 : static_cast<size_t>(std::count(used, used + player::kLayerTiles, uint8_t{1}));
            // The first picture of a flight with controls hands every tile over; without controls there are none.
            if (drawn != nullptr && of(c).pictures == 1)
            {
                of(c).allDrawnFirst =
                    std::count(drawn, drawn + player::kLayerTileRows, 0xFFFF) == player::kLayerTileRows;
            }
        };
        screen.stopping = [](void*) { return false; };
        screen.milliseconds = [](void* c) { return of(c).now; };
        screen.sleep = [](void* c, unsigned ms) { of(c).now += ms; };
        screen.flown = [](void* c, bool byHand) { of(c).byHand = byHand; };
        screen.input = [](void* c, Input* input)
        {
            Phone& p = of(c);
            if (p.given >= p.script.size() || p.script[p.given].first + 1000 > p.now)
            {
                return false;
            }
            *input = p.script[p.given++].second;
            return true;
        };
        screen.layer = reinterpret_cast<unsigned*>(layer.data());
        screen.lock = [](void* c) { ++of(c).locked; };
        screen.unlock = [](void* c) { --of(c).locked; };
        return screen;
    }

    player::Ending fly(const std::string& line)
    {
        std::stable_sort(script.begin(), script.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        const std::string folder = std::string(kGameDir) + "\\";
        bridge::Io bridge = io(folder);
        player::Screen window = screen();
        return player::playFlight(bridge, window, line.data(), static_cast<unsigned>(line.size()));
    }

    // The script's fingers and keys.
    void finger(uint32_t at, Input::Kind kind, int finger, double x, double y)
    {
        Input input{};
        input.kind = kind;
        input.finger = finger;
        input.x = static_cast<int>(x);
        input.y = static_cast<int>(y);
        script.emplace_back(at, input);
    }
    void drag(uint32_t from, uint32_t to, int number, double x, double y, double toX, double toY)
    {
        for (uint32_t at = from; at <= to; at += 40)
        {
            const double part = static_cast<double>(at - from) / static_cast<double>(to - from);
            finger(at, Input::Kind::FingerMove, number, x + (toX - x) * part, y + (toY - y) * part);
        }
        finger(to, Input::Kind::FingerMove, number, toX, toY);
    }
    void tap(uint32_t at, int number, const scene::TouchBox& box, uint32_t held = 120)
    {
        finger(at, Input::Kind::FingerDown, number, box.x, box.y);
        finger(at + held, Input::Kind::FingerUp, number, box.x, box.y);
    }
    void key(uint32_t from, uint32_t to, int scan, unsigned code = 0, unsigned modifiers = 0)
    {
        Input input{};
        input.kind = Input::Kind::KeyDown;
        input.scan = scan;
        input.modifiers = modifiers;
        script.emplace_back(from, input);
        input.kind = Input::Kind::KeyCharacter;
        input.code = code;
        script.emplace_back(from, input);
        input.kind = Input::Kind::KeyUp;
        script.emplace_back(to, input);
    }

    std::string log() const
    {
        std::string all;
        for (const std::string& line : lines)
        {
            all += line + "\n";
        }
        return all;
    }
};

// Replays.
class Folder final : public sim::GameFiles
{
public:
    std::span<const uint8_t> file(std::string_view name) override
    {
        auto found = files_.find(std::string(name));
        if (found == files_.end())
        {
            std::optional<std::vector<uint8_t>> bytes = readFile(std::filesystem::path(kGameDir) / std::string(name));
            found = files_.emplace(std::string(name), bytes ? std::move(*bytes) : std::vector<uint8_t>()).first;
        }
        return found->second;
    }

private:
    std::map<std::string, std::vector<uint8_t>> files_;
};

class Heap final : public sim::FlightHost
{
public:
    void log(std::string_view) override {}
    std::span<uint8_t> memory(size_t size) override
    {
        blocks_.push_back(std::make_unique<uint8_t[]>(size));
        return {blocks_.back().get(), size};
    }

private:
    std::vector<std::unique_ptr<uint8_t[]>> blocks_;
};

class Bytes final : public data::TraceSink
{
public:
    bool write(std::span<const uint8_t> bytes) override
    {
        all.insert(all.end(), bytes.begin(), bytes.end());
        return true;
    }
    std::vector<uint8_t> all;
};

// The flight at some moments of its replay.
struct Moment
{
    uint32_t step = 0;
    int32_t altitude = 0;
    int32_t throttle = 0;
    int32_t regime = 0;
    int32_t bank = 0;
    bool gear = false;
    bool airBrake = false;
    bool gun = false;
    int32_t rounds = 0; // what the weapon chosen still fires
};

// The phone's trace replayed headless: the moments every 16 steps, and whether its trace is the same.
std::vector<Moment> replayed(const Phone& phone, const std::string& mission, bool& same)
{
    std::vector<uint8_t> whole;
    const auto head = phone.written.find("live.trace.head");
    if (head != phone.written.end())
    {
        whole = head->second;
    }
    whole.insert(whole.end(), phone.trace.begin(), phone.trace.end());
    const std::optional<std::vector<uint8_t>> file = readFile(std::filesystem::path(kGameDir) / "MISSION" / mission);
    data::TraceReader reader;
    same = false;
    if (!file || reader.open(whole) != data::TraceError::None)
    {
        return {};
    }
    const std::string path(reader.property("mission").value_or(mission));
    const std::string writer(reader.property("writer").value_or(""));
    Folder folder;
    Heap heap;
    Bytes steps;
    sim::FlightSetup setup;
    setup.path = path;
    setup.file = *file;
    setup.seed = 1234;
    setup.split = 0;
    setup.controlsPath = "the phone's trace";
    setup.controls = whole;
    setup.writer = writer;
    setup.trace = &steps;
    std::vector<Moment> moments;
    {
        sim::FlightRun run(folder, setup, heap);
        if (!run.open())
        {
            return {};
        }
        uint32_t next = 0;
        while (run.headlessFrame())
        {
            if (run.stepsDone() >= next)
            {
                const sim::PlayerAircraft& p = run.world().player;
                Moment m;
                m.step = run.stepsDone();
                m.altitude = p.pose.position.y;
                m.throttle = run.world().input.throttle;
                m.regime = p.regime;
                m.bank = p.bank;
                m.gear = (p.switches.on & sim::Switches::kGear) != 0;
                m.airBrake = (p.switches.on & sim::Switches::kAirbrake) != 0;
                m.gun = (p.fireControl.flags & sim::FireControl::kGunMode) != 0;
                m.rounds = p.fireControl.rounds;
                moments.push_back(m);
                next += 16;
            }
        }
        run.finish();
    }
    same = steps.all == whole;
    return moments;
}

const scene::TouchLayout& layout()
{
    static const scene::TouchLayout made = []
    {
        scene::TouchLayout l;
        scene::TouchArea area;
        area.width = player::TouchLayer::kWidth;
        area.height = player::TouchLayer::kHeight;
        area.pocket = true;
        l.set(area);
        return l;
    }();
    return made;
}
} // namespace

TEST_CASE("player flight game: a take-off by two fingers, replayed the same")
{
    if (!gameThere())
    {
        return;
    }
    using scene::TouchControl;
    Phone phone;
    const scene::TouchBox& lever = layout().box(TouchControl::Throttle);
    const scene::TouchBox& stick = layout().box(TouchControl::Stick);
    // The lever from idle through its stop.
    phone.finger(1000, Input::Kind::FingerDown, 0, lever.x, lever.y + lever.halfHigh - 12.0);
    phone.drag(1040, 2000, 0, lever.x, lever.y + lever.halfHigh - 12.0, lever.x, lever.y - lever.halfHigh);
    phone.finger(2040, Input::Kind::FingerUp, 0, lever.x, lever.y - lever.halfHigh);
    // The stick back while it runs along, the gear by the other hand once it flies.
    phone.finger(16000, Input::Kind::FingerDown, 1, stick.x, stick.y);
    phone.drag(16040, 17000, 1, stick.x, stick.y, stick.x, stick.y + 30.0);
    phone.tap(26000, 0, layout().box(TouchControl::Gear));
    phone.drag(27000, 27400, 1, stick.x, stick.y + 30.0, stick.x + 20.0, stick.y + 8.0);
    // The close combat, the third of the modes' list, for in the navigation mode nothing fires; the gun, two seconds of
    // it.
    phone.tap(27600, 0, layout().box(TouchControl::Modes));
    phone.tap(28000, 0, layout().modeOverHud(2));
    phone.tap(28500, 0, layout().box(TouchControl::Gun));
    phone.tap(29000, 0, layout().box(TouchControl::Fire), 2000);
    phone.finger(32000, Input::Kind::FingerUp, 1, stick.x, stick.y);

    const player::Ending ending =
        phone.fly("--mission T_FTOFF.MIS --seed 1234 --split 0 --steps 640 --trace live.trace");
    INFO(phone.log());
    CHECK(ending == player::Ending::Ended);
    CHECK(phone.byHand);
    CHECK(phone.locked == 0);
    CHECK(phone.tilesUsed > 40);
    CHECK(phone.allDrawnFirst);
    CHECK(phone.given == phone.script.size());
    bool same = false;
    const std::vector<Moment> moments = replayed(phone, "T_FTOFF.MIS", same);
    CHECK(same);
    REQUIRE(moments.size() >= 38);
    // Full throttle past the stop, off the ground, the gear up, the bank to the right, the gun's rounds gone.
    CHECK(moments[4].throttle > 0xEA6);
    CHECK(moments[10].regime == sim::PlayerAircraft::kRegimeGround);
    CHECK(moments[10].gear);
    CHECK(moments.back().regime == sim::PlayerAircraft::kRegimeFlight);
    CHECK(moments.back().altitude > moments[10].altitude + 10000);
    CHECK_FALSE(moments.back().gear);
    CHECK(moments.back().bank > 1000);
    CHECK(moments.back().gun);
    CHECK(moments.back().rounds < 150);
    CHECK(moments.back().rounds > 0);
}

TEST_CASE("player flight game: flown by the keyboard, replayed the same")
{
    if (!gameThere())
    {
        return;
    }
    Phone phone;
    phone.key(1000, 1800, 0x0E);     // left
    phone.key(2500, 3300, 0x0F);     // right
    phone.key(3500, 4500, 0x11);     // back
    phone.key(4000, 4100, 'B', 'b'); // the air brake
    phone.key(5000, 6000, 'D', 'd'); // the throttle down
    phone.key(6500, 6600, 'U', 'u'); // outside and back
    phone.key(8000, 8100, 'U', 'u');
    phone.key(8300, 8400, 'E', '3');        // the close combat, by Fn
    phone.key(8500, 8600, 'C', 'c');        // the gun
    phone.key(9000, 11000, 0x05, ' ');      // fire
    phone.key(13000, 13100, 'Q', 17, 0xA0); // Ctrl+Q
    const player::Ending ending = phone.fly("--mission T_FREEF.MIS --seed 1234 --split 0 --trace live.trace");
    INFO(phone.log());
    CHECK(ending == player::Ending::Ended);
    CHECK(phone.given + 1 >= phone.script.size()); // the last key ends the flight
    bool same = false;
    const std::vector<Moment> moments = replayed(phone, "T_FREEF.MIS", same);
    CHECK(same);
    REQUIRE(moments.size() >= 12);
    // To the left and back, the nose up, the throttle down, the air brake, the gun fired.
    CHECK(moments[2].bank < -1000);
    CHECK(moments[4].bank > moments[2].bank);
    CHECK(moments[8].altitude > moments[4].altitude);
    CHECK(moments[8].throttle < moments[1].throttle);
    CHECK(moments[5].airBrake);
    CHECK(moments.back().gun);
    CHECK(moments.back().rounds < 150);
    CHECK(moments.back().step < 230); // Ctrl+Q before the step limit
}

TEST_CASE("player flight game: a track is only shown, its fingers and keys nobody's")
{
    if (!gameThere())
    {
        return;
    }
    Phone phone;
    phone.key(1000, 1800, 0x0E);
    std::string track;
    for (const auto& entry : std::filesystem::directory_iterator(std::filesystem::path(kGameDir) / "MISSION"))
    {
        std::string extension = entry.path().extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(),
                       [](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; });
        const std::string name = entry.path().filename().string();
        if (extension == ".TRK" && (track.empty() || name < track))
        {
            track = name;
        }
    }
    REQUIRE_FALSE(track.empty());
    CHECK(phone.fly("--play " + track + " --steps 48") == player::Ending::Again);
    CHECK_FALSE(phone.byHand);
    CHECK(phone.given == 0);
    CHECK(phone.tilesUsed == 0);
}
