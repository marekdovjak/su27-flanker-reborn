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
    constexpr std::array<std::pair<std::string_view, What>, 26> kWords{{{"wait", What::Wait},
                                                                        {"tap", What::Tap},
                                                                        {"finger", What::Finger},
                                                                        {"pinch", What::Pinch},
                                                                        {"key", What::Key},
                                                                        {"type", What::Type},
                                                                        {"device", What::Device},
                                                                        {"expect", What::Expect},
                                                                        {"lacks", What::Lacks},
                                                                        {"until", What::Until},
                                                                        {"shot", What::Shot},
                                                                        {"trace", What::Trace},
                                                                        {"pause", What::Pause},
                                                                        {"remove", What::Remove},
                                                                        {"live", What::Live},
                                                                        {"folder", What::Folder},
                                                                        {"write", What::Write},
                                                                        {"editor", What::Editor},
                                                                        {"system", What::System},
                                                                        {"renew", What::Renew},
                                                                        {"pocket", What::Pocket},
                                                                        {"quit", What::Quit},
                                                                        {"drop", What::Drop},
                                                                        {"open", What::Open},
                                                                        {"drop-in-flight", What::DropInFlight},
                                                                        {"open-in-flight", What::OpenInFlight}}};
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
        else if (line.what == What::Pinch)
        {
            known = static_cast<bool>(std::istringstream(line.text) >> line.scale) && line.scale > 0.0f;
        }
        else if (line.what == What::Pause)
        {
            known = static_cast<bool>(std::istringstream(line.text) >> line.width);
        }
        else if (line.what == What::Live)
        {
            // live <hh:mm>
            std::istringstream rest(line.text);
            int hour = -1;
            int minute = -1;
            char colon = 0;
            known = static_cast<bool>(rest >> hour >> colon >> minute) && colon == ':' && hour >= 0 && hour < 24 &&
                    minute >= 0 && minute < 60;
            line.width = hour * 60 + minute;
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
