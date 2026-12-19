#include "app/CommandLine.h"

#include <charconv>
#include <string_view>

namespace reborn::app
{

bool parseCommandLine(int argc, char** argv, Options& options, std::string& error)
{
    for (int i = 1; i < argc; ++i)
    {
        const std::string_view argument = argv[i];
        auto value = [&](std::string_view& out)
        {
            if (i + 1 >= argc)
            {
                error = std::string(argument) + " needs a value";
                return false;
            }
            out = argv[++i];
            return true;
        };

        if (argument == "--help" || argument == "-h")
        {
            options.help = true;
        }
        else if (argument == "--game")
        {
            std::string_view folder;
            if (!value(folder))
            {
                return false;
            }
            if (folder.empty())
            {
                error = "--game needs a folder";
                return false;
            }
            options.gameFolder = folder;
        }
        else if (argument == "--frames")
        {
            std::string_view text;
            if (!value(text))
            {
                return false;
            }
            int64_t frames = 0;
            const auto [end, result] = std::from_chars(text.data(), text.data() + text.size(), frames);
            if (result != std::errc{} || end != text.data() + text.size() || frames < 0)
            {
                error = "--frames needs a number of pictures, 0 or more: " + std::string(text);
                return false;
            }
            options.frames = frames;
        }
        else if (argument == "--view")
        {
            options.view = true;
            // The file is optional: a next argument that is not an option.
            if (i + 1 < argc && argv[i + 1][0] != '-' && argv[i + 1][0] != '\0')
            {
                options.viewFile = argv[++i];
            }
        }
        else if (argument == "--capture" || argument == "--user")
        {
            std::string_view text;
            if (!value(text))
            {
                return false;
            }
            if (text.empty())
            {
                error = std::string(argument) + (argument == "--user" ? " needs a folder" : " needs a file");
                return false;
            }
            (argument == "--user" ? options.userFolder : options.capture) = text;
        }
        else
        {
            error = "unknown option: " + std::string(argument);
            return false;
        }
    }
    if (options.view && options.gameFolder.empty())
    {
        error = "--view needs the game: --game <folder>";
        return false;
    }
    if (!options.capture.empty() && !options.view)
    {
        error = "--capture needs --view: it writes the viewer's page";
        return false;
    }
    return true;
}

const char* usage()
{
    return "Usage: reborn [--game <folder>] [--view [<file>] [--capture <file>]] [--user <folder>] [--frames <n>]\n"
           "  --game <folder>   the folder of Su-27 Flanker SCE 1.5 (FSIM.LBB and SU27.EXE are checked)\n"
           "  --view [<file>]   the data viewer: the game's palette, pictures and fonts, from the page of the file\n"
           "                    (sw00.img, SU27.PCX, fint8x16.fnt, palette, ...); keys: Right, Left, Page Down,\n"
           "                    Page Up, Home, End, Escape\n"
           "  --capture <file>  writes the first page shown as a BMP into the user's folder (a relative name) or\n"
           "                    the path given; with --frames 0 without showing it\n"
           "  --user <folder>   the user's folder, in place of the system's\n"
           "  --frames <n>      end after n pictures (for tests)\n"
           "  --help, -h        this text\n";
}

} // namespace reborn::app
