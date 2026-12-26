// The start's screen: what its keys and presses choose, the address typed, its picture (.claude/docs/app.md "The
// start").
#include "app/NetMenu.h"

#include <doctest/doctest.h>

#include <vector>

using reborn::app::NetChoice;
using reborn::app::NetMenu;

namespace
{
constexpr uint16_t kEnter = 0x1C;
constexpr uint16_t kBackspace = 0x0E;
constexpr uint16_t kPoint = 0x34;
constexpr uint16_t kSemicolon = 0x27;

void type(NetMenu& menu, std::string_view text)
{
    for (const char c : text)
    {
        if (c == '.')
        {
            menu.key(kPoint, false);
        }
        else if (c == ':')
        {
            menu.key(kSemicolon, true);
        }
        else
        {
            menu.key(static_cast<uint16_t>(c == '0' ? 0x0B : 0x02 + (c - '1')), false);
        }
    }
}
} // namespace

TEST_CASE("the start's screen: an address")
{
    CHECK(NetMenu::isAddress("192.168.1.10"));
    CHECK(NetMenu::isAddress("127.0.0.1:10325"));
    CHECK(NetMenu::isAddress("0.0.0.0"));
    CHECK_FALSE(NetMenu::isAddress(""));
    CHECK_FALSE(NetMenu::isAddress("192.168.1"));
    CHECK_FALSE(NetMenu::isAddress("192.168.1."));
    CHECK_FALSE(NetMenu::isAddress("192.168.1.256"));
    CHECK_FALSE(NetMenu::isAddress("192.168.1.10."));
    CHECK_FALSE(NetMenu::isAddress("192.168.1.10:"));
    CHECK_FALSE(NetMenu::isAddress("192.168.1.10:65536"));
    CHECK_FALSE(NetMenu::isAddress("192.168.1.10:1a"));
    CHECK_FALSE(NetMenu::isAddress("1..2.3"));
}

TEST_CASE("the start's screen: the keys")
{
    NetMenu alone("", "192.168.1.7");
    CHECK_FALSE(alone.choice().has_value());
    alone.key(kEnter, false);
    CHECK(alone.choice() == NetChoice::Alone);

    NetMenu host("", "");
    host.key(0x23, false);
    CHECK(host.choice() == NetChoice::Host);

    NetMenu quit("10.0.0.1", "");
    quit.key(0x01, false);
    CHECK(quit.choice() == NetChoice::Quit);
    NetMenu stays("", "", false); // the iPad's: nothing ends it
    stays.key(0x01, false);
    stays.press(170, 380);
    CHECK_FALSE(stays.choice().has_value());

    NetMenu join("", "");
    type(join, "10.0.0");
    join.key(kEnter, false);
    CHECK_FALSE(join.choice().has_value()); // no address yet
    type(join, ".29");
    join.key(kBackspace, false);
    type(join, "0:3000");
    CHECK(join.address() == "10.0.0.20:3000");
    join.key(kEnter, false);
    CHECK(join.choice() == NetChoice::Join);

    // The one joined last is there at once; no more is typed than an address takes.
    NetMenu again("192.168.1.10", "");
    again.key(kEnter, false);
    CHECK(again.choice() == NetChoice::Join);
    CHECK(again.address() == "192.168.1.10");
    NetMenu full("255.255.255.255:65535", "");
    type(full, "1");
    CHECK(full.address() == "255.255.255.255:65535");
}

TEST_CASE("the start's screen: a finger, and the picture")
{
    NetMenu menu("", "192.168.1.7");
    menu.press(5, 5); // nothing there
    CHECK_FALSE(menu.choice().has_value());
    menu.press(370, 190); // 1
    menu.press(580, 250); // .
    menu.press(470, 320); // 0
    CHECK(menu.address() == "1.0");
    menu.press(580, 190); // the last one away
    CHECK(menu.address() == "1.");
    menu.press(470, 380); // Join, without an address
    CHECK_FALSE(menu.choice().has_value());
    menu.press(170, 210);
    CHECK(menu.choice() == NetChoice::Host);

    // Drawn within the picture alone, whatever the font's bytes: here every pixel of every glyph.
    std::vector<uint8_t> picture(static_cast<size_t>(NetMenu::kWidth) * NetMenu::kHeight, 7);
    const std::vector<uint8_t> font(6 + 256 * 16, 0xFF);
    menu.draw(picture, font, 8, 16);
    size_t untouched = 0;
    size_t lit = 0;
    for (const uint8_t pixel : picture)
    {
        untouched += pixel == 7 ? 1 : 0;
        lit += pixel == 255 ? 1 : 0;
    }
    CHECK(untouched == 0);
    CHECK(lit > 0);
}
