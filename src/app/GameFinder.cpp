#include "app/GameFinder.h"

#include "platform/Platform.h"

#if defined(__linux__) && !defined(__ANDROID__)
#include <sys/random.h>
#else
#include <random>
#endif

#include <string>

namespace reborn::app
{

uint32_t numberByChance()
{
#if defined(__linux__) && !defined(__ANDROID__)
    // Not by random_device: GCC's asks for a newer system than all the rest of the program (build.md "Building for
    // Linux").
    uint32_t chance = 0;

    if (getrandom(&chance, sizeof chance, GRND_NONBLOCK) != static_cast<ssize_t>(sizeof chance))
    {
        chance = 0; // the time alone
    }

    const uint32_t drawn = chance;
#else
    std::random_device chance;
    const uint32_t drawn = static_cast<uint32_t>(chance());
#endif

    const uint32_t number = drawn ^ static_cast<uint32_t>(platform::microseconds());

    return number != 0 ? number : 1u;
}

bool GameFinder::start(const Options& options, std::string_view lastHost)
{
    platform::NetAddress at; // any port: the game's own is the host's

    socket_.ownCount = addressesNow(options, at, socket_.own);
    addressesAt_ = platform::milliseconds();
    begun_ = true;

    if (!socket_.socket.open(at))
    {
        platform::log(("Games on the network are not looked for: " + std::string(socket_.socket.error())).c_str());
        return false;
    }

    net::Address also;
    const std::string host(lastHost.substr(0, lastHost.find(':')));

    if (menu::isNetworkAddress(host) && platform::lookUpAddress(host.c_str(), also.ip))
    {
        also.port = net::kPort;
    }

    search_.begin(socket_, std::span(socket_.own).first(socket_.ownCount), also, numberByChance(),
                  static_cast<uint32_t>(platform::milliseconds()));

    return true;
}

void GameFinder::stop()
{
    search_.end();
    socket_.socket.close();
}

bool GameFinder::takeNewAddresses()
{
    const bool begun = begun_;

    begun_ = false;

    return begun;
}

bool GameFinder::look(bool wanted, bool seen, const Options& options, std::string_view lastHost, menu::Menu& menu)
{
    // A device that slept has a dead socket; one carried elsewhere has other addresses.
    bool again = seen && !seen_;

    seen_ = seen;

    if (!wanted)
    {
        failed_ = false;

        if (search_.looks())
        {
            stop();
            give(menu, {}, false);
        }

        return false;
    }

    const uint64_t time = platform::milliseconds();

    if (time - addressesAt_ >= kAddressesEvery)
    {
        addressesAt_ = time;
        again = again || addressesMoved(options, socket_);
    }

    if (again)
    {
        stop();
        failed_ = false;
    }

    if (!search_.looks())
    {
        if (failed_)
        {
            return false;
        }

        failed_ = !start(options, lastHost);
        give(menu, {}, !failed_);

        return true;
    }

    if (!search_.look(static_cast<uint32_t>(platform::milliseconds())))
    {
        return false;
    }

    give(menu, search_.games(), true);

    return true;
}

void GameFinder::give(menu::Menu& menu, std::span<const net::GameSearch::Found> games, bool looks)
{
    std::array<menu::NetworkGame, menu::Menu::kMaxGames> shown;
    size_t count = 0;

    for (const net::GameSearch::Found& found : games)
    {
        if (count == shown.size())
        {
            break;
        }

        menu::NetworkGame& game = shown[count++];

        for (size_t i = 0; i < found.at.ip.size(); ++i)
        {
            game.address.add(i == 0 ? "" : ".").number(found.at.ip[i]);
        }

        game.title.add(found.game.title.view());
        game.callsign.add(found.game.callsign.view());
        game.version.add(found.game.version.view());
        game.players = found.game.players;
        game.full = found.game.players >= found.game.places;
        game.against = found.game.against;
    }

    menu.setGames(std::span(shown).first(count), looks);
}

} // namespace reborn::app
