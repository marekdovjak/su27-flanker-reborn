// The settings' pages (src/menu/SettingsPages.h, .claude/docs/menu.md "The settings") used by made input: each control
// changes its setting alone and names it, the levels of the graphics, the player's own numbers left alone, the
// defaults, the device's too.
#include "menu/Menu.h"
#include "menu/SettingsPages.h"

#include "unit/TestStd.h"

#include <initializer_list>
#include <iterator>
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
    const menu::OverFlight* flight = nullptr; // the page over a flight's picture
    SettingsPages::OverAnswer answer = SettingsPages::OverAnswer::Nothing;

    explicit Pages(const ui::Area& area = {}, bool onPhone = false, const menu::OverFlight* over = nullptr)
        : phone(onPhone), flight(over)
    {
        ui.setArea(area, phone ? menu::Menu::kPhone : ui::Box{0, 0, 1000, 680}, {0, 0, 1280, 720});
        send({});
        send({});
    }

    void send(const ui::Input& input)
    {
        ui.begin(input, 1000);

        bool asked = false;

        if (flight != nullptr)
        {
            answer = pages.buildOverFlight(ui, facts, *flight, phone);
        }
        else
        {
            asked = pages.build(ui, facts, "C:/Games/Su-27", phone);
        }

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

TEST_CASE("settings pages: the player's own numbers, which no choice has, left alone")
{
    data::ProgramSettings own;

    own.groundDistance = 20;

    Pages p;

    p.pages.setSettings(own);
    p.tap("tab-graphics");
    CHECK(p.says("your own number, 20"));
    CHECK(p.tap("night-lights") == "night-lights,");
    CHECK(p.pages.settings().groundDistance == 20);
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
            down({"ground-shadows"});
        }
        else
        {
            down({"object-distance", "detail", "hill-relief", "sea", "ground-shadows", "antialiasing", "render-scale",
                  "detail-fade"});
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
    CHECK(p.pages.settings().corrections); // on unless the player wants the game exactly as it was
    CHECK(p.tap("corrections") == "corrections,");
    CHECK_FALSE(p.pages.settings().corrections);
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
    CHECK_FALSE(has("smoke"));
    CHECK_FALSE(has("ground-shadows"));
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
        p.facts.corrections = false;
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
        CHECK_FALSE(has("corrections"));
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
    own.corrections = false;
    own.outsideTurn = 90; // no page has it
    REQUIRE(own.setGameFolder("D:/Su27"));
    REQUIRE(own.setCallsign("Viper"));
    p.pages.setSettings(own);
    CHECK(p.tap("defaults") == "renderer,fullscreen,field-of-view,");
    CHECK(p.pages.settings().renderer == data::RendererSetting::Modern);
    CHECK(p.pages.settings().detail == 3); // the graphics' page has it
    p.tap("tab-graphics");
    p.tap("defaults");
    CHECK(p.pages.settings().detail == data::ProgramSettings{}.detail);
    CHECK(p.pages.settings().soundVolume == 20);
    p.tap("tab-game");
    CHECK(p.tap("defaults") == "corrections,callsign,record,sharing,editor-map,");
    CHECK_FALSE(p.pages.settings().record);
    CHECK(p.pages.settings().corrections);
    CHECK(p.pages.settings().callsignName().empty());
    CHECK(p.pages.settings().gameFolder() == "D:/Su27");
    CHECK(p.pages.settings().outsideTurn == 90);
}

TEST_CASE("settings pages: back to the defaults leaves alone what the page does not show")
{
    data::ProgramSettings own;

    own.fullscreen = true; // a tablet's window is one always, whatever the file says
    own.touch = data::TouchSetting::Off;
    own.joystick = data::JoystickSetting::Off;
    own.joystickInvert = {true, false, false, false};
    own.mapPerspective = false;

    Pages tablet;

    tablet.facts = {false, true, false, false};
    tablet.pages.setSettings(own);
    CHECK(tablet.tap("defaults") == "renderer,field-of-view,");
    CHECK(tablet.pages.settings().fullscreen);
    tablet.tap("tab-controls");
    CHECK(tablet.tap("defaults") == "touch,gamepad,outside-mouse,");
    CHECK(tablet.pages.settings().touch == data::ProgramSettings{}.touch);
    CHECK(tablet.pages.settings().joystick == data::JoystickSetting::Off);
    CHECK(tablet.pages.settings().joystickInvert[0]);
    tablet.tap("tab-game");
    CHECK(tablet.tap("defaults") == "corrections,callsign,record,sharing,editor-map,");

    Pages phone({844, 390, 1.0f}, true);

    phone.facts = tablet.facts;
    phone.pages.setSettings(own);
    phone.tap("tab-game");
    CHECK(phone.tap("defaults") == "corrections,callsign,record,sharing,");
    CHECK_FALSE(phone.pages.settings().mapPerspective);

    Pages desktop;

    desktop.pages.setSettings(own);
    desktop.tap("tab-controls");
    CHECK(desktop.tap("defaults") == "gamepad,joystick,joystick-invert,outside-mouse,");
    CHECK(desktop.pages.settings().touch == data::TouchSetting::Off);

    // Over a flight of a tablet, the page PICTURE.
    menu::OverFlight flight;
    Pages over({1280, 800, 1.0f}, false, &flight);

    over.facts = tablet.facts;
    over.pages.setSettings(own);
    over.pages.openOverFlight(SettingsPages::OverPage::Picture);
    CHECK(over.tap("defaults") == "renderer,field-of-view,");
    CHECK(over.pages.settings().fullscreen);
}

TEST_CASE("settings pages: what changed is given once")
{
    Pages p;

    p.tap("tab-sound");
    p.pages.setSoundVolume(35);
    p.pages.setSoundVolume(40);
    CHECK(p.taken() == "sound-volume,");
    CHECK(p.taken().empty()); // no picture was built between them
    p.pages.setSoundVolume(45);
    CHECK(p.taken() == "sound-volume,");
    CHECK(p.taken().empty());
}

TEST_CASE("settings pages: back to the defaults of a weaker device")
{
    const data::ProgramSettings weaker = data::weakerDeviceSettings();
    Pages p;

    p.pages.setDefaults(weaker);
    p.pages.setSettings({});
    p.tap("tab-graphics");
    p.tap("defaults");
    CHECK(p.pages.settings() == weaker);
}

TEST_CASE("settings pages: the graphics: the limit of pictures a second")
{
    constexpr std::string_view kPage =
        "ground-distance,object-distance,detail,hill-relief,sea,smoke,ground-shadows,antialiasing,render-scale,"
        "night-lights,detail-fade,frame-limit,";
    Pages p;

    p.tap("tab-graphics");
    CHECK(p.pages.settings().frameLimit == 60);
    CHECK(p.says("60"));
    CHECK_FALSE(p.says("NO LIMIT"));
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
    CHECK(p.says("NO LIMIT"));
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
    CHECK(p.pages.settings().frameLimit == 60);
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
    CHECK(p.pages.settings().frameLimit == 60);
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

TEST_CASE("settings pages: the graphics: the smoke and the shadows in three steps, and back to the default")
{
    for (const bool phone : {false, true})
    {
        CAPTURE(phone);

        Pages p(phone ? ui::Area{2442, 1227, 3.0f} : ui::Area{}, phone);

        p.tap("tab-graphics");

        using data::GroundShadowsSetting;
        using data::SmokeSetting;

        for (const SmokeSetting step : {SmokeSetting::Off, SmokeSetting::Strong, SmokeSetting::Soft})
        {
            CHECK(p.tap("smoke", (static_cast<float>(step) + 0.5f) / 3.0f) == "smoke,");
            CHECK(p.pages.settings().smoke == step);
        }

        for (const GroundShadowsSetting step :
             {GroundShadowsSetting::Off, GroundShadowsSetting::Strong, GroundShadowsSetting::Soft})
        {
            CHECK(p.tap("ground-shadows", (static_cast<float>(step) + 0.5f) / 3.0f) == "ground-shadows,");
            CHECK(p.pages.settings().groundShadows == step);
        }

        p.tap("smoke", 0.1f);
        p.tap("ground-shadows", 0.9f);
        p.tap("defaults");
        CHECK(p.pages.settings().smoke == data::ProgramSettings{}.smoke);
        CHECK(p.pages.settings().groundShadows == data::ProgramSettings{}.groundShadows);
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
                 {"renderer",    "fullscreen",   "field-of-view", "ground-distance", "object-distance",
                  "detail",      "antialiasing", "render-scale",  "night-lights",    "detail-fade",
                  "frame-limit", "sound",        "sound-volume",  "gamepad",         "hill-relief",
                  "sea",         "joystick",     "invert-x",      "invert-rudder",   "outside-mouse",
                  "game",        "callsign",     "record",        "sharing",         "editor-map",
                  "corrections", "smoke",        "ground-shadows"})
            {
                ui::Box box;

                if (p.ui.find(name, box))
                {
                    CAPTURE(test::String(name));
                    CHECK(box.x >= (p.phone ? 154.0f : 264.0f));
                    CHECK(box.right() <= p.ui.width());
                    CHECK(box.bottom() <= p.ui.height());
                    CHECK(box.y >= defaults.bottom());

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

namespace
{
// Every name of the page GRAPHICS that a setting has.
constexpr std::string_view kRows[]{"ground-distance", "object-distance", "detail",       "hill-relief",  "sea",
                                   "smoke",           "ground-shadows",  "antialiasing", "render-scale", "night-lights",
                                   "detail-fade",     "frame-limit"};
} // namespace

TEST_CASE("settings pages: over a flight every row of the graphics, by the keys, each in view when it has them")
{
    const menu::OverFlight flight;

    // A PC's window, a small one, an iPad's, a tablet's, a phone's.
    for (const ui::Area& area : {ui::Area{1280, 720, 1.0f}, ui::Area{1000, 680, 1.0f}, ui::Area{2360, 1640, 2.0f},
                                 ui::Area{2560, 1526, 2.475f}, ui::Area{2442, 1227, 3.0f}})
    {
        CAPTURE(area.width);

        const bool phone = area.width == 2442.0f;
        Pages p(area, phone, &flight);

        p.facts.touch = area.scale > 1.0f;

        Pages menu(area, phone);

        menu.tap("tab-graphics");
        p.send({});
        p.send({});

        ui::Input down;

        down.kind = Kind::Go;
        down.direction = ui::Direction::Down;

        ui::Box close;

        REQUIRE(p.ui.find("close", close));

        const float right = close.right();

        CHECK(right <= p.ui.width() / 2.0f); // the world is seen beside it

        // Down through the rows; of the two switches side by side the other one by the key to its side.
        bool both = false;

        p.ui.focus("ground-distance");

        size_t seen = 0;

        for (size_t step = 0; step < 16; ++step)
        {
            p.send({});

            for (const std::string_view name : kRows)
            {
                if (p.ui.focused(name))
                {
                    CAPTURE(test::String(name));

                    ui::Box box;

                    REQUIRE(p.ui.find(name, box));
                    CHECK(box.y >= close.bottom());
                    CHECK(box.bottom() <= p.ui.height());
                    CHECK(box.right() <= right + 1.0f);
                    CHECK(box.h >= (p.facts.touch ? ui::Ui::kFinger - 2.0f : 32.0f));
                    ++seen;
                }
            }

            const bool lights = p.ui.focused("night-lights");

            if (!both && (lights || p.ui.focused("detail-fade")))
            {
                ui::Input side;

                side.kind = Kind::Go;
                side.direction = lights ? ui::Direction::Right : ui::Direction::Left;
                p.send(side);
                CHECK(p.ui.focused(lights ? "detail-fade" : "night-lights"));
                both = true;

                continue;
            }

            p.send(down);
        }

        CHECK(seen >= std::size(kRows));

        for (const std::string_view name : kRows)
        {
            CHECK(p.has(name) == menu.has(name));
        }

        CHECK(p.taken().empty());
    }
}

TEST_CASE("settings pages: over a flight all of the graphics seen at once, none over another, but on a phone")
{
    const menu::OverFlight flight;

    // A PC's window, two tablets', an iPad's; last a phone's, whose rows scroll.
    for (const ui::Area& area : {ui::Area{1280, 720, 1.0f}, ui::Area{1280, 800, 1.0f}, ui::Area{1376, 1032, 1.0f},
                                 ui::Area{2360, 1640, 2.0f}, ui::Area{914, 411, 1.0f}})
    {
        CAPTURE(area.width);

        const bool phone = area.width == 914.0f;
        Pages p(area, phone, &flight);

        p.facts.touch = area.height != 720.0f;
        p.send({});
        p.send({});

        ui::Box close;
        ui::Box defaults;

        REQUIRE(p.ui.find("close", close));
        REQUIRE(p.ui.find("defaults", defaults));

        const float bottom = p.ui.height();
        test::Vector<ui::Box> placed;
        size_t inView = 0;

        for (const std::string_view name : kRows)
        {
            CAPTURE(test::String(name));

            ui::Box box;

            REQUIRE(p.ui.find(name, box));
            inView += box.y >= close.bottom() && box.bottom() <= bottom ? 1 : 0;

            for (const ui::Box& other : placed)
            {
                CHECK((box.x >= other.right() || other.x >= box.right() || box.y >= other.bottom() ||
                       other.y >= box.bottom()));
            }

            placed.push_back(box);
        }

        CHECK((inView == std::size(kRows)) == !phone);
    }
}

TEST_CASE("settings pages: over a flight a row changes what it does in the menu, the page is closed by its button and "
          "by Escape")
{
    using Answer = SettingsPages::OverAnswer;
    menu::OverFlight flight;
    Pages p({1280, 720, 1.0f}, false, &flight);

    CHECK(p.tap("ground-distance", 0.1f) == "ground-distance,");
    CHECK(p.pages.settings().groundDistance == 1);
    CHECK(p.tap("hill-relief", 0.9f) == "hill-relief,");
    CHECK(p.pages.settings().hillRelief == data::HillReliefSetting::Strong);
    CHECK(p.tap("sea", 0.6f) == "sea,");
    CHECK(p.pages.settings().sea == data::SeaSetting::Waves);
    p.ui.focus("night-lights");
    p.send({});

    const bool lights = p.pages.settings().nightLights;

    CHECK(p.tap("night-lights") == "night-lights,");
    CHECK(p.pages.settings().nightLights != lights);
    p.tap("defaults");
    CHECK(p.pages.settings().hillRelief == data::ProgramSettings{}.hillRelief);
    CHECK(p.pages.settings().sea == data::ProgramSettings{}.sea);
    CHECK(p.pages.settings().nightLights == data::ProgramSettings{}.nightLights);

    CHECK(p.says("The flight waits"));
    CHECK_FALSE(p.says("from the next flight on"));
    CHECK_FALSE(p.has("show-modern"));
    flight.waits = false;
    flight.edgesNow = false;
    p.ui.focus("antialiasing");
    p.send({});
    CHECK(p.says("The flight goes on"));
    CHECK(p.says("from the next flight on"));
    CHECK(p.answer == Answer::Nothing);

    ui::Input back;

    back.kind = Kind::Back;
    p.send(back);
    CHECK(p.answer == Answer::Close);
    p.send({});
    CHECK(p.answer == Answer::Nothing);

    ui::Box close;

    REQUIRE(p.ui.find("close", close));

    ui::Input press;

    p.ui.toPixels(close.x + 5.0f, close.y + 5.0f, press.x, press.y);
    press.kind = Kind::Down;
    p.send(press);
    press.kind = Kind::Up;
    p.send(press);
    CHECK(p.answer == Answer::Close);
}

TEST_CASE("settings pages: over a flight in a classic picture: whose settings they are, and the way to it")
{
    menu::OverFlight flight;

    flight.renderer = data::RendererSetting::Classic;

    for (const bool phone : {false, true})
    {
        CAPTURE(phone);

        Pages p(phone ? ui::Area{2442, 1227, 3.0f} : ui::Area{1280, 720, 1.0f}, phone, &flight);

        CHECK(p.says("These settings are the modern picture's"));

        ui::Box show;

        REQUIRE(p.ui.find("show-modern", show));

        ui::Input press;

        p.ui.toPixels(show.x + 5.0f, show.y + 5.0f, press.x, press.y);
        press.kind = Kind::Down;
        p.send(press);
        press.kind = Kind::Up;
        p.send(press);
        CHECK(p.answer == SettingsPages::OverAnswer::ShowModern);
        CHECK(p.taken().empty());
    }
}

TEST_CASE("settings pages: the pause's menu over a flight: each of its pages and the way back, the flight's end")
{
    using Answer = SettingsPages::OverAnswer;
    using Page = SettingsPages::OverPage;
    menu::OverFlight flight;

    for (const bool phone : {false, true})
    {
        CAPTURE(phone);

        Pages p(phone ? ui::Area{914, 411, 1.0f} : ui::Area{1280, 720, 1.0f}, phone, &flight);
        ui::Input back;

        back.kind = Kind::Back;

        ui::Input press;

        press.kind = Kind::Press;

        const auto go = [&p](ui::Direction direction)
        {
            ui::Input key;

            key.kind = Kind::Go;
            key.direction = direction;
            p.send(key);
        };

        p.pages.openOverFlight(Page::Pause);
        CHECK(p.says("PAUSED"));
        CHECK(p.says("Ctrl+Q"));

        for (const std::string_view name : {"resume", "pause-picture", "pause-graphics", "pause-sound", "end-flight"})
        {
            CAPTURE(test::String(name));
            CHECK(p.ui.focused(name)); // RESUME has the keys first

            ui::Box box;

            REQUIRE(p.ui.find(name, box));
            CHECK(box.y >= 0.0f);
            CHECK(box.bottom() <= p.ui.height());
            CHECK(p.answer == Answer::Nothing);

            if (name.starts_with("pause-"))
            {
                p.send(press);
                p.send({});
                CHECK_FALSE(p.says("PAUSED"));
                CHECK(p.has("close"));
                CHECK(p.says("BACK"));
                p.send(back);
                CHECK(p.answer == Answer::Nothing);
                p.send({});
                CHECK(p.says("PAUSED"));
                CHECK(p.ui.focused(name)); // where the page was opened
            }

            go(ui::Direction::Down);
        }

        p.ui.focus("end-flight");
        p.send(press);
        CHECK(p.answer == Answer::EndFlight);
        p.ui.focus("resume");
        p.send(press);
        CHECK(p.answer == Answer::Close);
        p.send(back);
        CHECK(p.answer == Answer::Close);
        CHECK(p.taken().empty());
        flight.keyboard = false;
        CHECK_FALSE(p.says("Ctrl+Q"));
        flight.keyboard = true;
    }

    {
        Pages p({1280, 720, 1.0f}, false, &flight);

        p.pages.openOverFlight(Page::Pause);
        p.send({});
        CHECK_FALSE(p.has("pause-controls")); // without the table
    }

    // The players of a network game share the time.
    flight.waits = false;

    Pages p({1280, 720, 1.0f}, false, &flight);

    p.pages.openOverFlight(Page::Pause);
    CHECK_FALSE(p.says("PAUSED"));
    CHECK(p.says("The flight goes on"));
}

TEST_CASE("settings pages: over a flight the picture and the sound, their rows seen at once and none over another")
{
    using Page = SettingsPages::OverPage;
    const menu::OverFlight flight;

    for (const bool phone : {false, true})
    {
        CAPTURE(phone);

        Pages p(phone ? ui::Area{914, 411, 1.0f} : ui::Area{1280, 720, 1.0f}, phone, &flight);

        for (const Page page : {Page::Picture, Page::Sound})
        {
            p.pages.openOverFlight(page);
            p.send({});
            p.send({});

            const std::initializer_list<std::string_view> picture{"renderer", "field-of-view", "fullscreen"};
            const std::initializer_list<std::string_view> sound{"sound", "sound-volume"};
            ui::Box above;

            REQUIRE(p.ui.find("close", above));

            for (const std::string_view name : page == Page::Picture ? picture : sound)
            {
                CAPTURE(test::String(name));

                ui::Box box;

                REQUIRE(p.ui.find(name, box));
                CHECK(box.y >= above.bottom());
                CHECK(box.bottom() <= p.ui.height());
                above = box;
            }
        }

        CHECK(p.tap("sound-volume", 0.0f) == "sound-volume,");
        CHECK(p.pages.settings().soundVolume == 0);
        p.pages.openOverFlight(Page::Picture);
        CHECK(p.tap("renderer", 0.5f) == "renderer,");
        CHECK(p.pages.settings().renderer == data::RendererSetting::Classic);
        p.pages.showRenderer(data::RendererSetting::ClassicSmooth); // F12
        CHECK(p.tap("renderer", 0.9f).empty());
        CHECK(p.tap("fullscreen") == "fullscreen,");
        CHECK(p.pages.settings().fullscreen);
    }
}
