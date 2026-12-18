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
        else
        {
            error = "unknown option: " + std::string(argument);
            return false;
        }
    }
    return true;
}

const char* usage()
{
    return "Usage: reborn [--game <folder>] [--frames <n>]\n"
           "  --game <folder>  the folder of Su-27 Flanker SCE 1.5 (FSIM.LBB and SU27.EXE are checked)\n"
           "  --frames <n>     end after n pictures (for tests)\n"
           "  --help, -h       this text\n";
}

} // namespace reborn::app
