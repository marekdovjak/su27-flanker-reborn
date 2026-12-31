// The start menu's pages (.claude/docs/menu.md "The pages"): the first one, the missions and the recordings with what
// is known of the one chosen, what comes after a flight and its debriefing, a question or a message over them. Built of
// ui's elements; what has to be done outside (a flight, a file read) is given to the application. Knows no window and
// no files. Portable.
#pragma once

#include "core/Types.h"
#include "menu/DebriefingPage.h"
#include "menu/EncyclopediaPage.h"
#include "menu/MissionList.h"
#include "menu/SettingsPages.h"
#include "menu/SharePage.h"
#include "menu/Words.h"
#include "ui/Ui.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::menu
{

// The mission a player who never flew is offered.
inline constexpr std::string_view kFirstMission = "MISSION/T_FREEF.MIS";

// What this device and this program have.
struct MenuFacts
{
    bool quit = true;   // the program can be ended (not on the iPad and the iPhone)
    bool touch = false; // flown by fingers: larger buttons
    std::string_view version{};
    SettingsFacts settings{};
    bool editor = true;           // missions can be made here (never on a phone's page)
    std::string_view shareWays{}; // what the system's own window for sharing offers; empty: it has none
    bool network = true;          // the network game is here
    bool share = true;            // the player's own files can be given to other devices
    bool typing = true;           // letters can be typed: a keyboard, or the system's on the screen
    bool pocket = false;          // a display of a few inches: larger letters on the phone's pages
};

// A game another computer hosts on this network, to be joined by a press.
struct NetworkGame
{
    Words<21> address; // as hostAddress()
    Words<120> title;  // the mission's
    Words<48> callsign;
    Words<16> version; // the other program's
    uint8_t players = 1;
    bool full = false;
    bool against = false;
};

enum class MenuPage : uint8_t
{
    Start,
    Missions,
    Recordings,
    Network, // a network game: hosted, or another's joined
    Host,    // the missions for two, one of them to be hosted
    Settings,
    After,      // a mission was flown or a recording played: once more, or back
    Debriefing, // what happened in that flight
    Encyclopedia,
    Share, // a mission or a recording given to another device
};

// What the page asks the application to do.
struct MenuAction
{
    enum class What : uint8_t
    {
        Nothing,
        Fly,        // the entry flown (a mission) or played (a recording)
        Host,       // the entry flown as the host of a network game
        Join,       // the game at hostAddress() joined
        Editor,     // the mission editor: as it was left, else with a new mission (back from its pages too)
        Edit,       // the player's own entry in it
        EditCopy,   // a copy of the entry in it
        FlyEdited,  // the editor's mission once more
        Delete,     // the player's own mission or recording deleted; he was asked
        Share,      // the player's own entry read, for its page (openShare)
        Sharing,    // `ask`, of the page SHARE or of the question about a file that comes
        ChooseGame, // another folder of the game
        Quit,
    };
    What what = What::Nothing;
    size_t entry = 0; // of the list
    ShareAsk ask = ShareAsk::Nothing;
};

// Whether the text is an address: four numbers up to 255, with or without a port.
bool isNetworkAddress(std::string_view text);

class Menu
{
public:
    static constexpr size_t kNone = static_cast<size_t>(-1);
    // The layout's least size and the usual one, in points (ui's setArea).
    static constexpr ui::Box kLeast{0.0f, 0.0f, 1000.0f, 680.0f};
    static constexpr ui::Box kUsual{0.0f, 0.0f, 1280.0f, 720.0f};
    // On a phone, a touch screen lower than kPhoneHigh points: the pages laid out for it, in one column.
    static constexpr ui::Box kPhone{0.0f, 0.0f, 760.0f, 405.0f};
    static constexpr float kPhoneHigh = 500.0f;
    // The area given to the elements, with the least size of the pages there.
    void setArea(ui::Ui& ui, const ui::Area& area);

    // The list must live while the menu does.
    Menu(MissionList& list, const MenuFacts& facts);

    void setFacts(const MenuFacts& facts)
    {
        facts_ = facts;
    }

    // How much of the live scene drawn under the page is seen, 0 to 1 (0: the calm sky and ground alone).
    void setLive(float shown)
    {
        live_ = shown;
    }

    // The first page's room right of its buttons, in points: the scene's aircraft stands there.
    ui::Box room(const ui::Ui& ui) const;

    // The page's elements, between ui's begin and end.
    MenuAction build(ui::Ui& ui);

    MenuPage page() const
    {
        return page_;
    }

    void open(MenuPage page);
    // Back from the editor to the page it was opened from: on the first one its button is the one in hand.
    void leaveEditor(MenuPage page);

    // The list was made anew: what was chosen is found again by its name. Before findMissions: keepChosen().
    void keepChosen();
    void findChosen();

    // A file's line was read: what is shown is sorted again before the next build.
    void listChanged()
    {
        stale_ = true;
    }

    // The entry chosen on both the start page's list and its own.
    void choose(size_t entry);
    size_t chosen() const;

    // The mission flown last, kNone when there is none (the start page then offers the first flight); `gone`: the
    // name of one that was kept and is not there or is damaged, said on the start page.
    void setLast(size_t entry, std::string_view gone = {});

    // The page after the mission chosen was flown. Its recording is given each time the list was made anew; kNone:
    // it was not recorded.
    void setRecording(size_t entry)
    {
        recording_ = entry;
    }

    // The page after a flight from the editor: once more, or back to it.
    void openAfterEdited(std::string_view title)
    {
        edited_.clear();
        edited_.add(title);
        open(MenuPage::After);
        fromEditor_ = true;
    }

    // The page after the recording chosen was played.
    void openAfterPlayed()
    {
        open(MenuPage::After);
        played_ = true;
    }

    // The flight flown last, for its debriefing: the application's, alive until the next call; null: there is none.
    void setFlown(const FlownFlight* flown);

    // What the encyclopedia tells of: the application's, alive until the next call; null: it is being read. `problem`:
    // why its models are not seen, empty when they are.
    void setEncyclopedia(const Encyclopedia* book, std::string_view problem)
    {
        book_ = book;
        bookProblem_.clear();
        bookProblem_.add(problem);
    }

    // The encyclopedia at this object from the editor, where its button leads back.
    void openEncyclopedia(size_t kind);

    // The model on the page built last, which the application draws; its kind is 0 when there is none.
    ModelShown model() const
    {
        return page_ == MenuPage::Encyclopedia ? encyclopedia_.model() : ModelShown{};
    }

    // The model turned as by dragging so many points and brought so many times nearer: two fingers, a gamepad.
    void turnModel(float across, float down, float times)
    {
        encyclopedia_.turn(across, down, times);
    }

    // The page SHARE with the entry's file, back from it where it was opened; what the application tells it.
    // `fromEditor`: its button back asks for the editor (What::Editor).
    void openShare(const ShareFile& file, bool fromEditor = false);

    SharePage& sharePage()
    {
        return share_;
    }

    const SharePage& sharePage() const
    {
        return share_;
    }

    // A message is shown and not read yet.
    bool telling() const
    {
        return telling_;
    }

    // The question about a file that comes, over any page; under a message until that is read.
    ShareQuestion& shareQuestion()
    {
        return question_;
    }

    // The settings as the file has them, and what the player changes of them.
    SettingsPages& settings()
    {
        return settings_;
    }

    // The game's folder in use, for the settings' page.
    void setGameFolder(std::string_view folder)
    {
        folder_.clear();
        folder_.add(folder);
    }

    // A message without a button, for a wait the application ends itself (a flight's window follows it).
    void wait(std::string_view title, std::string_view text);
    void waited();
    // The network game's page: this computer's address for the others (empty: no network), the host joined last, the
    // name the others see (empty: the game's own).
    void setNetwork(std::string_view own, std::string_view host, std::string_view callsign);

    std::string_view hostAddress() const
    {
        return {host_.data(), hostLength_};
    }

    // The games found on the network, the first kMaxGames of them; `looks`: they are looked for.
    static constexpr size_t kMaxGames = 8;
    void setGames(std::span<const NetworkGame> games, bool looks);

    // The entry whose text is shown and not given yet; the application reads the file and gives its briefing.
    std::optional<size_t> wantedBriefing() const;
    void setBriefing(size_t entry, std::string_view text);

    // A message over the page until OK is pressed.
    void tell(std::string_view title, std::string_view text);

private:
    enum class Whose : uint8_t
    {
        All,
        Training,
        Game,
        Player,
    };

    // One of the two lists' pages.
    struct ListPage
    {
        data::MissionFileKind kind = data::MissionFileKind::Mission;
        Whose whose = Whose::All;
        MissionOrder order = MissionOrder::Title;
        bool hosts = false; // chosen to be hosted
        std::array<char, 64> search{};
        size_t searchLength = 0;
        size_t entry = kNone;
        // The entry's name, while the list is made anew.
        MissionPlace place = MissionPlace::Game;
        Words<MissionEntry::kMaxPath> path;
        bool alone = false; // on a phone: the chosen entry's own page over the list
        bool show = true;   // brought into view at the next build
        // Then kept there while the files are read, whose titles put the lines in another order; until the first input.
        bool follow = false;
    };

    // What tells the entry from another shown with the same title: its file's name, or its path; empty: no other.
    std::string_view tellsApart(const MissionEntry& entry) const;
    void background(ui::Ui& ui, float dimmed) const;
    MenuAction startPage(ui::Ui& ui);
    MenuAction listPage(ui::Ui& ui, ListPage& page);
    // What is known of the entry chosen, and its buttons.
    MenuAction about(ui::Ui& ui, const ui::Box& box, const ListPage& page);
    // The same on a phone, as a page of its own.
    MenuAction alonePage(ui::Ui& ui, ListPage& page);
    float edge() const;
    float headTop() const;
    float panelTop() const;
    MenuAction networkPage(ui::Ui& ui);
    // The games found, a button each; true when one was pressed: its address is the host's.
    bool gamesFound(ui::Ui& ui, const ui::Box& box);
    MenuAction afterPage(ui::Ui& ui);
    void openDebriefing();
    MenuAction debriefingPage(ui::Ui& ui);
    MenuAction settingsPage(ui::Ui& ui);
    MenuAction encyclopediaPage(ui::Ui& ui);
    MenuAction sharePage(ui::Ui& ui);
    MenuAction shareQuestion(ui::Ui& ui);
    // A file in its list, whatever that showed.
    void showFile(MissionPlace place, std::string_view path);
    // The message or the question; the action when it is answered so.
    MenuAction message(ui::Ui& ui);
    void askToDelete(size_t entry);
    // Another line than the entry's, which is going.
    void chooseBeside(ListPage& page, size_t entry) const;

    ListPage& listOf(MenuPage page)
    {
        return page == MenuPage::Recordings ? recordings_ : page == MenuPage::Host ? hosted_ : missions_;
    }

    MissionList& list_;
    MenuFacts facts_;
    MenuPage page_ = MenuPage::Start;
    float live_ = 0.0f;
    ListPage missions_;
    ListPage recordings_;
    ListPage hosted_;
    SettingsPages settings_;
    Words<data::ProgramSettings::kMaxGameFolder> folder_;
    const FlownFlight* flown_ = nullptr;
    DebriefingPage debriefing_;
    MenuPage debriefingFrom_ = MenuPage::After;
    const Encyclopedia* book_ = nullptr;
    Words<200> bookProblem_;
    EncyclopediaPage encyclopedia_;
    bool toEditor_ = false; // the encyclopedia or the page SHARE was opened from the editor
    SharePage share_;
    ShareQuestion question_;
    MenuPage shareFrom_ = MenuPage::Missions;
    bool shareFromAlone_ = false; // on a phone: from the entry's own page
    std::array<char, 21> host_{}; // "255.255.255.255:65535"
    size_t hostLength_ = 0;
    std::array<NetworkGame, kMaxGames> games_{};
    size_t gameCount_ = 0;
    bool looks_ = false;
    Words<48> own_;
    Words<48> callsign_;
    bool stale_ = true;
    bool entered_ = true; // the page is built the first time since it was opened
    size_t last_ = kNone;
    size_t recording_ = kNone;
    bool fromEditor_ = false;
    bool played_ = false;     // the page after a recording
    bool editorLeft_ = false; // the first page is entered from the editor
    Words<data::MissionSummary::kMaxTitle + 8> edited_;
    Words<MissionEntry::kMaxPath + 100> gone_;

    size_t briefingEntry_ = kNone;
    size_t briefingLength_ = 0;
    std::array<char, data::kMaxBriefingText> briefing_{};

    bool phone_ = false;
    bool telling_ = false;
    bool waiting_ = false;
    bool asked_ = false;      // the message is built the first time
    size_t deleting_ = kNone; // the message asks whether this one is to be deleted
    Words<128> tellTitle_;
    Words<1024> tellText_;
};

} // namespace reborn::menu
