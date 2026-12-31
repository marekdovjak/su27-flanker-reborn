#include "ui/Font.h"

#include <array>

namespace reborn::ui
{

namespace
{
// A drawing's unit in the letters' size. A capital is 14 units high, a small letter 9.5; the strokes' middle lines
// are drawn, so half a stroke reaches beyond them.
constexpr float kUnit = 0.0452f;
// The room at a letter's sides, from the middle of its outer strokes.
constexpr float kSide = 1.75f;

struct Drawing
{
    char32_t letter = 0;
    float width = 0.0f; // from the middle of the left stroke to the middle of the right one
    // Lines through points "x,y", a bend rounded with "r<radius>", "z" back to the first, "/" the pen lifted.
    const char* path = "";
};

constexpr float kDigit = 8.0f;

constexpr Drawing kDrawings[] = {
    {U' ', 2.6f, ""},
    {U'!', 0.0f, "0,14 0,4.6 / 0,0.2 0,0"},
    {U'"', 3.4f, "0,14 0,10.4 / 3.4,14 3.4,10.4"},
    {U'#', 9.0f, "2.2,0 4,14 / 5.8,0 7.6,14 / 0.6,9.6 9,9.6 / 0,4.4 8.4,4.4"},
    {U'$', 8.4f, "8.2,10.6 8.2,14r3.6 0,14r3.6 0,7.2r3.4 8.4,7.2r3.4 8.4,0r3.6 0,0r3.6 0,3.4 / 4.2,15.8 4.2,-1.8"},
    {U'%', 12.0f,
     "0,14r2.2 4.4,14r2.2 4.4,7.6r2.2 0,7.6r2.2 z / 7.6,6.4r2.2 12,6.4r2.2 12,0r2.2 7.6,0r2.2 z / 9.8,14 2.2,0"},
    {U'&', 9.4f, "9.4,0 1.2,9r2 1.2,14r2.8 7,14r2.8 7,8.6r2.4 0,5.6r2.6 0,0r3 7.4,0r3.4 9,6"},
    {U'\'', 0.0f, "0,14 0,10.4"},
    {U'(', 3.0f, "3,16 0,12.6r4 0,1r4 3,-2.4"},
    {U')', 3.0f, "0,16 3,12.6r4 3,1r4 0,-2.4"},
    {U'*', 6.0f, "3,14 3,7.6 / 0,12.4 6,9.2 / 6,12.4 0,9.2"},
    {U'+', 7.6f, "3.8,10.4 3.8,2.4 / 0,6.4 7.6,6.4"},
    {U',', 0.6f, "0.6,0.2 0,-2.4"},
    {U'-', 5.0f, "0,6.2 5,6.2"},
    {U'.', 0.0f, "0,0.2 0,0"},
    {U'/', 6.4f, "0,-1.4 6.4,15"},
    {U'0', kDigit, "0,14r4 8,14r4 8,0r4 0,0r4 z"},
    {U'1', kDigit, "1.2,11 4.8,14 4.8,0"},
    {U'2', kDigit, "0.2,10.4 0.2,14r3.8 7.8,14r3.8 7.8,8.2r2.4 0,0 8,0"},
    {U'3', kDigit, "0.3,10.8 0.3,14r3.5 7.7,14r3.5 7.7,7.4r3.2 2.8,7.4 / 4.4,7.4 8,7.4r3.6 8,0r3.6 0,0r3.6 0,3.2"},
    {U'4', kDigit, "5,14 0,3.8 8.4,3.8 / 6.2,8 6.2,0"},
    {U'5', kDigit, "7.4,14 0.9,14 0.5,8.6 8,8.6r4 8,0r4 0,0r3.8 0,2.8"},
    {U'6', kDigit, "5.8,14 0,5.6r1.6 0,0r4 8,0r4 8,8.2r4 1.8,8.2"},
    {U'7', kDigit, "0,11.4 0,14 8,14 2.8,0"},
    {U'8', kDigit, "0.4,14r3.4 7.6,14r3.4 7.6,7.4r3.2 0.4,7.4r3.2 z / 0,7.4r3.6 8,7.4r3.6 8,0r3.6 0,0r3.6 z"},
    {U'9', kDigit, "2.2,0 8,8.4r1.6 8,14r4 0,14r4 0,5.8r4 6.2,5.8"},
    {U':', 0.0f, "0,0.2 0,0 / 0,8.8 0,8.6"},
    {U';', 0.6f, "0.6,0.2 0,-2.4 / 0.6,8.8 0.6,8.6"},
    {U'<', 6.8f, "6.8,10.6 0,6.4 6.8,2.2"},
    {U'=', 7.6f, "0,8.4 7.6,8.4 / 0,4.4 7.6,4.4"},
    {U'>', 6.8f, "0,10.6 6.8,6.4 0,2.2"},
    {U'?', 7.0f, "0,10.8 0,14r3.4 7,14r3.4 7,8.4r2.4 3.4,6.4r1.2 3.4,4.6 / 3.4,0.2 3.4,0"},
    {U'@', 12.4f, "8.8,4 8.8,9r2.6 3.6,9r2.6 3.6,3.4r2.6 8.8,3.4r1 12.4,3.4r1.8 12.4,13r5 0,13r5 0,-1.4r5 10,-1.4"},
    {U'A', 9.6f, "0,0 4.8,14 9.6,0 / 1.5,4.2 8.1,4.2"},
    {U'B', 8.6f, "0,7.5 8,7.5r3.2 8,14r3.2 0,14 0,0 8.6,0r3.7 8.6,7.5r3.7 4,7.5"},
    {U'C', 8.4f, "8.4,10.4 8.4,14r4.1 0,14r4.1 0,0r4.1 8.4,0r4.1 8.4,3.6"},
    {U'D', 8.6f, "0,0 0,14 8.6,14r4.4 8.6,0r4.4 z"},
    {U'E', 7.4f, "7.4,14 0,14 0,0 7.4,0 / 0,7.3 6.6,7.3"},
    {U'F', 7.2f, "7.2,14 0,14 0,0 / 0,6.9 6.4,6.9"},
    {U'G', 8.5f, "8.5,10.4 8.5,14r4.1 0,14r4.1 0,0r4.1 8.5,0r4.1 8.5,6.6 4.8,6.6"},
    {U'H', 8.6f, "0,0 0,14 / 8.6,0 8.6,14 / 0,7.2 8.6,7.2"},
    {U'I', 0.0f, "0,0 0,14"},
    {U'J', 6.4f, "6.4,14 6.4,0r3.6 0,0r3.4 0,2.8"},
    {U'K', 8.6f, "0,0 0,14 / 8.2,14 0,5 / 3,8.3 8.6,0"},
    {U'L', 7.0f, "0,14 0,0 7,0"},
    {U'M', 10.8f, "0,0 0,14 5.4,5 10.8,14 10.8,0"},
    {U'N', 8.8f, "0,0 0,14 8.8,0 8.8,14"},
    {U'O', 8.6f, "0,14r4.3 8.6,14r4.3 8.6,0r4.3 0,0r4.3 z"},
    {U'P', 8.4f, "0,0 0,14 8.4,14r3.9 8.4,6.1r3.9 0,6.1"},
    {U'Q', 8.6f, "0,14r4.3 8.6,14r4.3 8.6,0r4.3 0,0r4.3 z / 5.2,3.4 9.2,-1"},
    {U'R', 8.6f, "0,0 0,14 8.4,14r3.9 8.4,6.3r3.9 0,6.3 / 4.6,6.3 8.6,0"},
    {U'S', 8.4f, "8.2,10.6 8.2,14r3.6 0,14r3.6 0,7.2r3.4 8.4,7.2r3.4 8.4,0r3.6 0,0r3.6 0,3.4"},
    {U'T', 9.0f, "0,14 9,14 / 4.5,14 4.5,0"},
    {U'U', 8.6f, "0,14 0,0r4.3 8.6,0r4.3 8.6,14"},
    {U'V', 9.2f, "0,14 4.6,0 9.2,14"},
    {U'W', 13.6f, "0,14 3.4,0 6.8,11.4 10.2,0 13.6,14"},
    {U'X', 8.8f, "0,0 8.8,14 / 0,14 8.8,0"},
    {U'Y', 9.0f, "0,14 4.5,6.4 9,14 / 4.5,6.4 4.5,0"},
    {U'Z', 8.2f, "0,14 8.2,14 0,0 8.2,0"},
    {U'[', 2.8f, "2.8,16 0,16 0,-2.4 2.8,-2.4"},
    {U'\\', 6.4f, "0,15 6.4,-1.4"},
    {U']', 2.8f, "0,16 2.8,16 2.8,-2.4 0,-2.4"},
    {U'^', 6.4f, "0,9.6 3.2,14 6.4,9.6"},
    {U'_', 8.0f, "0,-2 8,-2"},
    {U'`', 2.2f, "0,14 2.2,11.6"},
    {U'a', 6.9f, "0.7,8 0.7,9.5r1.4 6.9,9.5r3 6.9,0 / 6.9,5.5 0,5.5r2.7 0,0r2.7 6.9,0"},
    {U'b', 7.2f, "0,14 0,0 7.2,0r3.6 7.2,9.5r3.6 0,9.5"},
    {U'c', 6.8f, "6.8,7.2 6.8,9.5r3.4 0,9.5r3.4 0,0r3.4 6.8,0r3.4 6.8,2.3"},
    {U'd', 7.2f, "7.2,14 7.2,0 0,0r3.6 0,9.5r3.6 7.2,9.5"},
    {U'e', 7.2f, "0,4.8 7.2,4.8 7.2,9.5r3.6 0,9.5r3.6 0,0r3.6 6.8,0r2.8 6.8,1.7"},
    {U'f', 4.6f, "1.6,0 1.6,14r2.6 4.6,14 / 0,9.5 4.4,9.5"},
    {U'g', 7.2f, "7.2,9.5 7.2,-4r3.4 0.6,-4r1.4 0.6,-3 / 7.2,0 0,0r3.6 0,9.5r3.6 7.2,9.5"},
    {U'h', 7.0f, "0,0 0,14 / 0,9.5 7,9.5r3.5 7,0"},
    {U'i', 0.0f, "0,0 0,9.5 / 0,13.4 0,13.2"},
    {U'j', 1.6f, "1.6,9.5 1.6,-4r2 0,-4 / 1.6,13.4 1.6,13.2"},
    {U'k', 7.0f, "0,0 0,14 / 6.6,9.5 0,3.6 / 2.3,5.7 7,0"},
    {U'l', 1.8f, "0,14 0,0r1.9 1.8,0"},
    {U'm', 11.4f, "0,0 0,9.5 5.7,9.5r2.8 5.7,0 / 5.7,6.7 5.7,9.5r2.8 11.4,9.5r2.8 11.4,0"},
    {U'n', 7.0f, "0,0 0,9.5 7,9.5r3.5 7,0"},
    {U'o', 7.2f, "0,9.5r3.6 7.2,9.5r3.6 7.2,0r3.6 0,0r3.6 z"},
    {U'p', 7.2f, "0,-4.2 0,9.5 7.2,9.5r3.6 7.2,0r3.6 0,0"},
    {U'q', 7.2f, "7.2,-4.2 7.2,9.5 0,9.5r3.6 0,0r3.6 7.2,0"},
    {U'r', 4.4f, "0,0 0,9.5 / 0,6.3 0,9.5r3 4.4,9.5"},
    {U's', 6.4f, "6.3,7.6 6.3,9.5r2.2 0,9.5r2.4 0,4.9r2.3 6.4,4.9r2.4 6.4,0r2.4 0,0r2.2 0,1.9"},
    {U't', 4.6f, "1.6,12.8 1.6,0r2.4 4.6,0 / 0,9.5 4.4,9.5"},
    {U'u', 7.0f, "0,9.5 0,0r3.5 7,0 / 7,9.5 7,0"},
    {U'v', 7.4f, "0,9.5 3.7,0 7.4,9.5"},
    {U'w', 11.0f, "0,9.5 2.75,0 5.5,8 8.25,0 11,9.5"},
    {U'x', 6.8f, "0,0 6.8,9.5 / 0,9.5 6.8,0"},
    {U'y', 7.4f, "0,9.5 3.8,0.2 / 7.4,9.5 2.4,-4r0.8 0.6,-4"},
    {U'z', 6.6f, "0.1,9.5 6.5,9.5 0,0 6.6,0"},
    {U'{', 3.8f, "3.8,16 1.6,16r1.6 1.6,6.8r1.4 0,6.8 / 0,6.8 1.6,6.8r1.4 1.6,-2.4r1.6 3.8,-2.4"},
    {U'|', 0.0f, "0,16 0,-2.4"},
    {U'}', 3.8f, "0,16 2.2,16r1.6 2.2,6.8r1.4 3.8,6.8 / 3.8,6.8 2.2,6.8r1.4 2.2,-2.4r1.6 0,-2.4"},
    {U'~', 7.4f, "0,5.4 1.6,7.6r1.2 5.4,5.4r1.2 7.4,7.4"},
    {U'\u00A1', 0.0f, "0,-4.2 0,5.2 / 0,9.6 0,9.4"},
    {U'\u00A3', 7.8f, "7,10.8 7,14r3 2,14r3 2,0 / 0,0 7.8,0 / 0,6.8 5.6,6.8"},
    {U'\u00A7', 6.4f,
     "6.2,12.4 6.2,14r2.2 0,14r2.4 0,9r2.2 6.4,8r2.2 6.4,3.6r2 3.4,3.6 / 3,10 0,10r2 0,5.4r2.2 "
     "6.4,4.4r2.2 6.4,-1.6r2.4 0,-1.6r2.2 0,0"},
    {U'\u00AB', 7.0f, "3,8.8 0,5 3,1.2 / 7,8.8 4,5 7,1.2"},
    {U'\u00B0', 4.0f, "0,14r2 4,14r2 4,10r2 0,10r2 z"},
    {U'\u00B1', 7.6f, "3.8,11.4 3.8,4.4 / 0,7.9 7.6,7.9 / 0,0.8 7.6,0.8"},
    {U'\u00B7', 0.4f, "0.2,6.4 0.2,6.2"},
    {U'\u00BB', 7.0f, "0,8.8 3,5 0,1.2 / 4,8.8 7,5 4,1.2"},
    {U'\u00BF', 7.0f, "7,-1.4 7,-4.2r3.4 0,-4.2r3.4 0,1.2r2.4 3.6,3.2r1.2 3.6,5 / 3.6,9.6 3.6,9.4"},
    {U'\u00C6', 13.0f, "0,0 5.6,14 13,14 / 6.6,14 6.6,0 13,0 / 1.7,4.2 6.6,4.2 / 6.6,7.3 12.2,7.3"},
    {U'\u00D7', 6.0f, "0,3.4 6,9.4 / 0,9.4 6,3.4"},
    {U'\u00DE', 8.0f, "0,0 0,14 / 0,11 8,11r3.8 8,3.4r3.8 0,3.4"},
    {U'\u00DF', 7.4f, "0,0 0,14r3.4 6.6,14r3.4 6.6,8r2.8 3.4,8 / 4.2,8 7.4,8r3.4 7.4,0r3.4 3,0"},
    {U'\u00E6', 11.8f,
     "0.5,8 0.5,9.5r1.4 6,9.5r2.8 6,0 / 6,5.2 0,5.2r2.6 0,0r2.6 6,0 / 6,4.8 11.8,4.8 11.8,9.5r2.9 "
     "6,9.5r2.9 6,0r2.9 11.5,0r2.4 11.5,1.7"},
    {U'\u00F0', 7.2f, "0,8.6r3.6 7.2,8.6r3.6 7.2,0r3.6 0,0r3.6 z / 7.2,5 7.2,9 2.2,14.4 / 1.4,11 5.8,13.4"},
    {U'\u00F7', 7.6f, "0,6.4 7.6,6.4 / 3.8,10.6 3.8,10.4 / 3.8,2.4 3.8,2.2"},
    {U'\u00FE', 7.2f, "0,-4.2 0,14 / 0,9.5 7.2,9.5r3.6 7.2,0r3.6 0,0"},
    {U'\u0131', 0.0f, "0,0 0,9.5"},
    {U'\u0152', 13.2f, "6.8,14 4.3,14r4.3 0,14r4.3 0,0r4.3 6.8,0 / 13.2,14 6.8,14 6.8,0 13.2,0 / 6.8,7.3 12.4,7.3"},
    {U'\u0153', 12.4f,
     "0,9.5r3.1 6.2,9.5r3.1 6.2,0r3.1 0,0r3.1 z / 6.2,4.8 12.4,4.8 12.4,9.5r3.1 6.2,9.5r3.1 "
     "6.2,0r3.1 12,0r2.6 12,1.7"},
    {U'\u2013', 7.0f, "0,6.2 7,6.2"},
    {U'\u2014', 12.0f, "0,6.2 12,6.2"},
    {U'\u2018', 0.8f, "0,14 0.8,11.2"},
    {U'\u2019', 0.8f, "0.8,14 0,11.2"},
    {U'\u201A', 0.6f, "0.6,0.2 0,-2.4"},
    {U'\u201C', 4.0f, "0,14 0.8,11.2 / 3.2,14 4,11.2"},
    {U'\u201D', 4.0f, "0.8,14 0,11.2 / 4,14 3.2,11.2"},
    {U'\u201E', 3.8f, "0.6,0.2 0,-2.4 / 3.8,0.2 3.2,-2.4"},
    {U'\u2022', 1.6f, "0.6,6.6r0.6 1.4,6.6r0.6 1.4,5.8r0.6 0.6,5.8r0.6 z"},
    {U'\u2026', 7.2f, "0,0.2 0,0 / 3.6,0.2 3.6,0 / 7.2,0.2 7.2,0"},
    {U'\u2039', 3.2f, "3.2,9.8 0,6 3.2,2.2"},
    {U'\u203A', 3.2f, "0,9.8 3.2,6 0,2.2"},
    {U'\u20AC', 8.6f, "8.6,12 8.6,14r3.4 1.4,14r4.1 1.4,0r4.1 8.6,0r3.4 8.6,2 / 0,8.6 6.6,8.6 / 0,5.4 6,5.4"},
    {U'\u21B6', 13.0f, "13,3 13,11r5 3,11r5 3,3.6 / 0,7 3,3.4 6,7"},
    {U'\u21B7', 13.0f, "0,3 0,11r5 10,11r5 10,3.6 / 7,7 10,3.4 13,7"},
    {U'\u2212', 7.6f, "0,6.4 7.6,6.4"},
    {U'\uFFFD', 7.0f, "0,0 0,14 7,14 7,0 z"},
};

// The accents, drawn about their middle (x 0) above a small letter; above a capital 4.4 higher.
enum class Accent : uint8_t
{
    None,
    Acute,
    Grave,
    Circumflex,
    Caron,
    Diaeresis,
    Tilde,
    Ring,
    Macron,
    Dot,
    Breve,
    DoubleAcute,
    Cedilla,
    Ogonek,
    Stroke,     // through the letter
    Apostrophe, // beside it (the caron of a tall small letter)
};

const char* accentPath(Accent accent)
{
    switch (accent)
    {
    case Accent::Acute:
        return "-0.8,11.8 1.4,14.4";
    case Accent::Grave:
        return "0.8,11.8 -1.4,14.4";
    case Accent::Circumflex:
        return "-2.4,11.8 0,14.2 2.4,11.8";
    case Accent::Caron:
        return "-2.4,14.2 0,11.8 2.4,14.2";
    case Accent::Diaeresis:
        return "-1.8,13.3 -1.8,13.1 / 1.8,13.3 1.8,13.1";
    case Accent::Tilde:
        return "-2.8,12.2 -1.4,14r0.8 1.4,12.2r0.8 2.8,14";
    case Accent::Ring:
        return "-1.5,14.8r1.5 1.5,14.8r1.5 1.5,11.8r1.5 -1.5,11.8r1.5 z";
    case Accent::Macron:
        return "-2.4,12.8 2.4,12.8";
    case Accent::Dot:
        return "0,13.3 0,13.1";
    case Accent::Breve:
        return "-2.4,14.2 -2.4,11.8r2.4 2.4,11.8r2.4 2.4,14.2";
    case Accent::DoubleAcute:
        return "-2,11.8 -0.4,14.4 / 1,11.8 2.6,14.4";
    case Accent::Cedilla:
        return "0,0 0.2,-1.6 1.6,-2.4r0.8 0.8,-4r0.8 -1.2,-4";
    case Accent::Ogonek:
        return "1.6,0 0.4,-2.4r1 1,-4r0.8 2.6,-4";
    default:
        return "";
    }
}

struct Composed
{
    char32_t letter = 0;
    char32_t base = 0;
    Accent accent = Accent::None;
};

constexpr Composed kComposed[] = {
    {U'\u00C0', U'A', Accent::Grave},
    {U'\u00C1', U'A', Accent::Acute},
    {U'\u00C2', U'A', Accent::Circumflex},
    {U'\u00C3', U'A', Accent::Tilde},
    {U'\u00C4', U'A', Accent::Diaeresis},
    {U'\u00C5', U'A', Accent::Ring},
    {U'\u00C7', U'C', Accent::Cedilla},
    {U'\u00C8', U'E', Accent::Grave},
    {U'\u00C9', U'E', Accent::Acute},
    {U'\u00CA', U'E', Accent::Circumflex},
    {U'\u00CB', U'E', Accent::Diaeresis},
    {U'\u00CC', U'I', Accent::Grave},
    {U'\u00CD', U'I', Accent::Acute},
    {U'\u00CE', U'I', Accent::Circumflex},
    {U'\u00CF', U'I', Accent::Diaeresis},
    {U'\u00D0', U'D', Accent::Stroke},
    {U'\u00D1', U'N', Accent::Tilde},
    {U'\u00D2', U'O', Accent::Grave},
    {U'\u00D3', U'O', Accent::Acute},
    {U'\u00D4', U'O', Accent::Circumflex},
    {U'\u00D5', U'O', Accent::Tilde},
    {U'\u00D6', U'O', Accent::Diaeresis},
    {U'\u00D8', U'O', Accent::Stroke},
    {U'\u00D9', U'U', Accent::Grave},
    {U'\u00DA', U'U', Accent::Acute},
    {U'\u00DB', U'U', Accent::Circumflex},
    {U'\u00DC', U'U', Accent::Diaeresis},
    {U'\u00DD', U'Y', Accent::Acute},
    {U'\u00E0', U'a', Accent::Grave},
    {U'\u00E1', U'a', Accent::Acute},
    {U'\u00E2', U'a', Accent::Circumflex},
    {U'\u00E3', U'a', Accent::Tilde},
    {U'\u00E4', U'a', Accent::Diaeresis},
    {U'\u00E5', U'a', Accent::Ring},
    {U'\u00E7', U'c', Accent::Cedilla},
    {U'\u00E8', U'e', Accent::Grave},
    {U'\u00E9', U'e', Accent::Acute},
    {U'\u00EA', U'e', Accent::Circumflex},
    {U'\u00EB', U'e', Accent::Diaeresis},
    {U'\u00EC', U'\u0131', Accent::Grave},
    {U'\u00ED', U'\u0131', Accent::Acute},
    {U'\u00EE', U'\u0131', Accent::Circumflex},
    {U'\u00EF', U'\u0131', Accent::Diaeresis},
    {U'\u00F1', U'n', Accent::Tilde},
    {U'\u00F2', U'o', Accent::Grave},
    {U'\u00F3', U'o', Accent::Acute},
    {U'\u00F4', U'o', Accent::Circumflex},
    {U'\u00F5', U'o', Accent::Tilde},
    {U'\u00F6', U'o', Accent::Diaeresis},
    {U'\u00F8', U'o', Accent::Stroke},
    {U'\u00F9', U'u', Accent::Grave},
    {U'\u00FA', U'u', Accent::Acute},
    {U'\u00FB', U'u', Accent::Circumflex},
    {U'\u00FC', U'u', Accent::Diaeresis},
    {U'\u00FD', U'y', Accent::Acute},
    {U'\u00FF', U'y', Accent::Diaeresis},
    {U'\u0100', U'A', Accent::Macron},
    {U'\u0101', U'a', Accent::Macron},
    {U'\u0102', U'A', Accent::Breve},
    {U'\u0103', U'a', Accent::Breve},
    {U'\u0104', U'A', Accent::Ogonek},
    {U'\u0105', U'a', Accent::Ogonek},
    {U'\u0106', U'C', Accent::Acute},
    {U'\u0107', U'c', Accent::Acute},
    {U'\u010C', U'C', Accent::Caron},
    {U'\u010D', U'c', Accent::Caron},
    {U'\u010E', U'D', Accent::Caron},
    {U'\u010F', U'd', Accent::Apostrophe},
    {U'\u0110', U'D', Accent::Stroke},
    {U'\u0111', U'd', Accent::Stroke},
    {U'\u0112', U'E', Accent::Macron},
    {U'\u0113', U'e', Accent::Macron},
    {U'\u0116', U'E', Accent::Dot},
    {U'\u0117', U'e', Accent::Dot},
    {U'\u0118', U'E', Accent::Ogonek},
    {U'\u0119', U'e', Accent::Ogonek},
    {U'\u011A', U'E', Accent::Caron},
    {U'\u011B', U'e', Accent::Caron},
    {U'\u011E', U'G', Accent::Breve},
    {U'\u011F', U'g', Accent::Breve},
    {U'\u012A', U'I', Accent::Macron},
    {U'\u012B', U'\u0131', Accent::Macron},
    {U'\u0130', U'I', Accent::Dot},
    {U'\u0139', U'L', Accent::Acute},
    {U'\u013A', U'l', Accent::Acute},
    {U'\u013D', U'L', Accent::Apostrophe},
    {U'\u013E', U'l', Accent::Apostrophe},
    {U'\u0141', U'L', Accent::Stroke},
    {U'\u0142', U'l', Accent::Stroke},
    {U'\u0143', U'N', Accent::Acute},
    {U'\u0144', U'n', Accent::Acute},
    {U'\u0147', U'N', Accent::Caron},
    {U'\u0148', U'n', Accent::Caron},
    {U'\u0150', U'O', Accent::DoubleAcute},
    {U'\u0151', U'o', Accent::DoubleAcute},
    {U'\u0154', U'R', Accent::Acute},
    {U'\u0155', U'r', Accent::Acute},
    {U'\u0158', U'R', Accent::Caron},
    {U'\u0159', U'r', Accent::Caron},
    {U'\u015A', U'S', Accent::Acute},
    {U'\u015B', U's', Accent::Acute},
    {U'\u015E', U'S', Accent::Cedilla},
    {U'\u015F', U's', Accent::Cedilla},
    {U'\u0160', U'S', Accent::Caron},
    {U'\u0161', U's', Accent::Caron},
    {U'\u0164', U'T', Accent::Caron},
    {U'\u0165', U't', Accent::Apostrophe},
    {U'\u016A', U'U', Accent::Macron},
    {U'\u016B', U'u', Accent::Macron},
    {U'\u016E', U'U', Accent::Ring},
    {U'\u016F', U'u', Accent::Ring},
    {U'\u0170', U'U', Accent::DoubleAcute},
    {U'\u0171', U'u', Accent::DoubleAcute},
    {U'\u0178', U'Y', Accent::Diaeresis},
    {U'\u0179', U'Z', Accent::Acute},
    {U'\u017A', U'z', Accent::Acute},
    {U'\u017B', U'Z', Accent::Dot},
    {U'\u017C', U'z', Accent::Dot},
    {U'\u017D', U'Z', Accent::Caron},
    {U'\u017E', U'z', Accent::Caron},
};

const Drawing* drawingOf(char32_t letter)
{
    if (letter == U'\u00A0')
    {
        letter = U' ';
    }

    // The table is in the letters' order.
    size_t low = 0;
    size_t high = std::size(kDrawings);

    while (low < high)
    {
        const size_t middle = (low + high) / 2;

        if (kDrawings[middle].letter < letter)
        {
            low = middle + 1;
        }
        else
        {
            high = middle;
        }
    }

    return low < std::size(kDrawings) && kDrawings[low].letter == letter ? &kDrawings[low] : nullptr;
}

struct Letter
{
    const Drawing* drawing = nullptr;
    char32_t base = 0;
    Accent accent = Accent::None;
};

Letter letterOf(char32_t letter)
{
    if (letter >= U'\u00C0' && letter <= U'\u017F')
    {
        for (const Composed& composed : kComposed)
        {
            if (composed.letter == letter)
            {
                return {drawingOf(composed.base), composed.base, composed.accent};
            }
        }
    }

    const Drawing* drawing = drawingOf(letter);

    return {drawing != nullptr ? drawing : drawingOf(U'\uFFFD'), letter, Accent::None};
}

float squareRoot(float v)
{
    // Newton's steps: no maths header is among the portable ones; a drawing needs no more.
    if (v <= 0.0f)
    {
        return 0.0f;
    }

    float r = v > 1.0f ? v : 1.0f;

    for (int i = 0; i < 16; ++i)
    {
        r = 0.5f * (r + v / r);
    }

    return r;
}

struct Point
{
    float x = 0.0f;
    float y = 0.0f;
    float round = 0.0f;
};

class Pen
{
public:
    Pen(std::span<GlyphLine> out, size_t count) : out_(out), count_(count) {}

    // A path's lines, moved by (dx, dy) units.
    void draw(const char* path, float dx, float dy)
    {
        std::array<Point, 16> points{};
        size_t size = 0;

        for (const char* p = path;;)
        {
            while (*p == ' ')
            {
                ++p;
            }

            if (*p == '\0' || *p == '/' || *p == 'z')
            {
                const bool closed = *p == 'z';

                line({points.data(), size}, closed, dx, dy);

                if (*p == '\0')
                {
                    return;
                }

                size = 0;
                ++p;

                continue;
            }

            Point point;

            point.x = number(p);
            ++p; // the comma
            point.y = number(p);

            if (*p == 'r')
            {
                ++p;
                point.round = number(p);
            }

            if (size < points.size())
            {
                points[size++] = point;
            }
        }
    }

    void piece(float x0, float y0, float x1, float y1)
    {
        if (count_ < out_.size())
        {
            out_[count_++] = {(x0 + kSide) * kUnit, y0 * kUnit, (x1 + kSide) * kUnit, y1 * kUnit};
        }
    }

    size_t count() const
    {
        return count_;
    }

private:
    static float number(const char*& p)
    {
        const bool minus = *p == '-';

        p += minus ? 1 : 0;

        float value = 0.0f;

        for (; *p >= '0' && *p <= '9'; ++p)
        {
            value = value * 10.0f + static_cast<float>(*p - '0');
        }

        if (*p == '.')
        {
            ++p;

            for (float part = 0.1f; *p >= '0' && *p <= '9'; ++p, part *= 0.1f)
            {
                value += part * static_cast<float>(*p - '0');
            }
        }

        return minus ? -value : value;
    }

    // Lines through the points, each rounded one a bend that touches both its lines.
    void line(std::span<const Point> points, bool closed, float dx, float dy)
    {
        const size_t n = points.size();

        if (n < 2)
        {
            return;
        }

        bool down = false;
        Point first;
        Point last;

        const auto to = [&](float x, float y)
        {
            if (down)
            {
                piece(last.x + dx, last.y + dy, x + dx, y + dy);
            }
            else
            {
                first = {x, y, 0.0f};
            }

            last = {x, y, 0.0f};
            down = true;
        };

        for (size_t i = 0; i < n; ++i)
        {
            const Point& at = points[i];

            if (at.round <= 0.0f || (!closed && (i == 0 || i + 1 == n)))
            {
                to(at.x, at.y);
                continue;
            }

            const Point& before = points[(i + n - 1) % n];
            const Point& after = points[(i + 1) % n];
            const float inX = before.x - at.x;
            const float inY = before.y - at.y;
            const float outX = after.x - at.x;
            const float outY = after.y - at.y;
            const float inLong = squareRoot(inX * inX + inY * inY);
            const float outLong = squareRoot(outX * outX + outY * outY);

            // Two bends on one line share it.
            const float inRoom = before.round > 0.0f ? inLong / 2.0f : inLong;
            const float outRoom = after.round > 0.0f ? outLong / 2.0f : outLong;
            const float inTake = (at.round < inRoom ? at.round : inRoom) / inLong;
            const float outTake = (at.round < outRoom ? at.round : outRoom) / outLong;
            const Point a{at.x + inX * inTake, at.y + inY * inTake, 0.0f};
            const Point b{at.x + outX * outTake, at.y + outY * outTake, 0.0f};

            // A curve of the third degree that is a circle's quarter within 0.03 % when the lines are square.
            constexpr float kRound = 0.5523f;
            constexpr int kPieces = 6;

            to(a.x, a.y);

            for (int k = 1; k <= kPieces; ++k)
            {
                const float t = static_cast<float>(k) / kPieces;
                const float u = 1.0f - t;
                const float w0 = u * u * u;
                const float w1 = 3.0f * u * u * t;
                const float w2 = 3.0f * u * t * t;
                const float w3 = t * t * t;
                const float ax = a.x + (at.x - a.x) * kRound;
                const float ay = a.y + (at.y - a.y) * kRound;
                const float bx = b.x + (at.x - b.x) * kRound;
                const float by = b.y + (at.y - b.y) * kRound;

                to(a.x * w0 + ax * w1 + bx * w2 + b.x * w3, a.y * w0 + ay * w1 + by * w2 + b.y * w3);
            }
        }

        if (closed)
        {
            to(first.x, first.y);
        }
    }

    std::span<GlyphLine> out_;
    size_t count_ = 0;
};

bool capital(char32_t c)
{
    return c >= U'A' && c <= U'Z';
}
} // namespace

char32_t nextLetter(std::string_view& text)
{
    if (text.empty())
    {
        return 0;
    }

    const auto byte = [&text](size_t i) { return static_cast<uint8_t>(text[i]); };
    const uint8_t lead = byte(0);
    size_t size = lead < 0x80             ? 1
                  : (lead & 0xE0) == 0xC0 ? 2
                  : (lead & 0xF0) == 0xE0 ? 3
                  : (lead & 0xF8) == 0xF0 ? 4
                                          : 0;
    char32_t letter = size == 1 ? lead : lead & (0x7FU >> size);
    bool good = size != 0 && size <= text.size();

    for (size_t i = 1; good && i < size; ++i)
    {
        good = (byte(i) & 0xC0) == 0x80;
        letter = letter << 6 | (byte(i) & 0x3FU);
    }

    if (!good)
    {
        text.remove_prefix(1);
        return U'\uFFFD';
    }

    text.remove_prefix(size);

    return letter;
}

size_t letterBefore(std::string_view text, size_t at)
{
    at = at < text.size() ? at : text.size();

    if (at == 0)
    {
        return 0;
    }

    --at;

    while (at > 0 && (static_cast<uint8_t>(text[at]) & 0xC0) == 0x80)
    {
        --at;
    }

    return at;
}

size_t letterAfter(std::string_view text, size_t at)
{
    if (at >= text.size())
    {
        return text.size();
    }

    ++at;

    while (at < text.size() && (static_cast<uint8_t>(text[at]) & 0xC0) == 0x80)
    {
        ++at;
    }

    return at;
}

float glyphAdvance(char32_t letter, Weight weight)
{
    const Letter found = letterOf(letter);

    // A thicker stroke takes the room between the letters: it is given back.
    return 2.0f * (strokeHalf(weight) - strokeHalf(Weight::Regular)) * 1.2f +
           (found.drawing->width + 2.0f * kSide + (found.accent == Accent::Apostrophe ? 1.2f : 0.0f)) * kUnit;
}

float strokeHalf(Weight weight)
{
    return weight == Weight::Bold ? 0.069f : weight == Weight::Strong ? 0.057f : 0.043f;
}

size_t glyphLines(char32_t letter, std::span<GlyphLine> out)
{
    const Letter found = letterOf(letter);
    Pen pen(out, 0);

    pen.draw(found.drawing->path, 0.0f, 0.0f);

    const float middle = found.drawing->width / 2.0f;
    const bool tall = capital(found.base);

    switch (found.accent)
    {
    case Accent::None:
        break;

    case Accent::Stroke:
        if (found.base == U'O' || found.base == U'o')
        {
            const float high = tall ? 14.0f : 9.5f;

            pen.piece(-0.6f, -0.8f, found.drawing->width + 0.6f, high + 0.8f);
        }
        else if (found.base == U'L' || found.base == U'l')
        {
            pen.piece(-1.6f, 5.4f, 2.4f, 8.2f);
        }
        else if (found.base == U'd')
        {
            pen.piece(3.8f, 12.0f, 8.8f, 12.0f);
        }
        else
        {
            pen.piece(-1.4f, 7.2f, 3.6f, 7.2f);
        }

        break;

    case Accent::Apostrophe:
        pen.piece(found.drawing->width + (found.base == U'L' ? -2.6f : 1.6f), 14.4f,
                  found.drawing->width + (found.base == U'L' ? -3.3f : 0.9f), 11.6f);
        break;

    case Accent::Cedilla:
    case Accent::Ogonek:
        pen.draw(accentPath(found.accent), middle, 0.0f);
        break;

    default:
        pen.draw(accentPath(found.accent), middle, tall || found.base == U'l' ? 4.4f : 0.0f);
        break;
    }

    return pen.count();
}

float textWidth(std::string_view text, float size, Weight weight)
{
    float wide = 0.0f;

    while (!text.empty())
    {
        wide += glyphAdvance(nextLetter(text), weight);
    }

    return wide * size;
}

size_t textFitting(std::string_view text, float size, float width, Weight weight)
{
    std::string_view rest = text;
    float wide = 0.0f;

    while (!rest.empty())
    {
        const size_t at = text.size() - rest.size();

        wide += glyphAdvance(nextLetter(rest), weight) * size;

        if (wide > width)
        {
            return at;
        }
    }

    return text.size();
}

size_t lineOfText(std::string_view text, float size, float width, size_t& next, Weight weight)
{
    std::string_view rest = text;
    float wide = 0.0f;
    size_t space = text.size(); // the last space so far; the size: none

    while (!rest.empty())
    {
        const size_t at = text.size() - rest.size();
        const char32_t letter = nextLetter(rest);
        const size_t after = text.size() - rest.size();

        if (letter == U'\n')
        {
            next = after;
            return at;
        }

        if (letter == U' ')
        {
            space = at;
        }

        wide += glyphAdvance(letter, weight) * size;

        if (wide > width && letter != U' ')
        {
            if (space < at)
            {
                next = space + 1;
                return space;
            }

            next = at > 0 ? at : after;

            return next;
        }
    }

    next = text.size();

    return text.size();
}

} // namespace reborn::ui
