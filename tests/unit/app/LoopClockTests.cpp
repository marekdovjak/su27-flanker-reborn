// The clock of a flight's window that stands while the flight waits for a page (src/app/LoopClock.h).
#include "app/LoopClock.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>

using reborn::app::LoopClock;

namespace
{
uint64_t wallNow = 0;

uint64_t wall()
{
    return wallNow;
}
} // namespace

TEST_CASE("loop clock: the wall clock goes on from where it stood, the picture's own time never stops")
{
    wallNow = 5000;

    LoopClock clock(&wall, 0, -1);

    CHECK(clock.startUs() == 5000);
    wallNow = 9000;
    CHECK(clock.us() == 9000);
    CHECK(clock.pictureUs() == 9000);
    clock.refreshed();
    CHECK(clock.us() == 9000);

    for (uint64_t time = 1; time <= 2; ++time) // a second time as the first
    {
        const uint64_t at = clock.us();
        const uint64_t picture = clock.pictureUs();

        clock.stand();
        CHECK(clock.stands());
        wallNow += 700;
        CHECK(clock.us() == at);
        CHECK(clock.pictureUs() == picture + 700);
        clock.goOn();
        CHECK_FALSE(clock.stands());
        CHECK(clock.us() == at);
        wallNow += 30;
        CHECK(clock.us() == at + 30);
        CHECK(clock.pictureUs() == picture + 730);
    }

    clock.goOn(); // without having stood
    CHECK(clock.us() == wallNow - 1400);
}

TEST_CASE("loop clock: the display clock's refreshes are the same ones whether it stood between them or not")
{
    for (const int64_t chance : {int64_t{-1}, int64_t{7}})
    {
        CAPTURE(chance);

        LoopClock plain(&wall, 144, chance);
        LoopClock stood(&wall, 144, chance);

        CHECK(plain.startUs() == stood.startUs());

        for (int refresh = 0; refresh < 50; ++refresh)
        {
            if (refresh % 9 == 4)
            {
                const uint64_t at = stood.us();
                const uint64_t picture = stood.pictureUs();

                stood.stand();
                stood.refreshed();
                stood.refreshed();
                CHECK(stood.us() == at);
                CHECK(stood.pictureUs() == picture + 2 * (1000000 / 144));
                stood.goOn();
            }

            CHECK(stood.us() == plain.us());
            stood.refreshed();
            plain.refreshed();
        }

        CHECK(plain.us() == plain.pictureUs());
        CHECK((chance >= 0 || plain.us() == plain.startUs() + 50 * 1000000 / 144));
    }
}
