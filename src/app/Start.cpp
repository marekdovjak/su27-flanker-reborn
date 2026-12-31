#include "app/Start.h"

#include "app/Files.h"
#include "app/GameCheck.h"
#include "app/Settings.h"
#include "app/WindowFlight.h"
#include "data/GameFiles.h"
#include "data/ProgramSettings.h"
#include "platform/Platform.h"

#include <algorithm>
#include <array>
#include <span>
#include <vector>

namespace reborn::app
{

namespace
{
constexpr const char* kLogName = "reborn.log";
constexpr const char* kOldLogName = "reborn.old.log";

constexpr const char* kWhatIsNeeded =
    "Su-27 Flanker Reborn needs your own copy of the game: the folder where Su-27 Flanker with the Squadron "
    "Commander's Edition 1.5 is installed (with FSIM.LBB and SU27.EXE of that version).";

void log(const std::string& text)
{
    platform::log(text.c_str());
}

// The folder a path is in; empty: none in it.
std::string folderOf(const std::string& path)
{
    const size_t slash = path.find_last_of("/\\");

    return slash == std::string::npos ? std::string() : path.substr(0, slash);
}

// The names of a folder's folders, in their order.
std::vector<std::string> foldersIn(const std::string& folder)
{
    std::vector<std::string> names;

    platform::listFolder(
        folder.c_str(),
        [](void* user, const char* name, bool isFolder)
        {
            if (isFolder)
            {
                static_cast<std::vector<std::string>*>(user)->push_back(name);
            }
        },
        &names);

    std::sort(names.begin(), names.end());

    return names;
}

// The folder's line written into reborn.ini, its other lines as they are.
void keepGameFolder(const Options& options, const std::string& folder)
{
    std::string user;

    if (!userFolder(options, user))
    {
        return;
    }

    loadSettings(options); // makes a missing file, brings one of an earlier version up to date

    const std::string path = pathIn(user, data::kProgramSettingsName);
    std::vector<uint8_t> bytes;
    std::string error;

    if (!readWholeFile(path, bytes, error))
    {
        log("The game's folder is not kept: " + error);
        return;
    }

    std::vector<char> text(bytes.size() + folder.size() + 16);
    const size_t length =
        folder.size() < data::ProgramSettings::kMaxGameFolder
            ? data::setGameFolderLine(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()),
                                      folder, text)
            : 0;

    if (length == 0)
    {
        log("The game's folder is not kept: its path is too long");
        return;
    }

    if (!writeWholeFile(path, std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(text.data()), length), error))
    {
        log("The game's folder is not kept: " + error);
        return;
    }

    log("Kept in " + path + ": game = " + folder);
}
} // namespace

std::string startLogFile(const Options& options)
{
    std::string user;

    if (platform::hasConsole() || !userFolder(options, user))
    {
        return {};
    }

    const std::string path = pathIn(user, kLogName);
    platform::InputFile last;

    if (last.open(path.c_str()))
    {
        last.close();

        if (!platform::renameFile(path.c_str(), pathIn(user, kOldLogName).c_str()))
        {
            log(std::string("The last log is not kept: ") + platform::lastError());
        }
    }

    if (!platform::openLogFile(path.c_str()))
    {
        log(path + ": the log cannot be made (" + platform::lastError() + ")");
        return {};
    }

    return path;
}

std::string gameFolderOfSettings(const Options& options)
{
    // Only read: a run of a script makes no settings file here.
    std::string user;

    if (!userFolder(options, user))
    {
        return {};
    }

    std::vector<uint8_t> bytes;
    std::string error;

    if (!readWholeFile(pathIn(user, data::kProgramSettingsName), bytes, error))
    {
        return {};
    }

    data::ProgramSettings settings;
    std::array<data::ProgramSettingsProblem, 1> problems{};

    data::readProgramSettings(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()), settings,
                              problems);

    return std::string(settings.gameFolder());
}

std::string gameFolderByProgram()
{
    std::vector<std::string> folders;
    const std::string own = platform::programFolder();

    if (!own.empty())
    {
        folders = {own, pathIn(own, "game")};
    }

    const std::string shared = platform::sharedFolder();

    if (!shared.empty())
    {
        folders.push_back(shared);

        for (const std::string& name : foldersIn(shared))
        {
            folders.push_back(pathIn(shared, name));
        }
    }

    for (const std::string& folder : folders)
    {
        if (checkGameFolder(folder).found)
        {
            return folder;
        }
    }

    return {};
}

bool checkGame(const std::string& folder, std::string& problems)
{
    problems.clear();

    const GameCheck check = checkGameFolder(folder);

    if (check.found)
    {
        log("Found " + std::string(data::kGameName) + " in " + folder);
        return true;
    }

    for (const std::string& problem : check.problems)
    {
        log(problem);
        problems += (problems.empty() ? "" : "\n") + problem;
    }

    log(std::string(data::kGameName) + " was not found in " + folder);

    return false;
}

namespace
{
// Where the system gives the program a folder the person copies into (the iPad, the iPhone), nothing is chosen: the
// person is told what to copy, and it is looked for again when they are back. Never given up, as a program there does
// not end itself.
Asked waitForSharedGame(Options& options, Dialogs& dialogs, const std::string& shared)
{
    while (options.gameFolder.empty())
    {
        std::string there;

        for (const std::string& name : foldersIn(shared))
        {
            const GameCheck check = checkGameFolder(pathIn(shared, name));

            // A folder without the game's files is another thing's; one with a wrong copy is told, its path from the
            // shared folder and without the hashes, which are in the log.
            for (const std::string& problem : check.problems)
            {
                log(problem);

                const size_t hashes = problem.find(" (SHA-256");

                if (hashes != std::string::npos && problem.starts_with(shared))
                {
                    there += "\n\n" + problem.substr(shared.size(), hashes - shared.size());
                }
            }
        }

        dialogs.showMessage(platform::MessageKind::Information,
                            std::string(kWhatIsNeeded) +
                                "\n\nCopy that folder into \"Flanker Reborn\" in the Files app (On My iPad or iPhone), "
                                "or from a computer by the cable, then press OK." +
                                there);
        options.gameFolder = gameFolderByProgram();
    }

    std::string problems;

    return checkGame(options.gameFolder, problems) ? Asked::Done : Asked::Failed;
}
} // namespace

Asked findGame(Options& options, Dialogs& dialogs)
{
    const std::string shared = platform::sharedFolder();

    if (options.gameFolder.empty() && !shared.empty())
    {
        return waitForSharedGame(options, dialogs, shared);
    }

    if (options.gameFolder.empty())
    {
        dialogs.showMessage(platform::MessageKind::Information,
                            std::string(kWhatIsNeeded) +
                                "\n\nPlease choose that folder in the next window. It is only read, and remembered for "
                                "the next start.");
    }

    bool chosen = false;
    std::string first;

    for (;;)
    {
        if (options.gameFolder.empty())
        {
            const platform::DialogAnswer answer =
                dialogs.askFolder("The folder of Su-27 Flanker SCE 1.5", first, options.gameFolder);

            if (answer != platform::DialogAnswer::Chosen)
            {
                return answer == platform::DialogAnswer::Cancelled ? Asked::Quit : Asked::Failed;
            }

            chosen = true;
        }

        std::string problems;

        if (checkGame(options.gameFolder, problems))
        {
            if (chosen)
            {
                keepGameFolder(options, options.gameFolder);
            }

            return Asked::Done;
        }

        if (!dialogs.askQuestion(std::string(data::kGameName) + " was not found in " + options.gameFolder + "\n\n" +
                                     problems + "\n\n" + kWhatIsNeeded,
                                 "Choose another folder", "Quit"))
        {
            return Asked::Quit;
        }

        first = options.gameFolder;
        options.gameFolder.clear();
    }
}

std::string failureText(const std::string& what, const std::string& logFile)
{
    const std::string reason = platform::lastLogLine();

    return what + (reason.empty() ? "" : "\n\n" + reason) + (logFile.empty() ? "" : "\n\nThe log: " + logFile);
}

namespace
{
// A mission or a track chosen in the dialog (a game hosted: a mission alone) into the flight's options; Quit when the
// dialog is cancelled.
Asked askFlight(Dialogs& dialogs, std::string& folder, NetChoice choice, Options& flight, std::string& file)
{
    constexpr std::array<platform::FileFilter, 3> kFilters{{
        {"Missions and tracks (*.mis;*.trk)", "mis;trk"},
        {"Missions (*.mis)", "mis"},
        {"Tracks (*.trk)", "trk"},
    }};
    const bool hosts = choice == NetChoice::Host;
    const std::span<const platform::FileFilter> filters(kFilters);

    for (;;)
    {
        file.clear();

        const platform::DialogAnswer answer =
            dialogs.askFile(hosts ? "A mission to host" : "A mission to fly or a track to play", folder,
                            hosts ? filters.subspan(1, 1) : filters, file);

        if (answer != platform::DialogAnswer::Chosen)
        {
            return answer == platform::DialogAnswer::Cancelled ? Asked::Quit : Asked::Failed;
        }

        folder = folderOf(file);

        const FlightKind kind = flightKindOf(file);

        if (kind == FlightKind::Mission || (kind == FlightKind::Track && !hosts))
        {
            (kind == FlightKind::Mission ? flight.mission : flight.play) = file;
            return Asked::Done;
        }

        log(file + (hosts ? ": not a mission (*.mis)" : ": neither a mission (*.mis) nor a track (*.trk)"));
        dialogs.showMessage(platform::MessageKind::Error, platform::lastLogLine());
    }
}
} // namespace

int runAskedFlights(const Options& options, Dialogs& dialogs, const std::string& logFile)
{
    std::string folder = pathIn(options.gameFolder, "MISSION");
    bool named = !options.mission.empty() || !options.play.empty() || !options.join.empty();

    // What the answers' file chose; asked again when the dialog of files is cancelled, or a joined game is over.
    NetChoice choice = NetChoice::Alone;
    std::string address;
    bool chosen = false;

    for (;;)
    {
        Options flight = options;
        std::string file = options.mission.empty() ? options.play : options.mission;

        if (!named)
        {
            if (!chosen)
            {
                choice = dialogs.askGame(address);

                if (choice == NetChoice::Quit)
                {
                    return 0;
                }

                chosen = true;
            }

            flight.mission.clear();
            flight.play.clear();
            flight.hosts = choice == NetChoice::Host;
            flight.join.clear();

            if (choice == NetChoice::Join)
            {
                flight.join = address;
                file = "the game of " + address;
                chosen = false;
            }
            else
            {
                const Asked asked = askFlight(dialogs, folder, choice, flight, file);

                if (asked == Asked::Failed)
                {
                    return 1;
                }

                if (asked == Asked::Quit)
                {
                    chosen = false;
                    continue;
                }
            }
        }

        named = false;

        const int ended = runWindowFlight(flight);

        if (platform::quitAsked())
        {
            return ended;
        }

        if (ended != 0)
        {
            dialogs.showMessage(platform::MessageKind::Error,
                                failureText("The flight of " + file + " ended with an error.", logFile));
        }
    }
}

} // namespace reborn::app
