#include "app/MenuWindow.h"
#include "app/ControlsFile.h"
#include "app/FlightControls.h"

#include "app/Callsign.h"
#include "app/Capture.h"
#include "app/Display.h"
#include "app/EditorWindow.h"
#include "app/EncyclopediaView.h"
#include "app/FileSharing.h"
#include "app/Files.h"
#include "app/Film.h"
#include "app/FilmHand.h"
#include "app/GameFinder.h"
#include "app/KeptFiles.h"
#include "app/LastHost.h"
#include "app/LastMission.h"
#include "app/LiveBackground.h"
#include "app/MenuScript.h"
#include "app/MissionFolders.h"
#include "app/PageInput.h"
#include "app/ReceivedFiles.h"
#include "app/Settings.h"
#include "app/Start.h"
#include "app/StartPlan.h"
#include "app/WindowFlight.h"
#include "data/Debriefing.h"
#include "data/GameText.h"
#include "menu/DebriefingPage.h"
#include "menu/Menu.h"
#include "platform/Platform.h"
#include "render/ui/UiPainter.h"

#include <algorithm>
#include <array>
#include <ctime>
#include <deque>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace reborn::app
{

namespace
{
using ui::Input;

constexpr const char* kTitle = "Su-27 Flanker Reborn " REBORN_VERSION;
constexpr size_t kMostFiles = 4096;
constexpr size_t kMostShapes = 49152;  // the editor's map of a full mission takes the most
constexpr uint64_t kReadAtOnce = 6000; // us of files read between two pictures
constexpr uint64_t kDrawnAgain = 500;  // ms: a picture the system lost is there again by then

void log(const std::string& text)
{
    platform::log(text.c_str());
}

menu::MenuFacts menuFacts(bool touch)
{
    menu::MenuFacts facts;

    facts.touch = touch;
    facts.quit = *platform::sharedFolder() == 0; // the iPad and the iPhone never end a program themselves
    facts.version = REBORN_VERSION;

    const bool desktop = facts.quit;

    facts.settings = {desktop, touch, desktop, desktop};

    return facts;
}

class MenuProgram
{
public:
    MenuProgram(const Options& options, const std::string& logFile) : options_(options), logFile_(logFile)
    {
        canvas_ = std::make_unique<ui::Canvas>(shapes_);
        ui_ = std::make_unique<ui::Ui>(*canvas_, spoken_);
        menu_ = std::make_unique<menu::Menu>(list_, factsNow(platform::touchDevice()));
    }

    ~MenuProgram()
    {
        endFilm();

        if (editor_ != nullptr)
        {
            editor_->keepWork(); // the program ends with it open
        }

        closeWindow();
    }

    MenuProgram(const MenuProgram&) = delete;
    MenuProgram& operator=(const MenuProgram&) = delete;

    int run()
    {
        if (!options_.menuScript.empty() && !readMenuScript(options_.menuScript, script_))
        {
            return 1;
        }

        folders_.game = options_.gameFolder;
        menu_->setNetwork({}, readLastHost(options_), {});
        menu_->setGameFolder(options_.gameFolder);
        menu_->settings().setDefaults(deviceDefaults());
        menu_->settings().setSettings(loadFileSettings(options_));

        if (!platform::touchDevice())
        {
            takeControls();
            menu_->settings().setControls(&controls_);
        }

        if (!userFolder(options_, folders_.player))
        {
            folders_.player.clear(); // said in the log; the game's missions can be flown all the same
        }

        if (!options_.mission.empty() || !options_.play.empty() || !options_.join.empty())
        {
            const int ended = fly(options_, !options_.mission.empty() ? options_.mission
                                            : !options_.play.empty()  ? options_.play
                                                                      : "the game of " + options_.join);

            if (platform::quitAsked())
            {
                return ended;
            }
        }

        for (;;)
        {
            findFiles();
            tellNetwork();

            menu::MenuAction action;
            const Shown shown = show(action);

            if (shown != Shown::Action)
            {
                return shown == Shown::Failed ? 1 : 0;
            }

            if (action.what == menu::MenuAction::What::Quit)
            {
                return 0;
            }

            using What = menu::MenuAction::What;

            if (action.what == What::Editor || action.what == What::Edit || action.what == What::EditCopy)
            {
                edit(action);
                continue;
            }

            if (action.what == What::FlyEdited)
            {
                const int ended = flyEdited();

                if (platform::quitAsked())
                {
                    return ended;
                }

                continue;
            }

            if (action.what == menu::MenuAction::What::Fly || action.what == menu::MenuAction::What::Host ||
                action.what == menu::MenuAction::What::Join)
            {
                const int ended = action.what == menu::MenuAction::What::Fly    ? flyEntry(action.entry)
                                  : action.what == menu::MenuAction::What::Host ? host(action.entry)
                                                                                : join();

                if (platform::quitAsked())
                {
                    return ended;
                }
            }
        }
    }

private:
    enum class Shown
    {
        Action, // the menu's window is closed: do what it asks
        Ended,  // the window was closed by the person, or the script is over
        Failed  // logged
    };

    // ---- the files

    void findFiles()
    {
        menu_->keepChosen();
        findMissions(folders_, list_);

        if (list_.leftOut() != 0)
        {
            log("Missions and tracks not in the list (too many, or their paths too long): " +
                std::to_string(list_.leftOut()));
        }

        menu_->findChosen();
        last_ = readLastMission(options_);

        const std::optional<size_t> entry = last_.path.empty() ? std::nullopt : list_.find(last_.place, last_.path);

        menu_->setLast(entry.value_or(menu::Menu::kNone),
                       entry || last_.path.empty() ? std::string()
                                                   : "The mission flown last is no longer there: " + last_.path);

        if (entry && !found_)
        {
            menu_->choose(*entry); // at the start; later the line he left stays chosen
        }

        found_ = true;

        const std::optional<size_t> recording =
            recorded_.empty() ? std::nullopt : list_.find(menu::MissionPlace::Player, recorded_);

        menu_->setRecording(recording.value_or(menu::Menu::kNone));
        reading_ = true;
    }

    // A part of the files' lines, and the briefing of the entry shown; whether something came.
    bool readFiles()
    {
        bool came = false;

        if (reading_)
        {
            came = readMissions(folders_, list_, kReadAtOnce);
            reading_ = came;
            menu_->listChanged();

            if (!reading_)
            {
                checkLast();
                came = true;
            }
        }

        if (const std::optional<size_t> wanted = menu_->wantedBriefing())
        {
            const menu::MissionEntry& entry = list_.entry(*wanted);
            std::vector<uint8_t> bytes;
            std::string error;
            size_t length = 0;

            if (readWholeFile(missionPath(folders_, entry), bytes, error))
            {
                length = data::missionBriefingText(bytes, entry.summary.kind, briefing_);
            }

            menu_->setBriefing(*wanted, {briefing_.data(), length});
            came = true;
        }

        return came;
    }

    // A mission flown last that cannot be flown any more is not offered.
    void checkLast()
    {
        const std::optional<size_t> entry = last_.path.empty() ? std::nullopt : list_.find(last_.place, last_.path);

        if (entry && !list_.entry(*entry).summary.sound())
        {
            menu_->setLast(menu::Menu::kNone, "The mission flown last cannot be flown: " + last_.path);
        }
    }

    // ---- the flights

    // `notBegun`: the message's title when the flight did not begin. `edited`: the editor's, which then tells of it.
    int fly(const Options& asked, const std::string& file, std::string_view notBegun = "The flight ended with an error",
            bool edited = false)
    {
        // A mission flown (hosted too; one who joins takes the host's): its seed, the time unless given or scripted.
        Options flight = asked;

        if (!flight.mission.empty())
        {
            flight.seed = menuFlightSeed(options_.seedGiven, options_.seed, !options_.menuScript.empty(),
                                         static_cast<uint32_t>(std::time(nullptr)));
            log("The mission's seed: " + std::to_string(flight.seed) + " (--seed flies it so again)");
        }

        if (!flight.mission.empty() && !flight.hosts && !options_.corrections)
        {
            // The original's bugs fixed as the settings say; a network game is the original's unless the option is
            // there, since every computer of it must fly alike.
            flight.corrections = loadSettings(options_).corrections ? data::kAllCorrections : data::Corrections{};

            if (flight.corrections->any())
            {
                log("The original's bugs fixed (the settings' corrections = on)");
            }
        }

        if (flight.play.empty())
        {
            // A flight flown (one joined too): the settings' object detail for the simulation and the pictures alike.
            flight.objectDetail =
                menuFlightObjectDetail(options_.objectDetailGiven, options_.objectDetail, !options_.menuScript.empty(),
                                       loadSettings(options_).objectDetail);
        }

        // Nothing of the menu's scene is there while a flight runs, and no game is looked for.
        endFilm();
        live_.stop();
        encyclopedia_.stop(*menu_);
        finder_.stop();
        sharing_.stop(*menu_);

        if (editor_ != nullptr)
        {
            editor_->dropGl();
        }

        if (!haveWindow())
        {
            return 1;
        }

        takeDrops(false);

        for (const GivenByScript& given : inFlight_)
        {
            giveFiles(given);
        }

        inFlight_.clear();

        FlightNews news;

        menu_->setFlown(nullptr);

        if (flown_ == nullptr)
        {
            flown_ = std::make_unique<menu::FlownFlight>();
        }

        news.notes = &flown_->notes;

        const int ended = runWindowFlight(flight, &display_, &news);

        if (news.renewed && display_.window.isOpen())
        {
            // The context is another one since the flight began: the menu's painter, the one thing of GL it keeps
            // over a flight, is made again in it (its old names are nobody's).
            painter_->destroy();

            if (!makePainter())
            {
                return 1;
            }

            dirty_ = true;
            log("The menu's graphics were made anew");
        }

        menu_->settings().setSettings(loadFileSettings(options_)); // changed in the flight, maybe
        takeControls();
        live_.setSettings(loadSettings(options_));

        if (ended != 0)
        {
            const std::string reason = platform::lastLogLine();
            const std::string_view title = news.began ? "The flight ended with an error" : notBegun;
            const std::string text = file + "\n\n" + reason + (logFile_.empty() ? "" : "\n\nThe log: " + logFile_);

            if (edited)
            {
                editor_->tell(title, text);
            }
            else
            {
                menu_->tell(title, text);
            }
        }
        else if (!news.gameOver.empty())
        {
            menu_->tell("The game is over", news.gameOver);
        }

        if (ended == 0 && debrief(news.debriefing))
        {
            flown_->watched = !flight.play.empty();
            flown_->network = flight.hosts || !flight.join.empty();
            menu_->setFlown(flown_.get());
        }

        return ended;
    }

    // The flight's debriefing put together for its page; false when there is none.
    bool debrief(std::span<const uint8_t> file)
    {
        data::DebriefingReader reader;

        if (!reader.open(file))
        {
            return false;
        }

        std::vector<data::DebriefingEvent> events(reader.eventCount());

        for (size_t i = 0; i < events.size(); ++i)
        {
            events[i] = reader.event(i);
        }

        if (!namesRead_)
        {
            // The names are in the original's editor; without it the page says kinds by their numbers.
            namesRead_ = true;

            std::vector<uint8_t> exe;
            std::string error;

            if (!readWholeFile(pathIn(folders_.game, "SU27.EXE"), exe, error) ||
                !data::readEditorObjects(exe, flown_->names))
            {
                log("The debriefing has no names of objects: " + (error.empty() ? "another SU27.EXE" : error));
            }
        }

        flown_->summary.make(events, &flown_->notes, &flown_->names);

        std::array<char, data::MissionSummary::kMaxTitle> title{};
        const size_t length = data::gameTextToUtf8(reader.title(), data::GameTextLines::One, title);

        flown_->title.clear();
        flown_->title.add({title.data(), length});
        log("Debriefing: " + std::to_string(events.size()) + " events, " +
            std::to_string(flown_->summary.lines().size()) + " lines" +
            (flown_->summary.leftOut() != 0 ? ", no room for " + std::to_string(flown_->summary.leftOut()) : ""));

        return true;
    }

    // What the network's page says of this computer; the address typed there stays.
    void tellNetwork()
    {
        menu_->setNetwork(ownAddress(), menu_->hostAddress(),
                          playerCallsign(options_.callsign, menu_->settings().settings()));
    }

    // A page drawn once, seen while the host is waited for: the wait asks the window's events itself.
    void showWait(const std::string& address)
    {
        menu_->wait("Joining the game at " + address, platform::touchDevice()
                                                          ? "Looking for the host\u2026\nTouch the screen to give up."
                                                          : "Looking for the host\u2026\nEscape or a click gives up.");

        if (haveWindow())
        {
            platform::Window& window = display_.window;
            int32_t width = 0;
            int32_t height = 0;

            window.pixelSize(width, height);
            setArea(window, width, height);
            menu_->setLive(0.0f);
            feed({});
            display_.gl.bindFramebuffer(render::gl::kFramebuffer, display_.gl.windowFramebuffer);
            painter_->draw(canvas_->shapes(), width, height);
            window.swap();
        }

        menu_->waited();
    }

    // This start's options without its own flight.
    Options nextFlight()
    {
        Options flight = options_;

        flight.mission.clear();
        flight.play.clear();
        flight.join.clear();
        flight.hosts = false;
        flight.record.clear();
        flight.trace = nextTrace_;
        nextTrace_.clear();

        return flight;
    }

    // A network game, back on its page after it.
    int host(size_t index)
    {
        const std::string file = missionPath(folders_, list_.entry(index));
        Options flight = nextFlight();

        flight.mission = file;
        flight.hosts = true;

        const int ended = fly(flight, file, "The game was not hosted");

        menu_->open(menu::MenuPage::Network);

        return ended;
    }

    int join()
    {
        Options flight = nextFlight();

        flight.join = menu_->hostAddress();
        keepLastHost(options_, flight.join);
        showWait(flight.join);

        const int ended = fly(flight, "The game at " + flight.join, "The game was not joined");

        menu_->open(menu::MenuPage::Network);

        return ended;
    }

    int flyEntry(size_t index)
    {
        const menu::MissionEntry& entry = list_.entry(index);
        const std::string file = missionPath(folders_, entry);
        Options flight = nextFlight();
        const bool track = entry.summary.kind == data::MissionFileKind::Track;

        (track ? flight.play : flight.mission) = file;
        menu_->choose(index);

        if (track)
        {
            const int ended = fly(flight, file);

            // One watched from the page after its flight comes back there.
            if (ended == 0 && menu_->page() != menu::MenuPage::After)
            {
                menu_->openAfterPlayed();
            }

            return ended;
        }

        keepLastMission(options_, {entry.place, std::string(entry.path())});

        // With the setting on the flight is recorded; its file is named here, so that the menu knows it.
        recorded_.clear();

        std::string path;

        if (loadSettings(options_).record && trackPathFor(options_, file, path))
        {
            flight.record = path;
            recorded_ = "tracks/" + path.substr(path.find_last_of("/\\") + 1);
        }

        const int ended = fly(flight, file);

        if (ended == 0)
        {
            menu_->open(menu::MenuPage::After);
        }

        return ended;
    }

    // ---- the editor

    // Its page shown from the next picture on. One left with work not saved is asked about before another mission.
    void edit(const menu::MenuAction& action)
    {
        using What = menu::MenuAction::What;
        std::string error;

        if (action.what == What::Editor && editor_ != nullptr)
        {
            editing_ = true; // back from a flight
            return;
        }

        editorFrom_ = menu_->page();

        const bool left = EditorWindow::hasLeftWork(folders_);

        editor_ = std::make_unique<EditorWindow>(options_, folders_, copied_);
        editing_ = true;

        bool opened = true;

        if (action.what == What::Editor)
        {
            opened = left && editor_->openLeftWork(error);

            if (left && !opened)
            {
                log(error);
            }

            if (!opened)
            {
                editor_->openNew();
            }

            return;
        }

        if (left)
        {
            // Never thrown away unasked: it is shown first.
            if (editor_->openLeftWork(error))
            {
                editor_->tellLeftWork();
                return;
            }

            log(error);
        }

        const menu::MissionEntry& entry = list_.entry(action.entry);

        menu_->choose(action.entry);
        opened = editor_->open(missionPath(folders_, entry), action.what == What::Edit, error);

        if (!opened)
        {
            log(error);
            closeEditor();
            menu_->tell("The mission cannot be opened", error);
        }
    }

    void closeEditor()
    {
        editing_ = false;
        editor_.reset();
        menu_->leaveEditor(editorFrom_); // it may have been flown meanwhile: the menu is then at another page
        menu_->settings().setSettings(loadFileSettings(options_)); // the map's view may be another
    }

    int flyEdited()
    {
        Options flight = nextFlight();

        flight.mission = editor_->flightFile();
        recorded_.clear();

        std::string path;

        if (loadSettings(options_).record && trackPathFor(options_, flight.mission, path))
        {
            flight.record = path;
            recorded_ = "tracks/" + path.substr(path.find_last_of("/\\") + 1);
        }

        editing_ = false;

        const int ended = fly(flight, flight.mission, "The flight ended with an error", true);

        if (ended == 0)
        {
            menu_->openAfterEdited(editor_->title());
        }
        else
        {
            editing_ = true; // where the reason is told
        }

        return ended;
    }

    void deleteEntry(size_t index)
    {
        const menu::MissionEntry& entry = list_.entry(index);
        const std::string file = missionPath(folders_, entry);

        if (entry.place != menu::MissionPlace::Player)
        {
            return; // the game's own files are never deleted
        }

        const bool track = entry.summary.kind == data::MissionFileKind::Track;

        if (platform::removeFile(file.c_str()))
        {
            log("Deleted " + file);
        }
        else
        {
            const std::string reason = platform::lastError();

            log(file + ": cannot be deleted (" + reason + ")");
            menu_->tell(track ? "The recording was not deleted" : "The mission was not deleted",
                        file + "\n\n" + reason);
        }

        findFiles();
    }

    // A script's menu has the system's window for sharing only when it asks: no test opens one on somebody's screen.
    menu::MenuFacts factsNow(bool touch) const
    {
        menu::MenuFacts facts = menuFacts(touch || pocket_);

        if (pocket_)
        {
            // As the player on Symbian has them.
            facts.pocket = true;
            facts.editor = false;
            facts.network = false;
            facts.share = false;
            facts.settings = {};
            facts.settings.fullscreen = false;
            facts.settings.touch = true;
            facts.settings.joystick = false;
            facts.settings.gameFolder = false;
            facts.settings.editor = false;
            facts.settings.corrections = false;
            facts.settings.modern = false;
            facts.settings.smallChip = true;
            facts.settings.controls = false;
            facts.settings.network = false;

            return facts;
        }

        if (systemShare_)
        {
            facts.shareWays = platform::shareWays();
        }

        return facts;
    }

    // The system's own window with the file of the page SHARE.
    void shareBySystem(platform::Window& window)
    {
        const ui::Box from = ui_->inPixels(menu_->sharePage().systemBox());

        if (window.shareFile(sharedPath_.c_str(), std::string(menu_->sharePage().file().title.text()).c_str(),
                             {from.x, from.y, from.w, from.h}))
        {
            log("The system's window for sharing: " + sharedPath_);
            return;
        }

        const std::string error = platform::lastError();

        log("The system's window for sharing cannot be shown: " + error);
        menu_->tell("The system\u2019s sharing did not open", error);
    }

    // The page SHARE opened with the player's own file, or the reason why this one is not shared.
    void share(size_t index)
    {
        const menu::MissionEntry& entry = list_.entry(index);

        if (entry.place != menu::MissionPlace::Player)
        {
            return; // the game's own files are never given on
        }

        const Refusal refused = openShare(missionPath(folders_, entry), entry.summary.kind, false);

        if (!refused.title.empty())
        {
            menu_->tell(refused.title, refused.text);
        }
    }

    // The editor's mission as it was saved last. The editor stays open as it is under the page, which leads back.
    void shareEdited()
    {
        editor_->keepWork();

        const Refusal refused = openShare(editor_->savedFile(), data::MissionFileKind::Mission, true);

        if (!refused.title.empty())
        {
            editor_->tell(refused.title, refused.text);
            return;
        }

        editing_ = false;
    }

    // One of the player's own files on the page SHARE, or why it is not given on.
    struct Refusal
    {
        std::string title;
        std::string text;
    };

    Refusal openShare(const std::string& path, data::MissionFileKind kind, bool fromEditor)
    {
        const std::string kNot = "It cannot be shared";
        std::vector<uint8_t> bytes;
        std::string error;

        if (!readWholeFile(path, bytes, error))
        {
            log(error);
            return {kNot, error};
        }

        menu::MissionEntry entry; // the list's own may not be read yet, and has no line for one saved just now

        entry.place = menu::MissionPlace::Player;
        entry.summary = data::summariseMission(bytes, kind);
        entry.read = true;

        if (!entry.summary.sound())
        {
            return {kNot, std::string(data::missionSummaryProblem(entry.summary))};
        }

        if (bytes.size() > data::kMostSharedBytes)
        {
            return {kNot, "It is larger than " + std::to_string(data::kMostSharedBytes / 1024 / 1024) + " MB."};
        }

        const std::string games = sameAsGames(folders_, list_, entry, bytes);

        if (!games.empty())
        {
            return {"This one is the game\u2019s",
                    "It is the same as " + games +
                        ", which every player of the game has.\n\nChanged in the editor and saved it is yours to "
                        "share."};
        }

        const std::string name = path.substr(path.find_last_of("/\\") + 1);
        menu::ShareFile file;

        file.kind = kind;
        file.title.add(entry.summary.title().empty() ? std::string_view(name).substr(0, name.rfind('.'))
                                                     : entry.summary.title());
        file.name.add(name);
        file.size = static_cast<uint32_t>(bytes.size());
        sharedPath_ = path;
        menu_->openShare(file, fromEditor);
        sharing_.hold(std::move(bytes));

        return {};
    }

    // A turn of the sharing; what was kept is in the list before the person is told.
    bool shareOn(bool seen)
    {
        const std::string_view callsign = playerCallsign(options_.callsign, menu_->settings().settings());

        // A script's menu is found only when it says where: no test opens a port to the network.
        const bool listens =
            menu_->settings().settings().sharing && (options_.menuScript.empty() || !options_.netAddress.empty());
        const bool changed = sharing_.look({!editing_, listens, seen, callsign, folders_.player}, options_, *menu_);

        if (sharing_.takeKept())
        {
            findFiles();
        }

        return changed;
    }

    // Files dropped onto the window are for the menu alone: in a flight and in the editor nothing happens to them.
    void takeDrops(bool takes)
    {
        if (takes != takesDrops_)
        {
            takesDrops_ = takes;
            display_.window.takeDrops(takes);
        }
    }

    // What the system gave is asked about once the list is read, so that a file already there is known.
    bool receiveOn()
    {
        takeDrops(!editing_);
        return !editing_ && !reading_ && received_.look(folders_, list_, *menu_);
    }

    // A script's files given as the system gives them: "|" between their paths.
    struct GivenByScript
    {
        std::string paths;
        bool dropped = false;
    };

    void giveFiles(const GivenByScript& given)
    {
        for (size_t at = 0; at <= given.paths.size();)
        {
            const size_t end = std::min(given.paths.find('|', at), given.paths.size());

            display_.window.giveFile(given.paths.substr(at, end - at).c_str(), given.dropped);
            at = end + 1;
        }
    }

    // Each setting changed is written at once, a slider's when it is let go.
    void keepChanged(platform::Window& window)
    {
        if (ui_->holding())
        {
            return;
        }

        if (controls_.takeChanged())
        {
            std::string error;

            if (!keepControls(options_, controls_.controls(), error))
            {
                log("The controls are not kept: " + error);
                menu_->tell("The controls were not kept", error);
            }
        }

        const std::span<const std::string_view> names = menu_->settings().takeChanged();

        if (names.empty())
        {
            return;
        }

        const data::ProgramSettings& settings = menu_->settings().settings();
        std::string error;

        if (!keepSettings(options_, settings, names, error))
        {
            log("The settings are not kept: " + error);
            menu_->tell("The setting was not kept", error);
        }

        live_.setSettings(loadSettings(options_)); // seen behind the page; the window's samples at the next flight

        for (const std::string_view name : names)
        {
            if (name == "callsign")
            {
                tellNetwork();
            }

            if (name == "joystick" || name == "gamepad" || name == "joystick-invert")
            {
                controls_.setUsualAxes(usualAxes(settings));
                startDevices(settings);
            }

            if (name == "fullscreen" && !options_.hiddenWindow)
            {
                window.setFullscreen(settings.fullscreen);
            }
        }
    }

    void chooseGame()
    {
        std::string folder = std::move(nextFolder_);

        nextFolder_.clear();

        if (folder.empty())
        {
            Dialogs dialogs;

            if (dialogs.askFolder("The folder of Su-27 Flanker SCE 1.5", options_.gameFolder, folder) !=
                platform::DialogAnswer::Chosen)
            {
                return;
            }
        }

        std::string problems;

        if (!checkGame(folder, problems))
        {
            menu_->tell("This is not the game", folder + "\n\n" + problems);
            return;
        }

        data::ProgramSettings settings = menu_->settings().settings();
        std::string error;

        if (!settings.setGameFolder(folder) || !keepSettings(options_, settings, {"game"}, error))
        {
            menu_->tell("The folder was not kept", folder + "\n\n" + error);
            return;
        }

        menu_->settings().setSettings(settings);
        menu_->setGameFolder(folder);
        options_.gameFolder = folder;
        folders_.game = folder;
        encyclopedia_.stop(*menu_);
        findFiles();
    }

    // ---- the window

    // The one window of the menu and its flights, opened when there is none yet or the settings ask for another one
    // (its samples); false logged.
    bool haveWindow()
    {
        const data::ProgramSettings settings = loadSettings(options_);
        platform::WindowSettings window = flightWindow(options_, settings);

        if (display_.window.isOpen() && window.samples == samplesAsked_)
        {
            return true;
        }

        window.fullscreen =
            !window.hidden && (display_.window.isOpen() ? display_.window.fullscreen() : window.fullscreen);
        closeWindow();
        window.title = kTitle;

        if (!display_.open(window, false))
        {
            return false;
        }

        samplesAsked_ = window.samples;
        painter_ = std::make_unique<render::ui::UiPainter>();

        if (!makePainter())
        {
            closeWindow();
            return false;
        }

        return true;
    }

    bool makePainter()
    {
        std::array<char, 1024> shaderLog{};

        if (!painter_->create(display_.gl, shaderLog.data(), shaderLog.size()))
        {
            log(std::string("The menu cannot be drawn: ") + shaderLog.data());
            return false;
        }

        return true;
    }

    // The system took the window's context and gave an empty one (Android): all of the old given back, then all made.
    bool renewGl()
    {
        live_.dropGl();
        encyclopedia_.dropGl();

        if (editor_ != nullptr)
        {
            editor_->dropGl();
        }

        painter_->destroy();

        if (!display_.renew(false) || !makePainter())
        {
            return false;
        }

        live_.makeGl(display_.gl);
        dirty_ = true;
        log("The graphics were made anew");

        return true;
    }

    void closeWindow()
    {
        live_.stop();
        encyclopedia_.dropGl();

        if (editor_ != nullptr)
        {
            editor_->dropGl();
        }

        if (painter_ != nullptr)
        {
            painter_->destroy();
            painter_.reset();
        }

        takeDrops(false); // the next one opens so
        display_.close();
    }

    Shown show(menu::MenuAction& action)
    {
        if (!haveWindow())
        {
            return Shown::Failed;
        }

        const data::ProgramSettings settings = loadSettings(options_);
        platform::WindowSettings window;

        window.title = kTitle;
        display_.takeOver(window, false);

        if (options_.menuScript.empty() && settings.menuLive && !editing_)
        {
            live_.start(options_, settings);
        }

        startDevices(settings);

        const Shown shown = loop(display_, *painter_, action);

        stopDevices();
        display_.window.stopText();

        return shown;
    }

    // The gamepad for the pages, every device for the page of the controls; none with a hidden window (the tests').
    void startDevices(const data::ProgramSettings& settings)
    {
        stopDevices();

        const bool pads = settings.gamepad == data::GamepadSetting::On;

        if (!options_.hiddenWindow && (pads || settings.joystick != data::JoystickSetting::Off))
        {
            devicesOn_ = platform::startJoysticks(pads);
            gamepadOn_ = devicesOn_ && pads;
        }

        platform::GamepadState pad;

        platform::gamepadState(pad);
        page_.startGamepad(pad); // a button still held from the flight presses nothing
    }

    void stopDevices()
    {
        if (devicesOn_)
        {
            platform::stopJoysticks();
        }

        devicesOn_ = false;
        gamepadOn_ = false;
    }

    bool showsControls() const
    {
        return !editing_ && menu_->page() == menu::MenuPage::Settings && menu_->settings().showsControls();
    }

    void takeControls()
    {
        data::Controls controls;

        loadControls(options_, controls);
        controls_.setControls(controls);
        controls_.setUsualAxes(usualAxes(menu_->settings().settings()));
    }

    // The devices as they are now for the page of the controls, and what its keys write.
    void readDevices()
    {
        if (!showsControls())
        {
            lettersRead_ = false;
            controls_.close();

            return;
        }

        if (!lettersRead_)
        {
            lettersRead_ = true; // the layout may have changed since the page was here last
            controls_.setLetters(keyLetters());
        }

        if (scriptedDevice_)
        {
            sweep_.give(*scriptedDevice_, platform::microseconds());
        }

        const data::DeviceState* const scripted = scriptedDevice_ ? &*scriptedDevice_ : nullptr;

        dirty_ = controls_.setDevices(scripted != nullptr ? std::span<const data::DeviceState>(scripted, 1)
                                      : devicesOn_        ? devices_.read()
                                                          : std::span<const data::DeviceState>()) ||
                 dirty_;
    }

    // A key while the page of the controls waits for one: it is that, not the page's.
    bool keyForControls(const platform::Event& event)
    {
        const bool down = event.type == platform::EventType::KeyDown;

        if (!controls_.waitsForKey() || (!down && event.type != platform::EventType::KeyUp))
        {
            return false;
        }

        page_.read(event, false); // it goes on knowing whether Shift is held
        controls_.key(event.scanCode, down, event.repeat);
        dirty_ = true;

        return true;
    }

    void setArea(const platform::Window& window, int32_t width, int32_t height)
    {
        if (pocket_)
        {
            setArea({640.0f, 360.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f});
            return;
        }

        if (film_.isOpen())
        {
            setArea({static_cast<float>(film_.width()), static_cast<float>(film_.height()), film_.scale(), 0.0f, 0.0f,
                     0.0f, 0.0f});

            return;
        }

        const platform::WindowEdges edges = window.safeEdges();

        setArea({static_cast<float>(width), static_cast<float>(height), window.displayScale(), edges.left, edges.top,
                 edges.right, edges.bottom});
    }

    void setArea(const ui::Area& area)
    {
        if (editing_)
        {
            editor_->setArea(*ui_, area);
        }
        else
        {
            menu_->setArea(*ui_, area);
        }
    }

    bool showsEncyclopedia() const
    {
        return !editing_ && menu_->page() == menu::MenuPage::Encyclopedia;
    }

    // The live background is seen: else its scene rests.
    bool showsLive() const
    {
        return !editing_ && !showsEncyclopedia();
    }

    // The page built last, with what lies under it; the encyclopedia's model lies between two of its layers.
    void drawPage(render::ui::UiPainter& painter, int32_t width, int32_t height, int32_t depthBits, int32_t stencilBits,
                  bool whole = false)
    {
        const std::span<const ui::Shape> shapes = canvas_->shapes();
        const menu::ModelShown model = showsEncyclopedia() ? menu_->model() : menu::ModelShown{};

        if (!showsEncyclopedia())
        {
            drawUnder(width, height, depthBits, stencilBits, whole);
        }

        const size_t under = model.kind != 0 ? model.under : shapes.size();

        painter.draw(shapes.first(under), width, height);

        if (model.kind != 0)
        {
            encyclopedia_.draw(display_.gl, *ui_, model, width, height, stencilBits);
            painter.draw(shapes.subspan(under), width, height);
        }
    }

    // What lies under the page: the editor's ground, or the menu's scene.
    void drawUnder(int32_t width, int32_t height, int32_t depthBits, int32_t stencilBits, bool whole = false)
    {
        if (editing_)
        {
            editor_->draw(display_.gl, *ui_, width, height, whole);
        }
        else
        {
            live_.draw(width, height, room(), depthBits, stencilBits, whole);
        }
    }

    LiveBackground::Room room() const
    {
        const ui::Box box = menu_->room(*ui_);
        LiveBackground::Room room;
        float y = 0.0f;

        ui_->toPixels(box.x, box.y, room.left, y);
        ui_->toPixels(box.right(), box.y, room.right, y);

        return room;
    }

    // The page built for one input; what it asks for is kept until it is done.
    void feed(const Input& input)
    {
        ui_->begin(input, platform::milliseconds());

        menu::MenuAction action;

        if (editing_)
        {
            editor_->build(*ui_, touchPage_);
        }
        else
        {
            action = tried_.empty() ? menu_->build(*ui_) : tryText();
        }

        ui_->end();

        if (action.what != menu::MenuAction::What::Nothing && action_.what == menu::MenuAction::What::Nothing)
        {
            action_ = action;
        }

        dirty_ = true;
    }

    // The long text of a script's `write`: the field alone, as the editor will have it.
    menu::MenuAction tryText()
    {
        const ui::Box all{12.0f, 12.0f, ui_->width() - 24.0f, ui_->height() - 24.0f};

        ui_->textArea("text", all, tried_, triedLength_, "Write here");

        return {};
    }

    void feed(Input::Kind kind)
    {
        Input input;

        input.kind = kind;
        feed(input);
    }

    Shown loop(Display& display, render::ui::UiPainter& painter, menu::MenuAction& action)
    {
        platform::Window& window = display.window;

        action_ = {};
        dirty_ = true;

        uint64_t drawn = 0;
        int32_t width = 0;
        int32_t height = 0;

        for (;;)
        {
            if (hand_.on())
            {
                hand_.step(film_.us(), made_);
            }

            int32_t nowWidth = 0;
            int32_t nowHeight = 0;

            window.pixelSize(nowWidth, nowHeight);
            dirty_ = dirty_ || nowWidth != width || nowHeight != height;
            width = nowWidth;
            height = nowHeight;
            setArea(window, width, height);

            if (!readEvents(window))
            {
                return Shown::Ended;
            }

            if (window.contextRenewed() && !renewGl())
            {
                return Shown::Failed;
            }

            readDevices();

            if (gamepadOn_)
            {
                readGamepad();
            }

            dirty_ = readFiles() || dirty_;

            const bool inView = options_.hiddenWindow || window.seen();

            dirty_ = finder_.look(!editing_ && menu_->page() == menu::MenuPage::Network, inView, options_,
                                  menu_->hostAddress(), *menu_) ||
                     dirty_;

            if (finder_.takeNewAddresses())
            {
                tellNetwork();
                dirty_ = true;
            }

            dirty_ = shareOn(inView) || dirty_;
            dirty_ = receiveOn() || dirty_;

            if (editing_)
            {
                dirty_ = editor_->refresh(platform::milliseconds()) || dirty_;

                const EditorWindow::Asks asks = editor_->takeAsks();

                if (asks == EditorWindow::Asks::Fly)
                {
                    action.what = menu::MenuAction::What::FlyEdited;
                    return Shown::Action;
                }

                if (asks == EditorWindow::Asks::Leave)
                {
                    closeEditor();
                    action = {};

                    return Shown::Action; // the menu anew, with what was saved in its list
                }

                if (asks == EditorWindow::Asks::Show)
                {
                    // It stays open as it is under the encyclopedia, whose button leads back.
                    editor_->keepWork();
                    editing_ = false;
                    menu_->openEncyclopedia(editor_->shownKind());
                    setArea(window, width, height);
                    dirty_ = true;
                }

                if (asks == EditorWindow::Asks::Share)
                {
                    shareEdited();
                    setArea(window, width, height);
                    dirty_ = true;
                }
            }

            if (showsEncyclopedia())
            {
                dirty_ = encyclopedia_.refresh(folders_.game, *menu_) || dirty_;
            }

            filmWaits_ = false;

            if (!options_.menuScript.empty() && platform::milliseconds() >= pausedTo_ && !hand_.busy() &&
                action_.what == menu::MenuAction::What::Nothing)
            {
                feed({}); // the page as it is now, so that its elements and words are known

                const std::optional<Shown> ended = scriptStep(display, painter);

                if (ended)
                {
                    return *ended;
                }
            }

            if (film_.isOpen())
            {
                if (filmWaits_)
                {
                    platform::sleep(2); // what is read from the disk meanwhile is no part of the film
                }
                else if (action_.what == menu::MenuAction::What::Nothing && !filmTick(display, painter))
                {
                    return Shown::Failed;
                }

                keepChanged(window);

                if (doHere(action_, window))
                {
                    action_ = {};
                }

                if (action_.what != menu::MenuAction::What::Nothing)
                {
                    action = action_;
                    return Shown::Action;
                }

                continue;
            }

            const uint64_t now = platform::milliseconds();

            // Nothing is drawn for a window nobody sees, and the scene in it stands still.
            const bool seen = options_.hiddenWindow || window.seen();

            dirty_ = (seen && showsLive() && live_.refresh(display.gl, now)) || dirty_;

            if (seen && action_.what == menu::MenuAction::What::Nothing &&
                (dirty_ || ui_->moving() || now - drawn >= kDrawnAgain))
            {
                const uint64_t from = platform::microseconds();

                menu_->setLive(live_.shown(now));
                feed({});
                dirty_ = false;
                display.gl.bindFramebuffer(render::gl::kFramebuffer, display.gl.windowFramebuffer);
                drawPage(painter, width, height, window.depthBits(), window.stencilBits());
                window.swap();

                if (showsLive())
                {
                    live_.tookUs(platform::microseconds() - from);
                }

                drawn = now;
                typeInto(window);
            }
            else
            {
                platform::sleep(5);
            }

            keepChanged(window);

            if (doHere(action_, window))
            {
                action_ = {};
                dirty_ = true;
            }

            if (action_.what != menu::MenuAction::What::Nothing)
            {
                action = action_;
                return Shown::Action;
            }
        }
    }

    // What the menu asks for that needs no other page or window of the application's; false for anything else.
    bool doHere(const menu::MenuAction& action, platform::Window& window)
    {
        using What = menu::MenuAction::What;

        switch (action.what)
        {
        case What::Delete:
            deleteEntry(action.entry);
            return true;

        case What::ChooseGame:
            chooseGame();
            return true;

        case What::Share:
            share(action.entry);
            return true;

        case What::Sharing:
            if (action.ask == menu::ShareAsk::System)
            {
                shareBySystem(window);
            }
            else if (received_.asks())
            {
                if (received_.take(action.ask, folders_.player, *menu_))
                {
                    findFiles(); // what was kept is in the list before the person is told
                }
            }
            else
            {
                sharing_.take(action.ask, *menu_);
            }

            return true;

        default:
            return false;
        }
    }

    // The system's keyboard and its words follow the field typed into; what a field copied goes onto the clipboard.
    void typeInto(platform::Window& window)
    {
        ui::Box place;
        float caret = 0.0f;
        const bool typing = ui_->typing(place, caret);

        if (typing && fieldOpen_ && !window.textStarted())
        {
            // The person closed the system's keyboard (Android's "back", the iPad's key for it): with the field
            // still typed into it would come again at once.
            ui_->leaveField();
            fieldOpen_ = false;
            dirty_ = true;
        }
        else if (typing)
        {
            if (!window.textStarted() || !(place == fieldPlace_) || caret != fieldCaret_)
            {
                fieldOpen_ =
                    window.startText({ui_->typingLines() ? platform::TextKind::Lines : platform::TextKind::Line,
                                      place.x, place.y, place.w, place.h, caret});
                fieldPlace_ = place;
                fieldCaret_ = caret;
            }
        }
        else
        {
            fieldOpen_ = false;

            if (window.textStarted())
            {
                window.stopText();
            }
        }

        const std::string_view copied = ui_->takeCopied();

        if (!copied.empty())
        {
            platform::copyText(copied.data());
        }

        if (ui_->takePaste())
        {
            Input input;

            input.kind = Input::Kind::Text;
            input.text = platform::clipboardText();
            feed(input);
        }
    }

    bool nextEvent(platform::Event& event)
    {
        if (made_.empty())
        {
            return platform::pollEvent(event);
        }

        event = made_.front();
        made_.pop_front();

        return true;
    }

    // Two fingers put on the editor's map or the encyclopedia's model, moved apart (or together) and lifted, by the way
    // the system's own come.
    void pinch(float times)
    {
        using Type = platform::EventType;

        const auto add = [this](Type type, uint64_t finger, float away)
        {
            platform::Event event;

            event.type = type;
            event.finger = finger;
            ui_->toPixels(ui_->width() * 0.4f + (finger == 1 ? -away : away), ui_->height() * 0.5f, event.x, event.y);
            made_.push_back(event);
        };

        constexpr float kAway = 60.0f; // from the middle, in points

        add(Type::FingerDown, 1, kAway);
        add(Type::FingerDown, 2, kAway);

        for (int step = 1; step <= 4; ++step)
        {
            const float away = kAway * (1.0f + (times - 1.0f) * static_cast<float>(step) / 4.0f);

            add(Type::FingerMotion, 1, away);
            add(Type::FingerMotion, 2, away);
        }

        add(Type::FingerUp, 2, kAway * times);
        add(Type::FingerUp, 1, kAway * times);
    }

    // False: the window was closed.
    bool readEvents(platform::Window& window)
    {
        // Moves in a row are one: the page is built for the last.
        std::optional<Input> move;

        const auto send = [&](const Input& input)
        {
            if (move)
            {
                feed(*move);
                move.reset();
            }

            feed(input);
        };

        platform::Event event;

        while (nextEvent(event))
        {
            if (editing_)
            {
                if (move)
                {
                    feed(*move); // what follows is laid upon it
                    move.reset();
                }

                bool cancel = false;
                const bool taken = editor_->event(event, *ui_, cancel);

                if (cancel)
                {
                    page_.forgetFinger();
                    feed(Input::Kind::Cancel);
                }

                dirty_ = dirty_ || taken;

                if (taken)
                {
                    continue;
                }
            }
            else
            {
                bool cancel = false;
                const bool taken = encyclopedia_.event(event, *ui_, *menu_, cancel);

                if (cancel)
                {
                    move.reset();
                    page_.forgetFinger();
                    feed(Input::Kind::Cancel);
                }

                if (taken)
                {
                    dirty_ = true;
                    continue;
                }
            }

            if (keyForControls(event))
            {
                continue;
            }

            switch (event.type)
            {
            case platform::EventType::Quit:
                return false;

            case platform::EventType::Text:
            {
                Input input;

                input.kind = Input::Kind::Text;
                input.text = event.text.data();
                send(input);

                break;
            }

            case platform::EventType::Edit:
            {
                Input input;

                input.kind = event.edit == platform::EditCommand::Copy        ? Input::Kind::Copy
                             : event.edit == platform::EditCommand::Cut       ? Input::Kind::Cut
                             : event.edit == platform::EditCommand::SelectAll ? Input::Kind::SelectAll
                             : event.edit == platform::EditCommand::Paste     ? Input::Kind::Text
                                                                              : Input::Kind::None;

                if (input.kind == Input::Kind::Text)
                {
                    input.text = platform::clipboardText();
                }

                send(input);

                break;
            }

            default:
                if (const std::optional<Input> input = page_.read(event, window.textStarted()))
                {
                    if (input->kind == Input::Kind::Move)
                    {
                        move = input;
                    }
                    else
                    {
                        send(*input);
                    }
                }

                break;
            }

            if (action_.what != menu::MenuAction::What::Nothing)
            {
                return true;
            }
        }

        if (move)
        {
            feed(*move);
        }

        return true;
    }

    // The encyclopedia's model by the right stick and the triggers, as fast as the picture goes on.
    void turnByGamepad(const platform::GamepadState& pad)
    {
        constexpr float kPointsASecond = 420.0f;
        constexpr float kTimesASecond = 1.6f;
        const uint64_t now = platform::milliseconds();
        const float seconds = static_cast<float>(now - padTurned_ < 100 ? now - padTurned_ : 0) / 1000.0f;

        padTurned_ = now;

        const auto pushed = [](int16_t value)
        {
            constexpr float kStill = 0.18f; // a stick let go never lies quite in its middle
            const float share = static_cast<float>(value) / 32767.0f;

            return share > kStill    ? (share - kStill) / (1.0f - kStill)
                   : share < -kStill ? (share + kStill) / (1.0f - kStill)
                                     : 0.0f;
        };

        const float across = pushed(pad.rightX);
        const float down = pushed(pad.rightY);
        const float nearer = pushed(pad.rightTrigger) - pushed(pad.leftTrigger);

        if (across != 0.0f || down != 0.0f || nearer != 0.0f)
        {
            const float by = 1.0f + kTimesASecond * seconds * (nearer < 0.0f ? -nearer : nearer);

            menu_->turnModel(across * kPointsASecond * seconds, down * kPointsASecond * seconds,
                             nearer < 0.0f ? 1.0f / by : by);
            dirty_ = true;
        }
    }

    void readGamepad()
    {
        platform::GamepadState pad;

        platform::gamepadState(pad);

        if (controls_.waitsForDevice())
        {
            page_.startGamepad(pad); // what is pressed now is what the page waits for
            return;
        }

        if (pad.connected && showsEncyclopedia() && menu_->model().kind != 0)
        {
            turnByGamepad(pad);
        }

        page_.gamepad(pad, platform::milliseconds(), [this](const Input& input) { feed(input); });
    }

    // ---- the script

    // Its next line done; a value: the menu ends.
    std::optional<Shown> scriptStep(Display& display, render::ui::UiPainter& painter)
    {
        using What = MenuScriptLine::What;

        if (scriptAt_ >= script_.size())
        {
            return Shown::Ended;
        }

        const MenuScriptLine& line = script_[scriptAt_];

        const auto failed = [&](const std::string& why)
        {
            log(options_.menuScript + ": line " + std::to_string(line.number) + ": " + why + "\nThe page:\n" +
                std::string(ui_->spoken()));

            return Shown::Failed;
        };

        if (line.what == What::Wait &&
            (reading_ || (!editing_ && menu_->wantedBriefing()) || (editing_ && !editor_->ready()) ||
             (showsEncyclopedia() && !encyclopedia_.ready())))
        {
            filmWaits_ = true;
            return std::nullopt;
        }

        const bool has = ui_->spoken().find(line.text) != std::string_view::npos;

        if (line.what == What::Until && !has)
        {
            const uint64_t now = platform::milliseconds();

            untilFrom_ = untilFrom_ == 0 ? now : untilFrom_;

            return now - untilFrom_ < kUntilMost
                       ? std::nullopt
                       : std::optional<Shown>(failed("the page never had \"" + line.text + "\""));
        }

        untilFrom_ = 0;
        ++scriptAt_;

        switch (line.what)
        {
        case What::Wait:
        case What::Until:
            break;

        case What::Drop:
        case What::Open:
            giveFiles({line.text, line.what == What::Drop});
            break;

        case What::DropInFlight:
        case What::OpenInFlight:
            inFlight_.push_back({line.text, line.what == What::DropInFlight});
            break;

        case What::System:
            systemShare_ = true;
            menu_->setFacts(factsNow(platform::touchDevice()));
            break;

        case What::Pocket:
            pocket_ = true;
            menu_->setFacts(factsNow(true));
            break;

        case What::Renew:
            // A new context in truth, as the system gives one on Android.
            if (!display_.window.remakeContext() || !display_.window.contextRenewed() || !renewGl())
            {
                return failed("the graphics cannot be made anew");
            }

            break;

        case What::Film:
        {
            std::string why;

            if (!film_.open(line.text, why))
            {
                return failed(why);
            }

            hand_.start(static_cast<float>(film_.width()), static_cast<float>(film_.height()), film_.scale());
            setArea(display.window, film_.width(), film_.height());
            feed({});

            break;
        }

        case What::FilmEnd:
            if (!endFilm())
            {
                return Shown::Failed;
            }

            break;

        case What::Aim:
        case What::Stroke:
        case What::Wheel:
        case What::Label:
        case What::Note:
        case What::Pointer:
        {
            std::string why;

            if (!filmWord(line, hand_, *ui_, why))
            {
                return failed(why);
            }

            break;
        }

        case What::Sweep:
            if (!scriptedDevice_ || !sweep_.begin(line.text, platform::microseconds()))
            {
                return failed("sweep takes axis<n> <from %> <to %> <ms>, after a device");
            }

            break;

        case What::Editor:
        {
            std::string why = "the editor is not open";

            if (editing_ && hand_.on() && line.text.compare(0, 4, "look") != 0)
            {
                std::array<float, 4> at{};
                bool drags = false;

                if (!editor_->scriptPlace(line.text, *ui_, at, drags, why))
                {
                    return failed(why);
                }

                if (drags)
                {
                    hand_.drag(at[0], at[1], at[2], at[3]);
                }
                else
                {
                    hand_.click(at[0], at[1]);
                }

                break;
            }

            if (!editing_ || !editor_->script(line.text, *ui_, [this](const Input& input) { feed(input); }, why))
            {
                return failed(why);
            }

            break;
        }

        case What::Pinch:
            pinch(line.scale);
            break;

        case What::Tap:
        case What::Finger:
        {
            Input input;

            input.finger = line.what == What::Finger;

            if (!elementPlace(line.text, *ui_, input.x, input.y))
            {
                return failed("nothing to press named " + line.text);
            }

            if (hand_.on())
            {
                hand_.click(input.x, input.y);
                break;
            }

            for (const Input::Kind kind : {Input::Kind::Move, Input::Kind::Down, Input::Kind::Up})
            {
                input.kind = kind;
                feed(input);
            }

            break;
        }

        case What::Key:
        {
            if (hand_.on())
            {
                hand_.label(keyLabel(line.text));
            }

            const std::optional<PageInput::Place> place = PageInput::placeNamed(line.text);

            if (controls_.waitsForKey())
            {
                const uint16_t scan = place && place->scan != 0 ? place->scan : data::keyPlaceOf(line.text);

                if (scan == 0)
                {
                    return failed("no key named " + line.text);
                }

                controls_.key(scan, true, false);
                controls_.key(scan, false, false);

                break;
            }

            const std::optional<Input> input = place ? page_.key(place->key, place->scan, false, false) : std::nullopt;

            if (!input)
            {
                return failed("no key named " + line.text);
            }

            feed(*input);

            break;
        }

        case What::Device:
        {
            std::vector<DeviceEntry> entries;
            std::string wrong;

            if (!readDeviceScript(line.text, entries, wrong))
            {
                return failed("no control of the script's joystick: " + wrong);
            }

            scriptedDevice_ = scriptedDevice(entries, 0);

            if (hand_.on())
            {
                scriptedDevice_->name = "Joystick"; // as a real one is shown
            }

            readDevices();

            break;
        }

        case What::Type:
        {
            if (hand_.on())
            {
                hand_.type(line.text);
                break;
            }

            Input input;

            input.kind = Input::Kind::Text;
            input.text = line.text;
            feed(input);

            break;
        }

        case What::Expect:
            if (!has)
            {
                return failed("the page has not \"" + line.text + "\"");
            }

            break;

        case What::Lacks:
            if (has)
            {
                return failed("the page has \"" + line.text + "\"");
            }

            break;

        case What::Shot:
            if (!shot(display, painter, line))
            {
                return Shown::Failed;
            }

            break;

        case What::Live:
            live_.stop();
            live_.start(options_, loadSettings(options_), line.width);
            live_.wait();
            live_.refresh(display.gl, platform::milliseconds());
            break;

        case What::Folder:
            nextFolder_ = line.text;
            break;

        case What::Trace:
            nextTrace_ = line.text;
            break;

        case What::Remove:
            if (!platform::removeFile(line.text.c_str()))
            {
                return failed(line.text + ": " + platform::lastError());
            }

            break;

        case What::Pause:
            pausedTo_ = platform::milliseconds() + static_cast<uint64_t>(line.width);
            break;

        case What::Write:
        {
            std::string text;

            for (int i = 1; text.size() < 8000; ++i)
            {
                text += "Paragraph " + std::to_string(i) +
                        ". The flight takes off at noon, climbs over the coast and turns north; the second pair keeps "
                        "low until the river, then joins it above the bridge.\n";
            }

            triedLength_ = 8000;
            tried_.assign(text.begin(), text.begin() + 8000);
            tried_.resize(16000);

            break;
        }

        case What::Quit:
            return Shown::Ended;
        }

        return std::nullopt;
    }

    // A tick of the film's clock: its picture, when it is one of those written, and the clock put on.
    bool filmTick(Display& display, render::ui::UiPainter& painter)
    {
        const uint64_t now = platform::milliseconds();

        if (showsLive())
        {
            live_.refresh(display.gl, now);
        }

        if (film_.wanted())
        {
            menu_->setLive(live_.shown(now));
            feed({});

            const int32_t width = film_.width();
            const int32_t height = film_.height();

            const bool drawn = pictureOffWindow(
                display.gl, width, height,
                [&](int32_t depthBits, int32_t stencilBits)
                {
                    drawPage(painter, width, height, depthBits, stencilBits, true);
                    hand_.draw(painter, width, height);
                },
                filmed_, static_cast<int32_t>(menu_->settings().settings().antialiasing));

            if (!drawn)
            {
                log("The page cannot be drawn off the window");
                return false;
            }

            if (!film_.picture(filmed_))
            {
                return false;
            }
        }

        film_.tick();

        return true;
    }

    // The film's file closed, with the times of what the hand did beside it.
    bool endFilm()
    {
        if (!film_.isOpen())
        {
            return true;
        }

        std::string error;
        const bool written = writeHeard(film_.path() + ".heard", hand_, error);

        if (!written)
        {
            log(error);
        }

        hand_.stop();

        return film_.close() && written;
    }

    // The page at a size of its own, drawn off the window and written.
    bool shot(Display& display, render::ui::UiPainter& painter, const MenuScriptLine& line)
    {
        namespace gl = render::gl;
        const gl::Functions& f = display.gl;
        gl::Target target;

        if (!gl::makeTarget(f, target, line.width, line.height, 4, true))
        {
            log("The page cannot be drawn off the window");
            return false;
        }

        menu::MenuFacts facts = factsNow(line.touch);

        if (line.touch && !pocket_) // as on the iPad
        {
            facts.quit = false;
            facts.settings = {false, true, false, false};
        }

        menu_->setFacts(facts);
        touchPage_ = line.touch;
        setArea({static_cast<float>(line.width), static_cast<float>(line.height), line.scale, 0.0f, 0.0f, 0.0f, 0.0f});
        menu_->setLive(live_.shown(platform::milliseconds()));
        feed({});
        f.bindFramebuffer(gl::kFramebuffer, target.framebuffer);
        f.clearColor(0.0f, 0.0f, 0.0f, 1.0f);
        f.clear(gl::kColorBufferBit);
        drawPage(painter, line.width, line.height, target.depthBits, target.stencilBits, true);
        gl::resolveTarget(f, target);

        std::vector<uint8_t> rgba(static_cast<size_t>(line.width) * static_cast<size_t>(line.height) * 4);

        f.pixelStorei(gl::kPackAlignment, 4);
        f.readPixels(0, 0, line.width, line.height, gl::kRgba, gl::kUnsignedByte, rgba.data());
        gl::deleteTarget(f, target);
        menu_->setFacts(factsNow(platform::touchDevice()));
        touchPage_ = platform::touchDevice();

        std::string error;

        if (!writeWholeFile(line.text, bmpFromBottomUpRgba(rgba, line.width, line.height), error))
        {
            log(error);
            return false;
        }

        log("Wrote " + line.text);

        return true;
    }

    Options options_;
    const std::string& logFile_;
    std::vector<menu::MissionEntry> entries_ = std::vector<menu::MissionEntry>(kMostFiles);
    std::vector<uint16_t> shownEntries_ = std::vector<uint16_t>(kMostFiles);
    menu::MissionList list_{entries_, shownEntries_};
    std::vector<ui::Shape> shapes_ = std::vector<ui::Shape>(kMostShapes);
    std::vector<char> spoken_ = std::vector<char>(65536);
    std::vector<char> briefing_ = std::vector<char>(data::kMaxBriefingText);
    std::unique_ptr<ui::Canvas> canvas_;
    std::unique_ptr<ui::Ui> ui_;
    std::unique_ptr<menu::Menu> menu_;
    MissionFolders folders_;
    LastMission last_;
    Display display_;
    int32_t samplesAsked_ = 0;
    std::unique_ptr<render::ui::UiPainter> painter_;
    LiveBackground live_;
    EncyclopediaView encyclopedia_;
    GameFinder finder_; // on the network game's page
    FileSharing sharing_;
    ReceivedFiles received_;
    bool takesDrops_ = false;
    std::vector<GivenByScript> inFlight_; // by the script, for the next flight
    std::string sharedPath_;              // the file of the page SHARE
    bool systemShare_ = options_.menuScript.empty() && !options_.hiddenWindow;
    editor::Clipboard copied_;             // in the editor, for any mission opened later too
    std::unique_ptr<EditorWindow> editor_; // kept while its mission is flown
    menu::MenuPage editorFrom_ = menu::MenuPage::Start;
    std::unique_ptr<menu::FlownFlight> flown_; // the last one, for its debriefing
    bool namesRead_ = false;
    bool editing_ = false; // its page is shown, not the menu's
    bool touchPage_ = platform::touchDevice();
    bool pocket_ = false; // a script's
    bool reading_ = false;
    bool found_ = false;   // the files were found once already
    std::string recorded_; // the last flight's recording within the user's folder; empty: none

    menu::MenuAction action_;
    bool dirty_ = true;
    PageInput page_;
    menu::ControlsPage controls_;
    Devices devices_;
    std::optional<data::DeviceState> scriptedDevice_; // a script's in place of the real ones
    bool devicesOn_ = false;
    bool gamepadOn_ = false;
    bool lettersRead_ = false;
    uint64_t padTurned_ = 0; // the ms the gamepad's stick was read for the model last
    ui::Box fieldPlace_;
    float fieldCaret_ = 0.0f;
    bool fieldOpen_ = false; // the system was asked for its keyboard and gave it

    std::vector<char> tried_;
    size_t triedLength_ = 0;
    std::vector<MenuScriptLine> script_;
    size_t scriptAt_ = 0;
    std::string nextTrace_;
    std::deque<platform::Event> made_; // the script's fingers, taken as the system's own
    static constexpr uint64_t kUntilMost = 30000;
    uint64_t untilFrom_ = 0; // the script's `until` waits since
    uint64_t pausedTo_ = 0;  // the script's pause: drawn and moving as for a person meanwhile
    std::string nextFolder_;
    Film film_;
    FilmHand hand_;
    AxisSweep sweep_;
    bool filmWaits_ = false; // the script waits for files: nothing is filmed meanwhile
    std::vector<uint8_t> filmed_;
};
} // namespace

int runMenu(const Options& options, const std::string& logFile)
{
    return std::make_unique<MenuProgram>(options, logFile)->run();
}

} // namespace reborn::app
