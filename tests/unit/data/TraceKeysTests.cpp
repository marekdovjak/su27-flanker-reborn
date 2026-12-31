// data's names of the keys in a trace's scripted controls (.claude/docs/trace.md "CTRL"); every platform.
#include "data/TraceKeys.h"

#include "unit/Test.h"

#include <array>

using namespace reborn;

TEST_CASE("trace keys: every code's name back to its code; names of their own and 0xNN")
{
    std::array<char, 4> scratch{};

    for (unsigned code = 0; code < 0x80; ++code)
    {
        const std::string_view name = data::traceKeyName(static_cast<uint8_t>(code), scratch);
        const std::optional<uint8_t> back = data::traceKeyCode(name);

        REQUIRE(back.has_value());
        CHECK(*back == static_cast<uint8_t>(code));
    }

    CHECK(data::traceKeyName(0x01, scratch) == "escape");
    CHECK(data::traceKeyName(0x0B, scratch) == "0");
    CHECK(data::traceKeyName(0x38, scratch) == "alt");
    CHECK(data::traceKeyName(0x58, scratch) == "f12");
    CHECK(data::traceKeyName(0x69, scratch) == "pageup");
    CHECK(data::traceKeyName(0x74, scratch) == "numslash");
    CHECK(data::traceKeyName(0x54, scratch) == "0x54");
    CHECK(data::traceKeyName(0x6A, scratch) == "0x6a");
    CHECK(data::traceKeyCode("h") == uint8_t{0x23});
    CHECK(data::traceKeyCode("down") == uint8_t{0x70});
    CHECK(data::traceKeyCode("0x6A") == uint8_t{0x6A});
}

TEST_CASE("trace keys: a name that is none")
{
    CHECK_FALSE(data::traceKeyCode("").has_value());
    CHECK_FALSE(data::traceKeyCode("Escape").has_value());
    CHECK_FALSE(data::traceKeyCode("key.h").has_value());
    CHECK_FALSE(data::traceKeyCode("0x80").has_value()); // a key let go is a control's value, not a name
    CHECK_FALSE(data::traceKeyCode("0x1").has_value());
    CHECK_FALSE(data::traceKeyCode("0xg1").has_value());
    CHECK_FALSE(data::traceKeyCode("0x123").has_value());
}

TEST_CASE("trace keys: the recorder's key script, its CTRL steps one after its steps, sorted")
{
    std::array<data::ScriptedKey, 16> keys{};
    size_t badAt = 0;
    const std::optional<size_t> count =
        data::parseKeyScript("PageUp@16,Down@280+24,h@8,Add@3+2,0x1d@5,NumPad5@1", keys, badAt);

    REQUIRE(count.has_value());
    REQUIRE(*count == 12u);
    CHECK(keys[0].step == 2u); // NumPad5@1 pressed: handled after step 1
    CHECK(keys[0].code == 0x4C);
    CHECK(keys[0].pressed);
    CHECK(keys[1].step == 3u); // and let go one step later
    CHECK_FALSE(keys[1].pressed);
    CHECK(keys[2].step == 4u); // Add@3+2: numpad +
    CHECK(keys[2].code == 0x4E);
    CHECK(keys[3].step == 6u); // Add let go, before 0x1d@5 pressed at the same step (the script's order)
    CHECK(keys[3].code == 0x4E);
    CHECK_FALSE(keys[3].pressed);
    CHECK(keys[4].step == 6u);
    CHECK(keys[4].code == 0x1D);
    CHECK(keys[4].pressed);
    CHECK(keys[6].code == 0x23); // h@8
    CHECK(keys[8].code == 0x69); // PageUp
    CHECK(keys[8].step == 17u);
    CHECK(keys[10].code == 0x70); // Down@280+24
    CHECK(keys[10].step == 281u);
    CHECK(keys[11].step == 305u);
    CHECK(data::parseKeyScript("", keys, badAt) == size_t{0});
    CHECK(data::parseKeyScript("Divide@1", keys, badAt) == size_t{2});
    CHECK(keys[0].code == 0x55); // the recorder's numpad /: its scan code + 0x20
    CHECK_FALSE(data::parseKeyScript("H@8,Nothing@9", keys, badAt).has_value());
    CHECK(badAt == 4u);
    CHECK_FALSE(data::parseKeyScript("H8", keys, badAt).has_value());
    CHECK_FALSE(data::parseKeyScript("H@8+", keys, badAt).has_value());
    CHECK_FALSE(data::parseKeyScript("0x80@1", keys, badAt).has_value());

    std::array<data::ScriptedKey, 3> few{};

    CHECK_FALSE(data::parseKeyScript("H@1,J@2", few, badAt).has_value());
}
