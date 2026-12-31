// The table of the controls (src/menu/ControlsPage.h, .claude/docs/controls.md "The page") used by made input: a key, a
// button, the hat and an axis assigned by pressing them, what is taken from whom, an axis tuned, the usual ones back.
#include "menu/ControlsPage.h"
#include "menu/SettingsPages.h"

#include "unit/TestStd.h"

#include <string_view>

using namespace reborn;
using menu::ControlsPage;
using Kind = ui::Input::Kind;

namespace
{
uint8_t fn(std::string_view id)
{
    return data::controlFunctionOf(id);
}

data::DeviceControl control(std::string_view name)
{
    return data::deviceControlOf(name);
}

struct Table
{
    test::Vector<ui::Shape> shapes = test::Vector<ui::Shape>(16384);
    ui::Canvas canvas{shapes};
    test::Vector<char> spoken = test::Vector<char>(16384);
    ui::Ui ui{canvas, spoken};
    menu::SettingsPages pages;
    menu::SettingsFacts facts;
    ControlsPage table;
    data::DeviceState stick;
    data::DeviceState pad;
    size_t devices = 0;

    explicit Table(size_t count) : devices(count)
    {
        stick.id = {0x1000, 1, 0, false};
        stick.name = "Stick";
        stick.axisCount = 4;
        stick.buttonCount = 16;
        stick.hatCount = 1;
        pad.id = {0x045E, 0x02A1, 0, true};
        pad.name = "Pad";
        pad.axisCount = 6;
        pad.buttonCount = 14;
        ui.setArea({}, {0, 0, 1000, 680}, {0, 0, 1280, 720});
        pages.setControls(&table);
        send({});
        tap("tab-controls");
        now();
    }

    void now()
    {
        const data::DeviceState all[] = {stick, pad};

        table.setDevices(std::span(all).first(devices));
        send({});
    }

    void send(const ui::Input& input)
    {
        ui.begin(input, 1000);
        pages.build(ui, facts, "C:/Games");
        ui.end();
        CHECK(canvas.leftOut() == 0);
    }

    bool has(std::string_view name)
    {
        ui::Box box;

        return ui.find(name, box);
    }

    bool says(std::string_view text)
    {
        send({});
        return ui.spoken().find(text) != std::string_view::npos;
    }

    void tap(std::string_view name, float across = 0.5f)
    {
        CAPTURE(test::String(name));
        send({});

        ui::Box box;

        REQUIRE(ui.find(name, box));

        ui::Input input;

        ui.toPixels(box.x + box.w * across, box.y + box.h / 2.0f, input.x, input.y);

        for (const Kind kind : {Kind::Move, Kind::Down, Kind::Up})
        {
            input.kind = kind;
            send(input);
        }

        send({});
    }

    void key(uint16_t place)
    {
        table.key(place, true, false);
        table.key(place, false, false);
        send({});
    }
};
} // namespace

TEST_CASE("controls page: every function is in the table, in its group")
{
    Table t(0);

    CHECK(t.says("KEYBOARD")); // without a device the axes are not the first
    CHECK(t.says("No joystick or gamepad"));

    size_t found = 0;

    for (const std::string_view group : {"group-axes", "group-flight", "group-weapons", "group-sensors",
                                         "group-wingmen", "group-views", "group-program"})
    {
        t.tap(group);

        for (const data::ControlFunction& function : data::controlFunctions())
        {
            found += t.says(function.name) && (t.has("joy-" + test::String(function.id)));
        }
    }

    CHECK(found == data::kControlFunctions);
    t.tap("group-options");
    CHECK(t.has("gamepad"));
    CHECK(t.has("outside-mouse"));
    CHECK_FALSE(t.has("invert-x"));
    CHECK_FALSE(t.table.takeChanged());
}

TEST_CASE("controls page: a key pressed is the function's, taken from the one that had it")
{
    Table t(0);

    t.tap("group-flight");
    t.tap("key-rudder-left");
    CHECK(t.table.waitsForKey());
    CHECK_FALSE(t.has("group-axes")); // what lies under does nothing
    CHECK_FALSE(t.has("defaults"));
    t.table.key(0x1D, true, false); // Ctrl waits for the key
    CHECK(t.says("Ctrl + ..."));
    t.table.key(0x1D, false, false);
    t.table.key(0x22, true, true); // a repeat of the key before
    CHECK(t.table.waitsForKey());
    t.key(0x22); // G
    CHECK_FALSE(t.table.isOpen());
    CHECK(t.table.takeChanged());
    CHECK(t.table.controls().keyFunction({0x22, 0}) == fn("rudder-left"));
    CHECK(t.table.controls().keyFunction({0x2C, 0}) == data::kNoFunction);
    CHECK(t.says("G is now Rudder left; taken from Landing gear"));

    t.tap("key-rudder-left");
    t.tap("assign-add");
    t.table.key(0x2A, true, false);
    t.key(0x31); // Shift+N beside it
    CHECK(t.table.controls().keyFunction({0x31, data::kWithShift}) == fn("rudder-left"));
    CHECK(t.table.controls().keyFunction({0x22, 0}) == fn("rudder-left"));

    t.tap("key-rudder-left");
    t.key(0x01); // Escape
    CHECK_FALSE(t.table.isOpen());
    t.tap("key-rudder-left");
    t.tap("assign-nothing");
    CHECK(t.table.controls().keyFunction({0x22, 0}) == data::kNoFunction);
    t.tap("key-rudder-left");
    t.tap("assign-usual");
    CHECK(t.table.controls().keyFunction({0x2C, 0}) == fn("rudder-left"));
    t.tap("defaults");
    CHECK(t.table.controls().keys == data::Controls().keys);
}

TEST_CASE("controls page: a button, the hat and an axis as a button")
{
    Table t(1);

    t.stick.pressed = 1u << 6;
    t.now(); // held since before: not the one
    t.tap("group-weapons");
    t.tap("joy-ripple");
    CHECK(t.table.waitsForDevice());
    t.now();
    CHECK(t.table.isOpen());
    t.stick.pressed |= 1u << 8;
    t.now();
    CHECK_FALSE(t.table.isOpen());

    const data::DeviceProfile* own = t.table.controls().device(t.stick.id);

    REQUIRE(own != nullptr);
    CHECK(own->find(control("button9"))->function == fn("ripple"));
    CHECK(own->find(control("button1"))->function == fn("fire")); // the usual ones are kept with it
    CHECK(own->find(control("axis1"))->function == data::kAxisRoll);

    t.tap("joy-ripple");
    t.stick.hats[0] = data::kHatLeft;
    t.now();
    own = t.table.controls().device(t.stick.id);
    CHECK(own->find(control("hat1-left"))->function == fn("ripple"));
    CHECK(own->find(control("button9")) == nullptr); // in its place
    CHECK(t.says("taken from Look left"));

    t.tap("joy-ripple");
    t.stick.axes[2] = 30000;
    t.now();
    CHECK(t.table.controls().device(t.stick.id)->find(control("axis3+"))->function == fn("ripple"));
    t.tap("joy-ripple");
    t.tap("assign-usual");
    CHECK(t.table.controls().device(t.stick.id)->findFunction(fn("ripple")) == nullptr);
}

TEST_CASE("controls page: an axis assigned and tuned")
{
    Table t(1);

    CHECK(t.says("AS THE FLIGHT READS IT")); // the axes first
    t.tap("joy-rudder");
    t.stick.axes[2] = 12000; // not far enough
    t.stick.pressed = 1;     // no axis
    t.now();
    CHECK(t.table.isOpen());
    t.stick.axes[2] = 25000;
    t.now();
    CHECK_FALSE(t.table.isOpen());

    const auto rudder = [&] { return t.table.controls().device(t.stick.id)->findFunction(data::kAxisRudder); };

    CHECK(rudder()->control == control("axis3"));
    CHECK(t.table.controls().device(t.stick.id)->findFunction(data::kAxisThrottle) == nullptr);

    t.table.takeChanged();
    t.tap("tune-rudder");
    t.tap("tune-dead-zone");
    t.tap("tune-curve", 0.75f);
    t.tap("tune-range");
    t.tap("tune-reversed", 0.95f);
    CHECK(t.table.takeChanged());
    CHECK(rudder()->tuning.deadZone == 25);
    CHECK(rudder()->tuning.curve > 40);
    CHECK(rudder()->tuning.range == 55);
    CHECK(rudder()->tuning.reversed);
    CHECK_FALSE(rudder()->tuning.linear);
    t.tap("tune-squared", 0.95f);
    CHECK(rudder()->tuning.linear);
    t.tap("tune-straight");
    CHECK(rudder()->tuning == data::AxisTuning{});
    t.tap("tune-done");
    CHECK_FALSE(t.table.isOpen());

    // Unplugged while it is tuned: the panel goes.
    t.tap("tune-rudder");
    t.devices = 0;
    t.now();
    CHECK_FALSE(t.table.isOpen());
}

TEST_CASE("controls page: the bars, the throttle's idle at the left and full at the right")
{
    Table t(1);

    CHECK(t.says("idle\nfull"));
    t.stick.axes = {-32768, 32767, 32767, 0}; // the lever pulled back
    t.now();
    CHECK(t.table.placeOf(data::kAxisRoll) == 0.0f);
    CHECK(t.table.placeOf(data::kAxisPitch) == 1.0f);
    CHECK(t.table.placeOf(data::kAxisThrottle) == 0.0f);
    t.stick.axes[2] = -32768;
    t.now();
    CHECK(t.table.placeOf(data::kAxisThrottle) == 1.0f);

    // The stick half way: a quarter of the deflection, as the simulation squares it.
    t.stick.axes[0] = 16384;
    t.now();
    CHECK(t.table.placeOf(data::kAxisRoll) == doctest::Approx(0.625).epsilon(0.001));
    t.tap("tune-roll");
    t.tap("tune-squared", 0.05f);
    CHECK(t.table.placeOf(data::kAxisRoll) == doctest::Approx(0.75).epsilon(0.001));
    t.tap("tune-done");

    // The throttle is never squared: nothing to choose.
    t.tap("tune-throttle");

    ui::Box box;

    CHECK_FALSE(t.ui.find("tune-squared", box));
}

TEST_CASE("controls page: a gamepad beside a joystick")
{
    Table t(2);

    t.tap("group-weapons");
    CHECK(t.says("1: Button 1"));
    t.tap("joy-decoys");
    CHECK(t.says("Now: Pad B (the gamepad's own layout)"));
    t.pad.pressed = 8;
    t.now();
    CHECK(t.table.controls().device(t.pad.id)->find(control("button4"))->function == fn("decoys"));
    CHECK(t.says("Pad Y is now Decoys"));

    // Its triggers are no axis for the flight.
    t.tap("group-axes");
    t.tap("joy-throttle");
    t.pad.axes[5] = 32767;
    t.now();
    CHECK(t.table.isOpen());
    t.pad.axes[3] = -32768;
    t.now();
    CHECK(t.table.controls().device(t.pad.id)->findFunction(data::kAxisThrottle)->control == control("axis4"));
}

TEST_CASE("controls page: over a flight by the pause's menu, a panel's Escape and the way back")
{
    using Pages = menu::SettingsPages;
    Table t(1);
    menu::OverFlight flight;

    flight.axes = 1u << data::kAxisRoll | 1u << data::kAxisPitch;

    Pages::OverAnswer answer{};

    const auto send = [&](const ui::Input& input)
    {
        t.ui.begin(input, 1000);
        answer = t.pages.buildOverFlight(t.ui, t.facts, flight);
        t.ui.end();
        CHECK(t.canvas.leftOut() == 0);
    };

    const auto tap = [&](std::string_view name)
    {
        send({});

        ui::Box box;

        REQUIRE(t.ui.find(name, box));
        CHECK(box.x >= 0.0f);
        CHECK(box.right() <= t.ui.width());
        CHECK(box.bottom() <= t.ui.height());

        ui::Input input;

        t.ui.toPixels(box.x + box.w / 2.0f, box.y + box.h / 2.0f, input.x, input.y);

        for (const Kind kind : {Kind::Move, Kind::Down, Kind::Up})
        {
            input.kind = kind;
            send(input);
        }

        send({});
    };

    const auto says = [&](std::string_view text)
    {
        send({});
        return t.ui.spoken().find(text) != std::string_view::npos;
    };

    ui::Input back;

    back.kind = Kind::Back;

    for (const ui::Area& area : {ui::Area{1280, 720, 1.0f}, ui::Area{1000, 680, 1.0f}, ui::Area{2560, 1440, 1.0f}})
    {
        t.ui.setArea(area, {0, 0, 1000, 680}, {0, 0, 1280, 720});
        t.pages.openOverFlight(Pages::OverPage::Pause);
        tap("pause-controls");
        CHECK(t.pages.overPage() == Pages::OverPage::Controls);
        CHECK(says("from the next flight on")); // the throttle the flight's joystick has not
        flight.axes = ControlsPage::kEveryAxis;
        CHECK_FALSE(says("from the next flight on"));
        flight.axes = 1u << data::kAxisRoll | 1u << data::kAxisPitch;
        tap("tune-roll");
        CHECK(t.pages.asks());
        send(back); // the panel's alone
        CHECK_FALSE(t.pages.asks());
        CHECK(t.pages.overPage() == Pages::OverPage::Controls);
        send(back);
        CHECK(answer == Pages::OverAnswer::Nothing);
        CHECK(t.pages.overPage() == Pages::OverPage::Pause);
        CHECK(says("PAUSED"));
        CHECK(t.ui.focused("pause-controls"));
    }
}
