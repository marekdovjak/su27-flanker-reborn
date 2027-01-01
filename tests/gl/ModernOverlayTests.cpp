// The modern renderer's 2D overlay (.claude/docs/render-modern.md "The overlay"; its mapping and the HUD's anchor
// without a context: tests/unit/render/OverlayLayoutTests.cpp): the HUD's angles and its attitude at a moment, and the
// list drawn on the hidden window's context: at 640 x 480 a rectangle and a level line on classic's pixels, a text's
// glyphs traced, the parts outside the view black, the status line across a wide target; the cockpit's sides in 16:9
// and 21:9 (pictures the test writes) the same in every pixel as the three pictures drawn as one, the sides covered,
// and 4:3 unchanged; an enlarged picture's staircase a straight edge, the same after a larger picture; a panel with
// gaps the same where the world under it is left out; a lamp recolouring the panel's pixels at the pan's place, in 4:3
// and beside the sides; a thick line drawn once over its whole width; a small chip's settings: a symbol's strokes drawn
// as lines on its pixels, the same when the atlas starts again; a draw joined over others of its colour.
#include <doctest/doctest.h>

#include "gl/GlTestContext.h"
#include "render/modern/ModernCamera.h"
#include "render/modern/ModernRenderer.h"
#include "render/modern/OverlayLayout.h"
#include "render/modern/SkyBackdrop.h"
#include "scene/FrameSnapshot.h"
#include "scene/Instruments.h"
#include "scene/Overlay.h"
#include "scene/OverlayData.h"
#include "scene/PoseSmoothing.h"
#include "scene/Views.h"

#include <array>
#include <cmath>
#include <memory>
#include <vector>

namespace modern = reborn::render::modern;
namespace scene = reborn::scene;
namespace data = reborn::data;

namespace
{

bool near1(float a, float b, float within)
{
    return a - b <= within && b - a <= within;
}

// A camera at the height given, the view's rectangle the cockpit's (640 x 480, its centre (320, 240)), looking down by
// `down` (sine and cosine in 1.14) from level along the world's z.
scene::ViewCamera pitchedCamera(int32_t y, int16_t sine, int16_t cosine)
{
    scene::ViewCamera camera;

    camera.pose.axes.axis[0] = {0x4000, 0, 0};                                                  // right
    camera.pose.axes.axis[1] = {0, static_cast<int16_t>(-cosine), static_cast<int16_t>(-sine)}; // down
    camera.pose.axes.axis[2] = {0, static_cast<int16_t>(-sine), cosine};                        // ahead
    camera.pose.position = {1000, y, 2000};
    camera.rect.set(0, 0, 640, 480);
    camera.corners = scene::cockpitCorners(camera.rect, 100, 100);

    return camera;
}

} // namespace

TEST_CASE("modern overlay: the HUD's angles of axes as the simulation's, its attitude moved by a turn")
{
    // Axes made as the simulation turns an object (heading, then pitch, then roll): the angles back within the
    // tables' rounding.
    namespace fixed = reborn::core::fixed;
    std::array<uint16_t, fixed::TrigTables::kSineEntries> sine{};

    for (size_t i = 0; i < sine.size(); ++i)
    {
        const double v = std::sin(static_cast<double>(i < 256 ? i : 256) * 3.14159265358979323846 / 512.0);

        sine[i] = static_cast<uint16_t>(v * 16384.0 + 0.5);
    }

    std::array<uint16_t, fixed::TrigTables::kArctangentEntries> arctangent{};

    for (size_t i = 0; i < arctangent.size(); ++i)
    {
        arctangent[i] =
            static_cast<uint16_t>(std::atan(static_cast<double>(i) / 256.0) * 8192.0 / 3.14159265358979323846 + 0.5);
    }

    const fixed::TrigTables trig{sine, arctangent};

    for (const std::array<int32_t, 3> angles :
         {std::array<int32_t, 3>{0, 0, 0}, std::array<int32_t, 3>{0x1000, 0x200, -0x800},
          std::array<int32_t, 3>{-0x1800, -0x500, 0x1F00}, std::array<int32_t, 3>{0x2100, 0x0F00, 0x100}})
    {
        CAPTURE(angles[0]);

        const fixed::Pose pose{fixed::axesFromAngles(trig, angles[0], angles[1], angles[2]), {}};
        const scene::smooth::StepPose step = scene::smooth::stepPose(pose, {});
        const modern::HudAngles a = modern::hudAngles(step.axes);

        const auto wrapped = [](double v)
        {
            while (v >= 8192.0)
            {
                v -= 16384.0;
            }

            while (v < -8192.0)
            {
                v += 16384.0;
            }

            return v;
        };

        CHECK(near1(static_cast<float>(wrapped(a.heading - angles[0])), 0.0f, 3.0f));
        CHECK(near1(static_cast<float>(a.pitch - angles[1]), 0.0f, 3.0f));
        CHECK(near1(static_cast<float>(wrapped(a.bank - angles[2])), 0.0f, 3.0f));
    }

    // A turn from one pose to another moves the step's attitude by the angles' differences, the shorter way round.
    const fixed::Pose from{fixed::axesFromAngles(trig, 0x3F00, 0x100, 0x1FF0), {}};
    const fixed::Pose to{fixed::axesFromAngles(trig, 0x0100, 0x180, -0x1FF0), {}};
    scene::HudAttitude step;

    step.heading = 0x3F00;
    step.pitch = 0x100;
    step.bank = 0x1FF0;
    step.directorBank = 7.0f;

    const scene::HudAttitude moved =
        modern::attitudeAt(step, scene::smooth::stepPose(from, {}).axes, scene::smooth::stepPose(to, {}).axes);

    CHECK(near1(moved.heading, 0x4100, 4.0f));
    CHECK(near1(moved.pitch, 0x180, 4.0f));
    CHECK(near1(moved.bank, 0x2010, 4.0f));
    CHECK(moved.directorBank == 7.0f);
}

namespace
{

data::FramePalette overlayPalette()
{
    data::FramePalette palette{};

    for (size_t i = 0; i < palette.size(); ++i)
    {
        palette[i] = data::Rgb{static_cast<uint8_t>(i), static_cast<uint8_t>(i), static_cast<uint8_t>(i)};
    }

    palette[0] = data::Rgb{0, 0, 0};

    for (size_t i = 11; i <= 14; ++i)
    {
        palette[i] = data::Rgb{120, 160, 200}; // the bands'
    }

    palette[40] = data::Rgb{250, 20, 20};
    palette[41] = data::Rgb{20, 250, 20};
    palette[42] = data::Rgb{20, 20, 250};

    return palette;
}

// The renderer on the hidden window's context, a level camera's sky behind, the overlay given.
struct Overlaid
{
    std::unique_ptr<modern::ModernRenderer> renderer = std::make_unique<modern::ModernRenderer>();
    std::unique_ptr<scene::FrameSnapshot> snapshot = std::make_unique<scene::FrameSnapshot>();
    std::unique_ptr<scene::OverlayList> list = std::make_unique<scene::OverlayList>();
    std::unique_ptr<scene::OverlayData> data = std::make_unique<scene::OverlayData>();
    std::vector<uint8_t> rgba;
    int32_t width = 640;
    int32_t height = 480;

    bool make(reborn::render::gl::Functions& f, const modern::OverlaySettings& settings = modern::OverlaySettings{})
    {
        renderer->setOverlaySettings(settings);

        std::array<char, 1024> log{};

        if (!renderer->create(f, log.data(), log.size()))
        {
            MESSAGE(log.data());
            return false;
        }

        snapshot->viewDrawn = true;
        snapshot->view = scene::ViewKind::Cockpit;
        snapshot->camera = pitchedCamera(0x2000, 0, 0x4000);
        snapshot->palette = overlayPalette();

        // One sky band and one ground band (frame indices 11 .. 14): the horizon's.
        data::PictureTables tables;

        tables.skyBandsHead = {1, 1};
        tables.skyBands[0] = {0, 1, 2, 0};
        tables.skyBands[1] = {0, 3, 4, 0};
        tables.fillPatterns[0] = {0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F};
        renderer->setTables(tables);
        data->loaded = true;
        renderer->setOverlay(list.get(), data.get());
        list->begin(scene::OverlayState{});

        return true;
    }

    bool capture(int32_t w, int32_t h)
    {
        width = w;
        height = h;
        rgba.assign(static_cast<size_t>(w) * static_cast<size_t>(h) * 4, 0);

        return renderer->capture(*snapshot, 0, w, h, rgba);
    }

    // The pixel (x, y from the top) as an RGB.
    data::Rgb pixel(int32_t x, int32_t y) const
    {
        const size_t i =
            (static_cast<size_t>(height - 1 - y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4;

        return data::Rgb{rgba[i], rgba[i + 1], rgba[i + 2]};
    }

    ~Overlaid()
    {
        renderer->destroy();
    }
};

bool is(const data::Rgb& a, const data::Rgb& b, int within = 0)
{
    const auto close = [within](int x, int y) { return x - y <= within && y - x <= within; };

    return close(a.r, b.r) && close(a.g, b.g) && close(a.b, b.b);
}

} // namespace

TEST_CASE("modern overlay: at 640 x 480 a rectangle and a level line on classic's pixels, outside the view black")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    Overlaid drawn;

    REQUIRE(drawn.make(*context));
    drawn.snapshot->camera.rect.set(0, 0, 640, 368); // the cockpit's view: rows 0 .. 367

    scene::OverlayList& list = *drawn.list;

    list.state().colour = 40;
    list.rectangle(100, 300, 119, 320); // columns 100 .. 119, rows 300 .. 319
    list.state().colour = 41;
    list.line(200, 100, 260, 100);
    REQUIRE(drawn.capture(640, 480));

    const data::FramePalette palette = overlayPalette();

    CHECK(drawn.renderer->overlayReport().items == 2);
    CHECK(is(drawn.pixel(100, 300), palette[40]));
    CHECK(is(drawn.pixel(119, 319), palette[40]));
    CHECK(is(drawn.pixel(110, 310), palette[40]));
    CHECK_FALSE(is(drawn.pixel(99, 310), palette[40], 30));
    CHECK_FALSE(is(drawn.pixel(120, 310), palette[40], 30));
    CHECK_FALSE(is(drawn.pixel(110, 299), palette[40], 30));
    CHECK_FALSE(is(drawn.pixel(110, 320), palette[40], 30));

    // The line: its row, both ends included.
    CHECK(is(drawn.pixel(200, 100), palette[41], 2));
    CHECK(is(drawn.pixel(230, 100), palette[41], 2));
    CHECK(is(drawn.pixel(260, 100), palette[41], 2));
    CHECK_FALSE(is(drawn.pixel(230, 99), palette[41], 30));
    CHECK_FALSE(is(drawn.pixel(230, 101), palette[41], 30));
    CHECK_FALSE(is(drawn.pixel(261, 100), palette[41], 30));

    // Below the view's rectangle, where no item draws: black (classic's frame there).
    CHECK(is(drawn.pixel(320, 400), palette[0]));
    CHECK(is(drawn.pixel(5, 470), palette[0]));
    CHECK_FALSE(is(drawn.pixel(320, 50), palette[0]));
}

TEST_CASE("modern overlay: a text's glyphs traced and drawn, the status line across a wide target")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    Overlaid drawn;

    REQUIRE(drawn.make(*context));

    // A converted font of the drawing form, 8 x 8: 'A' a box of 6 x 6 from (1, 1), ' ' empty.
    std::array<uint8_t, 6 + 256 * 8> font{};

    font[0] = 1;
    font[2] = 8;
    font[4] = 8;

    for (size_t row = 1; row <= 6; ++row)
    {
        font[6 + 'A' * 8 + row] = 0x7E;
    }

    scene::OverlayList& list = *drawn.list;

    list.setPart(scene::OverlayPart::StatusLine);
    list.state().colour = 42;
    list.rectangle(0, 464, 639, 479);
    list.state().colour = 41;
    list.setFont(scene::OverlayFont::Font8x8, font);

    const std::array<char, 3> textA = {'A', ' ', 'A'};

    list.text(8, 466, textA, 3);
    list.text(620, 466, std::span<const char>(textA.data(), 1), 1);
    list.setPart(scene::OverlayPart::None);
    REQUIRE(drawn.capture(1920, 1080));

    const data::FramePalette palette = overlayPalette();
    const modern::OverlayReport& report = drawn.renderer->overlayReport();

    CHECK(report.items == 3);
    CHECK(report.glyphsTraced == 1); // 'A' once (the space has no outline)
    CHECK(report.glyphsMissing == 0);

    // The bar across the whole width (2.25 pixels per the frame's): rows 1044 .. 1079.
    CHECK(is(drawn.pixel(2, 1075), palette[42], 2));
    CHECK(is(drawn.pixel(1917, 1046), palette[42], 2));
    CHECK(is(drawn.pixel(960, 1060), palette[42], 2));

    // The first 'A' from the target's left: its box's middle at frame (8 + 3.5, 466 + 3.5).
    CHECK(is(drawn.pixel(26, 1056), palette[41], 8));

    // The space between: the bar's.
    CHECK(is(drawn.pixel(44, 1056), palette[42], 8));

    // The last 'A' at the frame's x 620: from the left edge too (only the bar's end at the frame's last column).
    CHECK(is(drawn.pixel(1403, 1056), palette[41], 8));
    CHECK(is(drawn.pixel(1660, 1056), palette[42], 2));

    // Above the bar, outside the centred frame: the world (the sky), not black.
    CHECK_FALSE(is(drawn.pixel(50, 500), palette[0], 4));
}

namespace
{
// A HUD symbol of the file's form, 120 x 120, a frame around it: a cell of 488 x 488 texels (4 a pixel), so the atlas
// holds 15 beside a text.
std::array<uint8_t, 10 + 120 * 15> largeSymbol()
{
    std::array<uint8_t, 10 + 120 * 15> bytes{};

    bytes[0] = 120;
    bytes[2] = 120;
    bytes[4] = 60;
    bytes[6] = 60;
    bytes[8] = 15; // bytes a row

    for (size_t row = 0; row < 120; ++row)
    {
        for (size_t i = 0; i < 15; ++i)
        {
            const bool edge = row < 2 || row >= 118;

            bytes[10 + row * 15 + i] = static_cast<uint8_t>(edge ? 0xFF : i == 0 ? 0xC0 : i == 14 ? 0x03 : 0);
        }
    }

    return bytes;
}
} // namespace

TEST_CASE("modern overlay: every glyph of a picture drawn when the atlas starts again within it")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    std::array<uint8_t, 6 + 256 * 8> font{};

    font[0] = 1;
    font[2] = 8;
    font[4] = 8;

    for (size_t row = 1; row <= 6; ++row)
    {
        font[6 + 'A' * 8 + row] = 0x7E;
        font[6 + 'B' * 8 + row] = 0x7E;
    }

    std::vector<std::array<uint8_t, 10 + 120 * 15>> symbols(16, largeSymbol());
    const std::array<char, 2> text = {'A', 'B'};

    const auto fill = [&](scene::OverlayList& list, size_t from, size_t to)
    {
        list.begin(scene::OverlayState{});
        list.state().colour = 41;
        list.setFont(scene::OverlayFont::Font8x8, font);
        list.text(300, 300, text, 2);

        for (size_t i = from; i < to; ++i)
        {
            list.symbol(symbols[i], 80 + 30 * static_cast<int32_t>(i), 100);
        }
    };

    Overlaid drawn;

    REQUIRE(drawn.make(*context));
    fill(*drawn.list, 0, 15); // full but for a little
    REQUIRE(drawn.capture(640, 480));
    CHECK(drawn.renderer->overlayReport().glyphsMissing == 0);
    fill(*drawn.list, 15, 16); // the text is there, the symbol has no room any more
    REQUIRE(drawn.capture(640, 480));
    CHECK(drawn.renderer->overlayReport().glyphsMissing == 0);

    const data::FramePalette palette = overlayPalette();

    CHECK(is(drawn.pixel(303, 303), palette[41], 8)); // 'A'
    CHECK(is(drawn.pixel(311, 303), palette[41], 8)); // 'B'

    // The whole picture as one that began with an empty atlas.
    Overlaid fresh;

    REQUIRE(fresh.make(*context));
    fill(*fresh.list, 15, 16);
    REQUIRE(fresh.capture(640, 480));

    size_t different = 0;

    for (size_t i = 0; i < fresh.rgba.size(); ++i)
    {
        different += fresh.rgba[i] != drawn.rgba[i] ? 1u : 0u;
    }

    CHECK(different == 0);
}

namespace
{
// A cockpit picture of form 1 written by the test: `width` x 480 from the frame's column `left` (its hot spot so), its
// pixels a slanted edge continuous over the frame's columns (red below it, green above), a staircase to smooth.
std::vector<uint8_t> edgePicture(int32_t left, int32_t width)
{
    std::vector<uint8_t> file;

    const auto put16 = [&](int32_t v)
    {
        file.push_back(static_cast<uint8_t>(static_cast<uint32_t>(v) & 0xFF));
        file.push_back(static_cast<uint8_t>((static_cast<uint32_t>(v) >> 8) & 0xFF));
    };

    put16(0x0149);
    put16(width);
    put16(480);
    put16(-left);
    put16(0);
    put16(0);

    for (int32_t y = 0; y < 480; ++y)
    {
        for (int32_t x = left; x < left + width; ++x)
        {
            file.push_back(y * 3 > x + 300 ? 40 : 41);
        }
    }

    return file;
}

struct EdgeCockpit
{
    std::vector<uint8_t> front = edgePicture(0, 640);
    std::vector<uint8_t> leftSide = edgePicture(-320, 320);
    std::vector<uint8_t> rightSide = edgePicture(640, 320);

    // The list as the cockpit makes it straight ahead: the front chosen, all five recorded (two of them none).
    void cockpit(scene::OverlayList& list, bool recorded) const
    {
        list.setCentre(0, 0);
        list.setPart(scene::OverlayPart::Cockpit);

        scene::CockpitRecord& record = list.cockpit();

        record.drawn = recorded;
        record.start = static_cast<uint16_t>(list.count());
        record.state = list.state();
        record.pictures = {front, leftSide, rightSide, std::span<const uint8_t>{}, std::span<const uint8_t>{}};
        list.picture(front, 0, 0);
        list.setPart(scene::OverlayPart::None);
    }

    // The three as one picture of the columns the clip widened by `extra` holds, no cockpit recorded.
    static void one(scene::OverlayList& list, const std::vector<uint8_t>& whole, int32_t extra)
    {
        list.setClip(scene::OverlayClip{static_cast<int16_t>(-extra), 0, static_cast<int16_t>(639 + extra), 479});
        list.setPart(scene::OverlayPart::Cockpit);
        list.picture(whole, 0, 0);
        list.setPart(scene::OverlayPart::None);
    }
};

// How many pixels of the columns given differ by more than `within` in a channel.
size_t differing(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b, int32_t width, int32_t height,
                 int32_t from, int32_t to, int within)
{
    size_t count = 0;

    for (int32_t y = 0; y < height; ++y)
    {
        for (int32_t x = from; x < to; ++x)
        {
            const size_t i = (static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4;

            for (size_t c = 0; c < 3; ++c)
            {
                const int d = static_cast<int>(a[i + c]) - static_cast<int>(b[i + c]);

                if (d > within || -d > within)
                {
                    ++count;
                    break;
                }
            }
        }
    }

    return count;
}
} // namespace

TEST_CASE("modern overlay: the cockpit's sides in 16:9 and 21:9 continue the panel without a seam; 4:3 unchanged")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    const EdgeCockpit cockpit;
    const data::FramePalette palette = overlayPalette();

    for (const int32_t width : {1920, 2560})
    {
        CAPTURE(width);

        const modern::OverlayMapping mapping = modern::overlayMapping(width, 1080);
        const int32_t extra = static_cast<int32_t>(std::ceil(mapping.left / mapping.scale));

        // The front with its sides composed.
        Overlaid sides;

        REQUIRE(sides.make(*context));
        cockpit.cockpit(*sides.list, true);
        REQUIRE(sides.capture(width, 1080));

        const modern::OverlayReport& report = sides.renderer->overlayReport();

        CHECK(report.sides);
        CHECK(report.sidePictures == 3);
        CHECK(report.pictures == 1);

        // Kept: drawn again as it is, and with another palette whose changed colour it has not; another colour of its
        // own draws the composed picture again, not composes it.
        std::vector<uint8_t> first = sides.rgba;

        REQUIRE(sides.capture(width, 1080));
        CHECK(report.sides);
        CHECK(report.picturesMade == 0);
        CHECK(sides.rgba == first);
        sides.snapshot->palette[50] = data::Rgb{1, 2, 3};
        REQUIRE(sides.capture(width, 1080));
        CHECK(report.picturesMade == 0);
        CHECK(sides.rgba == first);

        const data::Rgb own = sides.snapshot->palette[40];

        sides.snapshot->palette[40] = data::Rgb{1, 2, 3};
        REQUIRE(sides.capture(width, 1080));
        CHECK(report.picturesMade == 1);
        CHECK(report.sidePictures == 3);
        CHECK(sides.rgba != first);
        sides.snapshot->palette[40] = own;
        REQUIRE(sides.capture(width, 1080));
        CHECK(report.picturesMade == 1);
        CHECK(sides.rgba == first);

        // The three as one picture of the same columns drawn alone in the same wide clip.
        const std::vector<uint8_t> whole = edgePicture(-extra, 640 + 2 * extra);
        Overlaid one;

        REQUIRE(one.make(*context));
        EdgeCockpit::one(*one.list, whole, extra);
        REQUIRE(one.capture(width, 1080));
        CHECK_FALSE(one.renderer->overlayReport().sides);

        // Every pixel the same: the edge smoothed across the seams as within one picture.
        CHECK(differing(sides.rgba, one.rgba, width, 1080, 0, width, 0) == 0);

        // The sides covered: the target's first and last columns show the edge's colours, not the sky.
        CHECK(is(sides.pixel(2, 1070), palette[40], 2));
        CHECK(is(sides.pixel(2, 10), palette[41], 2));
        CHECK(is(sides.pixel(width - 3, 10), palette[41], 2));
    }

    // 4:3: the record changes nothing.
    {
        Overlaid recorded;

        REQUIRE(recorded.make(*context));
        cockpit.cockpit(*recorded.list, true);
        REQUIRE(recorded.capture(1440, 1080));
        CHECK_FALSE(recorded.renderer->overlayReport().sides);

        Overlaid plain;

        REQUIRE(plain.make(*context));
        cockpit.cockpit(*plain.list, false);
        REQUIRE(plain.capture(1440, 1080));
        CHECK(recorded.rgba == plain.rgba);
    }
}

TEST_CASE("modern overlay: an enlarged picture's staircase drawn as a straight edge, the same after a larger picture")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    const std::vector<uint8_t> large = edgePicture(0, 640);
    const std::vector<uint8_t> small = edgePicture(200, 60);
    const data::FramePalette palette = overlayPalette();

    const auto show = [&](Overlaid& drawn, bool both)
    {
        REQUIRE(drawn.make(*context));
        drawn.list->setCentre(0, 0);

        if (both)
        {
            drawn.list->picture(large, 0, 0);
        }

        drawn.list->picture(small, 0, 0);
        REQUIRE(drawn.capture(1440, 1080));
        CHECK(drawn.renderer->overlayReport().picturesMade == (both ? 2 : 1));
    };

    Overlaid alone;

    show(alone, false);

    // The edge falls a pixel in three; as squares it would lie up to a half of the picture's pixels off the line, 1.1
    // of the target's. Where it lies in a column: by how much of the column each colour has.
    for (int32_t x = 470; x < 570; ++x)
    {
        CAPTURE(x);

        float above = 0.0f;

        for (int32_t y = 0; y < 1080; ++y)
        {
            const float share = static_cast<float>(alone.pixel(x, y).g - palette[40].g) /
                                static_cast<float>(palette[41].g - palette[40].g);

            above += share < 0.0f ? 0.0f : share > 1.0f ? 1.0f : share;
        }

        const float column = (static_cast<float>(x) + 0.5f) / 2.25f;

        CHECK(near1(above, ((column - 0.5f + 300.0f) / 3.0f + 0.5f) * 2.25f, 0.8f));
    }

    // What the larger one left in the pictures it was made through is not seen in the small one's.
    Overlaid after;

    show(after, true);
    CHECK(differing(alone.rgba, after.rgba, 1440, 1080, 450, 585, 0) == 0);
}

TEST_CASE("modern overlay: a lamp recolours the panel's pixels where the pan has it, in 4:3 and with the sides")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    static constexpr std::array<uint16_t, reborn::core::fixed::TrigTables::kSineEntries> kSine{};
    static constexpr std::array<uint16_t, reborn::core::fixed::TrigTables::kArctangentEntries> kArctangent{};
    const reborn::core::fixed::TrigTables trig{kSine, kArctangent};
    const EdgeCockpit cockpit;
    const data::FramePalette palette = overlayPalette();

    for (const int32_t width : {1440, 1920})
    {
        CAPTURE(width);

        Overlaid drawn;

        REQUIRE(drawn.make(*context));

        // The first warning lamp: columns 100 .. 119 and rows 300 .. 319 of the panel, all of its unlit colour there.
        drawn.data->instruments.warningLamps[0] = {30, 32, 100, 300, 119, 320};

        scene::OverlayList& list = *drawn.list;

        // The panel looked down at: everything 100 rows higher.
        scene::CockpitRecord& record = list.cockpit();

        list.setCentre(0, -100);
        list.setPart(scene::OverlayPart::Cockpit);
        record.drawn = true;
        record.start = 0;
        record.state = list.state();
        record.pictures = {cockpit.front, cockpit.leftSide, cockpit.rightSide, std::span<const uint8_t>{},
                           std::span<const uint8_t>{}};
        list.picture(cockpit.front, 0, 0);
        list.setPart(scene::OverlayPart::None);
        record.instrumentsStart = static_cast<uint16_t>(list.count());
        record.instrumentsState = list.state();
        record.inputs.warningLamps = 1;
        record.trig.emplace(trig);

        scene::InstrumentState state;

        scene::chooseInstruments(list.state(), false, state);
        scene::drawInstruments(list, *drawn.data, {}, record.inputs, false, trig, scene::SlipBalls::Stay, state);
        record.instruments = state;
        record.instrumentsEnd = static_cast<uint16_t>(list.count());
        list.setCentre(0, 0);
        REQUIRE(drawn.capture(width, 1080));
        CHECK(drawn.renderer->overlayReport().sides == (width == 1920));

        const modern::OverlayMapping mapping = modern::overlayMapping(width, 1080);
        const auto at = [&](float x, float y)
        { return drawn.pixel(static_cast<int32_t>(mapping.x(x)), static_cast<int32_t>(mapping.y(y))); };

        CHECK(is(at(110.0f, 210.0f), palette[42], 2));
        CHECK(is(at(101.5f, 201.5f), palette[42], 2));
        CHECK(is(at(118.5f, 218.5f), palette[42], 2));
        CHECK(is(at(97.0f, 210.0f), palette[40], 2));
        CHECK(is(at(123.0f, 210.0f), palette[40], 2));
        CHECK(is(at(110.0f, 223.0f), palette[40], 2));
        CHECK(is(at(110.0f, 310.0f), palette[40], 2)); // where it lies without the pan
    }
}

TEST_CASE("modern overlay: a panel with gaps the same with the world left out where it hides it")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    // A picture of form 2 over the whole frame: a round window, and a gap of a pixel in the panel under it.
    std::vector<uint8_t> file;

    const auto put16 = [&](int32_t v)
    {
        file.push_back(static_cast<uint8_t>(static_cast<uint32_t>(v) & 0xFF));
        file.push_back(static_cast<uint8_t>((static_cast<uint32_t>(v) >> 8) & 0xFF));
    };

    put16(0x0249);
    put16(640);
    put16(480);
    put16(0);
    put16(0);
    put16(0);

    const size_t offsets = file.size();

    file.resize(offsets + size_t{4} * 481);

    const auto offsetAt = [&](size_t row)
    {
        for (size_t b = 0; b < 4; ++b)
        {
            file[offsets + row * 4 + b] = static_cast<uint8_t>(file.size() >> (8 * b) & 0xFF);
        }
    };

    for (int32_t y = 0; y < 480; ++y)
    {
        offsetAt(static_cast<size_t>(y));

        const int32_t away = y - 160;
        const int32_t half = away * away < 150 * 150
                                 ? static_cast<int32_t>(std::sqrt(static_cast<double>(150 * 150 - away * away)))
                                 : (y == 400 ? 1 : 0);

        put16(2);
        put16(0);
        put16(320 - half);

        for (int32_t x = 0; x < 320 - half; ++x)
        {
            file.push_back(static_cast<uint8_t>(40 + (x / 7 + y / 5) % 3));
        }

        put16(2 * half);
        put16(320 - half);

        for (int32_t x = 0; x < 320 - half; ++x)
        {
            file.push_back(static_cast<uint8_t>(40 + (x / 5 + y / 7) % 3));
        }
    }

    offsetAt(480);

    // As large as it is, made smaller by the small chip's settings, enlarged; a window wider than it.
    struct Size
    {
        int32_t width;
        int32_t height;
        modern::OverlaySettings settings;
    };

    for (const Size& size :
         {Size{640, 480, {}}, Size{640, 360, modern::kSmallOverlay}, Size{1280, 960, {}}, Size{1280, 720, {}}})
    {
        CAPTURE(size.width);
        CAPTURE(size.height);

        std::array<Overlaid, 2> drawn;

        for (size_t i = 0; i < drawn.size(); ++i)
        {
            REQUIRE(drawn[i].make(*context, size.settings));
            drawn[i].renderer->setApartFirst(i == 1);
            drawn[i].list->picture(file, 0, 0);
            REQUIRE(drawn[i].capture(size.width, size.height));
            CHECK(drawn[i].renderer->overlayReport().pictures == 1);
            CHECK(drawn[i].renderer->overlayReport().covering == i);
        }

        CHECK(drawn[0].rgba == drawn[1].rgba);

        const data::Rgb sky = drawn[1].pixel(size.width / 2, size.height / 4);

        CHECK(is(sky, data::Rgb{120, 160, 200}, 40));
    }
}

TEST_CASE("modern overlay: neighbours alike in one draw whatever their colour, another clip or kind begins the next")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    Overlaid drawn;

    REQUIRE(drawn.make(*context));
    drawn.snapshot->camera.rect.set(0, 0, 640, 480); // no black outside the view

    scene::OverlayList& list = *drawn.list;

    list.state().colour = 41;
    list.line(200, 100, 260, 100);
    list.line(200, 110, 260, 110);
    list.rectangle(300, 100, 319, 120);
    REQUIRE(drawn.capture(640, 480));

    const modern::OverlayReport& report = drawn.renderer->overlayReport();

    CHECK(report.items == 3);
    CHECK(report.draws == 1);
    list.state().colour = 40;
    list.rectangle(310, 110, 329, 130); // over the last one: drawn after it
    list.setClip(scene::OverlayClip{0, 0, 639, 199});
    list.rectangle(400, 190, 419, 210); // its rows from 200 on cut
    REQUIRE(drawn.capture(640, 480));
    CHECK(report.items == 5);
    CHECK(report.draws == 2);

    const data::FramePalette palette = overlayPalette();

    CHECK(is(drawn.pixel(305, 105), palette[41]));
    CHECK(is(drawn.pixel(315, 115), palette[40]));
    CHECK(is(drawn.pixel(410, 195), palette[40]));
    CHECK_FALSE(is(drawn.pixel(410, 205), palette[40], 30));
}

TEST_CASE("modern overlay: a small chip's settings: a picture made smaller the mean of its pixels, the glyphs whole")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    // A picture of 8 x 480 whose columns are 40 and 42 in turns: at three quarters each pixel of the target covers one
    // and a third of its columns.
    std::vector<uint8_t> stripes = {0x49, 0x01, 8, 0, 0xE0, 0x01, 0, 0, 0, 0, 0, 0};

    for (size_t i = 0; i < size_t{8} * 480; ++i)
    {
        stripes.push_back(i % 2 == 0 ? 40 : 42);
    }

    std::array<uint8_t, 6 + 256 * 8> font{};

    font[0] = 1;
    font[2] = 8;
    font[4] = 8;

    for (size_t row = 1; row <= 6; ++row)
    {
        font[6 + 'A' * 8 + row] = 0x7E;
    }

    const data::FramePalette palette = overlayPalette();

    const auto show = [&](Overlaid& drawn, const modern::OverlaySettings& settings)
    {
        REQUIRE(drawn.make(*context, settings));

        scene::OverlayList& list = *drawn.list;

        list.picture(stripes, 100, 0);
        list.state().colour = 41;
        list.setFont(scene::OverlayFont::Font8x8, font);
        list.text(200, 200, std::array<char, 1>{'A'}, 1);
        REQUIRE(drawn.capture(480, 360));

        const modern::OverlayReport& report = drawn.renderer->overlayReport();

        CHECK(report.pictures == 1);
        CHECK(report.glyphsMissing == 0);

        // The glyph's box: the frame's 201 .. 206, the target's 150.75 .. 155.25.
        CHECK(is(drawn.pixel(152, 152), palette[41], 8));
    };

    Overlaid usual;

    show(usual, {});

    // The nearest: columns 0 and 3. (Pixel 76's middle lies on the edge of two columns: each driver takes its own.)
    CHECK(is(usual.pixel(75, 100), palette[40]));
    CHECK(is(usual.pixel(77, 100), palette[42]));

    const auto mixed = [&](int first, int second) // so many quarters of 40's colour and of 42's
    {
        const auto of = [&](int a, int b) { return static_cast<uint8_t>((a * first + b * second + 2) / 4); };

        return data::Rgb{of(palette[40].r, palette[42].r), of(palette[40].g, palette[42].g),
                         of(palette[40].b, palette[42].b)};
    };

    for (const bool inTwo : {true, false}) // an E7's way, an 808's
    {
        CAPTURE(inTwo);

        modern::OverlaySettings settings = modern::kSmallOverlay;

        settings.reducedInTwo = inTwo;

        Overlaid small;

        show(small, settings);
        CHECK(is(small.pixel(75, 100), mixed(3, 1), 2)); // column 0 whole and a third of column 1
        CHECK(is(small.pixel(76, 100), mixed(2, 2), 2)); // two thirds of each of columns 1 and 2
        CHECK(is(small.pixel(77, 100), mixed(1, 3), 2)); // a third of column 2 and column 3 whole
    }
}

TEST_CASE("modern overlay: what is of one colour joins an earlier draw, over another colour it does not")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    std::array<uint8_t, 6 + 256 * 8> font{};

    font[0] = 1;
    font[2] = 8;
    font[4] = 8;

    for (size_t row = 1; row <= 6; ++row)
    {
        font[6 + 'A' * 8 + row] = 0x7E;
    }

    const std::array<char, 1> text = {'A'};
    const data::FramePalette palette = overlayPalette();

    for (const uint8_t second : {uint8_t{41}, uint8_t{40}})
    {
        CAPTURE(second);

        Overlaid drawn;

        REQUIRE(drawn.make(*context));
        drawn.snapshot->camera.rect.set(0, 0, 640, 480); // no black outside the view

        scene::OverlayList& list = *drawn.list;

        list.setFont(scene::OverlayFont::Font8x8, font);
        list.state().colour = 41;
        list.rectangle(100, 100, 119, 120);
        list.text(200, 100, text, 1);
        list.state().colour = second;
        list.rectangle(200, 100, 203, 120); // over the letter's left part
        list.state().colour = 41;
        list.text(220, 100, text, 1);
        list.line(300, 100, 340, 100);
        REQUIRE(drawn.capture(640, 480));
        CHECK(drawn.renderer->overlayReport().draws == (second == 41 ? 2 : 4));
        CHECK(is(drawn.pixel(110, 110), palette[41], 1));
        CHECK(is(drawn.pixel(202, 103), palette[second], 1));
        CHECK(is(drawn.pixel(205, 103), palette[41], 8));
        CHECK(is(drawn.pixel(223, 103), palette[41], 8));
        CHECK(is(drawn.pixel(320, 100), palette[41], 2));
    }
}

TEST_CASE("modern overlay: a small chip's settings: a symbol's strokes drawn as lines on its pixels")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    // A scale of the file's form, 8 x 100, its hot spot at its foot: a stem in column 7, a tick of 5 pixels from
    // column 3 at every 33rd row.
    std::array<uint8_t, 10 + 100> scale{};

    scale[0] = 8;
    scale[2] = 100;
    scale[4] = 7;
    scale[6] = 99;
    scale[8] = 1;

    for (size_t row = 0; row < 100; ++row)
    {
        scale[10 + row] = row % 33 == 0 ? 0x1F : 0x01;
    }

    const data::FramePalette palette = overlayPalette();

    const auto show = [&](Overlaid& drawn, const modern::OverlaySettings& settings, int32_t width, int32_t height)
    {
        REQUIRE(drawn.make(*context, settings));
        drawn.list->state().colour = 41;
        drawn.list->symbol(scale, 300, 250); // the stem in column 300, rows 151 .. 250
        REQUIRE(drawn.capture(width, height));
        CHECK(drawn.renderer->overlayReport().glyphsMissing == 0);
    };

    Overlaid lines;

    show(lines, modern::kSmallOverlay, 640, 480);
    CHECK(lines.renderer->overlayReport().strokes == 5);
    CHECK(lines.renderer->overlayReport().glyphsTraced == 0);
    CHECK(lines.renderer->overlayReport().atlasTexels == 0);
    CHECK(lines.renderer->overlayReport().draws == 1);

    // Classic's pixels, and no others.
    for (int32_t y = 145; y < 256; ++y)
    {
        for (int32_t x = 290; x < 306; ++x)
        {
            CAPTURE(x);
            CAPTURE(y);

            const bool set = y > 150 && y < 251 && (x == 300 || (x > 295 && x < 300 && (y - 151) % 33 == 0));

            CHECK(is(lines.pixel(x, y), palette[41], set ? 1 : 30) == set);
        }
    }

    // At the phones' three quarters the same light as from an atlas of 8 texels a pixel, no more where strokes meet.
    modern::OverlaySettings fine = modern::kSmallOverlay;

    fine.strokesAsLines = false;
    fine.atlasSide = 2048;
    fine.atlasOversample = 8;
    fine.largestCell = 512 * 512;

    Overlaid small;
    Overlaid traced;

    show(small, modern::kSmallOverlay, 640, 360);
    show(traced, fine, 640, 360);
    CHECK(traced.renderer->overlayReport().strokes == 0);
    CHECK(traced.renderer->overlayReport().glyphsTraced == 1);
    CHECK(differing(small.rgba, traced.rgba, 640, 360, 0, 640, 24) == 0);

    // The defaults know no strokes.
    Overlaid usual;

    show(usual, {}, 640, 480);
    CHECK(usual.renderer->overlayReport().strokes == 0);
    CHECK(usual.renderer->overlayReport().glyphsTraced == 1);
}

TEST_CASE("modern overlay: a small chip's settings: a symbol's strokes kept when the atlas starts again with it")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    // The large frame with an upright stroke within it: the frame in the atlas, the stroke a line.
    constexpr size_t kSymbols = 40;
    std::array<uint8_t, 10 + 120 * 15> symbol = largeSymbol();

    for (size_t row = 20; row < 100; ++row)
    {
        symbol[10 + row * 15 + 7] = 0x01; // column 63
    }

    std::vector<std::array<uint8_t, 10 + 120 * 15>> symbols(kSymbols, symbol);
    Overlaid drawn;

    REQUIRE(drawn.make(*context, modern::kSmallOverlay));

    const auto show = [&](Overlaid& shown, size_t i)
    {
        shown.list->begin(scene::OverlayState{});
        shown.list->state().colour = 41;
        shown.list->symbol(symbols[i], 200, 200);
        REQUIRE(shown.capture(640, 480));
        CHECK(shown.renderer->overlayReport().glyphsMissing == 0);
        CHECK(shown.renderer->overlayReport().strokes == 1);
    };

    Overlaid fresh;

    REQUIRE(fresh.make(*context, modern::kSmallOverlay));
    show(fresh, 0);

    bool again = false;

    for (size_t i = 0; i < kSymbols; ++i)
    {
        const size_t before = drawn.renderer->overlayReport().atlasTexels;

        show(drawn, i);
        again = again || drawn.renderer->overlayReport().atlasTexels < before;
        CHECK(differing(drawn.rgba, fresh.rgba, 640, 480, 0, 640, 0) == 0);
    }

    CHECK(again);
}

TEST_CASE("modern overlay: a thick line drawn once over its whole width")
{
    reborn::render::gl::Functions* context = glTestContext();

    REQUIRE(context != nullptr);

    Overlaid drawn;

    REQUIRE(drawn.make(*context));

    scene::OverlayList& list = *drawn.list;

    list.state().colour = 41;
    list.thickLine(200, 100, 260, 100, 2); // rows 100 and 101
    list.thickLine(200, 200, 260, 200, 3); // rows 199 .. 201
    REQUIRE(drawn.capture(640, 480));

    const data::FramePalette palette = overlayPalette();

    for (const int32_t row : {100, 101, 199, 200, 201})
    {
        CAPTURE(row);
        CHECK(is(drawn.pixel(230, row), palette[41], 2));
    }

    for (const int32_t row : {99, 102, 198, 202})
    {
        CAPTURE(row);
        CHECK_FALSE(is(drawn.pixel(230, row), palette[41], 30));
    }
}
