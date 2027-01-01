// The editor's page and its map's camera used by made input over hills written here (src/editor/EditorPage.h,
// MapCamera.h; .claude/docs/mission-editor.md): a place seen and pressed is the same place, with perspective and
// without; what is dragged lands where it is let go; one step back for a whole drag; the questions before work is lost.
#include "editor/EditorPage.h"
#include "editor/MissionChecks.h"

#include "data/EditorTables.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

using namespace reborn;
using namespace reborn::editor;
using Kind = ui::Input::Kind;
using What = EditorAction::What;

namespace
{
constexpr double kUnits = 32.0;

double hills(double north, double east)
{
    return std::max(0.0, 700.0 + 600.0 * std::sin(north / 2500.0) * std::cos(east / 1900.0));
}

template <size_t kSize>
std::array<char, kSize> letters(std::string_view text)
{
    std::array<char, kSize> name{};

    std::copy(text.begin(), text.end(), name.begin());

    return name;
}

data::EditorLoad load(std::string_view name, uint16_t tasks, uint16_t usual, std::vector<uint32_t> values)
{
    data::EditorLoad one;

    one.name = letters<20>(name);
    one.tasks = tasks;
    one.usual = usual;
    std::copy(values.begin(), values.end(), one.values.begin());

    return one;
}

constexpr uint32_t kGun = 0x00010064; // weapon 1, a hundred

// Two types of this test's own, three weapons, two airfields.
FlightRules someRules()
{
    AircraftFacts first;

    first.name = letters<12>("Su-27");
    first.slowest = 200;
    first.usualSpeed = 450;
    first.fastest = 600;
    first.fastestMach = 922;
    first.lowest = 50;
    first.usualHeight = 2000;
    first.highest = 12000;
    first.emptyKg = 16000;
    first.fuelKg = 9000;
    first.rangeKm = 3000;
    first.tasks = 0x97; // none, escort, patrol, ground alert, ground attack
    first.loads = {load("Empty", 0x3FFF, 0, {kGun}), load("Long", 0x06, 0x06, {kGun, 0x20001, 0x20001, 0, 0x30002}),
                   load("Short", 0x06, 0, {kGun, 0x20001}), load("Ground", 0x80, 0x80, {kGun, 0x30004, 0x30004})};

    AircraftFacts second = first;

    second.name = letters<12>("Another");
    second.usualHeight = 7000;
    second.lowest = 1000;
    second.fuelKg = 40000;
    second.tasks = 0x81;
    second.loads = {load("Empty", 0x3FFF, 0, {}), load("Many", 0x80, 0x80, {0x30010})};

    FlightRules rules;

    rules.aircraft = {first, second};
    rules.weapons.resize(4);
    rules.weapons[1] = {letters<16>("Gun"), 1, data::kEditorWeaponGun};
    rules.weapons[2] = {letters<16>("Arrow"), 100, 4};
    rules.weapons[3] = {letters<16>("Stone"), 250, 33};
    rules.airfields = {{0.0, 0.0, 1500.0, 0.5}, {60000.0, 40000.0, 1500.0, 0.5}};

    return rules;
}

Group flight(int32_t north, int32_t east, uint8_t side, uint8_t pilot)
{
    Group group;

    group.record.side = side;
    group.record.countMinus1 = 1;
    group.record.pilots = {pilot, 1, 0, 0, 0x88, 0x13, 0, 0};
    group.load = {0x00050002};

    for (int32_t i = 0; i < 4; ++i)
    {
        data::WaypointRecord point{};

        point.z = (east + i * 6000) * 32;
        point.y = 32000;
        point.x = (north + (i & 1) * 5000) * 32;
        point.speed = 500;
        group.route.push_back(point);
    }

    return group;
}

// A mission with nothing in it, the ground's bounds about the game's map's (the whole Black Sea).
struct EmptyEditor
{
    std::vector<ui::Shape> shapes = std::vector<ui::Shape>(32768);
    ui::Canvas canvas{shapes};
    std::vector<char> spoken = std::vector<char>(8192);
    ui::Ui ui{canvas, spoken};
    MissionDocument document;
    Clipboard clipboard;
    EditorPage page{document, clipboard};

    explicit EmptyEditor(float wide, float high)
    {
        page.setFacts({});
        page.setGround(hills, {-530000.0, 270000.0, -660000.0, 640000.0, 1600.0});
        document.startNew();
        ui.setArea({wide, high}, EditorPage::kLeast, EditorPage::kUsual);
        ui.begin({}, 1000);
        page.build(ui);
        ui.end();
    }
};

struct Editor
{
    std::vector<ui::Shape> shapes = std::vector<ui::Shape>(32768);
    ui::Canvas canvas{shapes};
    std::vector<char> spoken = std::vector<char>(8192);
    ui::Ui ui{canvas, spoken};
    MissionDocument document;
    Clipboard clipboard;
    EditorPage page;
    EditorAction last;
    ItemId player = 0;
    ItemId enemy = 0;
    ItemId unit = 0;
    bool shift = false; // held

    // `shared`: another editor's clipboard, as the application gives one to every mission it opens.
    explicit Editor(bool perspective = true, bool touch = false, Clipboard* shared = nullptr)
        : page(document, shared != nullptr ? *shared : clipboard)
    {
        EditorFacts facts;

        facts.touch = touch;
        facts.rules = someRules();
        facts.units.units = {{"Launcher", UnitSign::AirDefence, 20000.0}, {"Boat", UnitSign::Ship, 0.0}};
        facts.units.objects.resize(6);
        facts.units.objects[1] = {"Launcher", 0, data::kEditorAirDefence | data::kEditorStanding};
        facts.units.objects[2] = {"Gun", 0, data::kEditorAirDefence | data::kEditorStanding};
        facts.units.objects[3] = {"Boat", 1, data::kEditorShip | data::kEditorStanding};
        facts.units.objects[4] = {"Lorry", 0, data::kEditorStanding};
        facts.units.objects[5] = {"Parked", 0, data::kEditorAircraftKind | data::kEditorStanding};
        page.setFacts(facts);
        page.camera().setPerspective(perspective, hills);
        page.setGround(hills, {-200000.0, 200000.0, -200000.0, 200000.0, 1300.0});
        document.startNew();
        player = addGroup(document, flight(-8000, -9000, 1, 4));
        enemy = addGroup(document, flight(9000, -9000, 2, 1));

        data::UnitRecord record{};

        record.flags = 0x3D;
        record.side = 2;
        record.z = 4000 * 32;
        record.x = 1000 * 32;
        unit = addUnit(document, record);
        document.select({}); // what was added is in hand
        document.saved(document.save());
        page.opened("OWN.MIS", true);
        ui.setArea({}, EditorPage::kLeast, EditorPage::kUsual);
        send({});
    }

    void send(const ui::Input& input)
    {
        ui.begin(input, 1000);

        const EditorAction action = page.build(ui);

        ui.end();

        if (action.what != What::Nothing)
        {
            last = action;
        }

        CHECK(canvas.leftOut() == 0);
    }

    void point(Kind kind, double x, double y, bool finger = false)
    {
        ui::Input input;

        input.kind = kind;
        input.finger = finger;
        input.shift = shift;
        ui.toPixels(static_cast<float>(x), static_cast<float>(y), input.x, input.y);
        send(input);
    }

    void press(double x, double y)
    {
        point(Kind::Move, x, y);
        point(Kind::Down, x, y);
        point(Kind::Up, x, y);
        send({});
    }

    // A drag from one corner of a box to the other.
    void box(double x0, double y0, double x1, double y1, bool finger = false)
    {
        point(Kind::Down, x0, y0, finger);
        point(Kind::Move, (x0 + x1) / 2.0, (y0 + y1) / 2.0, finger);
        point(Kind::Move, x1, y1, finger);
        point(Kind::Up, x1, y1, finger);
        send({});
    }

    std::array<double, 2> placeOf(const Picked& picked)
    {
        std::array<double, 2> at{};

        REQUIRE(page.placeOf(picked, at[0], at[1]));
        REQUIRE(page.overMap(at[0], at[1]));

        return at;
    }

    void type(std::string_view text)
    {
        ui::Input input;

        input.kind = Kind::Text;
        input.text = text;
        send(input);
    }

    void press(const Picked& picked)
    {
        double x = 0.0;
        double y = 0.0;

        REQUIRE(page.placeOf(picked, x, y));
        REQUIRE(page.overMap(x, y));
        press(x, y);
    }

    What tap(std::string_view name)
    {
        CAPTURE(std::string(name));
        last = {};
        send({});

        ui::Box box;

        REQUIRE(ui.find(name, box));
        press(box.x + box.w / 2.0f, box.y + box.h / 2.0f);

        return last.what;
    }

    bool shows(std::string_view name)
    {
        send({});

        ui::Box box;

        return ui.find(name, box);
    }

    bool says(std::string_view text)
    {
        send({});
        return ui.spoken().find(text) != std::string_view::npos;
    }

    void back()
    {
        ui::Input input;

        input.kind = Kind::Back;
        send(input);
        send({});
    }
};
} // namespace

TEST_CASE("editor camera: what is seen at a place is the ground of that place, in hills, both views, any zoom")
{
    for (const bool perspective : {true, false})
    {
        CAPTURE(perspective);

        MapCamera camera;

        camera.setPlace(480.0, 390.0, 940.0, 660.0);
        camera.setBounds({-200000.0, 200000.0, -200000.0, 200000.0, 1300.0});
        camera.setPerspective(perspective, hills);
        CHECK((camera.height() > 0.0) == perspective);

        for (const double scale : {3.0, 12.0, 60.0, 250.0})
        {
            CAPTURE(scale);
            camera.look(3000.0, -4000.0, scale, hills);

            for (double y = 70.0; y <= 710.0; y += 80.0)
            {
                for (double x = 20.0; x <= 940.0; x += 115.0)
                {
                    const MapPoint ground = camera.toGround(x, y, hills);
                    double backX = 0.0;
                    double backY = 0.0;

                    camera.toPage(ground, backX, backY);
                    CHECK(std::hypot(backX - x, backY - y) < 0.02);
                    CHECK(ground.up == doctest::Approx(hills(ground.north, ground.east)).epsilon(0.001));
                }
            }

            // Closer at a place: its ground stays there; so does what is put somewhere.
            const MapPoint held = camera.toGround(700.0, 200.0, hills);

            camera.zoom(1.6, 700.0, 200.0, hills);

            double x = 0.0;
            double y = 0.0;

            camera.toPage(held, x, y);
            CHECK(std::hypot(x - 700.0, y - 200.0) < 0.05);
            camera.put(held, 250.0, 500.0, hills);
            camera.toPage(held, x, y);
            CHECK(std::hypot(x - 250.0, y - 500.0) < 0.05);
        }
    }
}

TEST_CASE("editor page: the simulation's x goes up the page, its z to the right")
{
    Editor e;
    const Picked first{e.player, 0};
    const Picked second{e.player, 1}; // 5,000 m along x, 6,000 m along z
    double x0 = 0.0;
    double y0 = 0.0;
    double x1 = 0.0;
    double y1 = 0.0;

    REQUIRE(e.page.placeOf(first, x0, y0));
    REQUIRE(e.page.placeOf(second, x1, y1));
    CHECK(x1 > x0);
    CHECK(y1 < y0);
}

TEST_CASE("editor camera: the switch of the view keeps the middle and the zoom; north is up, east is right")
{
    MapCamera camera;

    camera.setPlace(480.0, 390.0, 940.0, 660.0);
    camera.look(12000.0, 7000.0, 40.0, hills);
    camera.setPerspective(false, hills);
    CHECK(camera.north() == doctest::Approx(12000.0));
    CHECK(camera.east() == doctest::Approx(7000.0));
    CHECK(camera.scale() == doctest::Approx(40.0));

    double x = 0.0;
    double y = 0.0;

    camera.toPage({12000.0 + 4000.0, 7000.0, 0.0}, x, y);
    CHECK(x == doctest::Approx(480.0));
    CHECK(y == doctest::Approx(290.0));
    camera.toPage({12000.0, 7000.0 + 4000.0, 900.0}, x, y); // without perspective a hill's top is over its foot
    CHECK(x == doctest::Approx(580.0));
    CHECK(y == doctest::Approx(390.0));
}

TEST_CASE("editor page: a mission with nothing in it starts over Crimea, no end of the map seen, whatever the window")
{
    // A PC's window, an iPad's, a very wide one.
    for (const auto& [wide, high] : {std::array{1600.0f, 900.0f}, {1376.0f, 1032.0f}, {2560.0f, 1080.0f}})
    {
        CAPTURE(wide);

        EmptyEditor e(wide, high);
        const MapCamera& camera = e.page.camera();

        const auto place = [&](double north, double east)
        {
            std::array<double, 2> at{};

            camera.toPage({north, east, 0.0}, at[0], at[1]);

            return at;
        };

        // The peninsula's ends inside the map's part of the page: right of the strip, left of the panel, below the bar.
        const double right = 2.0 * camera.middleX();

        CHECK(place(0.0, -98000.0)[0] > 84.0);
        CHECK(place(0.0, 170000.0)[0] < right);
        CHECK(place(114000.0, 0.0)[1] > 58.0);
        CHECK(place(-55000.0, 0.0)[1] < e.ui.height());

        // It fills the map one way or the other; the map's blocks end above the bar and right of the map.
        const double filledWide = (place(0.0, 170000.0)[0] - place(0.0, -98000.0)[0]) / (right - 84.0);
        const double filledHigh = (place(-55000.0, 0.0)[1] - place(114000.0, 0.0)[1]) / (e.ui.height() - 58.0);

        CHECK(std::max(filledWide, filledHigh) > 0.85);
        CHECK(place(163840.0, 0.0)[1] < 58.0);
        CHECK(place(0.0, 268000.0)[0] > right);
    }
}

TEST_CASE("editor page: a waypoint dragged lands where it is let go, the same in both views; one step back for it all")
{
    std::vector<data::WaypointRecord> landed;

    for (const bool perspective : {true, false})
    {
        CAPTURE(perspective);

        Editor e(perspective);
        const std::vector<uint8_t> before = e.document.save();

        e.press({e.player, -1});
        REQUIRE(e.document.selection() == Selection{{e.player, -1}});
        e.press({e.player, 2});
        REQUIRE(e.document.selection() == Selection{{e.player, 2}});
        CHECK(e.says("Point 2 of 3"));

        const double north = 3300.0;
        const double east = 7100.0;
        double x = 0.0;
        double y = 0.0;
        double toX = 0.0;
        double toY = 0.0;

        REQUIRE(e.page.placeOf({e.player, 2}, x, y));
        e.page.camera().toPage({north, east, hills(north, east)}, toX, toY);
        e.point(Kind::Move, x, y);
        e.point(Kind::Down, x + 3.0, y - 2.0); // not quite at its middle: it does not jump

        for (int i = 1; i <= 10; ++i)
        {
            e.point(Kind::Move, x + 3.0 + (toX - x) * i / 10.0, y - 2.0 + (toY - y) * i / 10.0);
            CHECK(e.page.busy());
        }

        e.point(Kind::Up, toX + 3.0, toY - 2.0);
        CHECK_FALSE(e.page.busy());

        const Group group = groupOf(*e.document.find(e.player));

        CHECK(group.route[2].x / kUnits == doctest::Approx(north).epsilon(0.0002));
        CHECK(group.route[2].z / kUnits == doctest::Approx(east).epsilon(0.0002));
        CHECK(group.route[2].y == 32000); // its height is the panel's
        CHECK(group.route[1].z == (-9000 + 6000) * 32);
        CHECK(e.document.changed());
        landed.push_back(group.route[2]);

        CHECK(e.tap("undo") == What::Nothing);
        CHECK(e.document.save() == before);
        CHECK_FALSE(e.document.changed());
        e.tap("redo");
        CHECK(e.document.changed());
    }

    CHECK(std::abs(landed[0].x - landed[1].x) <= 32); // a metre: a hundredth of a point of the page
    CHECK(std::abs(landed[0].z - landed[1].z) <= 32);
}

TEST_CASE("editor page: the map is moved by what is not selected; a second finger takes the first one's drag back")
{
    Editor e(true, true);
    const std::vector<uint8_t> before = e.document.save();
    double x = 0.0;
    double y = 0.0;

    REQUIRE(e.page.placeOf({e.enemy, -1}, x, y));
    e.point(Kind::Down, x, y, true);
    e.point(Kind::Move, x + 60.0, y + 45.0, true);
    e.point(Kind::Up, x + 60.0, y + 45.0, true);
    CHECK(e.document.save() == before);

    double nowX = 0.0;
    double nowY = 0.0;

    e.page.placeOf({e.enemy, -1}, nowX, nowY);
    CHECK(std::hypot(nowX - x - 60.0, nowY - y - 45.0) < 0.1);

    e.press({e.enemy, -1});
    REQUIRE(e.document.isSelected(e.enemy));
    e.page.placeOf({e.enemy, -1}, x, y);
    e.point(Kind::Down, x, y, true);
    e.point(Kind::Move, x + 80.0, y, true);
    CHECK(e.document.changed());

    const MapPoint held = e.page.camera().toGround(500.0, 350.0, hills);
    const double scale = e.page.camera().scale();

    e.page.beginGrab(500.0, 350.0);
    CHECK(e.document.save() == before);
    e.point(Kind::Cancel, 500.0, 350.0, true); // as the program does for the first finger's press
    e.page.grab(560.0, 300.0, 2.0);
    e.page.endGrab();
    CHECK(e.page.camera().scale() == doctest::Approx(scale / 2.0));
    e.page.camera().toPage(held, nowX, nowY);
    CHECK(std::hypot(nowX - 560.0, nowY - 300.0) < 0.1);
}

TEST_CASE("editor page: a box selects what is seen in it, in both views over hills; all of it moves, one undo")
{
    for (const bool perspective : {true, false})
    {
        CAPTURE(perspective);

        Editor e(perspective);
        const std::vector<uint8_t> before = e.document.save();
        const std::array<double, 2> player = e.placeOf({e.player, -1});
        const std::array<double, 2> enemy = e.placeOf({e.enemy, -1});
        const std::array<double, 2> unit = e.placeOf({e.unit, -1});

        // Just round the two flights' own marks, whatever the hills make of the ground below them.
        const double left = std::min(player[0], enemy[0]) - 3.0;
        const double right = std::max(player[0], enemy[0]) + 3.0;
        const double top = std::min(player[1], enemy[1]) - 3.0;
        const double bottom = std::max(player[1], enemy[1]) + 3.0;

        REQUIRE((unit[0] < left || unit[0] > right || unit[1] < top || unit[1] > bottom));
        e.shift = true;
        e.box(right, bottom, left, top); // from any corner
        CHECK(e.document.selection() == Selection{{e.player}, {e.enemy}});

        // With Shift beside what is selected, and begun over something selected.
        e.box(unit[0] - 3.0, unit[1] - 3.0, unit[0] + 9.0, unit[1] + 9.0);
        CHECK(e.document.selection().size() == 3);
        e.box(unit[0] - 20.0, unit[1] - 20.0, unit[0] - 6.0, unit[1] - 6.0); // nothing in it
        CHECK(e.document.selection().size() == 3);

        // A tap with Shift takes one away and adds it.
        e.press({e.unit, -1});
        CHECK(e.document.selection() == Selection{{e.player}, {e.enemy}});
        e.press({e.unit, -1});
        CHECK(e.document.selection().size() == 3);
        e.press({e.unit, -1});
        CHECK(e.document.save() == before);
        e.shift = false;

        // A drag of one of them moves both, and is one step.
        const auto at = [&e](ItemId id) { return groupOf(*e.document.find(id)).route[0]; };
        const data::WaypointRecord first = at(e.player);
        const data::WaypointRecord second = at(e.enemy);

        e.box(enemy[0], enemy[1], enemy[0] + 50.0, enemy[1] + 20.0);
        CHECK(at(e.enemy).x != second.x);
        CHECK(at(e.player).x - first.x == at(e.enemy).x - second.x);
        CHECK(at(e.player).z - first.z == at(e.enemy).z - second.z);
        e.tap("undo");
        CHECK(e.document.save() == before);
    }
}

TEST_CASE("editor page: BOX in the strip, by a finger; a second finger, Escape and the right button take the box back")
{
    for (const bool touch : {false, true})
    {
        CAPTURE(touch);

        Editor e(true, touch);
        const std::array<double, 2> enemy = e.placeOf({e.enemy, -1});
        const std::array<double, 2> unit = e.placeOf({e.unit, -1});
        const auto round = [&](const std::array<double, 2>& at)
        { e.box(at[0] - 15.0, at[1] - 15.0, at[0] + 15.0, at[1] + 15.0, touch); };

        const auto begin = [&]
        {
            e.point(Kind::Down, enemy[0] - 15.0, enemy[1] - 15.0, touch);
            e.point(Kind::Move, enemy[0] + 15.0, enemy[1] + 15.0, touch);
        };

        e.press({e.unit, -1});
        e.tap("box");
        CHECK(e.document.isSelected(e.unit)); // until a box takes another
        CHECK(e.says("Drag a box"));

        // Taken back: the selection as it was, and the mode stays.
        begin();
        e.page.beginGrab(500.0, 350.0);
        e.point(Kind::Cancel, 500.0, 350.0, touch);
        e.page.endGrab();
        CHECK(e.document.selection() == Selection{{e.unit}});
        begin();
        e.page.dropBox();
        e.point(Kind::Up, enemy[0] + 15.0, enemy[1] + 15.0, touch);
        CHECK(e.document.selection() == Selection{{e.unit}});
        begin();
        e.back();
        e.point(Kind::Up, enemy[0] + 15.0, enemy[1] + 15.0, touch);
        CHECK(e.document.selection() == Selection{{e.unit}});
        CHECK(e.says("Drag a box"));

        // It replaces; the next drag moves what it caught, so the mode is over.
        round(enemy);
        CHECK(e.document.selection() == Selection{{e.enemy}});
        CHECK_FALSE(e.says("Drag a box"));

        // With nothing in it: still BOX, nothing selected. With Shift it adds.
        e.tap("box");
        e.box(unit[0] + 40.0, unit[1] + 40.0, unit[0] + 60.0, unit[1] + 60.0, touch);
        CHECK(e.document.selection().empty());
        CHECK(e.says("Drag a box"));
        round(unit);
        CHECK(e.document.selection() == Selection{{e.unit}});
        e.tap("box");
        e.shift = true;
        round(enemy);
        e.shift = false;
        CHECK(e.document.selection().size() == 2);

        e.tap("box");
        e.back();
        CHECK_FALSE(e.says("Drag a box"));
        CHECK(e.document.selection().size() == 2);
        e.tap("box");
        e.tap("mode-done");
        CHECK_FALSE(e.says("Drag a box"));
        CHECK_FALSE(e.document.changed());
    }
}

TEST_CASE("editor page: several things in one place are asked about; a tap on nothing lets go")
{
    Editor e;
    data::TargetMarkRecord mark{};

    mark.z = 4010 * 32;
    mark.x = 1010 * 32;

    const ItemId id = addTargetMark(e.document, mark);

    e.document.select({});
    e.press({e.unit, -1});
    CHECK(e.says("Which one?"));
    CHECK(e.says("Launcher"));
    CHECK(e.document.selection().empty());
    e.tap("which-1");
    CHECK(e.document.selection() == Selection{{e.unit, -1}});
    CHECK(e.says("Air defence"));
    CHECK(e.says("20 km"));
    e.press({e.unit, -1});
    e.back();
    CHECK_FALSE(e.says("Which one?"));
    CHECK(e.document.isSelected(e.unit));
    e.back();
    CHECK(e.document.selection().empty());
    CHECK(e.page.named("mark 1") == std::optional<Picked>(Picked{id, -1}));
    CHECK(e.page.named("flight 2.3") == std::optional<Picked>(Picked{e.enemy, 3}));
    CHECK_FALSE(e.page.named("flight 3"));
    CHECK_FALSE(e.page.named("boat 1"));
}

TEST_CASE("editor page: copied, pasted beside, deleted, by the buttons and the keys")
{
    Editor e;
    const size_t items = e.document.items().size();

    CHECK_FALSE(e.shows("copy"));
    e.press({e.unit, -1});
    e.tap("copy");
    e.tap("paste");
    CHECK(e.document.items().size() == items + 1);
    CHECK_FALSE(e.document.isSelected(e.unit)); // the new one is in hand
    e.tap("delete");
    CHECK(e.document.items().size() == items);
    e.page.key(EditorKey::Paste);
    e.page.key(EditorKey::Paste);
    CHECK(e.document.items().size() == items + 2);
    e.page.key(EditorKey::Undo);
    e.page.key(EditorKey::Undo);
    e.page.key(EditorKey::Undo);
    e.page.key(EditorKey::Undo);
    CHECK_FALSE(e.document.changed());
    e.page.key(EditorKey::SelectAll);
    CHECK(e.says("3 things selected"));
}

TEST_CASE("editor page: a flight is copied whole while one of its points is in hand")
{
    Editor e;
    const size_t items = e.document.items().size();

    e.document.select({{e.enemy, 2}});
    e.tap("copy");
    e.tap("paste");
    REQUIRE(e.document.items().size() == items + 1);
    REQUIRE(e.document.selection().size() == 1);
    CHECK(e.document.selection().front().id != e.enemy);
    CHECK(groupOf(*e.document.find(e.document.selection().front().id)).route.size() == 4);
}

TEST_CASE("editor page: what was copied in one mission is pasted into another")
{
    Clipboard clipboard;

    {
        Editor from(true, false, &clipboard);

        CHECK_FALSE(from.shows("paste"));
        from.document.select({{from.enemy, -1}});
        from.tap("copy");
    }

    Editor to(true, false, &clipboard);
    const size_t items = to.document.items().size();

    to.tap("paste");
    CHECK(to.document.items().size() == items + 1);
    CHECK(to.says("Flight 3"));
}

TEST_CASE("editor page: what is pasted never lies on what was pasted before")
{
    Editor e;

    // The place of the thing in hand, in metres.
    const auto place = [&e]()
    {
        REQUIRE(e.document.selection().size() == 1);

        const MapPoint at = e.page.groundOf(e.document.selection().front());

        return std::array<double, 2>{at.north, at.east};
    };

    const auto apart = [](const std::array<double, 2>& a, const std::array<double, 2>& b)
    { return std::hypot(a[0] - b[0], a[1] - b[1]); };

    for (const ItemId thing : {e.unit, e.enemy})
    {
        CAPTURE(thing);
        e.document.select({{thing, -1}});

        std::vector<std::array<double, 2>> places{place()};

        e.page.key(EditorKey::Copy);

        for (int i = 0; i < 4; ++i)
        {
            e.page.key(EditorKey::Paste);
            places.push_back(place());
        }

        const double step = apart(places[0], places[1]);

        CHECK(step > 0.0);

        for (size_t i = 0; i < places.size(); ++i)
        {
            for (size_t j = 0; j < i; ++j)
            {
                CAPTURE(i);
                CAPTURE(j);
                CHECK(apart(places[i], places[j]) > 0.9 * step);
            }
        }

        // Taken back, the place is free again; copied again from the first, it is not.
        e.page.key(EditorKey::Undo);
        e.page.key(EditorKey::Paste);
        CHECK(apart(place(), places.back()) == 0.0);
        e.document.select({{thing, -1}});
        e.page.key(EditorKey::Copy);
        e.page.key(EditorKey::Paste);
        CHECK(apart(place(), places.back()) > 0.9 * step);
    }
}

TEST_CASE("editor page: saving, the name of a copy, one of that name, leaving with work not saved")
{
    Editor e;

    CHECK_FALSE(e.shows("save")); // nothing to save
    CHECK(e.tap("menu") == What::Leave);
    e.press({e.unit, -1});
    e.tap("delete");
    CHECK(e.tap("save") == What::Save);
    CHECK(e.last.name == "OWN.MIS");
    CHECK(e.last.replace);
    CHECK(e.tap("menu") == What::Nothing);
    CHECK(e.says("The mission is not saved"));
    CHECK(e.tap("stay") == What::Nothing);
    e.tap("menu");
    CHECK(e.tap("save-leave") == What::SaveLeave);
    e.tap("menu");
    CHECK(e.tap("throw-away") == What::Leave);

    e.page.opened("GAME.MIS", false);
    CHECK(e.tap("save") == What::Nothing);
    CHECK(e.says("Save the mission as"));
    CHECK(e.tap("save-it") == What::Save);
    CHECK(e.last.name == "GAME.MIS");
    CHECK_FALSE(e.last.replace);
    e.page.askReplace("GAME.MIS", What::Save);
    CHECK(e.tap("keep") == What::Nothing);
    CHECK(e.says("Save the mission as"));
    e.back();
    e.page.askReplace("GAME.MIS", What::SaveLeave);
    CHECK(e.tap("replace") == What::SaveLeave);
    CHECK(e.last.replace);
    e.page.savedAs("GAME.MIS");
    CHECK(e.page.own());
}

TEST_CASE("editor page: a save that would lose the recording behind the mission asks first")
{
    Editor e;
    std::vector<uint8_t> file = e.document.save();

    file.insert(file.end(), {0xD, 0, 1, 2, 3});

    const auto open = [&](std::string_view name, bool own)
    {
        REQUIRE(e.document.open(file) == data::MissionError::None);
        REQUIRE(e.document.hasTail());
        e.page.opened(name, own);
    };

    const auto change = [&e] { REQUIRE(setTitle(e.document, "x")); };
    constexpr std::string_view kAsked = "A recording would be lost";

    open("folder/LONG.MIS", true);
    CHECK_FALSE(e.shows("save")); // not changed: nothing is lost
    change();
    CHECK(e.tap("save") == What::Nothing);
    CHECK(e.says(kAsked));
    CHECK(e.tap("not-saved") == What::Nothing);
    CHECK_FALSE(e.says(kAsked));
    CHECK(e.page.key(EditorKey::Save).what == What::Nothing);
    CHECK(e.says(kAsked));
    e.back();
    CHECK_FALSE(e.says(kAsked));
    CHECK(e.document.hasTail());

    // As a new one: under another name, the old file as it is.
    e.tap("save");
    CHECK(e.tap("save-new") == What::Nothing);
    CHECK(e.says("Save the mission as"));
    CHECK(e.tap("save-it") == What::Save);
    CHECK(e.last.name == "LONG 2.MIS");
    CHECK_FALSE(e.last.replace);

    // Over it, also on the way out and to a share; once.
    e.tap("menu");
    CHECK(e.tap("save-leave") == What::Nothing);
    CHECK(e.says(kAsked));
    CHECK(e.tap("save-anyway") == What::SaveLeave);
    e.tap("share");
    CHECK(e.tap("save-share") == What::Nothing);
    CHECK(e.tap("save-anyway") == What::SaveShare);
    e.tap("save");
    CHECK(e.tap("save-anyway") == What::Save);
    CHECK(e.last.name == "folder/LONG.MIS");
    CHECK(e.last.replace);
    e.document.saved(e.document.save());
    e.page.savedAs("folder/LONG.MIS");
    REQUIRE(setTitle(e.document, "y"));
    CHECK(e.tap("save") == What::Save);

    // A game's mission is saved as a copy: its file keeps its own.
    open("GAME.MIS", false);
    change();
    CHECK(e.tap("save") == What::Nothing);
    CHECK_FALSE(e.says(kAsked));
    CHECK(e.says("Save the mission as"));
    e.back();

    // Work that was left holds no recording; the page is told of the file's.
    e.document.saved(e.document.save());
    e.page.opened("LONG.MIS", true, true);
    REQUIRE(setTitle(e.document, "z"));
    e.tap("save");
    CHECK(e.says(kAsked));
}

TEST_CASE("editor page: shared as it was saved; with work not saved a question first")
{
    Editor e;

    CHECK(e.tap("share") == What::Share); // nothing to save
    e.press({e.unit, -1});
    e.tap("delete");
    CHECK(e.tap("share") == What::Nothing);
    CHECK(e.says("The mission is not saved"));
    CHECK(e.tap("not-shared") == What::Nothing);
    CHECK_FALSE(e.says("The mission is not saved"));
    e.tap("share");
    e.back();
    CHECK_FALSE(e.says("The mission is not saved"));
    e.tap("share");
    CHECK(e.tap("share-saved") == What::Share);
    CHECK(e.document.changed()); // the work stays
    e.tap("share");
    CHECK(e.tap("save-share") == What::SaveShare);
    CHECK(e.last.name == "OWN.MIS");
    CHECK(e.last.replace);

    // One that is no file of the player's yet is saved under a name first, also over another of that name.
    e.page.opened("GAME.MIS", false);
    CHECK(e.tap("share") == What::Nothing);
    CHECK(e.says("Save the mission, then share it"));
    CHECK(e.tap("save-it") == What::SaveShare);
    CHECK(e.last.name == "GAME.MIS");
    CHECK_FALSE(e.last.replace);
    e.page.askReplace("GAME.MIS", What::SaveShare);
    CHECK(e.tap("replace") == What::SaveShare);

    // A plain save after it only saves.
    CHECK(e.tap("save") == What::Nothing);
    CHECK(e.says("Save the mission as"));
    CHECK(e.tap("save-it") == What::Save);
}

TEST_CASE("editor page: on a touch device the keyboard is told of the name's buttons too")
{
    for (const bool touch : {false, true})
    {
        Editor e;

        e.page.setTouch(touch);
        e.page.opened("GAME.MIS", false);
        e.tap("save");

        ui::Box place;
        float caret = 0.0f;

        REQUIRE(e.ui.typing(place, caret));

        ui::Box field;
        ui::Box button;

        REQUIRE(e.ui.find("name", field));
        REQUIRE(e.ui.find("save-it", button));
        field = e.ui.inPixels(field);
        button = e.ui.inPixels(button);
        CHECK(place.y == field.y);
        CHECK((place.bottom() > button.bottom()) == touch);
        CHECK((place.h == field.h) == !touch);
    }
}

TEST_CASE("editor page: a mission nobody flies is not flown and says why; the map's view is switched")
{
    Editor e;

    CHECK(e.tap("fly") == What::Fly);
    e.press({e.player, -1});
    e.tap("delete");
    CHECK(e.tap("fly") == What::Nothing);
    CHECK(e.says("Nobody flies as you"));
    e.tap("ok");
    e.tap("more");

    ui::Box box;

    REQUIRE(e.ui.find("map-view", box));
    e.press(box.x + box.w * 0.75f, box.y + box.h / 2.0f);
    CHECK(e.last.what == What::MapView);
    CHECK_FALSE(e.page.camera().perspective());
}

TEST_CASE("editor page: a flight with a single point is not flown and says why, but one that waits on the ground")
{
    Editor e;
    Group group = groupOf(*e.document.find(e.player));

    group.route.resize(1);
    REQUIRE(setRoute(e.document, e.player, group.route));
    CHECK(e.tap("fly") == What::Nothing);
    CHECK(e.says("The mission cannot be flown yet"));
    CHECK(e.says("a single point"));
    CHECK(e.says("Flight 1"));
    e.tap("ok");
    e.document.undo();
    CHECK(e.tap("fly") == What::Fly);

    // The enemy's: on the ground alert one point is right.
    Group enemy = groupOf(*e.document.find(e.enemy));

    enemy.route.resize(1);
    REQUIRE(setRoute(e.document, e.enemy, enemy.route));
    CHECK(e.tap("fly") == What::Nothing);
    e.tap("ok");
    enemy.record.task = 4;
    REQUIRE(setGroup(e.document, e.enemy, enemy.record));
    CHECK(e.tap("fly") == What::Fly);
}

TEST_CASE("editor: the names a mission can be saved under")
{
    CHECK(isMissionName("MY MISSION-2_b"));

    for (const char* name : {"", " A", "A ", "A.B", "A/B", "..", "A\\B", "\xC3\xA1", "A:B"})
    {
        CAPTURE(std::string(name));
        CHECK_FALSE(isMissionName(name));
    }
}

namespace
{
// Rows of the list `loads`, 64 points high.
void pickLoad(Editor& e, size_t at)
{
    ui::Box box;

    REQUIRE(e.ui.find("loads", box));
    e.press(box.x + 60.0f, box.y + 32.0f + 64.0f * static_cast<float>(at));
}

void pickOf(Editor& e, std::string_view row, int value)
{
    e.tap(row);
    e.tap("pick-" + std::to_string(value));
}

Group inHand(const Editor& e)
{
    REQUIRE_FALSE(e.document.selection().empty());
    return groupOf(*e.document.find(e.document.selection().front().id));
}
} // namespace

TEST_CASE("editor page: a new mission: your flight from an airfield, its points, a landing; then an enemy's")
{
    for (const bool touch : {false, true})
    {
        CAPTURE(touch);

        Editor e(true, touch);

        e.document.startNew();
        e.page.opened("", false);
        e.send({});
        e.page.camera().look(28000.0, 20000.0, 170.0, hills);

        const auto at = [&e](double north, double east)
        {
            double x = 0.0;
            double y = 0.0;

            e.page.camera().toPage({north, east, hills(north, east)}, x, y);
            REQUIRE(e.page.overMap(x, y));
            e.press(x, y);
        };

        CHECK(e.tap("fly") == What::Nothing); // nobody flies
        e.tap("ok");
        e.tap("add-flight");
        CHECK(e.says("where your flight begins"));
        at(0.0, 0.0); // the airfield
        CHECK(e.says("Tap the map to add points"));
        at(20000.0, 5000.0);
        at(30000.0, 30000.0);
        at(60000.0, 40000.0); // the other one
        at(45000.0, 35000.0); // before the landing
        e.tap("mode-done");

        Group group = inHand(e);

        REQUIRE(group.route.size() == 5);
        CHECK(group.record.pilots[0] == 4);
        CHECK(group.record.side == 1);
        CHECK(group.record.task == 2);
        CHECK(fuelOf(group.record) == 4500);
        CHECK(group.load == std::vector<uint32_t>{kGun, 0x20001, 0x20001, 0, 0x30002});
        CHECK(group.route[0].kind == 1);
        CHECK(group.route[0].x == 0);
        CHECK(group.route[0].y == 0);
        CHECK(group.route[1].kind == 0);
        CHECK(group.route[1].y == 2000 * 32);
        CHECK(group.route[1].speed == 450);
        CHECK(std::abs(group.route[3].x - 45000 * 32) < 100 * 32);
        CHECK(group.route[4].kind == 2);
        CHECK(group.route[4].x == 60000 * 32);
        CHECK(group.route[4].z == 40000 * 32);
        CHECK(group.route[4].speed == 0);
        CHECK(e.tap("fly") == What::Fly);

        // Its side is the mission's.
        e.tap("tab");
        e.document.select({{e.document.selection().front().id, -1}});

        ui::Box tabs;

        REQUIRE(e.ui.find("tab", tabs));
        e.press(tabs.x + 20.0f, tabs.y + 20.0f);
        pickOf(e, "side", 2);
        CHECK(e.document.head().playerSide == 2);
        e.tap("undo");
        CHECK(e.document.head().playerSide == 1);

        // Another flight: of the computer, in the air.
        e.tap("aircraft");
        CHECK(e.says("where the flight begins"));
        at(20000.0, 20000.0);
        e.tap("mode-done");
        group = inHand(e);
        CHECK(group.record.pilots[0] == 1);
        CHECK(group.route.size() == 1);
        CHECK(group.route[0].kind == 0);
        e.tap("undo");
        CHECK(e.document.items().size() == 1);
    }
}

TEST_CASE("editor page: while points are added one of them is chosen by a tap and moved by a drag")
{
    for (const bool touch : {false, true})
    {
        CAPTURE(touch);

        Editor e(true, touch);

        e.document.startNew();
        e.page.opened("", false);
        e.send({});
        e.page.camera().look(28000.0, 20000.0, 170.0, hills);

        const auto place = [&e](double north, double east, double& x, double& y)
        {
            e.page.camera().toPage({north, east, hills(north, east)}, x, y);
            REQUIRE(e.page.overMap(x, y));
        };

        double x = 0.0;
        double y = 0.0;

        const auto at = [&](double north, double east)
        {
            place(north, east, x, y);
            e.press(x, y);
        };

        e.tap("add-flight");
        at(0.0, 0.0); // the airfield
        at(20000.0, 5000.0);
        at(30000.0, 30000.0);
        at(15000.0, 40000.0);
        REQUIRE(inHand(e).route.size() == 4);

        // A tap on the second point: chosen, no other put on it.
        at(20000.0, 5000.0);
        CHECK(inHand(e).route.size() == 4);
        CHECK(e.document.selection().front().point == 1);

        // Dragged: the point goes, the map stays.
        const double north = e.page.camera().north();
        const double east = e.page.camera().east();

        place(20000.0, 5000.0, x, y);

        double toX = 0.0;
        double toY = 0.0;

        place(24000.0, 12000.0, toX, toY);
        e.point(Kind::Down, x, y, touch);
        e.point(Kind::Move, (x + toX) / 2.0, (y + toY) / 2.0, touch);
        e.point(Kind::Move, toX, toY, touch);
        e.point(Kind::Up, toX, toY, touch);
        CHECK(e.page.camera().north() == north);
        CHECK(e.page.camera().east() == east);
        REQUIRE(inHand(e).route.size() == 4);
        CHECK(std::abs(inHand(e).route[1].x - 24000 * 32) < 200 * 32);
        CHECK(std::abs(inHand(e).route[1].z - 12000 * 32) < 200 * 32);

        // Still adding: the next one comes after it.
        CHECK(e.says("Tap the map to add points"));
        at(27000.0, 20000.0);
        REQUIRE(inHand(e).route.size() == 5);
        CHECK(std::abs(inHand(e).route[2].x - 27000 * 32) < 200 * 32);

        // A drag beside every point still moves the map.
        place(45000.0, 10000.0, x, y);
        e.point(Kind::Down, x, y, touch);
        e.point(Kind::Move, x + 80.0, y, touch);
        e.point(Kind::Up, x + 80.0, y, touch);
        CHECK(e.page.camera().east() != east);
        CHECK(inHand(e).route.size() == 5);

        // The last point chosen, then the airfield it began from: the landing.
        at(15000.0, 40000.0);
        CHECK(e.document.selection().front().point == 4);
        at(0.0, 0.0);
        REQUIRE(inHand(e).route.size() == 6);
        CHECK(inHand(e).route[5].kind == 2);
    }
}

TEST_CASE("editor page: a flight's aircraft, task, number, pilots; its weapons kept until others are chosen")
{
    Editor e;

    e.press(Picked{e.enemy});

    const std::vector<uint32_t> own = inHand(e).load;
    ui::Box tabs;

    REQUIRE(e.ui.find("tab", tabs));
    e.press(tabs.x + 20.0f, tabs.y + 20.0f);
    pickOf(e, "task", 7);
    CHECK(inHand(e).record.task == 7);
    CHECK(inHand(e).load == own);
    e.tap("chance");
    CHECK((inHand(e).record.flags & 0x40) != 0);
    pickOf(e, "pilot-2", 3);
    CHECK(inHand(e).record.pilots[1] == 3);

    // Several presses of one control: one step back.
    ui::Box count;

    REQUIRE(e.ui.find("count", count));
    e.press(count.right() - 10.0f, count.y + 10.0f);
    e.press(count.right() - 10.0f, count.y + 10.0f);
    e.press(count.right() - 10.0f, count.y + 10.0f);
    CHECK(inHand(e).record.countMinus1 == 3);
    e.tap("undo");
    CHECK(inHand(e).record.countMinus1 == 1);

    // You fly this one: no more the other.
    pickOf(e, "pilot-1", 4);
    CHECK(inHand(e).record.pilots[0] == 4);
    CHECK(groupOf(*e.document.find(e.player)).record.pilots[0] == 3);
    CHECK(e.document.head().playerSide == 2);
    e.tap("undo");
    CHECK(groupOf(*e.document.find(e.player)).record.pilots[0] == 4);
    CHECK(e.document.head().playerSide == 1);

    e.press(tabs.x + tabs.w / 2.0f, tabs.y + 20.0f);
    CHECK(e.says("As in the file"));
    pickLoad(e, 2); // as in the file, empty, ground
    CHECK(inHand(e).load == std::vector<uint32_t>{kGun, 0x30004, 0x30004});
    CHECK(e.says("8 Stone"));
    CHECK_FALSE(e.says("As in the file"));
    e.tap("undo");
    CHECK(inHand(e).load == own);

    ui::Box fuel;

    REQUIRE(e.ui.find("fuel", fuel));
    e.press(fuel.right() - 5.0f, fuel.y + fuel.h / 2.0f);
    CHECK(fuelOf(inHand(e).record) == 9000);

    // Another type: its own weapons, the same part of its fuel, heights it flies; one step back.
    e.press(tabs.x + 20.0f, tabs.y + 20.0f);
    pickOf(e, "type", 1);
    CHECK(inHand(e).record.type == 1);
    CHECK(inHand(e).load == std::vector<uint32_t>{0x30010});
    CHECK(fuelOf(inHand(e).record) == 40000);
    CHECK(inHand(e).route[1].y == 1000 * 32);
    e.tap("undo");
    CHECK(inHand(e).record.type == 0);
    CHECK(inHand(e).load == own);

    // Beside the route the whole flight is deleted, whichever point was in hand.
    e.document.select({{e.enemy, 2}});
    CHECK(e.says("DELETE FLIGHT"));
    e.tap("delete");
    CHECK(e.document.find(e.enemy) == nullptr);
}

TEST_CASE("editor page: a flight on ground alert has the one point it waits at, as the original's editor keeps it")
{
    Editor e;

    e.press(Picked{e.enemy});

    ui::Box tabs;

    REQUIRE(e.ui.find("tab", tabs));
    e.press(tabs.x + 20.0f, tabs.y + 20.0f);

    const Group before = inHand(e);

    REQUIRE(before.route.size() > 1);
    REQUIRE(before.record.task != 4);

    // The task chosen: the route is its first point alone; one step back brings the task and the route again.
    pickOf(e, "task", 4);
    CHECK(inHand(e).record.task == 4);
    REQUIRE(inHand(e).route.size() == 1);
    CHECK(inHand(e).route[0].x == before.route[0].x);
    CHECK(e.tap("fly") == What::Fly);
    e.document.undo();
    CHECK(groupOf(*e.document.find(e.enemy)).route.size() == before.route.size());
    CHECK(groupOf(*e.document.find(e.enemy)).record.task == before.record.task);

    // A mission that brings such a flight with a route (the simulation would fly it at once): FLY names it.
    Group enemy = groupOf(*e.document.find(e.enemy));

    enemy.record.task = 4;
    REQUIRE(setGroup(e.document, e.enemy, enemy.record));
    CHECK(checkMission(e.document).back() == FoundFault{MissionFault::GroundAlertRoute, e.enemy});
    CHECK(isGrave(MissionFault::GroundAlertRoute));
    CHECK(e.tap("fly") == What::Nothing);
    CHECK(e.says("ground alert"));
    e.tap("ok");
}

TEST_CASE("editor page: when a flight comes; the player's is there from the beginning, else FLY asks")
{
    constexpr int32_t kMinute = 960;
    constexpr uint32_t kHour = 60 * kMinute;
    Editor e;

    const auto part = [&e](std::string_view name, float middle, std::string_view typed)
    {
        e.send({});

        ui::Box box;

        REQUIRE(e.ui.find(name, box));

        const float each = (box.w - 2.0f * box.h) / 3.0f;

        e.press(box.x + box.h + each * (middle + 0.5f), box.y + box.h / 2.0f);

        ui::Input input;

        input.kind = Kind::Text;
        input.text = typed;
        e.send(input);
        e.send({});
    };

    const auto flightTab = [&e](ItemId id)
    {
        e.document.select({{id, 0}});
        e.send({});

        ui::Box tabs;

        REQUIRE(e.ui.find("tab", tabs));
        e.press(tabs.x + 20.0f, tabs.y + 20.0f);
    };

    // Another's: it comes later than the mission begins.
    flightTab(e.enemy);
    CHECK(e.says("Comes at"));
    CHECK(e.shows("chance"));
    part("comes", 0.0f, "2030");
    CHECK(inHand(e).record.startTime == 510 * kMinute);
    CHECK(e.document.head().clock == 12 * kHour);
    CHECK(e.says("20:30:00"));
    part("comes", 0.0f, "08"); // before the mission: at once
    CHECK(inHand(e).record.startTime == 0);
    CHECK(e.says("12:00:00"));

    // The player's: the mission's own time.
    flightTab(e.player);
    CHECK(e.says("Starts at"));
    CHECK_FALSE(e.shows("chance"));
    part("comes", 0.0f, "20");
    CHECK(inHand(e).record.startTime == 0);
    CHECK(e.document.head().clock == 20 * kHour);
    CHECK(e.tap("fly") == What::Fly);

    // One that comes later, as an older file or this program's own before had it.
    data::FlightGroupRecord record = groupOf(*e.document.find(e.player)).record;

    record.startTime = 88 * kMinute;
    REQUIRE(setGroup(e.document, e.player, record));
    CHECK(e.tap("fly") == What::Nothing);
    CHECK(e.says("You come only at 21:28:00"));
    CHECK(e.says("The mission begins at 20:00:00"));
    CHECK(e.tap("not-yet") == What::Nothing);
    CHECK(e.document.head().clock == 20 * kHour);
    e.tap("fly");
    CHECK(e.tap("wait-for-me") == What::Fly);
    CHECK(groupOf(*e.document.find(e.player)).record.startTime == 88 * kMinute);
    e.tap("fly");
    CHECK(e.tap("start-now") == What::Fly);
    CHECK(groupOf(*e.document.find(e.player)).record.startTime == 0);
    CHECK(e.document.head().clock == 21 * kHour + 28 * kMinute);
    CHECK(e.tap("fly") == What::Fly); // nothing more to ask

    record.startTime = 0;
    record.flags = 0x40;
    REQUIRE(setGroup(e.document, e.player, record));
    flightTab(e.player);
    CHECK(e.shows("chance")); // to be taken off
    e.tap("fly");
    CHECK(e.says("You come by chance only"));
    CHECK(e.tap("start-now") == What::Fly);
    CHECK(groupOf(*e.document.find(e.player)).record.flags == 0);
}

TEST_CASE("editor page: a point's action, height, speed and arrival; a take-off dragged stands on an airfield")
{
    Editor e;

    e.press(Picked{e.player});
    e.tap("point-after");
    e.tap("point-after"); // point 1

    const auto press = [&e](std::string_view name, bool more)
    {
        e.send({});

        ui::Box box;

        REQUIRE(e.ui.find(name, box));
        e.press(more ? box.right() - 10.0f : box.x + 10.0f, box.y + 10.0f);
    };

    press("height", true);
    CHECK(inHand(e).route[1].y == 1050 * 32);
    press("height", false);
    press("height", false);
    CHECK(inHand(e).route[1].y == 950 * 32);
    press("speed", true); // 500 is 900 km/h
    CHECK(inHand(e).route[1].speed == 505);
    press("arrival", false);
    CHECK(inHand(e).route[1].speed > 505);

    const int16_t fast = inHand(e).route[1].speed;

    press("arrival", true);
    CHECK(inHand(e).route[1].speed < fast);

    // Written, it is met by the speed as near as the type can fly.
    {
        ui::Box box;

        REQUIRE(e.ui.find("arrival", box));
        e.press(box.x + box.h + 5.0f, box.y + box.h / 2.0f); // the hours

        ui::Input input;

        input.kind = Kind::Text;
        input.text = "13";
        e.send(input);
        e.send({});
        CHECK(inHand(e).route[1].speed == 200); // the slowest
        e.tap("undo");
    }

    pickOf(e, "action", 3);
    CHECK(inHand(e).route[1].kind == 3);

    e.tap("point-before");
    pickOf(e, "action", 1);
    CHECK(inHand(e).route[0].kind == 1);
    CHECK(inHand(e).route[0].x == 0); // the nearest airfield
    CHECK(inHand(e).route[0].speed == 0);
    e.page.camera().look(20000.0, 10000.0, 150.0, hills);

    double x = 0.0;
    double y = 0.0;

    REQUIRE(e.page.placeOf({e.player, 0}, x, y));

    double toX = 0.0;
    double toY = 0.0;

    e.page.camera().toPage({50000.0, 30000.0, 0.0}, toX, toY);
    e.point(Kind::Move, x, y);
    e.point(Kind::Down, x, y);
    e.point(Kind::Move, toX, toY);
    e.point(Kind::Up, toX, toY);
    CHECK(inHand(e).route[0].x == 60000 * 32);
    e.tap("undo");
    CHECK(inHand(e).route[0].x == 0);
    pickOf(e, "action", 0); // in the air again
    CHECK(inHand(e).route[0].y == 2000 * 32);
}

TEST_CASE("editor page: a height, a speed and a course in hand go by larger steps and are written")
{
    Editor e;

    e.press(Picked{e.player});
    e.tap("point-after");
    e.tap("point-after"); // point 1

    const std::vector<uint8_t> before = e.document.save();

    const auto press = [&e](std::string_view name, float from) // of its width
    {
        e.send({});

        ui::Box box;

        REQUIRE(e.ui.find(name, box));
        e.press(box.x + box.w * from, box.y + box.h / 2.0f);
    };

    const auto point = [&e] { return inHand(e).route[1]; };

    const auto enter = [&e]
    {
        ui::Input input;

        input.kind = Kind::Press;
        e.send(input);
        e.send({});
    };

    press("height", 0.5f);
    CHECK(e.document.save() == before);
    press("height", 0.95f);
    press("height", 0.95f);
    press("height", 0.95f);
    CHECK(point().y == 4000 * 32);
    press("height", 0.05f);
    CHECK(point().y == 3000 * 32);
    e.tap("undo"); // all of them one step
    CHECK(e.document.save() == before);

    // Written: a step of its own, between the presses of the same number.
    press("height", 0.95f);
    CHECK(point().y == 1050 * 32);
    press("height", 0.5f);
    e.type("2345");
    CHECK(point().y == 1050 * 32); // not yet
    enter();
    CHECK(point().y == 2345 * 32);
    press("height", 0.95f);
    CHECK(point().y == 2400 * 32);
    e.tap("undo");
    CHECK(point().y == 2345 * 32);
    e.tap("undo");
    CHECK(point().y == 1050 * 32);
    e.tap("undo");
    CHECK(e.document.save() == before);

    // What the type cannot fly is held; Escape leaves it. A press on a number above takes what was written below.
    press("height", 0.5f);
    e.type("99999");
    enter();
    CHECK(point().y == 12000 * 32);
    press("height", 0.5f);
    e.type("500");
    e.back();
    CHECK(point().y == 12000 * 32);
    press("height", 0.5f);
    e.type("3000");
    enter();
    press("speed", 0.5f); // 900 km/h
    press("speed", 0.05f);
    CHECK(point().speed == 444); // 800 km/h
    press("speed", 0.5f);        // let go
    press("speed", 0.5f);
    e.type("720");
    press("height", 0.5f);
    CHECK(point().speed == 400);
    CHECK(point().y == 3000 * 32);

    // A unit's course: by right angles, and round.
    e.press({e.unit, -1});

    const auto course = [&e] { return courseOf(e.document.find(e.unit)->as<data::UnitRecord>().heading); };

    REQUIRE(course() == 0);
    press("course", 0.95f);
    CHECK(course() == 10);
    press("course", 0.5f);
    press("course", 0.95f);
    CHECK(course() == 90);
    press("course", 0.05f);
    press("course", 0.05f);
    CHECK(course() == 270);
    e.type("45");
    enter();
    CHECK(course() == 45);
}

TEST_CASE("editor page: units, objects and targets put on the map one after another and changed")
{
    for (const bool touch : {false, true})
    {
        CAPTURE(touch);

        Editor e(false, touch);

        e.document.startNew();
        e.page.opened("", false);
        e.send({});
        e.page.camera().look(0.0, 0.0, 100.0, hills);

        const auto at = [&e](double north, double east)
        {
            double x = 0.0;
            double y = 0.0;

            e.page.camera().toPage({north, east, hills(north, east)}, x, y);
            REQUIRE(e.page.overMap(x, y));
            e.press(x, y);
        };

        const auto unit = [&e](size_t index) { return e.document.items()[index].as<data::UnitRecord>(); };

        const auto kind = [&e, touch](size_t index)
        {
            e.send({});

            ui::Box list;

            REQUIRE(e.ui.find("kinds", list));

            const float high = touch ? 50.0f : 42.0f;

            e.press(list.x + 40.0f, list.y + high * (static_cast<float>(index) + 0.5f));
        };

        e.tap("defence");
        CHECK(e.says("Tap the map where it stands"));
        CHECK(e.says("Launcher"));
        at(5000.0, 2000.0);
        kind(1);
        CHECK(e.says("Gun"));
        at(-5000.0, 2000.0);
        REQUIRE(e.document.items().size() == 2);
        CHECK(unit(0).kind == 1);
        CHECK(unit(0).type == 0);
        CHECK(unit(0).side == 2); // the other one's
        CHECK(unit(0).skill == 1);
        CHECK(unit(0).flags == 0x0C);
        CHECK(unit(0).y == 0);
        CHECK(std::abs(unit(0).x - 5000 * 32) < 100 * 32);
        CHECK(unit(1).kind == 2);
        e.tap("ship");
        at(0.0, -20000.0);
        CHECK(unit(2).type == 1);
        CHECK(unit(2).kind == 3);
        e.tap("object");
        CHECK(e.says("does not fight"));
        pickOf(e, "side", 1);
        kind(1); // after the lorry the aircraft
        at(10000.0, 10000.0);
        CHECK(unit(3).type == 0xFF);
        CHECK(unit(3).kind == 5);
        CHECK(unit(3).side == 1);
        CHECK(unit(3).skill == 0xFF);
        e.tap("target");
        at(-10000.0, -10000.0);
        REQUIRE(e.document.items().size() == 5);
        CHECK(e.document.items()[4].as<data::TargetMarkRecord>().mode == 0);
        e.tap("mode-done");

        // Each in hand.
        const std::vector<uint8_t> before = e.document.save();

        CHECK(e.says("To attack"));

        ui::Box modes;

        REQUIRE(e.ui.find("mark-mode", modes));
        e.press(modes.right() - 20.0f, modes.y + 20.0f);
        CHECK(e.document.items()[4].as<data::TargetMarkRecord>().mode == 1);
        CHECK(e.says("To defend"));
        e.document.select({{e.document.items()[0].id, -1}});
        CHECK(e.says("reach 20 km"));
        pickOf(e, "skill", 3);
        pickOf(e, "side", 3);
        e.tap("chance");
        kind(1);
        CHECK(unit(0).skill == 3);
        CHECK(unit(0).side == 3);
        CHECK(unit(0).flags == 0x4C);
        CHECK(unit(0).kind == 2);

        ui::Box course;

        REQUIRE(e.ui.find("course", course));

        for (int i = 0; i < 9; ++i)
        {
            e.press(course.right() - 10.0f, course.y + 10.0f);
        }

        CHECK(courseOf(unit(0).heading) == 90);
        CHECK(e.says("90"));
        e.tap("undo"); // the presses together
        CHECK(unit(0).heading == 0);

        for (int i = 0; i < 5; ++i)
        {
            e.tap("undo");
        }

        CHECK(e.document.save() == before);
        e.document.select({{e.document.items()[3].id, -1}});
        CHECK_FALSE(e.shows("skill"));
        CHECK_FALSE(e.shows("chance"));
        e.tap("delete");
        CHECK(e.document.items().size() == 4);
    }
}

TEST_CASE("editor page: the time and the rules, the failures, the weather, each a step of the history")
{
    for (const bool touch : {false, true})
    {
        CAPTURE(touch);

        Editor e(false, touch);
        const std::vector<uint8_t> before = e.document.save();

        const auto end = [&e](std::string_view name, bool more)
        {
            e.send({});

            ui::Box box;

            REQUIRE(e.ui.find(name, box));
            e.press(more ? box.right() - 10.0f : box.x + 10.0f, box.y + 10.0f);
        };

        const uint32_t clock = e.document.head().clock;

        e.tap("time");
        end("clock", true);
        end("clock", true);
        CHECK(e.document.head().clock % 9600 == 0);
        CHECK(e.document.head().clock > clock);
        pickOf(e, "low-skill", 2);
        pickOf(e, "high-skill", 1);
        CHECK(e.document.head().minSkill == 1);
        CHECK(e.document.head().maxSkill == 1);
        pickOf(e, "toughness", 3);
        CHECK(e.document.head().damageLevel == 3);
        e.tap("easy-landing");
        e.tap("view-keys");
        e.tap("map-all");
        CHECK(e.document.head().options == 0x0B);
        CHECK_FALSE(e.shows("mission-side")); // the player's flight gives it

        e.tap("failures");

        const auto failure = [&e](size_t index) { return e.document.items()[3 + index].as<data::FailureRecord>(); };

        pickOf(e, "fail-1", 5);
        pickOf(e, "fail-13", 0x10000 + 30);
        REQUIRE(e.document.items().size() == 5);
        CHECK(failure(0).failures == 0x1);
        CHECK(failure(0).time == 5 * 960);
        CHECK(failure(0).upTo == 0);
        CHECK(failure(1).failures == 0x4000);
        CHECK(failure(1).time == 0);
        CHECK(failure(1).upTo == 30 * 960);
        CHECK(e.says("Within 30 min"));
        pickOf(e, "fail-1", 0);
        REQUIRE(e.document.items().size() == 4);
        CHECK(failure(0).failures == 0x4000);
        e.tap("sheet-done");
        CHECK(e.says("YOUR FAILURES: 1"));

        e.tap("weather");
        CHECK(e.says("no clouds, no wind"));
        e.tap("own-weather");

        const auto weather = [&e]
        {
            for (const Item& item : e.document.items())
            {
                if (item.is(data::MissionRecordType::Weather))
                {
                    return item.as<data::WeatherRecord>();
                }
            }

            FAIL("no weather");

            return data::WeatherRecord{};
        };

        CHECK(weatherOf(weather()) == WeatherValues{});
        end("temperature", false);
        end("temperature", false);
        end("wind-low", true);
        end("wind-low-from", false);
        end("gusts-high", true);
        e.tap("clouds");
        end("cloud-base", true);

        const WeatherValues now = weatherOf(weather());

        CHECK(now.temperature == 13);
        CHECK(now.windLow == 2);
        CHECK(now.windLowFrom == 350);
        CHECK(now.gusts[2] == 1);
        CHECK(now.clouds);
        CHECK(now.cloudBase == 2100);

        // Written, below zero too, in what the page counts in; in hand by ten degrees. Taken back again.
        const auto write = [&e](std::string_view name, std::string_view text)
        {
            e.tap(name);
            e.type(text);

            ui::Input enter;

            enter.kind = Kind::Press;
            e.send(enter);
            e.send({});
        };

        write("temperature", "-7");
        CHECK(weatherOf(weather()).temperature == -7);
        write("temperature", "-99");
        CHECK(weatherOf(weather()).temperature == -40);
        e.tap("temperature");
        end("temperature", true);
        CHECK(weatherOf(weather()).temperature == -30);
        write("wind-low", "12");
        CHECK(weatherOf(weather()).windLow == 24); // in half m/s
        write("wind-low-from", "360");
        CHECK(weatherOf(weather()).windLowFrom == 0);

        for (int i = 0; i < 5; ++i)
        {
            e.tap("undo");
        }

        CHECK(weatherOf(weather()) == now);
        e.tap("sheet-done");
        CHECK(e.says("The mission"));

        for (int i = 0; i < 17; ++i) // each press above; those of one control beside each other are one
        {
            CHECK(e.document.save() != before);
            e.tap("undo");
        }

        CHECK(e.document.save() == before);
    }
}

TEST_CASE("editor page: a classified mission is changed as any other, its class and password kept")
{
    Editor e(false, false);
    data::MissionHeadRecord head = e.document.head();

    head.bareKindFlag = 3; // the class

    for (size_t i = 0; i < head.unused15.size(); ++i)
    {
        head.unused15[i] = static_cast<uint8_t>(0x41 + i); // the password among them
    }

    setHead(e.document, head);

    const std::vector<uint8_t> classified = e.document.save();

    REQUIRE(e.document.open(classified) == data::MissionError::None);
    e.page.opened("SECRET.MIS", true);
    e.tap("time");
    pickOf(e, "low-skill", 2);
    e.tap("easy-landing");
    e.tap("sheet-done");
    e.document.select({{e.document.items().front().id, -1}});
    e.tap("delete");
    REQUIRE(e.document.changed());

    MissionDocument saved;

    REQUIRE(saved.open(e.document.save()) == data::MissionError::None);
    CHECK(saved.head().minSkill == 2);
    CHECK(saved.items().size() == 2);
    CHECK(saved.head().bareKindFlag == 3);
    CHECK(saved.head().unused15 == head.unused15);
}

TEST_CASE("editor page: the title and the briefing written; not kept by CANCEL")
{
    Editor e(false, false);

    const auto type = [&e](std::string_view name, std::string_view text)
    {
        ui::Box box;

        e.send({});
        REQUIRE(e.ui.find(name, box));
        e.press(box.x + 30.0f, box.y + 20.0f);

        ui::Input input;

        input.kind = Kind::Text;
        input.text = text;
        e.send(input);
    };

    e.tap("briefing");
    type("title", "The bridge");
    type("briefing-text", "Fly low.\nCome home.");
    e.tap("briefing-cancel");
    CHECK(e.document.title().empty());
    CHECK_FALSE(e.document.changed());
    e.tap("briefing");
    type("title", "The bridge");
    type("briefing-text", "Fly low.\nCome home.");
    e.tap("briefing-done");
    CHECK(e.document.title() == "The bridge");
    CHECK(e.document.briefing() == "Fly low.\r\nCome home.");
    e.tap("undo");
    CHECK_FALSE(e.document.changed());
    e.tap("redo");
    e.tap("briefing");
    e.tap("briefing-done"); // nothing typed: nothing changed
    CHECK_FALSE(e.document.canRedo());
    CHECK(e.document.title() == "The bridge");
    e.tap("briefing");
    type("title", "\xD0\x96");
    e.tap("briefing-done");
    CHECK(e.says("question marks"));
}

TEST_CASE("editor page: what is selected asks for its page in the encyclopedia; nothing of the work changes")
{
    Editor e;
    EditorFacts facts;

    facts.rules = someRules();
    facts.rules.aircraft[0].kind = 68;
    facts.rules.aircraft[1].kind = 71;
    CHECK(facts.rules.kindOf(0) == 68);
    CHECK(facts.rules.kindOf(1) == 71);
    CHECK(facts.rules.kindOf(0x27) == 0x168); // past the table the Su-27s in other paints
    CHECK(facts.rules.kindOf(0x28) == 68);
    CHECK(FlightRules{}.kindOf(0) == 0);

    // Without the kinds a flight has no such button; a unit's kind is in the mission.
    e.press(Picked{e.enemy});
    CHECK_FALSE(e.shows("info"));
    e.page.setFacts(facts);
    CHECK(e.tap("info") == What::Show);
    CHECK(e.last.kind == 68);

    data::UnitRecord record = e.document.find(e.unit)->as<data::UnitRecord>();

    record.kind = 3;
    setUnit(e.document, e.unit, record);

    const std::vector<uint8_t> before = e.document.save();

    e.press(Picked{e.unit});
    CHECK(e.tap("info") == What::Show);
    CHECK(e.last.kind == 3);
    CHECK(e.document.save() == before);
    CHECK(e.document.isSelected(e.unit));

    // Nor has a target one, or nothing.
    addTargetMark(e.document, {});
    CHECK(e.shows("delete"));
    CHECK_FALSE(e.shows("info"));
    e.document.select({});
    CHECK_FALSE(e.shows("info"));
}
