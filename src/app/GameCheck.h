// The check of the game folder: exactly SCE 1.5, or a clear message (.claude/docs/data.md "The game folder").
#pragma once

#include <string>
#include <vector>

namespace reborn::app
{

struct GameCheck
{
    bool found = false;
    std::vector<std::string> problems; // one line per file that is missing, unreadable or different
};

// Reads the expected files of the folder and compares their SHA-256s.
GameCheck checkGameFolder(const std::string& folder);

} // namespace reborn::app
