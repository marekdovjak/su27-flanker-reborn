// core's pose math (src/core/Pose.h) at its limits, on exact quarter turns of tables made here and on values worked
// out by hand; every platform. Against the original's own routines: RandomPoseOriginalTests.cpp (Windows x86, with the
// game).
#include "core/Pose.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <limits>

using namespace reborn::core;
using namespace reborn::core::fixed;
using reborn::core::x86::DivisionFault;

namespace
{
constexpr int32_t kMin32 = std::numeric_limits<int32_t>::min();
constexpr int32_t kMax32 = std::numeric_limits<int32_t>::max();
constexpr int16_t kOne = 0x4000;

// Straight lines in place of the original's tables (as FixedMathTests.cpp): a quarter turn gives exactly 1.
constexpr std::array<uint16_t, TrigTables::kSineEntries> linearSine()
{
    std::array<uint16_t, TrigTables::kSineEntries> table{};

    for (size_t i = 0; i < table.size(); ++i)
    {
        table[i] = static_cast<uint16_t>(i < 256 ? i * 64 : 0x4000);
    }

    return table;
}

constexpr std::array<uint16_t, TrigTables::kArctangentEntries> linearArctangent()
{
    std::array<uint16_t, TrigTables::kArctangentEntries> table{};

    for (size_t i = 0; i < table.size(); ++i)
    {
        table[i] = static_cast<uint16_t>(i * 8);
    }

    return table;
}

constexpr std::array<uint16_t, TrigTables::kSineEntries> kSine = linearSine();
constexpr std::array<uint16_t, TrigTables::kArctangentEntries> kArctangent = linearArctangent();
constexpr TrigTables kTables{kSine, kArctangent};

constexpr bool same(const Vector3s& a, const Vector3s& b)
{
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

constexpr bool same(const Vector3i& a, const Vector3i& b)
{
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

constexpr bool same(const Axes& a, const Axes& b)
{
    return same(a.axis[0], b.axis[0]) && same(a.axis[1], b.axis[1]) && same(a.axis[2], b.axis[2]);
}

constexpr bool same(const AxesFine& a, const AxesFine& b)
{
    return same(a.axis[0], b.axis[0]) && same(a.axis[1], b.axis[1]) && same(a.axis[2], b.axis[2]);
}
} // namespace

static_assert(same(axesFromAngles(kTables, 0, 0, 0), identityAxes()));
static_assert(fpuLength(Vector3i{3, 4, 0}) == 5);
static_assert(mulShift17Wide(kOne17, kOne17) == kOne17);

TEST_CASE("pose: quarter turns about each axis")
{
    Axes a = identityAxes();

    turnHeading(kTables, a, 0x1000);
    CHECK(same(a.axis[0], {0, 0, -kOne}));
    CHECK(same(a.axis[1], {0, kOne, 0}));
    CHECK(same(a.axis[2], {kOne, 0, 0}));

    a = identityAxes();
    turnPitch(kTables, a, 0x1000);
    CHECK(same(a.axis[0], {0, kOne, 0}));
    CHECK(same(a.axis[1], {-kOne, 0, 0}));
    CHECK(same(a.axis[2], {0, 0, kOne}));

    a = identityAxes();
    turnRoll(kTables, a, 0x1000);
    CHECK(same(a.axis[0], {kOne, 0, 0}));
    CHECK(same(a.axis[1], {0, 0, kOne}));
    CHECK(same(a.axis[2], {0, -kOne, 0}));

    // Heading, then pitch, then roll; only the angle's low 16 bits count.
    const Axes turned = axesFromAngles(kTables, 0x1000, 0x1000, 0x1000);

    CHECK(same(turned.axis[0], {0, kOne, 0}));
    CHECK(same(turned.axis[1], {kOne, 0, 0}));
    CHECK(same(turned.axis[2], {0, 0, -kOne}));
    CHECK(same(axesFromAngles(kTables, 0x50001000, 0x1000, 0x1000), turned));

    // The fine axes turn the same way, in 1.17.
    CHECK(same(axesFineFromAngles(kTables, 0x1000, 0x1000, 0x1000), toFine(turned)));

    AxesFine f = identityAxesFine();

    turnHeading(kTables, f, 0x1000);
    CHECK(same(f.axis[0], {0, 0, -kOne17}));
    CHECK(same(f.axis[2], {kOne17, 0, 0}));
}

TEST_CASE("pose: vectors through axes, wrapping as the original's sums do")
{
    const Axes turned = axesFromAngles(kTables, 0x1000, 0, 0); // x -> -z, z -> x

    CHECK(same(toOuter(turned, Vector3s{100, 200, 300}), {300, 200, -100}));
    CHECK(same(toInner(turned, Vector3s{300, 200, -100}), {100, 200, 300}));
    CHECK(same(toOuter(turned, Vector3i{100000, 200000, 300000}), {300000, 200000, -100000}));
    CHECK(same(transpose(turned).axis[0], {0, 0, kOne}));

    // Three products of 0x7FFF summed in 32 bits wrap to a negative sum; the short result is its low 16 bits.
    const Axes big{{{{0x7FFF, 0x7FFF, 0x7FFF}, {0x7FFF, 0x7FFF, 0x7FFF}, {0x7FFF, 0x7FFF, 0x7FFF}}}};

    CHECK(toOuter(big, Vector3s{0x7FFF, 0x7FFF, 0x7FFF}).x == -12);

    // The 32-bit vector's products are summed in 64 bits; the low 32 bits of the shifted sum.
    CHECK(toOuter(big, Vector3i{kMax32, kMax32, kMax32}).y == static_cast<int32_t>(0xFFF9FFFAu));

    const Pose pose{turned, {1000, 2000, 3000}};

    CHECK(same(toOuter(pose, Vector3s{100, 200, 300}), {1300, 2200, 2900}));
    CHECK(same(toOuter(pose, Vector3i{100, 200, 300}), {1300, 2200, 2900}));
    CHECK(same(toOuter(Pose{identityAxes(), {kMax32, 0, 0}}, Vector3i{1, 0, 0}), {kMin32, 0, 0}));

    CHECK(same(cross14({kOne, 0, 0}, {0, kOne, 0}), {0, 0, kOne}));
    CHECK(same(cross14({0, kOne, 0}, {kOne, 0, 0}), {0, 0, -kOne}));
}

TEST_CASE("pose: composed and inverted")
{
    const Pose outer{axesFromAngles(kTables, 0x1000, 0, 0), {1000, 2000, 3000}};
    const Pose inner{axesFromAngles(kTables, 0, 0x1000, 0), {100, 200, 300}};
    const Pose both = compose(outer, inner);

    CHECK(same(both.position, {1300, 2200, 2900}));
    CHECK(same(both.axes.axis[0], {0, kOne, 0})); // inner's nose is up: up stays up
    CHECK(same(both.axes.axis[1], {0, 0, kOne})); // inner's up is -x, outer's -x is +z
    CHECK(same(both.axes.axis[2], {kOne, 0, 0})); // the wing is outer's z, which is +x
    CHECK(same(compose(Pose{identityAxes(), {0, 0, 0}}, inner).axes, inner.axes));

    const Pose inverse = invertRigid(outer);
    const Pose back = compose(inverse, outer);

    CHECK(same(back.axes, identityAxes()));
    CHECK(same(back.position, {0, 0, 0}));
    CHECK(same(inverse.position, {3000, -2000, -1000}));
}

TEST_CASE("pose: the camera's inverse")
{
    // The identity is its own inverse; the position comes out 0x4000 times too large (the original's slip).
    const InvertedPose identity = invert(Pose{identityAxes(), {1, 2, -3}});

    CHECK(identity.fault == DivisionFault::None);
    CHECK(same(identity.pose.axes, identityAxes()));
    CHECK(same(identity.pose.position, {-0x4000, -0x8000, 0xC000}));

    // A quarter turn: the transpose; axes of half length: twice the length back.
    const Pose turned{axesFromAngles(kTables, 0x1000, 0, 0), {0, 0, 0}};
    const InvertedPose back = invert(turned);

    CHECK(back.fault == DivisionFault::None);
    CHECK(same(back.pose.axes, transpose(turned.axes)));

    // Axes of 1.25: the determinant 32000, k = 0x10000000 / 32000 = 8388, each component 25600 * 8388 >> 14.
    const InvertedPose longer = invert(Pose{Axes{{{{0x5000, 0, 0}, {0, 0x5000, 0}, {0, 0, 0x5000}}}}, {1, 0, 0}});

    CHECK(same(longer.pose.axes.axis[0], {13106, 0, 0}));
    CHECK(longer.pose.position.x == -13106);

    // Axes of 0.5: k = 0x20000 keeps only its low 16 bits, 0.
    const InvertedPose half = invert(Pose{Axes{{{{0x2000, 0, 0}, {0, 0x2000, 0}, {0, 0, 0x2000}}}}, {1, 0, 0}});

    CHECK(same(half.pose.axes.axis[0], {0, 0, 0}));

    // A determinant of 0 faults and leaves the pose.
    const Pose flat{Axes{{{{kOne, 0, 0}, {0, kOne, 0}, {0, 0, 0}}}}, {5, 6, 7}};
    const InvertedPose none = invert(flat);

    CHECK(none.fault == DivisionFault::DivideByZero);
    CHECK(same(none.pose.position, {5, 6, 7}));
}

TEST_CASE("pose: the axes made square again")
{
    Axes a{{{{100, 0, 0}, {50, 100, 0}, {0, 0, 0}}}};

    orthonormalize(a);
    CHECK(same(a, identityAxes()));

    // The correction step keeps the identity and stretches short axes towards 1.
    a = identityAxes();
    CHECK(reorthogonalize(a) == DivisionFault::None);
    CHECK(same(a, identityAxes()));
    a = Axes{{{{0x2000, 0, 0}, {0, 0x2000, 0}, {0, 0, 0}}}};
    CHECK(reorthogonalize(a) == DivisionFault::None);
    CHECK(same(a.axis[0], {0x5000, 0, 0})); // 0x8000000 / 0x1000 + 0x2000 = 0xA000, times 0x2000 >> 14
    CHECK(same(a.axis[1], {0, 0x5000, 0}));
    CHECK(same(a.axis[2], {0, 0, 0x6400}));

    // An axis of length 0 faults and changes nothing.
    const Axes broken{{{{0, 0, 0}, {0, kOne, 0}, {1, 2, 3}}}};

    a = broken;
    CHECK(reorthogonalize(a) == DivisionFault::DivideByZero);
    CHECK(same(a, broken));
}

TEST_CASE("pose: a 32-bit vector brought to 14 bits")
{
    Vector3s out{};

    CHECK(bitLength({0, 0, 0}) == 0);
    CHECK(scaleTo14({0, 0, 0}, out) == 0);
    CHECK(same(out, {0, 0, 0}));
    CHECK(scaleTo14({1, 0, -1}, out) == -13);
    CHECK(same(out, {0x2000, 0, -0x2000}));
    CHECK(scaleTo14({0x10000, -5, 3}, out) == 3);
    CHECK(same(out, {0x2000, -1, 0}));
    CHECK(scaleTo14({0x2000, 0x3FFF, 0}, out) == 0);
    CHECK(same(out, {0x2000, 0x3FFF, 0}));

    // -2^31's magnitude stays negative, so any other component is larger, 0 too; alone it needs 32 bits.
    CHECK(bitLength({kMin32, 0, 0}) == 0);
    CHECK(bitLength({kMin32, 5, 0}) == 3);
    CHECK(bitLength({kMin32, kMin32, kMin32}) == 32);
    CHECK(bitLength({0, -7, kMax32}) == 31);
}

TEST_CASE("pose: fine products and vectors")
{
    CHECK(mulShift17Wide(kMax32, kMax32) == static_cast<int32_t>(0xFFFF8000u)); // (2^45 - 2^15), its low 32 bits
    CHECK(divShift17Wide(3, 2).value == 0x30000);
    CHECK(divShift17Wide(-3, 2).value == -0x30000);
    CHECK(divShift17Wide(1, 0).fault == DivisionFault::DivideByZero);
    CHECK(divShift17Wide(kMax32, 1).fault == DivisionFault::QuotientTooLarge);

    const Vector3i x{kOne17, 0, 0};
    const Vector3i y{0, kOne17, 0};

    CHECK(dotFine(x, x) == kOne17);
    CHECK(same(crossFine(x, y), {0, 0, kOne17}));
    CHECK(same(crossFine(x, Vector3s{0, kOne, 0}), {0, 0, kOne}));
    CHECK(same(scaleFine(kOne17 / 2, Vector3i{10, -10, 7}), {5, -5, 3}));

    Vector3i acc{1, 2, 3};

    addScaledFine(acc, kOne17, Vector3i{10, 20, 30});
    CHECK(same(acc, {11, 22, 33}));
    CHECK(same(add(Vector3i{kMax32, 0, 0}, Vector3i{1, 0, 0}), {kMin32, 0, 0}));
    CHECK(same(sub(Vector3i{kMin32, 0, 0}, Vector3i{1, 0, 0}), {kMax32, 0, 0}));
    CHECK(same(sar(Vector3i{-9, 9, kMin32}, 35), {-2, 1, kMin32 / 8}));
}

TEST_CASE("pose: the FPU's length in integers")
{
    CHECK(fpuLength({0, 0, 0}) == 0);
    CHECK(fpuLength({-5, 12, 0}) == 13);
    CHECK(fpuLength({kMin32, 0, 0}) == kMin32); // 2^31: its low 32 bits
    CHECK(static_cast<uint32_t>(fpuLength({kMin32, kMin32, kMin32})) == 0xDDB3D742u);
    CHECK(static_cast<uint32_t>(fpuLength({kMax32, kMax32, kMax32})) == 0xDDB3D741u);

    // The root of r^2 + 2r (just below (r + 1)^2) rounds to r + 1 in a double's 53 bits: from 2^26 on ...
    CHECK(fpuLength({81000000, 9000, 9000}) == 81000001);

    // ... not below it.
    CHECK(fpuLength({64000000, 8000, 8000}) == 64000000);

    // Larger, the squares lose bits too: these round up where the exact root would not.
    CHECK(fpuLength({2105958044, 64899, 188}) == 2105958045);
    CHECK(fpuLength({1804865663, 60081, 66}) == 1804865664);
    CHECK(fpuLength({1427304589, 53428, 240}) == 1427304590);

    Vector3i v{3, 4, 0};

    CHECK(normalizeFine(v) == DivisionFault::None);
    CHECK(same(v, {78643, 104857, 0}));
    v = {0, 0, 0};
    CHECK(normalizeFine(v) == DivisionFault::DivideByZero);
    CHECK(same(v, {0, 0, 0}));
}

TEST_CASE("pose: the fine axes made square again")
{
    AxesFine a{{{{100, 0, 0}, {50, 100, 0}, {0, 0, 0}}}};

    CHECK(orthonormalizeFine(a) == DivisionFault::None);
    CHECK(same(a, identityAxesFine()));

    a = identityAxesFine();
    CHECK(reorthogonalizeFine(a) == DivisionFault::None);
    CHECK(same(a, identityAxesFine()));

    const AxesFine broken{{{{0, 0, 0}, {0, kOne17, 0}, {1, 2, 3}}}};

    a = broken;
    CHECK(reorthogonalizeFine(a) == DivisionFault::DivideByZero);
    CHECK(same(a, broken));
    a = broken;
    CHECK(orthonormalizeFine(a) == DivisionFault::DivideByZero);
    CHECK(same(a, broken));
}

TEST_CASE("pose: the two forms converted")
{
    CHECK(same(toFine(Vector3s{1, -1, 0x7FFF}), {8, -8, 0x3FFF8}));
    CHECK(same(fromFine(Vector3i{15, -1, -9}), {1, -1, -2}));
    CHECK(same(fromFine(Vector3i{0x40000, 0, 0}), {-0x8000, 0, 0})); // the low 16 bits of 0x8000
    CHECK(same(toFine(identityAxes()), identityAxesFine()));
    CHECK(same(fromFine(identityAxesFine()), identityAxes()));
    CHECK(same(positionToFine(Vector3i{0x20000000, -1, 3}), {0, -8, 24})); // wraps at 32 bits
    CHECK(same(positionFromFine(Vector3i{-9, 9, 0}), {-2, 1, 0}));

    const PoseFine identity = identityPoseFine();

    CHECK(same(identity.axes, identityAxesFine()));
    CHECK(same(identity.position, {0, 0, 0}));
}
