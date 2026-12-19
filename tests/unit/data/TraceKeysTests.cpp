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
