// The M0 probe's portable checks. Each result is printed in a form that compares exactly between machines: integers
// in decimal, floating-point values as their bits. What the checks are for: .claude/docs/architecture.md "Building
// for Symbian" and the roadmap's M0 step 2.

#include "probe_core.h"

#include <array>
#include <bit>
#include <limits>
#include <type_traits>
#include <utility>

// <cmath> and <cstring> are on the allow list, but a freestanding C++ library (GCCE4Symbian's GCC 14.2) has
// neither, and the C library's headers (Symbian's Open C) clash with it. Then the few C functions are declared here
// and found at link time (Open C's libm and libc); the report says which way was taken ("probe.c_library").
#if __has_include(<cmath>)
#include <cmath>
#include <cstring>
#define PROBE_C_LIBRARY "std"
#else
extern "C"
{
    double sqrt(double value);
    float sqrtf(float value);
    double sin(double value);
    double cos(double value);
    double atan2(double y, double x);
    double exp(double value);
    double pow(double base, double exponent);
    double fmod(double value, double divisor);
    void* memcpy(void* destination, const void* source, std::size_t count);
}
#define PROBE_C_LIBRARY "declared"
#endif

namespace probe
{
namespace
{
#if __has_include(<cmath>)
using std::atan2;
using std::cos;
using std::exp;
using std::fmod;
using std::memcpy;
using std::pow;
using std::sin;
using std::sqrt;
#else
double sqrt(double value)
{
    return ::sqrt(value);
}

float sqrt(float value)
{
    return ::sqrtf(value);
}

using ::atan2;
using ::cos;
using ::exp;
using ::fmod;
using ::memcpy;
using ::pow;
using ::sin;
#endif
} // namespace

// ---- Report --------------------------------------------------------------------------------------------------------

void Report::putChar(char c)
{
    if (used_ + 1 < sizeof(buffer_))
    {
        buffer_[used_++] = c;
        buffer_[used_] = '\0';
    }
    else
    {
        overflow_ = true;
    }
}

void Report::put(const char* text)
{
    while (*text != '\0')
    {
        putChar(*text++);
    }
}

void Report::putDecimal(uint64_t value)
{
    char digits[24];
    int count = 0;

    do
    {
        digits[count++] = static_cast<char>('0' + value % 10);
        value /= 10;
    } while (value != 0);

    while (count > 0)
    {
        putChar(digits[--count]);
    }
}

void Report::begin(const char* name)
{
    put(name);
    putChar('=');
}

void Report::text(const char* name, const char* value)
{
    begin(name);
    put(value);
    putChar('\n');
}

void Report::i64(const char* name, int64_t value)
{
    begin(name);

    if (value < 0)
    {
        putChar('-');
        putDecimal(0 - static_cast<uint64_t>(value));
    }
    else
    {
        putDecimal(static_cast<uint64_t>(value));
    }

    putChar('\n');
}

void Report::u64(const char* name, uint64_t value)
{
    begin(name);
    putDecimal(value);
    putChar('\n');
}

void Report::hex(const char* name, uint64_t value, int digits)
{
    begin(name);
    put("0x");

    for (int shift = (digits - 1) * 4; shift >= 0; shift -= 4)
    {
        putChar("0123456789ABCDEF"[(value >> shift) & 0xF]);
    }

    putChar('\n');
}

void Report::flag(const char* name, bool value)
{
    text(name, value ? "yes" : "no");
}

// ---- The faulting operations ---------------------------------------------------------------------------------------

int32_t divide32(int32_t a, int32_t b)
{
    return a / b;
}

int32_t remainder32(int32_t a, int32_t b)
{
    return a % b;
}

int64_t divide64(int64_t a, int64_t b)
{
    return a / b;
}

uint32_t divideUnsigned32(uint32_t a, uint32_t b)
{
    return a / b;
}

namespace
{
// ---- Static construction -------------------------------------------------------------------------------------------

// Volatile, and the value taken from a volatile input: the constructor must really run at start-up, or the report
// shows it; the compiler cannot fold the result into a constant.
volatile int g_constructorCalls = 0;
volatile int g_constructorSeed = 0x5EED;

struct StaticProbe
{
    StaticProbe() : value(g_constructorSeed)
    {
        g_constructorCalls = g_constructorCalls + 1;
    }

    int value;
};

StaticProbe g_staticProbe;

// A function-local static with a dynamic initialiser: needs the compiler's guard functions (__cxa_guard_acquire).
PROBE_NOINLINE int localStatic(int seed)
{
    static const int computed = seed * 3 + 1;

    return computed;
}

// ---- C++20 ---------------------------------------------------------------------------------------------------------

consteval int squareAtCompileTime(int value)
{
    return value * value;
}

constexpr int sumUpTo(int count)
{
    int sum = 0;

    for (int i = 1; i <= count; ++i)
    {
        sum += i;
    }

    return sum;
}

template <typename T>
    requires std::is_integral_v<T>
constexpr T twice(T value)
{
    return value + value;
}

struct Settings
{
    int width = 0;
    int height = 0;
    bool fullscreen = false;
};

constexpr std::array<int, 4> kSquares = {squareAtCompileTime(1), squareAtCompileTime(2), squareAtCompileTime(3),
                                         squareAtCompileTime(4)};

static_assert(sumUpTo(100) == 5050);
static_assert(twice<int16_t>(21) == 42);
static_assert(kSquares[3] == 16);

// ---- Packed structures ---------------------------------------------------------------------------------------------

#pragma pack(push, 1)
struct PackedRecord
{
    uint8_t kind;
    uint32_t value;
    uint16_t count;
    int8_t delta;
};
#pragma pack(pop)

static_assert(sizeof(PackedRecord) == 8);
static_assert(offsetof(PackedRecord, kind) == 0);
static_assert(offsetof(PackedRecord, value) == 1);
static_assert(offsetof(PackedRecord, count) == 5);
static_assert(offsetof(PackedRecord, delta) == 7);

enum SmallEnum
{
    kSmallA,
    kSmallB
};

// Inputs the compiler cannot see through, so the arithmetic happens at run time on the target.
volatile int32_t g_i32[] = {0x7FFFFFFF, -0x7FFFFFFF, -7, 2, -5, INT32_MIN, -1};
volatile uint32_t g_u32[] = {0xFFFFFFFFu, 0x80000000u, 0xFFFFFFFEu};
volatile int64_t g_i64[] = {-0x123456789ABCDEFLL, 1000, -1234567890123LL};
volatile uint64_t g_u64[] = {0xFFFFFFFFFFFFFFFFull, 3, 0x123456789ABCDEF1ull, 0xFEDCBA9876543211ull};
volatile double g_f64[] = {1.0 + 0x1p-27, 1.0 - 0x1p-27, -1.0, 2.0, 1.0, 3.0, 0.5, 2.5, 1.5, -2.7, 1e10, 0.1};
volatile float g_f32[] = {1.0f + 0x1p-13f, 1.0f - 0x1p-13f, -1.0f, 0.1f, 3.0f};

uint64_t bits(double value)
{
    return std::bit_cast<uint64_t>(value);
}

uint32_t bits(float value)
{
    return std::bit_cast<uint32_t>(value);
}

void runCompilerFacts(Report& report)
{
#if defined(__clang__)
    report.text("compiler", "clang " __clang_version__);
#elif defined(__GNUC__)
    report.text("compiler", "gcc " __VERSION__);
#elif defined(_MSC_VER)
    report.u64("compiler.msc_full_ver", _MSC_FULL_VER);
#else
    report.text("compiler", "unknown");
#endif

#if defined(_MSVC_LANG)
    report.i64("cplusplus", _MSVC_LANG);
#else
    report.i64("cplusplus", __cplusplus);
#endif

    report.u64("sizeof.int", sizeof(int));
    report.u64("sizeof.long", sizeof(long));
    report.u64("sizeof.long_long", sizeof(long long));
    report.u64("sizeof.pointer", sizeof(void*));
    report.u64("sizeof.wchar_t", sizeof(wchar_t));
    report.u64("sizeof.enum", sizeof(SmallEnum));
    report.u64("sizeof.long_double", sizeof(long double));
    report.u64("alignof.int64", alignof(int64_t));
    report.u64("alignof.double", alignof(double));
    report.text("endian", std::endian::native == std::endian::little ? "little" : "big");
    report.flag("char_is_signed", std::numeric_limits<char>::is_signed);
    report.text("probe.c_library", PROBE_C_LIBRARY);
}

void runStatics(Report& report)
{
    report.i64("static.constructor_calls", g_constructorCalls);
    report.hex("static.value", static_cast<uint32_t>(g_staticProbe.value), 4);
    report.i64("static.local_first", localStatic(7));
    report.i64("static.local_second", localStatic(100));
}

void runCxx20(Report& report)
{
    const Settings settings{.width = 640, .height = 360, .fullscreen = true};
    const auto add = []<typename T>(T a, T b) { return a + b; };

    report.i64("cxx20.designated", settings.width * 1000 + settings.height + (settings.fullscreen ? 1 : 0));
    report.i64("cxx20.template_lambda", add(40, 2));
    report.i64("cxx20.constexpr_array", kSquares[0] + kSquares[1] + kSquares[2] + kSquares[3]);
    report.i64("cxx20.popcount", std::popcount(static_cast<uint32_t>(g_u32[0])));
    report.i64("cxx20.countl_zero", std::countl_zero(static_cast<uint32_t>(g_u32[1]) >> 5));
    report.hex("cxx20.bit_cast", bits(static_cast<double>(g_f64[3])), 16);
}

void runIntegers(Report& report)
{
    const int32_t big = g_i32[0];
    const int32_t minusBig = g_i32[1];

    report.i64("int.mul_32x32_64", static_cast<int64_t>(big) * minusBig);
    report.u64("int.umul_32x32_64", static_cast<uint64_t>(g_u32[0]) * g_u32[0]);
    report.u64("int.umul_wrap_32", static_cast<uint32_t>(g_u32[0] * g_u32[0]));
    report.u64("int.mul_64x64_wrap", g_u64[2] * g_u64[3]);
    report.i64("int.mul_64x64_signed", static_cast<int64_t>(g_u64[2]) * g_i64[2]);
    report.i64("int.div_trunc", g_i32[2] / g_i32[3]);
    report.i64("int.rem_trunc", g_i32[2] % g_i32[3]);
    report.i64("int.shr_negative_32", g_i32[4] >> 1);
    report.i64("int.shr_negative_64", g_i64[2] >> 17);
    report.i64("int.u32_to_i32", static_cast<int32_t>(g_u32[1]));
    report.i64("int.u32_to_i32_b", static_cast<int32_t>(g_u32[2]));
    report.u64("int.add_wrap_u32", static_cast<uint32_t>(g_u32[0] + 2u));
    report.i64("int.div64", g_i64[0] / g_i64[1]);
    report.i64("int.rem64", g_i64[0] % g_i64[1]);
    report.u64("int.udiv64", g_u64[0] / g_u64[1]);
    report.u64("int.shl64", static_cast<uint64_t>(1) << (g_u64[1] * 21));
    report.i64("int.divide32_call", divide32(g_i32[2], g_i32[3]));
    report.i64("int.divide64_call", divide64(g_i64[0], g_i64[1]));
}

void runFloats(Report& report)
{
    // a * b + c: with the product rounded first the answer is 0; contracted into a fused multiply-add it is not.
    report.hex("float.mul_add_f64", bits(g_f64[0] * g_f64[1] + g_f64[2]), 16);
    report.hex("float.mul_add_f32", bits(g_f32[0] * g_f32[1] + g_f32[2]), 8);
    report.hex("float.sum_f32", bits(g_f32[3] + g_f32[3] + g_f32[3]), 8);
    report.hex("float.div_f64", bits(g_f64[4] / g_f64[5]), 16);
    report.hex("float.div_f32", bits(1.0f / g_f32[4]), 8);
    report.hex("float.sqrt", bits(sqrt(static_cast<double>(g_f64[3]))), 16);
    report.hex("float.sqrt_f32", bits(sqrt(static_cast<float>(g_f32[4]))), 8);
    report.hex("float.sin", bits(sin(static_cast<double>(g_f64[4]))), 16);
    report.hex("float.cos", bits(cos(static_cast<double>(g_f64[6]))), 16);
    report.hex("float.atan2", bits(atan2(static_cast<double>(g_f64[4]), static_cast<double>(g_f64[5]))), 16);
    report.hex("float.exp", bits(exp(static_cast<double>(g_f64[6]))), 16);
    report.hex("float.pow", bits(pow(static_cast<double>(g_f64[7]), static_cast<double>(g_f64[8]))), 16);
    report.hex("float.fmod", bits(fmod(static_cast<double>(g_f64[10]), static_cast<double>(g_f64[5]))), 16);
    report.i64("float.to_int_negative", static_cast<int32_t>(g_f64[9]));
    report.i64("float.to_int64_large", static_cast<int64_t>(g_f64[10]));
    report.hex("float.f64_to_f32", bits(static_cast<float>(g_f64[11])), 8);
}

volatile unsigned char g_recordBytes[] = {0x07, 0x78, 0x56, 0x34, 0x12, 0x34, 0x12, 0xFE};

// Copies a record from wherever it lies; not inlined, so the copy happens at run time from a run-time address.
PROBE_NOINLINE void readRecord(const unsigned char* source, PackedRecord& record)
{
    memcpy(&record, source, sizeof(record));
}

void runPacked(Report& report)
{
    // A record at an odd address, as it lies in a file: the bytes are copied, never read through a packed pointer.
    alignas(4) unsigned char buffer[12] = {};

    for (size_t i = 0; i < sizeof(g_recordBytes); ++i)
    {
        buffer[1 + i] = g_recordBytes[i];
    }

    PackedRecord record;

    readRecord(buffer + 1, record);

    const uint8_t kind = record.kind;
    const uint32_t value = record.value;
    const uint16_t count = record.count;
    const int8_t delta = record.delta;

    report.i64("packed.kind", kind);
    report.hex("packed.value", value, 8);
    report.hex("packed.count", count, 4);
    report.i64("packed.delta", delta);
}
} // namespace

void runCore(Report& report)
{
    runCompilerFacts(report);
    runStatics(report);
    runCxx20(report);
    runIntegers(report);
    runFloats(report);
    runPacked(report);
}
} // namespace probe
