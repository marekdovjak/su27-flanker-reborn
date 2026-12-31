// The touch controls' drawing (render/touch, .claude/docs/touch.md "The picture"): shapes drawn into a target of the
// context and read back: their colours over what was there, their edges' share of the pixels, a border, a turned
// stroke, the controls of an iPad where the layout has them; what a renderer draws after them unchanged.
#include <doctest/doctest.h>

#include "gl/GlTestContext.h"
#include "render/classic/FramePresenter.h"
#include "render/touch/TouchPainter.h"
#include "scene/TouchControls.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace gl = reborn::render::gl;
namespace scene = reborn::scene;
using reborn::render::touch::TouchPainter;

namespace
{

struct Area
{
    const gl::Functions& f;
    gl::Target target{};
    int width;
    int height;
    bool made = false;
    std::unique_ptr<TouchPainter> painter = std::make_unique<TouchPainter>();

    Area(int w, int h) : f(*glTestContext()), width(w), height(h)
    {
        while (f.getError() != gl::kNoError)
        {
        }

        std::array<char, 1024> log{};

        made = gl::makeTarget(f, target, w, h) && painter->create(f, log.data(), log.size());
        INFO(log.data());
        CHECK(made);
        f.bindFramebuffer(gl::kFramebuffer, target.framebuffer);
        fill(0.0f, 0.0f, 0.0f);
    }

    ~Area()
    {
        painter->destroy();
        gl::deleteTarget(f, target);
        f.bindFramebuffer(gl::kFramebuffer, f.windowFramebuffer);
    }

    void fill(float r, float g, float b) const
    {
        f.viewport(0, 0, width, height);
        f.clearColor(r, g, b, 1.0f);
        f.clear(gl::kColorBufferBit);
    }

    std::vector<uint8_t> read() const
    {
        std::vector<uint8_t> rgba(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);

        f.pixelStorei(gl::kPackAlignment, 4);
        f.readPixels(0, 0, width, height, gl::kRgba, gl::kUnsignedByte, rgba.data());
        CHECK(f.getError() == gl::kNoError);

        return rgba;
    }

    // A channel at (x, y) from the top left.
    int at(const std::vector<uint8_t>& rgba, int x, int y, int channel) const
    {
        return rgba[(static_cast<size_t>(height - 1 - y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4 +
                    static_cast<size_t>(channel)];
    }

    double sum(const std::vector<uint8_t>& rgba, int channel) const
    {
        double all = 0.0;

        for (size_t i = static_cast<size_t>(channel); i < rgba.size(); i += 4)
        {
            all += rgba[i] / 255.0;
        }

        return all;
    }
};

scene::TouchShape shape(float x, float y, float halfLong, float halfThick, float corner)
{
    scene::TouchShape s;

    s.x = x;
    s.y = y;
    s.halfLong = halfLong;
    s.halfThick = halfThick;
    s.corner = corner;
    s.fill = {1.0f, 1.0f, 1.0f, 1.0f};

    return s;
}

} // namespace

TEST_CASE("touch painter: a box's place and colour, half transparent over the picture")
{
    if (glTestContext() == nullptr)
    {
        return;
    }

    Area a(200, 100);

    a.fill(0.0f, 0.0f, 1.0f);

    scene::TouchShape s = shape(50.0f, 30.0f, 20.0f, 10.0f, 0.0f); // 30..70 across, 20..40 down from the top

    s.fill = {1.0f, 0.0f, 0.0f, 0.5f};
    a.painter->draw({&s, 1}, a.width, a.height);

    const std::vector<uint8_t> rgba = a.read();

    for (const int x : {30, 50, 69})
    {
        for (const int y : {20, 30, 39})
        {
            CAPTURE(x);
            CAPTURE(y);
            CHECK(std::abs(a.at(rgba, x, y, 0) - 128) <= 1);
            CHECK(std::abs(a.at(rgba, x, y, 2) - 128) <= 1);
            CHECK(a.at(rgba, x, y, 3) == 255); // the window stays opaque
        }
    }

    CHECK(a.at(rgba, 29, 30, 0) == 0);
    CHECK(a.at(rgba, 70, 30, 0) == 0);
    CHECK(a.at(rgba, 50, 19, 0) == 0);
    CHECK(a.at(rgba, 50, 40, 0) == 0);
    CHECK(a.at(rgba, 50, 69, 0) == 0);
    CHECK(a.at(rgba, 0, 0, 2) == 255);
}

TEST_CASE("touch painter: edges by their share, a circle, a border, a turned stroke")
{
    if (glTestContext() == nullptr)
    {
        return;
    }

    Area a(200, 200);
    constexpr double kPi = 3.14159265358979;

    const auto drawn = [&](const scene::TouchShape& s)
    {
        a.fill(0.0f, 0.0f, 0.0f);
        a.painter->draw({&s, 1}, a.width, a.height);

        return a.sum(a.read(), 0);
    };

    CHECK(drawn(shape(100.3f, 99.6f, 40.0f, 40.0f, 40.0f)) == doctest::Approx(kPi * 1600.0).epsilon(0.005));
    CHECK(drawn(shape(100.25f, 100.0f, 30.0f, 12.0f, 0.0f)) == doctest::Approx(60.0 * 24.0).epsilon(0.005));

    // The border alone, 3 wide, inside the edge.
    scene::TouchShape ring = shape(100.0f, 100.0f, 40.0f, 40.0f, 40.0f);

    ring.fill = {};
    ring.line = {1.0f, 1.0f, 1.0f, 1.0f};
    ring.border = 3.0f;
    CHECK(drawn(ring) == doctest::Approx(kPi * (1600.0 - 37.0 * 37.0)).epsilon(0.01));

    // A capsule turned by 30 degrees has the size of the one that lies, and lies along its way (down to the right).
    scene::TouchShape stroke = shape(100.0f, 100.0f, 50.0f, 4.0f, 4.0f);
    const double size = 8.0 * 92.0 + kPi * 16.0;

    CHECK(drawn(stroke) == doctest::Approx(size).epsilon(0.01));
    stroke.alongX = 0.8660254f;
    stroke.alongY = 0.5f;
    CHECK(drawn(stroke) == doctest::Approx(size).epsilon(0.01));

    const std::vector<uint8_t> rgba = a.read();

    CHECK(a.at(rgba, 134, 120, 0) == 255);
    CHECK(a.at(rgba, 134, 80, 0) == 0);
}

TEST_CASE("touch painter: an iPad's controls where the layout has them, more of them than one draw takes")
{
    if (glTestContext() == nullptr)
    {
        return;
    }

    Area a(1180, 820);

    a.fill(0.3f, 0.4f, 0.5f);

    const std::vector<uint8_t> before = a.read();
    const auto controls = std::make_unique<scene::TouchControls>();

    controls->setArea({1180.0, 820.0, 1.0, 0.0, 0.0, 0.0, 20.0});
    controls->setFlight({});

    std::vector<scene::TouchShape> shapes(scene::TouchControls::kMostShapes);
    const size_t count = controls->shapes(shapes);

    CHECK(count > 256);
    a.painter->draw(std::span<const scene::TouchShape>(shapes).first(count), a.width, a.height);

    const std::vector<uint8_t> after = a.read();

    const auto changed = [&](double x, double y)
    {
        const int px = static_cast<int>(x);
        const int py = static_cast<int>(y);

        return a.at(before, px, py, 0) != a.at(after, px, py, 0) || a.at(before, px, py, 2) != a.at(after, px, py, 2);
    };

    for (const scene::TouchControl control :
         {scene::TouchControl::Fire, scene::TouchControl::Menu, scene::TouchControl::Helmet, scene::TouchControl::Gear,
          scene::TouchControl::Autopilot, scene::TouchControl::Throttle, scene::TouchControl::Stick})
    {
        const scene::TouchBox& box = controls->layout().box(control);

        CAPTURE(static_cast<int>(control));
        CHECK(changed(box.x - box.halfWide * 0.8, box.y));
    }

    CHECK_FALSE(changed(590.0, 410.0)); // the view ahead stays free
    CHECK_FALSE(changed(590.0, 780.0));

    // Nothing given, nothing changed.
    a.painter->draw({}, a.width, a.height);
    CHECK(a.read() == after);
}

TEST_CASE("touch painter: shapes that stand still, move, change, are fewer, in another area")
{
    if (glTestContext() == nullptr)
    {
        return;
    }

    // Two draws' shapes and a few more: a wall of small boxes.
    std::vector<scene::TouchShape> shapes;

    for (int i = 0; i < 150; ++i)
    {
        shapes.push_back(shape(5.0f + 10.0f * static_cast<float>(i % 20), 5.0f + 10.0f * static_cast<float>(i / 20),
                               3.0f, 3.0f, 0.0f));
    }

    Area kept(200, 100);

    const auto same = [&](int width, int height)
    {
        // What the painter that has drawn before draws is what a new one does.
        Area fresh(200, 100);

        fresh.painter->draw(shapes, width, height);

        const std::vector<uint8_t> wanted = fresh.read();

        kept.f.bindFramebuffer(gl::kFramebuffer, kept.target.framebuffer);
        kept.fill(0.0f, 0.0f, 0.0f);
        kept.painter->draw(shapes, width, height);
        CHECK(kept.sum(wanted, 0) > 100.0);
        CHECK(kept.read() == wanted);
    };

    same(200, 100);
    same(200, 100);
    shapes[70].x += 4.0f; // of the second draw
    same(200, 100);
    shapes[2].fill = {0.5f, 0.0f, 1.0f, 0.5f};
    shapes[149].border = 1.0f;
    shapes[149].line = {1.0f, 0.0f, 0.0f, 1.0f};
    same(200, 100);
    same(100, 100);
    shapes.resize(65);
    same(200, 100);
    shapes.resize(64);
    same(200, 100);
}

TEST_CASE("touch painter: the picture drawn after it is the same")
{
    if (glTestContext() == nullptr)
    {
        return;
    }

    Area a(640, 480);
    reborn::render::classic::FramePresenter presenter;
    std::array<char, 1024> log{};

    REQUIRE(presenter.create(a.f, log.data(), log.size()));

    std::vector<uint8_t> indices(640 * 480);
    reborn::data::FramePalette palette{};

    for (size_t i = 0; i < indices.size(); ++i)
    {
        indices[i] = static_cast<uint8_t>(i * 7 + i / 640);
    }

    for (size_t i = 0; i < palette.size(); ++i)
    {
        palette[i] = {static_cast<uint8_t>(i), static_cast<uint8_t>(255 - i), 90};
    }

    presenter.setPalette(palette);
    presenter.setPicture(indices, 640, 480);

    std::vector<uint8_t> first(640 * 480 * 4);
    std::vector<uint8_t> second(first.size());

    REQUIRE(presenter.capture(first));
    a.f.bindFramebuffer(gl::kFramebuffer, a.target.framebuffer);

    const scene::TouchShape s = shape(320.0f, 240.0f, 200.0f, 100.0f, 20.0f);

    a.painter->draw({&s, 1}, a.width, a.height);
    REQUIRE(presenter.capture(second));
    CHECK(first == second);
    presenter.destroy();
}
