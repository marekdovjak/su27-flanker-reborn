// data's files of this program itself: the frame times (--frame-times) written and read back, damaged ones refused;
// the program's settings (reborn.ini) read leniently and written; every platform.
#include "data/FrameTimes.h"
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
    return record;
}

bool sameRecord(const FrameTimeRecord& a, const FrameTimeRecord& b)
{
    return a.refresh == b.refresh && a.timeUs == b.timeUs && a.intervalUs == b.intervalUs && a.swap == b.swap &&
           a.cpuUs == b.cpuUs && a.gpuUs == b.gpuUs && a.frameUs == b.frameUs && a.step == b.step &&
           a.sinceUs == b.sinceUs && a.missed == b.missed && a.mode == b.mode && a.switched == b.switched &&
           a.smooth == b.smooth && a.behindUs == b.behindUs && a.jumpMm == b.jumpMm &&
           a.jumpMilliDegrees == b.jumpMilliDegrees;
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
    CHECK(formatFrameTimeRecord(wide, line) != 0);
}

TEST_CASE("frame times: damaged files refused")
{
    FrameTimesReader reader;
    FrameTimesHead head;
    CHECK(reader.open("", head) == FrameTimesError::NotFrameTimes);
    CHECK(reader.open("reborn-trace 1\n", head) == FrameTimesError::NotFrameTimes);
    CHECK(reader.open("reborn-frame-times 3\n", head) == FrameTimesError::NewerVersion);
    CHECK(reader.open("reborn-frame-times 1\nwriter x\n", head) == FrameTimesError::NoColumns);
    CHECK(reader.open("reborn-frame-times 1\nfrobnicate 3\n", head) == FrameTimesError::BadHead);
    CHECK(reader.open("reborn-frame-times 1\ndisplay_millihz x\n", head) == FrameTimesError::BadHead);
    CHECK(reader.open("reborn-frame-times 1\ncolumns refresh time_us\n", head) == FrameTimesError::NoColumns);

    // Version 2's columns in a file of version 1 refused.
    CHECK(reader.open("reborn-frame-times 1\ncolumns refresh time_us interval_us swap cpu_us gpu_us frame_us step "
                      "since_us missed mode switch smooth behind_us jump_mm jump_mdeg\n",
                      head) == FrameTimesError::NoColumns);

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
    const size_t length = writeProgramSettings(settings, written);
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
        const size_t objectsLength = writeProgramSettings(objects, written);
        REQUIRE(objectsLength != 0);
        ProgramSettings back;
        CHECK(readProgramSettings(std::string_view(written.data(), objectsLength), back, problems) == 0);
        CHECK(back.objectDetail == ProgramSettings::kObjectDetailGame);
    }

    // The defaults written read as the defaults; a buffer too small writes nothing.
    const ProgramSettings defaults;
    const size_t defaultLength = writeProgramSettings(defaults, written);
    REQUIRE(defaultLength != 0);
    ProgramSettings read;
    CHECK(readProgramSettings(std::string_view(written.data(), defaultLength), read, problems) == 0);
    CHECK(read == defaults);
    std::array<char, 16> small{};
    CHECK(writeProgramSettings(defaults, small) == 0);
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
    const size_t length = writeProgramSettings(defaults, written);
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
    const size_t ownLength = writeProgramSettings(own, written);
    REQUIRE(ownLength != 0);
    const std::string_view ownText(written.data(), ownLength);
    CHECK(countOf(ownText, "\nsmooth = interpolate\n") == 1);
    CHECK(countOf(ownText, "\nground-distance = 16\n") == 1);
    CHECK(countOf(ownText, "\nobject-detail = game\n") == 1);
    CHECK(countOf(ownText, "\n# object-distance = 4\n") == 1);
    ProgramSettings back;
    CHECK(readProgramSettings(ownText, back, problems) == 0);
    CHECK(back == own);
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
                                 "look = flat   # the player's\r\n"
                                 "speed = 11\r\n"
                                 "field-of-view = original\r\n";
    CHECK(programSettingsVersion(old) == 1);
    std::array<char, kMaxProgramSettingsText> out{};
    size_t changed = 0;
    const size_t length = upgradeProgramSettings(old, out, changed);
    REQUIRE(length != 0);
    const std::string_view text(out.data(), length);
    CHECK(changed == 5);
    CHECK(programSettingsVersion(text) == kProgramSettingsVersion);
    CHECK(countOf(text, "\n# renderer = modern\r\n") == 1);
    CHECK(countOf(text, "\n# fullscreen = off\r\n") == 1);
    CHECK(countOf(text, "\n# smooth = predict\r\n") == 1); // the earlier default off: today's default
    CHECK(countOf(text, "\n# ground-distance = 4\r\n") == 1);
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
    CHECK(upgradeProgramSettings(old, small, changed) == 0);
}
