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
    constexpr std::array<std::pair<std::string_view, What>, 35> kWords{{{"wait", What::Wait},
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
                                                                        {"open-in-flight", What::OpenInFlight},
                                                                        {"film", What::Film},
                                                                        {"film-end", What::FilmEnd},
                                                                        {"aim", What::Aim},
                                                                        {"stroke", What::Stroke},
                                                                        {"wheel", What::Wheel},
                                                                        {"label", What::Label},
                                                                        {"note", What::Note},
                                                                        {"sweep", What::Sweep},
                                                                        {"pointer", What::Pointer}}};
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

bool elementPlace(const std::string& text, const ui::Ui& ui, float& x, float& y)
{
    std::istringstream words(text);
    std::string name;
    float across = 0.5f;
    float down = 0.5f;

    words >> name;

    if (float a = 0.0f, d = 0.0f; words >> a >> d)
    {
        across = a;
        down = d;
    }

    ui::Box box{0.0f, 0.0f, ui.width(), ui.height()};

    if (name != "@" && !ui.find(name, box))
    {
        return false;
    }

    ui.toPixels(box.x + box.w * across, box.y + box.h * down, x, y);

    return true;
}

bool filmWord(const MenuScriptLine& line, FilmHand& hand, const ui::Ui& ui, std::string& why)
{
    using What = MenuScriptLine::What;
    std::istringstream words(line.text);
    std::string name;

    const auto place = [&](float across, float down, float& x, float& y)
    {
        ui::Box box;

        if (!ui.find(name, box))
        {
            why = "nothing on the page named " + name;
            return false;
        }

        ui.toPixels(box.x + box.w * across, box.y + box.h * down, x, y);

        return true;
    };

    float x = 0.0f;
    float y = 0.0f;

    switch (line.what)
    {
    case What::Aim:
        if (!elementPlace(line.text, ui, x, y))
        {
            why = "nothing on the page named " + line.text;
            return false;
        }

        hand.rest(200);
        hand.go(x, y);

        return true;

    case What::Stroke:
    {
        float from[2]{};
        float to[2]{};
        uint32_t ms = 0;

        if (!(words >> name >> from[0] >> from[1] >> to[0] >> to[1] >> ms))
        {
            why = "stroke takes <element> <across> <down> <across> <down> <ms>";
            return false;
        }

        float toX = 0.0f;
        float toY = 0.0f;

        if (!place(from[0], from[1], x, y) || !place(to[0], to[1], toX, toY))
        {
            return false;
        }

        hand.drag(x, y, toX, toY, ms);

        return true;
    }

    case What::Wheel:
    {
        float notches = 0.0f;
        uint32_t ms = 0;

        if (!(words >> notches >> ms))
        {
            why = "wheel takes <notches> <ms>";
            return false;
        }

        hand.wheel(notches, ms);

        return true;
    }

    case What::Label:
        hand.label(line.text);
        return true;

    case What::Note:
        hand.note(line.text);
        return true;

    case What::Pointer:
        hand.shown(line.text != "off");
        return true;

    default:
        why = "no word of a film";
        return false;
    }
}

std::string keyLabel(std::string_view name)
{
    std::string label(name == "escape" ? "Esc" : name);

    if (!label.empty() && label[0] >= 'a' && label[0] <= 'z')
    {
        label[0] = static_cast<char>(label[0] - 'a' + 'A');
    }

    return label;
}

bool AxisSweep::begin(const std::string& text, uint64_t nowUs)
{
    std::istringstream words(text);
    std::string axis;
    uint32_t ms = 0;

    if (!(words >> axis >> from_ >> to_ >> ms) || axis.size() != 5 || axis.compare(0, 4, "axis") != 0 ||
        axis[4] < '1' || axis[4] > '4')
    {
        return false;
    }

    axis_ = static_cast<size_t>(axis[4] - '1');
    startUs_ = nowUs;
    us_ = uint64_t{ms} * 1000;
    on_ = true;

    return true;
}

void AxisSweep::give(data::DeviceState& device, uint64_t nowUs)
{
    if (!on_)
    {
        return;
    }

    const float part =
        us_ == 0 || nowUs >= startUs_ + us_ ? 1.0f : static_cast<float>(nowUs - startUs_) / static_cast<float>(us_);
    const float eased = part * part * (3.0f - 2.0f * part);

    device.axes[axis_] = static_cast<int16_t>((from_ + (to_ - from_) * eased) * 327.67f);
    on_ = part < 1.0f;
}

} // namespace reborn::app
