// Missions and recordings given to other devices of the home network and taken from them (.claude/docs/sharing.md):
// the course (net/Sharing.h) with a socket of its own, the menu's page and its question fed with how it goes, and what
// was said yes to written among the player's files. Open while the menu is shown, never in a flight or in the editor.
#pragma once

#include "app/CommandLine.h"
#include "app/NetSocket.h"
#include "menu/Menu.h"
#include "net/Sharing.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reborn::app
{

class FileSharing
{
public:
    FileSharing() = default;

    ~FileSharing()
    {
        close();
    }

    FileSharing(const FileSharing&) = delete;
    FileSharing& operator=(const FileSharing&) = delete;

    // How the program stands in this turn of the menu's loop.
    struct Turn
    {
        bool menu = true;    // the menu's pages are shown, not the editor
        bool listens = true; // others may find this device
        bool seen = true;    // the window is
        std::string_view callsign;
        const std::string& playerFolder;
    };

    // True when something of the page or the question is another.
    bool look(const Turn& turn, const Options& options, menu::Menu& menu);
    // Before a flight: the others are told, the question is away.
    void stop(menu::Menu& menu);

    // The bytes of the file whose page was opened.
    void hold(std::vector<uint8_t> bytes);
    // What the page or the question asks for.
    void take(menu::ShareAsk ask, menu::Menu& menu);
    // Since the last call a file was kept: the list has to be made anew.
    bool takeKept();

private:
    bool open(const Options& options, bool listens);
    void close();
    void send(const menu::Menu& menu);
    void giveDevices(menu::Menu& menu) const;
    void giveStep(menu::Menu& menu) const;
    bool question(const Turn& turn, menu::Menu& menu);

    NetSocket socket_;
    net::Sharing sharing_;
    uint32_t device_ = 0;      // this program's number by chance
    bool failed_ = false;      // said in the log once; tried again when the page is opened
    bool page_ = false;        // SHARE was shown in the last turn
    bool seen_ = true;         // the window was
    bool again_ = false;       // the socket is to be opened anew once nothing goes on
    uint64_t addressesAt_ = 0; // when the device's addresses were asked for last
    bool gives_ = false;       // the page's file was offered: how it goes is the page's
    std::vector<uint8_t> bytes_;
    net::Sharing::Getting shown_ = net::Sharing::Getting::Nothing; // of the question
    uint32_t percent_ = 0;
    std::vector<uint8_t> room_;
    bool kept_ = false;
};

} // namespace reborn::app
