#include "data/ProgramSettings.h"

#include <array>
#include <initializer_list>

namespace reborn::data
{

namespace
{

bool isSpace(char c)
{
    return c == ' ' || c == '\t' || c == '\r';
}

std::string_view trimmed(std::string_view text)
{
    while (!text.empty() && isSpace(text.front()))
    {
        text.remove_prefix(1);
    }
    while (!text.empty() && isSpace(text.back()))
    {
        text.remove_suffix(1);
    }
    return text;
}

char lower(char c)
{
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

bool sameWord(std::string_view a, std::string_view b)
{
    if (a.size() != b.size())
    {
        return false;
    }
    for (size_t i = 0; i < a.size(); ++i)
    {
        if (lower(a[i]) != lower(b[i]))
        {
            return false;
        }
    }
    return true;
}

bool parseNumber(std::string_view text, uint32_t& value)
{
    if (text.empty() || text.size() > 9)
    {
        return false;
    }
    value = 0;
    for (const char c : text)
    {
        if (c < '0' || c > '9')
        {
            return false;
        }
        value = value * 10 + static_cast<uint32_t>(c - '0');
    }
    return true;
}

bool parseOnOff(std::string_view text, bool& value)
{
    if (sameWord(text, "on") || sameWord(text, "yes") || sameWord(text, "true") || text == "1")
    {
        value = true;
        return true;
    }
    if (sameWord(text, "off") || sameWord(text, "no") || sameWord(text, "false") || text == "0")
    {
        value = false;
        return true;
    }
    return false;
}

struct Text
{
    std::span<char> out;
    size_t length = 0;
    bool ok = true;

    void add(std::string_view text)
    {
        if (!ok || text.size() > out.size() - length)
        {
            ok = false;
            return;
        }
        for (const char c : text)
        {
            out[length++] = c;
        }
    }
    void add(uint32_t value)
    {
        std::array<char, 10> digits{};
        size_t count = 0;
        do
        {
            digits[count++] = static_cast<char>('0' + value % 10);
            value /= 10;
        } while (value != 0);
        while (count > 0)
        {
            const char c = digits[--count];
            add(std::string_view(&c, 1));
        }
    }
};

} // namespace

std::string_view rendererSettingName(RendererSetting renderer)
{
    return renderer == RendererSetting::Modern ? "modern" : "classic";
}

std::string_view smoothSettingName(SmoothSetting smooth)
{
    switch (smooth)
    {
    case SmoothSetting::Off:
        return "off";
    case SmoothSetting::Interpolate:
        return "interpolate";
    case SmoothSetting::Predict:
        return "predict";
    }
    return "off";
}

std::string_view swapSettingName(SwapSetting swap)
{
    switch (swap)
    {
    case SwapSetting::Off:
        return "off";
    case SwapSetting::Vsync:
        return "vsync";
    case SwapSetting::Adaptive:
        return "adaptive";
    }
    return "adaptive";
}

std::string_view lookSettingName(LookSetting look)
{
    return look == LookSetting::Flat ? "flat" : "smooth";
}

bool lookSettingOf(std::string_view name, LookSetting& look)
{
    for (const LookSetting value : {LookSetting::Smooth, LookSetting::Flat})
    {
        if (sameWord(name, lookSettingName(value)))
        {
            look = value;
            return true;
        }
    }
    return false;
}

bool rendererSettingOf(std::string_view name, RendererSetting& renderer)
{
    for (const RendererSetting value : {RendererSetting::Modern, RendererSetting::Classic})
    {
        if (sameWord(name, rendererSettingName(value)))
        {
            renderer = value;
            return true;
        }
    }
    return false;
}

bool smoothSettingOf(std::string_view name, SmoothSetting& smooth)
{
    for (const SmoothSetting value : {SmoothSetting::Off, SmoothSetting::Interpolate, SmoothSetting::Predict})
    {
        if (sameWord(name, smoothSettingName(value)))
        {
            smooth = value;
            return true;
        }
    }
    return false;
}

bool swapSettingOf(std::string_view name, SwapSetting& swap)
{
    for (const SwapSetting value : {SwapSetting::Off, SwapSetting::Vsync, SwapSetting::Adaptive})
    {
        if (sameWord(name, swapSettingName(value)))
        {
            swap = value;
            return true;
        }
    }
    return false;
}

size_t readProgramSettings(std::string_view text, ProgramSettings& settings, std::span<ProgramSettingsProblem> problems)
{
    size_t count = 0;
    const auto problem = [&](uint32_t line, std::string_view reason)
    {
        if (count < problems.size())
        {
            problems[count] = {line, reason};
        }
        ++count;
    };
    uint32_t lineNumber = 0;
    while (!text.empty())
    {
        ++lineNumber;
        const size_t newline = text.find('\n');
        std::string_view line = text.substr(0, newline);
        text = newline == std::string_view::npos ? std::string_view() : text.substr(newline + 1);
        const size_t comment = line.find('#');
        if (comment != std::string_view::npos)
        {
            line = line.substr(0, comment);
        }
        line = trimmed(line);
        if (line.empty())
        {
            continue;
        }
        const size_t equals = line.find('=');
        if (equals == std::string_view::npos)
        {
            problem(lineNumber, "not a setting: name = value");
            continue;
        }
        const std::string_view name = trimmed(line.substr(0, equals));
        const std::string_view value = trimmed(line.substr(equals + 1));
        uint32_t number = 0;
        bool ok = true;
        if (sameWord(name, "renderer"))
        {
            ok = rendererSettingOf(value, settings.renderer);
            if (!ok)
            {
                problem(lineNumber, "renderer takes modern or classic");
            }
        }
        else if (sameWord(name, "fullscreen"))
        {
            ok = parseOnOff(value, settings.fullscreen);
            if (!ok)
            {
                problem(lineNumber, "fullscreen takes on or off");
            }
        }
        else if (sameWord(name, "antialiasing"))
        {
            ok = parseNumber(value, number) &&
                 (number == 0 || number == 2 || number == 4 || number == 8 || number == 16);
            if (ok)
            {
                settings.antialiasing = number;
            }
            else
            {
                problem(lineNumber, "antialiasing takes 0, 2, 4, 8 or 16 samples");
            }
        }
        else if (sameWord(name, "swap"))
        {
            ok = swapSettingOf(value, settings.swap);
            if (!ok)
            {
                problem(lineNumber, "swap takes vsync, adaptive or off");
            }
        }
        else if (sameWord(name, "ground-distance") || sameWord(name, "object-distance") || sameWord(name, "detail"))
        {
            ok = parseNumber(value, number) && number >= 1 && number <= ProgramSettings::kMaxMultiplier;
            if (ok)
            {
                (sameWord(name, "ground-distance")   ? settings.groundDistance
                 : sameWord(name, "object-distance") ? settings.objectDistance
                                                     : settings.detail) = number;
            }
            else
            {
                problem(lineNumber, "a multiplier from 1 to 64");
            }
        }
        else if (sameWord(name, "object-detail"))
        {
            if (sameWord(value, "game"))
            {
                settings.objectDetail = ProgramSettings::kObjectDetailGame;
            }
            else
            {
                ok = parseNumber(value, number) && number <= 3;
                if (ok)
                {
                    settings.objectDetail = static_cast<int32_t>(number);
                }
                else
                {
                    problem(lineNumber, "object-detail takes 0 to 3 or game");
                }
            }
        }
        else if (sameWord(name, "smooth"))
        {
            ok = smoothSettingOf(value, settings.smooth);
            if (!ok)
            {
                problem(lineNumber, "smooth takes off, interpolate or predict");
            }
        }
        else if (sameWord(name, "look"))
        {
            ok = lookSettingOf(value, settings.look);
            if (!ok)
            {
                problem(lineNumber, "look takes smooth or flat");
            }
        }
        else if (sameWord(name, "field-of-view"))
        {
            if (sameWord(value, "original"))
            {
                settings.fieldOfView = 0;
            }
            else if (parseNumber(value, number) && number >= ProgramSettings::kMinFieldOfView &&
                     number <= ProgramSettings::kMaxFieldOfView)
            {
                settings.fieldOfView = number;
            }
            else
            {
                problem(lineNumber, "field-of-view takes original or 20 to 120 degrees");
            }
        }
        else
        {
            problem(lineNumber, "an unknown setting");
        }
    }
    return count;
}

size_t writeProgramSettings(const ProgramSettings& settings, std::span<char> out)
{
    Text text{out};
    text.add("# Su-27 Flanker Reborn's settings (the command line goes above them). Lines: name = value; # a comment.\n"
             "\n"
             "# The picture at the start: modern or classic (classic flat, the original's). F12 cycles them.\n"
             "renderer = ");
    text.add(rendererSettingName(settings.renderer));
    text.add("\n\n# Borderless fullscreen at the start: on or off (Alt+Enter switches it).\nfullscreen = ");
    text.add(settings.fullscreen ? std::string_view("on") : std::string_view("off"));
    text.add("\n\n# Antialiasing: the window's samples, 0 (none), 2, 4, 8 or 16 (fewer where the driver has not so "
             "many).\nantialiasing = ");
    text.add(settings.antialiasing);
    text.add("\n\n# How a picture waits for the display: vsync, adaptive (a late picture shown at once) or off.\n"
             "swap = ");
    text.add(swapSettingName(settings.swap));
    text.add("\n\n# The modern picture's reach and detail, times the original's (1: the original's), 1 to 64.\n"
             "ground-distance = ");
    text.add(settings.groundDistance);
    text.add("\nobject-distance = ");
    text.add(settings.objectDistance);
    text.add("\ndetail = ");
    text.add(settings.detail);
    text.add("\n\n# The map cells' objects the modern picture draws by their detail level: 0 (fewest) to 3 (all), or "
             "game (the\n# game's su27.ini, as the original).\nobject-detail = ");
    if (settings.objectDetail == ProgramSettings::kObjectDetailGame)
    {
        text.add("game");
    }
    else
    {
        text.add(static_cast<uint32_t>(settings.objectDetail));
    }
    text.add("\n\n# Smooth motion between the simulation's steps in the modern picture: off, interpolate or predict.\n"
             "smooth = ");
    text.add(smoothSettingName(settings.smooth));
    text.add(
        "\n\n# The modern picture's look: smooth (the original's OpenGL driver's: gradients, shading) or flat (the\n"
        "# original's flat colours and patterns).\nlook = ");
    text.add(lookSettingName(settings.look));
    text.add(
        "\n\n# The modern picture's vertical field of view: original (about 47 degrees; a wider window shows more at "
        "the\n# sides) or 20 to 120 degrees.\nfield-of-view = ");
    if (settings.fieldOfView == 0)
    {
        text.add("original");
    }
    else
    {
        text.add(settings.fieldOfView);
    }
    text.add("\n");
    return text.ok ? text.length : 0;
}

} // namespace reborn::data
