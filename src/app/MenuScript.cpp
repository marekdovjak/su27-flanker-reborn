#include "app/MenuScript.h"

#include "app/Files.h"
#include "platform/Platform.h"

#include <array>
#include <cstdint>
#include <sstream>
#include <string_view>
#include <utility>

namespace reborn::app
{

bool readMenuScript(const std::string& path, std::vector<MenuScriptLine>& lines)
{
    using What = MenuScriptLine::What;
    constexpr std::array<std::pair<std::string_view, What>, 13> kWords{{{"wait", What::Wait},
                                                                        {"tap", What::Tap},
                                                                        {"finger", What::Finger},
                                                                        {"key", What::Key},
                                                                        {"type", What::Type},
                                                                        {"expect", What::Expect},
                                                                        {"lacks", What::Lacks},
                                                                        {"shot", What::Shot},
                                                                        {"trace", What::Trace},
                                                                        {"pause", What::Pause},
                                                                        {"remove", What::Remove},
                                                                        {"folder", What::Folder},
                                                                        {"quit", What::Quit}}};
    std::vector<uint8_t> bytes;
    std::string error;
    if (!readWholeFile(path, bytes, error))
    {
        platform::log(error.c_str());
        return false;
    }
    std::istringstream file(std::string(bytes.begin(), bytes.end()));
    std::string row;
    for (int number = 1; std::getline(file, row); ++number)
    {
        if (!row.empty() && row.back() == '\r')
        {
            row.pop_back();
        }
        if (row.empty() || row.front() == '#')
        {
            continue;
        }
        const size_t space = row.find(' ');
        const std::string_view word = std::string_view(row).substr(0, space);
        MenuScriptLine line;
        line.number = number;
        line.text = space == std::string::npos ? "" : row.substr(space + 1);
        bool known = false;
        for (const auto& [name, what] : kWords)
        {
            if (name == word)
            {
                line.what = what;
                known = true;
            }
        }
        if (line.what == What::Shot)
        {
            // shot <width> <height> <scale> <mouse|touch> <file>
            std::istringstream rest(line.text);
            std::string by;
            known = static_cast<bool>(rest >> line.width >> line.height >> line.scale >> by >> std::ws) &&
                    line.width > 0 && line.height > 0 && line.scale > 0.0f && (by == "mouse" || by == "touch");
            line.touch = by == "touch";
            std::getline(rest, line.text);
        }
        else if (line.what == What::Pause)
        {
            known = static_cast<bool>(std::istringstream(line.text) >> line.width);
        }
        if (!known)
        {
            platform::log((path + ": line " + std::to_string(number) + ": \"" + row + "\" is not understood").c_str());
            return false;
        }
        lines.push_back(std::move(line));
    }
    return true;
}

} // namespace reborn::app
