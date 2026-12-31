// The pace of the window's pictures by a limit a second (src/app/PicturePace.h).
#include "app/PicturePace.h"

#include <doctest/doctest.h>

#include <cstdint>

using reborn::app::PicturePace;

TEST_CASE("picture pace: no limit waits for nothing")
{
    PicturePace pace;

    pace.set(0, 144000);
    CHECK(pace.periodNs() == 0);
    CHECK(pace.refreshesEach() == 1);
    CHECK(pace.next(5) == 5);
    CHECK(pace.next(6) == 6);
}

TEST_CASE("picture pace: a limit the display keeps by itself waits for nothing, a lower one waits")
{
    PicturePace pace;

    for (const uint32_t limit : {143u, 144u, 200u, 1000u})
    {
        CAPTURE(limit);
        pace.set(limit, 143981);
        CHECK(pace.periodNs() == 0);
        CHECK(pace.refreshesEach() == 1);
    }

    // The limit under the display's rate that a variable one is given: by the time alone.
    pace.set(141, 143981);
    CHECK(pace.periodNs() == 1000000000u / 141u);
    CHECK(pace.refreshesEach() == 2);

    // A swap that waits for nothing: every limit is waited for.
    pace.set(144, 0);
    CHECK(pace.periodNs() == 1000000000u / 144u);
    CHECK(pace.refreshesEach() == 1);
}

TEST_CASE("picture pace: a whole share of the display's rate is that share exactly")
{
    PicturePace pace;

    pace.set(72, 143981);
    CHECK(pace.refreshesEach() == 2);
    CHECK(pace.periodNs() == 2000000000000u / 143981u);
    pace.set(48, 143981);
    CHECK(pace.refreshesEach() == 3);
    pace.set(30, 59940);
    CHECK(pace.refreshesEach() == 2);
    CHECK(pace.periodNs() == 2000000000000u / 59940u);

    // Not a share: by the time, each picture shown for one refresh or two.
    pace.set(100, 143981);
    CHECK(pace.refreshesEach() == 2);
    CHECK(pace.periodNs() == 10000000u);
}

TEST_CASE("picture pace: an even grid, a late picture not carried on, a stop not made up for")
{
    PicturePace pace;

    pace.set(100, 0); // 10 ms

    constexpr uint64_t kMs = 1000000;

    CHECK(pace.next(1000 * kMs) == 1000 * kMs);
    CHECK(pace.next(1003 * kMs) == 1010 * kMs);
    CHECK(pace.next(1012 * kMs) == 1020 * kMs);

    // The picture before took 14 ms: this one at once, the next on the grid again.
    CHECK(pace.next(1034 * kMs) == 1034 * kMs);
    CHECK(pace.next(1036 * kMs) == 1040 * kMs);

    // Stopped for a second (the window dragged): on from here, no row of pictures at once.
    CHECK(pace.next(2045 * kMs) == 2045 * kMs);
    CHECK(pace.next(2046 * kMs) == 2055 * kMs);

    // Another display or another limit begins a grid of its own.
    pace.set(50, 0);
    CHECK(pace.next(2050 * kMs) == 2050 * kMs);
    CHECK(pace.next(2051 * kMs) == 2070 * kMs);
}
