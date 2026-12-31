// The original's pose math with the original's results, bit for bit (.claude/docs/core.md "The pose math"): the
// axes turned by heading, pitch and roll, vectors and poses taken through axes and composed, the axes made square
// again, and the same in the fine form (<< 3) with the conversions between the two. Every operation is the x86
// layer's, so a result is the same on every platform; the one length the original takes on the FPU is computed in
// integers with the FPU's rounding (fpuLength).
//
// - A pose's axes are rows: axis 0 the nose, axis 1 up, axis 2 the wing, each where the inner frame's axis points in
//   the outer one. A vector v of the inner frame is axis[0] * v.x + axis[1] * v.y + axis[2] * v.z (+ position) in
//   the outer one.
// - The short form: axes 1.14 (0x4000 is 1) in 16 bits, the position in 32 bits.
// - The fine form: everything << 3 in 32 bits, so axes 0x20000 is 1 (1.17) and the position in 1/8 of a unit.
// - The original's routines write into memory their callers give; these take and return values. Where an original
//   writes a component before it reads another, its callers pass distinct places, and so the values are the same.
#pragma once

#include "core/FixedMath.h"
#include "core/Types.h"
#include "core/X86.h"

#include <array>
#include <initializer_list>

namespace reborn::core::fixed
{

inline constexpr int32_t kOne17 = 0x20000;

struct Vector3i
{
    int32_t x;
    int32_t y;
    int32_t z;
};

// Three rows in 1.14: the short axes (18 bytes in the original's records).
struct Axes
{
    std::array<Vector3s, 3> axis;
};

// The short pose (0x1E bytes in the original's records: the axes, then the position).
struct Pose
{
    Axes axes;
    Vector3i position;
};

// Three rows in 1.17: the fine axes.
struct AxesFine
{
    std::array<Vector3i, 3> axis;
};

// The fine pose (0x30 bytes: the axes, then the position in 1/8 unit).
struct PoseFine
{
    AxesFine axes;
    Vector3i position;
};

namespace detail
{
inline constexpr std::array<int16_t Vector3s::*, 3> kShort = {&Vector3s::x, &Vector3s::y, &Vector3s::z};
inline constexpr std::array<int32_t Vector3i::*, 3> kWide = {&Vector3i::x, &Vector3i::y, &Vector3i::z};

// (a * b) >> 14 of two 16-bit values (or a 32-bit factor), the low 32 bits of the product, as a 16-bit value.
constexpr int16_t mul14(int32_t a, int32_t b)
{
    return static_cast<int16_t>(x86::sar(x86::mul(a, b), 14));
}
} // namespace detail

// ---- Products in 1.17 (the fine form's) ----

// (a * b) >> 17 of the whole 64-bit product, its low 32 bits.
constexpr int32_t mulShift17Wide(int32_t a, int32_t b)
{
    const int64_t product = x86::mulWide(a, b);

    return static_cast<int32_t>(x86::shrd(x86::low32(product), x86::high32(product), 17));
}

// (a << 17) / b with the whole 64-bit dividend; faults as idiv.
constexpr Quotient divShift17Wide(int32_t a, int32_t b)
{
    const x86::Division<int32_t> q = x86::idiv(static_cast<int64_t>(a) * kOne17, b);

    return {q.quotient, q.fault};
}

// ---- Short vectors and axes ----

// (a x b) >> 14: each component's difference of products in 32 bits, shifted, its low 16 bits.
constexpr Vector3s cross14(const Vector3s& a, const Vector3s& b)
{
    const auto component = [](int32_t p, int32_t q, int32_t r, int32_t s)
    { return static_cast<int16_t>(x86::sar(x86::sub(x86::mul(p, q), x86::mul(r, s)), 14)); };

    return {component(a.y, b.z, a.z, b.y), component(a.z, b.x, a.x, b.z), component(a.x, b.y, a.y, b.x)};
}

// The axes with only 1 on the diagonal.
constexpr Axes identityAxes()
{
    return {{{{kOne14, 0, 0}, {0, kOne14, 0}, {0, 0, kOne14}}}};
}

// The rows made columns.
constexpr Axes transpose(const Axes& a)
{
    Axes out{};

    for (size_t row = 0; row < 3; ++row)
    {
        for (size_t column = 0; column < 3; ++column)
        {
            out.axis[column].*detail::kShort[row] = a.axis[row].*detail::kShort[column];
        }
    }

    return out;
}

// A short vector of the inner frame in the outer one: each component the sum of three products in 32 bits (wrapping),
// shifted right by 14, its low 16 bits.
constexpr Vector3s toOuter(const Axes& a, const Vector3s& v)
{
    Vector3s out{};

    for (size_t i = 0; i < 3; ++i)
    {
        const auto c = detail::kShort[i];
        const int32_t sum = x86::add(
            x86::add(x86::mul(int32_t{a.axis[0].*c}, int32_t{v.x}), x86::mul(int32_t{a.axis[1].*c}, int32_t{v.y})),
            x86::mul(int32_t{a.axis[2].*c}, int32_t{v.z}));

        out.*c = static_cast<int16_t>(x86::sar(sum, 14));
    }

    return out;
}

// A short vector of the outer frame in the inner one: the dot product with each axis, shifted right by 14.
constexpr Vector3s toInner(const Axes& a, const Vector3s& v)
{
    return {static_cast<int16_t>(dot14(a.axis[0], v)), static_cast<int16_t>(dot14(a.axis[1], v)),
            static_cast<int16_t>(dot14(a.axis[2], v))};
}

// A 32-bit vector of the inner frame in the outer one: the products summed in 64 bits, the sum shifted right by 14,
// its low 32 bits.
constexpr Vector3i toOuter(const Axes& a, const Vector3i& v)
{
    Vector3i out{};

    for (size_t i = 0; i < 3; ++i)
    {
        const auto c = detail::kShort[i];
        const int64_t sum = x86::add(x86::add(x86::mulWide(v.x, a.axis[0].*c), x86::mulWide(v.y, a.axis[1].*c)),
                                     x86::mulWide(v.z, a.axis[2].*c));

        out.*detail::kWide[i] = static_cast<int32_t>(x86::shrd(x86::low32(sum), x86::high32(sum), 14));
    }

    return out;
}

// A point of the inner frame in the outer one: as toOuter of the axes (in 32 bits for a short point, in 64 for a
// 32-bit one), then the position added (wrapping).
constexpr Vector3i toOuter(const Pose& p, const Vector3s& v)
{
    Vector3i out{};

    for (size_t i = 0; i < 3; ++i)
    {
        const auto c = detail::kShort[i];
        const int32_t sum = x86::add(x86::add(x86::mul(int32_t{p.axes.axis[0].*c}, int32_t{v.x}),
                                              x86::mul(int32_t{p.axes.axis[1].*c}, int32_t{v.y})),
                                     x86::mul(int32_t{p.axes.axis[2].*c}, int32_t{v.z}));

        out.*detail::kWide[i] = x86::add(x86::sar(sum, 14), p.position.*detail::kWide[i]);
    }

    return out;
}

constexpr Vector3i toOuter(const Pose& p, const Vector3i& v)
{
    const Vector3i turned = toOuter(p.axes, v);

    return {x86::add(turned.x, p.position.x), x86::add(turned.y, p.position.y), x86::add(turned.z, p.position.z)};
}

// The inner pose, given in the outer pose's frame, in the outer pose's own outer frame: its position through the
// outer pose (64-bit products), each of its axes through the outer axes (32-bit sums).
constexpr Pose compose(const Pose& outer, const Pose& inner)
{
    Pose out{};

    out.position = toOuter(outer, inner.position);

    for (size_t k = 0; k < 3; ++k)
    {
        out.axes.axis[k] = toOuter(outer.axes, inner.axes.axis[k]);
    }

    return out;
}

// The inverse of a pose whose axes are square and of length 1: the axes transposed, the position -(axes . position),
// each product shifted right by 14 on its own (64-bit products), the three summed in 32 bits.
constexpr Pose invertRigid(const Pose& p)
{
    Pose out{};

    out.axes = transpose(p.axes);

    for (size_t i = 0; i < 3; ++i)
    {
        const Vector3s& row = p.axes.axis[i];
        const int32_t sum = x86::add(x86::add(mulShift14Wide(p.position.x, row.x), mulShift14Wide(p.position.y, row.y)),
                                     mulShift14Wide(p.position.z, row.z));

        out.position.*detail::kWide[i] = x86::neg(sum);
    }

    return out;
}

// A pose and the fault of the division that made it.
struct InvertedPose
{
    Pose pose;
    x86::DivisionFault fault;
};

// The inverse of any pose, the camera's (core.md "The pose math"): the 3 x 3 matrix inverted by its cofactors. With
// m0..m8 the axes' components (axis 0's x, y, z, then axis 1's, axis 2's), each product of two of them in 32 bits
// shifted right by 14:
// - the determinant: the six triple products ((a * b >> 14) * c >> 14), summed in 16 bits;
// - k = 0x10000000 / the determinant (32-bit idiv), kept in 16 bits;
// - each component of the inverse a cofactor (the difference of two products, in 16 bits) times k, >> 14, in 16 bits;
// - the position -(the inverse's columns . the position), 32-bit products summed in 32 bits, with no shift: 0x4000
//   times too large (the original's slip, kept).
// A determinant of 0 faults before anything is made: the result is the pose given, with the fault.
constexpr InvertedPose invert(const Pose& p)
{
    const std::array<int32_t, 9> m = {p.axes.axis[0].x, p.axes.axis[0].y, p.axes.axis[0].z,
                                      p.axes.axis[1].x, p.axes.axis[1].y, p.axes.axis[1].z,
                                      p.axes.axis[2].x, p.axes.axis[2].y, p.axes.axis[2].z};
    const auto product = [&m](size_t a, size_t b) { return x86::sar(x86::mul(m[a], m[b]), 14); };
    const auto triple = [&m, &product](size_t a, size_t b, size_t c)
    { return static_cast<int16_t>(x86::sar(x86::mul(product(a, b), m[c]), 14)); };
    int16_t determinant = triple(1, 5, 6);

    determinant = x86::sub(determinant, triple(2, 4, 6));
    determinant = x86::sub(determinant, triple(1, 3, 8));
    determinant = x86::sub(determinant, triple(5, 0, 7));
    determinant = x86::add(determinant, triple(2, 3, 7));
    determinant = x86::add(determinant, triple(4, 0, 8));

    const x86::Division<int32_t> k = x86::idiv(int64_t{0x10000000}, int32_t{determinant});

    if (k.faulted())
    {
        return {p, k.fault};
    }

    const int32_t scale = static_cast<int16_t>(k.quotient);

    // The cofactors, each (first pair's product) - (second pair's product), in the inverse's order.
    constexpr std::array<std::array<size_t, 4>, 9> kCofactors = {{{4, 8, 5, 7},
                                                                  {2, 7, 1, 8},
                                                                  {1, 5, 2, 4},
                                                                  {5, 6, 3, 8},
                                                                  {8, 0, 2, 6},
                                                                  {2, 3, 5, 0},
                                                                  {3, 7, 4, 6},
                                                                  {1, 6, 7, 0},
                                                                  {4, 0, 1, 3}}};
    std::array<int32_t, 9> r{};

    for (size_t i = 0; i < 9; ++i)
    {
        const auto& c = kCofactors[i];
        const int16_t cofactor =
            x86::sub(static_cast<int16_t>(product(c[0], c[1])), static_cast<int16_t>(product(c[2], c[3])));

        r[i] = static_cast<int16_t>(x86::sar(x86::mul(int32_t{cofactor}, scale), 14));
    }

    InvertedPose out{};

    for (size_t k3 = 0; k3 < 3; ++k3)
    {
        out.pose.axes.axis[k3] = {static_cast<int16_t>(r[3 * k3]), static_cast<int16_t>(r[3 * k3 + 1]),
                                  static_cast<int16_t>(r[3 * k3 + 2])};
    }

    for (size_t i = 0; i < 3; ++i)
    {
        const int32_t sum = x86::add(x86::add(x86::mul(r[i], p.position.x), x86::mul(r[3 + i], p.position.y)),
                                     x86::mul(r[6 + i], p.position.z));

        out.pose.position.*detail::kWide[i] = x86::neg(sum);
    }

    out.fault = x86::DivisionFault::None;

    return out;
}

namespace detail
{
// A turn of two axes about the third: first' = c * first + s * second, second' = c * second - s * first, each
// product shifted right by 14 and the sums in 16 bits, component by component.
constexpr void turnShort(Vector3s& first, Vector3s& second, int32_t s, int32_t c)
{
    for (size_t i = 0; i < 3; ++i)
    {
        const auto m = kShort[i];
        const int32_t a = first.*m;
        const int32_t b = second.*m;

        first.*m = x86::add(mul14(c, a), mul14(s, b));
        second.*m = x86::sub(mul14(c, b), mul14(s, a));
    }
}

// The sine and cosine of an angle as the turns take them: 16-bit values, sign-extended.
constexpr int32_t sine16(const TrigTables& tables, int32_t angle)
{
    return static_cast<int16_t>(sine(tables, angle));
}

constexpr int32_t cosine16(const TrigTables& tables, int32_t angle)
{
    return static_cast<int16_t>(cosine(tables, angle));
}
} // namespace detail

// The axes turned about axis 1 (up) by a heading: axis 0 = c * axis 0 - s * axis 2, axis 2 = c * axis 2 + s * axis 0.
// Only the angle's low 16 bits count (the sine's).
constexpr void turnHeading(const TrigTables& tables, Axes& a, int32_t angle)
{
    detail::turnShort(a.axis[2], a.axis[0], detail::sine16(tables, angle), detail::cosine16(tables, angle));
}

// About axis 2 (the wing) by a pitch: axis 0 = c * axis 0 + s * axis 1, axis 1 = c * axis 1 - s * axis 0.
constexpr void turnPitch(const TrigTables& tables, Axes& a, int32_t angle)
{
    detail::turnShort(a.axis[0], a.axis[1], detail::sine16(tables, angle), detail::cosine16(tables, angle));
}

// About axis 0 (the nose) by a roll: axis 1 = c * axis 1 + s * axis 2, axis 2 = c * axis 2 - s * axis 1.
constexpr void turnRoll(const TrigTables& tables, Axes& a, int32_t angle)
{
    detail::turnShort(a.axis[1], a.axis[2], detail::sine16(tables, angle), detail::cosine16(tables, angle));
}

// The axes of an object from its heading, pitch and roll: the identity turned by the heading, then the pitch, then
// the roll (how the original places an object).
constexpr Axes axesFromAngles(const TrigTables& tables, int32_t heading, int32_t pitch, int32_t roll)
{
    Axes a = identityAxes();

    turnHeading(tables, a, heading);
    turnPitch(tables, a, pitch);
    turnRoll(tables, a, roll);

    return a;
}

// The axes made square and of length 1 again after turns: axes 0 and 1 normalised (normalize), axis 1 less its part
// along axis 0 (the dot product negated, in 16 bits, times axis 0, >> 14, added in 16 bits) and normalised again,
// axis 2 = axis 0 x axis 1.
constexpr void orthonormalize(Axes& a)
{
    normalize(a.axis[0]);
    normalize(a.axis[1]);

    const int32_t along = static_cast<int16_t>(x86::neg(dot14(a.axis[1], a.axis[0])));

    for (size_t i = 0; i < 3; ++i)
    {
        const auto c = detail::kShort[i];

        a.axis[1].*c = x86::add(a.axis[1].*c, detail::mul14(a.axis[0].*c, along));
    }

    normalize(a.axis[1]);
    a.axis[2] = cross14(a.axis[0], a.axis[1]);
}

// The axes of a camera that looks along a direction (the original's Camera_lookAlong without its position and inverse):
// axis 2 the direction (normalised with flag 1), axis 1 the up direction (with flag 2: normalised, less its part along
// axis 2, the dot product in 16 bits times axis 2 >> 14 subtracted in 16 bits, normalised again; without it axis 1 is
// `keptUp` as it was), axis 0 = axis 1 x axis 2.
constexpr Axes lookAlong(const Vector3s& forward, const Vector3s& up, uint32_t flags, const Vector3s& keptUp)
{
    Axes a{};

    a.axis[2] = forward;

    if ((flags & 1) != 0)
    {
        normalize(a.axis[2]);
    }

    a.axis[1] = keptUp;

    if ((flags & 2) != 0)
    {
        a.axis[1] = up;
        normalize(a.axis[1]);

        const int32_t along = static_cast<int16_t>(dot14(a.axis[2], a.axis[1]));

        for (size_t i = 0; i < 3; ++i)
        {
            const auto c = detail::kShort[i];

            a.axis[1].*c = x86::sub(a.axis[1].*c, detail::mul14(a.axis[2].*c, along));
        }

        normalize(a.axis[1]);
    }

    a.axis[0] = cross14(a.axis[1], a.axis[2]);

    return a;
}

// The cheaper correction step: with d00, d11, d01 the dot products (>> 14) of axes 0 and 1,
//   k = ((d01 >> 1) << 14) / ((d11 >> 1) + (d00 >> 1)), s0 = 0x8000000 / d00 + 0x2000, s1 = 0x8000000 / d11 + 0x2000,
//   axis 0 = s0 * axis 0 - k * axis 1, axis 1 = s1 * axis 1 - k * axis 0 (each product >> 14, the old axes, 16 bits),
//   axis 2 = axis 0 x axis 1.
// A division that faults (an axis of length 0) leaves the axes as they were and returns its fault.
constexpr x86::DivisionFault reorthogonalize(Axes& a)
{
    const Vector3s first = a.axis[0];
    const Vector3s second = a.axis[1];
    const int32_t d00 = dot14(first, first);
    const int32_t d11 = dot14(second, second);
    const int32_t d01 = dot14(first, second);
    const x86::Division<int32_t> k =
        x86::idiv(int64_t{x86::shl(x86::sar(d01, 1), 14)}, x86::add(x86::sar(d11, 1), x86::sar(d00, 1)));

    if (k.faulted())
    {
        return k.fault;
    }

    const x86::Division<int32_t> s0 = x86::idiv(int64_t{0x8000000}, d00);

    if (s0.faulted())
    {
        return s0.fault;
    }

    const x86::Division<int32_t> s1 = x86::idiv(int64_t{0x8000000}, d11);

    if (s1.faulted())
    {
        return s1.fault;
    }

    const int32_t scale0 = x86::add(s0.quotient, int32_t{0x2000});
    const int32_t scale1 = x86::add(s1.quotient, int32_t{0x2000});

    for (size_t i = 0; i < 3; ++i)
    {
        const auto c = detail::kShort[i];

        a.axis[0].*c = x86::sub(detail::mul14(scale0, first.*c), detail::mul14(k.quotient, second.*c));
        a.axis[1].*c = x86::sub(detail::mul14(scale1, second.*c), detail::mul14(k.quotient, first.*c));
    }

    a.axis[2] = cross14(a.axis[0], a.axis[1]);

    return x86::DivisionFault::None;
}

// The bits the largest magnitude of a 32-bit vector needs: the highest set bit + 1, 0 for (0, 0, 0). The magnitudes
// by neg and compared signed: -2^31 stays itself and is smaller than any other (0 included); its bits read unsigned
// (32) only when every component is -2^31.
constexpr int32_t bitLength(const Vector3i& v)
{
    int32_t largest = v.x < 0 ? x86::neg(v.x) : v.x;

    for (const int32_t c : {v.y, v.z})
    {
        const int32_t m = c < 0 ? x86::neg(c) : c;

        if (!(m < largest))
        {
            largest = m;
        }
    }

    return x86::add(highestSetBit(static_cast<uint32_t>(largest)), int32_t{1});
}

// A 32-bit vector brought to 14 bits as a short one: shifted right (arithmetically, in 32 bits) when it needs more,
// left (in 16 bits) when fewer; returns bitLength - 14, the shift made (positive right), 0 for (0, 0, 0).
constexpr int32_t scaleTo14(const Vector3i& v, Vector3s& out)
{
    const int32_t bits = bitLength(v);

    if (bits > 14)
    {
        const int32_t shift = bits - 14;

        out = {static_cast<int16_t>(x86::sar(v.x, shift)), static_cast<int16_t>(x86::sar(v.y, shift)),
               static_cast<int16_t>(x86::sar(v.z, shift))};

        return shift;
    }

    if (bits == 14 || bits == 0)
    {
        out = {static_cast<int16_t>(v.x), static_cast<int16_t>(v.y), static_cast<int16_t>(v.z)};
        return 0;
    }

    const int32_t shift = 14 - bits;

    out = {x86::shl(static_cast<int16_t>(v.x), shift), x86::shl(static_cast<int16_t>(v.y), shift),
           x86::shl(static_cast<int16_t>(v.z), shift)};

    return -shift;
}

// ---- 32-bit vectors and the fine axes ----

constexpr Vector3i add(const Vector3i& a, const Vector3i& b)
{
    return {x86::add(a.x, b.x), x86::add(a.y, b.y), x86::add(a.z, b.z)};
}

constexpr Vector3i sub(const Vector3i& a, const Vector3i& b)
{
    return {x86::sub(a.x, b.x), x86::sub(a.y, b.y), x86::sub(a.z, b.z)};
}

// Each component shifted right arithmetically, the count masked as the CPU masks it.
constexpr Vector3i sar(const Vector3i& v, int32_t count)
{
    return {x86::sar(v.x, count), x86::sar(v.y, count), x86::sar(v.z, count)};
}

// (s * v) >> 17, each component by mulShift17Wide.
constexpr Vector3i scaleFine(int32_t s, const Vector3i& v)
{
    return {mulShift17Wide(s, v.x), mulShift17Wide(s, v.y), mulShift17Wide(s, v.z)};
}

// acc += (s * v) >> 17.
constexpr void addScaledFine(Vector3i& acc, int32_t s, const Vector3i& v)
{
    acc = add(acc, scaleFine(s, v));
}

// The dot product in 1.17: each product by mulShift17Wide, summed in 32 bits.
constexpr int32_t dotFine(const Vector3i& a, const Vector3i& b)
{
    return x86::add(x86::add(mulShift17Wide(a.y, b.y), mulShift17Wide(a.z, b.z)), mulShift17Wide(a.x, b.x));
}

// The cross product in 1.17: each product by mulShift17Wide, the differences in 32 bits.
constexpr Vector3i crossFine(const Vector3i& a, const Vector3i& b)
{
    return {x86::sub(mulShift17Wide(a.y, b.z), mulShift17Wide(a.z, b.y)),
            x86::sub(mulShift17Wide(a.z, b.x), mulShift17Wide(a.x, b.z)),
            x86::sub(mulShift17Wide(a.x, b.y), mulShift17Wide(a.y, b.x))};
}

// The same with a short second vector, its components sign-extended (a 1.14 rate times a 1.17 axis gives 1.14).
constexpr Vector3i crossFine(const Vector3i& a, const Vector3s& b)
{
    return crossFine(a, Vector3i{b.x, b.y, b.z});
}

namespace detail
{
// The bit length of a nonzero 64-bit value - 1.
constexpr int32_t highestBit64(uint64_t value)
{
    int32_t index = 63;

    while ((value >> index) == 0)
    {
        --index;
    }

    return index;
}

// A nonnegative integer as a double holds it: rounded to 53 significant bits, to nearest, ties to even. The values
// here stay below 2^64 when rounded up (at most 0xC000000000000000).
constexpr uint64_t roundToDouble(uint64_t value)
{
    if (value == 0 || highestBit64(value) < 53)
    {
        return value;
    }

    const int32_t dropped = highestBit64(value) - 52;
    const uint64_t unit = uint64_t{1} << dropped;
    const uint64_t rest = value & (unit - 1);
    const uint64_t kept = value - rest;
    const uint64_t half = unit >> 1;

    if (rest > half || (rest == half && (kept & unit) != 0))
    {
        return kept + unit;
    }

    return kept;
}

// The integer square root (rounded down) of a 64-bit value, bit by bit.
constexpr uint64_t squareRoot64(uint64_t value)
{
    uint64_t root = 0;
    uint64_t bit = uint64_t{1} << 62;

    while (bit > value)
    {
        bit >>= 2;
    }

    while (bit != 0)
    {
        if (value >= root + bit)
        {
            value -= root + bit;
            root = (root >> 1) + bit;
        }
        else
        {
            root >>= 1;
        }

        bit >>= 2;
    }

    return root;
}

constexpr uint64_t square(int32_t value)
{
    const uint64_t magnitude = value < 0 ? uint64_t{0} - static_cast<uint64_t>(int64_t{value}) : uint64_t(value);

    return magnitude * magnitude;
}
} // namespace detail

// The length the original takes on the FPU for the fine normalisation: x, y, z loaded exactly, y*y + z*z, then + x*x,
// the root, each rounded to a double's 53 bits (the precision its start-up sets, rounding to nearest), the root then
// truncated to an integer (_ftol) and its low 32 bits taken. Done in integers: the square root rounded down, then
// one more when the root rounded to 53 bits reaches the next integer.
constexpr int32_t fpuLength(const Vector3i& v)
{
    const uint64_t yz =
        detail::roundToDouble(detail::roundToDouble(detail::square(v.y)) + detail::roundToDouble(detail::square(v.z)));
    const uint64_t sum = detail::roundToDouble(yz + detail::roundToDouble(detail::square(v.x)));
    const uint64_t root = detail::squareRoot64(sum);

    // The root is below 2^32 (sum < 2^64), so next * next fits 64 bits. sqrt(sum) rounds up to next when it lies
    // above the midpoint of next and the double below it, next - 2^-t: (next^2 - sum) * 2^(t-1) <= root.
    const uint64_t next = root + 1;
    const uint64_t distance = next * next - sum;
    const int32_t exponent = detail::highestBit64(next);
    const int32_t t = 53 - exponent + ((next & (next - 1)) == 0 ? 1 : 0);
    const uint64_t length = distance <= (root >> (t - 1)) ? next : root;

    return static_cast<int32_t>(static_cast<uint32_t>(length));
}

// The vector scaled to the length 0x20000: each component (c << 17) / fpuLength, in the order x, y, z. A length of 0
// faults before anything is written: the vector stays and the fault is returned.
constexpr x86::DivisionFault normalizeFine(Vector3i& v)
{
    const int32_t length = fpuLength(v);

    for (const auto c : detail::kWide)
    {
        const Quotient q = divShift17Wide(v.*c, length);

        if (q.faulted())
        {
            return q.fault;
        }

        v.*c = q.value;
    }

    return x86::DivisionFault::None;
}

constexpr AxesFine identityAxesFine()
{
    return {{{{kOne17, 0, 0}, {0, kOne17, 0}, {0, 0, kOne17}}}};
}

// The identity axes and the position (0, 0, 0).
constexpr PoseFine identityPoseFine()
{
    return {identityAxesFine(), {0, 0, 0}};
}

constexpr AxesFine transpose(const AxesFine& a)
{
    AxesFine out{};

    for (size_t row = 0; row < 3; ++row)
    {
        for (size_t column = 0; column < 3; ++column)
        {
            out.axis[column].*detail::kWide[row] = a.axis[row].*detail::kWide[column];
        }
    }

    return out;
}

namespace detail
{
// The fine turn: as turnShort with the sine and cosine << 3 (1.17) and each product by mulShift17Wide, the sums in
// 32 bits.
constexpr void turnFine(Vector3i& first, Vector3i& second, int32_t s, int32_t c)
{
    const int32_t s8 = x86::shl(s, 3);
    const int32_t c8 = x86::shl(c, 3);

    for (size_t i = 0; i < 3; ++i)
    {
        const auto m = kWide[i];
        const int32_t a = first.*m;
        const int32_t b = second.*m;

        first.*m = x86::add(mulShift17Wide(a, c8), mulShift17Wide(b, s8));
        second.*m = x86::sub(mulShift17Wide(b, c8), mulShift17Wide(a, s8));
    }
}
} // namespace detail

constexpr void turnHeading(const TrigTables& tables, AxesFine& a, int32_t angle)
{
    detail::turnFine(a.axis[2], a.axis[0], sine(tables, angle), cosine(tables, angle));
}

constexpr void turnPitch(const TrigTables& tables, AxesFine& a, int32_t angle)
{
    detail::turnFine(a.axis[0], a.axis[1], sine(tables, angle), cosine(tables, angle));
}

constexpr void turnRoll(const TrigTables& tables, AxesFine& a, int32_t angle)
{
    detail::turnFine(a.axis[1], a.axis[2], sine(tables, angle), cosine(tables, angle));
}

constexpr AxesFine axesFineFromAngles(const TrigTables& tables, int32_t heading, int32_t pitch, int32_t roll)
{
    AxesFine a = identityAxesFine();

    turnHeading(tables, a, heading);
    turnPitch(tables, a, pitch);
    turnRoll(tables, a, roll);

    return a;
}

// The fine axes made square and of length 1: as orthonormalize, by normalizeFine, axis 1 += -(axis 1 . axis 0) *
// axis 0 (dotFine, addScaledFine), axis 2 = crossFine. A normalisation that faults stops it there with its fault
// (what was done before it stays).
constexpr x86::DivisionFault orthonormalizeFine(AxesFine& a)
{
    x86::DivisionFault fault = normalizeFine(a.axis[0]);

    if (fault != x86::DivisionFault::None)
    {
        return fault;
    }

    fault = normalizeFine(a.axis[1]);

    if (fault != x86::DivisionFault::None)
    {
        return fault;
    }

    addScaledFine(a.axis[1], x86::neg(dotFine(a.axis[1], a.axis[0])), a.axis[0]);
    fault = normalizeFine(a.axis[1]);

    if (fault != x86::DivisionFault::None)
    {
        return fault;
    }

    a.axis[2] = crossFine(a.axis[0], a.axis[1]);

    return x86::DivisionFault::None;
}

// The cheaper correction step of the fine axes (the player's 128 Hz step): with d00, d11, d01 by dotFine,
//   k = (d01 << 17) / (d00 + d11), s0 = ((d00 + 0x20000) << 17) / (2 * d00), s1 likewise of d11 (divShift17Wide),
//   axis 0 = s0 * axis 0 - k * axis 1, axis 1 = s1 * axis 1 - k * axis 0 (scaleFine, the old axes),
//   axis 2 = axis 0 x axis 1 (crossFine).
// A division that faults leaves the axes as they were and returns its fault.
constexpr x86::DivisionFault reorthogonalizeFine(AxesFine& a)
{
    const Vector3i first = a.axis[0];
    const Vector3i second = a.axis[1];
    const int32_t d00 = dotFine(first, first);
    const int32_t d11 = dotFine(second, second);
    const int32_t d01 = dotFine(first, second);
    const Quotient k = divShift17Wide(d01, x86::add(d00, d11));

    if (k.faulted())
    {
        return k.fault;
    }

    const Quotient s0 = divShift17Wide(x86::add(d00, kOne17), x86::add(d00, d00));

    if (s0.faulted())
    {
        return s0.fault;
    }

    const Quotient s1 = divShift17Wide(x86::add(d11, kOne17), x86::add(d11, d11));

    if (s1.faulted())
    {
        return s1.fault;
    }

    a.axis[0] = sub(scaleFine(s0.value, first), scaleFine(k.value, second));
    a.axis[1] = sub(scaleFine(s1.value, second), scaleFine(k.value, first));
    a.axis[2] = crossFine(a.axis[0], a.axis[1]);

    return x86::DivisionFault::None;
}

// ---- The conversions between the two forms ----

// A short vector (or axis) to the fine form: sign-extended, << 3 (in 32 bits).
constexpr Vector3i toFine(const Vector3s& v)
{
    return {x86::shl(int32_t{v.x}, 3), x86::shl(int32_t{v.y}, 3), x86::shl(int32_t{v.z}, 3)};
}

// A fine vector (or axis) to the short form: >> 3 (arithmetic), the low 16 bits.
constexpr Vector3s fromFine(const Vector3i& v)
{
    return {static_cast<int16_t>(x86::sar(v.x, 3)), static_cast<int16_t>(x86::sar(v.y, 3)),
            static_cast<int16_t>(x86::sar(v.z, 3))};
}

constexpr AxesFine toFine(const Axes& a)
{
    return {{{toFine(a.axis[0]), toFine(a.axis[1]), toFine(a.axis[2])}}};
}

constexpr Axes fromFine(const AxesFine& a)
{
    return {{{fromFine(a.axis[0]), fromFine(a.axis[1]), fromFine(a.axis[2])}}};
}

// A position to the fine form: << 3, wrapping at 32 bits.
constexpr Vector3i positionToFine(const Vector3i& v)
{
    return {x86::shl(v.x, 3), x86::shl(v.y, 3), x86::shl(v.z, 3)};
}

// A fine position to the short form's: >> 3 (arithmetic).
constexpr Vector3i positionFromFine(const Vector3i& v)
{
    return sar(v, 3);
}

} // namespace reborn::core::fixed
