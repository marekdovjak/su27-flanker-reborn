#include "app/MenuWindow.h"

#include "app/Capture.h"
#include "app/Display.h"
#include "app/Files.h"
#include "app/LastMission.h"
#include "app/MenuScript.h"
#include "app/MissionFolders.h"
#include "app/Settings.h"
#include "app/Start.h"
#include "app/WindowFlight.h"
#include "menu/Menu.h"
#include "platform/Platform.h"
#include "render/ui/UiPainter.h"

#include <array>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace reborn::app
{

namespace
{
using ui::Direction;
using ui::Input;

constexpr size_t kMostFiles = 4096;
constexpr size_t kMostShapes = 16384;
constexpr uint64_t kReadAtOnce = 6000; // us of files read between two pictures
constexpr uint64_t kDrawnAgain = 500;  // ms: a picture the system lost is there again by then

// The keys' places (scan codes, set 1).
constexpr uint16_t kScanBackspace = 0x0E;
constexpr uint16_t kScanTab = 0x0F;
constexpr uint16_t kScanEnter = 0x1C;
constexpr uint16_t kScanLeftShift = 0x2A;
constexpr uint16_t kScanRightShift = 0x36;
constexpr uint16_t kScanSpace = 0x39;
constexpr uint16_t kScanNumpadEnter = platform::kScanCodeExtended | 0x1C;
constexpr uint16_t kScanUp = platform::kScanCodeExtended | 0x48;
constexpr uint16_t kScanDown = platform::kScanCodeExtended | 0x50;
constexpr uint16_t kScanDelete = platform::kScanCodeExtended | 0x53;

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

// A direction held on the gamepad goes on, first after a while, then faster.
class PadRepeat
{
public:
    bool due(int held, uint64_t now)
    {
        if (held != held_)
        {
            held_ = held;
            next_ = now + 420;
            return held != 0;
        }
        if (held == 0 || now < next_)
        {
            return false;
        }
        next_ = now + 110;
        return true;
    }

private:
    int held_ = 0;
    uint64_t next_ = 0;
};

class MenuProgram
{
public:
    MenuProgram(const Options& options, const std::string& logFile) : options_(options), logFile_(logFile)
    {
        canvas_ = std::make_unique<ui::Canvas>(shapes_);
        ui_ = std::make_unique<ui::Ui>(*canvas_, spoken_);
        menu_ = std::make_unique<menu::Menu>(list_, menuFacts(platform::touchDevice()));
    }

    int run()
    {
        if (!options_.menuScript.empty() && !readMenuScript(options_.menuScript, script_))
        {
            return 1;
        }
        folders_.game = options_.gameFolder;
        menu_->setGameFolder(options_.gameFolder);
        menu_->settings().setSettings(loadFileSettings(options_));
        if (!userFolder(options_, folders_.player))
        {
            folders_.player.clear(); // said in the log; the game's missions can be flown all the same
        }
        if (!options_.mission.empty() || !options_.play.empty())
        {
            const int ended = fly(options_, options_.mission.empty() ? options_.play : options_.mission);
            if (platform::quitAsked())
            {
                return ended;
            }
        }
        for (;;)
        {
            findFiles();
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
            if (action.what == menu::MenuAction::What::Fly)
            {
                const int ended = flyEntry(action.entry);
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

    int fly(const Options& flight, const std::string& file)
    {
        const int ended = runWindowFlight(flight);
        if (ended != 0)
        {
            const std::string reason = platform::lastLogLine();
            menu_->tell("The flight ended with an error",
                        file + "\n\n" + reason + (logFile_.empty() ? "" : "\n\nThe log: " + logFile_));
        }
        return ended;
    }

    int flyEntry(size_t index)
    {
        const menu::MissionEntry& entry = list_.entry(index);
        const std::string file = missionPath(folders_, entry);
        Options flight = options_;
        flight.mission.clear();
        flight.play.clear();
        const bool track = entry.summary.kind == data::MissionFileKind::Track;
        (track ? flight.play : flight.mission) = file;
        flight.trace = nextTrace_;
        nextTrace_.clear();
        flight.record.clear();
        menu_->choose(index);
        if (track)
        {
            return fly(flight, file);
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

    void deleteEntry(size_t index)
    {
        const menu::MissionEntry& entry = list_.entry(index);
        const std::string file = missionPath(folders_, entry);
        if (entry.place != menu::MissionPlace::Player || entry.summary.kind != data::MissionFileKind::Track)
        {
            return; // nothing else is ever deleted
        }
        if (platform::removeFile(file.c_str()))
        {
            log("Deleted " + file);
        }
        else
        {
            const std::string reason = platform::lastError();
            log(file + ": cannot be deleted (" + reason + ")");
            menu_->tell("The recording was not deleted", file + "\n\n" + reason);
        }
        findFiles();
    }

    // Each setting changed is written at once, a slider's when it is let go.
    void keepChanged(platform::Window& window)
    {
        if (ui_->holding())
        {
            return;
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
        for (const std::string_view name : names)
        {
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
        findFiles();
    }

    // ---- the window

    Shown show(menu::MenuAction& action)
    {
        Display display;
        platform::WindowSettings window;
        window.context = options_.glEs2 ? platform::GlContext::Es2 : platform::GlContext::Core33;
        window.title = "Su-27 Flanker Reborn " REBORN_VERSION;
        window.hidden = options_.hiddenWindow;
        if (options_.windowWidth != 0)
        {
            window.width = options_.windowWidth;
            window.height = options_.windowHeight;
        }
        const data::ProgramSettings settings = loadSettings(options_);
        window.fullscreen = !window.hidden && settings.fullscreen;
        window.depthBits = 0;
        window.stencilBits = 0;
        if (!display.open(window, false))
        {
            return Shown::Failed;
        }
        const auto painter = std::make_unique<render::ui::UiPainter>();
        std::array<char, 1024> shaderLog{};
        if (!painter->create(display.gl, shaderLog.data(), shaderLog.size()))
        {
            log(std::string("The menu cannot be drawn: ") + shaderLog.data());
            return Shown::Failed;
        }
        const bool gamepad =
            !window.hidden && settings.gamepad == data::GamepadSetting::On && platform::startJoysticks(true);
        const Shown shown = loop(display, *painter, gamepad, action);
        if (gamepad)
        {
            platform::stopJoysticks();
        }
        display.window.stopText();
        painter->destroy();
        return shown;
    }

    void setArea(const platform::Window& window, int32_t width, int32_t height)
    {
        const platform::WindowEdges edges = window.safeEdges();
        ui_->setArea({static_cast<float>(width), static_cast<float>(height), window.displayScale(), edges.left,
                      edges.top, edges.right, edges.bottom},
                     menu::Menu::kLeast, menu::Menu::kUsual);
    }

    // The page built for one input; what it asks for is kept until it is done.
    void feed(const Input& input)
    {
        ui_->begin(input, platform::milliseconds());
        const menu::MenuAction action = menu_->build(*ui_);
        ui_->end();
        if (action.what != menu::MenuAction::What::Nothing && action_.what == menu::MenuAction::What::Nothing)
        {
            action_ = action;
        }
        dirty_ = true;
    }
    void feed(Input::Kind kind)
    {
        Input input;
        input.kind = kind;
        feed(input);
    }
    void go(Direction direction, bool shift = false)
    {
        Input input;
        input.kind = Input::Kind::Go;
        input.direction = direction;
        input.shift = shift;
        feed(input);
    }

    Shown loop(Display& display, render::ui::UiPainter& painter, bool gamepad, menu::MenuAction& action)
    {
        platform::Window& window = display.window;
        action_ = {};
        dirty_ = true;
        uint64_t drawn = 0;
        int32_t width = 0;
        int32_t height = 0;
        platform::GamepadState padBefore;
        platform::gamepadState(padBefore); // a button still held from the flight presses nothing
        for (;;)
        {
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
            if (gamepad)
            {
                readGamepad(padBefore);
            }
            dirty_ = readFiles() || dirty_;
            if (!options_.menuScript.empty() && action_.what == menu::MenuAction::What::Nothing)
            {
                feed({}); // the page as it is now, so that its elements and words are known
                const std::optional<Shown> ended = scriptStep(display, painter);
                if (ended)
                {
                    return *ended;
                }
            }
            const uint64_t now = platform::milliseconds();
            if (action_.what == menu::MenuAction::What::Nothing &&
                (dirty_ || ui_->moving() || now - drawn >= kDrawnAgain))
            {
                feed({});
                dirty_ = false;
                display.gl.bindFramebuffer(render::gl::kFramebuffer, display.gl.windowFramebuffer);
                painter.draw(canvas_->shapes(), width, height);
                window.swap();
                drawn = now;
                typeInto(window);
            }
            else
            {
                platform::sleep(5);
            }
            keepChanged(window);
            if (action_.what == menu::MenuAction::What::Delete || action_.what == menu::MenuAction::What::ChooseGame)
            {
                if (action_.what == menu::MenuAction::What::Delete)
                {
                    deleteEntry(action_.entry);
                }
                else
                {
                    chooseGame();
                }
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

    // The system's keyboard and its words follow the field typed into; what a field copied goes onto the clipboard.
    void typeInto(platform::Window& window)
    {
        ui::Box place;
        float caret = 0.0f;
        if (ui_->typing(place, caret))
        {
            if (!window.textStarted() || !(place == fieldPlace_) || caret != fieldCaret_)
            {
                window.startText({platform::TextKind::Line, place.x, place.y, place.w, place.h, caret});
                fieldPlace_ = place;
                fieldCaret_ = caret;
            }
        }
        else if (window.textStarted())
        {
            window.stopText();
        }
        const std::string_view copied = ui_->takeCopied();
        if (!copied.empty())
        {
            platform::copyText(copied.data());
        }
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
        const auto pointer = [](Input::Kind kind, const platform::Event& event, bool finger)
        {
            Input input;
            input.kind = kind;
            input.x = event.x;
            input.y = event.y;
            input.finger = finger;
            return input;
        };
        platform::Event event;
        while (platform::pollEvent(event))
        {
            switch (event.type)
            {
            case platform::EventType::Quit:
                return false;
            case platform::EventType::MouseMotion:
                move = pointer(Input::Kind::Move, event, false);
                break;
            case platform::EventType::MouseDown:
            case platform::EventType::MouseUp:
                if (event.button == platform::MouseButton::Left)
                {
                    send(pointer(event.type == platform::EventType::MouseDown ? Input::Kind::Down : Input::Kind::Up,
                                 event, false));
                }
                break;
            case platform::EventType::MouseWheel:
            {
                Input input = pointer(Input::Kind::Wheel, event, false);
                input.amount = event.wheel;
                send(input);
                break;
            }
            case platform::EventType::FingerDown:
                if (!finger_) // one finger is the pointer; the others are not looked at
                {
                    finger_ = event.finger;
                    send(pointer(Input::Kind::Down, event, true));
                }
                break;
            case platform::EventType::FingerMotion:
                if (finger_ == event.finger)
                {
                    move = pointer(Input::Kind::Move, event, true);
                }
                break;
            case platform::EventType::FingerUp:
                if (finger_ == event.finger)
                {
                    finger_.reset();
                    send(pointer(Input::Kind::Up, event, true));
                }
                break;
            case platform::EventType::FocusLost:
            {
                shift_ = false;
                Input input;
                input.kind = Input::Kind::Cancel;
                send(input);
                break;
            }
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
            case platform::EventType::KeyDown:
            case platform::EventType::KeyUp:
                if (event.scanCode == kScanLeftShift || event.scanCode == kScanRightShift)
                {
                    shift_ = event.type == platform::EventType::KeyDown;
                }
                else if (event.type == platform::EventType::KeyDown)
                {
                    if (const std::optional<Input> input =
                            keyInput(event.key, event.scanCode, event.repeat, window.textStarted()))
                    {
                        send(*input);
                    }
                }
                break;
            default:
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

    std::optional<Input> keyInput(platform::Key key, uint16_t scan, bool repeat, bool typing) const
    {
        using Kind = Input::Kind;
        Input input;
        input.shift = shift_;
        const auto way = [&input](Direction direction)
        {
            input.kind = Kind::Go;
            input.direction = direction;
        };
        switch (key)
        {
        case platform::Key::Escape:
            input.kind = repeat ? Kind::None : Kind::Back;
            break;
        case platform::Key::Left:
            way(Direction::Left);
            break;
        case platform::Key::Right:
            way(Direction::Right);
            break;
        case platform::Key::PageUp:
            input.kind = Kind::PageUp;
            break;
        case platform::Key::PageDown:
            input.kind = Kind::PageDown;
            break;
        case platform::Key::Home:
            input.kind = Kind::Home;
            break;
        case platform::Key::End:
            input.kind = Kind::End;
            break;
        default:
            switch (scan)
            {
            case kScanUp:
                way(Direction::Up);
                break;
            case kScanDown:
                way(Direction::Down);
                break;
            case kScanTab:
                input.kind = shift_ ? Kind::Previous : Kind::Next;
                break;
            case kScanSpace: // a letter of a field's text
                input.kind = repeat || typing ? Kind::None : Kind::Press;
                break;
            case kScanEnter:
            case kScanNumpadEnter:
                input.kind = repeat ? Kind::None : Kind::Press;
                break;
            case kScanBackspace:
                input.kind = Kind::Erase;
                break;
            case kScanDelete:
                input.kind = Kind::Delete;
                break;
            default:
                break;
            }
        }
        return input.kind == Kind::None ? std::nullopt : std::optional<Input>(input);
    }

    void readGamepad(platform::GamepadState& before)
    {
        using Pad = platform::GamepadState;
        Pad pad;
        platform::gamepadState(pad);
        constexpr int16_t kPushed = 20000;
        const auto way = [&](uint32_t button, bool stick) { return (pad.pressed & button) != 0 || stick; };
        const int held = way(Pad::kUp, pad.leftY < -kPushed)     ? 1
                         : way(Pad::kDown, pad.leftY > kPushed)  ? 2
                         : way(Pad::kLeft, pad.leftX < -kPushed) ? 3
                         : way(Pad::kRight, pad.leftX > kPushed) ? 4
                                                                 : 0;
        if (pad.connected && padRepeat_.due(held, platform::milliseconds()))
        {
            constexpr std::array<Direction, 5> kWays{Direction::Up, Direction::Up, Direction::Down, Direction::Left,
                                                     Direction::Right};
            go(kWays[static_cast<size_t>(held)]);
        }
        const uint32_t pressed = pad.pressed & ~before.pressed;
        before = pad;
        if ((pressed & Pad::kSouth) != 0)
        {
            feed(Input::Kind::Press);
        }
        if ((pressed & Pad::kEast) != 0)
        {
            feed(Input::Kind::Back);
        }
        if ((pressed & Pad::kLeftShoulder) != 0)
        {
            feed(Input::Kind::PageUp);
        }
        if ((pressed & Pad::kRightShoulder) != 0)
        {
            feed(Input::Kind::PageDown);
        }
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
        if (line.what == What::Wait && (reading_ || menu_->wantedBriefing()))
        {
            return std::nullopt;
        }
        ++scriptAt_;
        const bool has = ui_->spoken().find(line.text) != std::string_view::npos;
        switch (line.what)
        {
        case What::Wait:
            break;
        case What::Tap:
        case What::Finger:
        {
            ui::Box place;
            if (!ui_->find(line.text, place))
            {
                return failed("nothing to press named " + line.text);
            }
            Input input;
            input.finger = line.what == What::Finger;
            ui_->toPixels(place.x + place.w / 2.0f, place.y + place.h / 2.0f, input.x, input.y);
            for (const Input::Kind kind : {Input::Kind::Move, Input::Kind::Down, Input::Kind::Up})
            {
                input.kind = kind;
                feed(input);
            }
            break;
        }
        case What::Key:
        {
            struct Named
            {
                std::string_view name;
                platform::Key key;
                uint16_t scan;
            };
            using platform::Key;
            constexpr std::array<Named, 13> kKeys{{{"escape", Key::Escape, 0},
                                                   {"enter", Key::Unknown, kScanEnter},
                                                   {"space", Key::Unknown, kScanSpace},
                                                   {"tab", Key::Unknown, kScanTab},
                                                   {"backspace", Key::Unknown, kScanBackspace},
                                                   {"up", Key::Unknown, kScanUp},
                                                   {"down", Key::Unknown, kScanDown},
                                                   {"left", Key::Left, 0},
                                                   {"right", Key::Right, 0},
                                                   {"home", Key::Home, 0},
                                                   {"end", Key::End, 0},
                                                   {"pageup", Key::PageUp, 0},
                                                   {"pagedown", Key::PageDown, 0}}};
            std::optional<Input> input;
            for (const Named& named : kKeys)
            {
                input = named.name == line.text ? keyInput(named.key, named.scan, false, false) : input;
            }
            if (!input)
            {
                return failed("no key named " + line.text);
            }
            feed(*input);
            break;
        }
        case What::Type:
        {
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
            platform::sleep(static_cast<uint32_t>(line.width));
            break;
        case What::Quit:
            return Shown::Ended;
        }
        return std::nullopt;
    }

    // The page at a size of its own, drawn off the window and written.
    bool shot(Display& display, render::ui::UiPainter& painter, const MenuScriptLine& line)
    {
        namespace gl = render::gl;
        const gl::Functions& f = display.gl;
        gl::Target target;
        if (!gl::makeTarget(f, target, line.width, line.height))
        {
            log("The page cannot be drawn off the window");
            return false;
        }
        menu::MenuFacts facts = menuFacts(line.touch);
        if (line.touch) // as on the iPad
        {
            facts.quit = false;
            facts.settings = {false, true, false, false};
        }
        menu_->setFacts(facts);
        ui_->setArea(
            {static_cast<float>(line.width), static_cast<float>(line.height), line.scale, 0.0f, 0.0f, 0.0f, 0.0f},
            menu::Menu::kLeast, menu::Menu::kUsual);
        feed({});
        f.bindFramebuffer(gl::kFramebuffer, target.framebuffer);
        f.clearColor(0.0f, 0.0f, 0.0f, 1.0f);
        f.clear(gl::kColorBufferBit);
        painter.draw(canvas_->shapes(), line.width, line.height);
        std::vector<uint8_t> rgba(static_cast<size_t>(line.width) * static_cast<size_t>(line.height) * 4);
        f.pixelStorei(gl::kPackAlignment, 4);
        f.readPixels(0, 0, line.width, line.height, gl::kRgba, gl::kUnsignedByte, rgba.data());
        gl::deleteTarget(f, target);
        menu_->setFacts(menuFacts(platform::touchDevice()));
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
    bool reading_ = false;
    bool found_ = false;   // the files were found once already
    std::string recorded_; // the last flight's recording within the user's folder; empty: none

    menu::MenuAction action_;
    bool dirty_ = true;
    bool shift_ = false;
    std::optional<uint64_t> finger_;
    PadRepeat padRepeat_;
    ui::Box fieldPlace_;
    float fieldCaret_ = 0.0f;

    std::vector<MenuScriptLine> script_;
    size_t scriptAt_ = 0;
    std::string nextTrace_;
    std::string nextFolder_;
};
} // namespace

int runMenu(const Options& options, const std::string& logFile)
{
    return std::make_unique<MenuProgram>(options, logFile)->run();
}

} // namespace reborn::app
