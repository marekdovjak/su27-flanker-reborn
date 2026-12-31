// The menu's list of missions: files added, their lines filled in one by one, what is shown and in which order; every
// platform.
#include "menu/MissionList.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <initializer_list>
#include <string_view>

using namespace reborn;
using menu::MissionPlace;

namespace
{
// Static: an entry is more than half a kilobyte, a Symbian thread's stack is small.
std::array<menu::MissionEntry, 12> entries;
std::array<uint16_t, 12> shown;

data::MissionSummary summaryOf(data::MissionFileKind kind, std::string_view title, uint32_t minute)
{
    data::MissionSummary summary;

    summary.kind = kind;
    summary.state = data::MissionSummary::State::Sound;
    summary.clock = minute * 60 * 16;

    for (const char c : title)
    {
        summary.titleBytes[summary.titleLength++] = c;
    }

    return summary;
}

bool shows(menu::MissionList& list, const menu::MissionFilter& filter, std::initializer_list<uint16_t> expected)
{
    const std::span<const uint16_t> got = list.show(filter);

    if (got.size() != expected.size())
    {
        return false;
    }

    size_t i = 0;

    for (const uint16_t index : expected)
    {
        if (got[i++] != index)
        {
            return false;
        }
    }

    return true;
}
} // namespace

TEST_CASE("mission list: files added, read one by one, found again")
{
    menu::MissionList list(entries, shown);

    CHECK(list.add(MissionPlace::Game, "MISSION\\T_FREEF.MIS"));
    CHECK(list.add(MissionPlace::Player, "missions/Night one.v2.mis"));
    CHECK(list.add(MissionPlace::Game, "MISSION/AIR1.Trk"));
    CHECK_FALSE(list.add(MissionPlace::Game, "SU27.EXE"));
    CHECK_FALSE(list.add(MissionPlace::Game, "MIS"));
    CHECK(list.leftOut() == 0);
    REQUIRE(list.size() == 3);
    CHECK(list.entry(0).path() == "MISSION/T_FREEF.MIS");
    CHECK(list.entry(0).name() == "T_FREEF");
    CHECK(list.entry(0).training());
    CHECK(list.entry(1).name() == "Night one.v2");
    CHECK_FALSE(list.entry(1).training());
    CHECK(list.entry(2).summary.kind == data::MissionFileKind::Track);

    // Shown by its file's name until it is read, and after when it has no title.
    CHECK(list.entry(1).title() == "Night one.v2");
    REQUIRE(list.nextUnread() == size_t{0});
    list.setSummary(1, summaryOf(data::MissionFileKind::Mission, "Night", 0));
    CHECK(list.entry(1).title() == "Night");
    CHECK(list.nextUnread() == size_t{0});
    list.setSummary(0, summaryOf(data::MissionFileKind::Mission, "", 0));
    CHECK(list.entry(0).title() == "T_FREEF");
    CHECK(list.nextUnread() == size_t{2});
    list.setSummary(2, summaryOf(data::MissionFileKind::Track, "Air", 0));
    CHECK_FALSE(list.nextUnread().has_value());

    CHECK(list.find(MissionPlace::Game, "mission/t_freef.mis") == size_t{0});
    CHECK_FALSE(list.find(MissionPlace::Player, "MISSION/T_FREEF.MIS").has_value());
    list.clear();
    CHECK(list.size() == 0);
    CHECK_FALSE(list.nextUnread().has_value());
    CHECK(list.show({}).empty());
}

TEST_CASE("mission list: what is shown and in which order")
{
    menu::MissionList list(entries, shown);

    struct Made
    {
        MissionPlace place;
        std::string_view path;
        std::string_view title;
        uint32_t minute;
    };

    constexpr std::array<Made, 7> kMade{{
        {MissionPlace::Game, "MISSION/T_CAS.MIS", "strike", 600},
        {MissionPlace::Game, "MISSION/AIR1.MIS", "Bridge at noon", 720},
        {MissionPlace::Player, "missions/mine.mis", "Bridge at night", 1380},
        {MissionPlace::Game, "New/B.MIS", "Strike", 400},
        {MissionPlace::Game, "New/A.MIS", "Strike", 720},
        {MissionPlace::Player, "missions/T_mine.mis", "alone", 0},
        {MissionPlace::Player, "tracks/AIR1-1.TRK", "Bridge at noon", 720},
    }};

    for (size_t i = 0; i < kMade.size(); ++i)
    {
        const Made& made = kMade[i];

        REQUIRE(list.add(made.place, made.path));
        list.setSummary(i, summaryOf(list.entry(i).summary.kind, made.title, made.minute));
    }

    using menu::MissionOrder;
    using menu::MissionOwner;
    constexpr data::MissionFileKind kMission = data::MissionFileKind::Mission;

    // By the title in any case, the same title by its path.
    CHECK(shows(list, {}, {5, 2, 1, 0, 4, 3}));
    CHECK(shows(list, {kMission, MissionOwner::All, MissionOrder::TimeOfDay, ""}, {5, 3, 0, 1, 4, 2}));
    CHECK(shows(list, {kMission, MissionOwner::All, MissionOrder::Folder, ""}, {1, 0, 4, 3, 2, 5}));
    CHECK(shows(list, {data::MissionFileKind::Track, MissionOwner::All, MissionOrder::Title, ""}, {6}));

    // Whose; the player's own T_ file is no training mission.
    CHECK(shows(list, {kMission, MissionOwner::Training, MissionOrder::Title, ""}, {0}));
    CHECK(shows(list, {kMission, MissionOwner::Game, MissionOrder::Title, ""}, {1, 4, 3}));
    CHECK(shows(list, {kMission, MissionOwner::Player, MissionOrder::Title, ""}, {5, 2}));

    // Every word, in the title or the path, in any case.
    CHECK(shows(list, {kMission, MissionOwner::All, MissionOrder::Title, "BRIDGE"}, {2, 1}));
    CHECK(shows(list, {kMission, MissionOwner::All, MissionOrder::Title, "  noon   bri "}, {1}));
    CHECK(shows(list, {kMission, MissionOwner::All, MissionOrder::Title, "new strike"}, {4, 3}));
    CHECK(shows(list, {kMission, MissionOwner::All, MissionOrder::Title, "submarine"}, {}));
    CHECK(list.shown().empty());
}

TEST_CASE("mission list: a full list and a path too long are counted")
{
    menu::MissionList list(std::span<menu::MissionEntry>(entries).first(2), shown);
    std::array<char, menu::MissionEntry::kMaxPath + 1> path{};

    for (char& c : path)
    {
        c = 'x';
    }

    const auto named = [&](size_t length)
    {
        const std::string_view extension = ".mis";

        for (size_t i = 0; i < extension.size(); ++i)
        {
            path[length - extension.size() + i] = extension[i];
        }

        return std::string_view(path.data(), length);
    };

    CHECK_FALSE(list.add(MissionPlace::Player, named(path.size())));
    CHECK(list.leftOut() == 1);
    CHECK(list.add(MissionPlace::Player, named(path.size() - 1)));
    CHECK(list.entry(0).path().size() == menu::MissionEntry::kMaxPath);
    CHECK(list.add(MissionPlace::Game, "a.mis"));
    CHECK_FALSE(list.add(MissionPlace::Game, "b.mis"));
    CHECK(list.leftOut() == 2);
    CHECK(list.size() == 2);
}
