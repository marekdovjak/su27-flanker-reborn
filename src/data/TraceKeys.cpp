#include "data/TraceKeys.h"

namespace reborn::data
{

namespace
{
struct KeyName
{
    uint8_t code;
    std::string_view name;
};

constexpr std::array<KeyName, 96> kKeyNames{{
    {0x01, "escape"},     {0x02, "1"},           {0x03, "2"},
    {0x04, "3"},          {0x05, "4"},           {0x06, "5"},
    {0x07, "6"},          {0x08, "7"},           {0x09, "8"},
    {0x0A, "9"},          {0x0B, "0"},           {0x0C, "minus"},
    {0x0D, "equals"},     {0x0E, "backspace"},   {0x0F, "tab"},
    {0x10, "q"},          {0x11, "w"},           {0x12, "e"},
    {0x13, "r"},          {0x14, "t"},           {0x15, "y"},
    {0x16, "u"},          {0x17, "i"},           {0x18, "o"},
    {0x19, "p"},          {0x1A, "leftbracket"}, {0x1B, "rightbracket"},
    {0x1C, "enter"},      {0x1D, "ctrl"},        {0x1E, "a"},
    {0x1F, "s"},          {0x20, "d"},           {0x21, "f"},
    {0x22, "g"},          {0x23, "h"},           {0x24, "j"},
    {0x25, "k"},          {0x26, "l"},           {0x27, "semicolon"},
    {0x28, "apostrophe"}, {0x29, "grave"},       {0x2A, "leftshift"},
    {0x2B, "backslash"},  {0x2C, "z"},           {0x2D, "x"},
    {0x2E, "c"},          {0x2F, "v"},           {0x30, "b"},
    {0x31, "n"},          {0x32, "m"},           {0x33, "comma"},
    {0x34, "period"},     {0x35, "slash"},       {0x36, "rightshift"},
    {0x37, "numstar"},    {0x38, "alt"},         {0x39, "space"},
    {0x3A, "capslock"},   {0x3B, "f1"},          {0x3C, "f2"},
    {0x3D, "f3"},         {0x3E, "f4"},          {0x3F, "f5"},
    {0x40, "f6"},         {0x41, "f7"},          {0x42, "f8"},
    {0x43, "f9"},         {0x44, "f10"},         {0x45, "numlock"},
    {0x46, "scrolllock"}, {0x47, "num7"},        {0x48, "num8"},
    {0x49, "num9"},       {0x4A, "numminus"},    {0x4B, "num4"},
    {0x4C, "num5"},       {0x4D, "num6"},        {0x4E, "numplus"},
    {0x4F, "num1"},       {0x50, "num2"},        {0x51, "num3"},
    {0x52, "num0"},       {0x53, "numperiod"},   {0x57, "f11"},
    {0x58, "f12"},        {0x67, "home"},        {0x68, "up"},
    {0x69, "pageup"},     {0x6B, "left"},        {0x6D, "right"},
    {0x6F, "end"},        {0x70, "down"},        {0x71, "pagedown"},
    {0x72, "insert"},     {0x73, "delete"},      {0x74, "numslash"},
}};

// The key script's names that are not the trace's: the names of the keys the recorder's script takes, as the code it
// puts into the key queue (the scan code, an extended key's + 0x20: so its numpad / is 0x55, not the window's 0x74).
constexpr std::array<KeyName, 46> kScriptNames{{
    {0x02, "d1"},       {0x03, "d2"},           {0x04, "d3"},          {0x05, "d4"},
    {0x06, "d5"},       {0x07, "d6"},           {0x08, "d7"},          {0x09, "d8"},
    {0x0A, "d9"},       {0x0B, "d0"},           {0x0C, "oemminus"},    {0x0D, "oemplus"},
    {0x0E, "back"},     {0x1A, "oemopenbrackets"}, {0x1B, "oem6"},     {0x1B, "oemclosebrackets"},
    {0x1C, "return"},   {0x1D, "controlkey"},   {0x1D, "lcontrolkey"}, {0x27, "oem1"},
    {0x27, "oemsemicolon"}, {0x28, "oem7"},     {0x28, "oemquotes"},   {0x29, "oem3"},
    {0x29, "oemtilde"}, {0x2A, "shiftkey"},     {0x2A, "lshiftkey"},   {0x2B, "oem5"},
    {0x2B, "oembackslash"}, {0x33, "oemcomma"}, {0x34, "oemperiod"},   {0x35, "oem2"},
    {0x35, "oemquestion"}, {0x36, "rshiftkey"}, {0x37, "multiply"},    {0x38, "menu"},
    {0x38, "lmenu"},    {0x3A, "capital"},      {0x4A, "subtract"},    {0x4E, "add"},
    {0x53, "decimal"},  {0x55, "divide"},       {0x69, "prior"},       {0x71, "next"},
    {0x45, "pause"},    {0x46, "scroll"},
}};

constexpr char kHexDigits[] = "0123456789abcdef";

char lower(char c)
{
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

bool sameIgnoringCase(std::string_view a, std::string_view b)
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

// A whole decimal number of the script.
std::optional<uint32_t> scriptNumber(std::string_view text)
{
    if (text.empty() || text.size() > 9)
    {
        return std::nullopt;
    }
    uint32_t value = 0;
    for (const char c : text)
    {
        if (c < '0' || c > '9')
        {
            return std::nullopt;
        }
        value = value * 10 + static_cast<uint32_t>(c - '0');
    }
    return value;
}

std::optional<uint8_t> scriptKeyCode(std::string_view name)
{
    for (const KeyName& key : kKeyNames)
    {
        if (sameIgnoringCase(key.name, name))
        {
            return key.code;
        }
    }
    for (const KeyName& key : kScriptNames)
    {
        if (sameIgnoringCase(key.name, name))
        {
            return key.code;
        }
    }
    if (name.size() == 7 && sameIgnoringCase(name.substr(0, 6), "numpad") && name[6] >= '0' && name[6] <= '9')
    {
        constexpr std::array<uint8_t, 10> kNumpad{0x52, 0x4F, 0x50, 0x51, 0x4B, 0x4C, 0x4D, 0x47, 0x48, 0x49};
        return kNumpad[static_cast<size_t>(name[6] - '0')];
    }
    if (name.size() > 2 && name.size() <= 4 && name[0] == '0' && lower(name[1]) == 'x')
    {
        uint32_t value = 0;
        for (const char c : name.substr(2))
        {
            const char l = lower(c);
            const bool digit = l >= '0' && l <= '9';
            if (!digit && (l < 'a' || l > 'f'))
            {
                return std::nullopt;
            }
            value = value * 16 + static_cast<uint32_t>(digit ? l - '0' : l - 'a' + 10);
        }
        if (value != 0 && value < 0x80)
        {
            return static_cast<uint8_t>(value);
        }
    }
    return std::nullopt;
}

std::optional<uint8_t> hexDigit(char c)
{
    if (c >= '0' && c <= '9')
    {
        return static_cast<uint8_t>(c - '0');
    }
    if (c >= 'a' && c <= 'f')
    {
        return static_cast<uint8_t>(c - 'a' + 10);
    }
    if (c >= 'A' && c <= 'F')
    {
        return static_cast<uint8_t>(c - 'A' + 10);
    }
    return std::nullopt;
}
} // namespace

std::string_view traceKeyName(uint8_t code, std::array<char, 4>& scratch)
{
    for (const KeyName& key : kKeyNames)
    {
        if (key.code == code)
        {
            return key.name;
        }
    }
    scratch = {'0', 'x', kHexDigits[code >> 4], kHexDigits[code & 0xF]};
    return std::string_view(scratch.data(), scratch.size());
}

std::optional<uint8_t> traceKeyCode(std::string_view name)
{
    if (name.empty())
    {
        return std::nullopt;
    }
    for (const KeyName& key : kKeyNames)
    {
        if (key.name == name)
        {
            return key.code;
        }
    }
    if (name.size() == 4 && name[0] == '0' && name[1] == 'x')
    {
        const std::optional<uint8_t> high = hexDigit(name[2]);
        const std::optional<uint8_t> low = hexDigit(name[3]);
        if (high && low && *high < 8)
        {
            return static_cast<uint8_t>((*high << 4) | *low);
        }
    }
    return std::nullopt;
}

std::optional<size_t> parseKeyScript(std::string_view script, std::span<ScriptedKey> out, size_t& badAt)
{
    size_t count = 0;
    size_t at = 0;
    while (at <= script.size())
    {
        size_t end = script.find(',', at);
        if (end == std::string_view::npos)
        {
            end = script.size();
        }
        const std::string_view entry = script.substr(at, end - at);
        if (!entry.empty())
        {
            badAt = at;
            const size_t sign = entry.find('@');
            if (sign == std::string_view::npos)
            {
                return std::nullopt;
            }
            const size_t plus = entry.find('+', sign);
            const std::optional<uint8_t> code = scriptKeyCode(entry.substr(0, sign));
            const std::optional<uint32_t> step = scriptNumber(entry.substr(sign + 1, plus == std::string_view::npos
                                                                                     ? std::string_view::npos
                                                                                     : plus - sign - 1));
            const std::optional<uint32_t> held =
                plus == std::string_view::npos ? std::optional<uint32_t>(1) : scriptNumber(entry.substr(plus + 1));
            if (!code || !step || !held || count + 2 > out.size())
            {
                return std::nullopt;
            }
            // The original handles a key after the step it was given at: the CTRL step is one more.
            out[count++] = {*step + 1, *code, true};
            out[count++] = {*step + *held + 1, *code, false};
        }
        at = end + 1;
    }
    // Sorted by step, the order kept among one step's (an insertion sort: the scripts are short).
    for (size_t i = 1; i < count; ++i)
    {
        const ScriptedKey key = out[i];
        size_t j = i;
        for (; j > 0 && out[j - 1].step > key.step; --j)
        {
            out[j] = out[j - 1];
        }
        out[j] = key;
    }
    return count;
}

namespace
{
constexpr std::array<std::string_view, kJoystickInputs> kJoystickNames{"joy.x",        "joy.y",       "joy.rudder",
                                                                       "joy.throttle", "joy.buttons", "joy.linear"};
} // namespace

std::string_view traceJoystickName(JoystickInput input)
{
    return kJoystickNames[static_cast<size_t>(input)];
}

std::optional<JoystickInput> traceJoystickInput(std::string_view name)
{
    for (size_t i = 0; i < kJoystickNames.size(); ++i)
    {
        if (kJoystickNames[i] == name)
        {
            return static_cast<JoystickInput>(i);
        }
    }
    return std::nullopt;
}

int32_t joystickInputMost(JoystickInput input)
{
    return input == JoystickInput::Buttons ? 15 : input == JoystickInput::Linear ? 7 : 0x7FFF;
}

std::optional<size_t> parseJoystickScript(std::string_view script, std::span<ScriptedJoystick> out, size_t& badAt)
{
    size_t count = 0;
    size_t at = 0;
    while (at <= script.size())
    {
        size_t end = script.find(',', at);
        if (end == std::string_view::npos)
        {
            end = script.size();
        }
        const std::string_view entry = script.substr(at, end - at);
        if (!entry.empty())
        {
            badAt = at;
            const size_t equals = entry.find('=');
            const size_t sign = entry.find('@');
            if (equals == std::string_view::npos || sign == std::string_view::npos || sign < equals ||
                count == out.size())
            {
                return std::nullopt;
            }
            const std::string_view name = entry.substr(0, equals);
            std::optional<JoystickInput> input;
            for (size_t i = 0; i < kJoystickNames.size(); ++i)
            {
                if (sameIgnoringCase(kJoystickNames[i].substr(kTraceJoystickPrefix.size()), name))
                {
                    input = static_cast<JoystickInput>(i);
                }
            }
            const std::optional<uint32_t> value = scriptNumber(entry.substr(equals + 1, sign - equals - 1));
            const std::optional<uint32_t> step = scriptNumber(entry.substr(sign + 1));
            if (!input || !value || !step || *value > static_cast<uint32_t>(joystickInputMost(*input)))
            {
                return std::nullopt;
            }
            out[count++] = {*step, *input, static_cast<int32_t>(*value)};
        }
        at = end + 1;
    }
    for (size_t i = 1; i < count; ++i)
    {
        const ScriptedJoystick reading = out[i];
        size_t j = i;
        for (; j > 0 && out[j - 1].step > reading.step; --j)
        {
            out[j] = out[j - 1];
        }
        out[j] = reading;
    }
    return count;
}

} // namespace reborn::data
