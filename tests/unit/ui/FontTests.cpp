// The menu's letters (src/ui/Font.h, .claude/docs/ui.md "The letters"): UTF-8, widths, lines broken at the spaces, a
// drawing for every letter the game's texts and a player's names need, the letters' picture.
#include "ui/Font.h"
#include "ui/GlyphAtlas.h"

#include "unit/TestStd.h"

#include <array>
#include <cstdint>
#include <string_view>

using namespace reborn::ui;
namespace test = reborn::test;

TEST_CASE("ui letters: UTF-8 forwards and backwards")
{
    std::string_view text = "a\u010D\u20AC\U0001F600z";

    CHECK(nextLetter(text) == U'a');
    CHECK(nextLetter(text) == U'\u010D');
    CHECK(nextLetter(text) == U'\u20AC');
    CHECK(nextLetter(text) == U'\U0001F600');
    CHECK(nextLetter(text) == U'z');
    CHECK(nextLetter(text) == 0);

    // Bytes that are no letter each give one sign and never stop the reading.
    std::string_view bad = "\xC4x\xFF\xE2\x82";

    CHECK(nextLetter(bad) == U'\uFFFD');
    CHECK(nextLetter(bad) == U'x');
    CHECK(nextLetter(bad) == U'\uFFFD');
    CHECK(nextLetter(bad) == U'\uFFFD');
    CHECK(nextLetter(bad) == U'\uFFFD');
    CHECK(bad.empty());

    const std::string_view word = "\u010Daj";

    CHECK(letterAfter(word, 0) == 2);
    CHECK(letterAfter(word, 4) == 4);
    CHECK(letterBefore(word, 2) == 0);
    CHECK(letterBefore(word, 4) == 3);
    CHECK(letterBefore(word, 0) == 0);
}

TEST_CASE("ui letters: every one that is written has its drawing")
{
    std::array<GlyphLine, kMaxGlyphLines> lines{};
    std::array<GlyphLine, kMaxGlyphLines> none{};
    const size_t noneCount = glyphLines(U'\u4E00', none); // a letter that has none: the box

    REQUIRE(noneCount == 4);

    const auto drawn = [&](char32_t letter)
    {
        const size_t count = glyphLines(letter, lines);

        CAPTURE(static_cast<uint32_t>(letter));
        CHECK(count > 0);
        CHECK(count < kMaxGlyphLines);
        CHECK(glyphAdvance(letter) > 0.1f);

        bool box = count == noneCount;

        for (size_t i = 0; i < count; ++i)
        {
            const GlyphLine& line = lines[i];

            box = box && line.x0 == none[i].x0 && line.y0 == none[i].y0 && line.x1 == none[i].x1;

            for (const float y : {line.y0, line.y1})
            {
                CHECK(y <= kFontAbove);
                CHECK(y >= -kFontBelow);
            }
        }

        CHECK_FALSE(box);
    };

    for (char32_t letter = U'!'; letter <= U'~'; ++letter)
    {
        drawn(letter);
    }

    for (const char32_t letter : std::u32string_view(U"ÀÁÂÃÄÅÆÇÈÉÊËÌÍÎÏÐÑÒÓÔÕÖ×ØÙÚÛÜÝÞßàáâãäåæçèéêëìíîïðñòóôõö÷øùúûüýþÿ"
                                                     U"ĄąĆćČčĎďĐđĘęĚěĞğĹĺĽľŁłŃńŇňŐőŔŕŘřŚśŞşŠšŤťŮůŰűŹźŻż"
                                                     U"Žž·°±§£€–—−‹›«»‘’‚“”„…•"))
    {
        drawn(letter);
    }

    CHECK(glyphLines(U' ', lines) == 0);
}

TEST_CASE("ui letters: widths, digits all as wide, the part that fits")
{
    for (char32_t digit = U'1'; digit <= U'9'; ++digit)
    {
        CHECK(glyphAdvance(digit) == glyphAdvance(U'0'));
    }

    CHECK(textWidth("", 20.0f) == 0.0f);
    CHECK(textWidth("MISSIONS", 40.0f) == test::Approx(2.0f * textWidth("MISSIONS", 20.0f)));

    const std::string_view text = "\u010Ca\u010Ca";

    CHECK(textFitting(text, 20.0f, 1000.0f) == text.size());
    CHECK(textFitting(text, 20.0f, textWidth("\u010C", 20.0f) + 0.1f) == 2); // never half a letter
    CHECK(textFitting(text, 20.0f, 1.0f) == 0);
}

TEST_CASE("ui letters: a text in lines")
{
    const auto lines = [](std::string_view text, float width)
    {
        test::Vector<test::String> all;

        for (size_t at = 0; at < text.size();)
        {
            size_t next = 0;
            const size_t length = lineOfText(text.substr(at), 10.0f, width, next);

            CHECK(next > 0);
            next = next > 0 ? next : 1;
            CHECK(textWidth(text.substr(at, length), 10.0f) <= width + 0.01f);
            all.emplace_back(text.substr(at, length));
            at += next;
        }

        return all;
    };

    const float width = textWidth("Take off and", 10.0f) + 0.1f;

    CHECK(lines("Take off and turn\n\nleft", width) == test::Vector<test::String>{"Take off and", "turn", "", "left"});
    CHECK(lines("one", 500.0f) == test::Vector<test::String>{"one"});

    // A word longer than the line is cut, and nothing of it is lost.
    test::String joined;

    for (const test::String& line : lines("WWWWWWWWWWWWWWWWWWWWWWWW", width))
    {
        joined += line;
    }

    CHECK(joined == "WWWWWWWWWWWWWWWWWWWWWWWW");
}

TEST_CASE("ui letters: the picture of a letter, kept, and full")
{
    test::Vector<uint8_t> pixels(128 * 128, 77);
    const auto atlas = test::make_unique<GlyphAtlas>(pixels, 128);

    CHECK(pixels[0] == 0);

    int32_t first = 0;
    int32_t last = 0;

    atlas->takeChanged(first, last);
    CHECK(last - first == 128);

    GlyphAtlas::Glyph glyph;

    REQUIRE(atlas->find(U'I', 40.0f, Weight::Bold, 0, glyph));
    atlas->takeChanged(first, last);
    CHECK(first == glyph.y);
    CHECK(last == glyph.y + glyph.height);

    // The stroke's middle is full and it stands on the line: from the capital's height to the pen's row.
    double all = 0.0;
    int32_t top = glyph.height;
    int32_t bottom = 0;

    for (int32_t y = 0; y < glyph.height; ++y)
    {
        for (int32_t x = 0; x < glyph.width; ++x)
        {
            const uint8_t share = pixels[static_cast<size_t>((glyph.y + y) * 128 + glyph.x + x)];

            all += share / 255.0;
            top = share > 127 && y < top ? y : top;
            bottom = share > 127 ? y : bottom;
        }
    }

    const double wide = 2.0 * strokeHalf(Weight::Bold) * 40.0;
    const double high = 14.0 * 0.0452 * 40.0;

    CHECK(all == test::Approx(wide * high + 3.14159 * wide * wide / 4.0).epsilon(0.03));
    CHECK(bottom - top + 1 == test::Approx(high + wide).epsilon(0.08));

    GlyphAtlas::Glyph again;

    REQUIRE(atlas->find(U'I', 40.0f, Weight::Bold, 0, again));
    CHECK(again.x == glyph.x);
    CHECK(again.y == glyph.y);
    atlas->takeChanged(first, last);
    CHECK(first == last);
    REQUIRE(atlas->find(U'I', 40.0f, Weight::Regular, 0, again));
    CHECK((again.x != glyph.x || again.y != glyph.y));

    bool full = false;

    for (char32_t letter = U'A'; letter <= U'z' && !full; ++letter)
    {
        full = !atlas->find(letter, 40.0f, Weight::Regular, 1, again);
    }

    CHECK(full);
    atlas->clear();
    CHECK(atlas->find(U'W', 40.0f, Weight::Regular, 1, again));
}
