// core's fixed-point math against the original's own routines, run from the player's FSIM.LBB (Windows x86, with the
// game folder given to CMake as REBORN_GAME_DIR; without it the cases say so and pass). Every angle of the sine, a
// wide grid and millions of random arguments of the others (.claude/docs/core.md "The fixed-point math").
#include "core/FixedMath.h"
#include "data/FsimTables.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <array>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

using namespace reborn::core;
using namespace reborn::core::fixed;
using reborn::core::x86::DivisionFault;
using reborn::test::OriginalImage;
using reborn::test::OriginalResult;

namespace
{
// The routines' places in SCE 1.5's FSIM.LBB: register entries take their arguments in eax, edx, ebx (a pointer in
// eax for the vectors); stack entries take them on the stack.
constexpr uint32_t kSineStack = 0x408254;
constexpr uint32_t kCosineStack = 0x40825D;
constexpr uint32_t kArctangent = 0x4082EC;
constexpr uint32_t kMulShift14 = 0x4083E2;
constexpr uint32_t kDivShift14Short = 0x4083F9;
constexpr uint32_t kMulDivShort = 0x408422;
constexpr uint32_t kLength2 = 0x40843C;
constexpr uint32_t kMulShift12 = 0x40845A;
constexpr uint32_t kDivShift12Short = 0x408471;
constexpr uint32_t kApproxLength3 = 0x40849B;
constexpr uint32_t kApproxLength2 = 0x4084F7;
constexpr uint32_t kMulShift14Wide = 0x408536;
constexpr uint32_t kDivShift14WideShortDivisor = 0x408551;
constexpr uint32_t kDivShift14Wide = 0x408571;
constexpr uint32_t kMulDiv = 0x408596;
constexpr uint32_t kLowestSetBitStack = 0x40859B;
constexpr uint32_t kHighestSetBitStack = 0x4085AE;
constexpr uint32_t kSquareRoot = 0x4080E3;
constexpr uint32_t kLength = 0x408123;
constexpr uint32_t kNormalize = 0x40814B;
constexpr uint32_t kDot14Stack = 0x404712;

// The arguments: values at the edges of 16 and 32 bits and of the routines' ranges, then random ones.
constexpr std::array<uint32_t, 30> kEdges = {
    0,      1,       2,       3,          4,           0xF,         0x10,        0xFF,        0x100,       0x7FF,
    0x800,  0xFFF,   0x1000,  0x1FFF,     0x2000,      0x3FFF,      0x4000,      0x7FFF,      0x8000,      0x8001,
    0xFFFF, 0x10000, 0x10001, 0x7FFFFFFF, 0x80000000u, 0x80000001u, 0xFFFF0000u, 0xFFFF8000u, 0xFFFFFFFEu, 0xFFFFFFFFu};

class Random
{
public:
    uint32_t next()
    {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;

        return state_;
    }

    // Random bits, often cut to a random width so that small values come up as often as large ones.
    uint32_t value()
    {
        const uint32_t bits = next();
        const uint32_t width = next() % 33;
        const uint32_t masked = width == 32 ? bits : bits & ((1u << width) - 1);

        return (next() & 1) != 0 ? masked : static_cast<uint32_t>(-static_cast<int32_t>(masked));
    }

    int16_t component()
    {
        return static_cast<int16_t>(value());
    }

private:
    uint32_t state_ = 0x2545F491u;
};

DivisionFault faultOf(uint32_t exception)
{
    switch (exception)
    {
    case 0:
        return DivisionFault::None;
    case EXCEPTION_INT_DIVIDE_BY_ZERO:
        return DivisionFault::DivideByZero;
    case EXCEPTION_INT_OVERFLOW:
        return DivisionFault::QuotientTooLarge;
    default:
        return static_cast<DivisionFault>(0xFF); // anything else is a failure
    }
}

// The comparison of many calls: counts them and the differences, keeps the first difference's text.
class Comparison
{
public:
    explicit Comparison(const char* name) : name_(name) {}

    void same(bool equal, const char* format, uint32_t a, uint32_t b, uint32_t c, uint32_t original, uint32_t ours)
    {
        ++calls_;

        if (equal)
        {
            return;
        }

        if (differences_++ == 0)
        {
            char text[256];

            std::snprintf(text, sizeof text, format, a, b, c, original, ours);
            first_ = text;
        }
    }

    void check() const
    {
        MESSAGE(std::string(name_) << ": " << calls_ << " calls");

        if (differences_ != 0)
        {
            MESSAGE(std::string(name_) << ": " << differences_ << " differences, the first: " << first_);
        }

        CHECK(differences_ == 0);
    }

private:
    const char* name_;
    uint64_t calls_ = 0;
    uint64_t differences_ = 0;
    std::string first_;
};

// The game's FSIM.LBB mapped once, and its tables as data reads them.
struct Original
{
    OriginalImage image;
    std::optional<reborn::data::TrigTableData> tables;
    std::string error;
};

const Original& original()
{
    static Original* loaded = []
    {
        Original* o = new Original;
        const std::string folder = reborn::test::gameFolder();

        if (folder.empty())
        {
            o->error = "no game folder (REBORN_GAME_DIR)";
            return o;
        }

        const std::string path = folder + "/FSIM.LBB";

        if (!o->image.load(path))
        {
            o->error = o->image.error();
            return o;
        }

        std::vector<uint8_t> bytes;
        std::FILE* file = nullptr;

        if (fopen_s(&file, path.c_str(), "rb") == 0 && file != nullptr)
        {
            uint8_t buffer[65536];
            size_t got = 0;

            while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0)
            {
                bytes.insert(bytes.end(), buffer, buffer + got);
            }

            std::fclose(file);
        }

        o->tables = reborn::data::readTrigTables(bytes);

        if (!o->tables)
        {
            o->error = path + ": the tables cannot be read";
        }

        return o;
    }();

    return *loaded;
}

bool available()
{
    if (!original().error.empty())
    {
        MESSAGE("skipped: " << original().error);
        return false;
    }

    return true;
}

// A quotient against the original's: the same fault, or the same value.
bool sameQuotient(const OriginalResult& o, const Quotient& q)
{
    const DivisionFault fault = faultOf(o.exception);

    return fault == q.fault && (q.faulted() || static_cast<int32_t>(o.eax) == q.value);
}

uint32_t u(int32_t value)
{
    return static_cast<uint32_t>(value);
}
} // namespace

TEST_CASE("original: the sine and cosine of every angle")
{
    if (!available())
    {
        return;
    }

    const OriginalImage& image = original().image;
    const TrigTables tables = original().tables->tables();
    Comparison sines("sine");
    Comparison cosines("cosine");
    Random random;

    for (uint32_t i = 0; i < 0x10000 + 100000; ++i)
    {
        // Every 16-bit angle, then random high bits.
        const uint32_t angle = i < 0x10000 ? i : random.next();
        const uint32_t s = image.callStack(kSineStack, &angle, 1).eax;
        const uint32_t c = image.callStack(kCosineStack, &angle, 1).eax;

        sines.same(u(sine(tables, static_cast<int32_t>(angle))) == s, "sine(%08X%.0u%.0u): %08X, ours %08X", angle, 0,
                   0, s, u(sine(tables, static_cast<int32_t>(angle))));
        cosines.same(u(cosine(tables, static_cast<int32_t>(angle))) == c, "cosine(%08X%.0u%.0u): %08X, ours %08X",
                     angle, 0, 0, c, u(cosine(tables, static_cast<int32_t>(angle))));
    }

    sines.check();
    cosines.check();
}

TEST_CASE("original: the arctangent on a grid, at the edges and at random")
{
    if (!available())
    {
        return;
    }

    const OriginalImage& image = original().image;
    const TrigTables tables = original().tables->tables();
    Comparison comparison("arctangent");

    auto one = [&](uint32_t y, uint32_t x)
    {
        const uint32_t o = image.callRegisters(kArctangent, y, x).eax;
        const uint32_t ours = u(arctangent(tables, static_cast<int32_t>(y), static_cast<int32_t>(x)));

        comparison.same(o == ours, "arctangent(%08X, %08X%.0u): %08X, ours %08X", y, x, 0, o, ours);
    };

    for (int32_t y = -300; y <= 300; ++y)
    {
        for (int32_t x = -300; x <= 300; ++x)
        {
            one(u(y), u(x));
        }
    }

    for (uint32_t y : kEdges)
    {
        for (uint32_t x : kEdges)
        {
            one(y, x);
        }
    }

    Random random;

    for (int i = 0; i < 4000000; ++i)
    {
        one(random.value(), random.value());
    }

    comparison.check();
}

TEST_CASE("original: products and quotients with shifts")
{
    if (!available())
    {
        return;
    }

    const OriginalImage& image = original().image;
    Comparison m14("mulShift14"), m12("mulShift12"), m14w("mulShift14Wide");
    Comparison d14s("divShift14Short"), d12s("divShift12Short"), d14w("divShift14Wide"),
        d14ws("divShift14WideShortDivisor");

    auto two = [&](uint32_t a, uint32_t b)
    {
        const int32_t sa = static_cast<int32_t>(a);
        const int32_t sb = static_cast<int32_t>(b);
        const char* format = "(%08X, %08X%.0u): %08X, ours %08X";
        OriginalResult o = image.callRegisters(kMulShift14, a, b);

        m14.same(o.exception == 0 && o.eax == u(mulShift14(sa, sb)), format, a, b, 0, o.eax, u(mulShift14(sa, sb)));
        o = image.callRegisters(kMulShift12, a, b);
        m12.same(o.exception == 0 && o.eax == u(mulShift12(sa, sb)), format, a, b, 0, o.eax, u(mulShift12(sa, sb)));
        o = image.callRegisters(kMulShift14Wide, a, b);
        m14w.same(o.exception == 0 && o.eax == u(mulShift14Wide(sa, sb)), format, a, b, 0, o.eax,
                  u(mulShift14Wide(sa, sb)));

        Quotient q = divShift14Short(sa, sb);

        o = image.callRegisters(kDivShift14Short, a, b);
        d14s.same(sameQuotient(o, q), format, a, b, 0, o.exception != 0 ? o.exception : o.eax, u(q.value));
        q = divShift12Short(sa, sb);
        o = image.callRegisters(kDivShift12Short, a, b);
        d12s.same(sameQuotient(o, q), format, a, b, 0, o.exception != 0 ? o.exception : o.eax, u(q.value));
        q = divShift14Wide(sa, sb);
        o = image.callRegisters(kDivShift14Wide, a, b);
        d14w.same(sameQuotient(o, q), format, a, b, 0, o.exception != 0 ? o.exception : o.eax, u(q.value));
        q = divShift14WideShortDivisor(sa, sb);
        o = image.callRegisters(kDivShift14WideShortDivisor, a, b);
        d14ws.same(sameQuotient(o, q), format, a, b, 0, o.exception != 0 ? o.exception : o.eax, u(q.value));
    };

    for (uint32_t a : kEdges)
    {
        for (uint32_t b : kEdges)
        {
            two(a, b);
        }
    }

    Random random;

    for (int i = 0; i < 2000000; ++i)
    {
        two(random.value(), random.value());
    }

    for (const Comparison* c : {&m14, &m12, &m14w, &d14s, &d12s, &d14w, &d14ws})
    {
        c->check();
    }
}

TEST_CASE("original: a * b / c in 16 and 32 bits")
{
    if (!available())
    {
        return;
    }

    const OriginalImage& image = original().image;
    Comparison shortOne("mulDivShort"), wide("mulDiv");

    auto three = [&](uint32_t a, uint32_t b, uint32_t c)
    {
        const int32_t sa = static_cast<int32_t>(a);
        const int32_t sb = static_cast<int32_t>(b);
        const int32_t sc = static_cast<int32_t>(c);
        const char* format = "(%08X, %08X, %08X): %08X, ours %08X";
        Quotient q = mulDivShort(sa, sb, sc);
        OriginalResult o = image.callRegisters(kMulDivShort, a, b, c);

        shortOne.same(sameQuotient(o, q), format, a, b, c, o.exception != 0 ? o.exception : o.eax, u(q.value));
        q = mulDiv(sa, sb, sc);
        o = image.callRegisters(kMulDiv, a, b, c);
        wide.same(sameQuotient(o, q), format, a, b, c, o.exception != 0 ? o.exception : o.eax, u(q.value));
    };

    for (uint32_t a : kEdges)
    {
        for (uint32_t b : kEdges)
        {
            for (uint32_t c : kEdges)
            {
                three(a, b, c);
            }
        }
    }

    Random random;

    for (int i = 0; i < 2000000; ++i)
    {
        three(random.value(), random.value(), random.value());
    }

    shortOne.check();
    wide.check();
}

TEST_CASE("original: lengths, the square root and the bit scans")
{
    if (!available())
    {
        return;
    }

    const OriginalImage& image = original().image;
    Comparison root("squareRoot"), two("length2"), approx2("approxLength2"), approx3("approxLength3"),
        lowest("lowestSetBit"), highest("highestSetBit");

    auto rootOf = [&](uint32_t v)
    {
        const OriginalResult o = image.callRegisters(kSquareRoot, v);

        root.same(o.exception == 0 && o.eax == squareRoot(v), "squareRoot(%08X%.0u%.0u): %08X, ours %08X", v, 0, 0,
                  o.eax, squareRoot(v));

        const uint32_t l = image.callStack(kLowestSetBitStack, &v, 1).eax;

        lowest.same(l == u(lowestSetBit(v)), "lowestSetBit(%08X%.0u%.0u): %08X, ours %08X", v, 0, 0, l,
                    u(lowestSetBit(v)));

        const uint32_t h = image.callStack(kHighestSetBitStack, &v, 1).eax;

        highest.same(h == u(highestSetBit(v)), "highestSetBit(%08X%.0u%.0u): %08X, ours %08X", v, 0, 0, h,
                     u(highestSetBit(v)));
    };

    for (uint32_t v = 0; v < (1u << 22); ++v)
    {
        rootOf(v);
    }

    for (uint32_t n = 0; n <= 0xFFFF; ++n)
    {
        rootOf(n * n - 1);
        rootOf(n * n);
        rootOf(n * n + 1);
    }

    Random random;

    for (int i = 0; i < 4000000; ++i)
    {
        rootOf(random.next());
    }

    auto lengths = [&](uint32_t a, uint32_t b, uint32_t c)
    {
        const int32_t sa = static_cast<int32_t>(a);
        const int32_t sb = static_cast<int32_t>(b);
        const int32_t sc = static_cast<int32_t>(c);
        OriginalResult o = image.callRegisters(kLength2, a, b);

        two.same(o.exception == 0 && o.eax == length2(sa, sb), "length2(%08X, %08X%.0u): %08X, ours %08X", a, b, 0,
                 o.eax, length2(sa, sb));
        o = image.callRegisters(kApproxLength2, a, b);
        approx2.same(o.exception == 0 && o.eax == u(approxLength2(sa, sb)),
                     "approxLength2(%08X, %08X%.0u): %08X, ours %08X", a, b, 0, o.eax, u(approxLength2(sa, sb)));
        o = image.callRegisters(kApproxLength3, a, b, c);
        approx3.same(o.exception == 0 && o.eax == u(approxLength3(sa, sb, sc)),
                     "approxLength3(%08X, %08X, %08X): %08X, ours %08X", a, b, c, o.eax, u(approxLength3(sa, sb, sc)));
    };

    for (uint32_t a : kEdges)
    {
        for (uint32_t b : kEdges)
        {
            for (uint32_t c : kEdges)
            {
                lengths(a, b, c);
            }
        }
    }

    for (int i = 0; i < 2000000; ++i)
    {
        lengths(random.value(), random.value(), random.value());
    }

    for (const Comparison* c : {&root, &two, &approx2, &approx3, &lowest, &highest})
    {
        c->check();
    }
}

TEST_CASE("original: vectors: length, dot product, normalize")
{
    if (!available())
    {
        return;
    }

    const OriginalImage& image = original().image;
    Comparison lengths("length"), dots("dot14"), normals("normalize");

    auto vectors = [&](const Vector3s& a, const Vector3s& b)
    {
        const uint32_t pa = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&a));
        const uint32_t pb = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&b));
        const uint32_t ax = static_cast<uint16_t>(a.x) | static_cast<uint32_t>(static_cast<uint16_t>(a.y)) << 16;
        const uint32_t az = static_cast<uint16_t>(a.z);
        OriginalResult o = image.callRegisters(kLength, pa);

        lengths.same(o.exception == 0 && o.eax == length(a), "length(%08X %04X%.0u): %08X, ours %08X", ax, az, 0, o.eax,
                     length(a));

        const uint32_t args[2] = {pa, pb};

        o = image.callStack(kDot14Stack, args, 2);
        dots.same(o.exception == 0 && o.eax == u(dot14(a, b)), "dot14(%08X %04X, ...%.0u): %08X, ours %08X", ax, az, 0,
                  o.eax, u(dot14(a, b)));

        Vector3s theirs = a;
        Vector3s mine = a;

        o = image.callRegisters(kNormalize, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&theirs)));

        const uint32_t ours = normalize(mine);
        const bool equal =
            o.exception == 0 && o.eax == ours && theirs.x == mine.x && theirs.y == mine.y && theirs.z == mine.z;

        normals.same(equal, "normalize(%08X %04X%.0u): %08X, ours %08X (or the components differ)", ax, az, 0,
                     o.exception != 0 ? o.exception : o.eax, ours);
    };

    for (uint32_t x : kEdges)
    {
        for (uint32_t y : kEdges)
        {
            for (uint32_t z : kEdges)
            {
                const Vector3s a{static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<int16_t>(z)};

                vectors(a, a);
            }
        }
    }

    Random random;

    for (int i = 0; i < 2000000; ++i)
    {
        const Vector3s a{random.component(), random.component(), random.component()};
        const Vector3s b{random.component(), random.component(), random.component()};

        vectors(a, b);
    }

    lengths.check();
    dots.check();
    normals.check();
}
