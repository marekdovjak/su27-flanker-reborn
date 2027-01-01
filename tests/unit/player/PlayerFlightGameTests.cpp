// The Symbian player's portable part on the desktop (with REBORN_GAME_DIR; without it the cases say so and pass): a
// mission flown by a script of the phone's fingers and keys as its window hands them over, the time a clock of the
// test's own; its trace then replayed headless from the controls in its head: the same, byte for byte
// (.claude/docs/player.md "Flying", "The tests").
#include "Phone.h"
#include "PlayerSound.h"

#include "data/Trace.h"
#include "render/classic/FlightPictures.h"
#include "render/classic/SmallOverlay.h"
#include "sim/HeadlessFlight.h"
#include "sim/World.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace reborn;
using namespace reborn::test;

namespace
{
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
    void log(std::string_view line) override
    {
        said.append(line).push_back('\n');
    }

    std::span<uint8_t> memory(size_t size) override
    {
        blocks_.push_back(std::make_unique<uint8_t[]>(size));
        return {blocks_.back().get(), size};
    }

    std::string said;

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

    // In classic flat, then in the modern look: its models are waited for before the flight goes on, 6 s where nothing
    // draws them.
    for (const bool modern : {false, true})
    {
        CAPTURE(modern);

        const uint32_t late = modern ? 6100 : 0;
        Phone phone;

        phone.modern = modern;
        phone.key(late + 1000, late + 1800, 0x0E);     // left
        phone.key(late + 2500, late + 3300, 0x0F);     // right
        phone.key(late + 3500, late + 4500, 0x11);     // back
        phone.key(late + 4000, late + 4100, 'B', 'b'); // the air brake
        phone.key(late + 5000, late + 6000, 'D', 'd'); // the throttle down
        phone.key(late + 6500, late + 6600, 'U', 'u'); // outside and back
        phone.key(late + 8000, late + 8100, 'U', 'u');
        phone.key(late + 8300, late + 8400, 'E', '3');        // the close combat, by Fn
        phone.key(late + 8500, late + 8600, 'C', 'c');        // the gun
        phone.key(late + 9000, late + 11000, 0x05, ' ');      // fire
        phone.key(late + 13000, late + 13100, 'Q', 17, 0xA0); // Ctrl+Q

        const player::Ending ending = phone.fly("--mission T_FREEF.MIS --seed 1234 --split 0 --trace live.trace");

        INFO(phone.log());
        CHECK(ending == player::Ending::Ended);
        CHECK(phone.given + 1 >= phone.script.size()); // the last key ends the flight
        CHECK(phone.chipFlights == (modern ? 1 : 0));
        CHECK((phone.chipPictures > 0) == modern);
        CHECK((phone.pictures > 0) == !modern);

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
}

TEST_CASE("player flight game: left for another program twice and gone on with, replayed the same")
{
    if (!gameThere())
    {
        return;
    }

    for (const bool modern : {false, true})
    {
        CAPTURE(modern);

        const uint32_t late = modern ? 6100 : 0;
        const uint32_t call = 10 * 60 * 1000;
        Phone phone;

        phone.modern = modern;
        phone.sounds = true;
        phone.aways = {{late + 3000, late + 3000 + call}, {late + call + 6000, late + call + 7000}};
        phone.key(late + 1000, late + 20 * call, 0x0E); // to the left, held when the call comes

        Input lost{};

        lost.kind = Input::Kind::Lost; // as the window gives it
        phone.script.emplace_back(late + 3000, lost);
        phone.key(late + call + 4000, late + call + 5000, 0x11);            // back
        phone.key(late + call + 12000, late + call + 12100, 'Q', 17, 0xA0); // Ctrl+Q

        const player::Ending ending = phone.fly("--mission T_FREEF.MIS --seed 1234 --split 0 --trace live.trace "
                                                "--sound modern --sound-volume 100");

        INFO(phone.log());
        CHECK(ending == player::Ending::Ended);
        CHECK(phone.restedAt.size() == 2);
        CHECK_FALSE(phone.restedSounding);
        CHECK(phone.soundsOpened == 3);
        CHECK(phone.soundGaps == (modern ? 1 : 0)); // the modern look's first pictures, as in a flight never left
        CHECK_FALSE(phone.soundOpen);

        bool same = false;
        const std::vector<Moment> moments = replayed(phone, "T_FREEF.MIS", same);

        CHECK(same);
        REQUIRE(moments.size() >= 9);

        // 12 s less the second time away at 16 steps a second: no step of the ten minutes, none lost.
        CHECK(moments.back().step >= 160);
        CHECK(moments.back().step <= 192);
        CHECK(moments[2].bank < -1000);
        CHECK(std::abs(moments[5].bank - moments[4].bank) < 100); // the stick let go
        CHECK(moments.back().altitude > moments[5].altitude);     // and pulled after the return
    }
}

TEST_CASE("player flight game: the program ended while another is in front ends the flight at once")
{
    if (!gameThere())
    {
        return;
    }

    Phone phone;

    phone.sounds = true;
    phone.aways = {{2000, 60 * 60 * 1000}};
    phone.stopAt = 2000 + 1000 + 30; // closed from the list of programs soon after

    const player::Ending ending = phone.fly("--mission T_FREEF.MIS --sound modern --sound-volume 100");

    INFO(phone.log());
    CHECK(ending == player::Ending::Stopped);
    CHECK(phone.soundsOpened == 1);
    CHECK_FALSE(phone.soundOpen);
}

TEST_CASE("player sound: the phone's volume keys step from nothing to the whole and stay there")
{
    CHECK(player::volumeAfter(100, 1) == 100);
    CHECK(player::volumeAfter(100, -1) == 63);
    CHECK(player::volumeAfter(63, -1) == 40);
    CHECK(player::volumeAfter(50, 1) == 63);
    CHECK(player::volumeAfter(50, -1) == 40);
    CHECK(player::volumeAfter(100, -20) == 0);
    CHECK(player::volumeAfter(0, -1) == 0);
    CHECK(player::volumeAfter(0, 1) == 4);
    CHECK(player::volumeAfter(0, 20) == 100);
    CHECK(player::volumeAfter(100, 0) == 100);
}

TEST_CASE("player flight game: heard in both styles at the volume asked for, the flight the same")
{
    if (!gameThere())
    {
        return;
    }

    const auto flown = [](Phone& phone, const std::string& words)
    {
        phone.sounds = true;
        phone.key(3000, 5000, 0x05, ' '); // fire: the gun's sound

        const player::Ending ending =
            phone.fly("--mission T_FREEF.MIS --seed 1234 --split 0 --steps 160 --trace live.trace " + words);

        INFO(phone.log());
        CHECK(ending == player::Ending::Ended);
        CHECK_FALSE(phone.soundOpen);
    };

    const auto loudest = [](const Phone& phone)
    {
        int most = 0;

        for (const int16_t sample : phone.samples)
        {
            most = std::max(most, std::abs(static_cast<int>(sample)));
        }

        return most;
    };

    Phone silent;

    flown(silent, "--sound off");
    CHECK(silent.soundsOpened == 0);
    CHECK(silent.samples.empty());

    Phone whole;

    flown(whole, "--sound modern --sound-volume 100");
    CHECK(whole.soundsOpened == 1);
    CHECK(whole.soundRate == 22050);
    CHECK(whole.soundGaps == 0);
    CHECK(whole.samples.size() > 22050 * 8); // ten seconds of the flight
    CHECK(loudest(whole) > 3000);

    Phone half;

    flown(half, "--sound modern --sound-volume 50");
    REQUIRE(half.samples.size() == whole.samples.size());

    bool halved = true;

    for (size_t i = 0; i < half.samples.size(); ++i)
    {
        halved = halved && std::abs(whole.samples[i] - 2 * half.samples[i]) <= 2;
    }

    CHECK(halved);

    Phone original;

    flown(original, "--sound original");
    CHECK(original.soundRate == 11025);
    CHECK(original.samples.size() > 11025 * 8);
    CHECK(loudest(original) > 3000);

    // The phone's volume keys: two steps quieter from the third second on.
    Phone pressed;

    pressed.volumeKeys = {{3000, -1}, {3200, -1}};
    flown(pressed, "--sound modern --sound-volume 100");
    REQUIRE(pressed.samples.size() == whole.samples.size());

    const size_t from = pressed.samples.size() / 2;
    bool same = true;

    for (size_t i = 0; i < 22050; ++i)
    {
        same = same && pressed.samples[i] == whole.samples[i];
    }

    CHECK(same);

    bool quieter = true;

    for (size_t i = from; i < pressed.samples.size(); ++i)
    {
        quieter = quieter && std::abs(pressed.samples[i] - whole.samples[i] * 40 / 100) <= 2;
    }

    CHECK(quieter);

    // What is heard moves nothing of the flight.
    CHECK(silent.trace == whole.trace);
    CHECK(silent.trace == original.trace);
}

TEST_CASE("player flight game: the outside view turned by one finger and brought nearer by two")
{
    if (!gameThere())
    {
        return;
    }

    for (const bool modern : {false, true})
    {
        CAPTURE(modern);

        const uint32_t late = modern ? 6100 : 0;
        Phone phone;

        phone.modern = modern;
        phone.key(1000, 1100, 'U', 'u'); // in the modern look while the flight still stands, its models being made

        // A quarter of the picture's height across and an eighth down, a finger left of the stick; then two of them
        // apart from 60 pixels to 120.
        phone.finger(late + 2000, Input::Kind::FingerDown, 0, 260, 60);
        phone.drag(late + 2040, late + 2500, 0, 260, 60, 350, 105);
        phone.finger(late + 2540, Input::Kind::FingerUp, 0, 350, 105);
        phone.finger(late + 3000, Input::Kind::FingerDown, 0, 290, 80);
        phone.finger(late + 3020, Input::Kind::FingerDown, 1, 350, 80);
        phone.drag(late + 3040, late + 3400, 0, 290, 80, 260, 80);
        phone.drag(late + 3410, late + 3700, 1, 350, 80, 380, 80);
        phone.finger(late + 3740, Input::Kind::FingerUp, 1, 380, 80);
        phone.finger(late + 3760, Input::Kind::FingerUp, 0, 260, 80);
        phone.key(late + 5000, late + 5100, 'Q', 17, 0xA0); // Ctrl+Q
        CHECK(phone.fly("--mission T_FREEF.MIS --seed 1234 --split 0 --trace live.trace") == player::Ending::Ended);

        const std::string log = phone.log();

        INFO(log);
        CHECK(log.find("player.outside=turned 45 degrees, up 22, at 50 % of its distance") != std::string::npos);

        bool same = false;
        const std::vector<Moment> moments = replayed(phone, "T_FREEF.MIS", same);

        CHECK(same);
    }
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

TEST_CASE("player flight game: the small picture shows what the original's size shows")
{
    if (!gameThere())
    {
        return;
    }

    using render::classic::FlightPictures;
    const std::optional<std::vector<uint8_t>> file =
        readFile(std::filesystem::path(kGameDir) / "MISSION" / "T_FTOFF.MIS");

    REQUIRE(file);

    struct Flown
    {
        std::vector<uint8_t> frame;
        data::FramePalette palette{};
        std::vector<uint8_t> trace;
        int32_t width = 0;
    };

    // The cockpit on the runway, then the outside view.
    const auto fly = [&](FlightPictures::PictureSize size, uint32_t steps, std::string_view keys)
    {
        Folder folder;
        Heap heap;
        Bytes trace;
        FlightPictures pictures(folder, heap, size);

        pictures.drawEveryPicture(true);

        sim::FlightSetup setup;

        setup.path = "MISSION\\T_FTOFF.MIS";
        setup.file = *file;
        setup.seed = 1234;
        setup.split = 0;
        setup.keys = keys;
        setup.writer = "the test";
        setup.trace = &trace;
        setup.pictures = &pictures;

        Flown flown;
        sim::FlightRun run(folder, setup, heap);
        const bool open = run.open();

        INFO(heap.said);
        REQUIRE(open);

        while (run.stepsDone() < steps && run.headlessFrame())
        {
        }

        CHECK(pictures.error().empty());
        flown.frame.assign(pictures.frame().begin(), pictures.frame().end());
        flown.palette = pictures.palette();
        flown.width = pictures.width();
        run.finish();
        flown.trace = trace.all;

        return flown;
    };

    for (const bool outside : {false, true})
    {
        const std::string_view keys = outside ? "F2@8" : "";
        const Flown full = fly(FlightPictures::PictureSize::Full, 40, keys);
        const Flown small = fly(FlightPictures::PictureSize::Small, 40, keys);

        CHECK(small.trace == full.trace);
        CHECK(small.width == render::classic::kSmallWidth);
        REQUIRE(full.frame.size() == size_t{640} * 480);
        REQUIRE(small.frame.size() == size_t{480} * 360);

        // A small pixel has the colour, nearly, of one of the pixels round its place in the original's size.
        size_t alike = 0;

        for (int32_t y = 0; y < 360; ++y)
        {
            for (int32_t x = 0; x < 480; ++x)
            {
                const data::Rgb a = small.palette[small.frame[static_cast<size_t>(y) * 480 + static_cast<size_t>(x)]];
                bool found = false;

                for (int32_t v = y * 4 / 3 - 1; v <= y * 4 / 3 + 2; ++v)
                {
                    for (int32_t u = x * 4 / 3 - 1; u <= x * 4 / 3 + 2; ++u)
                    {
                        if (u < 0 || v < 0 || u > 639 || v > 479)
                        {
                            continue;
                        }

                        const data::Rgb b =
                            full.palette[full.frame[static_cast<size_t>(v) * 640 + static_cast<size_t>(u)]];

                        found =
                            found || (std::abs(a.r - b.r) < 24 && std::abs(a.g - b.g) < 24 && std::abs(a.b - b.b) < 24);
                    }
                }

                alike += found ? 1 : 0;
            }
        }

        INFO("outside " << outside << ", alike " << alike << " of " << 480 * 360);
        CHECK(alike > size_t{480} * 360 * 97 / 100);
    }
}
