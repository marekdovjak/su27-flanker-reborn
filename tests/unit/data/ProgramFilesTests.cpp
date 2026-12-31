// data's files of this program itself: the frame times (--frame-times) written and read back, damaged ones refused;
// the program's settings (reborn.ini) read leniently and written; a report's picture written as a PNG and read back;
// every platform.
#include "data/FrameTimes.h"
#include "data/Png.h"
#include "data/ProgramSettings.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

using namespace reborn::data;

namespace
{

// A text built in a buffer of its own.
struct Buffer
{
    std::array<char, 8192> bytes{};
    size_t length = 0;

    bool add(size_t written)
    {
        length += written;
        return written != 0;
    }

    std::span<char> rest()
    {
        return std::span<char>(bytes).subspan(length);
    }

    std::string_view text() const
    {
        return std::string_view(bytes.data(), length);
    }
};

FrameTimeRecord sampleRecord(uint64_t refresh)
{
    FrameTimeRecord record;

    record.refresh = refresh;
    record.timeUs = static_cast<int64_t>(refresh) * 6944;
    record.intervalUs = refresh == 0 ? 0 : 6944;
    record.swap = refresh % 2 == 0 ? FrameTimesSwap::Clock : FrameTimesSwap::Adaptive;
    record.cpuUs = 120 + static_cast<int64_t>(refresh);
    record.gpuUs = refresh == 1 ? -1 : 77;
    record.frameUs = refresh % 4 == 0 ? 3100 : -1;
    record.step = static_cast<uint32_t>(refresh / 4);
    record.sinceUs = static_cast<int64_t>(refresh % 4) * 6944;
    record.missed = refresh == 3 ? 2 : 0;
    record.mode = refresh >= 2 ? FrameTimesMode::Classic : FrameTimesMode::Modern;
    record.switched = refresh == 2;
    record.smooth = refresh % 3 == 0   ? FrameTimesSmooth::Off
                    : refresh % 3 == 1 ? FrameTimesSmooth::Interpolate
                                       : FrameTimesSmooth::Predict;
    record.behindUs = refresh == 4 ? -1 : static_cast<int64_t>(refresh) * 1000;
    record.jumpMm = refresh == 5 ? 312 : 0;
    record.jumpMilliDegrees = refresh == 5 ? -27 : 0;

    if (record.mode == FrameTimesMode::Modern)
    {
        record.groundUs = 55 + static_cast<int64_t>(refresh);
        record.buildUs = refresh == 1 ? -1 : 8;
        record.objectsUs = 955;
        record.passesUs = 228;
        record.overlayUs = 965;
        record.models = 174;
    }

    return record;
}

bool sameRecord(const FrameTimeRecord& a, const FrameTimeRecord& b)
{
    return a.refresh == b.refresh && a.timeUs == b.timeUs && a.intervalUs == b.intervalUs && a.swap == b.swap &&
           a.cpuUs == b.cpuUs && a.gpuUs == b.gpuUs && a.frameUs == b.frameUs && a.step == b.step &&
           a.sinceUs == b.sinceUs && a.missed == b.missed && a.mode == b.mode && a.switched == b.switched &&
           a.smooth == b.smooth && a.behindUs == b.behindUs && a.jumpMm == b.jumpMm &&
           a.jumpMilliDegrees == b.jumpMilliDegrees && a.groundUs == b.groundUs && a.buildUs == b.buildUs &&
           a.objectsUs == b.objectsUs && a.passesUs == b.passesUs && a.overlayUs == b.overlayUs && a.models == b.models;
}

} // namespace

TEST_CASE("frame times: written and read back")
{
    Buffer buffer;
    FrameTimesHead head;

    head.writer = "reborn 0.5.0";
    head.displayMilliHz = 143998;
    head.displayClockHz = 144;
    REQUIRE(buffer.add(formatFrameTimesHead(head, buffer.rest())));

    for (uint64_t i = 0; i < 6; ++i)
    {
        REQUIRE(buffer.add(formatFrameTimeRecord(sampleRecord(i), buffer.rest())));
    }

    FrameTimesReader reader;
    FrameTimesHead read;

    REQUIRE(reader.open(buffer.text(), read) == FrameTimesError::None);
    CHECK(read.writer == "reborn 0.5.0");
    CHECK(read.displayMilliHz == 143998);
    CHECK(read.displayClockHz == 144);

    FrameTimeRecord record;
    uint64_t count = 0;

    while (reader.next(record))
    {
        CHECK(sameRecord(record, sampleRecord(count)));
        ++count;
    }

    CHECK(reader.error() == FrameTimesError::None);
    CHECK(count == 6);
}

TEST_CASE("frame times: a line that does not fit is not written")
{
    std::array<char, 10> small{};

    CHECK(formatFrameTimeRecord(sampleRecord(1), small) == 0);
    CHECK(formatFrameTimesHead(FrameTimesHead{}, small) == 0);

    std::array<char, kMaxFrameTimeLine> line{};
    FrameTimeRecord wide = sampleRecord(1);

    wide.refresh = std::numeric_limits<uint64_t>::max();
    wide.timeUs = std::numeric_limits<int64_t>::min() + 1;
    wide.intervalUs = std::numeric_limits<int64_t>::max();
    wide.cpuUs = std::numeric_limits<int64_t>::max();
    wide.gpuUs = std::numeric_limits<int64_t>::max();
    wide.frameUs = std::numeric_limits<int64_t>::max();
    wide.sinceUs = std::numeric_limits<int64_t>::max();
    wide.step = std::numeric_limits<uint32_t>::max();
    wide.missed = std::numeric_limits<uint32_t>::max();
    wide.swap = FrameTimesSwap::Adaptive;
    wide.smooth = FrameTimesSmooth::Interpolate;
    wide.behindUs = std::numeric_limits<int64_t>::min() + 1;
    wide.jumpMm = std::numeric_limits<int64_t>::min() + 1;
    wide.jumpMilliDegrees = std::numeric_limits<int64_t>::min() + 1;
    wide.groundUs = std::numeric_limits<int64_t>::min() + 1;
    wide.buildUs = std::numeric_limits<int64_t>::min() + 1;
    wide.objectsUs = std::numeric_limits<int64_t>::min() + 1;
    wide.passesUs = std::numeric_limits<int64_t>::min() + 1;
    wide.overlayUs = std::numeric_limits<int64_t>::min() + 1;
    wide.models = std::numeric_limits<int64_t>::min() + 1;
    CHECK(formatFrameTimeRecord(wide, line) != 0);
}

TEST_CASE("frame times: damaged files refused")
{
    FrameTimesReader reader;
    FrameTimesHead head;

    CHECK(reader.open("", head) == FrameTimesError::NotFrameTimes);
    CHECK(reader.open("reborn-trace 1\n", head) == FrameTimesError::NotFrameTimes);
    CHECK(reader.open("reborn-frame-times 4\n", head) == FrameTimesError::NewerVersion);
    CHECK(reader.open("reborn-frame-times 1\nwriter x\n", head) == FrameTimesError::NoColumns);
    CHECK(reader.open("reborn-frame-times 1\nfrobnicate 3\n", head) == FrameTimesError::BadHead);
    CHECK(reader.open("reborn-frame-times 1\ndisplay_millihz x\n", head) == FrameTimesError::BadHead);
    CHECK(reader.open("reborn-frame-times 1\ncolumns refresh time_us\n", head) == FrameTimesError::NoColumns);

    // Version 2's columns in a file of version 1 refused.
    CHECK(reader.open("reborn-frame-times 1\ncolumns refresh time_us interval_us swap cpu_us gpu_us frame_us step "
                      "since_us missed mode switch smooth behind_us jump_mm jump_mdeg\n",
                      head) == FrameTimesError::NoColumns);

    // Version 2 (no parts' times) read: the parts not measured.
    REQUIRE(reader.open("reborn-frame-times 2\ncolumns refresh time_us interval_us swap cpu_us gpu_us frame_us step "
                        "since_us missed mode switch smooth behind_us jump_mm jump_mdeg\n"
                        "0 0 0 clock 1 -1 -1 0 0 0 modern 0 predict 0 0 0\n",
                        head) == FrameTimesError::None);

    {
        FrameTimeRecord two;

        REQUIRE(reader.next(two));
        CHECK(reader.version() == 2);
        CHECK(two.smooth == FrameTimesSmooth::Predict);
        CHECK(two.objectsUs == -1);
        CHECK(two.models == -1);
    }

    // Version 1 (no smooth motion's columns) read, the columns separated by tabs and extra spaces.
    const std::string_view spaced = "reborn-frame-times 1\r\n"
                                    "columns  refresh\ttime_us interval_us swap cpu_us gpu_us frame_us step since_us "
                                    "missed mode switch\r\n"
                                    "\n"
                                    "0 0 0 vsync 1 -1 -1 0 0 0 modern 0\r\n"
                                    "1 16666 16666 warp 1 -1 -1 0 0 0 modern 0\n";

    REQUIRE(reader.open(spaced, head) == FrameTimesError::None);

    FrameTimeRecord record;

    REQUIRE(reader.next(record));
    CHECK(reader.version() == 1);
    CHECK(record.swap == FrameTimesSwap::Vsync);
    CHECK(record.gpuUs == -1);
    CHECK(record.smooth == FrameTimesSmooth::Off);
    CHECK(record.behindUs == -1);
    CHECK_FALSE(reader.next(record));
    CHECK(reader.error() == FrameTimesError::BadRecord);
    CHECK(reader.line() == 5);

    // A field too many, one missing, a mode unknown, a switch not 0 or 1.
    for (const std::string_view line :
         {std::string_view("0 0 0 vsync 1 -1 -1 0 0 0 modern 0 9"),
          std::string_view("0 0 0 vsync 1 -1 -1 0 0 0 modern"), std::string_view("0 0 0 vsync 1 -1 -1 0 0 0 smooth 0"),
          std::string_view("0 0 0 vsync 1 -1 -1 0 0 0 modern 2"),
          std::string_view("-1 0 0 vsync 1 -1 -1 0 0 0 modern 0"),
          std::string_view("0 0 0 vsync 1 -1 -1 0 0 0 modern 0 off 0 0"),
          std::string_view("0 0 0 vsync 1 -1 -1 0 0 0 modern 0 smooth 0 0 0"),
          std::string_view("0 0 0 vsync 1 -1 -1 0 0 0 modern 0 off x 0 0"),
          std::string_view("0 0 0 vsync 1 -1 -1 0 0 0 modern 0 off 0 0 0 1")})
    {
        Buffer buffer;

        REQUIRE(buffer.add(formatFrameTimesHead(FrameTimesHead{}, buffer.rest())));

        for (const char c : line)
        {
            buffer.bytes[buffer.length++] = c;
        }

        REQUIRE(reader.open(buffer.text(), head) == FrameTimesError::None);
        CHECK_FALSE(reader.next(record));
        CHECK(reader.error() == FrameTimesError::BadRecord);
    }
}

TEST_CASE("program settings: read leniently, written and read back")
{
    ProgramSettings settings;
    std::array<ProgramSettingsProblem, 4> problems{};
    const std::string_view text = "# a comment\n"
                                  "renderer = Classic   # the original's\r\n"
                                  "fullscreen=on\n"
                                  "antialiasing = 3\n"
                                  "ground-distance = 16\n"
                                  "object-distance = 0\n"
                                  "detail = 3\n"
                                  "smooth = predict\n"
                                  "swap = vsync\n"
                                  "speed = 11\n"
                                  "just words\n"
                                  "look = Flat\n"
                                  "field-of-view = 70\n"
                                  "field-of-view = 200\n";
    const size_t count = readProgramSettings(text, settings, problems);

    CHECK(settings.renderer == RendererSetting::Classic);
    CHECK(settings.fullscreen);
    CHECK(settings.antialiasing == ProgramSettings{}.antialiasing); // 3 refused: the default kept
    CHECK(settings.groundDistance == 16);
    CHECK(settings.objectDistance == ProgramSettings{}.objectDistance);
    CHECK(settings.detail == 3);
    CHECK(settings.smooth == SmoothSetting::Predict);
    CHECK(settings.swap == SwapSetting::Vsync);
    CHECK(settings.look == LookSetting::Flat);
    CHECK(settings.fieldOfView == 70); // 200 refused: 70 kept
    REQUIRE(count == 5);
    CHECK(problems[0].line == 4);
    CHECK(problems[1].line == 6);
    CHECK(problems[2].line == 10);
    CHECK(problems[3].line == 11);

    std::array<char, kMaxProgramSettingsText> written{};
    const size_t length = writeProgramSettings(settings, {}, written);

    REQUIRE(length != 0);

    ProgramSettings again;

    CHECK(readProgramSettings(std::string_view(written.data(), length), again, problems) == 0);
    CHECK(again.renderer == settings.renderer);
    CHECK(again.fullscreen == settings.fullscreen);
    CHECK(again.antialiasing == settings.antialiasing);
    CHECK(again.swap == settings.swap);
    CHECK(again.groundDistance == settings.groundDistance);
    CHECK(again.objectDistance == settings.objectDistance);
    CHECK(again.detail == settings.detail);
    CHECK(again.smooth == settings.smooth);
    CHECK(again.look == settings.look);
    CHECK(again.fieldOfView == settings.fieldOfView);
    CHECK(again.objectDetail == settings.objectDetail);

    // The objects' detail: 0 to 3 or the game's (su27.ini's), written back as it was read.
    {
        ProgramSettings objects;

        CHECK(readProgramSettings("object-detail = game\n", objects, problems) == 0);
        CHECK(objects.objectDetail == ProgramSettings::kObjectDetailGame);
        CHECK(readProgramSettings("object-detail = 4\nobject-detail = 1\n", objects, problems) == 1);
        CHECK(objects.objectDetail == 1);
        objects.objectDetail = ProgramSettings::kObjectDetailGame;

        const size_t objectsLength = writeProgramSettings(objects, {}, written);

        REQUIRE(objectsLength != 0);

        ProgramSettings back;

        CHECK(readProgramSettings(std::string_view(written.data(), objectsLength), back, problems) == 0);
        CHECK(back.objectDetail == ProgramSettings::kObjectDetailGame);
    }

    // The defaults written read as the defaults; a buffer too small writes nothing.
    const ProgramSettings defaults;
    const size_t defaultLength = writeProgramSettings(defaults, {}, written);

    REQUIRE(defaultLength != 0);

    ProgramSettings read;

    CHECK(readProgramSettings(std::string_view(written.data(), defaultLength), read, problems) == 0);
    CHECK(read == defaults);

    std::array<char, 16> small{};

    CHECK(writeProgramSettings(defaults, {}, small) == 0);
}

namespace
{
size_t countOf(std::string_view text, std::string_view part)
{
    size_t count = 0;

    for (size_t at = text.find(part); at != std::string_view::npos; at = text.find(part, at + 1))
    {
        ++count;
    }

    return count;
}
} // namespace

TEST_CASE("program settings: the defaults written as comments, the player's own as values")
{
    std::array<ProgramSettingsProblem, 4> problems{};
    std::array<char, kMaxProgramSettingsText> written{};

    // The defaults: every setting a comment of its default, the version a value.
    const ProgramSettings defaults;
    const size_t length = writeProgramSettings(defaults, {}, written);

    REQUIRE(length != 0);

    const std::string_view text(written.data(), length);

    CHECK(countOf(text, "\nsettings-version = 2\n") == 1);
    CHECK(programSettingsVersion(text) == kProgramSettingsVersion);
    CHECK(countOf(text, "\n# smooth = predict\n") == 1);
    CHECK(countOf(text, "\n# renderer = modern\n") == 1);
    CHECK(countOf(text, "\n# field-of-view = original\n") == 1);
    CHECK(countOf(text, "\nsmooth =") == 0);

    // A default read from them follows the program's: a file of defaults pins none of them.
    ProgramSettings other;

    other.smooth = SmoothSetting::Off;
    CHECK(readProgramSettings(text, other, problems) == 0);
    CHECK(other.smooth == SmoothSetting::Off);

    // The player's own: as values, the rest comments; read back the same.
    ProgramSettings own;

    own.smooth = SmoothSetting::Interpolate;
    own.groundDistance = 16;
    own.objectDetail = ProgramSettings::kObjectDetailGame;

    const size_t ownLength = writeProgramSettings(own, {}, written);

    REQUIRE(ownLength != 0);

    const std::string_view ownText(written.data(), ownLength);

    CHECK(countOf(ownText, "\nsmooth = interpolate\n") == 1);
    CHECK(countOf(ownText, "\nground-distance = 16\n") == 1);
    CHECK(countOf(ownText, "\nobject-detail = game\n") == 1);
    CHECK(countOf(ownText, "\n# object-distance = 8\n") == 1);

    ProgramSettings back;

    CHECK(readProgramSettings(ownText, back, problems) == 0);
    CHECK(back == own);
}

TEST_CASE("program settings: the outside view by the mouse, its defaults, its values and their ranges")
{
    const ProgramSettings defaults;

    CHECK(defaults.outsideMouse);
    CHECK_FALSE(defaults.outsideMouseClassic);

    std::array<char, kMaxProgramSettingsText> out{};
    const size_t length = writeProgramSettings(defaults, {}, out);

    REQUIRE(length != 0);

    const std::string_view text(out.data(), length);

    CHECK(countOf(text, "\n# outside-mouse = on\n") == 1);
    CHECK(countOf(text, "\n# outside-mouse-classic = off\n") == 1);
    CHECK(countOf(text, "\n# outside-turn = 180\n") == 1);
    CHECK(countOf(text, "\n# outside-invert = none\n") == 1);
    CHECK(countOf(text, "\n# outside-wheel = 15\n") == 1);
    CHECK(countOf(text, "\n# outside-nearest = 10\n") == 1);
    CHECK(countOf(text, "\n# outside-farthest = 1000\n") == 1);
    CHECK(countOf(text, "\n# outside-ease = 60\n") == 1);
    CHECK(isProgramSetting("outside-ease"));
    CHECK(isProgramSetting("Outside-Turn"));
    CHECK_FALSE(isProgramSetting("outside-speed"));

    ProgramSettings settings;
    std::array<ProgramSettingsProblem, 8> problems{};
    const std::string_view lines = "outside-mouse = off\n"
                                   "outside-mouse-classic = on\n"
                                   "outside-turn = 360\n"
                                   "outside-invert = Both\n"
                                   "outside-wheel = 25\n"
                                   "outside-nearest = 1\n"
                                   "outside-farthest = 10000\n"
                                   "outside-ease = 0\n";

    CHECK(readProgramSettings(lines, settings, problems) == 0);
    CHECK_FALSE(settings.outsideMouse);
    CHECK(settings.outsideMouseClassic);
    CHECK(settings.outsideTurn == 360);
    CHECK(settings.outsideInvert == InvertSetting::Both);
    CHECK(settings.outsideWheel == 25);
    CHECK(settings.outsideNearest == 1);
    CHECK(settings.outsideFarthest == 10000);
    CHECK(settings.outsideEase == 0);

    // Written as the player's own and read back the same.
    const size_t ownLength = writeProgramSettings(settings, {}, out);

    REQUIRE(ownLength != 0);

    const std::string_view own(out.data(), ownLength);

    CHECK(countOf(own, "\noutside-turn = 360\n") == 1);
    CHECK(countOf(own, "\noutside-invert = both\n") == 1);

    ProgramSettings back;

    CHECK(readProgramSettings(own, back, problems) == 0);
    CHECK(back == settings);

    // Out of their ranges: the values kept.
    const std::string_view wrong = "outside-turn = 5\n"
                                   "outside-wheel = 0\n"
                                   "outside-nearest = 101\n"
                                   "outside-farthest = 99\n"
                                   "outside-ease = 1001\n"
                                   "outside-invert = sideways\n"
                                   "outside-mouse = maybe\n";

    CHECK(readProgramSettings(wrong, back, problems) == 7);
    CHECK(back == settings);
    CHECK(problems[0].line == 1);
    CHECK(problems[0].reason == std::string_view("outside-turn takes 10 to 1440 degrees"));
}

TEST_CASE("program settings: a gamepad, read as one by default")
{
    ProgramSettings settings;

    CHECK(settings.gamepad == GamepadSetting::On);

    std::array<char, kMaxProgramSettingsText> out{};
    std::array<ProgramSettingsProblem, 2> problems{};
    size_t length = writeProgramSettings(settings, {}, out);

    REQUIRE(length != 0);
    CHECK(countOf(std::string_view(out.data(), length), "\n# gamepad = on\n") == 1);
    CHECK(readProgramSettings("gamepad = Joystick\n", settings, problems) == 0);
    CHECK(settings.gamepad == GamepadSetting::Joystick);
    length = writeProgramSettings(settings, {}, out);
    REQUIRE(length != 0);
    CHECK(countOf(std::string_view(out.data(), length), "\ngamepad = joystick\n") == 1);
    CHECK(readProgramSettings("gamepad = off\n", settings, problems) == 1);
    CHECK(problems[0].reason == std::string_view("gamepad takes on or joystick"));
}

TEST_CASE("program settings: the controls for fingers, by the device by default")
{
    ProgramSettings settings;

    CHECK(settings.touch == TouchSetting::Auto);

    std::array<char, kMaxProgramSettingsText> out{};
    std::array<ProgramSettingsProblem, 2> problems{};
    size_t length = writeProgramSettings(settings, {}, out);

    REQUIRE(length != 0);
    CHECK(countOf(std::string_view(out.data(), length), "\n# touch = auto\n") == 1);
    CHECK(readProgramSettings("touch = On\n", settings, problems) == 0);
    CHECK(settings.touch == TouchSetting::On);
    length = writeProgramSettings(settings, {}, out);
    REQUIRE(length != 0);
    CHECK(countOf(std::string_view(out.data(), length), "\ntouch = on\n") == 1);
    CHECK(readProgramSettings("touch = yes\n", settings, problems) == 1);
    CHECK(problems[0].reason == std::string_view("touch takes auto, on or off"));
    CHECK(settings.touch == TouchSetting::On);
}

TEST_CASE("program settings: the classic pictures' size, the whole height by default")
{
    const ProgramSettings defaults;

    CHECK(defaults.classicSize == ClassicSizeSetting::Height);

    std::array<char, kMaxProgramSettingsText> out{};
    const size_t length = writeProgramSettings(defaults, {}, out);

    REQUIRE(length != 0);
    CHECK(countOf(std::string_view(out.data(), length), "\n# classic-size = height\n") == 1);
    CHECK(isProgramSetting("classic-size"));

    ProgramSettings settings;
    std::array<ProgramSettingsProblem, 2> problems{};

    // A file of version 2 written before the setting was: the default.
    CHECK(readProgramSettings("settings-version = 2\nrenderer = classic\n", settings, problems) == 0);
    CHECK(settings.classicSize == ClassicSizeSetting::Height);
    CHECK(readProgramSettings("classic-size = Whole\n", settings, problems) == 0);
    CHECK(settings.classicSize == ClassicSizeSetting::Whole);

    const size_t ownLength = writeProgramSettings(settings, {}, out);

    REQUIRE(ownLength != 0);
    CHECK(countOf(std::string_view(out.data(), ownLength), "\nclassic-size = whole\n") == 1);

    // A wrong value: reported, the setting kept.
    CHECK(readProgramSettings("classic-size = 1080\n", settings, problems) == 1);
    CHECK(problems[0].reason == std::string_view("classic-size takes height or whole"));
    CHECK(settings.classicSize == ClassicSizeSetting::Whole);
}

TEST_CASE("program settings: the rear-view mirrors, as the game says by default")
{
    const ProgramSettings defaults;

    CHECK(defaults.mirrors == MirrorsSetting::Game);

    std::array<char, kMaxProgramSettingsText> out{};
    const size_t length = writeProgramSettings(defaults, {}, out);

    REQUIRE(length != 0);
    CHECK(countOf(std::string_view(out.data(), length), "\n# mirrors = game\n") == 1);

    ProgramSettings settings;
    std::array<ProgramSettingsProblem, 8> problems{};

    CHECK(readProgramSettings("mirrors = ON\n", settings, problems) == 0);
    CHECK(settings.mirrors == MirrorsSetting::On);

    const size_t ownLength = writeProgramSettings(settings, {}, out);

    REQUIRE(ownLength != 0);

    const std::string_view own(out.data(), ownLength);

    CHECK(countOf(own, "\nmirrors = on\n") == 1);

    ProgramSettings back;

    CHECK(readProgramSettings(own, back, problems) == 0);
    CHECK(back == settings);
    CHECK(readProgramSettings("mirrors = off\n", back, problems) == 0);
    CHECK(back.mirrors == MirrorsSetting::Off);
    CHECK(readProgramSettings("mirrors = sometimes\n", back, problems) == 1);
    CHECK(back.mirrors == MirrorsSetting::Off);
    CHECK(problems[0].reason == std::string_view("mirrors takes off, game or on"));
}

TEST_CASE("program settings: the sides' markings, the flags by default")
{
    const ProgramSettings defaults;

    CHECK(defaults.sideMarks == SideMarksSetting::Flags);

    std::array<char, kMaxProgramSettingsText> out{};
    const size_t length = writeProgramSettings(defaults, {}, out);

    REQUIRE(length != 0);
    CHECK(countOf(std::string_view(out.data(), length), "\n# side-marks = flags\n") == 1);

    ProgramSettings settings;
    std::array<ProgramSettingsProblem, 8> problems{};

    CHECK(readProgramSettings("side-marks = Colours\n", settings, problems) == 0);
    CHECK(settings.sideMarks == SideMarksSetting::Colours);

    const size_t ownLength = writeProgramSettings(settings, {}, out);

    REQUIRE(ownLength != 0);

    ProgramSettings back;

    CHECK(readProgramSettings(std::string_view(out.data(), ownLength), back, problems) == 0);
    CHECK(back == settings);
    CHECK(readProgramSettings("side-marks = none\n", back, problems) == 1);
    CHECK(back.sideMarks == SideMarksSetting::Colours);
    CHECK(problems[0].reason == std::string_view("side-marks takes flags or colours"));
}

TEST_CASE("program settings: the joystick, whether it flies and its axes")
{
    const ProgramSettings defaults;

    CHECK(defaults.joystick == JoystickSetting::On);

    std::array<char, kMaxProgramSettingsText> out{};
    const size_t length = writeProgramSettings(defaults, {}, out);

    REQUIRE(length != 0);

    const std::string_view text(out.data(), length);

    CHECK(countOf(text, "\n# joystick = on\n") == 1);
    CHECK(countOf(text, "\n# joystick-axes = 0 1 2 3\n") == 1);

    ProgramSettings settings;
    std::array<ProgramSettingsProblem, 8> problems{};

    CHECK(readProgramSettings("joystick = Game\njoystick-axes = 1  0 none 5\n", settings, problems) == 0);
    CHECK(settings.joystick == JoystickSetting::Game);
    CHECK(settings.joystickAxes == std::array<int8_t, 4>{1, 0, ProgramSettings::kNoAxis, 5});

    const size_t ownLength = writeProgramSettings(settings, {}, out);

    REQUIRE(ownLength != 0);

    const std::string_view own(out.data(), ownLength);

    CHECK(countOf(own, "\njoystick = game\n") == 1);
    CHECK(countOf(own, "\njoystick-axes = 1 0 none 5\n") == 1);

    ProgramSettings back;

    CHECK(readProgramSettings(own, back, problems) == 0);
    CHECK(back == settings);

    const std::string_view wrong = "joystick = maybe\njoystick-axes = 0 1 2\njoystick-axes = 0 1 2 8\n"
                                   "joystick-axes = 0 1 2 3 4\n";

    CHECK(readProgramSettings(wrong, back, problems) == 4);
    CHECK(back == settings);
}

TEST_CASE("program settings: the joystick's axes turned round, none by default")
{
    const ProgramSettings defaults;

    CHECK(defaults.joystickInvert == std::array<bool, 4>{});

    std::array<char, kMaxProgramSettingsText> out{};
    const size_t length = writeProgramSettings(defaults, {}, out);

    REQUIRE(length != 0);
    CHECK(countOf(std::string_view(out.data(), length), "\n# joystick-invert = none\n") == 1);

    ProgramSettings settings;
    std::array<ProgramSettingsProblem, 8> problems{};

    CHECK(readProgramSettings("joystick-invert = Throttle  y\n", settings, problems) == 0);
    CHECK(settings.joystickInvert == std::array<bool, 4>{false, true, true, false});

    const size_t ownLength = writeProgramSettings(settings, {}, out);

    REQUIRE(ownLength != 0);

    const std::string_view own(out.data(), ownLength);

    CHECK(countOf(own, "\njoystick-invert = y throttle\n") == 1);

    ProgramSettings back;

    CHECK(readProgramSettings(own, back, problems) == 0);
    CHECK(back == settings);
    CHECK(readProgramSettings("joystick-invert = x y throttle rudder\n", back, problems) == 0);
    CHECK(back.joystickInvert == std::array<bool, 4>{true, true, true, true});
    CHECK(readProgramSettings("joystick-invert = none\n", back, problems) == 0);
    CHECK(back.joystickInvert == std::array<bool, 4>{});

    // Unknown words, an axis twice, none with an axis, nothing: refused, the value before kept.
    back = settings;

    const std::string_view wrong = "joystick-invert = z\njoystick-invert = x x\njoystick-invert = none x\n"
                                   "joystick-invert =\n";

    CHECK(readProgramSettings(wrong, back, problems) == 4);
    CHECK(back == settings);
    CHECK(problems[0].reason == std::string_view("joystick-invert takes none or any of x, y, throttle, rudder"));
}

TEST_CASE("program settings: record, off by default")
{
    const ProgramSettings defaults;

    CHECK_FALSE(defaults.record);

    std::array<char, kMaxProgramSettingsText> out{};
    const size_t length = writeProgramSettings(defaults, {}, out);

    REQUIRE(length != 0);
    CHECK(countOf(std::string_view(out.data(), length), "\n# record = off\n") == 1);

    ProgramSettings settings;
    std::array<ProgramSettingsProblem, 8> problems{};

    CHECK(readProgramSettings("Record = On\n", settings, problems) == 0);
    CHECK(settings.record);

    const size_t ownLength = writeProgramSettings(settings, {}, out);

    REQUIRE(ownLength != 0);
    CHECK(countOf(std::string_view(out.data(), ownLength), "\nrecord = on\n") == 1);

    ProgramSettings back;

    CHECK(readProgramSettings(std::string_view(out.data(), ownLength), back, problems) == 0);
    CHECK(back == settings);
    CHECK(readProgramSettings("record = maybe\n", back, problems) == 1);
    CHECK(problems[0].reason == std::string_view("record takes on or off"));
    CHECK(back.record);
}

TEST_CASE("program settings: the limit of pictures a second, off or a number in its range")
{
    CHECK(ProgramSettings{}.frameLimit == 60);

    std::array<ProgramSettingsProblem, 2> problems{};
    ProgramSettings settings;

    CHECK(readProgramSettings("frame-limit = 141\n", settings, problems) == 0);
    CHECK(settings.frameLimit == 141);
    CHECK(readProgramSettings("frame-limit = 19\nframe-limit = 1001\n", settings, problems) == 2);
    CHECK(problems[0].reason == std::string_view("frame-limit takes off or 20 to 1000 pictures a second"));
    CHECK(settings.frameLimit == 141);
    CHECK(readProgramSettings("frame-limit = off\n", settings, problems) == 0);
    CHECK(settings.frameLimit == 0);

    // The file made with the defaults names it as a comment; no limit is the player's own, in an older file too.
    std::array<char, kMaxProgramSettingsText> out{};
    const std::string_view usual(out.data(), writeProgramSettings({}, {}, out));

    CHECK(countOf(usual, "\n# frame-limit = 60\n") == 1);

    const std::string_view own(out.data(), writeProgramSettings(settings, {}, out));

    CHECK(countOf(own, "\nframe-limit = off\n") == 1);

    size_t changed = 0;
    const std::string_view upgraded(out.data(), upgradeProgramSettings("frame-limit = off\n", {}, out, changed));

    CHECK(changed == 0);
    CHECK(countOf(upgraded, "\nframe-limit = off\n") == 1);
}

TEST_CASE("program settings: the night's lights on or off")
{
    CHECK(ProgramSettings{}.nightLights);

    std::array<ProgramSettingsProblem, 1> problems{};
    ProgramSettings settings;

    CHECK(readProgramSettings("night-lights = off\n", settings, problems) == 0);
    CHECK_FALSE(settings.nightLights);
    CHECK(readProgramSettings("night-lights = bright\n", settings, problems) == 1);
    CHECK(problems[0].reason == std::string_view("night-lights takes on or off"));
    CHECK_FALSE(settings.nightLights);
}

TEST_CASE("program settings: the soft change of detail on or off")
{
    CHECK(ProgramSettings{}.detailFade);

    std::array<ProgramSettingsProblem, 1> problems{};
    ProgramSettings settings;

    CHECK(readProgramSettings("detail-fade = off\n", settings, problems) == 0);
    CHECK_FALSE(settings.detailFade);
    CHECK(readProgramSettings("detail-fade = slow\n", settings, problems) == 1);
    CHECK(problems[0].reason == std::string_view("detail-fade takes on or off"));
    CHECK_FALSE(settings.detailFade);
}

TEST_CASE("program settings: the relief of the hills in its four words")
{
    std::array<ProgramSettingsProblem, 1> problems{};
    ProgramSettings settings;

    CHECK(readProgramSettings("hill-relief = off\n", settings, problems) == 0);
    CHECK(settings.hillRelief == HillReliefSetting::Off);
    CHECK(readProgramSettings("hill-relief = smooth\n", settings, problems) == 0);
    CHECK(settings.hillRelief == HillReliefSetting::Smooth);
    CHECK(readProgramSettings("hill-relief = fine\n", settings, problems) == 0);
    CHECK(settings.hillRelief == HillReliefSetting::Fine);
    CHECK(readProgramSettings("hill-relief = strong\n", settings, problems) == 0);
    CHECK(settings.hillRelief == HillReliefSetting::Strong);
    CHECK(hillReliefSettingName(HillReliefSetting::Off) == std::string_view("off"));
    CHECK(hillReliefSettingName(HillReliefSetting::Smooth) == std::string_view("smooth"));
    CHECK(hillReliefSettingName(HillReliefSetting::Fine) == std::string_view("fine"));
    CHECK(hillReliefSettingName(HillReliefSetting::Strong) == std::string_view("strong"));

    // An unknown one is said and leaves the setting.
    CHECK(readProgramSettings("hill-relief = high\n", settings, problems) == 1);
    CHECK(problems[0].reason == std::string_view("hill-relief takes off, smooth, fine or strong"));
    CHECK(settings.hillRelief == HillReliefSetting::Strong);
}

TEST_CASE("program settings: the look of the sea in its four words")
{
    std::array<ProgramSettingsProblem, 1> problems{};
    ProgramSettings settings;

    CHECK(readProgramSettings("sea = off\n", settings, problems) == 0);
    CHECK(settings.sea == SeaSetting::Off);
    CHECK(readProgramSettings("sea = soft\n", settings, problems) == 0);
    CHECK(settings.sea == SeaSetting::Soft);
    CHECK(readProgramSettings("sea = waves\n", settings, problems) == 0);
    CHECK(settings.sea == SeaSetting::Waves);
    CHECK(readProgramSettings("sea = strong\n", settings, problems) == 0);
    CHECK(settings.sea == SeaSetting::Strong);
    CHECK(seaSettingName(SeaSetting::Off) == std::string_view("off"));
    CHECK(seaSettingName(SeaSetting::Soft) == std::string_view("soft"));
    CHECK(seaSettingName(SeaSetting::Waves) == std::string_view("waves"));
    CHECK(seaSettingName(SeaSetting::Strong) == std::string_view("strong"));

    // An unknown one is said and leaves the setting.
    CHECK(readProgramSettings("sea = rough\n", settings, problems) == 1);
    CHECK(problems[0].reason == std::string_view("sea takes off, soft, waves or strong"));
    CHECK(settings.sea == SeaSetting::Strong);
}

TEST_CASE("program settings: the smoke in its three words")
{
    std::array<ProgramSettingsProblem, 1> problems{};
    ProgramSettings settings;

    CHECK(settings.smoke == SmokeSetting::Soft);
    CHECK(readProgramSettings("smoke = off\n", settings, problems) == 0);
    CHECK(settings.smoke == SmokeSetting::Off);
    CHECK(readProgramSettings("smoke = soft\n", settings, problems) == 0);
    CHECK(settings.smoke == SmokeSetting::Soft);
    CHECK(readProgramSettings("smoke = strong\n", settings, problems) == 0);
    CHECK(settings.smoke == SmokeSetting::Strong);
    CHECK(smokeSettingName(SmokeSetting::Off) == std::string_view("off"));
    CHECK(smokeSettingName(SmokeSetting::Soft) == std::string_view("soft"));
    CHECK(smokeSettingName(SmokeSetting::Strong) == std::string_view("strong"));

    // An unknown one is said and leaves the setting.
    CHECK(readProgramSettings("smoke = thick\n", settings, problems) == 1);
    CHECK(problems[0].reason == std::string_view("smoke takes off, soft or strong"));
    CHECK(settings.smoke == SmokeSetting::Strong);
}

TEST_CASE("program settings: the shadows on the ground in their three words")
{
    std::array<ProgramSettingsProblem, 1> problems{};
    ProgramSettings settings;

    CHECK(settings.groundShadows == GroundShadowsSetting::Soft);
    CHECK(readProgramSettings("ground-shadows = off\n", settings, problems) == 0);
    CHECK(settings.groundShadows == GroundShadowsSetting::Off);
    CHECK(readProgramSettings("ground-shadows = soft\n", settings, problems) == 0);
    CHECK(settings.groundShadows == GroundShadowsSetting::Soft);
    CHECK(readProgramSettings("ground-shadows = strong\n", settings, problems) == 0);
    CHECK(settings.groundShadows == GroundShadowsSetting::Strong);
    CHECK(groundShadowsSettingName(GroundShadowsSetting::Off) == std::string_view("off"));
    CHECK(groundShadowsSettingName(GroundShadowsSetting::Soft) == std::string_view("soft"));
    CHECK(groundShadowsSettingName(GroundShadowsSetting::Strong) == std::string_view("strong"));

    // An unknown one is said and leaves the setting.
    CHECK(readProgramSettings("ground-shadows = long\n", settings, problems) == 1);
    CHECK(problems[0].reason == std::string_view("ground-shadows takes off, soft or strong"));
    CHECK(settings.groundShadows == GroundShadowsSetting::Strong);
}

TEST_CASE("program settings: a weaker device that begins with other numbers")
{
    const ProgramSettings medium = weakerDeviceSettings();

    CHECK(medium.objectDistance == 2);
    CHECK(medium.antialiasing == 0);
    CHECK(medium.groundDistance == ProgramSettings{}.groundDistance);

    // Its file: the comments say its own defaults, and the PC's numbers are the player's values there.
    std::array<char, kMaxProgramSettingsText> out{};
    const std::string_view text(out.data(), writeProgramSettings(medium, medium, out));

    CHECK(countOf(text, "\n# antialiasing = 0\n") == 1);
    CHECK(countOf(text, "\n# object-distance = 2\n") == 1);

    ProgramSettings read = medium;
    std::array<ProgramSettingsProblem, 1> problems{};

    CHECK(readProgramSettings(text, read, problems) == 0);
    CHECK(read == medium);

    std::array<char, kMaxProgramSettingsText + kMaxSettingLine> kept{};
    const std::string_view high(kept.data(), setProgramSettingLine(text, {}, medium, "antialiasing", kept));

    CHECK(countOf(high, "\nantialiasing = 4\n") == 1);
    CHECK(countOf(high, "# antialiasing =") == 0);

    std::array<char, kMaxProgramSettingsText + kMaxSettingLine> back{};

    CHECK(std::string_view(back.data(), setProgramSettingLine(high, medium, medium, "antialiasing", back)) == text);

    // A file of version 1: its values that were the defaults become the comments of this device's.
    std::array<char, 1024> upgraded{};
    size_t changed = 0;
    const std::string_view now(
        upgraded.data(), upgradeProgramSettings("antialiasing = 4\nobject-distance = 7\n", medium, upgraded, changed));

    CHECK(changed == 1);
    CHECK(countOf(now, "\n# antialiasing = 0\n") == 1);
    CHECK(countOf(now, "\nobject-distance = 7\n") == 1);
}

TEST_CASE("program settings: a file of version 1 upgraded once, its old defaults made comments")
{
    // Written by version 1 with every value: the then-defaults (smooth off among them) pinned, and the player's own.
    const std::string_view old = "# Su-27 Flanker Reborn's settings\r\n"
                                 "renderer = modern\r\n"
                                 "fullscreen = off\r\n"
                                 "antialiasing = 8\r\n"
                                 "smooth = off\r\n"
                                 "ground-distance = 4\r\n"
                                 "detail = 2\r\n"
                                 "object-distance = 7\r\n"
                                 "look = flat   # the player's\r\n"
                                 "speed = 11\r\n"
                                 "field-of-view = original\r\n";

    CHECK(programSettingsVersion(old) == 1);

    std::array<char, kMaxProgramSettingsText> out{};
    size_t changed = 0;
    const size_t length = upgradeProgramSettings(old, {}, out, changed);

    REQUIRE(length != 0);

    const std::string_view text(out.data(), length);

    CHECK(changed == 6);
    CHECK(programSettingsVersion(text) == kProgramSettingsVersion);
    CHECK(countOf(text, "\n# renderer = modern\r\n") == 1);
    CHECK(countOf(text, "\n# fullscreen = off\r\n") == 1);
    CHECK(countOf(text, "\n# smooth = predict\r\n") == 1);     // the earlier default off: today's default
    CHECK(countOf(text, "\n# ground-distance = 64\r\n") == 1); // the earlier defaults: today's
    CHECK(countOf(text, "\n# detail = 8\r\n") == 1);
    CHECK(countOf(text, "\nobject-distance = 7\r\n") == 1); // the player's own
    CHECK(countOf(text, "\n# field-of-view = original\r\n") == 1);

    // The player's own values, the comments and the line that does not read stay as they were.
    CHECK(countOf(text, "\nantialiasing = 8\r\n") == 1);
    CHECK(countOf(text, "\nlook = flat   # the player's\r\n") == 1);
    CHECK(countOf(text, "\nspeed = 11\r\n") == 1);
    CHECK(countOf(text, "# Su-27 Flanker Reborn's settings\r\n") == 1);

    std::array<ProgramSettingsProblem, 4> problems{};
    ProgramSettings settings;

    CHECK(readProgramSettings(text, settings, problems) == 1); // speed
    CHECK(settings.smooth == SmoothSetting::Predict);
    CHECK(settings.antialiasing == 8);
    CHECK(settings.look == LookSetting::Flat);

    // Upgraded once: the current version's file is not upgraded again (the app checks the version first), and
    // upgrading it would change nothing but add a second version line.
    CHECK(programSettingsVersion(text) == kProgramSettingsVersion);

    // Too small a buffer: nothing.
    std::array<char, 16> small{};

    CHECK(upgradeProgramSettings(old, {}, small, changed) == 0);
}

namespace
{
uint32_t big32(std::span<const uint8_t> b, size_t at)
{
    return static_cast<uint32_t>(b[at]) << 24 | static_cast<uint32_t>(b[at + 1]) << 16 |
           static_cast<uint32_t>(b[at + 2]) << 8 | b[at + 3];
}

// A PNG of this program's writer read back: its chunks' CRCs, IHDR's sizes, the stored blocks' rows (filter 0) into
// `rgb`; false when anything does not hold.
bool readStoredPng(std::span<const uint8_t> png, uint32_t& width, uint32_t& height, std::span<uint8_t> rgb)
{
    constexpr std::array<uint8_t, 8> signature = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};

    if (png.size() < 8 + 25 + 12 + 12)
    {
        return false;
    }

    for (size_t i = 0; i < signature.size(); ++i)
    {
        if (png[i] != signature[i])
        {
            return false;
        }
    }

    size_t at = 8;
    bool ended = false;
    size_t pixel = 0;

    while (at + 12 <= png.size() && !ended)
    {
        const uint32_t length = big32(png, at);

        if (at + 12 + length > png.size() ||
            crc32(png.subspan(at + 4, 4 + size_t{length})) != big32(png, at + 8 + length))
        {
            return false;
        }

        const std::span<const uint8_t> type = png.subspan(at + 4, 4);
        const std::span<const uint8_t> body = png.subspan(at + 8, length);

        if (type[0] == 'I' && type[1] == 'H')
        {
            width = big32(body, 0);
            height = big32(body, 4);

            if (body[8] != 8 || body[9] != 2 || body[12] != 0 || rgb.size() < size_t{width} * height * 3)
            {
                return false;
            }
        }
        else if (type[0] == 'I' && type[1] == 'D')
        {
            if (body[0] != 0x78 || (body[0] * 256 + body[1]) % 31 != 0)
            {
                return false;
            }

            size_t z = 2;
            size_t column = 0;
            uint32_t a = 1;
            uint32_t b = 0;
            bool last = false;

            while (!last)
            {
                last = (body[z] & 1) != 0;

                if ((body[z] & 6) != 0)
                {
                    return false; // not stored
                }

                const uint32_t len = body[z + 1] | body[z + 2] << 8;
                const uint32_t nlen = body[z + 3] | body[z + 4] << 8;

                if ((len ^ 0xFFFF) != nlen)
                {
                    return false;
                }

                z += 5;

                for (uint32_t i = 0; i < len; ++i, ++z)
                {
                    const uint8_t v = body[z];

                    a = (a + v) % 65521;
                    b = (b + a) % 65521;

                    if (column == 0)
                    {
                        if (v != 0)
                        {
                            return false;
                        }
                    }
                    else
                    {
                        rgb[pixel++] = v;
                    }

                    column = column == size_t{width} * 3 ? 0 : column + 1;
                }
            }

            if (big32(body, z) != (b << 16 | a) || z + 4 != body.size())
            {
                return false;
            }
        }
        else if (type[0] == 'I' && type[1] == 'E')
        {
            ended = true;
        }

        at += 12 + length;
    }

    return ended && at == png.size() && pixel == size_t{width} * height * 3;
}
} // namespace

TEST_CASE("program files: a picture written as a PNG and read back")
{
    // 200 x 120: more than one stored block (65,535 bytes).
    constexpr uint32_t width = 200;
    constexpr uint32_t height = 120;

    // On the heap (Symbian's static data stays small: build.md "Traps").
    struct Pictures
    {
        std::array<uint8_t, width * height * 3> rgb{};
        std::array<uint8_t, 8 + 25 + 12 + 2 + 2 * 5 + (3 * width + 1) * height + 4 + 12> png{};
        std::array<uint8_t, width * height * 3> back{};
    };

    Pictures* pictures = new Pictures;
    std::array<uint8_t, width * height * 3>& rgb = pictures->rgb;
    std::array<uint8_t, 8 + 25 + 12 + 2 + 2 * 5 + (3 * width + 1) * height + 4 + 12>& png = pictures->png;
    std::array<uint8_t, width * height * 3>& back = pictures->back;

    for (size_t i = 0; i < rgb.size(); ++i)
    {
        rgb[i] = static_cast<uint8_t>(i * 7 + i / 600);
    }

    const size_t size = pngSize(width, height);

    CHECK(size == 8 + 25 + 12 + 2 + 2 * 5 + (3 * width + 1) * height + 4 + 12);
    CHECK(writePng(rgb, width, height, png) == size);

    uint32_t w = 0;
    uint32_t h = 0;

    CHECK(readStoredPng(png, w, h, back));
    CHECK(w == width);
    CHECK(h == height);
    CHECK(back == rgb);

    // CRC-32's check value; too small an output and an empty picture write nothing.
    const std::array<uint8_t, 9> digits = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};

    CHECK(crc32(digits) == 0xCBF43926u);
    CHECK(writePng(rgb, width, height, std::span<uint8_t>(png.data(), size - 1)) == 0);
    CHECK(pngSize(0, 5) == 0);
    CHECK(writePng(std::span<const uint8_t>(rgb.data(), 10), width, height, png) == 0);
    delete pictures;
}

TEST_CASE("program settings: the callsign, none by default")
{
    CHECK(isCallsign("Viper"));
    CHECK(isCallsign("0123456789"));
    CHECK(isCallsign("A 1.x~!"));

    for (const std::string_view none : {std::string_view(""), std::string_view("01234567890"), std::string_view(" a"),
                                        std::string_view("a "), std::string_view("a#1"), std::string_view("a\tb"),
                                        std::string_view("\xC5\xBD"
                                                         "aba"),
                                        std::string_view("a\x7F")})
    {
        CAPTURE(none);
        CHECK_FALSE(isCallsign(none));
    }

    ProgramSettings settings;

    CHECK(settings.callsignName().empty());

    std::array<char, kMaxProgramSettingsText> written{};
    size_t length = writeProgramSettings(settings, {}, written);

    CHECK(countOf(std::string_view(written.data(), length), "\n# callsign =\n") == 1);

    std::array<ProgramSettingsProblem, 2> problems{};

    CHECK(readProgramSettings("Callsign =  Night Owl1 # mine\r\n", settings, problems) == 0);
    CHECK(settings.callsignName() == "Night Owl1");
    length = writeProgramSettings(settings, {}, written);
    CHECK(countOf(std::string_view(written.data(), length), "\ncallsign = Night Owl1\n") == 1);

    ProgramSettings back;

    CHECK(readProgramSettings(std::string_view(written.data(), length), back, problems) == 0);
    CHECK(back == settings);

    // A shorter one leaves nothing of the longer; one that is none keeps what was.
    CHECK(settings.setCallsign("Owl"));

    ProgramSettings owl;

    CHECK(owl.setCallsign("Owl"));
    CHECK(settings == owl);
    CHECK(readProgramSettings("callsign = far too long a name\ncallsign =\n", settings, problems) == 2);
    CHECK(problems[0].reason == std::string_view("callsign takes 1 to 10 plain letters, digits or signs"));
    CHECK(settings.callsignName() == "Owl");
}

TEST_CASE("program settings: the game folder taken whole, without a default")
{
    std::array<ProgramSettingsProblem, 4> problems{};
    std::array<char, kMaxProgramSettingsText> written{};
    ProgramSettings settings;

    CHECK(settings.gameFolder().empty());

    // Spaces, a '#', a '=' and diacritics (UTF-8) stay; what stands around the value does not.
    const std::string_view folder = "C:\\Hry #1\\Su-27 = let\xC3\xA1k\\Flanker";

    CHECK(readProgramSettings("GAME =  C:\\Hry #1\\Su-27 = let\xC3\xA1k\\Flanker \t\r\nsmooth = off\n", settings,
                              problems) == 0);
    CHECK(settings.gameFolder() == folder);
    CHECK(settings.smooth == SmoothSetting::Off);

    // Written as a value and read back; without one the comment of its name.
    size_t length = writeProgramSettings(settings, {}, written);

    REQUIRE(length != 0);
    CHECK(countOf(std::string_view(written.data(), length), "\ngame = C:\\Hry #1\\") == 1);

    ProgramSettings again;

    CHECK(readProgramSettings(std::string_view(written.data(), length), again, problems) == 0);
    CHECK(again == settings);
    length = writeProgramSettings(ProgramSettings{}, {}, written);
    CHECK(countOf(std::string_view(written.data(), length), "\n# game =\n") == 1);

    // A shorter one over a longer one leaves nothing of it; an empty one and one too long are refused.
    CHECK(readProgramSettings("game = D:\\S\n", settings, problems) == 0);

    ProgramSettings brief;

    CHECK(brief.setGameFolder("D:\\S"));
    CHECK(settings.game == brief.game);
    CHECK(readProgramSettings("game =\n", settings, problems) == 1);
    CHECK(settings.gameFolder() == "D:\\S");

    std::array<char, ProgramSettings::kMaxGameFolder> longest{};

    for (char& c : longest)
    {
        c = 'x';
    }

    CHECK_FALSE(settings.setGameFolder(std::string_view(longest.data(), longest.size())));
    CHECK(settings.setGameFolder(std::string_view(longest.data(), longest.size() - 1)));
    CHECK(settings.gameFolder().size() == longest.size() - 1);
    CHECK(writeProgramSettings(settings, {}, written) != 0);

    // An earlier version's file keeps it through the upgrade.
    std::array<char, 2048> upgraded{};
    size_t changed = 0;

    length = upgradeProgramSettings("game = D:\\S #2\n", {}, upgraded, changed);
    CHECK(changed == 0);
    CHECK(countOf(std::string_view(upgraded.data(), length), "\ngame = D:\\S #2\n") == 1);
}

TEST_CASE("program settings: the game folder's line written in place, the others kept")
{
    std::array<char, 256> out{};
    const auto set = [&](std::string_view text)
    { return std::string_view(out.data(), setGameFolderLine(text, "D:\\Hra", out)); };

    // The default's comment, the line in force (the last), the end; the lines' ends as the file's.
    CHECK(set("# a\r\n# game =\r\nlook  =flat\r\n") == "# a\r\ngame = D:\\Hra\r\nlook  =flat\r\n");
    CHECK(set("game = A\n#game=\n game=B # b\nx") == "game = A\n#game=\ngame = D:\\Hra\nx");
    CHECK(set("# game = E:\\Old\nlook = flat\n") == "# game = E:\\Old\nlook = flat\ngame = D:\\Hra\n");
    CHECK(set("look = flat\r\n\r\nsmooth = off") == "look = flat\r\n\r\nsmooth = off\r\ngame = D:\\Hra\r\n");
    CHECK(set("# game =") == "game = D:\\Hra");
    CHECK(set("") == "game = D:\\Hra\n");

    std::array<char, 8> small{};

    CHECK(setGameFolderLine("look = flat\n", "D:\\Hra", small) == 0);

    // The defaults' file: its comment replaced, nothing else.
    std::array<char, kMaxProgramSettingsText> written{};
    std::array<char, kMaxProgramSettingsText> kept{};
    const std::string_view defaults(written.data(), writeProgramSettings(ProgramSettings{}, {}, written));
    const std::string_view result(kept.data(), setGameFolderLine(defaults, "D:\\Hra", kept));

    CHECK(result.size() == defaults.size() + std::string_view("D:\\Hra").size() - 1);

    ProgramSettings read;
    std::array<ProgramSettingsProblem, 1> problems{};

    CHECK(readProgramSettings(result, read, problems) == 0);

    ProgramSettings expected;

    CHECK(expected.setGameFolder("D:\\Hra"));
    CHECK(read == expected);
}

TEST_CASE("program settings: one setting's line written in place, the others kept")
{
    std::array<char, 512> out{};
    ProgramSettings own;

    own.smooth = SmoothSetting::Off;
    own.soundVolume = 55;

    const auto set = [&](std::string_view text, const ProgramSettings& settings, std::string_view name)
    { return std::string_view(out.data(), setProgramSettingLine(text, settings, {}, name, out)); };

    // The default's comment (its spaces any), the line in force (the last), the end; the lines' ends as the file's.
    CHECK(set("# a\r\n#smooth=predict\r\nlook  =flat\r\n", own, "smooth") == "# a\r\nsmooth = off\r\nlook  =flat\r\n");
    CHECK(set("smooth = predict\nSMOOTH=interpolate\nx", own, "smooth") == "smooth = predict\nsmooth = off\nx");
    CHECK(set("look = flat\r\n\r\nx", own, "smooth") == "look = flat\r\n\r\nx\r\nsmooth = off\r\n");
    CHECK(set("# smooth = predict", own, "smooth") == "smooth = off");
    CHECK(set("", own, "smooth") == "smooth = off\n");

    // A setting whose name begins as another's, words about a setting and another value in a comment are left alone.
    CHECK(set("# sound = modern\n# sound-volume = 100\n", own, "sound-volume") ==
          "# sound = modern\nsound-volume = 55\n");
    CHECK(set("# smooth = interpolate\n# smooth: off, interpolate or predict.\n", own, "smooth") ==
          "# smooth = interpolate\n# smooth: off, interpolate or predict.\nsmooth = off\n");

    // The player's comment after the value stays, there and back.
    CHECK(set("smooth = interpolate  # mine\r\n", own, "smooth") == "smooth = off  # mine\r\n");
    CHECK(set("smooth = off  # mine\r\n", {}, "smooth") == "# smooth = predict  # mine\r\n");
    CHECK(set("# smooth = predict  # mine\r\n", own, "smooth") == "smooth = off  # mine\r\n");

    // A line that does not read is the setting's too: it is put right.
    CHECK(set("smooth = maybe\n", own, "smooth") == "smooth = off\n");

    // Back at the default: no line sets it any more, also where it was named twice; nothing set, nothing changed.
    CHECK(set("smooth = off\nlook = flat\nsmooth = interpolate\n", {}, "smooth") ==
          "# smooth = predict\nlook = flat\n# smooth = predict\n");
    CHECK(set("look = flat\r\nx", {}, "smooth") == "look = flat\r\nx");
    CHECK(set("game = D:\\S #2\n", {}, "game") == "# game =\n");
    CHECK(set("", {}, "smooth").empty());

    // No such setting; the file's version is none; no room.
    CHECK(set("look = flat\n", own, "smoth").empty());
    CHECK(set("settings-version = 2\n", own, "settings-version").empty());

    std::array<char, 12> small{};

    CHECK(setProgramSettingLine("look = flat\n", own, {}, "smooth", small) == 0);
}

TEST_CASE("program settings: every setting written into the defaults' file and read back, then put back")
{
    // Each of the player's own, no two of them alike in the file.
    constexpr std::string_view kOwn[] = {
        "renderer = classic-smooth",
        "fullscreen = on",
        "antialiasing = 16",
        "swap = vsync",
        "frame-limit = 72",
        "ground-distance = 3",
        "object-distance = 5",
        "detail = 7",
        "object-detail = game",
        "smooth = interpolate",
        "look = flat",
        "night-lights = off",
        "detail-fade = off",
        "hill-relief = strong",
        "sea = waves",
        "smoke = strong",
        "ground-shadows = off",
        "render-scale = 60",
        "field-of-view = 65",
        "classic-size = whole",
        "mirrors = on",
        "side-marks = colours",
        "sound = original",
        "sound-volume = 0",
        "sound-latency = 80",
        "sound-interpolation = nearest",
        "outside-mouse = off",
        "outside-mouse-classic = on",
        "outside-turn = 90",
        "outside-invert = both",
        "outside-wheel = 30",
        "outside-nearest = 20",
        "outside-farthest = 500",
        "outside-ease = 0",
        "joystick = game",
        "joystick-axes = 3 2 none 0",
        "joystick-invert = x throttle",
        "gamepad = joystick",
        "menu-background = calm",
        "editor-map = flat",
        "touch = off",
        "record = on",
        "sharing = on",
        "corrections = off",
        "callsign = Viper 1",
        "game = C:\\Hry #1\\Su-27",
    };
    std::array<char, kMaxProgramSettingsText> written{};
    const std::string_view defaults(written.data(), writeProgramSettings(ProgramSettings{}, {}, written));

    REQUIRE(!defaults.empty());

    std::array<ProgramSettingsProblem, 1> problems{};
    size_t settings = 0;

    for (const std::string_view line : kOwn)
    {
        CAPTURE(line);

        const std::string_view name = line.substr(0, line.find(' '));
        ProgramSettings own;

        REQUIRE(readProgramSettings(line, own, problems) == 0);
        CHECK_FALSE(own == ProgramSettings{});

        std::array<char, kMaxProgramSettingsText + kMaxSettingLine> kept{};
        const std::string_view text(kept.data(), setProgramSettingLine(defaults, own, {}, name, kept));

        // The one line in place of its comment: as long as the file with it exchanged.
        CHECK(countOf(text, line) == 1);

        ProgramSettings read;

        CHECK(readProgramSettings(text, read, problems) == 0);
        CHECK(read == own);

        std::array<char, kMaxProgramSettingsText + kMaxSettingLine> back{};

        CHECK(std::string_view(back.data(), setProgramSettingLine(text, {}, {}, name, back)) == defaults);
        ++settings;
    }

    // Every setting of the file is above: a new one gets its line here.
    size_t known = 0;

    for (std::string_view rest = defaults; !rest.empty();)
    {
        const std::string_view line = rest.substr(0, rest.find('\n'));

        rest = rest.substr(line.size() + 1);

        const size_t equals = line.find(" =");

        known += line.starts_with("# ") && equals != std::string_view::npos && equals > 2 &&
                 isProgramSetting(line.substr(2, equals - 2));
    }

    CHECK(known == settings);
}

TEST_CASE("program settings: a line written into a file of version 1 once it is upgraded")
{
    // The value that was version 1's default follows today's; the player's own stays and is then changed alone.
    std::array<char, 2048> upgraded{};
    size_t changed = 0;
    const std::string_view text(upgraded.data(),
                                upgradeProgramSettings("smooth = off\r\nlook = flat\r\n", {}, upgraded, changed));

    CHECK(changed == 1);

    ProgramSettings settings;
    std::array<ProgramSettingsProblem, 1> problems{};

    CHECK(readProgramSettings(text, settings, problems) == 0);
    settings.smooth = SmoothSetting::Off;

    std::array<char, 4096> out{};
    const std::string_view kept(out.data(), setProgramSettingLine(text, settings, {}, "smooth", out));

    CHECK(programSettingsVersion(kept) == kProgramSettingsVersion);
    CHECK(kept.ends_with("\nsmooth = off\r\nlook = flat\r\n"));

    ProgramSettings read;

    CHECK(readProgramSettings(kept, read, problems) == 0);
    CHECK(read == settings);
}

TEST_CASE("program settings: one setting taken from others by its name")
{
    ProgramSettings from;

    from.hillRelief = HillReliefSetting::Strong;
    from.frameLimit = 72;
    from.nightLights = !from.nightLights;

    ProgramSettings settings;

    takeProgramSetting(settings, from, "hill-relief");

    ProgramSettings wanted;

    wanted.hillRelief = HillReliefSetting::Strong;
    CHECK(settings == wanted);
    takeProgramSetting(settings, from, "frame-limit");
    takeProgramSetting(settings, from, "night-lights");
    CHECK(settings == from);
    takeProgramSetting(settings, {}, "frame-limit"); // back to a default
    CHECK(settings.frameLimit == ProgramSettings{}.frameLimit);
    takeProgramSetting(settings, {}, "no-such-setting");
    CHECK(settings.hillRelief == HillReliefSetting::Strong);
}
