// The map's fixed palette read from the code that writes it (.claude/docs/scene.md "The map and the clock"), on made-up
// code: the stack frame from the esp after its sub, the pushes moving the esp, the byte registers' values from a xor
// or a mov, each byte of the palette written once.
#include "data/MapTables.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <vector>

using namespace reborn::data;

TEST_CASE("map tables: the fixed palette's bytes from the code that writes them into its stack frame")
{
    const std::vector<uint8_t> code = {
        0x81, 0xEC, 0x00, 0x03, 0x00, 0x00,             // sub esp, 0x300: the frame
        0x53,                                           // push ebx: esp 4 lower
        0x33, 0xD2,                                     // xor edx, edx
        0x88, 0x54, 0x24, 0x04,                         // mov [esp + 4], dl: the frame's byte 0 is 0
        0xB1, 0xA8,                                     // mov cl, 0xA8
        0x88, 0x4C, 0x24, 0x05,                         // mov [esp + 5], cl
        0xC6, 0x84, 0x24, 0x06, 0x00, 0x00, 0x00, 0x2A, // mov byte [esp + 6], 0x2A (a 32-bit displacement)
        0xC6, 0x44, 0x24, 0x07, 0x3F,                   // mov byte [esp + 7], 0x3F
        0x8D, 0x44, 0x24, 0x0C,                         // lea: the end
        0xC6, 0x44, 0x24, 0x08, 0x01,                   // not read
    };
    std::array<uint8_t, 4> out{};

    REQUIRE(fixedPaletteFromCode(code, out));
    CHECK(out == std::array<uint8_t, 4>{0, 0xA8, 0x2A, 0x3F});

    // A byte past the end not written; a byte written twice; a register not known.
    std::array<uint8_t, 5> more{};

    CHECK_FALSE(fixedPaletteFromCode(code, more));

    std::vector<uint8_t> twice(code.begin(), code.begin() + 32);

    for (const uint8_t b : std::array<uint8_t, 5>{0xC6, 0x44, 0x24, 0x07, 0x01})
    {
        twice.push_back(b);
    }

    CHECK_FALSE(fixedPaletteFromCode(twice, out));

    const std::vector<uint8_t> unknown = {0x81, 0xEC, 0x00, 0x03, 0x00, 0x00, 0x88, 0x5C, 0x24, 0x00};
    std::array<uint8_t, 1> one{};

    CHECK_FALSE(fixedPaletteFromCode(unknown, one));
}
