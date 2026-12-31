// The settings' pages of the start menu (.claude/docs/menu.md "The settings"): the picture, its graphics, the sound,
// the controls, the game. They change a copy of the settings and name what changed; the application writes it.
// Portable.
#pragma once

#include "data/ProgramSettings.h"
#include "menu/ControlsPage.h"
#include "ui/Ui.h"

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::menu
{

// Which of the settings mean something on this device.
struct SettingsFacts
{
    bool fullscreen = true; // a window that can be one (not the iPad's, always the whole display)
    bool touch = false;     // flown by fingers
    bool joystick = true;   // one can be connected
    bool gameFolder = true; // the game's folder can be chosen
    bool editor = true;     // the mission editor is there
    bool modern = true;     // the modern picture is there; without it the page PICTURE has what classic flat's own is
    bool sound = true;      // the flight is heard
    bool controls = true;   // anything of the page CONTROLS
    bool network = true;    // other players: a callsign, shared missions
    // Without `modern`: the modern picture is the only one, drawn by a small graphics chip (Symbian's phones). The page
    // GRAPHICS is there without the smooth edges and the pictures' pace; PICTURE has what every picture has.
    bool smallChip = false;
    // A mission can be flown with the original's bugs fixed (corrections.md).
    bool corrections = true;
};

// The pages laid over a flight's picture: what that flight is like.
struct OverFlight
{
    data::RendererSetting renderer = data::RendererSetting::Modern; // the picture shown, F12's too
    bool fullscreen = false;                                        // the window as it is, Alt+Enter's too
    bool keyboard = true;                                           // the keys are said beside what they do
    bool waits = true;    // the flight stands still meanwhile (not a network game's)
    bool edgesNow = true; // another smoothness of the edges is drawn at once, else from the next flight on
    uint32_t axes = 0xF;  // of the flight's joystick, a bit each as data's axis functions; others: the next flight's
    bool kept = true;     // the last change was written into the settings' file
};

class SettingsPages
{
public:
    static constexpr size_t kMostNames = 16;

    // What "back to the defaults" gives: this device's.
    void setDefaults(const data::ProgramSettings& defaults)
    {
        defaults_ = defaults;
    }

    // The settings as the file has them.
    void setSettings(const data::ProgramSettings& settings);

    const data::ProgramSettings& settings() const
    {
        return settings_;
    }

    // The table of the keys and the devices, the application's; null: the page CONTROLS has only its few rows (a
    // phone).
    void setControls(ControlsPage* controls)
    {
        table_ = controls;
    }

    // The page CONTROLS with its table is the one shown: the devices are worth reading.
    bool showsControls() const
    {
        return table_ != nullptr && tab_ == Tab::Controls;
    }

    // Something is asked over the page: Escape and the page's other elements are not for anybody else.
    bool asks() const
    {
        return showsControls() && table_->isOpen();
    }

    // The sound's volume, %, as a flight left it (the phone's keys): changed as on its page.
    void setSoundVolume(uint32_t percent);
    // The settings changed since the last call, by their names in the file, each once; good until the next build.
    std::span<const std::string_view> takeChanged();

    // The tabs and the page of the one chosen under the row of the page's name; whether the game's folder is to be
    // chosen. `folder`: the one in use.
    bool build(ui::Ui& ui, const SettingsFacts& facts, std::string_view folder, bool phone = false);

    // The pages over the picture of a flight: the pause's menu in the middle, and from it (or by itself) one page of
    // the settings in a narrow column at the window's left side: the same rows as in the menu, whatever they are, in a
    // box that scrolls where they do not fit.
    enum class OverPage : uint8_t
    {
        Pause,
        Picture,
        Graphics,
        Sound,
        Controls, // only with the table (setControls), wide
    };
    // The page to begin with. The way back from a page of the settings is the pause's menu when that was the first.
    void openOverFlight(OverPage page);

    OverPage overPage() const
    {
        return overPage_;
    }

    // The picture and the window changed by another way than these pages: what their rows show.
    void showRenderer(data::RendererSetting renderer)
    {
        settings_.renderer = renderer;
    }

    void showFullscreen(bool fullscreen)
    {
        settings_.fullscreen = fullscreen;
    }

    // What was pressed beside the rows.
    enum class OverAnswer : uint8_t
    {
        Nothing,
        Close,      // back to the flight: RESUME, the page's button, Escape, the pad's right button
        ShowModern, // the modern picture in place of the classic one
        EndFlight,
    };
    OverAnswer buildOverFlight(ui::Ui& ui, const SettingsFacts& facts, const OverFlight& flight, bool phone = false);

private:
    enum class Tab : uint8_t
    {
        Picture,
        Graphics,
        Sound,
        Controls,
        Game,
    };

    OverAnswer overControls(ui::Ui& ui, const SettingsFacts& facts, const OverFlight& flight);
    OverAnswer pauseMenu(ui::Ui& ui, const OverFlight& flight);
    void picture(ui::Ui& ui, const SettingsFacts& facts);
    void classicPicture(ui::Ui& ui);
    void graphics(ui::Ui& ui, const SettingsFacts& facts);
    void sound(ui::Ui& ui);
    void controls(ui::Ui& ui, const SettingsFacts& facts);
    bool game(ui::Ui& ui, const SettingsFacts& facts, std::string_view folder);
    void defaults(const SettingsFacts& facts);
    void dropTaken();
    // A row's name and what it is; the place of its control, `wide` at its right end. Over a flight closeRow's.
    ui::Box row(ui::Ui& ui, std::string_view name, std::string_view note, float wide = 0.0f);
    // The same on the page of the graphics, whose rows are closer, its two switches in one; on a phone two columns,
    // the control under its name; over a flight one narrow column of the same.
    ui::Box closeRow(ui::Ui& ui, std::string_view name, std::string_view note, float wide = 0.0f);
    // One of two choices that share a row, each under or beside its name.
    ui::Box halfRow(ui::Ui& ui, std::string_view name, std::string_view note);
    float closePitch() const; // the PC's page: from row to row, and a control's height in it
    static float closeHeight(float pitch);
    // A setting's number as a choice of a few, named as the setting; another one, the player's own, is said in the
    // note and stays until one is pressed.
    void number(ui::Ui& ui, std::string_view name, std::string_view title, std::string_view note,
                std::span<const uint32_t> values, std::span<const std::string_view> texts, uint32_t& setting);
    void changed(std::string_view name);
    // A slider's value in words at the right end of its row's control.
    void valueAt(ui::Ui& ui, const ui::Box& control, std::string_view text);

    ControlsPage* table_ = nullptr;
    data::ProgramSettings settings_;
    data::ProgramSettings defaults_;
    Tab tab_ = Tab::Picture;
    ui::Box panel_;
    bool phone_ = false;     // the rows closer
    bool large_ = false;     // larger letters (Ui::largeLetters): fewer words, more room for each
    bool smallChip_ = false; // SettingsFacts::smallChip: fewer rows
    bool over_ = false;      // the page over a flight is being built
    OverPage overPage_ = OverPage::Graphics;
    bool overPause_ = false;     // the pause's menu was the first page
    std::string_view overFocus_; // an element the keys come to at the next build
    bool edgesNow_ = true;       // OverFlight::edgesNow
    float overTall_ = 0.0f;      // the height of a row there, of the switches' and of all of them, by the build before
    float overSwitch_ = 0.0f;
    float overAll_ = 0.0f;
    float y_ = 0.0f;  // the next row's top
    size_t rows_ = 0; // the closer ones so far (on a phone without the switches)
    size_t switches_ = 0;
    size_t halves_ = 0; // the choices that share a row so far
    float foot_ = 0.0f; // what the page keeps under the controls' table
    std::array<char, data::kCallsignSize - 1> callsign_{};
    size_t callsignLength_ = 0;
    std::array<std::string_view, kMostNames> changed_{};
    size_t changedCount_ = 0;
    size_t takenCount_ = 0; // of them, given to the application and dropped at the next call, change or build
};

} // namespace reborn::menu
