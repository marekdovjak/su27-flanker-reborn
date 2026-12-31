// The program's error stream elsewhere than on Windows (.claude/docs/platform.md "The console and the log"): whether
// somebody can read it, and the log's lines written to it as they are.
#if !defined(_WIN32)

#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>

#include <sys/stat.h>
#include <unistd.h>

namespace reborn::platform
{

namespace
{
bool errorStream = false;

// On Linux, the stream a desktop's session gives every program it starts from its menu: the journal's socket (GNOME,
// KDE; systemd names it in JOURNAL_STREAM as "device:inode"), or an older X session's own file of errors.
bool sessionsStream([[maybe_unused]] const struct stat& info)
{
#if defined(__linux__)
    if (S_ISSOCK(info.st_mode))
    {
        const char* const journal = std::getenv("JOURNAL_STREAM");
        char* end = nullptr;
        const unsigned long long device = journal != nullptr ? std::strtoull(journal, &end, 10) : 0;

        if (journal == nullptr || end == journal || *end != ':')
        {
            return false;
        }

        const char* const second = end + 1;
        const unsigned long long inode = std::strtoull(second, &end, 10);

        return end != second && device == static_cast<unsigned long long>(info.st_dev) &&
               inode == static_cast<unsigned long long>(info.st_ino);
    }

    if (S_ISREG(info.st_mode))
    {
        char name[512];
        const ssize_t length = readlink("/proc/self/fd/2", name, sizeof name);

        if (length <= 0)
        {
            return false;
        }

        const std::string_view path(name, static_cast<size_t>(length));
        const size_t slash = path.rfind('/');
        const std::string_view file = slash == std::string_view::npos ? path : path.substr(slash + 1);

        return file.substr(0, 16) == ".xsession-errors";
    }
#endif

    return false;
}
} // namespace

void startPosixConsole()
{
    // A terminal, a pipe or a file is read by somebody. A program started from the desktop has /dev/null (the Mac's
    // Finder), or on Linux what its session gives it, which nobody reads as the program's own console either.
    struct stat info{};

    if (fstat(STDERR_FILENO, &info) != 0)
    {
        errorStream = false;
        return;
    }

    errorStream = isatty(STDERR_FILENO) != 0 || (!S_ISCHR(info.st_mode) && !sessionsStream(info));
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
