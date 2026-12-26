#include "menu/SettingsPages.h"

#include "menu/Words.h"

namespace reborn::menu
{

using ui::Align;
using ui::Box;
using ui::ButtonKind;
using ui::ButtonLook;
using ui::Weight;

namespace
{
constexpr uint32_t kUsualFieldOfView = 47; // degrees: about the original's (the setting's 0)
constexpr std::array<uint32_t, 5> kSamples{0, 2, 4, 8, 16};
// The limit's scale in pictures a second; its right end is no limit (a higher one of the player's own stands there).
constexpr uint32_t kLeastLimit = 30;
constexpr uint32_t kMostLimit = 240;

// What each page's button puts back; the game's folder never.
constexpr std::array<std::string_view, 7> kPictureNames{
    "renderer", "fullscreen", "ground-distance", "object-distance", "detail", "antialiasing", "field-of-view"};
constexpr std::array<std::string_view, 4> kDrawingNames{"night-lights", "detail-fade", "render-scale", "frame-limit"};
constexpr std::array<std::string_view, 2> kSoundNames{"sound", "sound-volume"};
constexpr std::array<std::string_view, 5> kControlsNames{"touch", "gamepad", "joystick", "joystick-invert",
                                                         "outside-mouse"};
constexpr std::array<std::string_view, 3> kGameNames{"callsign", "record", "editor-map"};
} // namespace

size_t detailLevelOf(const data::ProgramSettings& settings)
{
    for (size_t i = 0; i < kDetailLevels.size(); ++i)
    {
        const DetailLevel& level = kDetailLevels[i];
        if (settings.groundDistance == level.groundDistance && settings.objectDistance == level.objectDistance &&
            settings.detail == level.detail)
        {
            return i;
        }
    }
    return kDetailLevels.size();
}

void SettingsPages::setSettings(const data::ProgramSettings& settings)
{
    settings_ = settings;
    const std::string_view name = settings_.callsignName();
    callsignLength_ = name.size() < callsign_.size() ? name.size() : callsign_.size();
    for (size_t i = 0; i < callsignLength_; ++i)
    {
        callsign_[i] = name[i];
    }
}

std::span<const std::string_view> SettingsPages::takeChanged()
{
    takenCount_ = changedCount_;
    return {changed_.data(), changedCount_};
}

void SettingsPages::changed(std::string_view name)
{
    if (takenCount_ != 0)
    {
        changedCount_ = 0;
        takenCount_ = 0;
    }
    for (size_t i = 0; i < changedCount_; ++i)
    {
        if (changed_[i] == name)
        {
            return;
        }
    }
    if (changedCount_ < changed_.size())
    {
        changed_[changedCount_++] = name;
    }
}

Box SettingsPages::row(ui::Ui& ui, std::string_view name, std::string_view note, float wide)
{
    if (phone_)
    {
        const float x = panel_.x + 16.0f;
        const float usual = panel_.w * 0.56f;
        const Box control{panel_.right() - 14.0f - (wide > 0.0f ? 120.0f : usual), y_, wide > 0.0f ? 120.0f : usual,
                          48.0f};
        ui.label(x, y_ + 21.0f, name, 17.0f, Weight::Strong, 1.0f, Align::Left, control.x - x - 12.0f);
        ui.label(x, y_ + 40.0f, note, 13.0f, Weight::Regular, 0.75f, Align::Left, control.x - x - 12.0f);
        ui.line(x, y_ + 54.0f, panel_.right() - 14.0f);
        y_ += 61.0f;
        return control;
    }
    const float x = panel_.x + 28.0f;
    const float usual = panel_.w * 0.48f < 470.0f ? panel_.w * 0.48f : 470.0f;
    const Box control{panel_.right() - 26.0f - (wide > 0.0f ? wide : usual), y_, wide > 0.0f ? wide : usual, 52.0f};
    ui.label(x, y_ + 25.0f, name, 20.0f, Weight::Strong, 1.0f, Align::Left, control.x - x - 16.0f);
    ui.label(x, y_ + 48.0f, note, 15.0f, Weight::Regular, 0.75f, Align::Left, control.x - x - 16.0f);
    ui.line(x, y_ + 76.0f, panel_.right() - 26.0f);
    y_ += 96.0f;
    return control;
}

bool SettingsPages::build(ui::Ui& ui, const SettingsFacts& facts, std::string_view folder, bool phone)
{
    phone_ = phone;
    if (takenCount_ != 0)
    {
        changedCount_ = 0;
        takenCount_ = 0;
    }
    const float top = phone_ ? 68.0f : 92.0f;
    const float edge = phone_ ? 12.0f : 24.0f;
    const Box tabs = phone_ ? Box{edge, top, 130.0f, 52.0f} : Box{edge, top, 220.0f, 58.0f};
    constexpr std::array<std::string_view, 5> kTabs{"PICTURE", "DRAWING", "SOUND", "CONTROLS", "GAME"};
    constexpr std::array<std::string_view, 5> kTabNames{"tab-picture", "tab-drawing", "tab-sound", "tab-controls",
                                                        "tab-game"};
    for (size_t i = 0; i < kTabs.size(); ++i)
    {
        ButtonLook look;
        look.size = phone_ ? 16.0f : 18.0f;
        look.align = Align::Left;
        look.kind = static_cast<size_t>(tab_) == i ? ButtonKind::On : ButtonKind::Plain;
        if (ui.button(kTabNames[i],
                      {tabs.x, tabs.y + (tabs.h + (phone_ ? 8.0f : 12.0f)) * static_cast<float>(i), tabs.w, tabs.h},
                      kTabs[i], look))
        {
            tab_ = static_cast<Tab>(i);
        }
    }
    const float left = tabs.right() + (phone_ ? 12.0f : 20.0f);
    panel_ = {left, top, ui.width() - left - edge, ui.height() - top - edge};
    ui.panel(panel_);
    y_ = panel_.y + (phone_ ? 10.0f : 20.0f);
    bool choose = false;
    switch (tab_)
    {
    case Tab::Picture:
        picture(ui, facts);
        break;
    case Tab::Drawing:
        drawing(ui);
        break;
    case Tab::Sound:
        sound(ui);
        break;
    case Tab::Controls:
        controls(ui, facts);
        break;
    case Tab::Game:
        choose = game(ui, facts, folder);
        break;
    }
    ButtonLook look;
    look.size = 15.0f;
    if (ui.button("defaults",
                  phone_ ? Box{panel_.x + 16.0f, panel_.bottom() - 58.0f, 230.0f, 48.0f}
                         : Box{panel_.x + 28.0f, panel_.bottom() - 74.0f, 260.0f, 52.0f},
                  "BACK TO THE DEFAULTS", look))
    {
        defaults();
    }
    ui.label(panel_.right() - (phone_ ? 14.0f : 26.0f), panel_.bottom() - (phone_ ? 28.0f : 42.0f),
             "Holds from the next flight on", 15.0f, Weight::Regular, 0.75f, Align::Right);
    return choose;
}

void SettingsPages::defaults()
{
    const data::ProgramSettings usual;
    std::span<const std::string_view> names;
    switch (tab_)
    {
    case Tab::Picture:
        settings_.renderer = usual.renderer;
        settings_.fullscreen = usual.fullscreen;
        settings_.groundDistance = usual.groundDistance;
        settings_.objectDistance = usual.objectDistance;
        settings_.detail = usual.detail;
        settings_.antialiasing = usual.antialiasing;
        settings_.fieldOfView = usual.fieldOfView;
        names = kPictureNames;
        break;
    case Tab::Drawing:
        settings_.nightLights = usual.nightLights;
        settings_.detailFade = usual.detailFade;
        settings_.renderScale = usual.renderScale;
        settings_.frameLimit = usual.frameLimit;
        names = kDrawingNames;
        break;
    case Tab::Sound:
        settings_.sound = usual.sound;
        settings_.soundVolume = usual.soundVolume;
        names = kSoundNames;
        break;
    case Tab::Controls:
        settings_.touch = usual.touch;
        settings_.gamepad = usual.gamepad;
        settings_.joystick = usual.joystick;
        settings_.joystickInvert = usual.joystickInvert;
        settings_.outsideMouse = usual.outsideMouse;
        names = kControlsNames;
        break;
    case Tab::Game:
        settings_.callsign = usual.callsign;
        settings_.record = usual.record;
        settings_.mapPerspective = usual.mapPerspective;
        callsignLength_ = 0;
        names = kGameNames;
        break;
    }
    for (const std::string_view name : names)
    {
        changed(name);
    }
}

void SettingsPages::picture(ui::Ui& ui, const SettingsFacts& facts)
{
    constexpr std::array<std::string_view, 3> kRenderers{"MODERN", "CLASSIC", "CLASSIC SMOOTH"};
    size_t chosen = static_cast<size_t>(settings_.renderer);
    if (ui.choice("renderer",
                  row(ui, "Picture", facts.touch ? "how the world is drawn" : "F12 changes it in flight too"),
                  kRenderers, chosen, 14.0f))
    {
        settings_.renderer = static_cast<data::RendererSetting>(chosen);
        changed("renderer");
    }
    if (facts.fullscreen && ui.toggle("fullscreen", row(ui, "Full screen", "Alt+Enter", 160.0f), settings_.fullscreen))
    {
        changed("fullscreen");
    }
    constexpr std::array<std::string_view, 3> kLevels{"LOW", "MEDIUM", "HIGH"};
    chosen = detailLevelOf(settings_);
    // The player's own numbers are left alone until he chooses a level.
    const std::string_view note = chosen < kLevels.size() ? "how far and how finely the ground is drawn"
                                                          : "Custom: your own numbers in reborn.ini";
    if (ui.choice("detail", row(ui, "Detail", note), kLevels, chosen))
    {
        settings_.groundDistance = kDetailLevels[chosen].groundDistance;
        settings_.objectDistance = kDetailLevels[chosen].objectDistance;
        settings_.detail = kDetailLevels[chosen].detail;
        changed("ground-distance");
        changed("object-distance");
        changed("detail");
    }
    constexpr std::array<std::string_view, 5> kEdges{"OFF", "2\u00D7", "4\u00D7", "8\u00D7", "16\u00D7"};
    chosen = kSamples.size();
    for (size_t i = 0; i < kSamples.size(); ++i)
    {
        chosen = kSamples[i] == settings_.antialiasing ? i : chosen;
    }
    if (ui.choice("antialiasing", row(ui, "Smooth edges", "antialiasing"), kEdges, chosen))
    {
        settings_.antialiasing = kSamples[chosen];
        changed("antialiasing");
    }
    // Its scale in degrees; at the original's place it is the setting's `original`.
    using Settings = data::ProgramSettings;
    constexpr float kRange = static_cast<float>(Settings::kMaxFieldOfView - Settings::kMinFieldOfView);
    const Box view = row(ui, "Field of view", "how much of the world fits in the window");
    const uint32_t degrees = settings_.fieldOfView == 0 ? kUsualFieldOfView : settings_.fieldOfView;
    float value = static_cast<float>(degrees - Settings::kMinFieldOfView) / kRange;
    if (ui.slider("field-of-view", {view.x + 14.0f, view.y, view.w - 130.0f, view.h}, value, 1.0f / kRange))
    {
        const uint32_t now = Settings::kMinFieldOfView + static_cast<uint32_t>(value * kRange + 0.5f);
        settings_.fieldOfView = now == kUsualFieldOfView ? 0 : now;
        changed("field-of-view");
    }
    Words<16> words;
    if (settings_.fieldOfView == 0)
    {
        words.add("ORIGINAL");
    }
    else
    {
        words.number(settings_.fieldOfView).add("\u00B0");
    }
    ui.label(view.right(), view.y + 32.0f, words.text(), 15.0f, Weight::Strong, 1.0f, Align::Right);
}

void SettingsPages::drawing(ui::Ui& ui)
{
    if (ui.toggle("night-lights", row(ui, "Night lights", "lamps that glow from far, and stars", 160.0f),
                  settings_.nightLights))
    {
        changed("night-lights");
    }
    if (ui.toggle("detail-fade", row(ui, "Soft detail", "what comes nearer appears softly, not at once", 160.0f),
                  settings_.detailFade))
    {
        changed("detail-fade");
    }
    constexpr float kLeastScale = static_cast<float>(data::ProgramSettings::kLeastRenderScale);
    const Box scale = row(ui, "World's sharpness", "less: faster on a weak graphics card");
    float share = (static_cast<float>(settings_.renderScale) - kLeastScale) / (100.0f - kLeastScale);
    if (ui.slider("render-scale", {scale.x + 14.0f, scale.y, scale.w - 130.0f, scale.h}, share, 5.0f / 75.0f))
    {
        settings_.renderScale = static_cast<uint32_t>(kLeastScale + share * (100.0f - kLeastScale) + 0.5f);
        changed("render-scale");
    }
    Words<8> percent;
    percent.number(settings_.renderScale).add(" %");
    ui.label(scale.right(), scale.y + 32.0f, percent.text(), 15.0f, Weight::Strong, 1.0f, Align::Right);
    // The right end is one step past the highest limit: none.
    constexpr float kRange = static_cast<float>(kMostLimit + 1 - kLeastLimit);
    const Box limit = row(ui, "Pictures a second", "fewer: less heat, a longer battery");
    const uint32_t set = settings_.frameLimit;
    const uint32_t shown = set == 0 || set > kMostLimit ? kMostLimit + 1 : set < kLeastLimit ? kLeastLimit : set;
    float value = static_cast<float>(shown - kLeastLimit) / kRange;
    if (ui.slider("frame-limit", {limit.x + 14.0f, limit.y, limit.w - 130.0f, limit.h}, value, 1.0f / kRange))
    {
        const uint32_t now = kLeastLimit + static_cast<uint32_t>(value * kRange + 0.5f);
        settings_.frameLimit = now > kMostLimit ? 0 : now;
        changed("frame-limit");
    }
    Words<16> words;
    if (set == 0)
    {
        words.add("NO LIMIT");
    }
    else
    {
        words.number(settings_.frameLimit);
    }
    ui.label(limit.right(), limit.y + 32.0f, words.text(), 15.0f, Weight::Strong, 1.0f, Align::Right);
}

void SettingsPages::sound(ui::Ui& ui)
{
    constexpr std::array<std::string_view, 3> kStyles{"OFF", "ORIGINAL", "MODERN"};
    size_t chosen = static_cast<size_t>(settings_.sound);
    if (ui.choice("sound", row(ui, "Sound", "the game's own sounds, as they were or clearer"), kStyles, chosen, 14.0f))
    {
        settings_.sound = static_cast<data::SoundSetting>(chosen);
        changed("sound");
    }
    const Box volume = row(ui, "Volume", "of everything heard in flight");
    float value = static_cast<float>(settings_.soundVolume) / 100.0f;
    if (ui.slider("sound-volume", {volume.x + 14.0f, volume.y, volume.w - 130.0f, volume.h}, value, 0.05f))
    {
        settings_.soundVolume = static_cast<uint32_t>(value * 100.0f + 0.5f);
        changed("sound-volume");
    }
    Words<8> words;
    words.number(settings_.soundVolume).add(" %");
    ui.label(volume.right(), volume.y + 32.0f, words.text(), 15.0f, Weight::Strong, 1.0f, Align::Right);
}

void SettingsPages::controls(ui::Ui& ui, const SettingsFacts& facts)
{
    size_t chosen = 0;
    if (facts.touch)
    {
        constexpr std::array<std::string_view, 3> kTouch{"AUTO", "ON", "OFF"};
        chosen = static_cast<size_t>(settings_.touch);
        if (ui.choice("touch", row(ui, "Touch controls", "over the picture, for your fingers"), kTouch, chosen, 14.0f))
        {
            settings_.touch = static_cast<data::TouchSetting>(chosen);
            changed("touch");
        }
    }
    constexpr std::array<std::string_view, 2> kPads{"GAMEPAD", "JOYSTICK"};
    chosen = static_cast<size_t>(settings_.gamepad);
    if (ui.choice("gamepad", row(ui, "Gamepad", "read by its sticks and buttons, or as a joystick"), kPads, chosen,
                  14.0f))
    {
        settings_.gamepad = static_cast<data::GamepadSetting>(chosen);
        changed("gamepad");
    }
    if (facts.joystick)
    {
        constexpr std::array<std::string_view, 3> kSticks{"OFF", "AS IN THE GAME", "ON"};
        chosen = static_cast<size_t>(settings_.joystick);
        if (ui.choice("joystick", row(ui, "Joystick", "flies whenever it is connected"), kSticks, chosen, 14.0f))
        {
            settings_.joystick = static_cast<data::JoystickSetting>(chosen);
            changed("joystick");
        }
        constexpr std::array<std::string_view, 4> kAxes{"SIDE", "PITCH", "THROTTLE", "RUDDER"};
        constexpr std::array<std::string_view, 4> kAxisNames{"invert-x", "invert-y", "invert-throttle",
                                                             "invert-rudder"};
        const Box axes = row(ui, "Turned round", "the joystick's axes that move the wrong way");
        const float wide = (axes.w - 24.0f) / 4.0f;
        for (size_t i = 0; i < kAxes.size(); ++i)
        {
            ButtonLook look;
            look.size = 13.0f;
            look.kind = settings_.joystickInvert[i] ? ButtonKind::On : ButtonKind::Plain;
            if (ui.button(kAxisNames[i], {axes.x + (wide + 8.0f) * static_cast<float>(i), axes.y, wide, axes.h},
                          kAxes[i], look))
            {
                settings_.joystickInvert[i] = !settings_.joystickInvert[i];
                changed("joystick-invert");
            }
        }
    }
    if (ui.toggle("outside-mouse",
                  row(ui, facts.touch ? "Outside view by a finger" : "Outside view by the mouse",
                      facts.touch ? "one finger turns it, two bring it nearer"
                                  : "a drag turns it, the wheel brings it nearer",
                      160.0f),
                  settings_.outsideMouse))
    {
        changed("outside-mouse");
    }
}

bool SettingsPages::game(ui::Ui& ui, const SettingsFacts& facts, std::string_view folder)
{
    bool choose = false;
    if (facts.gameFolder)
    {
        const Box place = row(ui, "The game's folder", folder, 160.0f);
        choose = ui.button("game", place, "CHANGE");
    }
    const std::string_view typed{callsign_.data(), callsignLength_};
    const bool good = typed.empty() || data::isCallsign(typed);
    const Box name = row(
        ui, "Callsign", good ? "your name in a network game" : "Plain letters only: no diacritics, no space at an end");
    if (ui.field("callsign", name, callsign_, callsignLength_, "the game's"))
    {
        const std::string_view now{callsign_.data(), callsignLength_};
        if (now.empty())
        {
            settings_.callsign = {};
            changed("callsign");
        }
        else if (settings_.setCallsign(now))
        {
            changed("callsign");
        }
    }
    if (ui.toggle("record", row(ui, "Record each flight", "to watch it again in RECORDINGS", 160.0f), settings_.record))
    {
        changed("record");
    }
    if (facts.editor && !phone_)
    {
        constexpr std::array<std::string_view, 2> kViews{"PERSPECTIVE", "FLAT"};
        size_t view = settings_.mapPerspective ? 0 : 1;
        if (ui.choice("editor-map", row(ui, "The editor's map", "hills lean as from an aircraft, or do not"), kViews,
                      view, 14.0f))
        {
            settings_.mapPerspective = view == 0;
            changed("editor-map");
        }
    }
    return choose;
}

} // namespace reborn::menu
