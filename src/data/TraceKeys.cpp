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

constexpr char kHexDigits[] = "0123456789abcdef";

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

} // namespace reborn::data
