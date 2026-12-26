// The editor's page and its map's camera used by made input over hills written here (src/editor/EditorPage.h,
// MapCamera.h; .claude/docs/mission-editor.md): a place seen and pressed is the same place, with perspective and
// without; what is dragged lands where it is let go; one step back for a whole drag; the questions before work is lost.
#include "editor/EditorPage.h"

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
    EditorPage page{document};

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
    EditorPage page{document};
    EditorAction last;
    ItemId player = 0;
    ItemId enemy = 0;
    ItemId unit = 0;

    explicit Editor(bool perspective = true, bool touch = false)
    {
        EditorFacts facts;
        facts.touch = touch;
        facts.aircraft = {"Su-27", "Another"};
        facts.units = {{"Launcher", UnitSign::AirDefence, 20000.0}, {"Boat", UnitSign::Ship, 0.0}};
        facts.airfields = {{0.0, 0.0, 1500.0, 0.5}};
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
    e.page.grab(560.0, 300.0, 2.0);
    e.page.endGrab();
    CHECK(e.page.camera().scale() == doctest::Approx(scale / 2.0));
    e.page.camera().toPage(held, nowX, nowY);
    CHECK(std::hypot(nowX - 560.0, nowY - 300.0) < 0.1);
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
    e.page.askReplace("GAME.MIS", false);
    CHECK(e.tap("keep") == What::Nothing);
    CHECK(e.says("Save the mission as"));
    e.back();
    e.page.askReplace("GAME.MIS", true);
    CHECK(e.tap("replace") == What::SaveLeave);
    CHECK(e.last.replace);
    e.page.savedAs("GAME.MIS");
    CHECK(e.page.own());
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

TEST_CASE("editor: the names a mission can be saved under")
{
    CHECK(isMissionName("MY MISSION-2_b"));
    for (const char* name : {"", " A", "A ", "A.B", "A/B", "..", "A\\B", "\xC3\xA1", "A:B"})
    {
        CAPTURE(std::string(name));
        CHECK_FALSE(isMissionName(name));
    }
}
