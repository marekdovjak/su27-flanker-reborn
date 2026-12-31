// The texts of TECH.DAT (src/data/TechTexts.h) on files written here, whole, damaged and cut short; every platform.
// The player's own file with REBORN_GAME_DIR: every entry is an object kind's, titled as the original's editor names
// it.
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#endif

#include "data/TechTexts.h"

#include "unit/Test.h"

#include <cstdint>
#include <span>
#include <string_view>

#ifdef REBORN_GAME_DIR_STRING
#include "data/EditorTables.h"

#include <cstdio>
#include <string>
#include <vector>
#endif

using namespace reborn::data;

namespace
{
bool readFrom(TechTexts& texts, std::string_view file)
{
    return texts.read({reinterpret_cast<const uint8_t*>(file.data()), file.size()});
}

constexpr std::string_view kFile = "A line before the first entry\r\n"
                                   "# 12 Red box\r\n"
                                   "Maker:\tA carpenter\r\n"
                                   "\tand a painter\r\n"
                                   "Top speed\r\n"
                                   "  downhill:\t3 km/h\r\n"
                                   "\r\n"
                                   "Weight:\t2 kg\r\n"
                                   "\r\n"
                                   "#  7  Blue box, small \r\n"
                                   "Lid:\tnone\r\n";
} // namespace

TEST_CASE("tech texts: the entries by their kinds, their lines in two columns")
{
    reborn::test::Owned<TechTexts> texts;

    REQUIRE(readFrom(*texts, kFile));
    CHECK(texts->count() == 2);
    CHECK(texts->leftOut() == 0);
    CHECK(texts->of(12).title == "Red box");
    CHECK(texts->of(7).title == "Blue box, small");
    CHECK_FALSE(texts->of(8).isThere());
    CHECK_FALSE(texts->of(0).isThere());
    CHECK_FALSE(texts->of(100000).isThere());

    struct Wanted
    {
        std::string_view label;
        std::string_view value;
        bool deeper;
    };

    constexpr Wanted kLines[] = {{"Maker:", "A carpenter", false},
                                 {"", "and a painter", true},
                                 {"Top speed", "", false},
                                 {"downhill:", "3 km/h", true},
                                 {"", "", false},
                                 {"Weight:", "2 kg", false}};
    std::string_view lines = texts->of(12).lines;
    TechLine line;

    for (const Wanted& wanted : kLines)
    {
        REQUIRE(nextTechLine(lines, line));
        CHECK(line.label == wanted.label);
        CHECK(line.value == wanted.value);
        CHECK(line.deeper == wanted.deeper);
    }

    CHECK_FALSE(nextTechLine(lines, line)); // the empty line before the next head is no line of it
    lines = texts->of(7).lines;
    REQUIRE(nextTechLine(lines, line));
    CHECK(line.value == "none");
    CHECK_FALSE(nextTechLine(lines, line));
}

TEST_CASE("tech texts: a damaged file, one cut anywhere, other lines' ends")
{
    reborn::test::Owned<TechTexts> texts;

    CHECK_FALSE(texts->read({}));
    CHECK_FALSE(readFrom(*texts, "no entry\nat all\n"));
    CHECK_FALSE(readFrom(*texts, "#"));

    // No number, a number no kind has, one that runs into its name, no title, a second one of the same kind.
    REQUIRE(readFrom(*texts, "# Box\nx:\t1\n# 363 Box\n# 99999999999999999999 Box\n# 5x Box\n# 0 Box\n# 6\n"
                             "# 5 First\na:\tb\n# 5 Second\nc:\td\n"));
    CHECK(texts->count() == 1);
    CHECK(texts->leftOut() == 7);
    CHECK(texts->of(5).title == "First");
    CHECK(texts->of(5).lines == "a:\tb");

    // Cut at every byte: what is whole before the cut stays, nothing is read past it.
    for (size_t size = 0; size <= kFile.size(); ++size)
    {
        CAPTURE(size);

        const bool any = readFrom(*texts, kFile.substr(0, size));

        CHECK(any == (texts->count() > 0));

        for (const size_t kind : {size_t{7}, size_t{12}})
        {
            std::string_view lines = texts->of(kind).lines;

            CHECK((lines.empty() || lines.data() + lines.size() <= kFile.data() + size));

            TechLine line;
            size_t count = 0;

            while (nextTechLine(lines, line))
            {
                ++count;
            }

            CHECK(count <= 6);
        }
    }

    REQUIRE(readFrom(*texts, "# 1 One\na:\t1\r\r# 2 Two\rb:\t2"));
    CHECK(texts->of(1).lines == "a:\t1");
    CHECK(texts->of(2).lines == "b:\t2");
}

#ifdef REBORN_GAME_DIR_STRING
namespace
{
std::vector<uint8_t> gameFile(const char* name)
{
    std::vector<uint8_t> bytes(4 * 1024 * 1024);
    std::FILE* file = std::fopen((std::string(REBORN_GAME_DIR_STRING) + "/" + name).c_str(), "rb");

    bytes.resize(file == nullptr ? 0 : std::fread(bytes.data(), 1, bytes.size(), file));

    if (file != nullptr)
    {
        std::fclose(file);
    }

    return bytes;
}
} // namespace

TEST_CASE("tech texts (game): every entry of the player's TECH.DAT belongs to a kind the editor's table names")
{
    const std::vector<uint8_t> file = gameFile("TECH.DAT");
    const std::vector<uint8_t> exe = gameFile("SU27.EXE");
    reborn::test::Owned<TechTexts> texts;

    REQUIRE(texts->read(file));
    CHECK(texts->count() == 144);
    CHECK(texts->leftOut() == 0);

    reborn::test::Owned<EditorObjectTable> objects;

    REQUIRE(readEditorObjects(exe, *objects));

    size_t unnamed = 0;
    size_t shownWithout = 0;
    size_t onlyTitles = 0;

    for (size_t kind = 1; kind < kObjectKinds; ++kind)
    {
        CAPTURE(kind);

        const TechText& text = texts->of(kind);
        const EditorObject& object = (*objects)[kind];

        shownWithout += (object.part & kPartShown) != 0 && !text.isThere() ? 1u : 0u;

        if (!text.isThere())
        {
            continue;
        }

        unnamed += object.nameText().empty() ? 1u : 0u;

        std::string_view lines = text.lines;
        TechLine line;
        size_t count = 0;

        while (nextTechLine(lines, line))
        {
            ++count;
        }

        onlyTitles += count == 0 ? 1u : 0u;
    }

    CHECK(unnamed == 3);      // 82, 83 and 206: the pods the editor's table has no name for
    CHECK(shownWithout == 2); // 207 and 211: the jammers' pods
    CHECK(onlyTitles == 9);   // 152..160: the cars and the trucks
}
#endif
