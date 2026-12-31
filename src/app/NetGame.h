// A network game of the program (--host, --join; .claude/docs/network.md "The start"): the session over the computer's
// network, its socket opened, the host found by its name or number, the wait for its mission.
#pragma once

#include "app/CommandLine.h"
#include "app/NetSocket.h"
#include "net/Session.h"

#include <array>
#include <memory>
#include <string>
#include <vector>

namespace reborn::app
{

class NetGame
{
public:
    NetGame() = default;
    ~NetGame();
    NetGame(const NetGame&) = delete;
    NetGame& operator=(const NetGame&) = delete;

    // The options' game hosted, or its host asked. `ownMission`: this player's own file of the host's mission, empty
    // without one. False with the reason logged.
    bool open(const Options& options, std::vector<uint8_t> ownMission);
    // A recorded network game to be played: its packets come from its track, no network is opened.
    void play(int32_t player);
    // The host's game told to those who look for one (net/GameSearch.h): the mission's title (UTF-8), whether the other
    // player flies for the other side, the host's callsign as the game has it.
    void tell(std::string_view title, bool against, std::string_view callsign);

    bool isOpen() const
    {
        return session_ != nullptr;
    }

    bool joins() const
    {
        return joins_;
    }

    net::Session& session()
    {
        return *session_;
    }

    // A joiner: the host's mission waited for, and, its world loaded, the host's objects. False with the reason logged.
    // `goOn` is asked meanwhile, false when the person gave up; null: nobody can.
    using GoOn = bool (*)();
    bool waitForMission(GoOn goOn = nullptr);
    bool waitForFlight(GoOn goOn = nullptr);

    bool givenUp() const
    {
        return givenUp_;
    }

    // The flight is over: why, when the host or the network ended it, logged and returned, else empty. The others are
    // told. The host's mission stays with the session as long as this lives: longer than the flight.
    std::string close();

private:
    bool isOwnAddress(const std::array<uint8_t, 4>& ip) const;
    bool waitFor(net::Session::Stage stage, const char* what, GoOn goOn);

    NetSocket socket_;
    std::unique_ptr<net::Session> session_;
    std::vector<uint8_t> ownFile_;
    data::Mission ownMission_;
    bool joins_ = false;
    bool givenUp_ = false;
};

} // namespace reborn::app
