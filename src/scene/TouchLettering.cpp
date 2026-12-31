#include "scene/TouchLettering.h"

namespace reborn::scene
{

namespace
{
// A character's strokes: pairs of digits (across 0..4, down 0..6), joined within a word, a space lifts the pen.
constexpr float kAcross = 4.0f;
constexpr float kDown = 6.0f;
// The pen's advance after a character, in the same units.
constexpr float kAdvance = 5.6f;
constexpr float kSpaceAdvance = 3.4f;

const char* drawing(char c)
{
    if (c >= 'a' && c <= 'z')
    {
        c = static_cast<char>(c - 'a' + 'A');
    }

    switch (c)
    {
    case 'A':
        return "062046 1434";
    case 'B':
        return "06003041423303 3344453606";
    case 'C':
        return "4130100105163645";
    case 'D':
        return "00304145360600";
    case 'E':
        return "40000646 0333";
    case 'F':
        return "400006 0333";
    case 'G':
        return "41301001051636454323";
    case 'H':
        return "0006 4046 0343";
    case 'I':
        return "2026";
    case 'J':
        return "4045361605";
    case 'K':
        return "0006 4003 1346";
    case 'L':
        return "000646";
    case 'M':
        return "0600244046";
    case 'N':
        return "06004640";
    case 'O':
        return "103041453616050110";
    case 'P':
        return "06003041423303";
    case 'Q':
        return "103041453616050110 2446";
    case 'R':
        return "06003041423303 2346";
    case 'S':
        return "413010010213334445361605";
    case 'T':
        return "0040 2026";
    case 'U':
        return "000516364540";
    case 'V':
        return "002640";
    case 'W':
        return "0016223640";
    case 'X':
        return "0046 4006";
    case 'Y':
        return "002340 2326";
    case 'Z':
        return "00400646";
    case '0':
        return "103041453616050110";
    case '1':
        return "112026";
    case '2':
        return "01103041420646";
    case '3':
        return "01103041423313 334445361605";
    case '4':
        return "36300444";
    case '5':
        return "4000023243453606";
    case '6':
        return "413010010516364544331304";
    case '7':
        return "004016";
    case '8':
        return "103041423313020110 1304051636454433";
    case '9':
        return "0516364541301001021343";
    case '+':
        return "2125 0343";
    case '-':
        return "0343";
    case '/':
        return "0640";
    case '.':
        return "2626";
    case ':':
        return "2222 2525";
    case ',':
        return "2516";
    case '\'':
        return "2021";
    case '!':
        return "2024 2626";
    case '?':
        return "01103041422324 2626";
    case '_':
        return "0646";
    case '=':
        return "0242 0444";
    case '*':
        return "2125 0244 0442";
    case '#':
        return "1115 3135 0242 0444";
    case '(':
    case '[':
        return "30212536";
    case ')':
    case ']':
        return "10212516";
    case '<':
        return "311335";
    case '>':
        return "113315";
    case kTouchSignMenu:
        return "0141 0343 0545";
    case kTouchSignPause:
        return "1115 3135";
    case kTouchSignDown:
        return "022442";
    case kTouchSignPlay:
        return "11154311";
    default:
        return "";
    }
}

float advance(char c)
{
    return *drawing(c) == '\0' ? kSpaceAdvance : c == 'I' || c == '.' || c == ':' ? 3.4f : kAdvance;
}

// Where a character's drawing starts in its advance: the narrow ones are drawn about the middle of the wide ones.
float leftOf(char c)
{
    return c == 'I' || c == '.' || c == ':' ? -1.1f : 0.0f;
}
} // namespace

float touchTextWidth(std::string_view text)
{
    float wide = 0.0f;

    for (const char c : text)
    {
        wide += advance(c);
    }

    return text.empty() ? 0.0f : (wide - (kAdvance - kAcross)) / kDown;
}

size_t touchText(std::string_view text, std::span<TouchStroke> strokes)
{
    size_t count = 0;
    float at = -touchTextWidth(text) * kDown / 2.0f;

    for (const char c : text)
    {
        const float left = at + leftOf(c);
        bool penDown = false;
        float fromX = 0.0f;
        float fromY = 0.0f;

        for (const char* p = drawing(c); *p != '\0';)
        {
            if (*p == ' ')
            {
                penDown = false;
                ++p;

                continue;
            }

            const float x = (left + static_cast<float>(p[0] - '0')) / kDown;
            const float y = (static_cast<float>(p[1] - '0') - kDown / 2.0f) / kDown;

            if (penDown && count < strokes.size())
            {
                strokes[count++] = {fromX, fromY, x, y};
            }

            fromX = x;
            fromY = y;
            penDown = true;
            p += 2;
        }

        at += advance(c);
    }

    return count;
}

} // namespace reborn::scene
