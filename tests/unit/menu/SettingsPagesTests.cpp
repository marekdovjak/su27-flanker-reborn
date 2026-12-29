// The settings' pages (src/menu/SettingsPages.h, .claude/docs/menu.md "The settings") used by made input: each control
// changes its setting alone and names it, the levels of the graphics, the player's own numbers left alone, the
// defaults, the device's too.
#include "menu/Menu.h"
#include "menu/SettingsPages.h"

#include "unit/TestStd.h"

#include <initializer_list>
#include <string_view>

using namespace reborn;
using menu::SettingsPages;
using Kind = ui::Input::Kind;

namespace
{

struct Pages
{
    test::Vector<ui::Shape> shapes = test::Vector<ui::Shape>(8192);
    ui::Canvas canvas{shapes};
    test::Vector<char> spoken = test::Vector<char>(8192);
    ui::Ui ui{canvas, spoken};
    SettingsPages pages;
    menu::SettingsFacts facts;
    bool choose = false;

    bool phone = false;

    explicit Pages(const ui::Area& area = {}, bool onPhone = false) : phone(onPhone)
    {
        ui.setArea(area, phone ? menu::Menu::kPhone : ui::Box{0, 0, 1000, 680}, {0, 0, 1280, 720});
        send({});
    }
    void send(const ui::Input& input)
    {
        ui.begin(input, 1000);
        const bool asked = pages.build(ui, facts, "C:/Games/Su-27", phone);
        ui.end();
        choose = asked;
        CHECK(canvas.leftOut() == 0);
    }
    // Pressed at a part of its width; what changed by it, a comma after each.
    test::String tap(std::string_view name, float across = 0.5f)
    {
        CAPTURE(test::String(name));
        send({});
        pages.takeChanged();
        ui::Box box;
        CHECK(ui.find(name, box));
        ui::Input input;
        ui.toPixels(box.x + box.w * across, box.y + box.h / 2.0f, input.x, input.y);
        input.kind = Kind::Down;
        send(input);
        test::String names = taken();
        input.kind = Kind::Up;
        send(input);
        const bool asked = choose;
        names += taken();
        send({});
        choose = asked;
        return names;
    }
    test::String taken()
    {
        test::String names;
        for (const std::string_view name : pages.takeChanged())
        {
            names += test::String(name) + ",";
        }
        return names;
    }
    bool has(std::string_view name)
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
};

} // namespace

TEST_CASE("settings pages: the picture")
{
    Pages p;
    CHECK(p.tap("renderer", 0.9f) == "renderer,");
    CHECK(p.pages.settings().renderer == data::RendererSetting::ClassicSmooth);
    CHECK(p.tap("fullscreen") == "fullscreen,");
    CHECK(p.pages.settings().fullscreen);
    CHECK(p.says("ORIGINAL"));
    CHECK(p.tap("field-of-view", 0.999f) == "field-of-view,");
    CHECK(p.pages.settings().fieldOfView == 120);
    CHECK(p.says("120\u00B0"));
    CHECK(p.tap("field-of-view", 0.0f) == "field-of-view,");
    CHECK(p.pages.settings().fieldOfView == 20);
    // By the keys degree by degree, over the original's place.
    p.ui.focus("field-of-view");
    ui::Input right;
    right.kind = Kind::Go;
    right.direction = ui::Direction::Right;
    for (uint32_t degrees = 21; degrees <= 60; ++degrees)
    {
        p.send(right);
        CHECK(p.pages.settings().fieldOfView == (degrees == 47 ? 0 : degrees));
    }
    // Pressing what is chosen already changes nothing.
    CHECK(p.tap("renderer", 0.9f).empty());
}

TEST_CASE("settings pages: the levels of the graphics, the player's own numbers left alone")
{
    constexpr std::string_view kFour = "ground-distance,object-distance,detail,antialiasing,";
    Pages p;
    CHECK(p.tap("level", 0.1f) == kFour);
    CHECK(data::graphicsLevelOf(p.pages.settings()) == data::GraphicsLevel::Low);
    CHECK(p.tap("level", 0.5f) == kFour);
    CHECK(data::graphicsLevelOf(p.pages.settings()) == data::GraphicsLevel::Medium);
    CHECK_FALSE(p.says("Custom"));

    // One number of the level's another: the player's own, also when it is the antialiasing alone.
    p.tap("tab-graphics");
    CHECK(p.tap("antialiasing", 0.3f) == "antialiasing,");
    p.tap("tab-picture");
    CHECK(p.says("Custom"));

    data::ProgramSettings own;
    own.groundDistance = 20;
    p.pages.setSettings(own);
    CHECK(p.says("Custom"));
    CHECK(p.tap("fullscreen") == "fullscreen,");
    CHECK(p.pages.settings().groundDistance == 20);
    CHECK(p.tap("level", 0.9f) == kFour);
    CHECK(data::graphicsLevelOf(p.pages.settings()) == data::GraphicsLevel::High);
}

TEST_CASE("settings pages: the graphics, each number by itself")
{
    Pages p;
    CHECK(p.tap("tab-graphics").empty());
    CHECK(p.tap("ground-distance", 0.1f) == "ground-distance,");
    CHECK(p.pages.settings().groundDistance == 1);
    CHECK(p.tap("ground-distance", 0.6f) == "ground-distance,");
    CHECK(p.pages.settings().groundDistance == 16);
    CHECK(p.tap("object-distance", 0.3f) == "object-distance,");
    CHECK(p.pages.settings().objectDistance == 2);
    CHECK(p.tap("detail", 0.9f) == "detail,");
    CHECK(p.pages.settings().detail == 16);
    CHECK(p.tap("antialiasing", 0.9f) == "antialiasing,");
    CHECK(p.pages.settings().antialiasing == 16);
    CHECK(p.tap("antialiasing", 0.1f) == "antialiasing,");
    CHECK(p.pages.settings().antialiasing == 0);
    CHECK_FALSE(p.says("your own number"));

    // A number no choice has: said, and left alone while others change.
    data::ProgramSettings own;
    own.objectDistance = 3;
    p.pages.setSettings(own);
    CHECK(p.says("your own number, 3\u00D7, in reborn.ini"));
    CHECK(p.tap("detail", 0.5f) == "detail,");
    CHECK(p.pages.settings().objectDistance == 3);
    CHECK(p.tap("object-distance", 0.5f) == "object-distance,");
    CHECK(p.pages.settings().objectDistance == 4);
    CHECK_FALSE(p.says("your own number"));
}

TEST_CASE("settings pages: the graphics by the keys alone, on a phone too")
{
    for (const bool phone : {false, true})
    {
        CAPTURE(phone);
        Pages p(phone ? ui::Area{2442, 1227, 3.0f} : ui::Area{}, phone);
        p.tap("tab-graphics");
        p.ui.focus("ground-distance");
        const auto go = [&p](ui::Direction direction)
        {
            ui::Input key;
            key.kind = Kind::Go;
            key.direction = direction;
            p.send(key);
        };
        // Down through each row; on a phone down each of the two columns, past a choice's right end into the second.
        const auto down = [&](std::initializer_list<std::string_view> names)
        {
            for (const std::string_view name : names)
            {
                CAPTURE(test::String(name));
                go(ui::Direction::Down);
                CHECK(p.ui.focused(name));
            }
        };
        if (phone)
        {
            down({"object-distance", "detail", "hill-relief", "sea"});
            CHECK(p.taken().empty());
            p.ui.focus("ground-distance"); // at its right end already
            go(ui::Direction::Right);
            CHECK(p.ui.focused("antialiasing"));
            down({"render-scale", "frame-limit", "night-lights"});
            go(ui::Direction::Right);
            CHECK(p.ui.focused("detail-fade"));
        }
        else
        {
            down({"object-distance", "detail", "hill-relief", "sea", "antialiasing", "render-scale", "detail-fade"});
            go(ui::Direction::Left);
            CHECK(p.ui.focused("night-lights"));
            down({"frame-limit"});
        }
        CHECK(p.taken().empty());
        p.ui.focus("object-distance");
        go(ui::Direction::Left);
        CHECK(p.taken() == "object-distance,");
        CHECK(p.pages.settings().objectDistance == 4);
    }
}

TEST_CASE("settings pages: the world's sharpness from a quarter of the window's pixels a side to all of them")
{
    Pages p;
    p.tap("tab-graphics");
    CHECK(p.says("100 %"));
    CHECK(p.tap("render-scale", 0.0f) == "render-scale,");
    CHECK(p.pages.settings().renderScale == 25);
    CHECK(p.says("25 %"));
    CHECK(p.tap("render-scale", 0.999f) == "render-scale,");
    CHECK(p.pages.settings().renderScale == 100);
    p.tap("render-scale", 0.5f);
    CHECK(p.pages.settings().renderScale > 50);
    CHECK(p.pages.settings().renderScale < 75);
    CHECK(p.tap("defaults").find("render-scale,") != test::String::npos);
    CHECK(p.pages.settings().renderScale == 100);
}

TEST_CASE("settings pages: the sound")
{
    Pages p;
    CHECK(p.tap("tab-sound").empty());
    CHECK_FALSE(p.has("renderer"));
    CHECK(p.tap("sound", 0.5f) == "sound,");
    CHECK(p.pages.settings().sound == data::SoundSetting::Original);
    CHECK(p.tap("sound-volume", 0.0f) == "sound-volume,");
    CHECK(p.pages.settings().soundVolume == 0);
    CHECK(p.says("0 %"));
    CHECK(p.tap("sound-volume", 0.999f) == "sound-volume,");
    CHECK(p.pages.settings().soundVolume == 100);
}

TEST_CASE("settings pages: the controls this device has")
{
    Pages p;
    p.tap("tab-controls");
    CHECK_FALSE(p.has("touch"));
    CHECK(p.tap("gamepad", 0.9f) == "gamepad,");
    CHECK(p.pages.settings().gamepad == data::GamepadSetting::Joystick);
    CHECK(p.tap("joystick", 0.1f) == "joystick,");
    CHECK(p.pages.settings().joystick == data::JoystickSetting::Off);
    CHECK(p.tap("invert-throttle") == "joystick-invert,");
    CHECK(p.pages.settings().joystickInvert == std::array<bool, 4>{false, false, true, false});
    CHECK(p.tap("outside-mouse") == "outside-mouse,");
    CHECK_FALSE(p.pages.settings().outsideMouse);

    p.facts = {false, true, false, false}; // the iPad
    CHECK(p.has("touch"));
    CHECK_FALSE(p.has("joystick"));
    CHECK_FALSE(p.has("invert-x"));
    CHECK(p.tap("touch", 0.9f) == "touch,");
    CHECK(p.pages.settings().touch == data::TouchSetting::Off);
    p.tap("tab-game");
    CHECK_FALSE(p.has("game"));
    p.tap("tab-picture");
    CHECK_FALSE(p.has("fullscreen"));
}

TEST_CASE("settings pages: the game")
{
    Pages p;
    p.tap("tab-game");
    CHECK(p.says("C:/Games/Su-27"));
    CHECK(p.tap("game").empty());
    CHECK(p.choose);
    CHECK(p.tap("record") == "record,");
    CHECK(p.pages.settings().record);
    CHECK_FALSE(p.pages.settings().sharing); // nobody's firewall asks at the first menu
    CHECK(p.tap("sharing") == "sharing,");
    CHECK(p.pages.settings().sharing);
    CHECK(p.tap("editor-map", 0.75f) == "editor-map,");
    CHECK_FALSE(p.pages.settings().mapPerspective);
    p.tap("callsign");
    ui::Input typed;
    typed.kind = Kind::Text;
    typed.text = "Viper";
    p.send(typed);
    CHECK(p.taken() == "callsign,");
    CHECK(p.pages.settings().callsignName() == "Viper");
    // A name that is none is not kept; the last good one stays.
    typed.text = "#";
    p.send(typed);
    CHECK(p.taken().empty());
    CHECK(p.pages.settings().callsignName() == "Viper");
    CHECK(p.says("Plain letters only"));
    ui::Input key;
    key.kind = Kind::SelectAll;
    p.send(key);
    key.kind = Kind::Erase;
    p.send(key);
    CHECK(p.taken() == "callsign,");
    CHECK(p.pages.settings().callsignName().empty());
}

TEST_CASE("settings pages: a device whose small graphics chip draws the modern picture alone")
{
    const ui::Area area{640, 360, 1.0f};
    Pages p(area, true);
    p.facts = {false, true, false, false, false, false, false, false, false};
    p.facts.smallChip = true;
    p.send({});
    const auto has = [&p](std::string_view name)
    {
        ui::Box box;
        return p.ui.find(name, box);
    };
    CHECK_FALSE(has("renderer"));
    CHECK_FALSE(has("level"));
    CHECK(has("mirrors"));
    p.tap("tab-graphics");
    for (const std::string_view name :
         {"ground-distance", "object-distance", "detail", "render-scale", "night-lights", "detail-fade"})
    {
        CAPTURE(name);
        ui::Box box;
        REQUIRE(p.ui.find(name, box));
        CHECK(box.right() <= p.ui.width());
        CHECK(box.bottom() <= p.ui.height());
    }
    CHECK_FALSE(has("antialiasing"));
    CHECK_FALSE(has("frame-limit"));
    CHECK_FALSE(has("hill-relief")); // its hills and its sea stay as they are
    CHECK_FALSE(has("sea"));
    CHECK(p.tap("ground-distance", 0.1f) == "ground-distance,");
    CHECK(p.pages.settings().groundDistance == 1);
    CHECK(p.tap("defaults") == "ground-distance,object-distance,detail,render-scale,night-lights,detail-fade,");
    CHECK(p.pages.settings().groundDistance == data::ProgramSettings{}.groundDistance);
}

TEST_CASE("settings pages: a device with classic flat alone, no sound and no other players")
{
    for (const ui::Area& area : {ui::Area{1280, 720, 1.0f}, ui::Area{640, 360, 1.0f}})
    {
        CAPTURE(area.width);
        Pages p(area, area.width == 640.0f);
        p.facts = {false, true, false, false, false, false, false, false, false};
        p.send({});
        const auto has = [&p](std::string_view name)
        {
            ui::Box box;
            return p.ui.find(name, box);
        };
        CHECK_FALSE(has("tab-graphics"));
        CHECK_FALSE(has("tab-sound"));
        CHECK_FALSE(has("tab-controls"));
        CHECK_FALSE(has("renderer"));
        CHECK_FALSE(has("level"));
        CHECK(p.tap("mirrors", 0.9f) == "mirrors,");
        CHECK(p.pages.settings().mirrors == data::MirrorsSetting::On);
        CHECK(p.tap("side-marks", 0.75f) == "side-marks,");
        CHECK(p.pages.settings().sideMarks == data::SideMarksSetting::Colours);
        CHECK(p.tap("defaults") == "mirrors,side-marks,");
        CHECK(p.pages.settings().mirrors == data::MirrorsSetting::Game);
        CHECK(p.pages.settings().sideMarks == data::SideMarksSetting::Flags);
        p.tap("tab-game");
        CHECK_FALSE(has("callsign"));
        CHECK_FALSE(has("sharing"));
        CHECK_FALSE(has("editor-map"));
        CHECK(p.tap("record") == "record,");
        CHECK(p.pages.settings().record);
        CHECK(p.tap("defaults") == "record,");
        CHECK_FALSE(p.pages.settings().record);
        for (const std::string_view name : {"tab-picture", "tab-game", "record", "defaults"})
        {
            ui::Box box;
            REQUIRE(p.ui.find(name, box));
            CHECK(box.right() <= p.ui.width());
            CHECK(box.bottom() <= p.ui.height());
            CHECK(box.h >= ui::Ui::kFinger);
        }
    }
}

TEST_CASE("settings pages: back to the defaults, this page's alone")
{
    Pages p;
    data::ProgramSettings own;
    own.renderer = data::RendererSetting::Classic;
    own.detail = 3;
    own.soundVolume = 20;
    own.record = true;
    own.outsideTurn = 90; // no page has it
    REQUIRE(own.setGameFolder("D:/Su27"));
    REQUIRE(own.setCallsign("Viper"));
    p.pages.setSettings(own);
    CHECK(p.tap("defaults") ==
          "renderer,fullscreen,ground-distance,object-distance,detail,antialiasing,field-of-view,");
    CHECK(p.pages.settings().renderer == data::RendererSetting::Modern);
    CHECK(data::graphicsLevelOf(p.pages.settings()) == data::GraphicsLevel::High);
    CHECK(p.pages.settings().soundVolume == 20);
    p.tap("tab-game");
    CHECK(p.tap("defaults") == "callsign,record,sharing,editor-map,");
    CHECK_FALSE(p.pages.settings().record);
    CHECK(p.pages.settings().callsignName().empty());
    CHECK(p.pages.settings().gameFolder() == "D:/Su27");
    CHECK(p.pages.settings().outsideTurn == 90);
}

TEST_CASE("settings pages: back to the defaults of a weaker device")
{
    const data::ProgramSettings weaker = data::settingsAtLevel(data::GraphicsLevel::Medium);
    Pages p;
    p.pages.setDefaults(weaker);
    for (const std::string_view tab : {"tab-picture", "tab-graphics"})
    {
        p.pages.setSettings({}); // High
        p.tap(tab);
        p.tap("defaults");
        CHECK(p.pages.settings() == weaker);
    }
}

TEST_CASE("settings pages: the graphics: the limit of pictures a second")
{
    constexpr std::string_view kPage =
        "ground-distance,object-distance,detail,hill-relief,sea,antialiasing,render-scale,night-lights,detail-fade,"
        "frame-limit,";
    Pages p;
    p.tap("tab-graphics");
    CHECK(p.says("NO LIMIT"));
    CHECK(p.tap("frame-limit", 0.0f) == "frame-limit,");
    CHECK(p.pages.settings().frameLimit == 30);
    CHECK(p.says("30"));
    // One picture a second by a key; the right end is no limit.
    ui::Input key;
    key.kind = Kind::Go;
    key.direction = ui::Direction::Right;
    p.ui.focus("frame-limit");
    p.send(key);
    CHECK(p.pages.settings().frameLimit == 31);
    CHECK(p.tap("frame-limit", 0.999f) == "frame-limit,");
    CHECK(p.pages.settings().frameLimit == 0);
    p.ui.focus("frame-limit");
    key.direction = ui::Direction::Left;
    p.send(key);
    CHECK(p.pages.settings().frameLimit == 240);
    // A higher one of the player's own is shown as it is, and left alone.
    data::ProgramSettings own;
    own.frameLimit = 480;
    p.pages.setSettings(own);
    CHECK(p.says("480"));
    CHECK(p.pages.settings().frameLimit == 480);
    CHECK(p.tap("defaults") == kPage);
    CHECK(p.pages.settings().frameLimit == 0);
}

TEST_CASE("settings pages: the graphics: the night's lights, the soft detail, and the page's own defaults")
{
    Pages p;
    p.tap("tab-graphics");
    CHECK(p.pages.settings().nightLights);
    CHECK(p.tap("night-lights") == "night-lights,");
    CHECK_FALSE(p.pages.settings().nightLights);
    CHECK(p.pages.settings().detailFade);
    CHECK(p.tap("detail-fade") == "detail-fade,");
    CHECK_FALSE(p.pages.settings().detailFade);
    CHECK(p.tap("frame-limit", 0.0f) == "frame-limit,");
    CHECK(p.tap("object-distance", 0.1f) == "object-distance,");
    p.tap("defaults");
    CHECK(p.pages.settings().objectDistance == 8);
    CHECK(p.pages.settings().nightLights);
    CHECK(p.pages.settings().detailFade);
    CHECK(p.pages.settings().frameLimit == 0);
}

TEST_CASE("settings pages: the graphics: the relief of the hills in four steps, and back to the default")
{
    for (const bool phone : {false, true})
    {
        CAPTURE(phone);
        Pages p(phone ? ui::Area{2442, 1227, 3.0f} : ui::Area{}, phone);
        p.tap("tab-graphics");
        using data::HillReliefSetting;
        constexpr HillReliefSetting kSteps[] = {HillReliefSetting::Off, HillReliefSetting::Fine,
                                                HillReliefSetting::Strong, HillReliefSetting::Smooth};
        for (const HillReliefSetting step : kSteps)
        {
            CHECK(p.tap("hill-relief", (static_cast<float>(step) + 0.5f) / 4.0f) == "hill-relief,");
            CHECK(p.pages.settings().hillRelief == step);
        }
        p.tap("hill-relief", 0.1f);
        p.tap("defaults");
        CHECK(p.pages.settings().hillRelief == data::ProgramSettings{}.hillRelief);
    }
}

TEST_CASE("settings pages: the graphics: the look of the sea in four steps, and back to the default")
{
    for (const bool phone : {false, true})
    {
        CAPTURE(phone);
        Pages p(phone ? ui::Area{2442, 1227, 3.0f} : ui::Area{}, phone);
        p.tap("tab-graphics");
        using data::SeaSetting;
        for (const SeaSetting step : {SeaSetting::Off, SeaSetting::Waves, SeaSetting::Strong, SeaSetting::Soft})
        {
            CHECK(p.tap("sea", (static_cast<float>(step) + 0.5f) / 4.0f) == "sea,");
            CHECK(p.pages.settings().sea == step);
        }
        p.tap("sea", 0.1f);
        p.tap("defaults");
        CHECK(p.pages.settings().sea == data::ProgramSettings{}.sea);
    }
}

TEST_CASE("settings pages: every control inside its window")
{
    // The last two an Android tablet's (its edge at the bottom kept) and the iPhone 15 Plus' without its edges.
    for (const ui::Area& area : {ui::Area{1280, 720, 1.0f}, ui::Area{640, 480, 1.0f}, ui::Area{3440, 1440, 1.0f},
                                 ui::Area{2360, 1640, 2.0f}, ui::Area{2560, 1526, 2.475f}, ui::Area{2442, 1227, 3.0f}})
    {
        CAPTURE(area.width);
        Pages p(area, area.width == 2442.0f);
        for (const std::string_view tab : {"tab-picture", "tab-graphics", "tab-sound", "tab-controls", "tab-game"})
        {
            p.tap(tab);
            ui::Box defaults;
            REQUIRE(p.ui.find("defaults", defaults));
            CHECK(defaults.right() <= p.ui.width());
            test::Vector<ui::Box> placed;
            for (const std::string_view name :
                 {"renderer",        "fullscreen",  "level",        "field-of-view", "ground-distance",
                  "object-distance", "detail",      "antialiasing", "render-scale",  "night-lights",
                  "detail-fade",     "frame-limit", "sound",        "sound-volume",  "gamepad",
                  "hill-relief",     "sea",         "joystick",     "invert-x",      "invert-rudder",
                  "outside-mouse",   "game",        "callsign",     "record",        "sharing",
                  "editor-map"})
            {
                ui::Box box;
                if (p.ui.find(name, box))
                {
                    CAPTURE(test::String(name));
                    CHECK(box.x >= (p.phone ? 154.0f : 264.0f));
                    CHECK(box.right() <= p.ui.width());
                    CHECK(box.bottom() <= (p.phone ? p.ui.height() : defaults.y));
                    CHECK((!p.phone || box.y >= defaults.bottom()));
                    for (const ui::Box& other : placed)
                    {
                        CHECK((box.x >= other.right() || other.x >= box.right() || box.y >= other.bottom() ||
                               other.y >= box.bottom()));
                    }
                    placed.push_back(box);
                    CHECK(box.h >= ui::Ui::kFinger);
                    CHECK(box.w >= ui::Ui::kFinger);
                }
            }
        }
    }
}
