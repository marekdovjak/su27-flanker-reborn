// The modern renderer's 2D overlay (.claude/docs/render-modern.md "The overlay"): the overlay's mapping onto any
// target, the HUD's anchor (its pitch line at 0 on the drawn horizon at 4:3, 16:9 and 21:9, computed), the HUD's
// angles and its attitude at a moment, and the list drawn on the hidden window's context: at 640 x 480 a rectangle and
// a level line on classic's pixels, a text's glyphs traced, the parts outside the view black, the status line across a
// wide target; the cockpit's sides in 16:9 and 21:9 (pictures the test writes) the same in every pixel as the three
// pictures drawn as one, the sides covered, and 4:3 unchanged.
#include <doctest/doctest.h>

#include "gl/GlTestContext.h"
#include "render/modern/ModernCamera.h"
#include "render/modern/ModernRenderer.h"
#include "render/modern/OverlayLayout.h"
#include "render/modern/SkyBackdrop.h"
#include "scene/FrameSnapshot.h"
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
    camera.pose.axes.axis[0] = {0x4000, 0, 0};                                     // right
    camera.pose.axes.axis[1] = {0, static_cast<int16_t>(-cosine), static_cast<int16_t>(-sine)}; // down
    camera.pose.axes.axis[2] = {0, static_cast<int16_t>(-sine), cosine};           // ahead
    camera.pose.position = {1000, y, 2000};
    camera.rect.set(0, 0, 640, 480);
    camera.corners = scene::cockpitCorners(camera.rect, 100, 100);
    return camera;
}

} // namespace

TEST_CASE("modern overlay: the original's frame scaled to the height and centred, the status line across")
{
    const modern::OverlayMapping same = modern::overlayMapping(640, 480);
    CHECK(same.scale == 1.0f);
    CHECK(same.left == 0.0f);
    CHECK(same.x(17.0f) == 17.0f);
    CHECK(same.statusX(639.0f) == 639.0f);

    const modern::OverlayMapping wide = modern::overlayMapping(1920, 1080);
    CHECK(wide.scale == 2.25f);
    CHECK(wide.left == 240.0f);
    CHECK(wide.x(0.0f) == 240.0f);
    CHECK(wide.x(640.0f) == 1680.0f);
    CHECK(wide.y(480.0f) == 1080.0f);
    // The status line: its left part from the target's left edge, the frame's last column on at its right edge.
    CHECK(wide.statusX(0.0f) == 0.0f);
    CHECK(wide.statusX(100.0f) == 225.0f);
    CHECK(wide.statusX(640.0f) == 1920.0f);
    CHECK(wide.statusX(639.0f) == 1920.0f - 2.25f);
    CHECK(wide.partX(scene::OverlayPart::StatusLine, 640.0f) == 1920.0f);
    CHECK(wide.partX(scene::OverlayPart::Cockpit, 640.0f) == 1680.0f);

    CHECK(modern::hudPart(scene::OverlayPart::Hud));
    CHECK(modern::hudPart(scene::OverlayPart::HudPitch));
    CHECK_FALSE(modern::hudPart(scene::OverlayPart::Cockpit));
    CHECK_FALSE(modern::hudPart(scene::OverlayPart::StatusLine));
}

TEST_CASE("modern overlay: the HUD's pitch line at 0 on the drawn horizon at 4:3, 16:9 and 21:9")
{
    // The cockpit's camera at its pan's rest: looking down by its look pitch (about 6.7 degrees), the aircraft level,
    // on the sea (the horizon's dip below the level 0 there: higher, the original's horizon lies lower).
    // The HUD's boresight (its centre's pixel 0x13F, 0xB0) moved to the nose's place: the pitch line at 0 is drawn
    // through it, and the horizon (the backdrop's elevation 0) passes within a pixel of it at every aspect.
    const scene::ViewCamera view = pitchedCamera(0, 1912, 16272);
    scene::HudRecord hud;
    hud.drawn = true;
    hud.centreX = 0x13F;
    hud.centreY = 0xB0;
    const modern::Vec3 nose{0.0f, 0.0f, 1.0f};
    for (const std::array<int32_t, 2> size : {std::array<int32_t, 2>{640, 480}, std::array<int32_t, 2>{1920, 1080},
                                              std::array<int32_t, 2>{2560, 1080}})
    {
        CAPTURE(size[0]);
        modern::ModernCamera camera;
        REQUIRE(camera.place(view, modern::CameraTarget{size[0], size[1], modern::kFieldOfViewOriginal}));
        const modern::OverlayMapping mapping = modern::overlayMapping(size[0], size[1]);
        float x = 0.0f;
        float y = 0.0f;
        REQUIRE(modern::noseOnOverlay(camera, mapping, nose, x, y));
        const modern::HudShift shift = modern::hudShift(hud, x, y);
        // The pitch line at 0: through the boresight's pixel's centre, moved.
        const float lineX = mapping.x(static_cast<float>(hud.centreX) + 0.5f + shift.x);
        const float lineY = mapping.y(static_cast<float>(hud.centreY) + 0.5f + shift.y);
        const modern::SkyElevation e = modern::skyElevation(camera, view);
        REQUIRE(e.ok);
        REQUIRE(e.perY != 0.0f);
        const float horizonY = -(e.at + e.perX * lineX) / e.perY;
        CAPTURE(lineY);
        CAPTURE(horizonY);
        CHECK(near1(lineY, horizonY, 1.0f));
        // The shift small at the original's frame: the original's HUD is drawn about where its nose is.
        if (size[0] == 640)
        {
            CHECK(near1(shift.x, 0.0f, 2.0f));
            CHECK(near1(shift.y, 0.0f, 2.0f));
        }
    }
    // No HUD: no shift.
    CHECK(modern::hudShift(scene::HudRecord{}, 5.0f, 5.0f).x == 0.0f);
}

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
        arctangent[i] = static_cast<uint16_t>(std::atan(static_cast<double>(i) / 256.0) * 8192.0 / 3.14159265358979323846 + 0.5);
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
    const scene::HudAttitude moved = modern::attitudeAt(step, scene::smooth::stepPose(from, {}).axes,
                                                        scene::smooth::stepPose(to, {}).axes);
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

    bool make(reborn::render::gl::Functions& f)
    {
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
        const size_t i = (static_cast<size_t>(height - 1 - y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4;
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
        // Kept: drawn again as it is; another palette draws the composed picture again, not composes it.
        std::vector<uint8_t> first = sides.rgba;
        REQUIRE(sides.capture(width, 1080));
        CHECK(report.sides);
        CHECK(report.picturesMade == 0);
        CHECK(sides.rgba == first);
        sides.snapshot->palette[50] = data::Rgb{1, 2, 3};
        REQUIRE(sides.capture(width, 1080));
        CHECK(report.picturesMade == 1);
        CHECK(report.sidePictures == 3);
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
