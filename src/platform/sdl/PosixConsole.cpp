// The program's error stream elsewhere than on Windows (.claude/docs/platform.md "The console and the log"): whether
// somebody can read it, and the log's lines written to it as they are.
#if !defined(_WIN32)

#include <cstdio>
#include <string>
#include <string_view>

#include <sys/stat.h>
#include <unistd.h>

namespace reborn::platform
{

namespace
{
bool errorStream = false;
} // namespace

void startPosixConsole()
{
    // A terminal, a pipe or a file. A program started from the desktop has /dev/null (the Mac's Finder), or on
    // Linux what its session gives it (a socket or a file).
    struct stat info{};
    errorStream = fstat(STDERR_FILENO, &info) == 0 && (!S_ISCHR(info.st_mode) || isatty(STDERR_FILENO) != 0);
}

bool posixErrorStream()
{
    return errorStream;
}

void writePosixLog(std::string_view line)
{
    const std::string text = std::string(line) + "\n";
    std::fwrite(text.data(), 1, text.size(), stderr); // not buffered
}

} // namespace reborn::platform

#endif
