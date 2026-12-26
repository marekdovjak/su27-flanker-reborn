// The settings' pages of the start menu (.claude/docs/menu.md "The settings"): the picture, its drawing, the sound, the
// controls, the game. They change a copy of the settings and name what changed; the application writes it. Portable.
#pragma once

#include "data/ProgramSettings.h"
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
};

// The three levels of the detail; High is the default.
struct DetailLevel
{
    uint32_t groundDistance;
    uint32_t objectDistance;
    uint32_t detail;
};
inline constexpr std::array<DetailLevel, 3> kDetailLevels{{{4, 2, 2}, {16, 4, 4}, {64, 8, 8}}};
// The level of the settings' three numbers; kDetailLevels.size(): others, the player's own.
size_t detailLevelOf(const data::ProgramSettings& settings);

class SettingsPages
{
public:
    static constexpr size_t kMostNames = 16;

    // The settings as the file has them.
    void setSettings(const data::ProgramSettings& settings);
    const data::ProgramSettings& settings() const
    {
        return settings_;
    }
    // The settings changed since the last call, by their names in the file; good until the next build.
    std::span<const std::string_view> takeChanged();

    // The tabs and the page of the one chosen under the row of the page's name; whether the game's folder is to be
    // chosen. `folder`: the one in use.
    bool build(ui::Ui& ui, const SettingsFacts& facts, std::string_view folder, bool phone = false);

private:
    enum class Tab : uint8_t
    {
        Picture,
        Drawing,
        Sound,
        Controls,
        Game,
    };

    void picture(ui::Ui& ui, const SettingsFacts& facts);
    void drawing(ui::Ui& ui);
    void sound(ui::Ui& ui);
    void controls(ui::Ui& ui, const SettingsFacts& facts);
    bool game(ui::Ui& ui, const SettingsFacts& facts, std::string_view folder);
    void defaults();
    // A row's name and what it is; the place of its control, `wide` at its right end.
    ui::Box row(ui::Ui& ui, std::string_view name, std::string_view note, float wide = 0.0f);
    void changed(std::string_view name);

    data::ProgramSettings settings_;
    Tab tab_ = Tab::Picture;
    ui::Box panel_;
    bool phone_ = false; // the rows closer
    float y_ = 0.0f;     // the next row's top
    std::array<char, data::kCallsignSize - 1> callsign_{};
    size_t callsignLength_ = 0;
    std::array<std::string_view, kMostNames> changed_{};
    size_t changedCount_ = 0;
    size_t takenCount_ = 0; // of them, given to the application and dropped at the next change
};

} // namespace reborn::menu
