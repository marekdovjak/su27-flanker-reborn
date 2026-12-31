// The start menu's pages (src/menu/Menu.h, .claude/docs/menu.md "The pages") used by made input, on made entries: what
// each asks the application to do, what is chosen after going away and back, what a damaged or a missing mission says.
#include "menu/Menu.h"

#include "unit/TestStd.h"

#include <array>
#include <initializer_list>
#include <span>
#include <string_view>
#include <utility>

using namespace reborn;
using menu::Menu;
using menu::MenuAction;
using menu::MenuPage;
using menu::MissionPlace;
using Kind = ui::Input::Kind;

namespace
{

data::MissionSummary summary(data::MissionFileKind kind, std::string_view title, uint32_t minute, uint8_t aircraft)
{
    data::MissionSummary s;

    s.kind = kind;
    s.state = data::MissionSummary::State::Sound;
    s.titleLength = static_cast<uint16_t>(title.size());

    for (size_t i = 0; i < title.size(); ++i)
    {
        s.titleBytes[i] = title[i];
    }

    s.clock = minute * 960;
    s.side = 1;
    s.playerAircraft = aircraft;
    s.wind = 3;
    s.trackSteps = kind == data::MissionFileKind::Track ? 16 * 125 : 0;

    return s;
}

struct Program
{
    test::Vector<menu::MissionEntry> entries = test::Vector<menu::MissionEntry>(64);
    test::Vector<uint16_t> shown = test::Vector<uint16_t>(64);
    menu::MissionList list{entries, shown};
    test::Vector<ui::Shape> shapes = test::Vector<ui::Shape>(16384);
    ui::Canvas canvas{shapes};
    test::Vector<char> spoken = test::Vector<char>(65536);
    ui::Ui ui{canvas, spoken};
    test::UniquePtr<Menu> menu;
    MenuAction action;
    uint64_t now = 1000;

    explicit Program(const menu::MenuFacts& facts = {true, false, "1.2.3"}, const ui::Area& area = {})
    {
        menu = test::make_unique<Menu>(list, facts);
        menu->setArea(ui, area);
        fill();
        send({});
    }

    // As findMissions and readMissions make them.
    void fill()
    {
        using data::MissionFileKind;

        menu->keepChosen();
        list.clear();
        list.add(MissionPlace::Player, "missions/MY.MIS");
        list.add(MissionPlace::Player, "tracks/DAWN-1.TRK");
        list.add(MissionPlace::Game, "MISSION/AIR1.TRK");
        list.add(MissionPlace::Game, "MISSION/BAD.MIS");
        list.add(MissionPlace::Game, "MISSION/DAWN.MIS");
        list.add(MissionPlace::Game, "MISSION/T_FREEF.MIS");
        list.add(MissionPlace::Game, "MISSION/T_LAND.MIS");
        list.setSummary(0, summary(MissionFileKind::Mission, "My own", 60, 1));
        list.setSummary(1, summary(MissionFileKind::Track, "Dawn patrol", 400, 2));
        list.setSummary(2, summary(MissionFileKind::Track, "Air show", 720, 1));

        data::MissionSummary bad;

        bad.missionError = data::MissionError::TextCutShort;
        list.setSummary(3, bad);
        list.setSummary(4, summary(MissionFileKind::Mission, "Dawn patrol", 400, 2));
        list.setSummary(5, summary(MissionFileKind::Mission, "Free flight", 770, 1));
        list.setSummary(6, summary(MissionFileKind::Mission, "Landing", 90, 1));
        menu->findChosen();
    }

    void send(const ui::Input& input)
    {
        ui.begin(input, now);

        const MenuAction asked = menu->build(ui);

        ui.end();
        action = asked;
        CHECK(canvas.leftOut() == 0);
    }

    MenuAction key(Kind kind)
    {
        ui::Input input;

        input.kind = kind;
        send(input);

        return action;
    }

    MenuAction go(ui::Direction direction)
    {
        ui::Input input;

        input.kind = Kind::Go;
        input.direction = direction;
        send(input);

        return action;
    }

    MenuAction tap(std::string_view name)
    {
        CAPTURE(test::String(name));
        now += 2000;
        send({}); // the page as it is now

        ui::Box box;

        CHECK(ui.find(name, box));

        ui::Input input;

        ui.toPixels(box.x + box.w / 2.0f, box.y + box.h / 2.0f, input.x, input.y);
        input.kind = Kind::Down;
        send(input);
        input.kind = Kind::Up;
        send(input);

        return action;
    }

    bool says(std::string_view text)
    {
        send({});
        return ui.spoken().find(text) != std::string_view::npos;
    }

    bool has(std::string_view name)
    {
        send({});

        ui::Box box;

        return ui.find(name, box);
    }
};

} // namespace

TEST_CASE("menu: the first start, the mission flown last, one that is gone")
{
    Program p;

    CHECK(p.says("FIRST FLIGHT"));
    CHECK(p.says("Free flight  \u00B7  12:50  \u00B7  Su-27 \u00D7 1"));
    CHECK(p.says("version 1.2.3"));

    // Enter alone, without looking for anything, is the first flight.
    MenuAction action = p.key(Kind::Press);

    CHECK(action.what == MenuAction::What::Fly);
    CHECK(action.entry == 5);
    p.menu->setLast(4);
    CHECK(p.says("CONTINUE"));
    CHECK(p.says("Dawn patrol  \u00B7  06:40  \u00B7  Su-27 \u00D7 2"));
    action = p.tap("continue");
    CHECK(action.what == MenuAction::What::Fly);
    CHECK(action.entry == 4);
    p.menu->setLast(Menu::kNone, "The mission flown last is no longer there: missions/OLD.MIS");
    CHECK(p.says("no longer there: missions/OLD.MIS"));
    CHECK(p.says("FIRST FLIGHT"));
    CHECK(p.tap("quit").what == MenuAction::What::Quit);

    // Escape on the first page ends nothing.
    CHECK(p.key(Kind::Back).what == MenuAction::What::Nothing);
    CHECK(p.menu->page() == MenuPage::Start);

    Program pad({false, true, "1.2.3"}, {2360, 1640, 2.0f, 0, 48, 0, 40});

    CHECK_FALSE(pad.has("quit"));

    ui::Box box;

    REQUIRE(pad.ui.find("missions", box));
    CHECK(box.h * pad.ui.unit() / 2.0f >= ui::Ui::kFinger); // a finger's size on the display
}

TEST_CASE("menu: an empty list offers nothing to fly")
{
    Program p;

    p.list.clear();
    p.menu->listChanged();
    CHECK_FALSE(p.has("continue"));
    CHECK(p.key(Kind::Press).what == MenuAction::What::Nothing);
    p.tap("missions");
    CHECK(p.says("Nothing here"));
    CHECK_FALSE(p.has("fly"));
    p.tap("whose");
    p.key(Kind::Back);
    CHECK(p.menu->page() == MenuPage::Start);
}

TEST_CASE("menu: a mission chosen and flown, the page left and opened again on the same line")
{
    Program p;

    p.tap("missions");
    CHECK(p.menu->page() == MenuPage::Missions);
    CHECK(p.says("NAME"));
    CHECK(p.says("Landing"));
    CHECK_FALSE(p.says("Air show")); // a recording

    // By the title: BAD, Dawn patrol, Free flight, Landing, My own. The arrows go in the list at once.
    CHECK(p.menu->chosen() == 3);
    p.go(ui::Direction::Down);
    CHECK(p.menu->chosen() == 4);
    REQUIRE(p.menu->wantedBriefing().has_value());
    CHECK(*p.menu->wantedBriefing() == 4);
    p.menu->setBriefing(4, "Two aircraft take off before sunrise.");
    CHECK_FALSE(p.menu->wantedBriefing().has_value());
    CHECK(p.says("Two aircraft take off"));
    CHECK(p.says("06:40  \u00B7  clear, light wind  \u00B7  Russia"));
    CHECK(p.says("MISSION/DAWN.MIS"));

    MenuAction action = p.tap("fly");

    CHECK(action.what == MenuAction::What::Fly);
    CHECK(action.entry == 4);

    // After the flight the files are found again, one more before it: the same mission is chosen.
    p.menu->keepChosen();
    p.list.clear();
    p.list.add(MissionPlace::Player, "missions/NEW.MIS");
    p.list.add(MissionPlace::Player, "missions/MY.MIS");
    p.list.add(MissionPlace::Game, "MISSION/DAWN.MIS");
    p.menu->findChosen();
    p.menu->listChanged();
    p.send({});
    CHECK(p.menu->page() == MenuPage::Missions);
    CHECK(p.menu->chosen() == 2);

    p.fill();
    p.tap("back");
    CHECK(p.menu->page() == MenuPage::Start);
    CHECK(p.key(Kind::Press).what == MenuAction::What::Nothing); // the keys are where he came from
    CHECK(p.menu->page() == MenuPage::Missions);
    action = p.key(Kind::Press); // Enter in the list flies
    CHECK(action.what == MenuAction::What::Fly);
}

TEST_CASE("menu: while the files are read again the same line stays chosen and in view, also in a search")
{
    // Forty missions whose titles come in the other order than their files' names, as the files are found: not read
    // yet.
    constexpr int kCount = 40;

    const auto name = [](int i)
    {
        test::String text = "MISSION/M";

        return text + static_cast<char>('0' + i / 10) + static_cast<char>('0' + i % 10) + ".MIS";
    };

    Program p;

    const auto find = [&]()
    {
        p.menu->keepChosen();
        p.list.clear();

        for (int i = 0; i < kCount; ++i)
        {
            p.list.add(MissionPlace::Game, name(i));
        }

        p.menu->findChosen();
        p.menu->listChanged();
    };

    const auto read = [&](int from, int to)
    {
        for (int i = from; i < to; ++i)
        {
            test::String title = "Title ";

            title += static_cast<char>('0' + (kCount - 1 - i) / 10);
            title += static_cast<char>('0' + (kCount - 1 - i) % 10);
            p.list.setSummary(static_cast<size_t>(i), summary(data::MissionFileKind::Mission, title, 60, 1));
        }

        p.menu->listChanged();
        p.send({});
    };

    const auto entry = [&]()
    { return p.menu->chosen() < p.list.size() ? p.list.entry(p.menu->chosen()).path() : std::string_view("none"); };

    // The row of that title is among those drawn.
    const auto seen = [&](std::string_view title)
    {
        p.send({});

        test::String line = "\n";

        line += title;
        line += "\n";

        return p.ui.spoken().find(line) != std::string_view::npos;
    };

    find();
    read(0, kCount);
    p.tap("missions");
    p.menu->choose(5); // the last but five by its title, the sixth by its file
    CHECK(entry() == "MISSION/M05.MIS");
    CHECK(seen("Title 34"));

    find();
    CHECK(seen("M05"));
    read(0, 20);
    CHECK(entry() == "MISSION/M05.MIS");
    CHECK(seen("Title 34"));
    read(20, kCount);
    CHECK(entry() == "MISSION/M05.MIS");
    CHECK(seen("Title 34"));

    // Once the person moves the list meanwhile, it stays where it was put.
    find();
    p.send({});

    ui::Box list;

    REQUIRE(p.ui.find("missions-list", list));

    ui::Input wheel;

    wheel.kind = Kind::Wheel;
    wheel.amount = 100.0f;
    p.ui.toPixels(list.x + 40.0f, list.y + 40.0f, wheel.x, wheel.y);
    p.send(wheel);
    read(0, kCount);
    CHECK(entry() == "MISSION/M05.MIS");
    CHECK_FALSE(seen("Title 34"));

    // With nothing chosen before it stays at its beginning, however the first line moves.
    p.list.clear();
    p.menu->keepChosen();
    find();
    p.send({});
    CHECK(entry() == "MISSION/M00.MIS");
    read(0, kCount);
    CHECK(seen("Title 00"));

    // A search that only the titles have.
    p.tap("search");

    ui::Input typed;

    typed.kind = Kind::Text;
    typed.text = "title 3";
    p.send(typed);
    p.menu->choose(3); // "Title 36", not the first of those
    p.send({});
    CHECK(entry() == "MISSION/M03.MIS");
    find();
    p.send({});
    CHECK(entry() == "MISSION/M03.MIS");
    read(4, kCount);
    CHECK(entry() == "MISSION/M03.MIS"); // still not read
    read(0, 4);
    CHECK(entry() == "MISSION/M03.MIS");
    CHECK(seen("Title 36"));

    // One that is read and does not have the words gives way to the first that has them.
    typed.text = "0";
    p.send(typed);
    CHECK(entry() == "MISSION/M30.MIS");
}

TEST_CASE("menu: missions of the same title are told apart by their files")
{
    Program p;

    p.list.add(MissionPlace::Game, "New missions/STRIKE/DAWN_8.MIS");
    p.list.add(MissionPlace::Game, "New missions/A/COPY.MIS");
    p.list.add(MissionPlace::Game, "New missions/B/COPY.MIS");
    p.list.setSummary(7, summary(data::MissionFileKind::Mission, "Dawn patrol", 400, 2));
    p.list.setSummary(8, summary(data::MissionFileKind::Mission, "Copy", 400, 2));
    p.list.setSummary(9, summary(data::MissionFileKind::Mission, "Copy", 400, 2));
    p.menu->listChanged();
    p.tap("missions");
    CHECK(p.says("\nDAWN.MIS\n"));
    CHECK(p.says("\nDAWN_8.MIS\n"));
    CHECK(p.says("\nNew missions/A/COPY.MIS\n")); // the files' names are the same too
    CHECK(p.says("\nNew missions/B/COPY.MIS\n"));
    CHECK_FALSE(p.says("\nT_LAND.MIS\n")); // the only Landing
}

TEST_CASE("menu: a damaged mission says why and cannot be flown")
{
    Program p;

    p.tap("missions");
    CHECK(p.says("damaged"));
    CHECK(p.menu->chosen() == 3);
    CHECK(p.says("This file cannot be flown"));
    CHECK_FALSE(p.has("fly"));
    CHECK(p.key(Kind::Press).what == MenuAction::What::Nothing);
}

TEST_CASE("menu: whose missions, the search, the order")
{
    Program p;

    p.tap("missions");
    p.tap("search");

    ui::Input typed;

    typed.kind = Kind::Text;
    typed.text = "land";
    p.send(typed);
    CHECK(p.menu->chosen() == 6);
    CHECK_FALSE(p.says("Dawn patrol"));
    p.key(Kind::Press); // Enter: into the list
    CHECK(p.key(Kind::Press).what == MenuAction::What::Fly);
    p.tap("search");
    p.key(Kind::SelectAll);
    typed.text = "nothing like this";
    p.send(typed);
    CHECK(p.says("Nothing found"));
    CHECK_FALSE(p.has("fly"));
    p.tap("clear-search");
    CHECK_FALSE(p.has("clear-search"));
    CHECK(p.list.shown().size() == 5);

    // The element "whose" by the keys: training missions.
    p.ui.focus("whose");
    p.go(ui::Direction::Right);
    CHECK(p.list.shown().size() == 2);
    p.go(ui::Direction::Right);
    p.go(ui::Direction::Right);
    CHECK(p.list.shown().size() == 1);
    CHECK(p.menu->chosen() == 0);
    p.key(Kind::Press); // round to all of them
    CHECK(p.list.shown().size() == 5);
    CHECK(p.menu->chosen() == 0); // still the one chosen
    p.tap("by-time");
    p.send({});
    CHECK(p.list.shown()[1] == 0); // 01:00 after the damaged one at 00:00
    CHECK(p.menu->chosen() == 0);
}

TEST_CASE("menu: the recordings, played")
{
    Program p;

    p.tap("recordings");
    CHECK(p.says("RECORDINGS"));
    CHECK(p.says("DAWN-1.TRK"));
    CHECK(p.says("2 min 05 s"));
    CHECK_FALSE(p.says("Landing"));

    const MenuAction action = p.tap("play");

    CHECK(action.what == MenuAction::What::Fly);
    CHECK(action.entry == 2); // Air show, the first by its title
    p.ui.focus("whose");
    p.go(ui::Direction::Right);
    p.go(ui::Direction::Right);
    CHECK(p.list.shown().size() == 1);
    CHECK(p.menu->chosen() == 1);
}

TEST_CASE("menu: after a flight")
{
    Program p;

    p.menu->choose(4);
    p.menu->open(MenuPage::After);
    CHECK(p.says("Dawn patrol"));
    CHECK(p.says("The flight has ended"));
    CHECK_FALSE(p.has("watch"));

    MenuAction action = p.key(Kind::Press); // the keys are on Fly again

    CHECK(action.what == MenuAction::What::Fly);
    CHECK(action.entry == 4);
    CHECK(p.says("DEBRIEFING"));
    CHECK_FALSE(p.has("debriefing")); // grey: the flight left none

    p.menu->setRecording(1);
    CHECK(p.says("Recorded as DAWN-1.TRK  \u00B7  2 min 05 s"));
    action = p.tap("watch");
    CHECK(action.what == MenuAction::What::Fly);
    CHECK(action.entry == 1);
    p.key(Kind::Back);
    CHECK(p.menu->page() == MenuPage::Missions);
    CHECK(p.menu->chosen() == 4);

    // The mission went meanwhile: the list.
    p.menu->open(MenuPage::After);
    p.menu->keepChosen();
    p.list.clear();
    p.menu->findChosen();
    p.send({});
    CHECK(p.menu->page() == MenuPage::Missions);
}

namespace
{
// A flight over Ukraine: a MiG-29 shot down, a house and a tank hit from the ground's side, then the player's end.
struct Flown
{
    test::UniquePtr<menu::FlownFlight> flight = test::make_unique<menu::FlownFlight>();
    test::Vector<data::DebriefingEvent> events;

    static constexpr uint32_t kStart = 16 * (6 * 3600 + 40 * 60); // 06:40

    void name(uint16_t kind, std::string_view text, uint8_t places)
    {
        for (size_t i = 0; i < text.size(); ++i)
        {
            flight->names[kind].name[i] = text[i];
        }

        flight->names[kind].places = places;
    }

    void add(uint32_t second, int what, uint16_t side, uint16_t objectClass, uint16_t kind, uint16_t id, uint16_t value)
    {
        events.push_back({kStart + 16 * second, static_cast<uint16_t>(what), side, objectClass, kind, id, value});
    }

    explicit Flown(bool lost = true)
    {
        name(45, "MiG-29", data::kEditorAircraftKind | data::kEditorStanding);
        name(24, "bridge", 0);
        name(63, "R-73", 0);
        name(70, "T-72 tank", data::kEditorStanding);
        name(87, "shell", 0);
        name(336, "Su-27 N 2", data::kEditorAircraftKind);

        const int came = data::kDebriefAdded | data::kDebriefWithId;
        const int gone = data::kDebriefHit | data::kDebriefWithId | data::kDebriefDestroyed;

        add(0, came, 1, data::kDebriefPlayer, 68, 1, 1);
        add(0, came, 2, data::kDebriefAiAircraft, 45, 2, 2);
        add(60, came, 1, data::kDebriefMissile, 63, 10, 1);
        add(70, gone, 2, data::kDebriefAiAircraft, 45, 2, 10);
        add(80, came, 0, data::kDebriefShell, 87, 11, 1);
        add(80, came, 0, data::kDebriefShell, 87, 12, 1);
        add(81, data::kDebriefHitAround | data::kDebriefDestroyed | data::kDebriefMarked, 2, data::kDebriefGroundObject,
            70, 0, 11);
        add(81, data::kDebriefHitAround | data::kDebriefDamaged, 0, data::kDebriefGroundObject, 24, 0, 11);

        if (lost)
        {
            add(90, came, 2, data::kDebriefAiAircraft, 336, 3, 3);
            add(95, came, 2, data::kDebriefMissile, 63, 13, 3);
            add(100, gone, 1, data::kDebriefPlayer, 68, 1, 13);
            flight->notes.player = data::FlightNotes::Player::Lost;
            flight->notes.moments[0] = {kStart + 16 * 101, data::FlightNotes::Happened::Ejected};
            flight->notes.momentCount = 1;
        }

        flight->notes.start = kStart;
        flight->notes.end = kStart + 16 * 185;
        flight->notes.marks[0] = {40, 2};
        flight->notes.marks[1] = {41, 2};
        flight->notes.markCount = 2;
        flight->title.add("Dawn patrol");
        make();
    }

    void make()
    {
        flight->summary.make(events, &flight->notes, &flight->names);
    }
};
} // namespace

TEST_CASE("menu: a phone of a few inches has larger letters, any other page has not")
{
    menu::MenuFacts facts{true, true, "1.2.3"};
    Program phone(facts, {640.0f, 360.0f, 1.0f});

    CHECK_FALSE(phone.ui.largeLetters());
    facts.pocket = true;
    facts.typing = false;

    Program pocket(facts, {640.0f, 360.0f, 1.0f});

    CHECK(pocket.ui.largeLetters());
    pocket.tap("settings");
    CHECK(pocket.says("DEFAULTS"));
    CHECK_FALSE(pocket.says("BACK TO THE DEFAULTS"));
    pocket.key(Kind::Back);

    // Without letters nothing is searched with: the choice has the search's room.
    pocket.tap("missions");
    CHECK_FALSE(pocket.has("search"));

    ui::Box whose;

    REQUIRE(pocket.ui.find("whose", whose));
    CHECK(whose.right() == test::Approx(pocket.ui.width() - 12.0f));

    Program tablet(facts, {1180.0f, 820.0f, 1.0f});

    CHECK_FALSE(tablet.ui.largeLetters());
}

TEST_CASE("menu: the debriefing of a flight, and back where it was opened")
{
    Flown flown;

    struct Shown
    {
        bool phone, pocket;
    };

    for (const auto [phone, pocket] : {Shown{false, false}, Shown{true, false}, Shown{true, true}})
    {
        CAPTURE(phone);
        CAPTURE(pocket);

        const ui::Area area = phone ? ui::Area{2340.0f, 1080.0f, 3.0f} : ui::Area{};
        menu::MenuFacts facts{true, phone, "1.2.3"};

        facts.pocket = pocket;

        Program p(facts, area);

        p.menu->choose(4);
        p.menu->open(MenuPage::After);
        p.menu->setFlown(flown.flight.get());
        p.tap("debriefing");
        CHECK(p.menu->page() == MenuPage::Debriefing);
        CHECK(p.says("Shot down"));
        CHECK(p.says("At 06:41:40 by R-73 from Su-27, Ukraine  \u00B7  Ejected"));
        CHECK(p.says("Dawn patrol"));
        CHECK(p.says("06:40:00 \u2013 06:43:05  \u00B7  3 min 05 s"));
        CHECK(p.says("YOUR WEAPONS"));
        CHECK(p.says("Destroyed MiG-29"));
        CHECK(p.says("Gun"));
        CHECK_FALSE(p.says("Shell"));

        if (phone)
        {
            p.go(ui::Direction::Right);
        }

        CHECK(p.says("Ground units"));
        CHECK(p.says("Mission targets"));
        CHECK(p.says("1 of 2"));
        CHECK(p.says("No side"));

        if (phone)
        {
            CHECK_FALSE(p.has("course"));
            p.go(ui::Direction::Right);
        }

        CHECK(p.says("06:41:00"));
        CHECK(p.says("\u00D7 2"));
        CHECK(p.says("T-72 tank, Bridge"));
        CHECK(p.says("1 destroyed, 1 damaged"));
        p.key(Kind::Back);
        CHECK(p.menu->page() == MenuPage::After);
        CHECK(p.ui.focused("debriefing"));
        CHECK(p.says("FLY AGAIN"));
    }

    // From the editor's flight and from a recording: the page after them stays theirs.
    Program p;

    p.menu->openAfterEdited("My work");
    p.menu->setFlown(flown.flight.get());
    p.tap("debriefing");
    p.tap("back");
    CHECK(p.says("My work"));
    CHECK(p.has("to-editor"));
    p.menu->choose(2);
    p.menu->openAfterPlayed();
    CHECK(p.says("The recording has ended"));
    CHECK(p.says("Air show"));
    CHECK_FALSE(p.has("watch"));
    flown.flight->watched = true;

    // Two of one name, of two sides: told together.
    flown.add(150, data::kDebriefAdded | data::kDebriefWithId, 1, data::kDebriefMissile, 63, 20, 1);
    flown.add(155, data::kDebriefHit | data::kDebriefWithId | data::kDebriefDestroyed, 3, data::kDebriefAiAircraft, 45,
              30, 20);
    flown.make();
    p.tap("debriefing");
    CHECK(p.says("THE PILOT\u2019S WEAPONS"));
    CHECK(p.says("Destroyed 2 \u00D7 MiG-29"));
    CHECK_FALSE(p.says("You"));
    p.tap("back");

    const MenuAction again = p.tap("again");

    CHECK(again.what == MenuAction::What::Fly);
    CHECK(again.entry == 2);
    p.tap("to-recordings");
    CHECK(p.menu->page() == MenuPage::Recordings);
}

TEST_CASE("menu: the debriefing of a network game, the other player by the name")
{
    Flown flown;
    data::FlightNotes& notes = flown.flight->notes;

    notes.names[0].id = 3;
    notes.names[0].length = 5;
    notes.names[0].letters = {'B', 'R', 'A', 'V', 'O'};
    notes.nameCount = 1;
    flown.make();

    Program p;

    p.menu->open(MenuPage::Network);
    CHECK_FALSE(p.has("debriefing"));
    p.menu->setFlown(flown.flight.get());
    CHECK_FALSE(p.has("debriefing")); // the flight flown last was not one
    flown.flight->network = true;
    p.tap("debriefing");
    CHECK(p.says("by R-73 from BRAVO, Ukraine"));
    CHECK(p.says("Su-27, Ukraine")); // under the name in the course
    p.key(Kind::Back);
    CHECK(p.menu->page() == MenuPage::Network);
}

TEST_CASE("menu: a debriefing with the sides named by no country: the player's own is the friend, whichever it is")
{
    struct Plain
    {
        Plain()
        {
            data::namePlainSides(true);
        }

        ~Plain()
        {
            data::namePlainSides(false);
        }
    } plain;

    for (const int own : {1, 2})
    {
        CAPTURE(own);

        Flown flown;

        if (own == 2)
        {
            for (data::DebriefingEvent& event : flown.events)
            {
                event.side = static_cast<uint16_t>(event.side == 0 ? 0 : 3 - event.side);
            }

            flown.flight->notes.marks[0].side = 1;
            flown.flight->notes.marks[1].side = 1;
            flown.make();
        }

        Program p;

        p.menu->choose(4);
        p.menu->open(MenuPage::After);
        p.menu->setFlown(flown.flight.get());
        p.tap("debriefing");
        CHECK(p.says("by R-73 from Su-27, Enemy"));

        // The losses: a side's name stands before its first row, and only the enemy lost a tank.
        const std::string_view page = p.ui.spoken();
        const size_t tank = page.find("Ground units", page.find("LOSSES"));

        REQUIRE(tank != std::string_view::npos);

        const std::string_view before = page.substr(0, tank);
        const size_t enemy = before.rfind("Enemy");

        REQUIRE(enemy != std::string_view::npos);
        CHECK(before.find("Friend", enemy) == std::string_view::npos);
    }
}

TEST_CASE("menu: a debriefing with nothing in it")
{
    Flown flown(false);

    flown.events.resize(2);
    flown.flight->notes.markCount = 0;
    flown.flight->notes.player = data::FlightNotes::Player::OnTheGround;
    flown.make();

    Program p;

    p.menu->choose(4);
    p.menu->open(MenuPage::After);
    p.menu->setFlown(flown.flight.get());
    p.tap("debriefing");
    CHECK(p.says("On the ground"));
    CHECK(p.says("None used"));
    CHECK(p.says("LOSSES"));
    CHECK(p.says("Nothing happened"));
    p.key(Kind::Press); // the keys are on Back
    CHECK(p.menu->page() == MenuPage::After);
}

TEST_CASE("menu: an address of a network game")
{
    CHECK(menu::isNetworkAddress("192.168.1.20"));
    CHECK(menu::isNetworkAddress("10.0.0.1:10325"));
    CHECK(menu::isNetworkAddress("255.255.255.255:65535"));

    for (const std::string_view text : {"", "10.0.0", "10.0.0.", "10.0.0.256", "10.0.0.1:", "10.0.0.1:65536",
                                        "10.0.0.1 ", "host", "10.0.0.1.2", "10..0.1"})
    {
        CAPTURE(test::String(text));
        CHECK_FALSE(menu::isNetworkAddress(text));
    }
}

TEST_CASE("menu: a network game hosted, only missions for two offered")
{
    Program p;
    data::MissionSummary two = summary(data::MissionFileKind::Mission, "Two against two", 600, 1);

    two.joinable = true;
    two.otherSide = 1;
    p.list.setSummary(4, two);
    p.menu->listChanged();
    p.menu->setNetwork("192.168.1.7", "", "EAGLE");
    p.tap("network");
    CHECK(p.menu->page() == MenuPage::Network);
    CHECK(p.says("192.168.1.7"));
    CHECK(p.says("as EAGLE"));
    p.tap("host");
    CHECK(p.menu->page() == MenuPage::Host);
    CHECK(p.says("Two against two"));
    CHECK_FALSE(p.says("Free flight"));

    // How they fly: by the sides of their groups.
    CHECK(p.says("Together"));
    CHECK(p.says("You both fly for Russia"));
    CHECK_FALSE(p.says("Against each other"));
    two.otherSide = 2;
    p.list.setSummary(4, two);
    p.send({});
    CHECK(p.says("Against each other"));
    CHECK(p.says("You fly for Russia, the other player for Ukraine"));
    CHECK_FALSE(p.says("Together"));
    REQUIRE(p.list.shown().size() == 1);
    p.menu->choose(5); // the missions' own page keeps its choice apart
    CHECK(p.menu->chosen() != 5);
    p.key(Kind::Back);
    CHECK(p.menu->page() == MenuPage::Network);
    p.tap("host");
    p.go(ui::Direction::Down);

    const MenuAction asked = p.tap("host-it");

    CHECK(asked.what == MenuAction::What::Host);
    CHECK(asked.entry == 4);
    p.tap("back");
    p.tap("back");
    CHECK(p.menu->page() == MenuPage::Start);
}

TEST_CASE("menu: a game found on the network is joined by a press")
{
    Program p({true, true, "1.2.3"});

    p.menu->setNetwork("192.168.1.7", "10.0.0.5", "EAGLE");
    p.tap("network");
    p.menu->setGames({}, true);
    p.send({});
    CHECK(p.says("Looking for games"));
    CHECK_FALSE(p.has("game-1"));

    std::array<menu::NetworkGame, 3> games;

    games[0].address.add("192.168.1.20");
    games[0].title.add("Defend the Fleet");
    games[0].callsign.add("BRAVO");
    games[0].version.add("1.2.3");
    games[1] = games[0];
    games[1].address.clear();
    games[1].address.add("192.168.1.21");
    games[1].against = true;
    games[1].players = 2;
    games[1].version.clear();
    games[1].version.add("1.2.4");
    p.menu->setGames(std::span(games).first(2), true);
    p.send({});
    CHECK_FALSE(p.says("Looking for games"));
    CHECK(p.says("Defend the Fleet"));
    CHECK(p.says("BRAVO"));
    CHECK(p.says("Together"));
    CHECK(p.says("1 player"));
    CHECK(p.says("version 1.2.4, yours is 1.2.3"));
    CHECK_FALSE(p.has("game-2")); // another version: not to be pressed
    CHECK(p.tap("game-1").what == MenuAction::What::Join);
    CHECK(p.menu->hostAddress() == "192.168.1.20");

    games[1].version = games[0].version;
    p.menu->setGames(std::span(games).first(2), true);
    p.send({});
    CHECK(p.says("Against each other"));
    CHECK(p.says("2 players"));
    CHECK(p.tap("game-2").what == MenuAction::What::Join);
    CHECK(p.menu->hostAddress() == "192.168.1.21");
    games[1].full = true;
    p.menu->setGames(std::span(games).first(2), true);
    p.send({});
    CHECK_FALSE(p.has("game-2"));

    // The address by hand all the same.
    CHECK(p.tap("join").what == MenuAction::What::Join);
}

TEST_CASE("menu: a network game joined at the address typed or kept")
{
    Program p;

    p.menu->setNetwork("", "10.0.0.5", "");
    p.tap("network");
    CHECK(p.says("No network"));
    CHECK(p.tap("join").what == MenuAction::What::Join);
    CHECK(p.menu->hostAddress() == "10.0.0.5");
    p.tap("address");

    ui::Input input;

    input.kind = Kind::Text;
    input.text = ":99999";
    p.send(input);
    CHECK(p.menu->hostAddress() == "10.0.0.5:99999");
    CHECK_FALSE(p.has("join")); // grey, not to be pressed
    CHECK(p.key(Kind::Press).what == MenuAction::What::Nothing);

    // The facts told again keep what is typed.
    p.menu->setNetwork("10.0.0.9", p.menu->hostAddress(), "");
    CHECK(p.menu->hostAddress() == "10.0.0.5:99999");

    p.menu->wait("Joining the game at 10.0.0.5", "Looking for the host");
    CHECK(p.says("Joining the game"));
    CHECK_FALSE(p.has("ok"));
    p.menu->waited();
    CHECK_FALSE(p.says("Joining the game"));
}

TEST_CASE("menu: a recording deleted after a question, never one of the game's")
{
    Program p;

    p.tap("recordings");
    CHECK_FALSE(p.has("delete"));
    CHECK(p.menu->chosen() == 2);
    p.go(ui::Direction::Down);
    CHECK(p.menu->chosen() == 1);
    p.tap("delete");
    CHECK(p.says("Delete this recording?"));
    CHECK(p.says("tracks/DAWN-1.TRK"));
    CHECK(p.key(Kind::Press).what == MenuAction::What::Nothing); // Enter keeps it
    CHECK_FALSE(p.says("Delete this recording?"));
    p.tap("delete");
    CHECK(p.says("Delete this recording?"));
    CHECK(p.key(Kind::Back).what == MenuAction::What::Nothing); // Escape too
    CHECK_FALSE(p.says("Delete this recording?"));
    CHECK(p.menu->page() == MenuPage::Recordings);
    p.tap("delete");

    const MenuAction action = p.tap("delete-it");

    CHECK(action.what == MenuAction::What::Delete);
    CHECK(action.entry == 1);
    CHECK(p.menu->chosen() == 2); // the line beside it
}

namespace
{
menu::ShareFile dawn(data::MissionFileKind kind = data::MissionFileKind::Mission)
{
    menu::ShareFile file;

    file.kind = kind;
    file.title.add("Dawn patrol");
    file.name.add(kind == data::MissionFileKind::Track ? "DAWN-1.TRK" : "MY.MIS");
    file.size = 12345;

    return file;
}

std::array<menu::ShareDevice, 2> devices()
{
    std::array<menu::ShareDevice, 2> found;

    found[0].name.add("BRAVO");
    found[0].address.add("192.0.2.20");
    found[1].name.add("iPad");
    found[1].address.add("192.0.2.30");

    return found;
}
} // namespace

TEST_CASE("menu: a mission of one's own deleted after a question, never one of the game's")
{
    // With the editor's buttons beside it, without them, and on a phone, where it goes back to the list.
    for (const int place : {0, 1, 2})
    {
        CAPTURE(place);

        menu::MenuFacts facts{true, place == 2, "1.2.3"};

        facts.editor = place != 1;

        Program p(facts, place == 2 ? ui::Area{2796, 1290, 3.0f, 177, 0, 177, 63} : ui::Area{});

        const auto look = [&](size_t entry)
        {
            p.menu->choose(entry);

            if (place == 2)
            {
                p.key(Kind::Press);
            }
        };

        p.tap("missions");
        look(4);
        CHECK(p.has("fly"));
        CHECK_FALSE(p.has("delete"));

        if (place == 2)
        {
            p.tap("back");
        }

        look(0);
        CHECK(p.has("edit") == (place == 0));
        CHECK(p.has("share"));
        p.tap("delete");
        CHECK(p.says("Delete this mission?"));
        CHECK(p.says("missions/MY.MIS"));
        CHECK(p.key(Kind::Press).what == MenuAction::What::Nothing); // Enter keeps it
        CHECK(p.has("delete"));
        p.tap("delete");

        const MenuAction action = p.tap("delete-it");

        CHECK(action.what == MenuAction::What::Delete);
        CHECK(action.entry == 0);
        CHECK(p.menu->page() == MenuPage::Missions);
        CHECK(p.has("missions-list"));
        CHECK(p.menu->chosen() != 0);
        CHECK(p.menu->chosen() != Menu::kNone);
    }
}

TEST_CASE("menu: the page SHARE opened from the editor leads back there, and only then")
{
    Program p;

    p.tap("missions");
    p.menu->openShare(dawn(), true);
    CHECK(p.menu->page() == MenuPage::Share);
    CHECK(p.key(Kind::Back).what == MenuAction::What::Editor);
    CHECK(p.menu->page() == MenuPage::Missions); // under the editor
    p.menu->openShare(dawn());
    CHECK(p.key(Kind::Back).what == MenuAction::What::Nothing);
    CHECK(p.menu->page() == MenuPage::Missions);
}

TEST_CASE("menu: SHARE stands at the player's own missions and recordings alone")
{
    Program p;

    p.tap("missions");
    p.menu->choose(4); // the game's
    CHECK(p.has("fly"));
    CHECK_FALSE(p.has("share"));
    p.menu->choose(0);
    CHECK(p.has("fly"));

    MenuAction action = p.tap("share");

    CHECK(action.what == MenuAction::What::Share);
    CHECK(action.entry == 0);
    CHECK(p.tap("fly").what == MenuAction::What::Fly);
    p.tap("back");
    p.tap("recordings");
    p.menu->choose(2); // the game's
    CHECK_FALSE(p.has("share"));
    p.menu->choose(1);
    action = p.tap("share");
    CHECK(action.what == MenuAction::What::Share);
    CHECK(action.entry == 1);
    CHECK(p.tap("play").what == MenuAction::What::Fly);

    // One that cannot be played is given to nobody.
    data::MissionSummary bad;

    bad.kind = data::MissionFileKind::Track;
    p.list.setSummary(1, bad);
    p.menu->listChanged();
    p.menu->choose(1);
    CHECK_FALSE(p.has("share"));
}

TEST_CASE("menu: a mission shared: the devices, how it goes, how it ended")
{
    using menu::ShareStep;
    Program p;

    p.tap("missions");
    p.menu->choose(0);
    p.tap("share");
    p.menu->openShare(dawn());

    menu::SharePage& page = p.menu->sharePage();

    CHECK(p.menu->page() == MenuPage::Share);
    CHECK(p.says("Dawn patrol"));
    CHECK(p.says("Mission  \u00B7  MY.MIS  \u00B7  12 kB"));
    CHECK(p.says("No network"));
    page.setDevices({}, true);
    CHECK(p.says("Looking for devices"));
    CHECK(p.says("menu open"));
    page.setDevices(devices(), true);
    CHECK(p.says("192.0.2.30"));

    // The first one found is under the keys at once.
    MenuAction action = p.key(Kind::Press);

    CHECK(action.what == MenuAction::What::Sharing);
    CHECK(action.ask == menu::ShareAsk::Send);
    CHECK(page.device().name.text() == "BRAVO");
    action = p.tap("device-2");
    CHECK(action.ask == menu::ShareAsk::Send);
    CHECK(page.device().address.text() == "192.0.2.30");
    page.setStep(ShareStep::Offered, "iPad", 0, data::ShareEnd::None);
    CHECK(p.says("Calling iPad"));
    CHECK_FALSE(p.has("device-1")); // one at a time
    page.setStep(ShareStep::Asked, "iPad", 0, data::ShareEnd::None);
    CHECK(p.says("Waiting for a yes at iPad"));
    page.setStep(ShareStep::Going, "iPad", 42, data::ShareEnd::None);
    CHECK(p.says("Sending to iPad\u2026  42 %"));
    CHECK(p.tap("cancel").ask == menu::ShareAsk::Cancel);

    for (uint8_t end = 1; end <= static_cast<uint8_t>(data::ShareEnd::Gone); ++end)
    {
        if (data::isToldShareEnd(end) || end >= static_cast<uint8_t>(data::ShareEnd::GivenUp))
        {
            page.setStep(ShareStep::Ended, "iPad", 100, static_cast<data::ShareEnd>(end));
            CHECK_FALSE(p.has("cancel"));
            CHECK(p.has("device-1")); // again, or another one
            CHECK((p.says("iPad ") || p.says("iPad.") || p.says("Cancelled.") || p.says("did not arrive whole")));
        }
    }

    page.setStep(ShareStep::Ended, "iPad", 100, data::ShareEnd::Kept);
    CHECK(p.says("iPad kept it."));

    // Escape leaves, to the list it came from; the next file begins anew.
    CHECK(p.key(Kind::Back).what == MenuAction::What::Nothing);
    CHECK(p.menu->page() == MenuPage::Missions);
    CHECK(p.menu->chosen() == 0);
    p.menu->openShare(dawn());
    CHECK_FALSE(p.says("kept it"));
    p.tap("back");
    CHECK(p.menu->page() == MenuPage::Missions);
}

TEST_CASE("menu: where the system has its own window for sharing, that comes first")
{
    using menu::ShareAsk;
    menu::MenuFacts facts{true, false, "1.2.3"};

    facts.shareWays = "Nearby devices, mail";

    Program p(facts);

    p.tap("missions");
    p.menu->choose(0);

    // It opens by itself, once: the press on SHARE was the wish.
    p.menu->openShare(dawn());
    p.send({});
    CHECK(p.action.what == MenuAction::What::Sharing);
    CHECK(p.action.ask == ShareAsk::System);
    CHECK(p.menu->sharePage().systemBox().w > 0.0f);
    p.send({});
    CHECK(p.action.ask == ShareAsk::Nothing);
    CHECK(p.says("Nearby devices, mail"));

    // Closed without a choice, it is there again, under the keys; a device found takes them not from it.
    menu::SharePage& page = p.menu->sharePage();

    page.setDevices(devices(), true);
    p.send({});
    CHECK(p.says("Or straight to a device on your network"));
    CHECK(p.key(Kind::Press).ask == ShareAsk::System);
    CHECK(p.tap("system-share").ask == ShareAsk::System);

    ui::Box system;
    ui::Box device;

    REQUIRE(p.ui.find("system-share", system));
    REQUIRE(p.ui.find("device-1", device));
    CHECK(system.bottom() <= device.y);
    CHECK(p.tap("device-1").ask == ShareAsk::Send);

    // Not while the file is on its way to a device.
    page.setStep(menu::ShareStep::Going, "BRAVO", 10, data::ShareEnd::None);
    p.send({});
    CHECK_FALSE(p.has("system-share"));

    // Another device's question over the page does not open it again.
    page.setStep(menu::ShareStep::Ended, "BRAVO", 100, data::ShareEnd::Kept);
    p.menu->shareQuestion().ask("ALPHA", "192.0.2.20", dawn());
    p.send({});
    p.now += menu::ShareQuestion::kHeldBack;
    p.send({});
    CHECK(p.tap("refuse").ask == ShareAsk::Refuse);
    p.send({});
    CHECK(p.action.ask == ShareAsk::Nothing);

    // The next file's page opens it anew.
    p.tap("back");
    p.menu->openShare(dawn());
    p.send({});
    CHECK(p.action.ask == ShareAsk::System);
}

TEST_CASE("menu: a file comes: asked over any page, kept, shown in its list")
{
    Program p;

    p.tap("settings");

    menu::ShareQuestion& question = p.menu->shareQuestion();

    question.ask("ALPHA", "192.0.2.20", dawn(data::MissionFileKind::Track));
    CHECK(p.says("Keep this recording?"));
    CHECK(p.says("ALPHA  \u00B7  192.0.2.20"));
    CHECK(p.says("Dawn patrol"));
    CHECK(p.says("Recording  \u00B7  DAWN-1.TRK  \u00B7  12 kB"));
    CHECK_FALSE(p.has("back")); // nothing under it can be pressed

    // What was meant for the page under it is no answer.
    CHECK(p.key(Kind::Press).what == MenuAction::What::Nothing);
    CHECK(p.key(Kind::Back).what == MenuAction::What::Nothing);
    CHECK(question.isOpen());
    p.now += menu::ShareQuestion::kHeldBack;

    MenuAction action = p.tap("keep-shared");

    CHECK(action.what == MenuAction::What::Sharing);
    CHECK(action.ask == menu::ShareAsk::Keep);
    question.going(37);
    CHECK(p.says("37 % of 12 kB"));
    CHECK(p.says("Getting it from ALPHA"));
    question.ended(data::ShareEnd::Kept, "tracks/DAWN-1.TRK");
    CHECK(p.says("It is yours"));
    CHECK(p.says("Among your recordings as DAWN-1.TRK"));
    p.now += menu::ShareQuestion::kHeldBack;
    action = p.key(Kind::Press); // SHOW IT is under the keys
    CHECK(action.ask == menu::ShareAsk::Show);
    CHECK_FALSE(question.isOpen());
    CHECK(p.menu->page() == MenuPage::Recordings);
    CHECK(p.menu->chosen() == 1);

    // The keys are on NO: Enter keeps nothing. Escape is a no too.
    for (const Kind kind : {Kind::Press, Kind::Back})
    {
        question.ask("ALPHA", "192.0.2.20", dawn());
        CHECK(p.says("Keep this mission?"));
        p.now += menu::ShareQuestion::kHeldBack;
        action = p.key(kind);
        CHECK(action.what == MenuAction::What::Sharing);
        CHECK(action.ask == menu::ShareAsk::Refuse);
        CHECK_FALSE(question.isOpen());
        CHECK(p.menu->page() == MenuPage::Recordings);
    }

    // Stopped on its way; and each way it can fail.
    question.ask("ALPHA", "192.0.2.20", dawn());
    question.going(1);
    p.send({});
    CHECK(p.tap("stop-shared").ask == menu::ShareAsk::Stop);
    CHECK_FALSE(question.isOpen());

    for (const data::ShareEnd end : {data::ShareEnd::NotSound, data::ShareEnd::NotWritten, data::ShareEnd::Broken,
                                     data::ShareEnd::GivenUp, data::ShareEnd::Gone, data::ShareEnd::NoAnswer})
    {
        question.ask("ALPHA", "192.0.2.20", dawn());
        question.ended(end, {});
        CHECK(p.says("The mission was not kept"));
        CHECK(p.says("Nothing was written."));
        CHECK_FALSE(p.has("show-shared"));
        CHECK(p.tap("close-shared").ask == menu::ShareAsk::Close);
        CHECK_FALSE(question.isOpen());
    }

    // Under a message until that is read.
    p.menu->tell("Something else", "Read this first.");
    question.ask("ALPHA", "192.0.2.20", dawn());
    CHECK(p.says("Something else"));
    CHECK_FALSE(p.says("Keep this mission?"));
    p.tap("ok");
    CHECK(p.says("Keep this mission?"));
    p.now += menu::ShareQuestion::kHeldBack;
    p.tap("refuse");

    // While one's own file is on its way the new one waits in its list.
    p.menu->openShare(dawn());
    p.menu->sharePage().setStep(menu::ShareStep::Going, "BRAVO", 5, data::ShareEnd::None);
    question.ask("ALPHA", "192.0.2.20", dawn());
    question.ended(data::ShareEnd::Kept, "missions/MY.MIS");
    CHECK(p.says("It is yours"));
    CHECK_FALSE(p.has("show-shared"));
    p.tap("close-shared");
    CHECK(p.menu->page() == MenuPage::Share);
}

TEST_CASE("menu: files the system gave: one asked as from the network, several in one question")
{
    Program p;
    menu::ShareQuestion& question = p.menu->shareQuestion();
    std::array<menu::ShareFile, 5> files{dawn(), dawn(data::MissionFileKind::Track), dawn(), dawn(), dawn()};

    files[2].title.clear();
    files[2].title.add("Landing");
    files[3].title.clear();
    files[3].title.add("The fourth");

    // One: from where in words, no address; a line about what is left out.
    question.askGiven("Dropped onto this window", std::span(files).first(1), {});
    CHECK(p.says("Keep this mission?"));
    CHECK(p.says("Dropped onto this window"));
    CHECK_FALSE(p.says("Dropped onto this window  \u00B7"));
    CHECK(p.says("Mission  \u00B7  MY.MIS  \u00B7  12 kB"));
    CHECK(p.tap("keep-shared").ask == menu::ShareAsk::Keep);
    question.endedGiven(1, "missions/MY.MIS");
    CHECK(p.says("It is yours"));
    CHECK(p.says("Among your missions as MY.MIS"));
    CHECK(p.tap("show-shared").ask == menu::ShareAsk::Show);
    CHECK(p.menu->chosen() == 0);
    question.askGiven("Dropped onto this window", std::span(files).first(1), "x.txt is left out: no mission.");
    CHECK(p.says("x.txt is left out"));
    CHECK(p.key(Kind::Back).what == MenuAction::What::Nothing); // too soon
    CHECK(p.tap("refuse").ask == menu::ShareAsk::Refuse);

    // Two, three, five: what the box holds is within it, on a phone too.
    for (const ui::Area& area : {ui::Area{}, ui::Area{2532, 1170, 3.0f, 141, 0, 141, 63}})
    {
        Program q({true, area.width != ui::Area{}.width, "1.2.3"}, area);
        menu::ShareQuestion& asked = q.menu->shareQuestion();

        for (const size_t count : {size_t{2}, size_t{3}, size_t{5}})
        {
            CAPTURE(count);
            asked.askGiven("From another app on this iPad", std::span(files).first(count), "x.txt is left out.");
            q.send({});
            CHECK(q.says("Keep these " + test::to_string(count) + " files?"));
            CHECK(q.says("1 recording  \u00B7  From another app on this iPad"));
            CHECK(q.says("Landing") == (count > 2));
            CHECK_FALSE(q.says("The fourth"));
            CHECK(q.says("and 2 more") == (count == 5));
            CHECK(q.says("x.txt is left out."));
            q.now += menu::ShareQuestion::kHeldBack;
            q.send({});

            ui::Box yes;

            REQUIRE(q.ui.find("keep-shared", yes));
            CHECK(yes.y > 0.0f);
            CHECK(yes.bottom() < q.ui.height());
            CHECK(q.tap("keep-shared").ask == menu::ShareAsk::Keep);
            asked.endedGiven(count, "missions/MY.MIS");
            CHECK(q.says("They are yours"));
            q.now += menu::ShareQuestion::kHeldBack;
            CHECK(q.tap("close-shared").ask == menu::ShareAsk::Close);
        }
    }

    // Some of them, or none, could be written.
    question.askGiven("Dropped onto this window", files, {});
    question.endedGiven(2, "missions/MY.MIS");
    CHECK(p.says("2 of 5 are among your own files. The others cannot be written."));
    p.tap("close-shared");
    question.askGiven("Dropped onto this window", files, {});
    question.endedGiven(0, {});
    CHECK(p.says("The files were not kept"));
    CHECK_FALSE(p.has("show-shared"));
    p.tap("close-shared");

    // There already: nothing is asked; shown in its list, the game's own too.
    question.have(dawn(), MissionPlace::Game, "MISSION/DAWN.MIS");
    CHECK(p.says("You have this mission already"));
    CHECK(p.says("In the game\u2019s folder as MISSION/DAWN.MIS"));
    CHECK_FALSE(p.has("keep-shared"));
    CHECK(p.tap("show-shared").ask == menu::ShareAsk::Show);
    CHECK(p.menu->page() == MenuPage::Missions);
    CHECK(p.menu->chosen() == 4);

    // The next one from the network is asked about as before.
    question.ask("ALPHA", "192.0.2.20", dawn());
    CHECK(p.says("ALPHA  \u00B7  192.0.2.20"));
    CHECK_FALSE(p.says("left out"));
    question.ended(data::ShareEnd::Gone, {});
    CHECK(p.says("ALPHA does not answer any more."));
}

TEST_CASE("menu: what was kept is shown though the list was searched, on a phone on its own page")
{
    Program p;

    p.tap("missions");
    p.tap("whose"); // the training ones
    p.tap("search");

    ui::Input typed;

    typed.kind = Kind::Text;
    typed.text = "Landing";
    p.send(typed);
    p.menu->shareQuestion().ask("ALPHA", "192.0.2.20", dawn());
    p.menu->shareQuestion().ended(data::ShareEnd::Kept, "missions/MY.MIS");
    p.send({});
    CHECK(p.tap("show-shared").ask == menu::ShareAsk::Show);
    CHECK(p.menu->chosen() == 0);
    CHECK(p.says("missions/MY.MIS"));

    Program phone({false, true, "1.2.3"}, {2532, 1170, 3.0f, 141, 0, 141, 63});

    phone.menu->shareQuestion().ask("ALPHA", "192.0.2.20", dawn());
    phone.menu->shareQuestion().ended(data::ShareEnd::Kept, "missions/MY.MIS");
    phone.send({});
    phone.tap("show-shared");
    CHECK(phone.menu->page() == MenuPage::Missions);
    CHECK(phone.has("fly"));
    phone.tap("share");
    phone.menu->openShare(dawn());
    phone.tap("back");
    CHECK(phone.has("fly")); // back on the mission's own page
}

TEST_CASE("menu: a message lies over the page until it is read")
{
    Program p;

    p.tap("missions");
    p.menu->tell("The flight ended with an error", "MISSION/DAWN.MIS\n\nThe file cannot be read.");
    CHECK(p.says("cannot be read"));
    CHECK_FALSE(p.has("fly"));
    p.key(Kind::Press); // OK has the keys
    CHECK(p.has("back"));
    CHECK_FALSE(p.says("cannot be read"));
    CHECK(p.menu->page() == MenuPage::Missions);
}

TEST_CASE("menu: words")
{
    CHECK(menu::timeOfDay(0).text() == "00:00");
    CHECK(menu::timeOfDay(1439).text() == "23:59");
    CHECK(menu::duration(9).text() == "9 s");
    CHECK(menu::duration(1450).text() == "24 min 10 s");
    CHECK(menu::duration(3725).text() == "1 h 02 min");
}

TEST_CASE("menu: the calm picture's land lies where the live scene's is")
{
    for (const auto& [width, height] :
         {std::pair{1280.0f, 720.0f}, {1024.0f, 768.0f}, {2560.0f, 720.0f}, {5120.0f, 720.0f}})
    {
        CAPTURE(width);

        Program p({true, false, "1.2.3"}, {width, height, 1.0f});
        const ui::Box room = p.menu->room(p.ui);
        const float middle = (room.x + room.w / 2.0f) * p.canvas.unit();
        float to =
            0.0f; // the hills one after another from the window's left edge to its right one, no gap between them
        float highest = height;
        float highestAt = 0.0f;

        for (const ui::Shape& shape : p.canvas.shapes())
        {
            if (shape.kind != ui::Shape::Kind::Slope)
            {
                continue;
            }

            CHECK(shape.box.x <= to + 0.5f);
            CHECK(shape.box.bottom() == test::Approx(height * 0.539f).epsilon(0.005));
            to = shape.box.x + shape.box.w;

            if (shape.box.y < highest)
            {
                highest = shape.box.y;
                highestAt = shape.box.x;
            }
        }

        CHECK(to >= width - 0.5f);

        if (width >= 1280.0f) // the hill right of the aircraft; a narrow window ends before its top
        {
            CHECK(highestAt - middle == test::Approx(height * 0.435f).epsilon(0.01));
            CHECK(highest == test::Approx(height * 0.461f).epsilon(0.01));
        }
    }
}

namespace
{
// Each of the sharing's pages with as much on it as there can be: inside the window, a finger's size, none over
// another.
void checkSharePages(Program& p, menu::MenuFacts facts)
{
    const auto fits = [&](std::initializer_list<std::string_view> names)
    {
        p.send({});
        p.now += menu::ShareQuestion::kHeldBack;
        p.send({});

        test::Vector<ui::Box> placed;

        for (const std::string_view name : names)
        {
            CAPTURE(test::String(name));

            ui::Box box;

            REQUIRE(p.ui.find(name, box));
            CHECK(box.x >= 0.0f);
            CHECK(box.y >= 0.0f);
            CHECK(box.right() <= p.ui.width() + 0.1f);
            CHECK(box.bottom() <= p.ui.height() + 0.1f);
            CHECK(box.h >= ui::Ui::kFinger);

            for (const ui::Box& other : placed)
            {
                CHECK((box.x >= other.right() || other.x >= box.right() || box.y >= other.bottom() ||
                       other.y >= box.bottom()));
            }

            placed.push_back(box);
        }
    };

    p.menu->open(MenuPage::Missions);
    p.menu->choose(0);
    p.menu->openShare(dawn());

    std::array<menu::ShareDevice, menu::SharePage::kMaxDevices> found;

    for (menu::ShareDevice& device : found)
    {
        device.name.add("A device with a very long name of 48 letters....");
        device.address.add("192.168.100.200");
    }

    p.menu->sharePage().setDevices(found, true);
    fits({"back", "device-1", "device-2", "device-3", "device-4"});
    p.menu->sharePage().setStep(menu::ShareStep::Going, "A device with a very long name of 48 letters....", 100,
                                data::ShareEnd::None);
    fits({"back", "cancel"});

    menu::ShareQuestion& question = p.menu->shareQuestion();

    question.ask("ALPHA", "192.168.100.200", dawn());
    fits({"refuse", "keep-shared"});
    question.going(50);
    fits({"stop-shared"});
    p.menu->open(MenuPage::Start);
    question.ended(data::ShareEnd::Kept, "missions/MY.MIS");
    fits({"show-shared", "close-shared"});
    question.close();

    // The system's own window above the devices.
    facts.shareWays = "Nearby devices, mail and your other apps";
    p.menu->setFacts(facts);
    p.menu->open(MenuPage::Missions);
    p.menu->openShare(dawn());
    fits({"back", "system-share"});
    p.menu->sharePage().setDevices(found, true);
    fits({"back", "system-share", "device-1", "device-2"});
    p.menu->sharePage().setStep(menu::ShareStep::Going, "A device with a very long name of 48 letters....", 100,
                                data::ShareEnd::None);
    fits({"back", "cancel"});
    facts.shareWays = {};
    p.menu->setFacts(facts);
}
} // namespace

TEST_CASE("menu: every page fits its windows")
{
    for (const ui::Area& area : {ui::Area{1280, 720, 1.0f}, ui::Area{1920, 1080, 1.0f}, ui::Area{3840, 2160, 1.5f},
                                 ui::Area{640, 480, 1.0f}, ui::Area{3440, 1440, 1.0f}, ui::Area{2360, 1640, 2.0f}})
    {
        CAPTURE(area.width);

        Program p({true, true, "1.2.3"}, area);
        std::array<menu::NetworkGame, 4> games;

        for (menu::NetworkGame& game : games)
        {
            game.version.add("1.2.3");
        }

        p.menu->setGames(games, true);

        for (const std::string_view page : {"", "missions", "recordings", "network", "settings"})
        {
            if (!page.empty())
            {
                p.tap(page);
            }

            for (const std::string_view name :
                 {"continue", "missions", "recordings", "quit", "back", "whose", "search", "by-time", "missions-list",
                  "fly", "play", "network", "host", "address", "join", "game-1", "game-2", "game-3"})
            {
                ui::Box box;

                if (p.ui.find(name, box))
                {
                    CAPTURE(test::String(name));
                    CHECK(box.x >= 0.0f);
                    CHECK(box.y >= 0.0f);
                    CHECK(box.right() <= p.ui.width() + 0.1f);
                    CHECK(box.bottom() <= p.ui.height() + 0.1f);
                    CHECK(box.w > 60.0f);
                    CHECK(box.h >= ui::Ui::kFinger);
                }
            }

            if (!page.empty())
            {
                p.tap("back");
            }
        }

        p.menu->choose(4);
        p.menu->setRecording(1);
        p.menu->open(MenuPage::After);
        p.send({});

        for (const std::string_view name : {"again", "to-missions", "watch"})
        {
            ui::Box box;

            REQUIRE(p.ui.find(name, box));
            CHECK(box.y >= 0.0f);
            CHECK(box.bottom() <= p.ui.height() + 0.1f);
            CHECK(box.h >= ui::Ui::kFinger);
        }

        const Flown flown;

        p.menu->setFlown(flown.flight.get());
        p.tap("debriefing");
        p.send({});

        float below = 0.0f;
        const bool phone = area.height / area.scale < Menu::kPhoneHigh; // its parts one at a time: the next test

        for (const std::string_view name : {"back", "weapons", "losses", "course"})
        {
            CAPTURE(test::String(name));

            if (phone && (name == "losses" || name == "course"))
            {
                continue;
            }

            ui::Box box;

            REQUIRE(p.ui.find(name, box));
            CHECK(box.y >= below); // under each other, the course beside them
            below = name == "losses" ? 0.0f : box.bottom();
            CHECK(box.right() <= p.ui.width() + 0.1f);
            CHECK(box.bottom() <= p.ui.height() + 0.1f);
            CHECK(box.h >= ui::Ui::kFinger);
        }

        checkSharePages(p, {true, true, "1.2.3"});
    }
}

TEST_CASE("menu: what the device has not has no button")
{
    menu::MenuFacts facts{true, true, "1.2.3"};

    facts.editor = false;
    facts.network = false;
    facts.share = false;
    facts.typing = false;

    // A small phone, and a window of a computer's.
    for (const ui::Area& area : {ui::Area{640, 360, 1.0f}, ui::Area{1280, 720, 1.0f}})
    {
        CAPTURE(area.width);

        Program p(facts, area);

        for (const std::string_view name : {"continue", "missions", "recordings", "encyclopedia", "settings", "quit"})
        {
            CAPTURE(test::String(name));
            CHECK(p.has(name));
        }

        CHECK_FALSE(p.has("network"));
        CHECK_FALSE(p.has("editor"));
        p.tap("recordings");
        CHECK(p.has("recordings-list"));
        CHECK_FALSE(p.has("search"));
        p.menu->choose(1); // the player's own
        p.key(Kind::Press);
        CHECK(p.has("delete"));
        CHECK_FALSE(p.has("share"));
    }
}

TEST_CASE("menu: on a phone, one column, the chosen one on a page of its own")
{
    // The iPhone 15 Plus without its edges, and a phone as low as the pages are laid out for.
    for (const ui::Area& area : {ui::Area{2796, 1290, 3.0f, 177, 0, 177, 63}, ui::Area{760, 405, 1.0f}})
    {
        CAPTURE(area.width);

        menu::MenuFacts facts{true, true, "1.2.3"};

        facts.settings = {false, true, false, false}; // as on the iPhone

        Program p(facts, area);

        const auto fits = [&](std::initializer_list<std::string_view> names)
        {
            for (const std::string_view name : names)
            {
                CAPTURE(test::String(name));
                p.send({});

                ui::Box box;

                REQUIRE(p.ui.find(name, box));
                CHECK(box.x >= 0.0f);
                CHECK(box.y >= 0.0f);
                CHECK(box.right() <= p.ui.width() + 0.1f);
                CHECK(box.bottom() <= p.ui.height() + 0.1f);
                CHECK(box.h * p.ui.unit() / area.scale >= ui::Ui::kFinger);
            }
        };

        fits({"continue", "missions", "recordings", "network", "settings", "quit"});
        p.tap("missions");
        fits({"back", "whose", "search", "missions-list"});
        CHECK_FALSE(p.has("fly"));

        // A line pressed opens its page, with FLY; Escape goes back to the line.
        p.tap("missions-list");
        fits({"back", "fly"});
        CHECK_FALSE(p.has("missions-list"));

        const size_t chosen = p.menu->chosen();

        CHECK(p.tap("fly").what == MenuAction::What::Fly);
        p.key(Kind::Back);
        CHECK(p.has("missions-list"));
        CHECK(p.menu->chosen() == chosen);

        // The keys only move there; Enter opens it.
        p.go(ui::Direction::Down);
        CHECK(p.has("missions-list"));
        CHECK(p.key(Kind::Press).what == MenuAction::What::Nothing);
        CHECK(p.has("fly"));
        p.tap("back");
        p.tap("back");
        CHECK(p.menu->page() == MenuPage::Start);

        p.tap("recordings");
        p.menu->choose(1);
        p.key(Kind::Press);
        fits({"back", "play", "share", "delete"});
        p.tap("delete");
        fits({"keep", "delete-it"});
        p.tap("keep");
        CHECK(p.has("play"));
        p.tap("back");
        p.tap("back");

        p.menu->setNetwork("192.168.100.200", "192.168.100.201", "EAGLE");
        p.tap("network");
        fits({"back", "host", "address", "join"});

        std::array<menu::NetworkGame, 2> games;

        games[0].version.add("1.2.3");
        games[1].version.add("1.2.3");
        p.menu->setGames(games, true);
        fits({"game-1", "game-2", "address", "join"});
        p.tap("back");

        p.tap("settings");

        for (const std::string_view tab : {"tab-picture", "tab-graphics", "tab-sound", "tab-controls", "tab-game"})
        {
            p.tap(tab);
            fits({"back", tab, "defaults"});

            for (const std::string_view name :
                 {"field-of-view", "detail", "frame-limit", "sound-volume", "outside-mouse", "record"})
            {
                if (p.has(name))
                {
                    fits({name});
                }
            }
        }

        p.tap("back");

        p.menu->choose(4);
        p.menu->setRecording(1);
        p.menu->open(MenuPage::After);

        const Flown flown;

        p.menu->setFlown(flown.flight.get());
        fits({"again", "to-missions", "watch", "debriefing"});
        p.tap("debriefing");
        fits({"back", "part", "weapons"});
        p.ui.focus("part");
        p.go(ui::Direction::Right);
        fits({"back", "part", "losses"});
        p.go(ui::Direction::Right);
        fits({"back", "part", "course"});
        p.tap("back");
        p.menu->tell("A long story", test::String(3000, 'x') + " " + test::String(900, 'y'));
        fits({"ok"});
        p.tap("ok");
        checkSharePages(p, facts);
    }
}
