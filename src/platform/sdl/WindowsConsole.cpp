// The program's console on Windows (.claude/docs/platform.md "The console and the log"): a console of this process's
// alone freed at the start, the log's lines written to the error stream and the debugger. windows.h stays here.
#if defined(_WIN32)

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <string>
#include <string_view>

namespace reborn::platform
{

namespace
{
// The error stream as the process got it: null when there is none (started from Explorer without a console).
HANDLE errorStream = nullptr;
bool errorIsConsole = false;

std::wstring wide(std::string_view text)
{
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring result(static_cast<size_t>(size > 0 ? size : 0), L'\0');

    if (size > 0)
    {
        MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size);
    }

    return result;
}
} // namespace

void startWindowsConsole()
{
    HANDLE stream = GetStdHandle(STD_ERROR_HANDLE);

    if (stream == nullptr || stream == INVALID_HANDLE_VALUE)
    {
        return;
    }

    DWORD mode = 0;

    if (GetConsoleMode(stream, &mode))
    {
        // Windows before 11 24H2 knows not the manifest's consoleAllocationPolicy: the console it made for this
        // process alone (a double click) goes before anything is shown. A stream redirected is never one.
        DWORD ids[2] = {};

        if (GetConsoleProcessList(ids, 2) == 1)
        {
            FreeConsole();
            return;
        }

        errorIsConsole = true;
    }
    else if (GetFileType(stream) == FILE_TYPE_UNKNOWN)
    {
        return; // a handle of nothing
    }

    errorStream = stream;
}

bool windowsErrorStream()
{
    return errorStream != nullptr;
}

void writeWindowsLog(std::string_view line)
{
    const std::string text = std::string(line) + "\r\n";
    const std::wstring wideText = wide(text);

    OutputDebugStringW(wideText.c_str());

    DWORD written = 0;

    if (errorIsConsole)
    {
        WriteConsoleW(errorStream, wideText.data(), static_cast<DWORD>(wideText.size()), &written, nullptr);
    }
    else if (errorStream != nullptr)
    {
        WriteFile(errorStream, text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
    }
}

} // namespace reborn::platform

#endif
