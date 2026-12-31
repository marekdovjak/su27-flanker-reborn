// Files the system gives the program (platform.md "A file given by the system"), and what the menu does with them
// (sharing.md "Received as a file"), by the application's own sources: in a folder made here, of missions put together
// here. The system's own way in is SDL's event, and on Windows the message of a drop.
#include "app/Files.h"
#include "app/ReceivedFiles.h"
#include "gl/GlTestContext.h"
#include "platform/Platform.h"
#include "platform/sdl/GivenFiles.h"
#include "unit/data/MissionSample.h"

#include <SDL3/SDL.h>
#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <shellapi.h>
#include <shlobj.h>
#endif

namespace app = reborn::app;
namespace data = reborn::data;
namespace menu = reborn::menu;
namespace platform = reborn::platform;
namespace ui = reborn::ui;
using platform::GivenState;

namespace
{
using Bytes = std::vector<uint8_t>;

Bytes made(std::string_view title, bool track = false)
{
    reborn::test::MissionSample file;

    file.head(title, "", 0);
    file.group(1, 0, 1, 4);
    file.add(0, 2);

    if (track)
    {
        file.add(0xD, 2);
        file.add(32, 1);
        file.add(0x61, 1);
        file.add(0x1E, 1);
    }

    return {file.whole().begin(), file.whole().end()};
}

std::vector<std::string> namesIn(const std::string& folder)
{
    std::vector<std::string> names;

    platform::listFolder(
        folder.c_str(), [](void* user, const char* name, bool)
        { static_cast<std::vector<std::string>*>(user)->push_back(name); }, &names);
    std::sort(names.begin(), names.end());

    return names;
}

struct Given
{
    bool dropped = false;
    GivenState state = GivenState::Unreadable;
    uint32_t count = 0;
    std::string name;
    std::string error;
    Bytes bytes;
};

std::vector<Given> all()
{
    std::vector<Given> list;
    platform::GivenFile file;

    while (platform::nextGivenFile(file))
    {
        list.push_back(
            {file.dropped, file.state, file.count, file.name, file.error, Bytes(file.bytes.begin(), file.bytes.end())});
    }

    return list;
}

// A folder of files to be given and a player's folder, away when the test ends.
struct Folders
{
    app::MissionFolders at{"given-tests/game", "given-tests/user"};

    Folders()
    {
        all(); // nothing of another case
        away();
        REQUIRE(platform::makeFolder("given-tests/game/MISSION"));
        REQUIRE(platform::makeFolder("given-tests/user"));
        REQUIRE(platform::makeFolder("given-tests/from/A folder.MIS"));
    }

    ~Folders()
    {
        away();
    }

    Folders(const Folders&) = delete;
    Folders& operator=(const Folders&) = delete;

    static void away()
    {
        for (const char* folder :
             {"given-tests/user/missions", "given-tests/user/tracks", "given-tests/user", "given-tests/game/MISSION",
              "given-tests/game", "given-tests/from/A folder.MIS", "given-tests/from", "given-tests"})
        {
            for (const std::string& name : namesIn(folder))
            {
                SDL_RemovePath((std::string(folder) + "/" + name).c_str());
            }

            SDL_RemovePath(folder);
        }
    }

    static std::string write(const std::string& path, const Bytes& bytes)
    {
        std::string error;

        REQUIRE_MESSAGE(app::writeWholeFile("given-tests/" + path, bytes, error), error);

        return "given-tests/" + path;
    }

    static Bytes read(const std::string& path)
    {
        Bytes bytes;
        std::string error;

        REQUIRE_MESSAGE(app::readWholeFile("given-tests/" + path, bytes, error), error);

        return bytes;
    }
};

// The menu with the folders' files in its list, as its window has it.
struct Shown
{
    std::vector<menu::MissionEntry> entries = std::vector<menu::MissionEntry>(200);
    std::vector<uint16_t> shown = std::vector<uint16_t>(200);
    menu::MissionList list{entries, shown};
    std::vector<ui::Shape> shapes = std::vector<ui::Shape>(16384);
    ui::Canvas canvas{shapes};
    std::vector<char> spoken = std::vector<char>(65536);
    ui::Ui ui{canvas, spoken};
    std::unique_ptr<menu::Menu> menu;
    app::ReceivedFiles received;
    uint64_t now = 1000;
    const Folders& folders;

    explicit Shown(const Folders& made) : folders(made)
    {
        menu = std::make_unique<menu::Menu>(list, menu::MenuFacts{true, false, "1.2.3"});
        menu->setArea(ui, {});
        find();
        build();
    }

    void find()
    {
        menu->keepChosen();
        list.clear();
        app::findMissions(folders.at, list);

        while (app::readMissions(folders.at, list, 1000000))
        {
        }

        menu->findChosen();
    }

    menu::MenuAction build(const ui::Input& input = {})
    {
        ui.begin(input, now);

        const menu::MenuAction action = menu->build(ui);

        ui.end();

        return action;
    }

    bool look()
    {
        const bool changed = received.look(folders.at, list, *menu);

        build();

        return changed;
    }

    bool says(std::string_view text)
    {
        build();
        return ui.spoken().find(text) != std::string_view::npos;
    }

    // Pressed, and what it asks done as the menu's window does.
    void tap(std::string_view name)
    {
        CAPTURE(std::string(name));
        now += 2000;
        build();

        ui::Box box;

        REQUIRE(ui.find(name, box));

        ui::Input input;

        ui.toPixels(box.x + box.w / 2.0f, box.y + box.h / 2.0f, input.x, input.y);
        input.kind = ui::Input::Kind::Down;
        build(input);
        input.kind = ui::Input::Kind::Up;

        const menu::MenuAction action = build(input);

        if (action.what == menu::MenuAction::What::Sharing && received.asks() &&
            received.take(action.ask, folders.at.player, *menu))
        {
            find();
        }

        now += 2000;
        build();
    }
};

void open(const std::string& path)
{
    platform::holdFileAt(path.c_str(), false);
}
} // namespace

TEST_CASE("given files: read whole, once, under their own name")
{
    const Folders folders;
    const Bytes dawn = made("Dawn");

    open(folders.write("from/Dawn patrol.mis", dawn));
    SDL_RemovePath("given-tests/from/Dawn patrol.mis"); // it is held, not the path
    open(folders.write("from/empty.trk", {}));
    open("given-tests/from/A folder.MIS/");
    open("given-tests/from/nothing.MIS");

    const std::vector<Given> files = all();

    REQUIRE(files.size() == 4);
    CHECK_FALSE(files[0].dropped);
    CHECK(files[0].state == GivenState::Whole);
    CHECK(files[0].name == "Dawn patrol.mis");
    CHECK(files[0].bytes == dawn);
    CHECK(files[1].state == GivenState::Whole);
    CHECK(files[1].bytes.empty());
    CHECK(files[2].state == GivenState::Folder);
    CHECK(files[2].name == "A folder.MIS");
    CHECK(files[3].state == GivenState::Unreadable);
    CHECK(files[3].name == "nothing.MIS");
    CHECK_FALSE(files[3].error.empty());
    CHECK(all().empty());
}

TEST_CASE("given files: too large, too many, and those still being read")
{
    const Folders folders;

    open(folders.write("from/most.mis", Bytes(platform::kMostGivenBytes)));
    open(folders.write("from/large.mis", Bytes(platform::kMostGivenBytes + 1)));

    std::vector<Given> files = all();

    REQUIRE(files.size() == 2);
    CHECK(files[0].state == GivenState::Whole);
    CHECK(files[0].bytes.size() == platform::kMostGivenBytes);
    CHECK(files[1].state == GivenState::TooLarge);
    CHECK(files[1].bytes.empty());

    // Of all of them no more than four of the largest are held.
    for (int i = 0; i < 6; ++i)
    {
        open("given-tests/from/most.mis");
    }

    files = all();
    REQUIRE(files.size() == 5);
    CHECK(files[3].state == GivenState::Whole);
    CHECK(files[4].state == GivenState::NoRoom);
    CHECK(files[4].count == 2);

    const std::string tiny = folders.write("from/small.mis", {1});

    for (int i = 0; i < 100; ++i)
    {
        open(tiny);
    }

    files = all();
    REQUIRE(files.size() == 65);
    CHECK(files[64].state == GivenState::NoRoom);
    CHECK(files[64].count == 36);

    // The room is there again.
    open(tiny);
    platform::countReading(1);
    CHECK(all().empty()); // one more is on its way
    platform::countReading(-1);
    CHECK(all().size() == 1);
}

TEST_CASE("given files: dropped onto the window, only while they are wanted")
{
    platform::Window* const window = glTestWindow();

    if (window == nullptr)
    {
        return;
    }

    const Folders folders;
    const Bytes dawn = made("Dawn");
    const std::string mission = folders.write("from/DAWN.MIS", dawn);

    window->giveFile(mission.c_str(), true);
    CHECK(all().empty()); // a window opens so
    window->takeDrops(true);
    window->giveFile(mission.c_str(), true);
    window->giveFile(mission.c_str(), false);

    std::vector<Given> files = all();

    REQUIRE(files.size() == 2);
    CHECK(files[0].dropped);
    CHECK(files[0].name == "DAWN.MIS");
    CHECK(files[0].bytes == dawn);
    CHECK_FALSE(files[1].dropped);
    window->takeDrops(false);
    window->giveFile(mission.c_str(), true);
    window->giveFile(mission.c_str(), false); // opened with the program: it waits, a flight long too
    files = all();
    REQUIRE(files.size() == 1);
    CHECK_FALSE(files[0].dropped);

    platform::Event event;

    while (platform::pollEvent(event))
    {
    }
}

#if defined(_WIN32)
TEST_CASE("given files: Windows' own message of a drop, several files at once")
{
    platform::Window* const window = glTestWindow();
    int count = 0;
    SDL_Window** const windows = SDL_GetWindows(&count);

    if (window == nullptr || windows == nullptr || count == 0)
    {
        SDL_free(static_cast<void*>(windows));
        return;
    }

    const HWND handle = static_cast<HWND>(
        SDL_GetPointerProperty(SDL_GetWindowProperties(windows[0]), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));

    SDL_free(static_cast<void*>(windows));
    REQUIRE(handle != nullptr);

    const Folders folders;
    const Bytes dawn = made("Dawn");

    folders.write("from/\u010Cierny.MIS", dawn); // a name that is not of this computer's 8-bit letters
    folders.write("from/DAWN.TRK", made("Dawn", true));

    wchar_t here[MAX_PATH]{};

    REQUIRE(GetCurrentDirectoryW(MAX_PATH, here) != 0);

    const auto drop = [&]
    {
        std::wstring paths;

        for (const wchar_t* name : {L"\u010Cierny.MIS", L"DAWN.TRK", L"A folder.MIS"})
        {
            paths += std::wstring(here) + L"\\given-tests\\from\\" + name;
            paths += L'\0';
        }

        paths += L'\0';

        const size_t size = paths.size() * sizeof(wchar_t);
        const HGLOBAL memory = GlobalAlloc(GHND, sizeof(DROPFILES) + size);

        REQUIRE(memory != nullptr);

        auto* const head = static_cast<DROPFILES*>(GlobalLock(memory));

        head->pFiles = sizeof(DROPFILES);
        head->fWide = TRUE;
        std::copy_n(paths.data(), paths.size(), reinterpret_cast<wchar_t*>(head + 1));
        GlobalUnlock(memory);
        PostMessageW(handle, WM_DROPFILES, reinterpret_cast<WPARAM>(memory), 0); // the window frees it

        platform::Event event;

        while (platform::pollEvent(event))
        {
        }

        return all();
    };

    window->takeDrops(true);

    const std::vector<Given> files = drop();

    REQUIRE(files.size() == 3);
    CHECK(files[0].dropped);
    CHECK(files[0].name == "\u010Cierny.MIS");
    CHECK(files[0].bytes == dawn);
    CHECK(files[1].state == GivenState::Whole);
    CHECK(files[2].state == GivenState::Folder);
    window->takeDrops(false);
    CHECK(drop().empty());
}
#endif

TEST_CASE("received files: one is asked about, kept, shown in its list")
{
    const Folders folders;
    Shown p(folders);

    CHECK_FALSE(p.look());

    const Bytes dawn = made("Dawn patrol");

    open(folders.write("from/dawn.mis", dawn));
    CHECK(p.look());
    CHECK(p.received.asks());
    CHECK(p.says("Keep this mission?"));
    CHECK(p.says("From another app on this"));
    CHECK(p.says("Dawn patrol"));
    CHECK(p.says("dawn.MIS")); // as it will be called
    CHECK(namesIn(folders.at.player).empty());

    // What comes meanwhile waits for this one's end.
    open(folders.write("from/other.trk", made("Dawn, flown", true)));
    CHECK_FALSE(p.look());
    CHECK(p.says("Keep this mission?"));
    p.tap("keep-shared");
    CHECK(p.says("It is yours"));
    CHECK(p.says("Among your missions as dawn.MIS"));
    CHECK(folders.read("user/missions/dawn.MIS") == dawn);
    p.tap("show-shared");
    CHECK_FALSE(p.received.asks());
    CHECK(p.says("missions/dawn.MIS"));
    CHECK(p.look());
    CHECK(p.says("Keep this recording?"));
    p.tap("refuse");
    CHECK_FALSE(p.received.asks());
    CHECK_FALSE(p.look());
    CHECK(namesIn(folders.at.player) == std::vector<std::string>{"missions"});

    // The same bytes again: it is there already, nothing is asked and nothing written.
    open("given-tests/from/dawn.mis");
    CHECK(p.look());
    CHECK(p.says("You have this mission already"));
    CHECK(p.says("missions/dawn.MIS"));
    p.tap("show-shared");
    CHECK(namesIn("given-tests/user/missions") == std::vector<std::string>{"dawn.MIS"});

    // Another mission of that name is one more. What came of the last file gives way to the question about the next.
    open("given-tests/from/dawn.mis");
    CHECK(p.look());
    CHECK_FALSE(p.look());
    CHECK(p.says("You have this mission already"));
    open(folders.write("from/dawn.mis", made("Dusk")));
    CHECK(p.look());
    CHECK(p.says("Keep this mission?"));
    p.tap("keep-shared");
    CHECK(p.says("Among your missions as dawn-2.MIS"));
    CHECK(folders.read("user/missions/dawn.MIS") == dawn);
}

TEST_CASE("received files: what a file is, when its name does not say it")
{
    const Folders folders;
    Shown p(folders);

    open(folders.write("from/dawn.mis.txt", made("Dawn")));
    CHECK(p.look());
    CHECK(p.says("Keep this mission?"));
    p.tap("refuse");
    open(folders.write("from/attachment", made("Dawn, flown", true)));
    CHECK(p.look());
    CHECK(p.says("Keep this recording?"));
    p.tap("keep-shared");
    CHECK(namesIn("given-tests/user/tracks").size() == 1);
}

TEST_CASE("received files: several are one question")
{
    const Folders folders;

    folders.write("game/MISSION/G.MIS", made("The game's"));

    Shown p(folders);

    for (int i = 1; i <= 4; ++i)
    {
        open(folders.write("from/m" + std::to_string(i) + ".mis", made("Mission " + std::to_string(i))));
    }

    open(folders.write("from/r.trk", made("Flown", true)));
    open(folders.write("from/notes.txt", {'n', 'o', 't', 'e', 's'}));
    open(folders.write("from/copy.mis", made("The game's")));
    CHECK(p.look());
    CHECK(p.says("Keep these 5 files?"));
    CHECK(p.says("4 missions and 1 recording"));
    CHECK(p.says("Mission 3"));
    CHECK_FALSE(p.says("Mission 4"));
    CHECK(p.says("and 2 more"));
    CHECK(p.says("2 more are left out. notes.txt: it is no mission and no recording of this game."));
    p.tap("refuse");
    CHECK(namesIn(folders.at.player).empty());

    open("given-tests/from/m1.mis");
    open("given-tests/from/r.trk");
    CHECK(p.look());
    CHECK(p.says("Keep these 2 files?"));
    CHECK_FALSE(p.says("left out"));
    p.tap("keep-shared");
    CHECK(p.says("They are yours"));
    CHECK(p.says("1 mission and 1 recording, now among your own."));
    CHECK(folders.read("user/missions/m1.MIS") == made("Mission 1"));
    CHECK(folders.read("user/tracks/r.TRK") == made("Flown", true));
    p.tap("show-shared");
    CHECK(p.says("missions/m1.MIS"));

    // One that can be kept beside one that cannot: the question about the one, and why not the other.
    open("given-tests/from/m2.mis");
    open("given-tests/from/A folder.MIS");
    CHECK(p.look());
    CHECK(p.says("Keep this mission?"));
    CHECK(p.says("A folder.MIS is left out: it is a folder"));
    p.tap("refuse");
}

TEST_CASE("received files: what cannot be kept says why, and nothing is written")
{
    const Folders folders;
    Shown p(folders);

    const auto refused = [&](const std::string& path, std::string_view why)
    {
        CAPTURE(path);
        open(path);
        CHECK(p.look());
        CHECK_FALSE(p.received.asks());
        CHECK(p.says("This cannot be kept"));
        CHECK(p.says(why));
        CHECK(p.says("Nothing was written."));
        CHECK_FALSE(p.look()); // under the message
        p.tap("ok");
        CHECK(namesIn(folders.at.player).empty());
    };

    refused(folders.write("from/photo.jpg", Bytes(5000, 0xD8)), "it is no mission and no recording of this game");

    Bytes cut = made("Dawn");

    cut.resize(20);
    refused(folders.write("from/cut.mis", cut), "this mission cannot be flown: ");
    refused(folders.write("from/mission.trk", made("Dawn")), "this recording cannot be played: ");
    refused(folders.write("from/empty.mis", {}), "this mission cannot be flown: ");
    refused("given-tests/from/A folder.MIS", "it is a folder");
    refused(folders.write("from/large.mis", Bytes(platform::kMostGivenBytes + 1)), "it is larger than 16 MB");
    refused("given-tests/from/nothing.MIS", "it cannot be read (");

    const std::string longest = std::string(58, 'x') + "\u010D\u010D\u010D"; // cut between the letters

    refused(folders.write("from/" + longest, {1}), std::string(58, 'x') + "\u010D\u2026: ");

    for (int i = 0; i < 9; ++i)
    {
        open("given-tests/from/photo.jpg");
    }

    CHECK(p.look());
    CHECK(p.says("None of these can be kept"));
    CHECK(p.says("And 3 more."));
    p.tap("ok");

    // The player's folder cannot be written: said after the yes.
    folders.write("user/missions", {1}); // a file where the folder should be
    open(folders.write("from/dawn.mis", made("Dawn")));
    CHECK(p.look());
    p.tap("keep-shared");
    CHECK(p.says("The mission was not kept"));
    CHECK(p.says("Nothing was written."));
    p.tap("close-shared");
    CHECK_FALSE(p.received.asks());
}
