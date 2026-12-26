// The games hosted on this computer's networks, for the menu's page (.claude/docs/network.md "Finding a game"): the
// search with a socket of its own, open only while the page is shown.
#pragma once

#include "app/CommandLine.h"
#include "app/NetSocket.h"
#include "menu/Menu.h"
#include "net/GameSearch.h"

#include <string_view>

namespace reborn::app
{

class GameFinder
{
public:
    // Each turn of the menu's loop: looks while `wanted`, else the socket is closed. The host joined last is asked
    // first, also on another network. What was found is given to the menu; true when the page is another.
    bool look(bool wanted, const Options& options, std::string_view lastHost, menu::Menu& menu);
    void stop();

private:
    bool start(const Options& options, std::string_view lastHost);
    static void give(menu::Menu& menu, std::span<const net::GameSearch::Found> games, bool looks);

    NetSocket socket_;
    net::GameSearch search_;
    bool failed_ = false; // said in the log once; tried again when the page is opened again
};

// A number no other computer is likely to have: a game's, a question's; never 0.
uint32_t numberByChance();

} // namespace reborn::app
