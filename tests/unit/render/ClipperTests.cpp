// render/classic's clipper (src/render/classic/Clipper.h) on polygons worked out by hand; every platform. Against the
// original's own: tests/unit/fsimcode/PipelineOriginalTests.cpp (Windows x86, with the game).
#include "render/classic/Clipper.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>

using namespace reborn::render::classic;
using reborn::core::x86::DivisionFault;

namespace
{
bool at(const ScreenPoint& p, int16_t x, int16_t y)
{
    return p.x == x && p.y == y;
}
} // namespace

TEST_CASE("clipper: inside, across a side, outside")
{
    std::array<ScreenPoint, 16> out{};
    const std::array<ClipCorner, 3> inside = {{{0, 0, 100, 0}, {10, 0, 100, 0}, {0, 10, 100, 0}}};
    ClipResult r = clipAndProject(100, 100, out, inside, true);
    CHECK(r.status == ClipStatus::Done);
    REQUIRE(r.count == 3);
    CHECK(at(out[0], 0, 0));
    CHECK(at(out[1], 10, 0));
    CHECK(at(out[2], 0, 10));

    // Across x = z: cut at x = 100 on both edges, each cut on the side's edge of the screen.
    const std::array<ClipCorner, 3> across = {{{0, 0, 100, 0}, {200, 0, 100, kOutXPlus}, {0, 50, 100, 0}}};
    r = clipAndProject(100, 100, out, across, true);
    REQUIRE(r.count == 4);
    CHECK(at(out[0], 0, 0));
    CHECK(at(out[1], 100, 0));
    CHECK(at(out[2], 100, 25));
    CHECK(at(out[3], 0, 50));

    const std::array<ClipCorner, 3> outside = {
        {{200, 0, 100, kOutXPlus}, {300, 0, 100, kOutXPlus}, {200, 50, 100, kOutXPlus}}};
    CHECK(clipAndProject(100, 100, out, outside, true).count == 0);
    const std::array<ClipCorner, 3> behind = {
        {{0, 0, -5, kOutNear}, {10, 0, 0, kOutNear}, {0, 10, 1, kOutNear}}};
    CHECK(clipAndProject(100, 100, out, behind, true).count == 0);

    // Two corners inside give their two points.
    CHECK(clipAndProject(100, 100, out, std::span<const ClipCorner>(inside.data(), 2), true).count == 2);
}

TEST_CASE("clipper: indexed, and where the original would go wrong")
{
    std::array<ScreenPoint, 16> out{};
    const std::array<ClipCorner, 3> corners = {{{0, 0, 100, 0}, {10, 0, 100, 0}, {0, 10, 100, 0}}};
    const std::array<uint16_t, 3> order = {2, 1, 0};
    ClipResult r = clipIndexed(100, 100, out, corners, order, true);
    REQUIRE(r.count == 3);
    CHECK(at(out[0], 0, 10));
    CHECK(at(out[2], 0, 0));
    CHECK(clipIndexed(100, 100, out, corners, std::span<const uint16_t>(order.data(), 1), true).count == 0);

    const std::array<uint16_t, 3> beyond = {0, 1, 7};
    r = clipIndexed(100, 100, out, corners, beyond, true);
    CHECK(r.status == ClipStatus::ReadPastEnd);
    CHECK(r.count == 0);

    r = clipAndProject(100, 100, std::span<ScreenPoint>(out.data(), 2), corners, true);
    CHECK(r.status == ClipStatus::OutputFull);

    // A corner coded inside at z = 0: its projection divides by 0.
    const std::array<ClipCorner, 3> flat = {{{0, 0, 0, 0}, {10, 0, 0, 0}, {0, 10, 0, 0}}};
    r = clipAndProject(100, 100, out, flat, true);
    CHECK(r.status == ClipStatus::DivisionFault);
    CHECK(r.fault == DivisionFault::DivideByZero);
}
