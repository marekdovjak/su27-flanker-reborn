#include "app/NetGame.h"

#include "platform/Platform.h"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <span>

namespace reborn::app
{

namespace
{
constexpr uint32_t kWaitMs = 30000; // for the host's next word: its mission, its objects
constexpr uint32_t kLookEveryMs = 5;

uint32_t now()
{
    return static_cast<uint32_t>(platform::milliseconds());
}

std::string text(const std::array<uint8_t, 4>& ip)
{
    return std::to_string(ip[0]) + "." + std::to_string(ip[1]) + "." + std::to_string(ip[2]) + "." +
           std::to_string(ip[3]);
}

void log(const std::string& line)
{
    platform::log(line.c_str());
}

// "<name or number>[:<port>]"; false for a port that is none, or a name nobody has.
bool addressOf(const std::string& given, net::Address& address)
{
    std::string name = given;
    address.port = net::kPort;
    if (const size_t colon = given.rfind(':'); colon != std::string::npos)
    {
        name = given.substr(0, colon);
        const char* const end = given.data() + given.size();
        const auto [at, result] = std::from_chars(given.data() + colon + 1, end, address.port);
        if (result != std::errc{} || at != end || address.port == 0)
        {
            return false;
        }
    }
    return platform::lookUpAddress(name.c_str(), address.ip);
}
} // namespace

void NetGame::Socket::send(const net::Address& to, std::span<const uint8_t> bytes)
{
    socket.send({to.ip, to.port}, bytes);
}

size_t NetGame::Socket::receive(net::Address& from, std::span<uint8_t> into)
{
    platform::NetAddress address;
    const size_t size = socket.receive(address, into);
    from = {address.ip, address.port};
    return size;
}

bool NetGame::Socket::isOwn(const net::Address& address) const
{
    if (address.port != socket.address().port)
    {
        return false;
    }
    if (socket.address().ip != std::array<uint8_t, 4>{})
    {
        return address.ip == socket.address().ip;
    }
    for (size_t i = 0; i < ownCount; ++i)
    {
        if (address.ip == own[i])
        {
            return true;
        }
    }
    return false;
}

NetGame::~NetGame()
{
    close();
}

bool NetGame::isOwnAddress(const std::array<uint8_t, 4>& ip) const
{
    const auto own = std::span(socket_.own).first(socket_.ownCount);
    return ip[0] == 127 || std::find(own.begin(), own.end(), ip) != own.end();
}

bool NetGame::open(const Options& options, std::vector<uint8_t> ownMission)
{
    joins_ = !options.join.empty();
    platform::NetAddress at;
    at.port = net::kPort;
    if (!options.netAddress.empty() && !platform::lookUpAddress(options.netAddress.c_str(), at.ip))
    {
        log("--net-address: no such address: " + options.netAddress);
        return false;
    }
    net::Address host;
    if (joins_ && !addressOf(options.join, host))
    {
        log("--join: no such computer: " + options.join);
        return false;
    }
    socket_.ownCount = platform::ownAddresses(socket_.own);
    if (joins_ && host.port == at.port && (at.ip == host.ip || (at.ip == net::Address{}.ip && isOwnAddress(host.ip))))
    {
        at.port = 0; // the host on this very computer needs the game's port, and may open it only later
    }
    if (!socket_.socket.open(at))
    {
        // The game's port taken (another game on this computer): one who joins may use any, the host is looked for
        // at this one.
        const std::string reason = socket_.socket.error();
        at.port = 0;
        if (!joins_ || !socket_.socket.open(at))
        {
            log("The network game's port " + std::to_string(net::kPort) + " cannot be opened: " + reason);
            return false;
        }
    }
    if (!joins_)
    {
        session_ = std::make_unique<net::Session>();
        session_->host(socket_, now());
        std::string addresses;
        for (size_t i = 0; i < socket_.ownCount && options.netAddress.empty(); ++i)
        {
            if (socket_.own[i][0] != 127)
            {
                addresses += (addresses.empty() ? "" : ", ") + text(socket_.own[i]);
            }
        }
        log("A network game: this computer is the host, the others join it at " +
            (options.netAddress.empty() ? (addresses.empty() ? "no address: no network" : addresses)
                                        : options.netAddress));
        return true;
    }

    const data::Mission* own = nullptr;
    ownFile_ = std::move(ownMission);
    if (!ownFile_.empty())
    {
        if (ownMission_.open(ownFile_, data::MissionStart::Fly) != data::MissionError::None)
        {
            log(options.mission + ": not a mission");
            return false;
        }
        own = &ownMission_;
    }
    session_ = std::make_unique<net::Session>();
    session_->join(socket_, host, own, now());
    log("A network game: joining the host at " + text(host.ip) + ":" + std::to_string(host.port));
    return true;
}

void NetGame::play(int32_t player)
{
    session_ = std::make_unique<net::Session>();
    session_->play(player);
    log(std::string("A recorded network game, of ") +
        (player == 0 ? "the host" : "player " + std::to_string(player) + ", who joined it"));
}

bool NetGame::waitFor(net::Session::Stage stage, const char* what, GoOn goOn)
{
    const uint32_t from = now();
    while (session_->stage() != stage)
    {
        if (session_->stage() == net::Session::Stage::Ended)
        {
            log(session_->end() == net::Session::End::NoPlace
                    ? "The host's mission has no flight for another player (or, with the original as the host, give "
                      "your own file of its mission too)"
                    : "The host has ended the game");
            return false;
        }
        if (goOn != nullptr && !goOn())
        {
            log("The network game was given up while the host was waited for");
            givenUp_ = true;
            return false;
        }
        if (now() - from > kWaitMs)
        {
            log(std::string("The host did not send ") + what + " in " + std::to_string(kWaitMs / 1000) + " s");
            return false;
        }
        session_->poll(now());
        platform::sleep(kLookEveryMs);
    }
    return true;
}

bool NetGame::waitForMission(GoOn goOn)
{
    return waitFor(net::Session::Stage::MissionReady, "its mission", goOn);
}

bool NetGame::waitForFlight(GoOn goOn)
{
    return waitFor(net::Session::Stage::Flying, "its objects", goOn);
}

std::string NetGame::close()
{
    if (session_ == nullptr || session_->stage() == net::Session::Stage::Closed)
    {
        return {};
    }
    std::string over;
    if (session_->end() == net::Session::End::HostLeft)
    {
        over = "The other player has quit the mission.";
    }
    else if (session_->end() == net::Session::End::HostLost)
    {
        over = "The host is not heard any more: the network game is over";
    }
    if (!over.empty())
    {
        log(over);
    }
    // The session stays: the flight's end still reads the mission it keeps.
    session_->leave();
    socket_.socket.close();
    return over;
}

} // namespace reborn::app
