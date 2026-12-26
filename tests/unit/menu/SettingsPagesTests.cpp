// The settings' pages (src/menu/SettingsPages.h, .claude/docs/menu.md "The settings") used by made input: each control
// changes its setting alone and names it, the detail's levels, the player's own numbers left alone, the defaults.
#include <doctest/doctest.h>

#include "menu/SettingsPages.h"

#include <string>
#include <string_view>
#include <vector>

using namespace reborn;
using menu::SettingsPages;
using Kind = ui::Input::Kind;

namespace
{

struct Pages
{
    std::vector<ui::Shape> shapes = std::vector<ui::Shape>(8192);
    ui::Canvas canvas{shapes};
    std::vector<char> spoken = std::vector<char>(8192);
    ui::Ui ui{canvas, spoken};
    SettingsPages pages;
    menu::SettingsFacts facts;
    bool choose = false;

    explicit Pages(const ui::Area& area = {})
    {
        ui.setArea(area, {0, 0, 1000, 680}, {0, 0, 1280, 720});
        send({});
    }
    void send(const ui::Input& input)
    {
        ui.begin(input, 1000);
        const bool asked = pages.build(ui, facts, "C:/Games/Su-27");
        ui.end();
        choose = asked;
        CHECK(canvas.leftOut() == 0);
    }
    // Pressed at a part of its width; what changed by it, a comma after each.
    std::string tap(std::string_view name, float across = 0.5f)
    {
        CAPTURE(std::string(name));
        send({});
        pages.takeChanged();
        ui::Box box;
        REQUIRE(ui.find(name, box));
        ui::Input input;
        ui.toPixels(box.x + box.w * across, box.y + box.h / 2.0f, input.x, input.y);
        input.kind = Kind::Down;
        send(input);
        std::string names = taken();
        input.kind = Kind::Up;
        send(input);
        const bool asked = choose;
        names += taken();
        send({});
        choose = asked;
        return names;
    }
    std::string taken()
    {
        std::string names;
        for (const std::string_view name : pages.takeChanged())
        {
            names += std::string(name) + ",";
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
    CHECK(p.tap("antialiasing", 0.9f) == "antialiasing,");
    CHECK(p.pages.settings().antialiasing == 16);
    CHECK(p.tap("antialiasing", 0.1f) == "antialiasing,");
    CHECK(p.pages.settings().antialiasing == 0);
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

TEST_CASE("settings pages: the detail's levels, the player's own numbers left alone")
{
    const data::ProgramSettings usual;
    CHECK(menu::detailLevelOf(usual) == 2); // High is the default
    Pages p;
    CHECK(p.tap("detail", 0.1f) == "ground-distance,object-distance,detail,");
    CHECK(menu::detailLevelOf(p.pages.settings()) == 0);
    CHECK(p.tap("detail", 0.5f) == "ground-distance,object-distance,detail,");
    CHECK(menu::detailLevelOf(p.pages.settings()) == 1);
    CHECK_FALSE(p.says("Custom"));

    data::ProgramSettings own;
    own.groundDistance = 20;
    p.pages.setSettings(own);
    CHECK(p.says("Custom"));
    CHECK(p.tap("fullscreen") == "fullscreen,");
    CHECK(p.pages.settings().groundDistance == 20);
    CHECK(p.tap("detail", 0.9f) == "ground-distance,object-distance,detail,");
    CHECK(menu::detailLevelOf(p.pages.settings()) == 2);
}

TEST_CASE("settings pages: the world's sharpness from a quarter of the window's pixels a side to all of them")
{
    Pages p;
    p.tap("tab-drawing");
    CHECK(p.says("100 %"));
    CHECK(p.tap("render-scale", 0.0f) == "render-scale,");
    CHECK(p.pages.settings().renderScale == 25);
    CHECK(p.says("25 %"));
    CHECK(p.tap("render-scale", 0.999f) == "render-scale,");
    CHECK(p.pages.settings().renderScale == 100);
    p.tap("render-scale", 0.5f);
    CHECK(p.pages.settings().renderScale > 50);
    CHECK(p.pages.settings().renderScale < 75);
    CHECK(p.tap("defaults").find("render-scale,") != std::string::npos);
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
    CHECK(p.pages.settings().detail == 8);
    CHECK(p.pages.settings().soundVolume == 20);
    p.tap("tab-game");
    CHECK(p.tap("defaults") == "callsign,record,editor-map,");
    CHECK_FALSE(p.pages.settings().record);
    CHECK(p.pages.settings().callsignName().empty());
    CHECK(p.pages.settings().gameFolder() == "D:/Su27");
    CHECK(p.pages.settings().outsideTurn == 90);
}

TEST_CASE("settings pages: the drawing: the limit of pictures a second")
{
    Pages p;
    p.tap("tab-drawing");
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
    CHECK(p.tap("defaults") == "night-lights,detail-fade,render-scale,frame-limit,");
    CHECK(p.pages.settings().frameLimit == 0);
}

TEST_CASE("settings pages: the drawing: the night's lights, the soft detail, and the page's own defaults")
{
    Pages p;
    p.tap("tab-drawing");
    CHECK(p.pages.settings().nightLights);
    CHECK(p.tap("night-lights") == "night-lights,");
    CHECK_FALSE(p.pages.settings().nightLights);
    CHECK(p.pages.settings().detailFade);
    CHECK(p.tap("detail-fade") == "detail-fade,");
    CHECK_FALSE(p.pages.settings().detailFade);
    CHECK(p.tap("frame-limit", 0.0f) == "frame-limit,");
    CHECK(p.tap("defaults") == "night-lights,detail-fade,render-scale,frame-limit,");
    CHECK(p.pages.settings().nightLights);
    CHECK(p.pages.settings().detailFade);
    CHECK(p.pages.settings().frameLimit == 0);
}

TEST_CASE("settings pages: every control inside its window")
{
    for (const ui::Area& area :
         {ui::Area{1280, 720, 1.0f}, ui::Area{640, 480, 1.0f}, ui::Area{3440, 1440, 1.0f}, ui::Area{2360, 1640, 2.0f}})
    {
        CAPTURE(area.width);
        Pages p(area);
        for (const std::string_view tab : {"tab-picture", "tab-drawing", "tab-sound", "tab-controls", "tab-game"})
        {
            p.tap(tab);
            ui::Box defaults;
            REQUIRE(p.ui.find("defaults", defaults));
            for (const std::string_view name :
                 {"renderer", "fullscreen", "detail", "antialiasing", "field-of-view", "night-lights", "detail-fade",
                  "render-scale", "frame-limit", "sound", "sound-volume", "gamepad", "joystick", "invert-x",
                  "invert-rudder", "outside-mouse", "game", "callsign", "record"})
            {
                ui::Box box;
                if (p.ui.find(name, box))
                {
                    CAPTURE(std::string(name));
                    CHECK(box.x >= 264.0f);
                    CHECK(box.right() <= p.ui.width());
                    CHECK(box.bottom() <= defaults.y);
                    CHECK(box.h >= ui::Ui::kFinger);
                    CHECK(box.w >= ui::Ui::kFinger);
                }
            }
        }
    }
}
