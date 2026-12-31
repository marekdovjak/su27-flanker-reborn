// The name a file from another device gets here (src/data/SharedFile.h, .claude/docs/sharing.md "What is kept").
#include "data/SharedFile.h"
#include "unit/Test.h"

#include <array>
#include <string_view>

using namespace reborn;
using data::MissionFileKind;
using data::safeFileName;

namespace
{
bool gives(std::string_view sent, std::string_view name)
{
    return safeFileName(sent, MissionFileKind::Mission).name() == name;
}
} // namespace

TEST_CASE("shared file: a plain name stays, its extension is the kind's")
{
    CHECK(gives("DAWN.MIS", "DAWN.MIS"));
    CHECK(gives("dawn patrol-2.mis", "dawn patrol-2.MIS"));
    CHECK(gives("WES'S (old)_1.MIS", "WES'S (old)_1.MIS"));
    CHECK(safeFileName("DAWN-1.TRK", MissionFileKind::Track).name() == "DAWN-1.TRK");
    CHECK(safeFileName("DAWN-1.TRK", MissionFileKind::Track).stem() == "DAWN-1");
    CHECK(safeFileName("DAWN.MIS", MissionFileKind::Track).name() == "DAWN.TRK");
    CHECK(gives("DAWN", "DAWN.MIS"));
    CHECK(gives("setup.exe", "setup.MIS"));
}

TEST_CASE("shared file: no folder of the sent name is left")
{
    CHECK(gives("../../Windows/system.mis", "system.MIS"));
    CHECK(gives("..\\..\\start\\run.MIS", "run.MIS"));
    CHECK(gives("C:evil.MIS", "evil.MIS"));
    CHECK(gives("C:\\evil.MIS", "evil.MIS"));
    CHECK(gives("/etc/passwd", "passwd.MIS"));
    CHECK(gives("a.MIS:stream", "stream.MIS"));
    CHECK(gives("folder/", "SHARED.MIS"));
    CHECK(gives("..", "SHARED.MIS"));
    CHECK(gives(".", "SHARED.MIS"));
    CHECK(gives("", "SHARED.MIS"));
    CHECK(gives(".hidden", "SHARED.MIS"));
    CHECK(gives("...a.MIS", "___a.MIS"));
}

TEST_CASE("shared file: no name a system keeps for itself, no sign it does not take")
{
    CHECK(gives("CON.MIS", "CON_.MIS"));
    CHECK(gives("con", "con_.MIS"));
    CHECK(gives("Nul.x", "Nul_.MIS"));
    CHECK(gives("COM1.MIS", "COM1_.MIS"));
    CHECK(gives("lpt9.MIS", "lpt9_.MIS"));
    CHECK(gives("COM10.MIS", "COM10.MIS"));
    CHECK(gives("con.a.MIS", "con_a.MIS"));
    CHECK(gives("aux .MIS", "aux_.MIS")); // the space at the end goes first
    CHECK(gives("a*b?c\"d<e>f|g.MIS", "a_b_c_d_e_f_g.MIS"));
    CHECK(gives(std::string_view("a\0b\n\x7F.MIS", 9), "a_b__.MIS"));
    CHECK(gives("  dawn  .MIS", "dawn.MIS"));
    CHECK(gives("   .MIS", "SHARED.MIS"));
    CHECK(gives("---.MIS", "SHARED.MIS"));

    // "Môj let": a letter of two bytes is one sign.
    CHECK(gives("M\xC3\xB4j let.MIS", "M_j let.MIS"));
    CHECK(gives("\xC4\x8D\xC5\xA1.MIS", "SHARED.MIS"));
    CHECK(gives("\xFF\x80\x80.MIS", "SHARED.MIS"));
}

TEST_CASE("shared file: a long name is cut, every byte gives a name of plain signs")
{
    std::array<char, 200> bytes{};

    for (char& byte : bytes)
    {
        byte = 'A';
    }

    const std::string_view whole{bytes.data(), bytes.size()};

    CHECK(safeFileName(whole, MissionFileKind::Track).name().size() == data::SafeFileName::kMostStem + 4);
    bytes[47] = ' '; // the last one kept
    CHECK(safeFileName(whole, MissionFileKind::Track).name().size() == data::SafeFileName::kMostStem + 3);

    for (int first = 0; first < 256; ++first)
    {
        const std::array<char, 3> name{static_cast<char>(first), 'b', static_cast<char>(255 - first)};
        const data::SafeFileName safe = safeFileName({name.data(), name.size()}, MissionFileKind::Mission);
        bool plain = safe.stem().size() >= 1;

        for (const char c : safe.stem())
        {
            plain = plain && ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == ' ' ||
                              c == '-' || c == '_' || c == '(' || c == ')' || c == '\'');
        }

        CHECK(plain);
        CHECK(safe.stem().back() != ' ');
    }
}
