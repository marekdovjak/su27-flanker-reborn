#include "menu/Menu.h"

namespace reborn::menu
{

using ui::Align;
using ui::Box;
using ui::ButtonKind;
using ui::ButtonLook;
using ui::Colour;
using ui::colour;
using ui::Weight;

namespace
{
constexpr float kEdge = 24.0f; // the panels' distance from the window's edges
constexpr float kGap = 16.0f;
constexpr float kHeadHigh = 48.0f; // the row above the panels
constexpr float kPanelTop = 84.0f;
constexpr float kStartLeft = 70.0f; // the first page's buttons
constexpr float kPhoneLeft = 20.0f;

constexpr float phoneWide(bool pocket)
{
    return pocket ? 460.0f : 400.0f; // larger letters
}

constexpr std::string_view kDot = "  \u00B7  ";

// "Su-27 × 2": the aircraft of the player's flight, always this one.
template <size_t Size>
void addFlight(Words<Size>& words, const data::MissionSummary& summary)
{
    if (summary.playerAircraft == 0)
    {
        words.add("\u2013");
        return;
    }

    words.add("Su-27 \u00D7 ").number(summary.playerAircraft);
}

float startWide(bool touch)
{
    return touch ? 440.0f : 400.0f;
}

std::string_view windWords(uint16_t speed)
{
    return speed == 0 ? "no wind" : speed < 5 ? "light wind" : speed < 10 ? "moderate wind" : "strong wind";
}

// A list's title of an entry: a recording is told from the others of its mission by its file.
std::string_view fileName(const MissionEntry& entry)
{
    const std::string_view path = entry.path();
    const size_t slash = path.rfind('/');

    return slash == std::string_view::npos ? path : path.substr(slash + 1);
}
} // namespace

bool isNetworkAddress(std::string_view text)
{
    int32_t parts = 0;
    size_t at = 0;

    const auto number = [&](int32_t most) -> bool
    {
        int32_t value = 0;
        size_t digits = 0;

        while (at < text.size() && text[at] >= '0' && text[at] <= '9' && digits < 6)
        {
            value = value * 10 + (text[at] - '0');
            ++at;
            ++digits;
        }

        return digits != 0 && value <= most;
    };

    for (; parts < 4; ++parts)
    {
        if (parts != 0 && (at >= text.size() || text[at++] != '.'))
        {
            return false;
        }

        if (!number(255))
        {
            return false;
        }
    }

    if (at == text.size())
    {
        return true;
    }

    return text[at++] == ':' && number(65535) && at == text.size();
}

Words<8> timeOfDay(uint32_t minute)
{
    Words<8> words;

    words.number(minute / 60, 2).add(":").number(minute % 60, 2);

    return words;
}

Words<24> duration(uint32_t seconds)
{
    Words<24> words;

    if (seconds >= 3600)
    {
        words.number(seconds / 3600).add(" h ").number(seconds / 60 % 60, 2).add(" min");
    }
    else
    {
        if (seconds >= 60)
        {
            words.number(seconds / 60).add(" min ");
        }

        words.number(seconds % 60, seconds >= 60 ? 2 : 1).add(" s");
    }

    return words;
}

Menu::Menu(MissionList& list, const MenuFacts& facts) : list_(list), facts_(facts)
{
    recordings_.kind = data::MissionFileKind::Track;
    hosted_.hosts = true;
}

void Menu::open(MenuPage page)
{
    fromEditor_ = false;
    played_ = false;
    editorLeft_ = false;
    toEditor_ = false;
    page_ = page;
    entered_ = true;
    stale_ = true;

    if (page == MenuPage::Missions || page == MenuPage::Recordings || page == MenuPage::Host)
    {
        listOf(page).show = true;
        listOf(page).alone = false;
    }
}

void Menu::leaveEditor(MenuPage page)
{
    open(page);
    editorLeft_ = true;
}

void Menu::openEncyclopedia(size_t kind)
{
    open(MenuPage::Encyclopedia);
    encyclopedia_.open(kind);
    toEditor_ = true;
}

void Menu::keepChosen()
{
    for (ListPage* page : {&missions_, &recordings_, &hosted_})
    {
        page->path.clear();

        if (page->entry < list_.size())
        {
            const MissionEntry& entry = list_.entry(page->entry);

            page->place = entry.place;
            page->path.add(entry.path());
        }

        page->entry = kNone;
    }

    last_ = kNone;
    recording_ = kNone;
    briefingEntry_ = kNone;
}

void Menu::findChosen()
{
    for (ListPage* page : {&missions_, &recordings_, &hosted_})
    {
        if (!page->path.empty())
        {
            page->entry = list_.find(page->place, page->path.text()).value_or(kNone);
        }

        page->show = true;
    }

    stale_ = true;
}

void Menu::choose(size_t entry)
{
    if (entry >= list_.size())
    {
        return;
    }

    const bool track = list_.entry(entry).summary.kind == data::MissionFileKind::Track;
    ListPage& page = track ? recordings_ : missions_;

    page.entry = entry;
    page.show = true;
}

size_t Menu::chosen() const
{
    return page_ == MenuPage::Start        ? last_
           : page_ == MenuPage::Recordings ? recordings_.entry
           : page_ == MenuPage::Host       ? hosted_.entry
                                           : missions_.entry;
}

void Menu::setLast(size_t entry, std::string_view gone)
{
    last_ = entry;
    gone_.clear();
    gone_.add(gone);
}

std::optional<size_t> Menu::wantedBriefing() const
{
    const size_t entry =
        page_ == MenuPage::Missions || page_ == MenuPage::Recordings || page_ == MenuPage::Host ? chosen() : kNone;

    if (entry >= list_.size() || entry == briefingEntry_ || !list_.entry(entry).read)
    {
        return std::nullopt;
    }

    return entry;
}

void Menu::setBriefing(size_t entry, std::string_view text)
{
    briefingEntry_ = entry;
    briefingLength_ = text.size() < briefing_.size() ? text.size() : briefing_.size();

    for (size_t i = 0; i < briefingLength_; ++i)
    {
        briefing_[i] = text[i];
    }
}

void Menu::tell(std::string_view title, std::string_view text)
{
    tellTitle_.clear();
    tellTitle_.add(title);
    tellText_.clear();
    tellText_.add(text.substr(0, 1024));
    telling_ = true;
    asked_ = true;
    waiting_ = false;
    deleting_ = kNone;
}

void Menu::wait(std::string_view title, std::string_view text)
{
    tell(title, text);
    waiting_ = true;
}

void Menu::waited()
{
    telling_ = telling_ && !waiting_;
    waiting_ = false;
}

void Menu::askToDelete(size_t entry)
{
    Words<1024> text;

    text.add(list_.entry(entry).title()).add("\n").add(list_.entry(entry).path()).add("\n\nIt cannot be undone.");

    const bool track = list_.entry(entry).summary.kind == data::MissionFileKind::Track;

    tell(track ? "Delete this recording?" : "Delete this mission?", text.text());
    deleting_ = entry;
}

void Menu::chooseBeside(ListPage& page, size_t entry) const
{
    const std::span<const uint16_t> shown = list_.shown();

    for (size_t i = 0; i < shown.size(); ++i)
    {
        if (shown[i] == entry)
        {
            page.entry = i + 1 < shown.size() ? shown[i + 1] : i > 0 ? shown[i - 1] : kNone;
            return;
        }
    }
}

std::string_view Menu::tellsApart(const MissionEntry& entry) const
{
    std::string_view by;

    for (const uint16_t index : list_.shown())
    {
        const MissionEntry& other = list_.entry(index);

        if (&other != &entry && other.title() == entry.title())
        {
            if (fileName(other) == fileName(entry))
            {
                return entry.path();
            }

            by = fileName(entry);
        }
    }

    return by;
}

void Menu::setArea(ui::Ui& ui, const ui::Area& area)
{
    const float scale = area.scale > 0.0f ? area.scale : 1.0f;

    phone_ = facts_.touch && (area.height - area.top - area.bottom) / scale < kPhoneHigh;
    ui.setArea(area, phone_ ? kPhone : kLeast, kUsual);
    ui.setLargeLetters(phone_ && facts_.pocket);
}

float Menu::edge() const
{
    return phone_ ? 12.0f : kEdge;
}

float Menu::headTop() const
{
    return phone_ ? 10.0f : 20.0f;
}

float Menu::panelTop() const
{
    return phone_ ? 68.0f : kPanelTop;
}

ui::Box Menu::room(const ui::Ui& ui) const
{
    const float left =
        phone_ ? kPhoneLeft + phoneWide(facts_.pocket) + kEdge : kStartLeft + startWide(facts_.touch) + kEdge;

    return {left, 0.0f, ui.width() - left, ui.height()};
}

// A calm sky, far hills and the ground over the whole window; nothing is loaded for it. The live scene drawn before is
// seen through it by its share.
void Menu::background(ui::Ui& ui, float dimmed) const
{
    ui::Canvas& canvas = ui.canvas();
    const Box all = ui.window();
    const float calm = 1.0f - live_;

    if (live_ > 0.0f)
    {
        // The words stay readable on any sky: darker behind the buttons on the first page, everywhere on the others.
        const float to = room(ui).x + 60.0f;

        if (dimmed <= 0.0f)
        {
            // In parts, so that it begins and ends slowly: a straight slope's end is seen as a line.
            struct Part
            {
                float at, dark;
            };

            constexpr std::array<Part, 6> kParts{
                {{0.0f, 0.64f}, {0.3f, 0.54f}, {0.5f, 0.35f}, {0.7f, 0.15f}, {0.85f, 0.04f}, {1.0f, 0.0f}}};
            const float wide = to - all.x;

            for (size_t i = 0; i + 1 < kParts.size(); ++i)
            {
                const Part& a = kParts[i];
                const Part& b = kParts[i + 1];

                canvas.gradientAcross({all.x + wide * a.at, all.y, wide * (b.at - a.at), all.h},
                                      ui::kInk.with(a.dark * live_), ui::kInk.with(b.dark * live_));
            }
        }
    }

    if (calm <= 0.0f)
    {
        if (dimmed > 0.0f)
        {
            canvas.box(all, ui::kInk.with(dimmed));
        }

        return;
    }

    // The land's outline is about the live scene's, which fades in over it: the same horizon, and hills as high at the
    // same distance from the middle of the aircraft's room, both in shares of the window's height.
    const float horizon = all.y + all.h * 0.539f;

    canvas.gradient(all, colour(0x2F5F8F).with(calm), colour(0xB9D0DA).with(calm));

    struct Peak
    {
        float x;
        float high;
    };

    constexpr std::array<Peak, 25> kHills{
        {{-1.42f, 0.02f},  {-1.3f, 0.024f},  {-1.12f, 0.02f},  {-0.95f, 0.023f}, {-0.8f, 0.019f},
         {-0.62f, 0.027f}, {-0.45f, 0.026f}, {-0.28f, 0.021f}, {-0.1f, 0.024f},  {0.08f, 0.035f},
         {0.22f, 0.05f},   {0.33f, 0.063f},  {0.435f, 0.078f}, {0.52f, 0.06f},   {0.61f, 0.044f},
         {0.71f, 0.027f},  {0.79f, 0.034f},  {0.86f, 0.055f},  {0.93f, 0.053f},  {1.02f, 0.063f},
         {1.12f, 0.042f},  {1.23f, 0.05f},   {1.29f, 0.034f},  {1.36f, 0.018f},  {1.42f, 0.018f}}};
    const Box right = room(ui);
    const float middle = right.x + right.w / 2.0f;

    const auto hill = [&](float x0, float high0, float x1, float high1)
    {
        if (x1 > all.x && x0 < all.right())
        {
            canvas.slope(x0, horizon - all.h * high0, x1, horizon - all.h * high1, horizon + 1.0f,
                         colour(0x55706B).with(calm));
        }
    };

    // As high as at its ends on to the edges of a very wide window.
    const float first = middle + all.h * kHills.front().x;
    const float last = middle + all.h * kHills.back().x;

    hill(all.x, kHills.front().high, first, kHills.front().high);

    for (size_t i = 0; i + 1 < kHills.size(); ++i)
    {
        hill(middle + all.h * kHills[i].x, kHills[i].high, middle + all.h * kHills[i + 1].x, kHills[i + 1].high);
    }

    hill(last, kHills.back().high, all.right(), kHills.back().high);
    canvas.gradient({all.x, horizon, all.w, all.bottom() - horizon}, colour(0x6F8459).with(calm),
                    colour(0x3D4F36).with(calm));

    if (dimmed > 0.0f)
    {
        canvas.box(all, ui::kInk.with(dimmed));
    }
}

MenuAction Menu::build(ui::Ui& ui)
{
    MenuAction action;

    if (page_ == MenuPage::Encyclopedia)
    {
        // Nothing behind a model but light: no land, no scene.
        ui.canvas().gradient(ui.window(), colour(0x5A7282), colour(0x25333A));
    }
    else
    {
        background(ui, page_ == MenuPage::Start ? 0.0f : 0.45f + 0.23f * live_);
    }

    const bool asks = question_.isOpen() && !telling_;

    ui.enable(!telling_ && !asks);

    switch (page_)
    {
    case MenuPage::Start:
        action = startPage(ui);
        break;
    case MenuPage::Missions:
    case MenuPage::Recordings:
    case MenuPage::Host:
        action = listPage(ui, listOf(page_));
        break;
    case MenuPage::Network:
        action = networkPage(ui);
        break;
    case MenuPage::Settings:
        action = settingsPage(ui);
        break;
    case MenuPage::After:
        action = afterPage(ui);
        break;
    case MenuPage::Debriefing:
        action = debriefingPage(ui);
        break;
    case MenuPage::Encyclopedia:
        action = encyclopediaPage(ui);
        break;
    case MenuPage::Share:
        action = sharePage(ui);
        break;
    }

    ui.enable(true);

    if (telling_)
    {
        action = message(ui);
    }
    else if (asks)
    {
        action = shareQuestion(ui);
    }

    return action;
}

MenuAction Menu::startPage(ui::Ui& ui)
{
    MenuAction action;

    if (entered_)
    {
        ui.focus(editorLeft_ ? "editor" : "continue");
        editorLeft_ = false;
        entered_ = false;
    }

    const float x = phone_ ? kPhoneLeft : kStartLeft;
    const float wide = phone_ ? phoneWide(facts_.pocket) : startWide(facts_.touch);
    const float usual = facts_.touch ? 62.0f : 54.0f;
    const float first = phone_ ? 84.0f : facts_.touch ? 104.0f : 92.0f;
    float y = phone_ ? 84.0f : facts_.touch ? 170.0f : 150.0f;

    if (phone_)
    {
        const float end = x + ui.label(x, 56.0f, "SU-27 FLANKER", 34.0f, Weight::Bold);

        ui.label(end + 12.0f, 56.0f, "REBORN", 18.0f, Weight::Strong, 0.85f);
    }
    else
    {
        ui.label(x, y - 62.0f, "SU-27 FLANKER", 40.0f, Weight::Bold);
        ui.label(x, y - 30.0f, "REBORN", 22.0f, Weight::Strong, 0.85f);
    }

    // Straight into the aircraft: the mission flown last, or the first one.
    const bool again = last_ < list_.size();
    const size_t fly = again ? last_ : list_.find(MissionPlace::Game, kFirstMission).value_or(kNone);
    ButtonLook look;

    look.align = Align::Left;
    look.size = 28.0f;
    look.kind = fly == kNone ? ButtonKind::Dim : ButtonKind::Go;

    Words<data::MissionSummary::kMaxTitle + 64> about;

    if (fly != kNone)
    {
        const MissionEntry& entry = list_.entry(fly);

        about.add(entry.title());

        if (entry.read && entry.summary.sound())
        {
            about.add(kDot).add(timeOfDay(entry.summary.minuteOfDay()).text()).add(kDot);
            addFlight(about, entry.summary);
        }
    }

    look.sub = about.text();

    if (ui.button("continue", {x, y, wide, first}, again || fly == kNone ? "CONTINUE" : "FIRST FLIGHT", look))
    {
        action = {MenuAction::What::Fly, fly};
    }

    y += first + 14.0f;

    look = {};
    look.align = Align::Left;
    look.size = phone_ && !facts_.pocket ? 17.0f : 20.0f;

    // As high as the window has room for all of them, over the line at its foot.
    const float entries =
        4.0f + (facts_.network ? 1.0f : 0.0f) + (facts_.editor ? 1.0f : 0.0f) + (facts_.quit ? 1.0f : 0.0f);
    const float most = (ui.height() - 34.0f - y) / entries - 10.0f;
    const float high = phone_ ? 56.0f : usual < most ? usual : most;
    bool second = false; // on a phone two stand beside each other

    const auto entry = [&](std::string_view name, std::string_view text)
    {
        const float each = phone_ ? (wide - 10.0f) / 2.0f : wide;
        const bool pressed = ui.button(name, {second ? x + each + 10.0f : x, y, each, high}, text, look);

        second = phone_ && !second;
        y += second ? 0.0f : high + 10.0f;

        return pressed;
    };

    if (entry("missions", "MISSIONS"))
    {
        open(MenuPage::Missions);
    }

    if (entry("recordings", "RECORDINGS"))
    {
        open(MenuPage::Recordings);
    }

    if (facts_.editor && !phone_ && entry("editor", "MISSION EDITOR"))
    {
        action.what = MenuAction::What::Editor;
    }

    if (facts_.network && entry("network", "NETWORK GAME"))
    {
        open(MenuPage::Network);
    }

    if (entry("encyclopedia", "ENCYCLOPEDIA"))
    {
        open(MenuPage::Encyclopedia);
    }

    if (entry("settings", "SETTINGS"))
    {
        open(MenuPage::Settings);
    }

    if (facts_.quit && entry("quit", "QUIT"))
    {
        action.what = MenuAction::What::Quit;
    }

    if (!gone_.empty())
    {
        ui.label(x, ui.height() - 20.0f, gone_.text(), 14.0f, Weight::Regular, 0.9f, Align::Left,
                 ui.width() - x - 200.0f);
    }

    Words<64> version;

    version.add("version ").add(facts_.version);
    ui.label(ui.width() - kEdge, ui.height() - 20.0f, version.text(), 14.0f, Weight::Regular, 0.8f, Align::Right);

    return action;
}

MenuAction Menu::alonePage(ui::Ui& ui, ListPage& page)
{
    const bool tracks = page.kind == data::MissionFileKind::Track;

    if (entered_)
    {
        ui.focus(tracks ? "play" : page.hosts ? "host-it" : "fly");
        entered_ = false;
    }

    const bool leave = ui.button("back", {edge(), headTop(), 110.0f, kHeadHigh}, "\u2039  BACK");
    const Box all{edge(), panelTop(), ui.width() - 2.0f * edge(), ui.height() - panelTop() - edge()};
    const MenuAction action = about(ui, all, page);

    if (!telling_ && (ui.back() || leave))
    {
        page.alone = false;
        page.show = true;
        entered_ = true;
    }

    return action;
}

MenuAction Menu::listPage(ui::Ui& ui, ListPage& page)
{
    if (phone_ && page.alone && page.entry < list_.size())
    {
        return alonePage(ui, page);
    }

    MenuAction action;
    const bool tracks = page.kind == data::MissionFileKind::Track;
    const std::string_view listName = tracks ? "recordings-list" : page.hosts ? "host-list" : "missions-list";

    if (entered_)
    {
        ui.focus(listName);
        entered_ = false;
    }

    // The row above: back, the page's name, whose files, the search.
    const float top = headTop();
    bool leave = ui.button("back", {edge(), top, 110.0f, kHeadHigh}, page.hosts ? "\u2039  BACK" : "\u2039  MENU");
    float whoseAt = edge() + 126.0f;

    if (!phone_)
    {
        const float nameEnd = 160.0f + ui.label(160.0f, 53.0f,
                                                tracks       ? "RECORDINGS"
                                                : page.hosts ? "HOST A GAME"
                                                             : "MISSIONS",
                                                26.0f, Weight::Bold);

        whoseAt = nameEnd + 24.0f > 360.0f ? nameEnd + 24.0f : 360.0f;
    }

    const float between = phone_ ? 12.0f : 20.0f;
    const float room = ui.width() - edge() - whoseAt - between;

    // Without letters there is nothing to search with: the choice has the row.
    const float whoseWide = phone_ && !facts_.typing ? room + between : room * (ui.largeLetters() ? 0.62f : 0.548f);
    constexpr std::array<std::string_view, 4> kWhose{"ALL", "TRAINING", "THE GAME\u2019S", "MINE"};
    constexpr std::array<std::string_view, 3> kWhoseTracks{"ALL", "THE GAME\u2019S", "MINE"};
    size_t whose = static_cast<size_t>(page.whose);

    whose = tracks && whose > 0 ? whose - 1 : whose;

    bool changed = ui.choice("whose", {whoseAt, top, whoseWide, kHeadHigh},
                             tracks ? std::span<const std::string_view>(kWhoseTracks) : kWhose, whose);

    page.whose = static_cast<Whose>(tracks && whose > 0 ? whose + 1 : whose);

    Box search{whoseAt + whoseWide + between, top, room - whoseWide, kHeadHigh};

    if (page.searchLength != 0)
    {
        // All of it away by one press: a finger has no Delete key.
        search.w -= kHeadHigh + 8.0f;

        if (ui.button("clear-search", {search.right() + 8.0f, search.y, kHeadHigh, kHeadHigh}, "\u00D7"))
        {
            page.searchLength = 0;
            changed = true;
            ui.focus(listName);
        }
    }

    changed = (facts_.typing && ui.field("search", search, page.search, page.searchLength, "Search")) || changed;

    if (ui.entered("search"))
    {
        ui.focus(listName);
    }

    MissionFilter filter;

    filter.kind = page.kind;
    filter.owner = page.whose == Whose::Player     ? MissionOwner::Player
                   : page.whose == Whose::Training ? MissionOwner::Training
                   : page.whose == Whose::Game     ? MissionOwner::Game
                                                   : MissionOwner::All;
    filter.order = page.order;
    filter.joinable = page.hosts;
    filter.search = {page.search.data(), page.searchLength};

    if (changed || stale_)
    {
        list_.show(filter);
        stale_ = false;
        page.show = page.show || changed;
    }

    const std::span<const uint16_t> shown = list_.shown();
    size_t chosen = kNone;

    for (size_t i = 0; i < shown.size(); ++i)
    {
        chosen = shown[i] == page.entry ? i : chosen;
    }

    const bool comes = chosen == kNone && list_.mayCome(page.entry, filter); // it stays chosen until it is read

    if (chosen == kNone && !shown.empty() && !comes)
    {
        chosen = 0; // what was chosen is not among them: the first
    }

    // The list, its columns from the right.
    const float aboutWide = ui.width() * 0.356f;
    const float all = ui.width() - 2.0f * edge();
    const Box panel{edge(), panelTop(), phone_ ? all : all - kGap - aboutWide, ui.height() - panelTop() - edge()};
    const Box right{panel.right() + kGap, panel.y, aboutWide, panel.h};

    ui.panel(panel);

    // A mission to be hosted says how the players fly in place of the player's flight.
    const float side = panel.right() - (page.hosts ? 280.0f : 120.0f);
    const float players = panel.right() - 172.0f;
    const float flight = side - (page.hosts ? 0.0f : 144.0f);
    const float time = flight - 90.0f;
    const float name = panel.x + kEdge;

    const auto column = [&](std::string_view id, float x, float to, std::string_view text, MissionOrder order)
    {
        ButtonLook look;

        look.kind = ButtonKind::Bare;
        look.align = Align::Left;
        look.size = 13.0f;
        look.opacity = page.order == order ? 1.0f : 0.65f;

        if (ui.button(id, {x, panel.y, to - x, 44.0f}, text, look) && page.order != order)
        {
            page.order = order;
            page.show = true;
            stale_ = true;
        }
    };

    column("by-name", name, time - 10.0f, "NAME", MissionOrder::Title);
    column("by-time", time, flight - 10.0f, "TIME", MissionOrder::TimeOfDay);

    if (page.hosts)
    {
        ui.label(players, panel.y + 26.5f, "PLAYERS", 13.0f, Weight::Regular, 0.65f);
    }
    else
    {
        ui.label(flight, panel.y + 26.5f, tracks ? "LENGTH" : "YOUR FLIGHT", 13.0f, Weight::Regular, 0.65f);
    }

    if (!data::plainSides())
    {
        ui.label(side, panel.y + 26.5f, "SIDE", 13.0f, Weight::Regular, 0.65f);
    }

    const float kRow = ui.largeLetters() ? 66.0f : 62.0f;
    const Box rows{panel.x + 8.0f, panel.y + 44.0f, panel.w - 12.0f, panel.h - 52.0f};
    const ui::Input::Kind input = ui.input().kind;

    page.follow = page.follow && (input == ui::Input::Kind::None || input == ui::Input::Kind::Move);

    if ((page.show || page.follow) && chosen != kNone)
    {
        ui.show(listName, chosen);
        page.show = false;
        page.follow = page.entry < list_.size() && list_.nextUnread().has_value(); // not one nobody chose
    }

    size_t from = 0;
    size_t to = 0;

    ui.beginList(listName, rows, kRow, shown.size(), chosen, from, to);

    for (size_t i = from; i < to; ++i)
    {
        const MissionEntry& entry = list_.entry(shown[i]);
        const data::MissionSummary& summary = entry.summary;
        const Box row = ui.row(i);
        const float base = row.y + kRow / 2.0f + 6.0f;
        const float opacity = entry.read && !summary.sound() ? 0.5f : 1.0f;
        const float widest = time - 16.0f - name;

        // A recording always has its file's name: many are made of one mission.
        std::string_view file = tellsApart(entry);

        file = file.empty() && tracks ? fileName(entry) : file;

        if (!file.empty())
        {
            const float apart = ui.largeLetters() ? 3.0f : 0.0f;

            ui.label(name, row.y + 28.0f - apart, entry.title(), 18.0f, Weight::Strong, opacity, Align::Left, widest);
            ui.label(name, row.y + 48.0f + apart, file, 13.0f, Weight::Regular, 0.65f * opacity, Align::Left, widest);
        }
        else
        {
            ui.label(name, base, entry.title(), 18.0f, Weight::Strong, opacity, Align::Left, widest);
        }

        if (entry.read && summary.sound())
        {
            ui.label(time, base, timeOfDay(summary.minuteOfDay()).text(), 18.0f);

            Words<32> text;

            if (page.hosts)
            {
                text.add(summary.against() ? "Against each other" : "Together");
            }
            else if (tracks)
            {
                text.add(duration(summary.trackSteps / 16).text());
            }
            else
            {
                addFlight(text, summary);
            }

            ui.label(page.hosts ? players : flight, base, text.text(), 18.0f);

            if (!data::plainSides()) // the player's own: a friend in every line
            {
                ui.label(side, base, data::missionSideName(summary.side), 18.0f);
            }
        }
        else if (entry.read)
        {
            ui.label(flight, base, "damaged", 18.0f, Weight::Regular, opacity);
        }

        if (i != chosen)
        {
            ui.line(name, row.bottom() - 1.0f, panel.right() - kEdge);
        }
    }

    const ui::Ui::ListResult result = ui.endList();

    if (shown.empty())
    {
        const std::string_view none = page.searchLength != 0        ? "Nothing found"
                                      : page.hosts                  ? "No mission for two players here"
                                      : page.whose != Whose::Player ? "Nothing here"
                                      : tracks ? "Your flights are kept here once their recording is on"
                                               : "Your own missions will be here";

        ui.label(name, rows.y + 37.0f, none, 18.0f, Weight::Regular, 0.7f, Align::Left, panel.w - 2.0f * kEdge);
    }

    const size_t before = page.entry;

    page.entry = chosen < shown.size() ? shown[chosen] : comes ? page.entry : kNone;

    if (page.entry != before)
    {
        ui.toStart("briefing");
    }

    if (!phone_)
    {
        action = about(ui, right, page);
    }
    else if ((result.tapped || result.activated) && page.entry != kNone)
    {
        page.alone = true;
        entered_ = true;

        return action;
    }

    if (result.activated && page.entry != kNone && list_.entry(page.entry).read &&
        list_.entry(page.entry).summary.sound())
    {
        action = {page.hosts ? MenuAction::What::Host : MenuAction::What::Fly, page.entry};
    }

    leave = ui.back() || leave;

    if (leave)
    {
        open(page.hosts ? MenuPage::Network : MenuPage::Start);
        ui.focus(tracks ? "recordings" : page.hosts ? "host" : "missions");
        entered_ = false;
    }

    return action;
}

MenuAction Menu::about(ui::Ui& ui, const Box& box, const ListPage& page)
{
    MenuAction action;

    ui.panel(box);

    if (page.entry >= list_.size())
    {
        return action;
    }

    const bool tracks = page.kind == data::MissionFileKind::Track;
    const MissionEntry& entry = list_.entry(page.entry);
    const data::MissionSummary& summary = entry.summary;
    const float x = box.x + kEdge;
    const float wide = box.w - 2.0f * kEdge;
    const float under16 = ui.largeLetters() ? 25.0f : 22.0f; // a line of the facts
    float y = box.y + 40.0f;

    // The title, on two lines when it needs them.
    const std::string_view title = entry.title();
    size_t next = 0;
    const float size = ui.letters(26.0f);
    const size_t line = ui::lineOfText(title, size, wide, next, Weight::Bold);

    if (next < title.size())
    {
        ui.canvas().text(x, y, title.substr(0, line), size, ui::kLight, Weight::Bold);
        y += 32.0f;
        ui.canvas().text(x, y, title.substr(next), size, ui::kLight, Weight::Bold, Align::Left, wide);
    }
    else
    {
        ui.canvas().text(x, y, title, size, ui::kLight, Weight::Bold, Align::Left, wide);
    }

    y += 28.0f;

    const bool sound = entry.read && summary.sound();
    const bool own = entry.place == MissionPlace::Player;

    if (sound)
    {
        Words<128> words;

        words.add(timeOfDay(summary.minuteOfDay()).text()).add(kDot);
        words.add(summary.clouds ? "clouds, " : "clear, ").add(windWords(summary.wind)).add(kDot);

        if (page.hosts)
        {
            addFlight(words, summary);
            ui.label(x, y, words.text(), 16.0f, Weight::Regular, 0.85f, Align::Left, wide);
            y += under16;
            words = {};
            words.add(summary.against() ? "You fly for " : "You both fly for ");
        }

        words.add(data::missionSideName(summary.side, summary.side));

        if (page.hosts && summary.against())
        {
            words.add(", the other player for ").add(data::missionSideName(summary.otherSide, summary.side));
        }

        ui.label(x, y, words.text(), 16.0f, Weight::Regular, 0.85f, Align::Left, wide);
        y += under16;
    }

    ui.label(x, y, entry.path(), 13.0f, Weight::Regular, 0.6f, Align::Left, wide);
    y += 16.0f;

    // On a phone they stand in the row above, so that the text has the whole page.
    Box fly = phone_ ? Box{box.right() - 220.0f, headTop(), 220.0f, kHeadHigh}
                     : Box{x, box.bottom() - 18.0f - 66.0f, wide, 66.0f};
    const bool edits = !tracks && !page.hosts && facts_.editor && !phone_;
    const bool gives = own && !page.hosts;
    const float high = facts_.touch ? 58.0f : 52.0f;
    const float under = box.bottom() - 18.0f - high;
    Box gone = phone_ ? Box{fly.x - 130.0f - 12.0f, fly.y, 130.0f, fly.h} : Box{x, under, wide, high};

    fly.y = !phone_ && (edits || gives) ? under - 12.0f - fly.h : fly.y;

    if (edits)
    {
        // Under it the editor's: his own mission itself, any other as a copy of his.
        ButtonLook edit;

        edit.size = 17.0f;
        edit.kind = sound ? ButtonKind::Plain : ButtonKind::Dim;

        const float room = wide - 24.0f;

        if (own && ui.button("edit", {x, under, room * 0.24f, high}, "EDIT", edit))
        {
            action = {MenuAction::What::Edit, page.entry};
        }

        const Box copy = own ? Box{x + room * 0.24f + 12.0f, under, room * 0.43f, high} : gone;

        if (ui.button("edit-copy", copy, "EDIT A COPY", edit))
        {
            action = {MenuAction::What::EditCopy, page.entry};
        }

        gone = {copy.right() + 12.0f, under, room * 0.33f, high};
    }

    if (gives)
    {
        // The player's own can be given to others and can go; the game's stay as they are.
        ButtonLook less;

        less.size = 17.0f;

        if (ui.button("delete", gone, "DELETE", less))
        {
            askToDelete(page.entry);
        }

        fly.w = phone_ || !facts_.share ? fly.w : wide - 130.0f - 12.0f;

        const float beside = !phone_ ? fly.right() + 12.0f : gone.x - (130.0f + 12.0f);

        less.kind = sound ? ButtonKind::Plain : ButtonKind::Dim;

        if (facts_.share && ui.button("share", {beside, fly.y, 130.0f, fly.h}, "SHARE", less))
        {
            action = {MenuAction::What::Share, page.entry};
        }
    }

    ButtonLook look;

    look.kind = sound ? ButtonKind::Go : ButtonKind::Dim;
    look.size = 26.0f;

    const std::string_view name = tracks ? "play" : page.hosts ? "host-it" : "fly";

    if (ui.button(name, fly, tracks ? "PLAY" : page.hosts ? "HOST" : "FLY", look))
    {
        action = {page.hosts ? MenuAction::What::Host : MenuAction::What::Fly, page.entry};
    }

    const Box text{x, y, wide + 16.0f, (phone_ ? box.bottom() : fly.y) - 14.0f - y};

    if (entry.read && !summary.sound())
    {
        Words<256> words;

        words.add("This file cannot be ")
            .add(tracks ? "played: " : "flown: ")
            .add(data::missionSummaryProblem(summary));
        ui.longText("briefing", text, words.add(".").text(), 17.0f, 26.0f);
    }
    else if (briefingEntry_ == page.entry)
    {
        ui.longText("briefing", text, {briefing_.data(), briefingLength_}, 17.0f, 26.0f);
    }

    return action;
}

void Menu::openShare(const ShareFile& file, bool fromEditor)
{
    shareFrom_ = page_;
    shareFromAlone_ = listOf(page_).alone;
    open(MenuPage::Share);
    share_.open(file);
    toEditor_ = fromEditor;
}

MenuAction Menu::sharePage(ui::Ui& ui)
{
    SharePage::Frame frame;

    frame.edge = edge();
    frame.headTop = headTop();
    frame.headHigh = kHeadHigh;
    frame.panelTop = panelTop();
    frame.phone = phone_;
    frame.entered = entered_;
    frame.ways = facts_.shareWays;
    entered_ = false;

    MenuAction action;

    action.ask = share_.build(ui, frame);

    if (action.ask == ShareAsk::Leave)
    {
        // The application sees another page and ends what goes on.
        const bool toEditor = toEditor_;

        open(shareFrom_);
        listOf(shareFrom_).alone = shareFromAlone_;
        action = {};
        action.what = toEditor ? MenuAction::What::Editor : MenuAction::What::Nothing;

        return action;
    }

    action.what = action.ask != ShareAsk::Nothing ? MenuAction::What::Sharing : MenuAction::What::Nothing;

    return action;
}

MenuAction Menu::shareQuestion(ui::Ui& ui)
{
    MenuAction action;

    // One's own file on its way is not left for the new one.
    action.ask = question_.build(ui, page_ != MenuPage::Share || !share_.goes());

    if (action.ask == ShareAsk::Nothing)
    {
        return action;
    }

    action.what = MenuAction::What::Sharing;

    if (action.ask != ShareAsk::Keep)
    {
        question_.close();
        entered_ = true;
    }

    if (action.ask == ShareAsk::Show)
    {
        showFile(question_.keptPlace(), question_.keptPath());
    }

    return action;
}

void Menu::showFile(MissionPlace place, std::string_view path)
{
    const std::optional<size_t> entry = list_.find(place, path);

    if (!entry)
    {
        return;
    }

    choose(*entry);
    open(list_.entry(*entry).summary.kind == data::MissionFileKind::Track ? MenuPage::Recordings : MenuPage::Missions);

    ListPage& page = listOf(page_);

    page.whose = Whose::All;
    page.searchLength = 0;
    page.alone = phone_;
}

MenuAction Menu::encyclopediaPage(ui::Ui& ui)
{
    EncyclopediaPage::Frame frame;

    frame.edge = edge();
    frame.headTop = headTop();
    frame.headHigh = kHeadHigh;
    frame.panelTop = panelTop();
    frame.phone = phone_;
    frame.touch = facts_.touch;
    frame.entered = entered_;
    frame.back = toEditor_ ? "\u2039  EDITOR" : "\u2039  MENU";
    frame.problem = bookProblem_.text();
    entered_ = false;

    MenuAction action;

    if (!encyclopedia_.build(ui, book_, frame))
    {
        if (encyclopedia_.missed())
        {
            tell("Not in the encyclopedia", "The game has no name for this object and no text about it.");
        }

        return action;
    }

    if (toEditor_)
    {
        action.what = MenuAction::What::Editor;
        return action;
    }

    open(MenuPage::Start);
    ui.focus("encyclopedia");
    entered_ = false;

    return action;
}

MenuAction Menu::settingsPage(ui::Ui& ui)
{
    MenuAction action;

    if (entered_)
    {
        ui.focus("tab-picture");
        entered_ = false;
    }

    const bool enabled = ui.enabled();

    ui.enable(enabled && !settings_.asks());

    const bool leave = ui.button("back", {edge(), headTop(), 110.0f, kHeadHigh}, "\u2039  MENU");

    ui.enable(enabled);
    ui.label(edge() + 136.0f, headTop() + 33.0f, "SETTINGS", 26.0f, Weight::Bold);

    if (settings_.build(ui, facts_.settings, folder_.text(), phone_))
    {
        action.what = MenuAction::What::ChooseGame;
    }

    if (ui.back() || leave)
    {
        open(MenuPage::Start);
        ui.focus("settings");
        entered_ = false;
    }

    return action;
}

void Menu::setNetwork(std::string_view own, std::string_view host, std::string_view callsign)
{
    own_.clear();
    own_.add(own);
    callsign_.clear();
    callsign_.add(callsign);
    hostLength_ = host.size() < host_.size() ? host.size() : host_.size();

    for (size_t i = 0; i < hostLength_; ++i)
    {
        host_[i] = host[i];
    }
}

void Menu::setGames(std::span<const NetworkGame> games, bool looks)
{
    gameCount_ = games.size() < kMaxGames ? games.size() : kMaxGames;

    for (size_t i = 0; i < gameCount_; ++i)
    {
        games_[i] = games[i];
    }

    looks_ = looks;
}

bool Menu::gamesFound(ui::Ui& ui, const ui::Box& box)
{
    if (gameCount_ == 0)
    {
        const float middle = box.y + box.h / 2.0f;

        ui.label(box.x, middle - 4.0f,
                 own_.empty() ? "No network"
                 : looks_     ? "Looking for games on your network\u2026"
                              : "No games are looked for",
                 18.0f, Weight::Strong, 0.85f, Align::Left, box.w);
        ui.label(box.x, middle + 20.0f, "The host has to be in its flight already.", 15.0f, Weight::Regular, 0.7f,
                 Align::Left, box.w);

        return false;
    }

    const float each = phone_ ? 52.0f : 60.0f;
    const float gap = 8.0f;

    // As many as fit; the rest is named, to be joined by its address.
    const size_t room = static_cast<size_t>((box.h + gap) / (each + gap));
    const size_t rows = gameCount_ <= room ? gameCount_ : room;

    for (size_t i = 0; i < rows; ++i)
    {
        const NetworkGame& game = games_[i];
        const bool same = game.version.text() == facts_.version;
        Words<200> about;

        about.add(game.callsign.empty() ? game.address.text() : game.callsign.text());

        if (!same)
        {
            about.add(kDot).add("version ").add(game.version.text()).add(", yours is ").add(facts_.version);
        }
        else if (game.full)
        {
            about.add(kDot).add("full");
        }
        else
        {
            about.add(kDot).add(game.against ? "Against each other" : "Together").add(kDot);
            about.number(game.players).add(game.players == 1 ? " player" : " players");
        }

        ButtonLook look;

        look.kind = same && !game.full ? ButtonKind::Go : ButtonKind::Dim;
        look.size = 18.0f;
        look.align = Align::Left;
        look.sub = about.text();

        Words<8> name;

        name.add("game-").number(static_cast<uint32_t>(i + 1));

        const Box row{box.x, box.y + static_cast<float>(i) * (each + gap), box.w, each};

        if (ui.button(name.text(), row, game.title.empty() ? "A mission" : game.title.text(), look))
        {
            const std::string_view address = game.address.text();

            hostLength_ = 0;

            for (const char c : address)
            {
                host_[hostLength_++] = c;
            }

            return true;
        }
    }

    return false;
}

MenuAction Menu::networkPage(ui::Ui& ui)
{
    MenuAction action;

    if (entered_)
    {
        ui.focus("host");
        entered_ = false;
    }

    const bool leave = ui.button("back", {edge(), headTop(), 110.0f, kHeadHigh}, "\u2039  MENU");

    ui.label(edge() + 136.0f, headTop() + 33.0f, "NETWORK GAME", 26.0f, Weight::Bold);

    if (flown_ != nullptr && flown_->network)
    {
        // The game flown last came back here.
        const float debriefing = 180.0f;

        if (ui.button("debriefing", {ui.width() - edge() - debriefing, headTop(), debriefing, kHeadHigh}, "DEBRIEFING"))
        {
            openDebriefing();
            return action;
        }
    }

    const float wide = (ui.width() - 2.0f * edge() - kGap) / 2.0f;
    const float inside = wide - 2.0f * kEdge;

    // On a wide window's page three games found have room, in a low one fewer.
    const float below3 = ui.height() - panelTop() - 52.0f - kGap - kEdge;
    const Box hosts{edge(), panelTop(), wide,
                    phone_            ? 252.0f
                    : below3 < 330.0f ? 330.0f
                    : below3 < 404.0f ? below3
                                      : 404.0f};
    const float said = hosts.y + (phone_ ? 106.0f : 146.0f); // this computer's address
    const Box joins{hosts.right() + kGap, hosts.y, wide, hosts.h};
    ButtonLook go;

    go.kind = ButtonKind::Go;
    go.size = 24.0f;

    const auto panel = [&](const Box& box, std::string_view title, std::string_view first, std::string_view second)
    {
        ui.panel(box);

        const float x = box.x + kEdge;
        const float y = box.y + (phone_ ? 32.0f : 46.0f);
        const float line = phone_ ? 19.0f : 22.0f;

        ui.label(x, y, title, phone_ ? 22.0f : 26.0f, Weight::Bold);
        ui.label(x, y + line + (phone_ ? 4.0f : 10.0f), first, 16.0f, Weight::Regular, 0.85f, Align::Left, inside);
        ui.label(x, y + 2.0f * line + (phone_ ? 4.0f : 10.0f), second, 16.0f, Weight::Regular, 0.85f, Align::Left,
                 inside);
    };

    const auto below = [&](const Box& box)
    {
        const float high = phone_ ? 52.0f : 66.0f;

        return Box{box.x + kEdge, box.bottom() - (phone_ ? 14.0f : 18.0f) - high, inside, high};
    };

    panel(hosts, "HOST A GAME", "Choose a mission and fly it with another player.",
          "Start first: the others then see your game on this page.");

    const float x = hosts.x + kEdge;

    ui.label(x, said, "Your address, for the other player", 15.0f, Weight::Regular, 0.7f);

    if (own_.empty())
    {
        ui.label(x, said + 36.0f, "No network", 22.0f, Weight::Strong, 0.7f);
    }
    else
    {
        ui.label(x, said + 38.0f, own_.text(), 28.0f, Weight::Bold);
    }

    if (ui.button("host", below(hosts), "CHOOSE A MISSION", go))
    {
        open(MenuPage::Host);
    }

    // The games found, and under them the address of one that is not (the original's, another network's).
    ui.panel(joins);
    ui.label(joins.x + kEdge, joins.y + (phone_ ? 32.0f : 46.0f), "JOIN A GAME", phone_ ? 22.0f : 26.0f, Weight::Bold);

    const float high = phone_ ? 48.0f : 52.0f;
    const Box row{joins.x + kEdge, joins.bottom() - (phone_ ? 12.0f : 18.0f) - high, inside, high};
    const float listTop = joins.y + (phone_ ? 42.0f : 64.0f);
    const bool pressed = gamesFound(ui, {row.x, listTop, inside, row.y - (phone_ ? 26.0f : 34.0f) - listTop});
    const float joinWide = phone_ ? 100.0f : 140.0f;

    ui.field("address", {row.x, row.y, inside - joinWide - 10.0f, high}, host_, hostLength_, "192.168.1.10", 22.0f);

    const bool ready = isNetworkAddress(hostAddress());

    ui.label(row.x, row.y - 10.0f,
             ready || hostLength_ == 0 ? "Or by the host\u2019s address"
                                       : "The host\u2019s address: four numbers with points between them",
             15.0f, Weight::Regular, 0.7f, Align::Left, inside);
    go.kind = ready ? ButtonKind::Plain : ButtonKind::Dim;
    go.size = 20.0f;

    if (ui.button("join", {row.right() - joinWide, row.y, joinWide, high}, "JOIN", go) || pressed ||
        (ui.entered("address") && ready))
    {
        action.what = MenuAction::What::Join;
    }

    Words<160> name;

    if (callsign_.empty())
    {
        name.add("The other player sees the name kept in the game. Yours is set in Settings, Game.");
    }
    else
    {
        name.add("The other player sees you as ").add(callsign_.text()).add(". It is set in Settings, Game.");
    }

    const Box strip{edge(), hosts.bottom() + (phone_ ? 10.0f : kGap), ui.width() - 2.0f * edge(), 52.0f};

    ui.panel(strip);
    ui.label(strip.x + kEdge, strip.y + 32.0f, name.text(), 16.0f, Weight::Regular, 0.85f, Align::Left, inside * 2.0f);

    if (ui.back() || leave)
    {
        open(MenuPage::Start);
        ui.focus("network");
        entered_ = false;
    }

    return action;
}

MenuAction Menu::afterPage(ui::Ui& ui)
{
    MenuAction action;
    const bool edited = fromEditor_;
    const bool played = played_;
    const MenuPage list = played ? MenuPage::Recordings : MenuPage::Missions;
    const size_t flown = listOf(list).entry;

    if (!edited && flown >= list_.size())
    {
        open(list); // gone since
        return action;
    }

    if (entered_)
    {
        ui.focus("again");
        entered_ = false;
    }

    const std::string_view title = edited ? edited_.text() : list_.entry(flown).title();
    const bool sound = edited || !list_.entry(flown).read || list_.entry(flown).summary.sound();
    const bool recorded = !played && recording_ < list_.size();

    // The rows from the box's top: on a phone they stand closer.
    struct Rows
    {
        float high, title, ended, again, againHigh, leave, leaveHigh, less, lessHigh, kept;
    };

    const Rows at =
        phone_ ? Rows{356, 42, 68, 84, 76, 170, 56, 236, 56, 326} : Rows{480, 62, 96, 134, 84, 234, 68, 318, 60, 434};
    const Box box{(ui.width() - 600.0f) / 2.0f, (ui.height() - at.high) / 2.0f, 600.0f, at.high};
    const float middle = box.x + box.w / 2.0f;

    ui.panel(box, 0.9f, 18.0f);
    ui.label(middle, box.y + at.title, title, phone_ ? 26.0f : 32.0f, Weight::Bold, 1.0f, Align::Middle, box.w - 80.0f);
    ui.label(middle, box.y + at.ended, played ? "The recording has ended" : "The flight has ended", 18.0f,
             Weight::Regular, 0.85f, Align::Middle);

    ButtonLook look;

    look.kind = sound ? ButtonKind::Go : ButtonKind::Dim;
    look.size = 28.0f;

    if (ui.button("again", {box.x + 40.0f, box.y + at.again, 520.0f, at.againHigh}, played ? "PLAY AGAIN" : "FLY AGAIN",
                  look))
    {
        action = edited ? MenuAction{MenuAction::What::FlyEdited, kNone} : MenuAction{MenuAction::What::Fly, flown};
    }

    look = {};
    look.size = 20.0f;

    const bool leave = ui.button(edited   ? "to-editor"
                                 : played ? "to-recordings"
                                          : "to-missions",
                                 {box.x + 40.0f, box.y + at.leave, 520.0f, at.leaveHigh},
                                 edited   ? "BACK TO THE EDITOR"
                                 : played ? "BACK TO THE RECORDINGS"
                                          : "BACK TO THE MISSIONS",
                                 look);

    look.size = 17.0f;

    Box less{box.x + 40.0f, box.y + at.less, 520.0f, at.lessHigh};

    if (recorded)
    {
        less.w = 252.0f;

        if (ui.button("watch", less, "WATCH IT", look))
        {
            action = {MenuAction::What::Fly, recording_};
        }

        less.x += 268.0f;

        const MissionEntry& track = list_.entry(recording_);
        Words<MissionEntry::kMaxPath + 48> kept;

        kept.add("Recorded as ").add(fileName(track));

        if (track.read && track.summary.trackSteps >= 16)
        {
            // To its last record: what is flown after the last touch of the controls is not in it.
            kept.add(kDot).add(duration(track.summary.trackSteps / 16).text());
        }

        ui.label(middle, box.y + at.kept, kept.text(), 15.0f, Weight::Regular, 0.75f, Align::Middle, box.w - 80.0f);
    }

    look.kind = flown_ != nullptr ? ButtonKind::Plain : ButtonKind::Dim;

    if (ui.button("debriefing", less, "DEBRIEFING", look))
    {
        openDebriefing();
        return action;
    }

    if (ui.back() || leave)
    {
        if (edited)
        {
            action.what = MenuAction::What::Editor;
        }
        else
        {
            open(list);
        }
    }

    return action;
}

void Menu::setFlown(const FlownFlight* flown)
{
    flown_ = flown;
    debriefing_.reset();
}

// The page it was opened from comes back as it was.
void Menu::openDebriefing()
{
    const MenuPage from = page_;
    const bool edited = fromEditor_;
    const bool played = played_;

    open(MenuPage::Debriefing);
    debriefingFrom_ = from;
    fromEditor_ = edited;
    played_ = played;
}

MenuAction Menu::debriefingPage(ui::Ui& ui)
{
    const bool leave = ui.button("back", {edge(), headTop(), 110.0f, kHeadHigh}, "\u2039  BACK");

    ui.label(edge() + 136.0f, headTop() + 33.0f, "DEBRIEFING", 26.0f, Weight::Bold);

    if (flown_ != nullptr)
    {
        const float wide = ui.width() - 2.0f * edge();
        const Box area{edge(), panelTop(), wide, ui.height() - panelTop() - edge()};
        const Box parts{ui.width() - edge() - 390.0f, headTop(), 390.0f, kHeadHigh};

        debriefing_.build(ui, *flown_, area, parts, phone_, entered_);
    }

    entered_ = false;

    if (ui.back() || leave || flown_ == nullptr)
    {
        const bool edited = fromEditor_;
        const bool played = played_;

        open(debriefingFrom_);
        fromEditor_ = edited;
        played_ = played;
        ui.focus("debriefing");
        entered_ = false;
    }

    return {};
}

MenuAction Menu::message(ui::Ui& ui)
{
    MenuAction action;

    ui.canvas().box(ui.window(), ui::kInk.with(0.45f));

    const float wide = 640.0f;
    float lines = 0.0f;
    const std::string_view text = tellText_.text();

    for (size_t at = 0; at < text.size();)
    {
        size_t next = 0;

        ui::lineOfText(text.substr(at), ui.letters(17.0f), wide - 98.0f, next);
        at += next;
        lines += 1.0f;
    }

    const float each = ui.lines(17.0f, 26.0f);
    const float most = (ui.height() - 214.0f) / each; // the rest is scrolled to

    lines = lines < most ? lines : static_cast<float>(static_cast<int>(most));
    lines = lines < 14.0f ? lines : 14.0f;

    const float high = (waiting_ ? 110.0f : 190.0f) + lines * each;
    const Box box{(ui.width() - wide) / 2.0f, (ui.height() - high) / 2.0f, wide, high};

    ui.panel(box, 1.0f, 18.0f);
    ui.label(box.x + 40.0f, box.y + 58.0f, tellTitle_.text(), 26.0f, Weight::Bold, 1.0f, Align::Left, wide - 80.0f);
    ui.longText("message", {box.x + 40.0f, box.y + 78.0f, wide - 64.0f, lines * each + 4.0f}, text, 17.0f, 26.0f);

    if (waiting_)
    {
        return action;
    }

    const bool question = deleting_ < list_.size();

    if (asked_)
    {
        ui.focus(question ? "keep" : "ok"); // Enter pressed in haste deletes nothing
        asked_ = false;
    }

    ButtonLook look;

    look.kind = ButtonKind::On;
    look.size = 20.0f;

    const Box button{box.x + 40.0f, box.bottom() - 90.0f, wide - 80.0f, 60.0f};
    bool done = false;

    if (question)
    {
        const float half = (button.w - 16.0f) / 2.0f;

        done = ui.button("keep", {button.x, button.y, half, button.h}, "KEEP IT", look);
        look.kind = ButtonKind::Red;

        if (ui.button("delete-it", {button.x + half + 16.0f, button.y, half, button.h}, "DELETE", look))
        {
            action = {MenuAction::What::Delete, deleting_};

            const bool track = list_.entry(deleting_).summary.kind == data::MissionFileKind::Track;
            ListPage& page = track ? recordings_ : missions_;

            chooseBeside(page, deleting_);
            page.alone = false; // on a phone: to the list, not to another one's page
            done = true;
        }
    }
    else
    {
        done = ui.button("ok", button, "OK", look);
    }

    if (ui.back() || done)
    {
        telling_ = false;
        deleting_ = kNone;
        entered_ = true;
    }

    return action;
}

} // namespace reborn::menu
