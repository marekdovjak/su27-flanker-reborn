// Files the system gave the program (platform.md "A file given by the system"): dropped onto the menu's window, opened
// with the program or shared to it. Each is looked at, all that came together are asked about in one question, and
// those said yes to are written among the player's own (.claude/docs/sharing.md "Received as a file").
#pragma once

#include "app/MissionFolders.h"
#include "menu/Menu.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reborn::app
{

class ReceivedFiles
{
public:
    // A turn of the menu's loop, the whole list read: what came is taken and asked about, or said why not, once no
    // message and no question is open that waits for an answer. True when the menu shows something else now.
    bool look(const MissionFolders& folders, const menu::MissionList& list, menu::Menu& menu);

    // The menu's question is about these files.
    bool asks() const
    {
        return asks_;
    }

    // The answer to it; true when a file was kept: the list has to be made anew.
    bool take(menu::ShareAsk ask, const std::string& playerFolder, menu::Menu& menu);

private:
    struct File
    {
        menu::ShareFile told;
        std::vector<uint8_t> bytes;
    };

    std::vector<File> files_; // asked about
    bool asks_ = false;
};

} // namespace reborn::app
