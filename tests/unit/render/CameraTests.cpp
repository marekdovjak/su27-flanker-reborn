// render/classic's camera and transforms (src/render/classic/Camera.h) on values worked out by hand; every platform.
// Against the original's own routines: tests/unit/fsimcode/PipelineOriginalTests.cpp (Windows x86, with the game).
#include "render/classic/Camera.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>

using namespace reborn::render::classic;
using reborn::core::fixed::identityAxes;
using reborn::core::x86::DivisionFault;

namespace
{
constexpr int16_t kOne = 0x4000;

bool same(const Vector3s& a, const Vector3s& b)
{
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

bool same(const Vector3i& a, const Vector3i& b)
{
    return a.x == b.x && a.y == b.y && a.z == b.z;
}
} // namespace

TEST_CASE("camera: made for a 640 x 480 target of 4:3")
{
    const Camera camera(640, 480, 4, 3);

    CHECK(camera.view.left == 0);
    CHECK(camera.view.right == 639);
    CHECK(camera.view.bottom == 479);
    CHECK(camera.view.originX == 320);
    CHECK(camera.view.originY == 240);
    CHECK(camera.halfWidth == 321);
    CHECK(camera.halfHeight == 241);
    CHECK(camera.corners.right == kOne);
    CHECK(camera.corners.left == -kOne);
    CHECK(camera.corners.distance == kOne);
    CHECK(same(camera.scale, {kOne, kOne, kOne}));
    CHECK(camera.distanceShift == 5);
    CHECK(camera.current == &camera.own);
    CHECK(same(camera.own.pose.axes.axis[1], {0, kOne, 0}));
}

TEST_CASE("camera: the corners give the scale")
{
    Camera camera(640, 480, 4, 3);

    CHECK(camera.setCorners(-10000, -7500, 10000, 7500, 17320) == DivisionFault::None);
    CHECK(camera.scale.y == kOne);
    CHECK(camera.scale.x == 12288); // (7500 << 14) / 10000
    CHECK(camera.scale.z == 7094);  // (7500 << 14) / 17320
    CHECK(camera.view.originX == 320);

    CHECK(camera.setCorners(-10000, -7500, 10000, 7500, 0) == DivisionFault::None);
    CHECK(camera.corners.distance == -1);

    // Four corners of 0 divide by 0 (the original's slip).
    CHECK(camera.setCorners(0, 0, 0, 0, 100) == DivisionFault::DivideByZero);
    CHECK(camera.setViewRect(10, 20, 300, 200) == DivisionFault::DivideByZero);
    CHECK(camera.view.right == 309);
    CHECK(camera.view.bottom == 219);
}

TEST_CASE("camera: placed, looking along, its distances")
{
    Camera camera(640, 480, 4, 3);

    camera.lookAlong({100, 200, 300}, {0, 0, 0x2000}, {0, 0x1000, 0x1000}, 3);
    CHECK(same(camera.pose.axes.axis[2], {0, 0, kOne}));
    CHECK(same(camera.pose.axes.axis[1], {0, kOne, 0}));
    CHECK(same(camera.pose.axes.axis[0], {kOne, 0, 0}));
    CHECK(same(camera.own.pose.position, {-100, -200, -300}));

    camera.setPose({0, 0, 0}, {0, 0, kOne}, {0, kOne, 0}, {kOne, 0, 0});
    CHECK(camera.distanceTo({3200, 0, 0}) == 100);
    CHECK(camera.distanceTo({0x7FFFFFFF, 0, 0}) == 0x7FFF);
}

TEST_CASE("transform: prepared, its vertices, projected")
{
    Camera camera(640, 480, 4, 3);
    Transform t;

    t.begin(camera, Pose{identityAxes(), {100, 200, 300}}, 0);
    CHECK(camera.current == &t);
    CHECK(t.extraShift == 0);
    CHECK(t.unit == 0);
    CHECK(same(t.eye, {-100, -200, -300}));
    CHECK(same(t.scaled.position, {100, 200, 300}));

    // A position past 14 bits shortens the eye and the unit.
    t.pose.position = {0x100000, 0, 0};
    t.prepare(2);
    CHECK(t.extraShift == 5); // 0x40000 needs 19 bits
    CHECK(same(t.eye, {-0x2000, 0, 0}));
    CHECK(t.unit == 7);

    t.pose.position = {0, 0, 1000};
    t.prepare(0);

    const std::array<Vertex2, 2> square = {{{100, 50}, {2000, 0}}};
    std::array<ClipCorner, 2> corners{};

    CHECK(t.corners(corners, square) == 0x0002); // the OR 2 (x past z), the AND 0
    CHECK(corners[0].x == 100);
    CHECK(corners[0].z == 1000);
    CHECK(corners[1].code == kOutXPlus);

    t.projectToPixels();
    CHECK(t.projected);

    std::array<ScreenPoint, 1> points{};

    CHECK(t.points(points, std::span<const Vertex2>(square.data(), 1)) == DivisionFault::None);
    CHECK(points[0].x == 32); // 321 * 100 / 1000
    CHECK(points[0].y == 12); // 241 * 50 / 1000
    t.unlink();
    CHECK(camera.current == &camera.own);
}

TEST_CASE("transform: the sphere tests")
{
    CHECK(sphereInView(0, 0, 1000, 10, kOne) == 0);
    CHECK(sphereInView(0, 0, 5, 10, kOne) == 0x1F);
    CHECK(sphereInView(2000, 0, 1000, 10, kOne) == -1);
    CHECK(sphereInView(0, 0, -50, 10, kOne) == -1);

    const Camera camera(640, 480, 4, 3);

    CHECK(camera.sphereVisible({0, 0, 1000}, 10).value == 0);
    CHECK(camera.sphereVisible({0, 2000, 1000}, 10).value == -1);
    CHECK(camera.sphereVisible({0, 0, 4}, 10).value == 0x1F);
}
