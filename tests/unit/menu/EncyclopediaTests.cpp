// The encyclopedia (src/menu/Encyclopedia.h, EncyclopediaPage.h, .claude/docs/encyclopedia.md): which object is in
// which group, versions kept together, every text of the player's TECH.DAT found; its pages used by made input, in
// every window, and the way in from the editor and back.
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#endif

#include "menu/Encyclopedia.h"
#include "menu/Menu.h"

#include "unit/TestStd.h"

#include <array>
#include <initializer_list>
#include <span>
#include <string_view>

#ifdef REBORN_GAME_DIR_STRING
#include <cstdio>
#endif

using namespace reborn;
using data::kObjectKinds;
using menu::Encyclopedia;
using menu::EncyclopediaGroup;
using menu::Menu;
using menu::MenuAction;
using menu::MenuPage;
using menu::ModelShown;
using Kind = ui::Input::Kind;

namespace
{

struct Made
{
    test::Vector<uint8_t> tech;
    test::UniquePtr<data::EditorObjectTable> objects = test::make_unique<data::EditorObjectTable>();
    std::array<bool, kObjectKinds> seen{};
    test::UniquePtr<Encyclopedia> book = test::make_unique<Encyclopedia>();

    void object(size_t kind, std::string_view name, uint8_t part, std::string_view text = {})
    {
        for (size_t i = 0; i < name.size(); ++i)
        {
            (*objects)[kind].name[i] = name[i];
        }

        (*objects)[kind].part = part;
        seen[kind] = true;

        if (!text.empty())
        {
            const test::String entry = "# " + test::to_string(kind) + " " + test::String(text) + "\r\n";

            for (const char letter : entry)
            {
                tech.push_back(static_cast<uint8_t>(letter));
            }
        }
    }

    const Encyclopedia& make()
    {
        book->make(tech, *objects, seen);
        return *book;
    }
};

// A few objects of every group.
Made some()
{
    using namespace data;
    Made made;

    made.object(20, "unknown air object", 0);
    made.object(40, "Swan radar", kPartShown | kPartAirDefence, "Swan radar (Neck)\r\nRange:\t40 km");
    made.object(68, "Crow", kPartShown | kPartAircraft,
                "Crow the Black\r\nNATO:\tCrow\r\nWingspan:\t1.02 m\r\nService ceiling:\t6000 m\r\n\r\nFood:\r\n "
                "Summer:\tworms (6),\r\n\tseeds and whatever else it finds in a field that was ploughed in the "
                "morning\r\n Winter:\tless\r\nIt is clever.");
    made.object(69, "Jay", kPartShown | kPartAircraft, "Jay\r\nCrew:\t1");
    made.object(70, "Beetle", kPartShown, "Beetle\r\nLegs:\t6");
    made.object(100, "Heron", kPartShown | kPartShip, "Heron\r\nLegs:\t2");
    made.object(120, "Stone", kPartShown | kPartWeapon, "Stone, large\r\nWeight:\t1 kg");
    made.object(121, "Stone", 0);
    made.object(122, "Pebble", kPartShown | kPartWeapon);
    made.object(130, "destroyed object", 0);
    made.object(155, "Snail", 0, "Snail");
    made.object(163, "train", 0);
    made.object(170, "bridge", 0);
    made.object(171, "bridge", 0);
    made.object(172, "hut", 0);
    made.object(173, "tower", 0);
    made.seen[173] = false;
    made.object(193, "mast", 0);
    made.object(255, "Crow of the show", 0, "Crow the Black\r\nNATO:\tNone");
    made.object(330, "Crow of the show", 0);
    made.object(340, "Crow N 6", kPartShown | kPartAircraft, "Crow the Black");

    return made;
}

struct Program
{
    test::Vector<menu::MissionEntry> entries = test::Vector<menu::MissionEntry>(8);
    test::Vector<uint16_t> shown = test::Vector<uint16_t>(8);
    menu::MissionList list{entries, shown};
    test::Vector<ui::Shape> shapes = test::Vector<ui::Shape>(16384);
    ui::Canvas canvas{shapes};
    test::Vector<char> spoken = test::Vector<char>(65536);
    ui::Ui ui{canvas, spoken};
    test::UniquePtr<Menu> menu;
    uint64_t now = 1000;

    Program(const Encyclopedia* book, const ui::Area& area, bool touch)
    {
        menu::MenuFacts facts{!touch, touch, "1.2.3"};

        menu = test::make_unique<Menu>(list, facts);
        menu->setArea(ui, area);
        menu->setEncyclopedia(book, {});
        send({});
    }

    MenuAction send(const ui::Input& input)
    {
        ui.begin(input, now);

        const MenuAction action = menu->build(ui);

        ui.end();
        CHECK(canvas.leftOut() == 0);

        return action;
    }

    MenuAction key(Kind kind, ui::Direction direction = ui::Direction::Down)
    {
        ui::Input input;

        input.kind = kind;
        input.direction = direction;

        return send(input);
    }

    void type(std::string_view text)
    {
        ui::Input input;

        input.kind = Kind::Text;
        input.text = text;
        send(input);
    }

    ui::Box box(std::string_view name)
    {
        CAPTURE(test::String(name));
        send({});

        ui::Box box;

        CHECK(ui.find(name, box));

        return box;
    }

    MenuAction pointer(Kind kind, float x, float y, float amount = 0.0f)
    {
        ui::Input input;

        input.kind = kind;
        input.amount = amount;
        input.scroll = amount;
        ui.toPixels(x, y, input.x, input.y);

        return send(input);
    }

    MenuAction tap(std::string_view name, float across = 0.5f)
    {
        now += 2000;

        const ui::Box at = box(name);

        pointer(Kind::Down, at.x + at.w * across, at.y + at.h / 2.0f);

        return pointer(Kind::Up, at.x + at.w * across, at.y + at.h / 2.0f);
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

    // The page's rows, one of them by its title.
    void row(size_t index)
    {
        const ui::Box rows = box("objects");
        const float high = 44.0f;

        now += 2000;
        pointer(Kind::Down, rows.x + 30.0f, rows.y + (static_cast<float>(index) + 0.5f) * high);
        pointer(Kind::Up, rows.x + 30.0f, rows.y + (static_cast<float>(index) + 0.5f) * high);
        send({});
    }
};

test::Vector<test::String> titles(const Encyclopedia& book, EncyclopediaGroup group)
{
    test::Vector<test::String> all;

    for (const Encyclopedia::Entry& entry : book.entries())
    {
        if (entry.group == group)
        {
            all.push_back(test::String(entry.title.text()) + " " + test::to_string(entry.count));
        }
    }

    return all;
}
} // namespace

TEST_CASE("encyclopedia: the objects in their groups, versions together, what is no thing of its own left out")
{
    Made made = some();
    const Encyclopedia& book = made.make();
    using Titles = test::Vector<test::String>;

    CHECK(titles(book, EncyclopediaGroup::Aircraft) == Titles{"Crow the Black 4", "Jay 1"});
    CHECK(titles(book, EncyclopediaGroup::AirDefence) == Titles{"Mast 1", "Swan radar (Neck) 1"});
    CHECK(titles(book, EncyclopediaGroup::Ships) == Titles{"Heron 1"});
    CHECK(titles(book, EncyclopediaGroup::Vehicles) == Titles{"Beetle 1", "Snail 1", "Train 1"});
    CHECK(titles(book, EncyclopediaGroup::Weapons) == Titles{"Pebble 1", "Stone, large 2"});
    CHECK(titles(book, EncyclopediaGroup::Buildings) == Titles{"Bridge 2", "Hut 1"});
    CHECK(titles(book, EncyclopediaGroup::Others).empty());

    const std::optional<Encyclopedia::Place> crow = book.find(330);

    REQUIRE(crow);

    const Encyclopedia::Entry& entry = book.entries()[crow->entry];

    CHECK(crow->version == 2);
    CHECK(book.kind(entry, 0) == 68);
    CHECK(book.kind(entry, 1) == 255);
    CHECK(book.kind(entry, 3) == 340);
    CHECK(book.kind(entry, 9) == 68);
    CHECK(book.lines(entry, 1) == "NATO:\tNone");
    CHECK(book.lines(entry, 2).starts_with("NATO:\tCrow")); // without its own the entry's
    CHECK_FALSE(book.find(20));
    CHECK_FALSE(book.find(130));
    CHECK_FALSE(book.find(173)); // nothing to look at, nothing to read
    CHECK_FALSE(book.find(0));
    CHECK_FALSE(book.find(100000));
}

TEST_CASE("encyclopedia: a file of the player's missing or damaged")
{
    Made made = some();

    // No TECH.DAT: the names are the other file's.
    made.tech = {0x13, 0x37, 0xFF};

    const Encyclopedia& bare = made.make();

    CHECK(bare.texts().count() == 0);
    CHECK(titles(bare, EncyclopediaGroup::Aircraft) == test::Vector<test::String>{"Crow 1", "Crow N 6 1", "Jay 1"});
    CHECK(bare.lines(bare.entries()[0], 0).empty());

    // No SU27.EXE: only what has a text, in one group; no models at all change nothing of it.
    Made told = some();

    *told.objects = {};
    told.seen = {};

    const Encyclopedia& one = told.make();

    CHECK(one.entries().size() == titles(one, EncyclopediaGroup::Others).size());
    CHECK(one.entries().size() == 7);
    CHECK(one.find(155));

    Made none;

    CHECK(none.make().entries().empty());
}

TEST_CASE("encyclopedia: without SU27.EXE its page opens at the one group there is")
{
    Made told = some();

    *told.objects = {};

    const Encyclopedia& book = told.make();

    for (const bool phone : {false, true})
    {
        CAPTURE(phone);

        Program p(&book, phone ? ui::Area{760, 405, 1.0f} : ui::Area{1280, 720, 1.0f}, phone);

        p.tap("encyclopedia");
        CHECK_FALSE(p.says("Nothing found"));
        CHECK(p.says(book.entries()[0].title.text()));
        CHECK_FALSE(p.has("groups")); // nothing to choose from

        if (!phone)
        {
            CHECK(p.menu->model().kind == book.kind(book.entries()[0], 0));

            // A search that finds nothing still says so, and all is back after it.
            p.tap("search-objects");
            p.type("zzz");
            CHECK(p.says("Nothing found"));
            p.tap("clear-objects");
            CHECK_FALSE(p.says("Nothing found"));
        }
    }
}

TEST_CASE("encyclopedia: opened from the first page, an object chosen, turned, brought nearer, left")
{
    Made made = some();
    Program p(&made.make(), {1280, 720, 1.0f}, false);

    p.tap("encyclopedia");
    CHECK(p.menu->page() == MenuPage::Encyclopedia);
    CHECK(p.says("AIRCRAFT"));
    CHECK(p.says("Crow the Black"));
    CHECK(p.says("Service ceiling:"));
    CHECK(p.says("6000 m"));
    CHECK(p.says("It is clever."));
    CHECK(p.says("1 of 4"));

    ModelShown model = p.menu->model();

    CHECK(model.kind == 68);
    CHECK(model.fit.w > 200.0f);
    CHECK(model.fit.h > 200.0f);
    CHECK(model.under > 0);
    CHECK(model.under < p.canvas.shapes().size());

    // Dragged to the right its near side goes there: seen from more of its right; down: from higher.
    const ui::Box on = p.box("model");
    const float x = on.x + on.w / 2.0f;
    const float y = on.y + on.h / 2.0f;

    p.pointer(Kind::Down, x, y);
    p.pointer(Kind::Move, x + 50.0f, y + 25.0f);
    p.pointer(Kind::Up, x + 50.0f, y + 25.0f);
    p.send({});
    CHECK(p.menu->model().heading == test::Approx(model.heading + 20.0f));
    CHECK(p.menu->model().pitch == test::Approx(model.pitch + 10.0f));

    // The wheel and the buttons; never past its ends, and back to the first look.
    p.pointer(Kind::Wheel, x, y, 1.0f);
    p.send({});
    CHECK(p.menu->model().nearer == test::Approx(1.15f));
    CHECK(p.says("115 %"));
    p.tap("nearer", 0.95f);
    CHECK(p.says("132 %"));
    p.pointer(Kind::Wheel, x, y, 100.0f);
    p.send({});
    CHECK(p.menu->model().nearer == test::Approx(8.0f));
    p.tap("reset-look");
    p.send({});
    CHECK(p.menu->model().nearer == test::Approx(1.0f));
    CHECK(p.menu->model().heading == test::Approx(model.heading));

    // Two fingers or a gamepad, given by the application; the poles are never passed, the heading goes round.
    p.menu->turnModel(-200.0f, 1000.0f, 2.0f);
    p.send({});
    CHECK(p.menu->model().heading == test::Approx(model.heading - 80.0f + 360.0f));
    CHECK(p.menu->model().pitch == test::Approx(85.0f));
    CHECK(p.menu->model().nearer == test::Approx(2.0f));

    // The keys: Enter takes it in hand.
    p.tap("reset-look");
    p.ui.focus("model");
    p.key(Kind::Press);
    p.key(Kind::Go, ui::Direction::Right);
    p.send({});
    CHECK(p.menu->model().heading > model.heading);
    CHECK(p.key(Kind::Back).what == MenuAction::What::Nothing); // lets it go
    CHECK(p.menu->page() == MenuPage::Encyclopedia);

    // Another version keeps the look, another object has its own first one.
    p.tap("version", 0.95f);
    p.send({});
    CHECK(p.menu->model().kind == 255);
    CHECK(p.says("Crow of the show"));
    CHECK(p.menu->model().heading > model.heading);
    p.tap("version", 0.05f);
    p.tap("version", 0.05f);
    p.send({});
    CHECK(p.menu->model().kind == 340);
    p.row(1);
    CHECK(p.menu->model().kind == 69);
    CHECK(p.menu->model().heading == test::Approx(model.heading));
    CHECK_FALSE(p.has("version"));

    // The groups; one without a text says so.
    p.tap("groups", 0.99f);
    CHECK(p.says("Hut"));
    CHECK(p.menu->model().kind == 170);
    CHECK(p.says("The game has no text about this object."));

    // Left and opened again: as it was.
    CHECK(p.tap("back").what == MenuAction::What::Nothing);
    CHECK(p.menu->page() == MenuPage::Start);
    CHECK(p.ui.focused("encyclopedia"));
    CHECK(p.menu->model().kind == 0);
    p.key(Kind::Press);
    p.send({});
    CHECK(p.menu->model().kind == 170);
    p.key(Kind::Back);
    CHECK(p.menu->page() == MenuPage::Start);
}

TEST_CASE("encyclopedia: the search goes through every group")
{
    Made made = some();
    Program p(&made.make(), {1280, 720, 1.0f}, false);

    p.tap("encyclopedia");
    p.tap("search-objects");
    p.type("ston");
    CHECK(p.says("Stone, large"));
    CHECK_FALSE(p.says("Crow"));
    p.send({});
    CHECK(p.menu->model().kind == 120);

    // Its end leaves what was found, in its group.
    p.tap("clear-objects");
    p.send({});
    CHECK(p.menu->model().kind == 120);
    CHECK(p.says("Pebble"));
    p.tap("search-objects");
    p.type("of the show"); // a version's name
    p.send({});
    CHECK(p.menu->model().kind == 68);
    p.type("xyz");
    CHECK(p.says("Nothing found"));
    CHECK(p.menu->model().kind == 0);

    // A group pressed ends it too.
    p.tap("groups", 0.4f);
    CHECK(p.says("Heron"));
    CHECK(p.menu->model().kind == 100);
}

TEST_CASE("encyclopedia: from the editor at an object, and back there")
{
    Made made = some();

    for (const bool touch : {false, true})
    {
        Program p(nullptr, {1280, 720, 1.0f}, touch);

        p.menu->openEncyclopedia(121);
        p.send({});
        CHECK(p.menu->page() == MenuPage::Encyclopedia);
        CHECK(p.says("being read"));
        CHECK(p.menu->model().kind == 0);

        // It opens there once it is read.
        p.menu->setEncyclopedia(&made.make(), {});
        p.send({});
        CHECK(p.menu->model().kind == 121);
        CHECK(p.says("Stone, large"));
        CHECK(p.says("Weight:"));
        CHECK(p.says("EDITOR"));
        CHECK(p.tap("back").what == MenuAction::What::Editor);
        p.menu->openEncyclopedia(100);
        p.send({});
        CHECK(p.menu->model().kind == 100);
        CHECK(p.key(Kind::Back).what == MenuAction::What::Editor);

        // From the first page it leads to the first page again.
        p.menu->leaveEditor(MenuPage::Start);
        p.tap("encyclopedia");
        CHECK(p.says("MENU"));
        CHECK(p.tap("back").what == MenuAction::What::Nothing);
        CHECK(p.menu->page() == MenuPage::Start);
    }

    // One it has not: said, then the page as it is.
    Program p(&made.make(), {1280, 720, 1.0f}, false);

    p.menu->openEncyclopedia(130);
    p.send({});
    CHECK(p.says("Not in the encyclopedia"));
    p.key(Kind::Back);
    CHECK_FALSE(p.says("Not in the encyclopedia"));
    CHECK(p.menu->page() == MenuPage::Encyclopedia);
    CHECK(p.menu->model().kind == 68);
}

TEST_CASE("encyclopedia: without the models, without anything")
{
    Made made = some();
    Program p(&made.make(), {1280, 720, 1.0f}, false);

    p.menu->setEncyclopedia(made.book.get(), "SHPLIB.LBB: damaged");
    p.tap("encyclopedia");
    CHECK(p.says("SHPLIB.LBB: damaged"));
    CHECK(p.says("Service ceiling:"));
    CHECK(p.menu->model().kind == 0);
    CHECK_FALSE(p.has("nearer"));

    Made none;

    p.menu->setEncyclopedia(&none.make(), {});
    CHECK(p.says("no names of its objects"));
    p.tap("back");
    CHECK(p.menu->page() == MenuPage::Start);
}

TEST_CASE("encyclopedia: its page fits every window, nothing over another")
{
    Made made = some();

    struct Window
    {
        ui::Area area;
        bool touch;
    };

    for (const Window& window :
         {Window{{1280, 720, 1.0f}, false}, Window{{1000, 680, 1.0f}, false}, Window{{1920, 1080, 1.0f}, false},
          Window{{3840, 2160, 1.5f}, false}, Window{{640, 480, 1.0f}, false}, Window{{3440, 1440, 1.0f}, false},
          Window{{2360, 1640, 2.0f}, true}, Window{{2266, 1488, 2.0f}, true}})
    {
        CAPTURE(window.area.width);

        Program p(&made.make(), window.area, window.touch);

        p.box("encyclopedia");
        p.tap("encyclopedia");

        for (const std::string_view name :
             {"back", "groups", "search-objects", "objects", "version", "nearer", "reset-look", "model"})
        {
            CAPTURE(test::String(name));

            const ui::Box box = p.box(name);

            CHECK(box.x >= 0.0f);
            CHECK(box.y >= 0.0f);
            CHECK(box.right() <= p.ui.width() + 0.1f);
            CHECK(box.bottom() <= p.ui.height() + 0.1f);
            CHECK(box.h >= ui::Ui::kFinger);
        }

        const ui::Box list = p.box("objects");
        const ui::Box version = p.box("version");
        const ui::Box nearer = p.box("nearer");
        const ui::Box reset = p.box("reset-look");
        const ModelShown model = p.menu->model();

        CHECK(version.x >= list.right());
        CHECK(nearer.x >= version.right());
        CHECK(reset.x >= nearer.right());
        CHECK(model.fit.bottom() <= nearer.y);
        CHECK(model.fit.w >= 340.0f);
        CHECK(model.fit.h >= 340.0f);
        CHECK(model.cut.x >= list.right());
        CHECK(model.cut.x <= model.fit.x);
        CHECK(model.cut.right() >= model.fit.right());
    }
}

TEST_CASE("encyclopedia: on a phone the list, then the object on a page of its own")
{
    Made made = some();

    for (const ui::Area& area : {ui::Area{2796, 1290, 3.0f, 177, 0, 177, 63}, ui::Area{760, 405, 1.0f}})
    {
        CAPTURE(area.width);

        Program p(&made.make(), area, true);

        const auto fits = [&](std::initializer_list<std::string_view> names)
        {
            for (const std::string_view name : names)
            {
                CAPTURE(test::String(name));

                const ui::Box box = p.box(name);

                CHECK(box.x >= 0.0f);
                CHECK(box.y >= 0.0f);
                CHECK(box.right() <= p.ui.width() + 0.1f);
                CHECK(box.bottom() <= p.ui.height() + 0.1f);
                CHECK(box.h * p.ui.unit() / area.scale >= ui::Ui::kFinger);
            }
        };

        fits({"missions", "recordings", "network", "encyclopedia", "settings"});
        p.tap("encyclopedia");
        fits({"back", "groups", "objects"});
        CHECK_FALSE(p.has("model"));
        CHECK(p.menu->model().kind == 0);
        p.row(0);
        fits({"back", "version", "nearer", "reset-look", "model"});
        CHECK_FALSE(p.has("objects"));
        CHECK(p.says("Crow the Black"));
        CHECK(p.says("Service ceiling:"));

        const ModelShown model = p.menu->model();

        CHECK(model.kind == 68);
        CHECK(model.fit.w >= 200.0f);
        CHECK(model.fit.h >= 180.0f);
        CHECK(model.fit.bottom() <= p.box("nearer").y);
        p.tap("back");
        CHECK(p.has("objects"));
        CHECK(p.menu->page() == MenuPage::Encyclopedia);
        p.key(Kind::Back);
        CHECK(p.menu->page() == MenuPage::Start);
    }
}

#ifdef REBORN_GAME_DIR_STRING
namespace
{
test::Vector<uint8_t> gameFile(const char* name)
{
    test::Vector<uint8_t> bytes(4 * 1024 * 1024);
    std::FILE* file = std::fopen((test::String(REBORN_GAME_DIR_STRING) + "/" + name).c_str(), "rb");

    bytes.resize(file == nullptr ? 0 : std::fread(bytes.data(), 1, bytes.size(), file));

    if (file != nullptr)
    {
        std::fclose(file);
    }

    return bytes;
}
} // namespace

TEST_CASE("encyclopedia (game): every text of TECH.DAT and all the editor offers is in it")
{
    const test::Vector<uint8_t> tech = gameFile("TECH.DAT");
    auto objects = test::make_unique<data::EditorObjectTable>();

    REQUIRE(data::readEditorObjects(gameFile("SU27.EXE"), *objects));

    std::array<bool, kObjectKinds> seen{};

    seen.fill(true);
    seen[328] = false; // the runway: a model without a face

    const auto book = test::make_unique<Encyclopedia>();

    book->make(tech, *objects, seen);
    CHECK(book->texts().count() == 144);

    size_t told = 0;

    for (size_t kind = 1; kind < kObjectKinds; ++kind)
    {
        CAPTURE(kind);

        const std::optional<Encyclopedia::Place> place = book->find(kind);

        if (book->texts().of(kind).isThere())
        {
            REQUIRE(place);
            CHECK(book->entries()[place->entry].group != EncyclopediaGroup::Others);
            ++told;
        }

        const data::EditorObject& object = (*objects)[kind];
        constexpr uint8_t kOffered = data::kEditorAirDefence | data::kEditorShip | data::kEditorRadar |
                                     data::kEditorAircraftKind | data::kEditorStanding;

        if ((object.places & kOffered) != 0 && !object.nameText().empty())
        {
            CHECK(place);
        }
    }

    CHECK(told == 144);

    constexpr std::array<size_t, menu::kEncyclopediaGroups> kEntries{14, 17, 14, 21, 55, 14, 0};

    for (size_t group = 0; group < kEntries.size(); ++group)
    {
        CAPTURE(group);
        CHECK(titles(*book, static_cast<EncyclopediaGroup>(group)).size() == kEntries[group]);
    }

    const std::optional<Encyclopedia::Place> own = book->find(68);

    REQUIRE(own);
    CHECK(book->entries()[own->entry].count == 29); // the Su-27, the display one twice, the regiment's 26

    for (const Encyclopedia::Entry& entry : book->entries())
    {
        CHECK_FALSE(entry.title.empty());
    }
}
#endif
