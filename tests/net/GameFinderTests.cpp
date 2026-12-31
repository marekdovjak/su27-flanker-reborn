// The search for games of the menu's page (src/app/GameFinder.h, .claude/docs/network.md "Finding a game") while this
// computer's network becomes another: its own addresses are the loopback's here, no datagram leaves the computer.
#include "app/GameFinder.h"
#include "platform/Platform.h"

#include <doctest/doctest.h>

#include <array>
#include <chrono>
#include <memory>
#include <thread>
#include <vector>

using namespace reborn;

namespace
{
constexpr uint64_t kSecond = 1000000; // us
} // namespace

TEST_CASE("the search for games follows the computer to another network")
{
    // One who hears what is asked on the second network alone. A Mac has no such address of its own.
    platform::UdpSocket heard;

    if (!heard.open({{127, 0, 9, 7}, net::kPort}))
    {
        MESSAGE("Not tried: ", heard.error());
        return;
    }

    struct Clock
    {
        ~Clock()
        {
            platform::holdClock(0);
        }
    } clock;

    uint64_t now = 100 * kSecond;

    platform::holdClock(now);

    std::vector<menu::MissionEntry> entries(1);
    std::vector<uint16_t> shown(1);
    menu::MissionList list(entries, shown);
    const auto menu = std::make_unique<menu::Menu>(list, menu::MenuFacts{});
    app::Options options;
    app::GameFinder finder;

    options.netAddress = "127.0.8.1";

    // Whether anybody asked on the second network within some looks.
    const auto asked = [&]()
    {
        std::array<uint8_t, 512> room{};
        platform::NetAddress from;

        for (int i = 0; i < 100; ++i)
        {
            finder.look(true, true, options, "", *menu);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));

            if (heard.receive(from, room) != 0)
            {
                CHECK(from.ip == std::array<uint8_t, 4>{127, 0, 9, 1});
                return true;
            }
        }

        return false;
    };

    CHECK(finder.look(true, true, options, "", *menu));
    CHECK(finder.takeNewAddresses()); // the page's own line is told with the search
    CHECK_FALSE(finder.takeNewAddresses());
    CHECK_FALSE(asked());

    // Another Wi-Fi: found out within a quarter of a minute.
    options.netAddress = "127.0.9.1";
    now += 16 * kSecond;
    platform::holdClock(now);
    CHECK(asked());
    CHECK(finder.takeNewAddresses());
    CHECK_FALSE(finder.takeNewAddresses());

    // The same network: the search goes on as it is.
    now += 16 * kSecond;
    platform::holdClock(now);
    finder.look(true, true, options, "", *menu);
    CHECK_FALSE(finder.takeNewAddresses());

    // The window comes back, the device may have slept: the socket is made anew.
    finder.look(true, false, options, "", *menu);
    finder.look(true, true, options, "", *menu);
    CHECK(finder.takeNewAddresses());
    CHECK(asked());

    // The page is left, and opened again.
    CHECK_FALSE(finder.look(false, true, options, "", *menu));
    CHECK_FALSE(finder.takeNewAddresses());
    CHECK(finder.look(true, true, options, "", *menu));
    CHECK(finder.takeNewAddresses());
    finder.stop();
}
