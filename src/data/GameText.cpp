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

// The letter that starts at `at`, which moves past it; 0 for bytes that are no UTF-8 (one of them passed).
uint32_t nextLetter(std::string_view utf8, size_t& at)
{
    const uint8_t first = static_cast<uint8_t>(utf8[at++]);

    if (first < 0x80)
    {
        return first;
    }

    const size_t more = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : 1;

    if (first < 0xC2 || first > 0xF4 || utf8.size() - at < more)
    {
        return 0;
    }

    uint32_t letter = first & (0x3Fu >> more);

    for (size_t i = 0; i < more; ++i)
    {
        const uint8_t byte = static_cast<uint8_t>(utf8[at + i]);

        if ((byte & 0xC0) != 0x80)
        {
            return 0;
        }

        letter = letter << 6 | (byte & 0x3Fu);
    }

    at += more;

    return letter;
}

// The code page's byte of a letter from 0x80 on; 0: it has none.
uint8_t highByte(uint32_t letter)
{
    if (letter >= 0xA0 && letter <= 0xFF)
    {
        return static_cast<uint8_t>(letter);
    }

    for (size_t i = 0; i < kHighLetters.size(); ++i)
    {
        if (letter >= 0x80 && kHighLetters[i] == letter)
        {
            return static_cast<uint8_t>(0x80 + i);
        }
    }

    return 0;
}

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

size_t gameTextFromUtf8(std::string_view utf8, GameTextLines lines, std::span<char> out, size_t& lost)
{
    lost = 0;

    size_t length = 0;

    for (size_t at = 0; at < utf8.size();)
    {
        const size_t start = at;
        const uint32_t letter = nextLetter(utf8, at);
        std::array<char, 2> bytes{' ', '\n'};
        size_t count = 1;

        if (letter >= 0x80 || (letter == 0 && utf8[start] != 0))
        {
            const uint8_t byte = highByte(letter);

            bytes[0] = byte != 0 ? static_cast<char>(byte) : '?';
            lost += byte != 0 ? 0 : 1;
        }
        else if (letter >= ' ')
        {
            bytes[0] = static_cast<char>(letter);
        }
        else if (lines == GameTextLines::Many && (letter == '\n' || letter == '\r'))
        {
            at += letter == '\r' && at < utf8.size() && utf8[at] == '\n' ? 1 : 0;
            bytes[0] = '\r';
            count = 2;
        }
        else if (lines == GameTextLines::Many && letter == '\t')
        {
            bytes[0] = '\t';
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
