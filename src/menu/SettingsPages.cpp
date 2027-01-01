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
// The limit's scale in pictures a second; its right end is no limit (a higher one of the player's own stands there).
constexpr uint32_t kLeastLimit = 30;
constexpr uint32_t kMostLimit = 240;

// What each page's button puts back; the game's folder never.
constexpr std::array<std::string_view, 3> kPictureNames{"renderer", "fullscreen", "field-of-view"};
constexpr std::array<std::string_view, 2> kClassicNames{"mirrors", "side-marks"};
constexpr std::array<std::string_view, 12> kGraphicsNames{
    "ground-distance", "object-distance", "detail",       "hill-relief",  "sea",         "smoke",
    "ground-shadows",  "antialiasing",    "render-scale", "night-lights", "detail-fade", "frame-limit"};
constexpr size_t kGraphicsRows = 10; // the two switches in one of them, the smoke and the shadows in another
constexpr std::array<std::string_view, 6> kSmallChipNames{"ground-distance", "object-distance", "detail",
                                                          "render-scale",    "night-lights",    "detail-fade"};
constexpr std::array<std::string_view, 2> kSoundNames{"sound", "sound-volume"};
constexpr std::array<std::string_view, 5> kControlsNames{"touch", "gamepad", "joystick", "joystick-invert",
                                                         "outside-mouse"};
constexpr std::array<std::string_view, 4> kGameNames{"callsign", "record", "sharing", "editor-map"};
constexpr std::array<std::string_view, 1> kGameAloneNames{"record"}; // without other players

// Over a flight: a row's height (its name above its control) and that of the two switches'. The least ones leave
// room for all of them in a window of 1280 x 720, and by fingers of 1280 x 800.
constexpr float kOverLeastRow = 62.0f;
constexpr float kOverLeastFingerRow = 71.0f;
constexpr float kOverMostRow = 84.0f;
constexpr float kOverName = 22.0f;
constexpr float kOverUnder = 7.0f; // under a control
constexpr float kOverGap = 18.0f;  // between two in one row
constexpr float kOverSwitch = 46.0f;
} // namespace

void SettingsPages::setSoundVolume(uint32_t percent)
{
    if (percent != settings_.soundVolume)
    {
        settings_.soundVolume = percent;
        changed("sound-volume");
    }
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
    dropTaken(); // given already
    takenCount_ = changedCount_;

    return {changed_.data(), changedCount_};
}

void SettingsPages::changed(std::string_view name)
{
    dropTaken();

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

void SettingsPages::valueAt(ui::Ui& ui, const Box& control, std::string_view text)
{
    ui.label(control.right(), over_ ? control.y + control.h / 2.0f + 5.0f : control.y + 32.0f, text, 15.0f,
             Weight::Strong, 1.0f, Align::Right);
}

Box SettingsPages::row(ui::Ui& ui, std::string_view name, std::string_view note, float wide)
{
    if (over_)
    {
        return closeRow(ui, name, note, wide);
    }

    if (large_)
    {
        // The name beside its control, the note under both.
        const float x = panel_.x + 16.0f;
        const float usual = panel_.w * 0.58f;
        const Box control{panel_.right() - 14.0f - (wide > 0.0f ? 120.0f : usual), y_, wide > 0.0f ? 120.0f : usual,
                          48.0f};

        ui.label(x, y_ + 31.0f, name, 17.0f, Weight::Strong, 1.0f, Align::Left, control.x - x - 12.0f);
        ui.label(x, y_ + 67.0f, note, 13.0f, Weight::Regular, 0.75f, Align::Left, panel_.w - 30.0f);
        ui.line(x, y_ + 81.0f, panel_.right() - 14.0f);
        y_ += 91.0f;

        return control;
    }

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

Box SettingsPages::closeRow(ui::Ui& ui, std::string_view name, std::string_view note, float wide)
{
    if (over_)
    {
        if (wide > 0.0f)
        {
            // The two switches share a row, each pressed by the whole of its half.
            const float half = (panel_.w - kOverGap) / 2.0f;
            const bool second = switches_++ % 2 == 1;
            const Box own{panel_.x + (second ? half + kOverGap : 0.0f), y_, half, ui::Ui::kFinger};
            const float text = own.w - 62.0f; // the switch is drawn at its box's right end

            ui.label(own.x, own.y + 19.0f, name, 16.0f, Weight::Strong, 1.0f, Align::Left, text);
            ui.label(own.x, own.y + 36.0f, note, 13.0f, Weight::Regular, 0.8f, Align::Left, text);
            y_ += second ? overSwitch_ : 0.0f;

            return own;
        }

        // The name and its note share the line above the control.
        const float base = y_ + 16.0f;
        const float named = ui.label(panel_.x, base, name, 16.0f, Weight::Strong, 1.0f, Align::Left, panel_.w);

        ui.label(panel_.right(), base, note, 13.0f, Weight::Regular, 0.8f, Align::Right, panel_.w - named - 12.0f);
        ++rows_;

        const float room = overTall_ - kOverName - kOverUnder;
        const Box control{panel_.x, y_ + kOverName, panel_.w, room < ui::Ui::kFinger ? room : ui::Ui::kFinger};

        y_ += overTall_;

        return control;
    }

    if (large_)
    {
        // Two columns of three: a control under its name, a switch beside it.
        constexpr float kGap = 24.0f;
        const float width = (panel_.w - 32.0f - kGap) / 2.0f;
        const float height = (panel_.h - 12.0f) / 3.0f;
        const float x = panel_.x + 16.0f + (width + kGap) * static_cast<float>(rows_ / 3);
        const float y = panel_.y + 6.0f + height * static_cast<float>(rows_ % 3);
        const bool isSwitch = wide > 0.0f;
        const float widest = isSwitch ? width - 70.0f : width; // the switch is drawn at its box's right end

        ++rows_;
        ui.label(x, y + 20.0f, name, 17.0f, Weight::Strong, 1.0f, Align::Left, widest);
        ui.label(x, y + 43.0f, note, 13.0f, Weight::Regular, 0.75f, Align::Left, widest);

        return isSwitch ? Box{x + width - 120.0f, y + 4.0f, 120.0f, 48.0f} : Box{x, y + 54.0f, width, 44.0f};
    }

    if (phone_ && !smallChip_)
    {
        // Two columns of five controls, each under its name with the note beside it; the last place but one is the two
        // switches', side by side, each at its half's right end, the last one the two choices' of halfRow.
        constexpr float kGap = 24.0f;
        constexpr float kBetween = 12.0f;
        const float width = (panel_.w - 32.0f - kGap) / 2.0f;
        const float height = (panel_.h - 12.0f) / 5.0f;
        const bool isSwitch = wide > 0.0f;
        const size_t place = isSwitch ? 8 : rows_++;
        const float own = isSwitch ? (width - kBetween) / 2.0f : width;
        const float x = panel_.x + 16.0f + (width + kGap) * static_cast<float>(place / 5) +
                        (isSwitch ? (own + kBetween) * static_cast<float>(switches_++) : 0.0f);
        const float y = panel_.y + 6.0f + height * static_cast<float>(place % 5);
        const float named = ui.label(x, y + 14.0f, name, 17.0f, Weight::Strong, 1.0f, Align::Left, own);

        if (isSwitch)
        {
            // Pressed by the whole of its half; the switch is drawn at its box's right end.
            ui.label(x, y + 44.0f, note, 13.0f, Weight::Regular, 0.75f, Align::Left, own - 60.0f);

            return {x, y + 18.0f, own, ui::Ui::kFinger};
        }

        ui.label(x + own, y + 14.0f, note, 13.0f, Weight::Regular, 0.75f, Align::Right, own - named - 8.0f);

        return {x, y + 18.0f, own, ui::Ui::kFinger};
    }

    if (phone_)
    {
        // Two columns of three controls, each under its name, and a switch beside its name below each.
        constexpr float kGap = 24.0f;
        constexpr float kSwitch = 48.0f;
        const float width = (panel_.w - 32.0f - kGap) / 2.0f;
        const float height = (panel_.h - 12.0f - kSwitch) / 3.0f;
        const bool isSwitch = wide > 0.0f;
        const size_t column = isSwitch ? switches_++ : rows_ / 3;
        const size_t line = isSwitch ? 3 : rows_++ % 3;
        const float x = panel_.x + 16.0f + (width + kGap) * static_cast<float>(column);
        const float y = panel_.y + 6.0f + height * static_cast<float>(line);
        const float widest = isSwitch ? width - 70.0f : width; // the switch is drawn at its box's right end

        ui.label(x, y + (isSwitch ? 20.0f : 15.0f), name, 17.0f, Weight::Strong, 1.0f, Align::Left, widest);
        ui.label(x, y + (isSwitch ? 38.0f : 31.0f), note, 13.0f, Weight::Regular, 0.75f, Align::Left, widest);

        return isSwitch ? Box{x + width - 120.0f, y, 120.0f, kSwitch} : Box{x, y + 37.0f, width, 46.0f};
    }

    // The two switches share a row.
    const float pitch = closePitch();
    const float high = closeHeight(pitch);
    const float half = (panel_.w - 54.0f - 40.0f) / 2.0f;
    const bool second = wide > 0.0f && switches_++ % 2 == 1;
    const float x = panel_.x + 28.0f + (second ? half + 40.0f : 0.0f);
    const float right = wide > 0.0f ? x + half : panel_.right() - 26.0f;
    const float usual = panel_.w * 0.48f < 470.0f ? panel_.w * 0.48f : 470.0f;
    const Box control{right - (wide > 0.0f ? wide : usual), y_, wide > 0.0f ? wide : usual, high};
    const float middle = y_ + high / 2.0f;

    ui.label(x, middle - 3.0f, name, 20.0f, Weight::Strong, 1.0f, Align::Left, control.x - x - 16.0f);
    ui.label(x, middle + 19.0f, note, 15.0f, Weight::Regular, 0.75f, Align::Left, control.x - x - 16.0f);

    if (wide > 0.0f && !second)
    {
        return control;
    }

    ui.line(panel_.x + 28.0f, y_ + (high + pitch) / 2.0f, panel_.right() - 26.0f);
    y_ += pitch;

    return control;
}

Box SettingsPages::halfRow(ui::Ui& ui, std::string_view name, std::string_view note)
{
    if (over_ && phone_) // whose rows scroll: each has its own
    {
        return closeRow(ui, name, note);
    }

    const bool second = halves_++ % 2 == 1;

    if (over_ || phone_)
    {
        // The name and its note above the control.
        const float width = over_ ? panel_.w : (panel_.w - 32.0f - 24.0f) / 2.0f;
        const float gap = over_ ? kOverGap : 12.0f;
        const float half = (width - gap) / 2.0f;
        const float left = (over_ ? panel_.x : panel_.right() - 16.0f - width) + (second ? half + gap : 0.0f);
        const float high = (panel_.h - 12.0f) / 5.0f;
        const float top = over_ ? y_ : panel_.y + 6.0f + high * 4.0f;
        const float base = top + (over_ ? 16.0f : 14.0f);
        const float named = ui.label(left, base, name, over_ ? 16.0f : 17.0f, Weight::Strong, 1.0f, Align::Left, half);

        ui.label(left + half, base, note, 13.0f, Weight::Regular, over_ ? 0.8f : 0.75f, Align::Right,
                 half - named - 4.0f);

        if (!over_)
        {
            return {left, top + 18.0f, half, ui::Ui::kFinger};
        }

        const float room = overTall_ - kOverName - kOverUnder;
        const Box control{left, y_ + kOverName, half, room < ui::Ui::kFinger ? room : ui::Ui::kFinger};

        rows_ += second ? 1 : 0;
        y_ += second ? overTall_ : 0.0f;

        return control;
    }

    // Beside its name, as high as the page's other rows.
    const float half = (panel_.w - 54.0f - 40.0f) / 2.0f;
    const float x = panel_.x + 28.0f + (second ? half + 40.0f : 0.0f);
    const float wide = half * 0.56f < 250.0f ? half * 0.56f : 250.0f;
    const float pitch = closePitch();
    const float high = closeHeight(pitch);
    const Box control{x + half - wide, y_, wide, high};
    const float middle = y_ + high / 2.0f;

    ui.label(x, middle - 3.0f, name, 20.0f, Weight::Strong, 1.0f, Align::Left, control.x - x - 12.0f);
    ui.label(x, middle + 19.0f, note, 15.0f, Weight::Regular, 0.75f, Align::Left, control.x - x - 12.0f);

    if (second)
    {
        ui.line(panel_.x + 28.0f, y_ + (high + pitch) / 2.0f, panel_.right() - 26.0f);
        y_ += pitch;
    }

    return control;
}

// As far from one another as the page is high.
float SettingsPages::closePitch() const
{
    constexpr float kLeast = ui::Ui::kFinger + 3.0f;
    const float room = (panel_.h - 40.0f) / static_cast<float>(kGraphicsRows);

    return room < kLeast ? kLeast : room > 77.0f ? 77.0f : room;
}

float SettingsPages::closeHeight(float pitch)
{
    return pitch < ui::Ui::kFinger + 6.0f ? ui::Ui::kFinger : pitch < 58.0f ? pitch - 6.0f : 52.0f;
}

void SettingsPages::number(ui::Ui& ui, std::string_view name, std::string_view title, std::string_view note,
                           std::span<const uint32_t> values, std::span<const std::string_view> texts, uint32_t& setting)
{
    size_t chosen = values.size();

    for (size_t i = 0; i < values.size(); ++i)
    {
        chosen = values[i] == setting ? i : chosen;
    }

    Words<48> own;

    if (chosen == values.size())
    {
        own.add(over_ ? "your own, " : "your own number, ").number(setting).add("\u00D7");
        own.add(over_ ? "" : ", in reborn.ini");
        note = own.text();
    }

    if (ui.choice(name, closeRow(ui, title, note), texts, chosen))
    {
        setting = values[chosen];
        changed(name);
    }
}

void SettingsPages::dropTaken()
{
    if (takenCount_ != 0)
    {
        changedCount_ = 0;
        takenCount_ = 0;
    }
}

void SettingsPages::openOverFlight(OverPage page)
{
    overPage_ = page;
    overPause_ = page == OverPage::Pause;
    overFocus_ = overPause_ ? "resume" : std::string_view();
    over_ = false; // the rows' heights are another page's
}

// The pause's menu, in the middle of the window.
SettingsPages::OverAnswer SettingsPages::pauseMenu(ui::Ui& ui, const OverFlight& flight)
{
    struct Entry
    {
        std::string_view name;
        std::string_view text;
        std::string_view key; // the keyboard's own way to it
        OverPage page;
    };

    constexpr std::array<Entry, 6> kEntries{{{"resume", "RESUME", "Esc", OverPage::Pause},
                                             {"pause-picture", "PICTURE", "", OverPage::Picture},
                                             {"pause-graphics", "GRAPHICS", "U", OverPage::Graphics},
                                             {"pause-sound", "SOUND", "", OverPage::Sound},
                                             {"pause-controls", "CONTROLS", "", OverPage::Controls},
                                             {"end-flight", "END FLIGHT", "Ctrl+Q", OverPage::Pause}}};

    if (!overFocus_.empty())
    {
        ui.focus(overFocus_);
        overFocus_ = {};
    }

    const float inside = phone_ ? 14.0f : 20.0f;
    const float high = phone_ ? 48.0f : 54.0f;
    const float between = phone_ ? 8.0f : 10.0f;
    const float head = phone_ ? 54.0f : 66.0f;
    const float wide = phone_ ? 320.0f : 360.0f;
    const float count = static_cast<float>(kEntries.size() - (table_ == nullptr ? 1 : 0));
    const float tall = head + count * high + (count - 1.0f) * between + inside;
    const Box page{(ui.width() - wide) / 2.0f, (ui.height() - tall) / 2.0f, wide, tall};

    ui.panel(page, 0.82f);

    const float left = page.x + inside;
    const float room = page.w - 2.0f * inside;
    const float base = page.y + (phone_ ? 34.0f : 41.0f);
    const float named = ui.label(left, base, flight.waits ? "PAUSED" : "MENU", phone_ ? 20.0f : 24.0f, Weight::Strong);

    ui.label(page.right() - inside, base,
             !flight.kept   ? "Not kept: see the log"
             : flight.waits ? "The flight waits"
                            : "The flight goes on",
             14.0f, Weight::Regular, 0.8f, Align::Right, room - named - 12.0f);

    OverAnswer answer = OverAnswer::Nothing;
    float y = page.y + head;

    for (const Entry& entry : kEntries)
    {
        if (entry.page == OverPage::Controls && table_ == nullptr)
        {
            continue;
        }

        const bool resume = entry.name == "resume";
        const bool end = entry.name == "end-flight";
        ButtonLook look;

        look.size = 18.0f;
        look.kind = resume ? ButtonKind::Go : end ? ButtonKind::Red : ButtonKind::Plain;

        const Box box{left, y, room, high};

        if (ui.button(entry.name, box, entry.text, look))
        {
            if (resume || end)
            {
                answer = resume ? OverAnswer::Close : OverAnswer::EndFlight;
            }
            else
            {
                overPage_ = entry.page;
                overFocus_ = entry.name; // where the way back comes to
            }
        }

        if (flight.keyboard && !entry.key.empty())
        {
            ui.label(box.right() - 14.0f, box.y + box.h / 2.0f + 5.0f, entry.key, 14.0f, Weight::Regular, 0.7f,
                     Align::Right);
        }

        y += high + between;
    }

    return ui.back() ? OverAnswer::Close : answer;
}

// The table of the controls over a flight: as in the menu, in a page as wide as it needs.
SettingsPages::OverAnswer SettingsPages::overControls(ui::Ui& ui, const SettingsFacts& facts, const OverFlight& flight)
{
    constexpr float kEdge = 16.0f;
    constexpr float kMost = 1080.0f;
    constexpr float kHead = 52.0f;

    phone_ = false;
    over_ = false; // its rows are the menu's
    tab_ = Tab::Controls;
    table_->setFlightAxes(flight.axes);

    const bool enabled = ui.enabled();

    ui.enable(enabled && !asks());

    const float room = ui.width() - 2.0f * kEdge;
    const Box page{kEdge, kEdge, room < kMost ? room : kMost, ui.height() - 2.0f * kEdge};

    ui.panel(page, 0.86f);
    panel_ = {page.x, page.y + kHead, page.w, page.h - kHead};
    foot_ = 86.0f;       // the defaults' button
    controls(ui, facts); // the keys come to it first

    ButtonLook look;

    look.size = 15.0f;

    if (ui.button("defaults", {page.x + 28.0f, page.bottom() - 74.0f, 260.0f, 52.0f}, "BACK TO THE DEFAULTS", look))
    {
        defaults(facts);
    }

    ui.label(page.right() - 26.0f, page.bottom() - 42.0f,
             table_->showsOptions() ? "Gamepad and joystick: from the next flight on" : "Holds at once", 15.0f,
             Weight::Regular, 0.75f, Align::Right);

    constexpr float kClose = 96.0f;

    look.size = 14.0f;

    OverAnswer answer = OverAnswer::Nothing;
    const Box close{page.right() - 26.0f - kClose, page.y + 12.0f, kClose, ui::Ui::kFinger};

    if (ui.button("close", close, overPause_ ? "BACK" : "CLOSE", look) || ui.back())
    {
        table_->close();

        if (overPause_)
        {
            overPage_ = OverPage::Pause;
        }
        else
        {
            answer = OverAnswer::Close;
        }
    }

    const float left = page.x + 28.0f;
    const float widest = close.x - left - 10.0f;

    ui.label(left, page.y + 31.0f, "CONTROLS", 20.0f, Weight::Strong, 1.0f, Align::Left, widest);
    ui.label(left, page.y + 50.0f,
             !flight.kept   ? "Not kept: see the log"
             : flight.waits ? "The flight waits"
                            : "The flight goes on",
             13.0f, Weight::Regular, 0.8f, Align::Left, widest);
    ui.enable(enabled);

    if (asks() && enabled)
    {
        table_->buildOpen(ui);
    }

    return answer;
}

SettingsPages::OverAnswer SettingsPages::buildOverFlight(ui::Ui& ui, const SettingsFacts& facts,
                                                         const OverFlight& flight, bool phone)
{
    phone_ = phone;
    large_ = false;
    smallChip_ = facts.smallChip;
    dropTaken();

    if (overPage_ == OverPage::Pause)
    {
        over_ = false;
        return pauseMenu(ui, flight);
    }

    if (overPage_ == OverPage::Controls)
    {
        if (table_ != nullptr)
        {
            return overControls(ui, facts, flight);
        }

        overPage_ = OverPage::Graphics;
    }

    tab_ = overPage_ == OverPage::Picture ? Tab::Picture : overPage_ == OverPage::Sound ? Tab::Sound : Tab::Graphics;

    OverAnswer answer = OverAnswer::Nothing;
    const bool modern = flight.renderer == data::RendererSetting::Modern || overPage_ != OverPage::Graphics;

    const float edge = phone_ ? 8.0f : 16.0f;
    const float inside = phone_ ? 12.0f : 16.0f;
    const Box page{edge, edge, phone_ ? 350.0f : 400.0f, ui.height() - 2.0f * edge};

    ui.panel(page, 0.72f);

    const float left = page.x + inside;
    const float right = page.right() - inside;
    const float head = page.y + (phone_ ? 6.0f : 12.0f);

    // In the head the defaults' button too: the page's height is the rows'. Under it what a classic picture has to say.
    constexpr float kButton = ui::Ui::kFinger;
    float top = head + kButton + (phone_ ? 6.0f : 12.0f);
    const float classic = top;

    top += modern ? 0.0f : 20.0f + kButton + 14.0f;

    const float bottom = page.bottom() - (phone_ ? 6.0f : 12.0f);

    // The rows first: the keys come to them first.
    const Box view{page.x + 4.0f, top, page.w - 8.0f, bottom - top};
    const float least = facts.touch ? kOverLeastFingerRow : kOverLeastRow;
    const float each = rows_ == 0 || !over_ ? least
                                            : (view.h - 1.0f - kOverSwitch * static_cast<float>((switches_ + 1) / 2)) /
                                                  static_cast<float>(rows_);

    overTall_ = each < least ? least : each > kOverMostRow ? kOverMostRow : each;

    // What a high window has left goes under the switches first.
    const float spare = (each - overTall_) * static_cast<float>(rows_);

    overSwitch_ = kOverSwitch + (spare < 0.0f ? 0.0f : spare > 16.0f ? 16.0f : spare);
    over_ = true;
    edgesNow_ = flight.edgesNow;
    y_ = ui.beginElements("graphics-rows", view, overAll_, 34.0f);

    const float from = y_;

    panel_ = {left, 0.0f, right - left, 0.0f};
    rows_ = 0;
    switches_ = 0;
    halves_ = 0;

    switch (tab_)
    {
    case Tab::Picture:
        picture(ui, facts);
        break;
    case Tab::Sound:
        sound(ui);
        break;
    default:
        graphics(ui, facts);
        break;
    }

    y_ += switches_ % 2 == 1 ? overSwitch_ : 0.0f; // a switch without another beside it
    ui.endScroll();
    overAll_ = y_ - from;

    if (!modern)
    {
        ui.label(left, classic + 14.0f, "These settings are the modern picture's", 14.0f, Weight::Strong, 1.0f,
                 Align::Left, right - left);

        ButtonLook look;

        look.size = 14.0f;
        look.kind = ButtonKind::Go;

        if (ui.button("show-modern", {left, classic + 24.0f, right - left, kButton}, "SHOW THE MODERN PICTURE", look))
        {
            answer = OverAnswer::ShowModern;
        }
    }

    ButtonLook look;

    look.size = 14.0f;

    const float close = phone_ ? 84.0f : 96.0f;
    constexpr float kDefaults = 104.0f;
    const Box back{right - close - 8.0f - kDefaults, head, kDefaults, kButton};

    if (ui.button("defaults", back, "DEFAULTS", look))
    {
        defaults(facts);
    }

    if (ui.button("close", {right - close, head, close, kButton}, overPause_ ? "BACK" : "CLOSE", look) || ui.back())
    {
        if (overPause_)
        {
            overPage_ = OverPage::Pause;
        }
        else
        {
            answer = OverAnswer::Close;
        }
    }

    const float widest = back.x - left - 10.0f;

    ui.label(left, head + 19.0f,
             tab_ == Tab::Picture ? "PICTURE"
             : tab_ == Tab::Sound ? "SOUND"
                                  : "GRAPHICS",
             phone_ ? 17.0f : 20.0f, Weight::Strong, 1.0f, Align::Left, widest);
    ui.label(left, head + 38.0f,
             !flight.kept   ? "Not kept: see the log"
             : flight.waits ? "The flight waits"
                            : "The flight goes on",
             13.0f, Weight::Regular, 0.8f, Align::Left, widest);

    return answer;
}

bool SettingsPages::build(ui::Ui& ui, const SettingsFacts& facts, std::string_view folder, bool phone)
{
    phone_ = phone;
    large_ = phone && ui.largeLetters();
    smallChip_ = facts.smallChip;
    over_ = false;
    dropTaken();

    const bool enabled = ui.enabled();

    ui.enable(enabled && !asks());

    const float top = phone_ ? 68.0f : 92.0f;
    const float edge = phone_ ? 12.0f : 24.0f;
    const Box tabs = phone_ ? Box{edge, top, large_ ? 150.0f : 130.0f, 52.0f} : Box{edge, top, 220.0f, 58.0f};
    constexpr std::array<std::string_view, 5> kTabs{"PICTURE", "GRAPHICS", "SOUND", "CONTROLS", "GAME"};
    constexpr std::array<std::string_view, 5> kTabNames{"tab-picture", "tab-graphics", "tab-sound", "tab-controls",
                                                        "tab-game"};
    const std::array<bool, 5> has{true, facts.modern || facts.smallChip, facts.sound, facts.controls, true};
    float down = 0.0f; // what the device has not has no tab and leaves no hole

    for (size_t i = 0; i < kTabs.size(); ++i)
    {
        if (!has[i])
        {
            continue;
        }

        ButtonLook look;

        look.size = phone_ ? 16.0f : 18.0f;
        look.align = Align::Left;
        look.kind = static_cast<size_t>(tab_) == i ? ButtonKind::On : ButtonKind::Plain;

        if (ui.button(kTabNames[i], {tabs.x, tabs.y + down, tabs.w, tabs.h}, kTabs[i], look))
        {
            tab_ = static_cast<Tab>(i);
        }

        down += tabs.h + (phone_ ? 8.0f : 12.0f);
    }

    const float left = tabs.right() + (phone_ ? 12.0f : 20.0f);

    panel_ = {left, top, ui.width() - left - edge, ui.height() - top - edge};
    ui.panel(panel_);
    y_ = panel_.y + (phone_ ? 10.0f : 20.0f);
    rows_ = 0;
    switches_ = 0;
    halves_ = 0;
    foot_ = 16.0f;

    bool choose = false;

    switch (tab_)
    {
    case Tab::Picture:
        facts.modern ? picture(ui, facts) : classicPicture(ui);
        break;
    case Tab::Graphics:
        graphics(ui, facts);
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

    // In the row of the page's name: the panel is the rows' alone.
    ButtonLook look;

    look.size = 15.0f;

    const float wide = large_ ? 130.0f : 220.0f;
    const Box button{panel_.right() - wide, phone_ ? 10.0f : 20.0f, wide, 48.0f};

    if (ui.button("defaults", button, large_ ? "DEFAULTS" : "BACK TO THE DEFAULTS", look))
    {
        defaults(facts);
    }

    // buildOverFlight: by the pause's menu on a keyboard and a gamepad, by the touch controls' own menu.
    const bool inFlight =
        !smallChip_ && (tab_ == Tab::Graphics || (tab_ == Tab::Controls && table_ != nullptr) ||
                        (!facts.touch && facts.modern && (tab_ == Tab::Picture || tab_ == Tab::Sound)));

    // Of the page GAME only these two wait for a flight; a device without other players has the recording alone there.
    const bool someWait = tab_ == Tab::Game && facts.network;

    ui.label(button.x - 14.0f, button.y + 29.0f,
             someWait
                 ? (phone_ ? "Recording, bug fixes: next flight" : "Recording and bug fixes: from the next flight on")
             : !inFlight    ? "Holds from the next flight on"
             : !facts.touch ? "Holds from the next flight on; in flight: Esc"
             : phone_       ? "In flight too: its menu, GRAPHICS"
                            : "Holds from the next flight on; in flight: its menu, GRAPHICS",
             phone_ ? 14.0f : 15.0f, Weight::Regular, 0.75f, Align::Right);
    ui.enable(enabled);

    if (asks() && enabled)
    {
        table_->buildOpen(ui);
    }

    return choose;
}

void SettingsPages::defaults(const SettingsFacts& facts)
{
    const data::ProgramSettings& usual = defaults_;

    // What the page does not show here stays as it is: a tablet's window is always the whole display.
    const auto shows = [&](std::string_view name)
    {
        return name == "fullscreen"                              ? facts.fullscreen
               : name == "touch"                                 ? facts.touch
               : name == "joystick" || name == "joystick-invert" ? facts.joystick
               : name == "editor-map"                            ? facts.editor && !phone_
                                                                 : true;
    };

    std::span<const std::string_view> names;

    switch (tab_)
    {
    case Tab::Picture:
        if (!facts.modern)
        {
            settings_.mirrors = usual.mirrors;
            settings_.sideMarks = usual.sideMarks;
            names = kClassicNames;

            break;
        }

        settings_.renderer = usual.renderer;
        settings_.fullscreen = shows("fullscreen") ? usual.fullscreen : settings_.fullscreen;
        settings_.fieldOfView = usual.fieldOfView;
        names = kPictureNames;
        break;

    case Tab::Graphics:
        settings_.groundDistance = usual.groundDistance;
        settings_.objectDistance = usual.objectDistance;
        settings_.detail = usual.detail;
        settings_.nightLights = usual.nightLights;
        settings_.detailFade = usual.detailFade;
        settings_.renderScale = usual.renderScale;

        if (facts.smallChip)
        {
            names = kSmallChipNames;
            break;
        }

        settings_.antialiasing = usual.antialiasing;
        settings_.frameLimit = usual.frameLimit;
        settings_.hillRelief = usual.hillRelief;
        settings_.sea = usual.sea;
        settings_.smoke = usual.smoke;
        settings_.groundShadows = usual.groundShadows;
        names = kGraphicsNames;
        break;

    case Tab::Sound:
        settings_.sound = usual.sound;
        settings_.soundVolume = usual.soundVolume;
        names = kSoundNames;
        break;

    case Tab::Controls:
        settings_.touch = shows("touch") ? usual.touch : settings_.touch;
        settings_.gamepad = usual.gamepad;

        if (shows("joystick"))
        {
            settings_.joystick = usual.joystick;
            settings_.joystickInvert = usual.joystickInvert;
        }

        settings_.outsideMouse = usual.outsideMouse;
        names = kControlsNames;

        if (table_ != nullptr)
        {
            table_->defaults();
        }

        break;

    case Tab::Game:
        settings_.record = usual.record;

        if (facts.corrections)
        {
            settings_.corrections = usual.corrections;
            changed("corrections");
        }

        if (!facts.network)
        {
            names = kGameAloneNames;
            break;
        }

        settings_.callsign = usual.callsign;
        settings_.sharing = usual.sharing;
        settings_.mapPerspective = shows("editor-map") ? usual.mapPerspective : settings_.mapPerspective;
        callsignLength_ = 0;
        names = kGameNames;
        break;
    }

    for (const std::string_view name : names)
    {
        if (shows(name))
        {
            changed(name);
        }
    }
}

void SettingsPages::picture(ui::Ui& ui, const SettingsFacts& facts)
{
    constexpr std::array<std::string_view, 3> kRenderers{"MODERN", "CLASSIC", "CLASSIC SMOOTH"};
    size_t chosen = static_cast<size_t>(settings_.renderer);

    if (ui.choice("renderer",
                  row(ui, "Picture",
                      facts.touch ? "how the world is drawn"
                      : over_     ? "F12: the next one"
                                  : "F12 changes it in flight too"),
                  kRenderers, chosen, 14.0f))
    {
        settings_.renderer = static_cast<data::RendererSetting>(chosen);
        changed("renderer");
    }

    const auto fullscreen = [&]()
    {
        const std::string_view note = over_ ? "Alt+Enter" : "at once; also Alt+Enter";

        if (facts.fullscreen && ui.toggle("fullscreen", row(ui, "Full screen", note, 160.0f), settings_.fullscreen))
        {
            changed("fullscreen");
        }
    };

    if (!over_) // where the switches come last
    {
        fullscreen();
    }

    // Its scale in degrees; at the original's place it is the setting's `original`.
    using Settings = data::ProgramSettings;
    constexpr float kRange = static_cast<float>(Settings::kMaxFieldOfView - Settings::kMinFieldOfView);
    const Box view =
        row(ui, "Field of view", over_ ? "of the modern picture" : "how much of the world fits in the window");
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

    valueAt(ui, view, words.text());

    if (over_)
    {
        fullscreen();
    }
}

void SettingsPages::classicPicture(ui::Ui& ui)
{
    constexpr std::array<std::string_view, 3> kMirrors{"OFF", "AS IN THE GAME", "ON"};
    size_t chosen = static_cast<size_t>(settings_.mirrors);

    if (ui.choice("mirrors", row(ui, "Rear-view mirrors", "on the cockpit's frame"), kMirrors, chosen, 13.0f))
    {
        settings_.mirrors = static_cast<data::MirrorsSetting>(chosen);
        changed("mirrors");
    }

    constexpr std::array<std::string_view, 2> kMarks{"FLAGS", "COLOURS"};

    chosen = static_cast<size_t>(settings_.sideMarks);

    if (ui.choice("side-marks", row(ui, "Sides' markings", "on aircraft and units"), kMarks, chosen, 13.0f))
    {
        settings_.sideMarks = static_cast<data::SideMarksSetting>(chosen);
        changed("side-marks");
    }
}

void SettingsPages::graphics(ui::Ui& ui, const SettingsFacts& facts)
{
    // Times the original's. What each costs: performance.md.
    constexpr std::array<uint32_t, 4> kGround{1, 4, 16, 64};
    constexpr std::array<std::string_view, 4> kGroundTexts{"1\u00D7", "4\u00D7", "16\u00D7", "64\u00D7"};
    const bool brief = large_ || over_ || (phone_ && !facts.smallChip);
    const auto either = [brief](std::string_view note, std::string_view shorter) { return brief ? shorter : note; };

    // The switches stand two in a row.
    const auto half = [&](std::string_view note, std::string_view shorter)
    { return facts.smallChip ? either(note, shorter) : shorter; };

    number(ui, "ground-distance", "Reach of the ground",
           either("how far it is seen; costs nearly nothing", "how far it is seen"), kGround, kGroundTexts,
           settings_.groundDistance);

    constexpr std::array<uint32_t, 5> kTimes{1, 2, 4, 8, 16};
    constexpr std::array<std::string_view, 5> kTimesTexts{"1\u00D7", "2\u00D7", "4\u00D7", "8\u00D7", "16\u00D7"};

    number(ui, "object-distance", "Reach of the objects",
           either("houses, trees, units; farther: slower", "farther: slower"), kTimes, kTimesTexts,
           settings_.objectDistance);
    number(ui, "detail", "Detail of the models", either("finer shapes; slower with a far reach", "finer: slower"),
           kTimes, kTimesTexts, settings_.detail);

    if (!facts.smallChip) // which keeps the hills, the sea, the smoke and the shadows as they are
    {
        constexpr std::array<std::string_view, 4> kReliefs{"OFF", "SMOOTH", "FINE", "STRONG"};
        size_t chosen = static_cast<size_t>(settings_.hillRelief);

        if (ui.choice(
                "hill-relief",
                closeRow(ui, "Relief of the hills", either("their light; gullies and ridges: slower", "fine: slower")),
                kReliefs, chosen, 13.0f))
        {
            settings_.hillRelief = static_cast<data::HillReliefSetting>(chosen);
            changed("hill-relief");
        }

        constexpr std::array<std::string_view, 4> kSeas{"OFF", "SOFT", "WAVES", "STRONG"};

        chosen = static_cast<size_t>(settings_.sea);

        if (ui.choice("sea",
                      closeRow(ui, "The sea", either("the sky and the sun in it; waves: slower", "waves: slower")),
                      kSeas, chosen, 13.0f))
        {
            settings_.sea = static_cast<data::SeaSetting>(chosen);
            changed("sea");
        }

        constexpr std::array<std::string_view, 3> kThree{"OFF", "SOFT", "STRONG"};
        const float letters = phone_ && !over_ ? 11.0f : 13.0f;

        chosen = static_cast<size_t>(settings_.smoke);

        if (ui.choice("smoke", halfRow(ui, "Smoke, clouds", either("explosions, flames", "")), kThree, chosen, letters))
        {
            settings_.smoke = static_cast<data::SmokeSetting>(chosen);
            changed("smoke");
        }

        chosen = static_cast<size_t>(settings_.groundShadows);

        if (ui.choice("ground-shadows", halfRow(ui, "Shadows", either("lying on the ground", "on the ground")), kThree,
                      chosen, letters))
        {
            settings_.groundShadows = static_cast<data::GroundShadowsSetting>(chosen);
            changed("ground-shadows");
        }
    }

    constexpr std::array<uint32_t, 5> kSamples{0, 2, 4, 8, 16};
    constexpr std::array<std::string_view, 5> kEdges{"OFF", "2\u00D7", "4\u00D7", "8\u00D7", "16\u00D7"};

    if (!facts.smallChip)
    {
        const std::string_view more = edgesNow_ || !over_ ? "more: slower" : "from the next flight on";

        number(ui, "antialiasing", "Smooth edges", either("no jagged lines; more: slower", more), kSamples, kEdges,
               settings_.antialiasing);
    }

    constexpr float kLeastScale = static_cast<float>(data::ProgramSettings::kLeastRenderScale);
    const Box scale =
        closeRow(ui, "World's sharpness", either("less: faster; the cockpit stays sharp", "less: faster"));
    float share = (static_cast<float>(settings_.renderScale) - kLeastScale) / (100.0f - kLeastScale);

    if (ui.slider("render-scale", {scale.x + 14.0f, scale.y, scale.w - 130.0f, scale.h}, share, 5.0f / 75.0f))
    {
        settings_.renderScale = static_cast<uint32_t>(kLeastScale + share * (100.0f - kLeastScale) + 0.5f);
        changed("render-scale");
    }

    Words<8> percent;

    percent.number(settings_.renderScale).add(" %");
    valueAt(ui, scale, percent.text());

    if (ui.toggle(
            "night-lights",
            closeRow(ui, "Night lights", half("small round lamps, and stars; cost little", "lamps, stars"), 160.0f),
            settings_.nightLights))
    {
        changed("night-lights");
    }

    if (ui.toggle("detail-fade",
                  closeRow(ui, "Soft detail", half("what comes nearer appears softly", "appears softly"), 160.0f),
                  settings_.detailFade))
    {
        changed("detail-fade");
    }

    if (facts.smallChip)
    {
        return;
    }

    // The right end is one step past the highest limit: none.
    constexpr float kRange = static_cast<float>(kMostLimit + 1 - kLeastLimit);
    const Box limit =
        closeRow(ui, "Pictures a second", either("fewer: less heat, a longer battery", "fewer: less heat"));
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

    valueAt(ui, limit, words.text());
}

void SettingsPages::sound(ui::Ui& ui)
{
    constexpr std::array<std::string_view, 3> kStyles{"OFF", "ORIGINAL", "MODERN"};
    size_t chosen = static_cast<size_t>(settings_.sound);

    if (ui.choice("sound",
                  row(ui, "Sound", over_ ? "as it was or clearer" : "the game's own sounds, as they were or clearer"),
                  kStyles, chosen, 14.0f))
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
    valueAt(ui, volume, words.text());
}

void SettingsPages::controls(ui::Ui& ui, const SettingsFacts& facts)
{
    if (table_ != nullptr)
    {
        table_->setPadLayout(settings_.gamepad == data::GamepadSetting::On);
        table_->setDevicesOff(settings_.joystick == data::JoystickSetting::Off);

        Box rest;
        const Box box{panel_.x + 28.0f, panel_.y + 16.0f, panel_.w - 54.0f, panel_.h - 16.0f - foot_};

        if (table_->build(ui, box, rest) != ControlsPage::kOptions)
        {
            return;
        }

        y_ = rest.y + 8.0f;
    }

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
    }

    if (facts.joystick && table_ == nullptr) // the table tunes each axis
    {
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

    if (facts.network)
    {
        const std::string_view typed{callsign_.data(), callsignLength_};
        const bool good = typed.empty() || data::isCallsign(typed);
        const Box name =
            row(ui, "Callsign",
                good ? "your name for other players" : "Plain letters only: no diacritics, no space at an end");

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
    }

    if (ui.toggle("record", row(ui, "Record each flight", "to watch it again in RECORDINGS", 160.0f), settings_.record))
    {
        changed("record");
    }

    if (facts.network &&
        ui.toggle("sharing", row(ui, "Take shared missions", "others at home may send you one; you are asked", 160.0f),
                  settings_.sharing))
    {
        changed("sharing");
    }

    if (facts.corrections &&
        ui.toggle("corrections",
                  row(ui, "Fix the original's bugs",
                      smallChip_ ? "in aiming, missiles, AI and air defence" // (its letters are larger)
                                 : "in aiming, missiles, AI and air defence; off: as the original has them",
                      160.0f),
                  settings_.corrections))
    {
        changed("corrections");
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
