#include "data/GameText.h"

#include <array>

namespace reborn::data
{

namespace
{
// The code page's bytes 0x80..0x9F; the five it has no letter for a question mark. From 0xA0 on a byte is its code.
constexpr std::array<uint16_t, 32> kHighLetters = {
    0x20AC, '?',    0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
    0x2039, 0x0152, '?',    0x017D, '?',    '?',    0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
    0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, '?',    0x017E, 0x0178,
};

bool isBlank(char c)
{
    return static_cast<unsigned char>(c) <= ' ';
}
} // namespace

size_t gameTextToUtf8(std::string_view text, GameTextLines lines, std::span<char> out)
{
    if (lines == GameTextLines::One)
    {
        while (!text.empty() && isBlank(text.front()))
        {
            text.remove_prefix(1);
        }
        while (!text.empty() && isBlank(text.back()))
        {
            text.remove_suffix(1);
        }
    }
    size_t length = 0;
    for (size_t i = 0; i < text.size(); ++i)
    {
        const uint8_t byte = static_cast<uint8_t>(text[i]);
        uint32_t letter = byte;
        if (byte >= 0x80 && byte < 0xA0)
        {
            letter = kHighLetters[byte - 0x80u];
        }
        else if (byte < ' ')
        {
            letter = ' ';
            if (lines == GameTextLines::Many)
            {
                if (byte == '\r' && i + 1 < text.size() && text[i + 1] == '\n')
                {
                    continue; // the line feed after it ends the line
                }
                letter = byte == '\r' || byte == '\n' ? '\n' : byte == '\t' ? '\t' : ' ';
            }
        }
        std::array<char, 3> bytes{};
        size_t count = 0;
        if (letter < 0x80)
        {
            bytes[count++] = static_cast<char>(letter);
        }
        else if (letter < 0x800)
        {
            bytes[count++] = static_cast<char>(0xC0 | (letter >> 6));
            bytes[count++] = static_cast<char>(0x80 | (letter & 0x3F));
        }
        else
        {
            bytes[count++] = static_cast<char>(0xE0 | (letter >> 12));
            bytes[count++] = static_cast<char>(0x80 | ((letter >> 6) & 0x3F));
            bytes[count++] = static_cast<char>(0x80 | (letter & 0x3F));
        }
        if (count > out.size() - length)
        {
            break;
        }
        for (size_t b = 0; b < count; ++b)
        {
            out[length++] = bytes[b];
        }
    }
    return length;
}

} // namespace reborn::data
