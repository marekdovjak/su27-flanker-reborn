// What the compiler's settings must give every library (cmake/RebornLibraries.cmake, reborn_compile_options).
#include <doctest/doctest.h>

static_assert(__cplusplus >= 202002L, "C++20 (MSVC reports it only with /Zc:__cplusplus)");

TEST_CASE("build: a * b + c is two roundings, never a fused multiply-add")
{
    // a * b = 1 - 2^-60 exactly, which rounds to 1; so a * b + c is 0 in two roundings and -2^-60 when fused.
    // volatile keeps the compiler from computing it itself.
    volatile double a = 1.0 + 0x1p-30;
    volatile double b = 1.0 - 0x1p-30;
    volatile double c = -1.0;
    const double twoRoundings = a * b + c;
    CHECK(twoRoundings == 0.0);

    volatile float af = 1.0f + 0x1p-13f;
    volatile float bf = 1.0f - 0x1p-13f;
    volatile float cf = -1.0f;
    const float twoRoundingsF = af * bf + cf;
    CHECK(twoRoundingsF == 0.0f);
}
