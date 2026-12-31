#include "app/GameCopy.h"

#include "app/Files.h"
#include "data/GameFiles.h"
#include "platform/Platform.h"

#include <algorithm>
#include <array>
#include <string>

namespace reborn::app
{

Asked copyGame(Options& options, Dialogs& dialogs)
{
    constexpr std::array<const char*, 2> kNeeded{"FSIM.LBB", "SU27.EXE"};
    const std::string to = pathIn(platform::sharedFolder(), "Game");
    const std::string question =
        std::string("This program needs your own copy of the game: the folder where ") + std::string(data::kGameName) +
        " is installed, with its FSIM.LBB and SU27.EXE.\n\nBring that folder to this device first, for example by the "
        "cable from a computer into Download, then choose it here. It is copied once into the program's own folder, "
        "and yours can be deleted after that.";
    std::string wrong;

    for (;;)
    {
        // Copied in by the cable meanwhile, into this program's own folder.
        options.gameFolder = wrong.empty() ? gameFolderByProgram() : std::string();

        if (!options.gameFolder.empty())
        {
            return Asked::Done;
        }

        if (!dialogs.askQuestion(wrong.empty() ? question : wrong + "\n\n" + question, "Choose the folder", "Quit"))
        {
            return Asked::Quit;
        }

        wrong.clear();

        const platform::DialogPath copy = platform::copyFolder("The game is being copied", to.c_str(), kNeeded);

        if (copy.answer == platform::DialogAnswer::Cancelled)
        {
            platform::log("No folder was copied: given up");

            // The program's end told while the system's window was over it.
            platform::Event event;

            while (platform::pollEvent(event))
            {
            }

            if (platform::quitAsked())
            {
                return Asked::Quit;
            }

            continue;
        }

        if (copy.answer == platform::DialogAnswer::Failed)
        {
            wrong = platform::lastError();
            platform::log(wrong.c_str());

            continue;
        }

        platform::log(("The game's folder was copied to " + to).c_str());

        if (checkGame(to, wrong))
        {
            options.gameFolder = to;
            return Asked::Done;
        }

        // Without the copy's path and the hashes, which are in the log.
        std::string lines = "That folder is another version of the game:";

        for (size_t from = 0; from < wrong.size();)
        {
            const size_t end = std::min(wrong.find('\n', from), wrong.size());
            std::string line = wrong.substr(from, end - from);

            line = line.substr(0, line.find(" (SHA-256"));
            lines += "\n" + (line.starts_with(to) ? line.substr(to.size() + 1) : line);
            from = end + 1;
        }

        wrong = lines;
    }
}

} // namespace reborn::app
