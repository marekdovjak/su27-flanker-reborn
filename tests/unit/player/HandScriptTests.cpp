// The checks' scripted hand (HandScript.h; .claude/docs/player.md "A script's hand"): its lines read, its events by the
// clock.
#include "HandScript.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace reborn;
using player::Hands;
using player::HandScript;
using player::Input;

namespace
{
// Everything given at a moment.
std::vector<Input> at(HandScript& hand, Hands hands, uint32_t ms, std::string* picture = nullptr)
{
    std::vector<Input> all;

    for (Input input{};;)
    {
        const HandScript::Given given = hand.next(hands, ms, input);

        if (given == HandScript::Given::Nothing)
        {
            return all;
        }

        if (given == HandScript::Given::Picture)
        {
            REQUIRE(picture != nullptr);
            *picture = hand.name();
        }
        else
        {
            all.push_back(input);
        }

        REQUIRE(all.size() < 16);
    }
}
} // namespace

TEST_CASE("hand script: a tap in the menu, then two fingers in a flight")
{
    HandScript hand;

    REQUIRE(hand.open("# a comment\n"
                      "menu\r\n"
                      "100 tap 320 180   # the button\n"
                      "\n"
                      "200 picture first\n"
                      "flight\n"
                      "1000 finger 0 300 100 200 100 100\n"
                      "1000 finger 1 340 100 440 100 100\n"
                      "1200 key 0x55 'u' 0x20\n"
                      "1300 leave\n") == 0);
    CHECK(hand.count() == 8);
    CHECK(at(hand, Hands::Flight, 5000).empty()); // the menu first
    CHECK(at(hand, Hands::Menu, 7000).empty());

    std::vector<Input> given = at(hand, Hands::Menu, 7100);

    REQUIRE(given.size() == 1);
    CHECK(given[0].kind == Input::Kind::FingerDown);
    CHECK(given[0].x == 320);
    CHECK(given[0].y == 180);
    given = at(hand, Hands::Menu, 7190);
    REQUIRE(given.size() == 1);
    CHECK(given[0].kind == Input::Kind::FingerUp);

    std::string picture;

    CHECK(at(hand, Hands::Menu, 7200, &picture).empty());
    CHECK(picture == "first");

    // The flight's times count from its being there.
    CHECK(at(hand, Hands::Menu, 9000).empty());
    CHECK(at(hand, Hands::Watch, 20000).empty());
    given = at(hand, Hands::Watch, 21000);
    REQUIRE(given.size() == 2);
    CHECK(given[0].finger == 0);
    CHECK(given[1].finger == 1);
    given = at(hand, Hands::Watch, 21050);
    REQUIRE(given.size() == 2);
    CHECK(given[0].kind == Input::Kind::FingerMove);
    CHECK(given[0].x == 250);
    CHECK(given[1].x == 390);
    given = at(hand, Hands::Watch, 21100);
    REQUIRE(given.size() == 2);
    CHECK(given[0].kind == Input::Kind::FingerUp);
    CHECK(given[0].x == 200);
    CHECK(given[1].x == 440);
    given = at(hand, Hands::Watch, 21200);
    REQUIRE(given.size() == 2);
    CHECK(given[0].kind == Input::Kind::KeyDown);
    CHECK(given[1].kind == Input::Kind::KeyCharacter);
    CHECK(given[1].code == 'u');
    CHECK(given[1].scan == 0x55);
    CHECK(given[1].modifiers == 0x20);
    given = at(hand, Hands::Watch, 21300);
    REQUIRE(given.size() == 2);
    CHECK(given[0].kind == Input::Kind::KeyUp);
    CHECK(given[1].kind == Input::Kind::Leave);
    CHECK(at(hand, Hands::Watch, 30000).empty());
}

TEST_CASE("hand script: another window in front for a while, once")
{
    HandScript hand;
    Input input{};

    REQUIRE(hand.open("flight\n500 away 3000\n") == 0);
    CHECK(hand.next(Hands::Flight, 1000, input) == HandScript::Given::Nothing);
    CHECK(hand.next(Hands::Flight, 1499, input) == HandScript::Given::Nothing);
    CHECK(hand.next(Hands::Flight, 1500, input) == HandScript::Given::Away);
    CHECK(input.code == 3000);
    CHECK(hand.next(Hands::Flight, 1600, input) == HandScript::Given::Nothing);
    CHECK(hand.open("menu\n500 away\n") == 2);
}

TEST_CASE("hand script: a line that cannot be read is named")
{
    HandScript hand;

    CHECK(hand.open("menu\n100 tap 320\n") == 2);
    CHECK(hand.count() == 0);
    CHECK(hand.open("100 tap 1 1\n") == 1); // nothing says what the time counts from
    CHECK(hand.open("menu\n100 dance\n") == 2);
}
