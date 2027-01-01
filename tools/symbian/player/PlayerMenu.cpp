// The game's menu on the phone (.claude/docs/player.md "The menu"): the library menu's pages laid out for a phone's
// screen, their elements used by the first finger and the keyboard, the missions and recordings found on the drive, the
// flights from it one after another. It runs in the flight's thread, the page is drawn by the window's
// (PagePainter.cpp). What the desktop's window of the menu does (src/app/MenuWindow.cpp) without the C++ library's
// heap: what stays lies in blocks taken once, everything else in the flight's memory, freed after each use. Built as
// the portable libraries are (allow-list headers).
#include "LiveScene.h"
#include "ModelBook.h"
#include "ModernFlight.h"
#include "PlayerBridge.h"
#include "PlayerFlight.h"
#include "PlayerKeys.h"

#include "data/Debriefing.h"
#include "data/EditorTables.h"
#include "data/GameText.h"
#include "data/MissionSummary.h"
#include "data/ProgramSettings.h"
#include "menu/Menu.h"
#include "menu/MissionList.h"
#include "ui/Canvas.h"
#include "ui/Ui.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <new>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::player
{

namespace
{
using bridge::Io;
using bridge::Path;
using menu::Menu;
using menu::MenuAction;
using menu::MenuPage;
using menu::MissionPlace;
using menu::Words;

constexpr size_t kMostFiles = 1024;
constexpr size_t kMostShapes = 8192;
constexpr int kDeepest = 8;          // folders in folders
constexpr uint32_t kReadAtOnce = 40; // ms of the files' lines read between two looks at the fingers
constexpr uint32_t kIdle = 16;       // ms between two looks when nothing moves
// The live scene, as the desktop's (src/app/LiveBackground.cpp) but for its slowest picture: it stays while the menu
// still answers a finger.
constexpr uint32_t kSceneComesIn = 700;       // ms
constexpr uint32_t kSceneTimeLookedAt = 5000; // ms
// While the fingers move the menu, the scene rests (ms): its picture stays under the pages, which follow them alone.
constexpr uint32_t kSceneRests = 300;
constexpr int64_t kSceneMostBehind = 90000; // ms: the device's clock set
constexpr int64_t kDayMs = 24 * 60 * 60 * 1000;
constexpr uint32_t kSceneSettles = 45;     // pictures not measured once it is seen
constexpr uint32_t kSceneMeasured = 45;    // pictures
constexpr uint64_t kSceneSlowest = 100000; // µs a picture, on average
// A graphics driver may stop the whole device while it makes the scene's programs. Before the first picture this file
// keeps how many tries did not come to their end; after so many the scene stays off until the file is deleted.
constexpr std::string_view kSceneTriesName = "live-scene.txt";
constexpr uint8_t kSceneTries = 2;
constexpr std::string_view kLastMissionName = "last-mission.txt";
constexpr std::string_view kLastGame = "game: ";
constexpr std::string_view kLastPlayer = "player: ";

// The card's file names differ by more than their letters' case.
bool sameFile(std::string_view a, std::string_view b)
{
    const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };

    if (a.size() != b.size())
    {
        return false;
    }

    for (size_t i = 0; i < a.size(); ++i)
    {
        if (lower(a[i]) != lower(b[i]))
        {
            return false;
        }
    }

    return true;
}

float squareRoot(float v)
{
    float root = v > 1.0f ? v : 1.0f;

    for (int i = 0; i < 24 && root * root > v; ++i)
    {
        root = (root + v / root) / 2.0f;
    }

    return root;
}

// The names of a folder, put in their order: in the flight's memory.
struct Names
{
    struct Name
    {
        std::string_view text;
        bool isFolder = false;
        Name* next = nullptr;
    };

    explicit Names(Io& flight) : io(flight) {}

    void add(std::string_view text, bool isFolder)
    {
        void* const memory = io.allocate(io.context, static_cast<unsigned>(sizeof(Name) + text.size()));

        if (memory == nullptr)
        {
            return;
        }

        Name* const name = new (memory) Name();
        char* const letters = static_cast<char*>(memory) + sizeof(Name);

        for (size_t i = 0; i < text.size(); ++i)
        {
            letters[i] = text[i];
        }

        name->text = {letters, text.size()};
        name->isFolder = isFolder;
        name->next = first;
        first = name;
        ++count;
    }

    // Sorted by merging runs: a folder's files come in no order.
    void sort()
    {
        for (size_t wide = 1; wide < count; wide *= 2)
        {
            Name* rest = first;
            Name** end = &first;

            while (rest != nullptr)
            {
                Name* a = rest;
                Name* b = skip(a, wide);

                rest = skip(b, wide);

                while (a != nullptr || b != nullptr)
                {
                    Name*& less = b == nullptr || (a != nullptr && a->text <= b->text) ? a : b;

                    *end = less;
                    end = &less->next;
                    less = less->next;
                }
            }

            *end = nullptr;
        }
    }

    Io& io;
    Name* first = nullptr;
    size_t count = 0;

private:
    // The list cut after so many: what follows.
    static Name* skip(Name* from, size_t count)
    {
        for (size_t i = 1; i < count && from != nullptr; ++i)
        {
            from = from->next;
        }

        if (from == nullptr)
        {
            return nullptr;
        }

        Name* const after = from->next;

        from->next = nullptr;

        return after;
    }
};

class MenuProgram
{
public:
    // `classic`: the flights in classic flat, drawn by the processor.
    MenuProgram(Io& io, Screen& screen, bool classic)
        : io_(io), screen_(screen), classic_(classic || screen.flight == nullptr)
    {
    }

    // The large parts taken; false without memory for them.
    bool open()
    {
        flown_ = kept<menu::FlownFlight>();

        if (flown_ == nullptr)
        {
            return false;
        }

        menu::MenuFacts& facts = facts_;

        facts.quit = true;
        facts.touch = true;
        facts.pocket = true;
        facts.version = REBORN_VERSION;
        facts.settings.fullscreen = false;
        facts.settings.touch = true;
        facts.settings.joystick = false;
        facts.settings.gameFolder = false;
        facts.settings.editor = false;
        facts.settings.corrections = true;
        facts.settings.modern = false;
        facts.settings.smallChip = !classic_;
        facts.settings.sound = screen_.soundOpen != nullptr;
        facts.settings.controls = false;
        facts.settings.network = false;
        facts.editor = false;
        facts.network = false;
        facts.share = false;
        facts.typing = screen_.letters;
        menu_.setFacts(facts);

        ui::Area area;

        area.width = static_cast<float>(kScreenWidth);
        area.height = static_cast<float>(screenHeight());
        menu_.setArea(ui_, area);
        menu_.settings().setDefaults(phoneSettings());
        readSettings();

        return true;
    }

    MenuEnding run(std::string_view trace)
    {
        const MenuEnding ending = pages(trace);

        endScene();

        return ending;
    }

private:
    MenuEnding pages(std::string_view trace)
    {
        nextTrace_ = trace;
        screen_.hands(screen_.context, Hands::Menu);

        // The first page before the files are looked for.
        feed({});

        if (!draw())
        {
            return screen_.stopping(screen_.context) ? MenuEnding::Stopped : MenuEnding::Failed;
        }

        bridge::log(io_, "player.menu=yes");
        beginScene();
        findFiles();
        dirty_ = true;

        for (;;)
        {
            if (screen_.stopping(screen_.context))
            {
                return MenuEnding::Stopped;
            }

            if (screen_.away(screen_.context))
            {
                // Another program is in front: the page waits for its turn, and the scene goes on from there.
                bridge::log(io_, "player.away=in the menu");
                screen_.rest(screen_.context);
                bridge::log(io_, "player.back=in the menu");
                sceneRests_ = scene_ != nullptr;
                dirty_ = true;

                continue;
            }

            readInputs();
            dirty_ = (menu_.page() == MenuPage::Encyclopedia ? openBook() : closeBook() || readFiles()) || dirty_;

            const bool sceneMoved = runScene();

            if (action_.what == MenuAction::What::Nothing && (dirty_ || ui_.moving() || sceneMoved))
            {
                // For a picture of the scene alone the page stays as it was built.
                if (dirty_ || ui_.moving())
                {
                    feed({});
                }

                dirty_ = false;

                if (!draw())
                {
                    return screen_.stopping(screen_.context) ? MenuEnding::Stopped : MenuEnding::Failed;
                }

                screen_.sleep(screen_.context, 0); // a scene that leaves no time between its pictures: the log is kept
            }
            else if (action_.what == MenuAction::What::Nothing && !reading_)
            {
                screen_.sleep(screen_.context, sceneWait());
            }

            keepSettings();

            const MenuAction action = action_;

            action_ = {};

            switch (action.what)
            {
            case MenuAction::What::Quit:
                return MenuEnding::Quit;

            case MenuAction::What::Fly:
                if (!flyEntry(action.entry))
                {
                    return MenuEnding::Stopped;
                }

                dirty_ = true;
                break;

            case MenuAction::What::Delete:
                deleteEntry(action.entry);
                dirty_ = true;
                break;

            default: // the rest has no button here
                break;
            }
        }
    }

    template <typename T>
    T* kept()
    {
        void* const memory = screen_.keep(screen_.context, static_cast<unsigned>(sizeof(T)));

        return memory == nullptr ? nullptr : new (memory) T();
    }

    // ---- the page

    void feed(const ui::Input& input)
    {
        ui_.begin(input, now());

        const MenuAction action = menu_.build(ui_);

        ui_.end();

        if (action.what != MenuAction::What::Nothing)
        {
            action_ = action;
        }

        dirty_ = dirty_ || input.kind != ui::Input::Kind::None;
    }

    bool draw()
    {
        const menu::ModelShown model = menu_.model();
        PagePicture picture{};
        const bool seen = book_ != nullptr && book_->draw(model, ui_, picture);

        picture.under = static_cast<unsigned>(model.under);

        return screen_.page(screen_.context, canvas_.shapes().data(), static_cast<unsigned>(canvas_.shapes().size()),
                            seen ? &picture : nullptr, sceneShown() ? scene_ : nullptr);
    }

    // ---- the live scene behind the pages (LiveScene.cpp; menu.md "The live background")

    static void loadScene(void* user, Io& io)
    {
        MenuProgram& self = *static_cast<MenuProgram*>(user);

        self.sceneLoaded_ = LiveScene::load(io, self.sceneMs_);
    }

    // Loaded beside the menu; the calm picture until it is there, and whenever it is not to be had.
    void beginScene()
    {
        if (sceneOff_ || sceneBegun_ || !menu_.settings().settings().menuLive)
        {
            return;
        }

        if (!sceneTried_)
        {
            std::span<const uint8_t> bytes;
            const Path path = whole(MissionPlace::Player, kSceneTriesName);

            sceneTries_ =
                bridge::readFile(io_, path.view(), bytes) && !bytes.empty() && bytes[0] >= '0' && bytes[0] <= '9'
                    ? static_cast<uint8_t>(bytes[0] - '0')
                    : uint8_t{0};

            if (sceneTries_ >= kSceneTries)
            {
                giveUpScene("the device stopped with it (live-scene.txt)");
                return;
            }
        }

        sceneMs_ = screen_.dayMs(screen_.context);
        sceneLoaded_ = nullptr;
        sceneFrom_ = now();
        sceneBegun_ = screen_.sceneBegin(screen_.context, &loadScene, this);

        if (!sceneBegun_)
        {
            giveUpScene("no thread for it");
        }
    }

    // The scene came to its end, or to be seen and measured: a try that ended well.
    void sceneTriedWell()
    {
        if (sceneTrying_)
        {
            const Path path = whole(MissionPlace::Player, kSceneTriesName);

            (void)io_.removeFile(io_.context, path.view().data(), static_cast<unsigned>(path.length));
            sceneTrying_ = false;
            sceneTried_ = true;
        }
    }

    void endScene()
    {
        sceneTriedWell();

        if (sceneBegun_)
        {
            screen_.sceneEnd(screen_.context, scene_);
        }

        sceneBegun_ = false;
        scene_ = nullptr;
        sceneSeen_ = false;
        menu_.setLive(0.0f);
    }

    void giveUpScene(std::string_view why)
    {
        Path line;

        line.add("player.scene=off: ").add(why);
        bridge::log(io_, line.view());
        endScene();
        sceneOff_ = true;
        dirty_ = true;
    }

    bool sceneShown() const
    {
        return scene_ != nullptr && menu_.page() != MenuPage::Encyclopedia;
    }

    // Its simulation brought to now; whether there is another picture of it to draw.
    bool runScene()
    {
        if (!sceneBegun_)
        {
            return false;
        }

        if (scene_ == nullptr)
        {
            if (!screen_.sceneReady(screen_.context))
            {
                return false;
            }

            scene_ = sceneLoaded_;

            if (scene_ == nullptr)
            {
                giveUpScene("no memory for it");
                return false;
            }

            if (!sceneTried_)
            {
                const char tries = static_cast<char>('1' + sceneTries_);

                sceneTrying_ = write(whole(MissionPlace::Player, kSceneTriesName), {&tries, 1});
            }

            Path line;

            line.add("player.scene_loaded=").number(static_cast<uint32_t>(now() - sceneFrom_)).add(" ms");
            bridge::log(io_, line.view());
            sceneFrom_ = now();
            sceneLookedAt_ = sceneFrom_;
            sceneTimesFrom_ = sceneFrom_;
            sceneCounted_ = 0;
        }

        if (!scene_->error().empty())
        {
            giveUpScene(scene_->error());
            return false;
        }

        if (!sceneShown())
        {
            return false;
        }

        const uint64_t at = now();

        if (at - sceneLookedAt_ >= kSceneTimeLookedAt)
        {
            sceneLookedAt_ = at;

            int64_t behind = (int64_t{screen_.dayMs(screen_.context)} - scene_->timeMs()) % kDayMs;

            behind = behind < 0 ? behind + kDayMs : behind;

            if (behind > kSceneMostBehind && behind < kDayMs - kSceneMostBehind)
            {
                endScene();
                beginScene();
                dirty_ = true;

                return false;
            }
        }

        if (!sceneSeen_ && scene_->whole())
        {
            sceneSeen_ = true;

            Path line;

            line.add("player.scene_seen=").number(static_cast<uint32_t>(at - sceneFrom_)).add(" ms after, ");
            scene_->describe(line);
            bridge::log(io_, line.view());
            logSceneTimes();
            sceneFrom_ = at;
        }

        if (sceneSeen_ && sceneIn_ < 1.0f)
        {
            const float since = static_cast<float>(at - sceneFrom_) / static_cast<float>(kSceneComesIn);

            sceneIn_ = since < 1.0f ? since : 1.0f;
            menu_.setLive(sceneIn_);
            dirty_ = true;
        }
        else if (!sceneSeen_)
        {
            sceneIn_ = 0.0f;
        }

        const ui::Box room = menu_.room(ui_);
        float left = 0.0f;
        float right = 0.0f;
        float edge = 0.0f;

        ui_.toPixels(room.x, room.y, left, edge);
        ui_.toPixels(room.right(), room.y, right, edge);
        scene_->setRoom(left, right);

        if (sceneSeen_ && at - touchedAt_ < kSceneRests)
        {
            sceneRests_ = true;
            return false;
        }

        if (sceneRests_)
        {
            sceneRests_ = false;
            scene_->rested();
        }

        if (!scene_->step(static_cast<uint32_t>(at)))
        {
            return false;
        }

        if (sceneSeen_ && sceneCounted_ <= kSceneSettles + kSceneMeasured)
        {
            measureScene();
        }

        return sceneShown();
    }

    // One that keeps the menu from answering the fingers goes.
    void measureScene()
    {
        ++sceneCounted_;

        if (sceneCounted_ == kSceneSettles)
        {
            (void)scene_->takeTimes();
            sceneTimesFrom_ = now();
        }
        else if (sceneCounted_ == kSceneSettles + kSceneMeasured)
        {
            sceneTriedWell();

            if (logSceneTimes() > kSceneSlowest)
            {
                giveUpScene("too slow on this device");
            }
        }
    }

    // The window's thread's µs a picture on average, logged with its parts.
    uint64_t logSceneTimes()
    {
        const LiveScene::Times times = scene_->takeTimes();

        if (times.pictures == 0)
        {
            return 0;
        }

        Path line;
        const auto part = [&](std::string_view name, uint64_t us)
        { line.add(name).number(static_cast<uint32_t>(us / times.pictures / 100)); };
        const uint64_t at = now();

        line.add("player.scene_pictures=").number(times.pictures).add(" in ");
        line.number(static_cast<uint32_t>(at - sceneTimesFrom_)).add(" ms");
        sceneTimesFrom_ = at;
        part(", in tenths of a ms each: ", times.all);
        part(" (objects ", times.objects);
        part(", ground ", times.ground);
        part(", passes ", times.passes);
        line.add("), the longest ").number(static_cast<uint32_t>(times.longest / 1000)).add(" ms");
        bridge::log(io_, line.view());

        return times.all / times.pictures;
    }

    // How long nothing is to be done.
    uint32_t sceneWait()
    {
        const uint32_t wait = sceneShown() && !sceneRests_ ? scene_->wait(static_cast<uint32_t>(now())) : kIdle;

        return wait < kIdle ? wait : kIdle;
    }

    uint64_t now()
    {
        // The screen's clock wraps after 49 days.
        const uint32_t at = screen_.milliseconds(screen_.context);

        time_ += at - lastTime_;
        lastTime_ = at;

        return time_;
    }

    // ---- the fingers and the keys

    void readInputs()
    {
        // Moves in a row are one: the page is built for the last.
        std::optional<ui::Input> move;

        for (Input input{}; action_.what == MenuAction::What::Nothing && screen_.input(screen_.context, &input);)
        {
            touchedAt_ = now();

            const std::optional<ui::Input> taken = take(input);

            if (!taken)
            {
                continue;
            }

            if (taken->kind == ui::Input::Kind::Move)
            {
                move = taken;
                continue;
            }

            if (move)
            {
                feed(*move);
                move.reset();
            }

            feed(*taken);
        }

        if (move && action_.what == MenuAction::What::Nothing)
        {
            feed(*move);
        }
    }

    bool typing() const
    {
        ui::Box place;
        float caret = 0.0f;

        return ui_.typing(place, caret);
    }

    std::optional<ui::Input> take(const Input& input)
    {
        using Kind = ui::Input::Kind;
        ui::Input made;

        made.finger = true;
        made.x = static_cast<float>(input.x);
        made.y = static_cast<float>(input.y);

        switch (input.kind)
        {
        case Input::Kind::FingerDown:
            if (finger_ >= 0) // one finger is the pointer; another only turns the encyclopedia's model with it
            {
                if (second_ < 0 && !two_ && overModel(at_[0]) && overModel({made.x, made.y}))
                {
                    second_ = input.finger;
                    two_ = true;
                    at_[1] = {made.x, made.y};
                    made = {};
                    made.kind = Kind::Cancel;

                    return made;
                }

                return std::nullopt;
            }

            if (two_)
            {
                return std::nullopt;
            }

            finger_ = input.finger;
            at_[0] = {made.x, made.y};
            made.kind = Kind::Down;

            return made;

        case Input::Kind::FingerMove:
            if (two_)
            {
                turnByTwo(input.finger, {made.x, made.y});
                return std::nullopt;
            }

            if (finger_ != input.finger)
            {
                return std::nullopt;
            }

            at_[0] = {made.x, made.y};
            made.kind = Kind::Move;

            return made;

        case Input::Kind::FingerUp:
            if (two_) // the other one turns nothing alone and presses nothing
            {
                finger_ = finger_ == input.finger ? -1 : finger_;
                second_ = second_ == input.finger ? -1 : second_;
                two_ = finger_ >= 0 || second_ >= 0;

                return std::nullopt;
            }

            if (finger_ != input.finger)
            {
                return std::nullopt;
            }

            finger_ = -1;
            made.kind = Kind::Up;

            return made;

        case Input::Kind::KeyDown:
            return key(input.scan, input.modifiers, false);

        case Input::Kind::KeyCharacter:
            return character(input);

        case Input::Kind::Lost:
            liftAll();
            made = {};
            made.kind = Kind::Cancel;

            return made;

        case Input::Kind::KeyUp:
        case Input::Kind::Leave:
            break;
        }

        return std::nullopt;
    }

    void liftAll()
    {
        finger_ = -1;
        second_ = -1;
        two_ = false;
    }

    bool overModel(const std::array<float, 2>& at) const
    {
        const menu::ModelShown model = menu_.model();
        float left = 0.0f;
        float top = 0.0f;
        float right = 0.0f;
        float bottom = 0.0f;

        ui_.toPixels(model.cut.x, model.cut.y, left, top);
        ui_.toPixels(model.cut.right(), model.cut.bottom(), right, bottom);

        return model.kind != 0 && at[0] >= left && at[0] < right && at[1] >= top && at[1] < bottom;
    }

    // Two fingers: their middle's way turns the model, their distance brings it nearer.
    void turnByTwo(int finger, const std::array<float, 2>& to)
    {
        if (finger_ < 0 || second_ < 0 || (finger != finger_ && finger != second_))
        {
            return;
        }

        const auto apart = [this]
        {
            const float x = at_[1][0] - at_[0][0];
            const float y = at_[1][1] - at_[0][1];

            return squareRoot(x * x + y * y);
        };

        std::array<float, 2>& at = at_[finger == second_ ? 1 : 0];
        const float before = apart();
        const std::array<float, 2> way{(to[0] - at[0]) / 2.0f, (to[1] - at[1]) / 2.0f};

        at = to;

        constexpr float kClosest = 20.0f; // so near the distance says nothing
        const float now = apart();

        menu_.turnModel(way[0] / ui_.unit(), way[1] / ui_.unit(),
                        (now > kClosest ? now : kClosest) / (before > kClosest ? before : kClosest));
        dirty_ = true;
    }

    // A key by its scan code, as it goes down and while it is held.
    std::optional<ui::Input> key(int32_t scan, uint32_t modifiers, bool repeated) const
    {
        using Kind = ui::Input::Kind;
        ui::Input made;

        const auto way = [&made](ui::Direction direction)
        {
            made.kind = Kind::Go;
            made.direction = direction;
        };

        switch (scan)
        {
        case kScanLeft:
            way(ui::Direction::Left);
            break;
        case kScanRight:
            way(ui::Direction::Right);
            break;
        case kScanUp:
            way(ui::Direction::Up);
            break;
        case kScanDown:
            way(ui::Direction::Down);
            break;
        case kScanEnter:
        case kScanNumEnter:
        case kScanMiddle:
            made.kind = repeated ? Kind::None : Kind::Press;
            break;
        case kScanTab:
            made.kind = (modifiers & kModifierShifts) != 0 ? Kind::Previous : Kind::Next;
            break;
        case kScanHome:
            made.kind = Kind::Home;
            break;
        case kScanEnd:
            made.kind = Kind::End;
            break;
        case kScanPageUp:
            made.kind = Kind::PageUp;
            break;
        case kScanPageDown:
            made.kind = Kind::PageDown;
            break;
        case kScanDelete:
            made.kind = Kind::Delete;
            break;
        case kScanSpace: // a letter of a field's text
            made.kind = repeated || typing() ? Kind::None : Kind::Press;
            break;
        case kScanBackspace:
            made.kind = typing() ? Kind::Erase : repeated ? Kind::None : Kind::Back;
            break;
        case kScanEscape:
        case kScanBack:
            made.kind = repeated ? Kind::None : Kind::Back;
            break;
        default:
            break;
        }

        return made.kind == Kind::None ? std::nullopt : std::optional<ui::Input>(made);
    }

    std::optional<ui::Input> character(const Input& input)
    {
        if (input.repeated)
        {
            if (const std::optional<ui::Input> held = key(input.scan, input.modifiers, true))
            {
                return held;
            }
        }

        // The system's own keys have codes from 0xF800 on.
        if (input.code < 0x20 || input.code == 0x7F || input.code >= 0xF800)
        {
            return std::nullopt;
        }

        if (!facts_.typing)
        {
            facts_.typing = true; // a keyboard of its own at a phone without one: there is something to search with
            menu_.setFacts(facts_);
            dirty_ = true;
        }

        if (!typing())
        {
            return std::nullopt;
        }

        size_t length = 0;
        const auto put = [&](uint32_t byte) { letter_[length++] = static_cast<char>(byte); };

        if (input.code < 0x80)
        {
            put(input.code);
        }
        else if (input.code < 0x800)
        {
            put(0xC0 | input.code >> 6);
            put(0x80 | (input.code & 0x3F));
        }
        else
        {
            put(0xE0 | input.code >> 12);
            put(0x80 | (input.code >> 6 & 0x3F));
            put(0x80 | (input.code & 0x3F));
        }

        ui::Input made;

        made.kind = ui::Input::Kind::Text;
        made.text = {letter_.data(), length};

        return made;
    }

    // ---- the files

    // The place's folder and the path in it, with the system's separators.
    Path whole(MissionPlace place, std::string_view path) const
    {
        Path all;

        all.folder(place == MissionPlace::Player ? std::string_view(screen_.userFolder)
                                                 : std::string_view(io_.gameFolder))
            .add(path);

        for (size_t i = 0; i < all.length; ++i)
        {
            all.text[i] = all.text[i] == '/' ? '\\' : all.text[i];
        }

        return all;
    }

    void findFiles()
    {
        menu_.keepChosen();
        list_.clear();

        // The player's first: were there more files than the list holds, his own would still be in it.
        findIn(MissionPlace::Player, "missions", 1);
        findIn(MissionPlace::Player, "tracks", 1);
        findIn(MissionPlace::Game, {}, 0);
        io_.release(io_.context);

        Path line;

        line.add("player.files=").number(static_cast<uint32_t>(list_.size()));

        if (list_.leftOut() != 0)
        {
            line.add(", not in the list: ").number(list_.leftOut());
        }

        bridge::log(io_, line.view());
        menu_.findChosen();
        readLast();

        const std::optional<size_t> entry = last_.empty() ? std::nullopt : list_.find(lastPlace_, last_.text());
        Words<menu::MissionEntry::kMaxPath + 64> gone;

        if (!entry && !last_.empty())
        {
            gone.add("The mission flown last is no longer there: ").add(last_.text());
        }

        menu_.setLast(entry.value_or(Menu::kNone), gone.text());

        if (entry && !found_)
        {
            menu_.choose(*entry); // at the start; later the line he left stays chosen
        }

        found_ = true;
        menu_.setRecording(
            recorded_.empty() ? Menu::kNone : list_.find(MissionPlace::Player, recorded_.text()).value_or(Menu::kNone));
        reading_ = true;
        readFrom_ = screen_.milliseconds(screen_.context);
    }

    // The files of the folder and of the folders in it, in their names' order.
    void findIn(MissionPlace place, std::string_view within, int depth)
    {
        const Path folder = whole(place, within);
        Names names(io_);

        if (folder.full() || !io_.listFolder(io_.context, folder.view().data(), static_cast<unsigned>(folder.length),
                                             &names, [](void* user, const char* name, unsigned length, bool isFolder)
                                             { static_cast<Names*>(user)->add({name, length}, isFolder); }))
        {
            return;
        }

        names.sort();

        Path before;

        before.add(within);

        if (!within.empty())
        {
            before.add("/");
        }

        for (const bool folders : {false, true})
        {
            for (const Names::Name* name = names.first; name != nullptr; name = name->next)
            {
                if (name->isFolder != folders)
                {
                    continue;
                }

                Path path = before;

                path.add(name->text);

                if (!folders)
                {
                    list_.add(place, path.view());
                }
                else if (depth < kDeepest)
                {
                    findIn(place, path.view(), depth + 1);
                }
            }
        }
    }

    // A part of the files' lines, and the briefing of the entry shown; whether something came.
    bool readFiles()
    {
        bool came = false;

        if (reading_)
        {
            const uint32_t from = screen_.milliseconds(screen_.context);
            std::optional<size_t> next = list_.nextUnread();

            while (next && screen_.milliseconds(screen_.context) - from < kReadAtOnce)
            {
                const menu::MissionEntry& entry = list_.entry(*next);

                list_.setSummary(*next, data::summariseMission(bytesOf(entry), entry.summary.kind));
                io_.release(io_.context);
                next = list_.nextUnread();
            }

            came = true;
            menu_.listChanged();

            if (!next)
            {
                reading_ = false;
                checkLast();

                Path line;

                line.add("player.lines_read=").number(screen_.milliseconds(screen_.context) - readFrom_).add(" ms");
                bridge::log(io_, line.view());
            }
        }

        if (const std::optional<size_t> wanted = menu_.wantedBriefing())
        {
            const menu::MissionEntry& entry = list_.entry(*wanted);
            const std::span<const uint8_t> bytes = bytesOf(entry);
            const size_t length = bytes.empty() ? 0 : data::missionBriefingText(bytes, entry.summary.kind, briefing_);

            io_.release(io_.context);
            menu_.setBriefing(*wanted, {briefing_.data(), length});
            came = true;
        }

        return came;
    }

    // The entry's file in the flight's memory; empty when it cannot be read.
    std::span<const uint8_t> bytesOf(const menu::MissionEntry& entry)
    {
        const Path path = whole(entry.place, entry.path());
        std::span<const uint8_t> bytes;

        if (path.full() || !bridge::readFile(io_, path.view(), bytes))
        {
            Path line;

            line.add(path.view()).add(": cannot be read");
            bridge::log(io_, line.view());

            return {};
        }

        return bytes;
    }

    // The mission flown last, kept as the desktop keeps it: `game: <path>` or `player: <path>`.
    void readLast()
    {
        last_.clear();

        const Path path = whole(MissionPlace::Player, kLastMissionName);
        std::span<const uint8_t> bytes;

        if (bridge::readFile(io_, path.view(), bytes))
        {
            std::string_view line(reinterpret_cast<const char*>(bytes.data()), bytes.size());

            line = line.substr(0, line.find_first_of("\r\n"));

            const bool player = line.starts_with(kLastPlayer);

            if (player || line.starts_with(kLastGame))
            {
                lastPlace_ = player ? MissionPlace::Player : MissionPlace::Game;
                last_.add(line.substr(player ? kLastPlayer.size() : kLastGame.size()));
            }
        }

        io_.release(io_.context);
    }

    void keepLast(const menu::MissionEntry& entry)
    {
        Path line;

        line.add(entry.place == MissionPlace::Player ? kLastPlayer : kLastGame).add(entry.path()).add("\n");
        write(whole(MissionPlace::Player, kLastMissionName), line.view());
    }

    bool write(const Path& path, std::string_view text)
    {
        return io_.writeFile(io_.context, path.view().data(), static_cast<unsigned>(path.length),
                             reinterpret_cast<const unsigned char*>(text.data()), static_cast<unsigned>(text.size()));
    }

    // A mission flown last that cannot be flown any more is not offered.
    void checkLast()
    {
        const std::optional<size_t> entry = last_.empty() ? std::nullopt : list_.find(lastPlace_, last_.text());

        if (entry && !list_.entry(*entry).summary.sound())
        {
            Words<menu::MissionEntry::kMaxPath + 64> gone;

            gone.add("The mission flown last cannot be flown: ").add(last_.text());
            menu_.setLast(Menu::kNone, gone.text());
        }
    }

    void deleteEntry(size_t index)
    {
        const menu::MissionEntry& entry = list_.entry(index);

        if (entry.place != MissionPlace::Player)
        {
            return; // the game's own files are never deleted
        }

        const Path path = whole(entry.place, entry.path());
        const bool track = entry.summary.kind == data::MissionFileKind::Track;

        if (!io_.removeFile(io_.context, path.view().data(), static_cast<unsigned>(path.length)))
        {
            tellReason(track ? "The recording was not deleted" : "The mission was not deleted", path.view());
        }

        findFiles();
    }

    // A message with the file and the log's last line.
    void tellReason(std::string_view title, std::string_view file)
    {
        std::array<char, 256> reason{};
        const size_t length = io_.lastLine(io_.context, reason.data(), static_cast<unsigned>(reason.size()));
        Words<600> text;

        text.add(file).add("\n\n").add({reason.data(), length});
        menu_.tell(title, text.text());
    }

    // ---- the encyclopedia: what it is of lies in the flight's memory while its page is open, so nothing else is read

    bool openBook()
    {
        if (bookOpen_)
        {
            return false;
        }

        if (!bookAsked_)
        {
            bookAsked_ = true; // the page that says so is drawn first
            return true;
        }

        bookOpen_ = true;

        const uint32_t from = screen_.milliseconds(screen_.context);

        book_ = ModelBook::read(io_);

        if (book_ == nullptr)
        {
            io_.release(io_.context);
            menu_.setEncyclopedia(&noBook_, "There is no memory for the encyclopedia");

            return true;
        }

        menu_.setEncyclopedia(&book_->encyclopedia(), book_->problem());

        Path line;

        line.add("player.encyclopedia_read=").number(screen_.milliseconds(screen_.context) - from).add(" ms");
        bridge::log(io_, line.view());

        return true;
    }

    bool closeBook()
    {
        if (bookAsked_)
        {
            bookAsked_ = false;
            bookOpen_ = false;
            book_ = nullptr;
            menu_.setEncyclopedia(nullptr, {});
            io_.release(io_.context);
        }

        return false;
    }

    // ---- the settings: the desktop's file (app.md "The settings"), of which the pages here show a few

    std::span<char> text(size_t size)
    {
        void* const memory = io_.allocate(io_.context, static_cast<unsigned>(size));

        return memory == nullptr ? std::span<char>() : std::span<char>(static_cast<char*>(memory), size);
    }

    // The file's text in the flight's memory, one of an earlier version brought up to date and a missing one made.
    std::string_view settingsText()
    {
        const Path path = whole(MissionPlace::Player, data::kProgramSettingsName);
        const data::ProgramSettings usual = phoneSettings();
        std::span<const uint8_t> bytes;

        if (!bridge::readFile(io_, path.view(), bytes))
        {
            const std::span<char> made = text(data::kMaxProgramSettingsText);
            const std::string_view all(made.data(), data::writeProgramSettings(usual, usual, made));

            if (!write(path, all))
            {
                bridge::log(io_, "The settings cannot be written");
            }

            return all;
        }

        const std::string_view all(reinterpret_cast<const char*>(bytes.data()), bytes.size());

        if (data::programSettingsVersion(all) >= data::kProgramSettingsVersion)
        {
            return all;
        }

        const std::span<char> made = text(bytes.size() * 2 + data::kMaxProgramSettingsText);
        size_t changed = 0;
        const size_t length = data::upgradeProgramSettings(all, usual, made, changed);

        if (length == 0 || !write(path, {made.data(), length}))
        {
            bridge::log(io_, "The settings cannot be updated");
            return all;
        }

        return {made.data(), length};
    }

    void readSettings()
    {
        data::ProgramSettings settings = phoneSettings();
        std::array<data::ProgramSettingsProblem, 8> problems{};
        const size_t count = data::readProgramSettings(settingsText(), settings, problems);

        for (size_t i = 0; i < count && i < problems.size(); ++i)
        {
            Path line;

            line.add(data::kProgramSettingsName).add(", line ").number(problems[i].line).add(": ");
            line.add(problems[i].reason).add("; the default kept");
            bridge::log(io_, line.view());
        }

        io_.release(io_.context);
        menu_.settings().setSettings(settings);
    }

    // What was changed on the pages, each setting by its line of the file.
    void keepSettings()
    {
        const std::span<const std::string_view> names = menu_.settings().takeChanged();

        if (names.empty())
        {
            return;
        }

        std::string_view all = settingsText();

        for (const std::string_view name : names)
        {
            const std::span<char> made = text(all.size() * 4 + data::kMaxSettingLine);
            const size_t length =
                data::setProgramSettingLine(all, menu_.settings().settings(), phoneSettings(), name, made);

            all = length == 0 ? all : std::string_view(made.data(), length);
        }

        if (!write(whole(MissionPlace::Player, data::kProgramSettingsName), all))
        {
            tellReason("The settings were not kept", data::kProgramSettingsName);
        }

        io_.release(io_.context);
    }

    // ---- the flights

    // The flight's recording: tracks/<the mission's name>-<number>.TRK, the first number free (as the desktop's).
    void nameRecording(std::string_view mission)
    {
        mission = mission.substr(mission.find_last_of('/') + 1); // (none: npos + 1 is 0)
        mission = mission.substr(0, mission.find_last_of('.'));

        const Path folder = whole(MissionPlace::Player, "tracks");
        Names names(io_);

        io_.listFolder(io_.context, folder.view().data(), static_cast<unsigned>(folder.length), &names,
                       [](void* user, const char* name, unsigned length, bool isFolder)
                       { static_cast<Names*>(user)->add({name, length}, isFolder); });

        for (uint32_t number = 1; recorded_.empty() && number < 100000; ++number)
        {
            Path file;

            file.add(mission).add("-").number(number).add(".TRK");

            bool is = false;

            for (const Names::Name* name = names.first; name != nullptr && !is; name = name->next)
            {
                is = sameFile(name->text, file.view());
            }

            if (!is)
            {
                recorded_.add("tracks/").add(file.view());
            }
        }

        io_.release(io_.context);
    }

    // The entry flown or played, then the page after it; false when the program is ending.
    bool flyEntry(size_t index)
    {
        const menu::MissionEntry& entry = list_.entry(index);
        const Path file = whole(entry.place, entry.path());
        const bool track = entry.summary.kind == data::MissionFileKind::Track;

        menu_.choose(index);

        if (!track)
        {
            keepLast(entry);
        }

        // Reading the game's data takes seconds here.
        endScene(); // the flight has the memory for itself
        menu_.wait(entry.title(), track ? "The recording is being loaded" : "The flight is being loaded");
        feed({});
        draw();
        menu_.waited();
        action_ = {};

        menu_.setFlown(nullptr);

        FlightOrder order;

        order.file = file.view();
        order.plays = track;
        order.notes = &flown_->notes;

        const data::ProgramSettings& settings = menu_.settings().settings();

        order.mirrors = settings.mirrors == data::MirrorsSetting::Off    ? sim::MirrorsUse::Off
                        : settings.mirrors == data::MirrorsSetting::Game ? sim::MirrorsUse::Game
                                                                         : sim::MirrorsUse::On;
        order.sideColours = settings.sideMarks == data::SideMarksSetting::Colours;
        order.modern = classic_ ? nullptr : &settings;
        order.sound = &settings;

        Path record;

        if (!track)
        {
            recorded_.clear();
        }

        if (!track && settings.record && nextTrace_.empty())
        {
            nameRecording(entry.path());
            record = whole(MissionPlace::Player, recorded_.text());
            order.record = record.view();
        }

        Path trace;

        if (!nextTrace_.empty() && !track)
        {
            if (nextTrace_.find(':') == std::string_view::npos)
            {
                trace.add(io_.testFolder);
            }

            trace.add(nextTrace_);
            nextTrace_ = {};
            order.trace = trace.view(); // to be compared: the seed 0, the game's own detail, the original's bugs
        }
        else if (!track)
        {
            order.seed = screen_.seconds(screen_.context);
            order.corrections = settings.corrections ? data::kAllCorrections : data::Corrections{};
            order.objectDetail = settings.objectDetail;
        }

        FlightNews news;
        const Ending ending = flyOrder(io_, screen_, order, news);

        if (ending == Ending::Failed)
        {
            tellReason(news.began ? "The flight ended with an error"
                       : track    ? "The recording cannot be played"
                                  : "The mission cannot be flown",
                       file.view());
        }
        else if (ending != Ending::Stopped && debrief(news.debriefing))
        {
            flown_->watched = track;
            menu_.setFlown(flown_);
        }

        screen_.flightOver(screen_.context, ending);

        if (news.soundVolume)
        {
            menu_.settings().setSoundVolume(*news.soundVolume);
            keepSettings();
        }

        if (ending == Ending::Stopped)
        {
            return false;
        }

        if (ending != Ending::Failed)
        {
            if (!track)
            {
                menu_.open(MenuPage::After);
            }
            else if (menu_.page() != MenuPage::After) // one watched from there comes back there
            {
                menu_.openAfterPlayed();
            }
        }

        liftAll();
        screen_.hands(screen_.context, Hands::Menu);
        beginScene();
        findFiles();

        return true;
    }

    // The flight's debriefing put together for its page; false when there is none.
    bool debrief(std::span<const uint8_t> file)
    {
        data::DebriefingReader reader;

        if (!reader.open(file))
        {
            return false;
        }

        const size_t count = reader.eventCount();
        void* const memory =
            io_.allocate(io_.context, static_cast<unsigned>((count + 1) * sizeof(data::DebriefingEvent)));

        if (memory == nullptr)
        {
            return false;
        }

        data::DebriefingEvent* const events = static_cast<data::DebriefingEvent*>(memory);

        for (size_t i = 0; i < count; ++i)
        {
            new (events + i) data::DebriefingEvent(reader.event(i));
        }

        if (!namesRead_)
        {
            // The names are in the original's editor; without it the page says kinds by their numbers.
            namesRead_ = true;

            std::span<const uint8_t> exe;

            if (!bridge::readFile(io_, whole(MissionPlace::Game, "SU27.EXE").view(), exe) ||
                !data::readEditorObjects(exe, flown_->names))
            {
                bridge::log(io_, "The debriefing has no names of objects: no SU27.EXE, or another one");
            }
        }

        flown_->summary.make({events, count}, &flown_->notes, &flown_->names);

        std::array<char, data::MissionSummary::kMaxTitle> title{};
        const size_t length = data::gameTextToUtf8(reader.title(), data::GameTextLines::One, title);

        flown_->title.clear();
        flown_->title.add({title.data(), length});
        flown_->network = false;

        Path line;

        line.add("player.debriefing=")
            .number(static_cast<uint32_t>(count))
            .add(" events, ")
            .number(static_cast<uint32_t>(flown_->summary.lines().size()))
            .add(" lines");
        bridge::log(io_, line.view());

        return true;
    }

    Io& io_;
    Screen& screen_;
    std::array<menu::MissionEntry, kMostFiles> entries_{};
    std::array<uint16_t, kMostFiles> shown_{};
    menu::MissionList list_{entries_, shown_};
    std::array<ui::Shape, kMostShapes> shapes_{};
    ui::Canvas canvas_{shapes_};
    ui::Ui ui_{canvas_};
    menu::MenuFacts facts_;
    Menu menu_{list_, facts_};
    std::array<char, data::kMaxBriefingText> briefing_{};
    ModelBook* book_ = nullptr; // the encyclopedia's, while its page is open
    menu::Encyclopedia noBook_;
    bool bookAsked_ = false;
    bool bookOpen_ = false;
    menu::FlownFlight* flown_ = nullptr; // the last one, for its debriefing
    bool namesRead_ = false;
    bool dirty_ = true;
    bool reading_ = false;
    bool found_ = false; // the files were found once already
    uint32_t readFrom_ = 0;
    // The live scene: begun (its thread is there), loaded (scene_), seen, or off for the rest of the run.
    bool sceneBegun_ = false;
    bool sceneOff_ = false;
    bool sceneSeen_ = false;
    bool sceneTrying_ = false; // its first pictures: kSceneTriesName is there
    bool sceneTried_ = false;
    uint8_t sceneTries_ = 0; // those before that did not come to their end
    float sceneIn_ = 0.0f;
    uint32_t sceneMs_ = 0;        // the time of day it is loaded for
    uint64_t sceneTimesFrom_ = 0; // when the times being taken began
    uint64_t touchedAt_ = 0;      // the last input
    bool sceneRests_ = false;
    LiveScene* sceneLoaded_ = nullptr; // its thread's, until sceneReady
    LiveScene* scene_ = nullptr;
    uint64_t sceneFrom_ = 0;
    uint64_t sceneLookedAt_ = 0;
    uint32_t sceneCounted_ = 0;
    MissionPlace lastPlace_ = MissionPlace::Game;
    Words<menu::MissionEntry::kMaxPath> last_;
    Words<menu::MissionEntry::kMaxPath> recorded_; // the mission flown last as a recording, in the player's folder
    bool classic_ = false;
    std::string_view nextTrace_; // of the next mission flown
    MenuAction action_;
    int finger_ = -1;                          // the pointer
    int second_ = -1;                          // with it on the encyclopedia's model
    bool two_ = false;                         // the two turn it, until both are lifted
    std::array<std::array<float, 2>, 2> at_{}; // where they are
    std::array<char, 4> letter_{};
    uint64_t time_ = 0;
    uint32_t lastTime_ = 0;
};
} // namespace

MenuEnding runMenu(bridge::Io& io, Screen& screen, const char* words, unsigned length)
{
    std::string_view rest(words, length);

    const auto word = [&rest]
    {
        while (!rest.empty() && rest.front() == ' ')
        {
            rest.remove_prefix(1);
        }

        const std::string_view first = rest.substr(0, rest.find(' '));

        rest.remove_prefix(first.size());

        return first;
    };

    std::string_view trace;
    bool classic = false;

    for (std::string_view next = word(); !next.empty(); next = word())
    {
        const std::string_view value = word();
        const bool look = next == "-renderer" && (value == "modern" || value == "classic");

        if (!look && (next != "-trace" || value.empty()))
        {
            bridge::log(io, "The menu takes -trace <file> and -renderer modern or classic");
            return MenuEnding::Failed;
        }

        classic = look ? value == "classic" : classic;
        trace = look ? trace : value;
    }

    void* const memory = screen.keep(screen.context, static_cast<unsigned>(sizeof(MenuProgram)));
    MenuProgram* const program = memory == nullptr ? nullptr : new (memory) MenuProgram(io, screen, classic);

    if (program == nullptr || !program->open())
    {
        bridge::log(io, "No memory for the menu");
        return MenuEnding::Failed;
    }

    return program->run(trace);
}

} // namespace reborn::player
