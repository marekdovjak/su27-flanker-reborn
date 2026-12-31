// The editor's map drawn (render/map, .claude/docs/render-map.md) from a mesh written here: the sea, the land, a hill's
// top where the editor's camera says it is seen, with perspective and without; then a line and a triangle of the page.
#include <doctest/doctest.h>

#include "editor/MapCamera.h"
#include "gl/GlTestContext.h"
#include "render/map/MapGround.h"
#include "render/ui/UiPainter.h"
#include "ui/Canvas.h"
#include "ui/Ui.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace gl = reborn::render::gl;
using namespace reborn;
using render::map::MapGround;
using render::map::MapMesh;
using render::map::MapPart;
using render::map::MapVertex;

namespace
{
constexpr int kWide = 640;
constexpr int kHigh = 480;

void square(MapPart& part, double north, double east, double half, double up, std::array<uint8_t, 3> colour)
{
    const auto first = static_cast<uint16_t>(part.vertices.size());

    for (int corner = 0; corner < 4; ++corner)
    {
        MapVertex v;

        v.north = static_cast<float>(north + ((corner & 1) != 0 ? half : -half));
        v.east = static_cast<float>(east + ((corner & 2) != 0 ? half : -half));
        v.up = static_cast<float>(up);

        for (size_t i = 0; i < 3; ++i)
        {
            v.rgba[i] = colour[i];
        }

        part.vertices.push_back(v);
    }

    for (const int corner : {0, 1, 2, 2, 1, 3})
    {
        part.indices.push_back(static_cast<uint16_t>(first + corner));
    }
}

struct Picture
{
    const gl::Functions& f = *glTestContext();
    gl::Target target{};
    std::vector<uint8_t> rgba = std::vector<uint8_t>(static_cast<size_t>(kWide) * kHigh * 4);

    Picture()
    {
        while (f.getError() != gl::kNoError)
        {
        }

        REQUIRE(gl::makeTarget(f, target, kWide, kHigh));
        f.bindFramebuffer(gl::kFramebuffer, target.framebuffer);
    }

    ~Picture()
    {
        gl::deleteTarget(f, target);
        f.bindFramebuffer(gl::kFramebuffer, f.windowFramebuffer);
    }

    void read()
    {
        f.pixelStorei(gl::kPackAlignment, 4);
        f.readPixels(0, 0, kWide, kHigh, gl::kRgba, gl::kUnsignedByte, rgba.data());
        CHECK(f.getError() == gl::kNoError);
    }

    std::array<int, 3> at(double x, double y) const
    {
        const auto column = static_cast<size_t>(x);
        const auto row = static_cast<size_t>(kHigh - 1 - static_cast<int>(y));
        const uint8_t* p = &rgba[(row * kWide + column) * 4];

        return {p[0], p[1], p[2]};
    }
};
} // namespace

TEST_CASE("editor's map: the sea, the land and a hill are where the editor's camera says, both views")
{
    if (glTestContext() == nullptr)
    {
        return;
    }

    MapMesh mesh;

    mesh.sea[0] = 10;
    mesh.sea[1] = 20;
    mesh.sea[2] = 200;
    mesh.highest = 1500.0f;

    MapPart land;

    square(land, 0.0, 0.0, 20000.0, 0.0, {0, 120, 0});

    MapPart hill;

    hill.north = 8000;
    hill.east = -10000;
    hill.relief = true;
    square(hill, 0.0, 0.0, 1000.0, 1500.0, {200, 100, 0});
    square(hill, 0.0, 0.0, 3000.0, 700.0, {100, 50, 0}); // under it, given after it: the depth decides
    mesh.parts = {hill, land};

    Picture picture;
    MapGround ground;
    std::array<char, 1024> log{};

    REQUIRE(ground.create(picture.f, log.data(), log.size()));
    ground.setMesh(mesh);

    for (const bool perspective : {true, false})
    {
        CAPTURE(perspective);

        const auto flat = [](double, double) { return 0.0; };
        editor::MapCamera camera;

        camera.setPlace(260.0, 250.0, 520.0, 460.0); // the page's part beside a panel
        camera.setPerspective(perspective, flat);
        camera.look(1000.0, 2000.0, 100.0, flat);

        render::map::MapView view;

        view.north = camera.north();
        view.east = camera.east();
        view.metresPerPixel = camera.scale();
        view.height = camera.height();
        view.right = camera.middleX() - kWide / 2.0;
        view.above = kHigh / 2.0 - camera.middleY();
        ground.draw(view, kWide, kHigh);
        picture.read();
        CHECK(ground.partsDrawn() == 2);

        const auto seen = [&](double north, double east, double up)
        {
            double x = 0.0;
            double y = 0.0;

            camera.toPage({north, east, up}, x, y);

            return picture.at(x, y);
        };

        CHECK(seen(0.0, 0.0, 0.0) == std::array<int, 3>{0, 120, 0});
        CHECK(seen(19700.0, 0.0, 0.0) == std::array<int, 3>{0, 120, 0});
        CHECK(seen(20300.0, 0.0, 0.0) == std::array<int, 3>{10, 20, 200});

        for (const double side : {-1.0, 1.0})
        {
            CAPTURE(side);
            CHECK(seen(8000.0 + side * 800.0, -10000.0, 1500.0) == std::array<int, 3>{200, 100, 0});
            CHECK(seen(8000.0, -10000.0 + side * 800.0, 1500.0) == std::array<int, 3>{200, 100, 0});
            CHECK(seen(8000.0 + side * 2800.0, -10000.0 + side * 2800.0, 700.0) == std::array<int, 3>{100, 50, 0});
        }
    }

    ground.destroy();
    CHECK_FALSE(ground.hasMesh());
}

TEST_CASE("ui painter: a line of its width at any slope, its ends round; a triangle; both left out outside the clip")
{
    if (glTestContext() == nullptr)
    {
        return;
    }

    Picture picture;
    const auto painter = std::make_unique<render::ui::UiPainter>(); // too large for the stack
    std::array<char, 1024> log{};

    REQUIRE(painter->create(picture.f, log.data(), log.size()));

    std::vector<ui::Shape> room(64);
    ui::Canvas canvas{room};

    const auto sum = [&]
    {
        picture.f.viewport(0, 0, kWide, kHigh);
        picture.f.clearColor(0.0f, 0.0f, 0.0f, 1.0f);
        picture.f.clear(gl::kColorBufferBit);
        painter->draw(canvas.shapes(), kWide, kHigh);
        picture.read();

        double all = 0.0;

        for (size_t i = 0; i < picture.rgba.size(); i += 4)
        {
            all += picture.rgba[i] / 255.0;
        }

        canvas.begin(1.0f, 0.0f, 0.0f, kWide, kHigh);

        return all;
    };

    constexpr double kPi = 3.14159265358979;

    canvas.begin(1.0f, 0.0f, 0.0f, kWide, kHigh);

    for (const std::array<float, 2> to : {std::array{400.0f, 100.0f}, std::array{100.0f, 400.0f},
                                          std::array{340.0f, 280.0f}, std::array{20.0f, 160.0f}})
    {
        CAPTURE(to[0]);

        const double length = std::hypot(to[0] - 100.0, to[1] - 100.0);

        canvas.line(100.0f, 100.0f, to[0], to[1], 6.0f, ui::kLight);
        CHECK(sum() == doctest::Approx(length * 6.0 + kPi * 9.0).epsilon(0.03));
    }

    canvas.triangle(50.0f, 50.0f, 250.0f, 50.0f, 50.0f, 200.0f, ui::kLight);
    CHECK(sum() == doctest::Approx(200.0 * 150.0 / 2.0).epsilon(0.02));

    const ui::Box before = canvas.clip({0.0f, 0.0f, 150.0f, 480.0f});

    canvas.line(100.0f, 100.0f, 400.0f, 100.0f, 6.0f, ui::kLight);
    canvas.line(200.0f, 0.0f, 640.0f, 440.0f, 6.0f, ui::kLight);
    canvas.triangle(200.0f, 50.0f, 250.0f, 50.0f, 200.0f, 200.0f, ui::kLight);
    canvas.unclip(before);
    CHECK(sum() == doctest::Approx(50.0 * 6.0 + kPi * 9.0).epsilon(0.03)); // its middle is cut, the end round
    painter->destroy();
}
