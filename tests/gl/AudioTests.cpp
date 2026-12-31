// The sound's stream (platform.md "Sound") on SDL's silent device, which takes samples at a device's pace: the gaps
// counted.
#include "platform/Platform.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <span>

namespace platform = reborn::platform;

namespace
{
// Waits until the device has run out of samples as often as asked, a second at most.
bool gapsBecome(const platform::AudioStream& stream, uint32_t count)
{
    for (int i = 0; i < 100 && stream.gaps() < count; ++i)
    {
        platform::sleep(10);
    }

    return stream.gaps() == count;
}
} // namespace

TEST_CASE("the sound's stream counts each time the device ran out, once")
{
    REQUIRE(platform::startAudio("dummy"));

    {
        platform::AudioStream stream;

        CHECK_FALSE(stream.put(std::array<uint8_t, 4>{})); // not open
        REQUIRE(stream.open(platform::AudioFormat::Unsigned8, 8000));

        static constexpr std::array<uint8_t, 1600> kFifthOfSecond{};

        platform::sleep(100);
        CHECK(stream.gaps() == 0); // nothing put yet: no gap

        REQUIRE(stream.put(kFifthOfSecond));
        CHECK(gapsBecome(stream, 1));
        platform::sleep(100);
        CHECK(stream.gaps() == 1); // the same silence

        REQUIRE(stream.put(kFifthOfSecond));
        CHECK(gapsBecome(stream, 2));

        REQUIRE(stream.put(kFifthOfSecond));
        stream.clear();
        platform::sleep(100);
        CHECK(stream.gaps() == 2); // dropped on purpose

        REQUIRE(stream.open(platform::AudioFormat::Unsigned8, 8000));
        CHECK(stream.gaps() == 0);
    }

    platform::stopAudio();
}
