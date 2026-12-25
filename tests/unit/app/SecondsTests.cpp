// The seconds of the command line and its scripts (src/app/Seconds.h).
#include "app/Seconds.h"

#include <doctest/doctest.h>

using reborn::app::secondsToMs;

TEST_CASE("seconds: whole, with a point, either side of it missing")
{
    CHECK(secondsToMs("0") == 0);
    CHECK(secondsToMs("12") == 12'000);
    CHECK(secondsToMs("43.5") == 43'500);
    CHECK(secondsToMs("0.03") == 30);
    CHECK(secondsToMs(".25") == 250);
    CHECK(secondsToMs("7.") == 7'000);
    CHECK(secondsToMs("86400") == 86'400'000);
}

TEST_CASE("seconds: rounded to the nearest millisecond by the fourth digit")
{
    CHECK(secondsToMs("1.0004") == 1'000);
    CHECK(secondsToMs("1.0005") == 1'001);
    CHECK(secondsToMs("1.00049") == 1'000);
    CHECK(secondsToMs("1.9996") == 2'000);
}

TEST_CASE("seconds: any other text is none")
{
    for (const char* text : {"", ".", "-1", "+1", " 1", "1 ", "1s", "1.2.3", "1e3", "nan", "86401", "86400.001",
                             "99999999999999999999999"})
    {
        CAPTURE(text);
        CHECK_FALSE(secondsToMs(text).has_value());
    }
}
