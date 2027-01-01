// Runs one of this build's Android programs on the device or in the emulator as if it ran here, so that ctest and the
// tests' scripts (tests/tools/*.cmake) need not know of it (build.md "The tests in the emulator"). A copy of this
// program lies where the build put each Android program, under its name, and the Android program beside it as
// "<name>.android" (`device-run.exe --place <program>...`, after the link): what asks for ".../reborn-headless" runs
// this one. Another copy is "<name>.exe": ctest itself looks for that name, CMake's execute_process for the exact one.
//
// A path of this PC is a path on the device too: the programs run in one folder there (kRoot), in which "C:/Users/..."
// is an ordinary relative path. So the arguments, the paths compiled into the tests and the messages stay as they are.
//   - The program and the files the arguments name are sent when they are new or changed (by size and time); of a
//     "manifest.txt" its whole folder.
//   - What an output option names (--trace, --pictures, ...) is removed there first and brought here after.
//   - trace-diff on traces larger than kLargest runs here, by the PC's own trace-diff: the references of M6g are
//     hundreds of megabytes each, and what is compared here does not stay there. This program's trace in the comparison
//     is the device's all the same.
// Its exit code is the program's; 125 when adb or the device failed.
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include "DeviceRunConfig.h" // kAdb, kPcTraceDiff: this build's (tools/android/CMakeLists.txt)

namespace fs = std::filesystem;

namespace
{

constexpr const char* kRoot = "/data/local/tmp/reborn/pc";
constexpr const char* kAndroid = ".android"; // the Android program's name beside this one: under its own name there
constexpr const char* kTemporary = "/data/local/tmp/reborn/tmp";
constexpr std::uintmax_t kLargest = 16u << 20;
constexpr const char* kCompression = "zstd"; // a trace comes at 150 MB/s, by adb's own choice at 20
constexpr int kFailed = 125;
constexpr int kAttempts = 3;   // of a call of adb
constexpr int kSeconds = 1200; // the longest run there, so that nothing is left running when this side is ended

[[noreturn]] void fail(const std::string& text)
{
    std::fflush(stdout);
    std::fprintf(stderr, "device-run: %s\n", text.c_str());
    std::exit(kFailed);
}

std::string environment(const char* name, const char* otherwise)
{
    char value[1024];
    const DWORD length = GetEnvironmentVariableA(name, value, sizeof value);

    return length > 0 && length < sizeof value ? std::string(value, length) : std::string(otherwise);
}

// An argument as Windows' programs take it apart again.
std::string quotedHere(const std::string& argument)
{
    std::string text = "\"";
    std::size_t slashes = 0;

    for (const char c : argument)
    {
        if (c == '\\')
        {
            ++slashes;
            continue;
        }

        text.append(c == '"' ? slashes * 2 + 1 : slashes, '\\');
        slashes = 0;
        text += c;
    }

    text.append(slashes * 2, '\\');

    return text + '"';
}

// An argument as the device's shell takes it.
std::string quotedThere(std::string_view argument)
{
    std::string text = "'";

    for (const char c : argument)
    {
        if (c == '\'')
        {
            text += "'\\''";
        }
        else
        {
            text += c;
        }
    }

    return text + "'";
}

struct Ended
{
    int code;
    std::string output; // only when it was caught
};

// Runs a program of this PC; its output goes to this one's own, or is caught.
Ended run(const std::vector<std::string>& command, bool caught)
{
    std::string line;

    for (const std::string& word : command)
    {
        line += (line.empty() ? "" : " ") + quotedHere(word);
    }

    SECURITY_ATTRIBUTES inherited{sizeof inherited, nullptr, TRUE};
    HANDLE read = nullptr;
    HANDLE write = nullptr;
    const HANDLE nothing =
        CreateFileA("NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherited, OPEN_EXISTING, 0, nullptr);
    STARTUPINFOA start{};

    start.cb = sizeof start;
    start.dwFlags = STARTF_USESTDHANDLES;
    start.hStdInput = nothing;

    if (caught)
    {
        if (!CreatePipe(&read, &write, &inherited, 0))
        {
            fail("no pipe");
        }

        SetHandleInformation(read, HANDLE_FLAG_INHERIT, 0);
        start.hStdOutput = write;
        start.hStdError = write;
    }
    else
    {
        start.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
        start.hStdError = GetStdHandle(STD_ERROR_HANDLE);
        SetHandleInformation(start.hStdOutput, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
        SetHandleInformation(start.hStdError, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    }

    PROCESS_INFORMATION process{};

    if (!CreateProcessA(nullptr, line.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &start, &process))
    {
        fail("cannot run " + line.substr(0, 300));
    }

    Ended ended{};

    if (caught)
    {
        CloseHandle(write);

        char buffer[4096];
        DWORD count = 0;

        while (ReadFile(read, buffer, sizeof buffer, &count, nullptr) && count > 0)
        {
            ended.output.append(buffer, count);
        }

        CloseHandle(read);
    }

    WaitForSingleObject(process.hProcess, INFINITE);

    DWORD code = 0;

    GetExitCodeProcess(process.hProcess, &code);
    ended.code = static_cast<int>(code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    CloseHandle(nothing);

    return ended;
}

std::vector<std::string> adb(std::vector<std::string> words)
{
    static const std::string serial = environment("REBORN_ANDROID_SERIAL", "emulator-5590");
    std::vector<std::string> command{kAdb, "-s", serial};

    command.insert(command.end(), words.begin(), words.end());

    return command;
}

// Whether to call adb once more: on a PC with much else to do its server sometimes does not answer in time, and the
// client then takes it for dead. Every call here can be made again.
bool again(int& attempt)
{
    if (++attempt >= kAttempts)
    {
        return false;
    }

    std::fprintf(stderr, "device-run: adb failed, once more\n");
    Sleep(3000);

    return true;
}

std::string must(std::vector<std::string> words)
{
    Ended ended{};
    int attempt = 0;

    do
    {
        ended = run(adb(words), true);
    } while (ended.code != 0 && again(attempt));

    if (ended.code != 0)
    {
        fail("adb " + words.front() + " ended with " + std::to_string(ended.code) + ": " + ended.output);
    }

    return ended.output;
}

std::string slashed(const fs::path& path)
{
    return path.lexically_normal().generic_string();
}

std::string there(const std::string& path)
{
    return std::string(kRoot) + "/" + path;
}

long long unixTime(const fs::path& path)
{
    WIN32_FILE_ATTRIBUTE_DATA data{};

    if (!GetFileAttributesExA(path.string().c_str(), GetFileExInfoStandard, &data))
    {
        return -1;
    }

    ULARGE_INTEGER time{};

    time.LowPart = data.ftLastWriteTime.dwLowDateTime;
    time.HighPart = data.ftLastWriteTime.dwHighDateTime;

    return static_cast<long long>(time.QuadPart / 10000000u) - 11644473600ll;
}

// Sends the files the device has not, or has in another state. One program at a time: two tests starting together need
// the same files.
void send(std::vector<std::string> files, const std::vector<std::string>& folders, const std::string& program)
{
    const HANDLE one = CreateMutexA(nullptr, FALSE, "Local\\reborn-device-run");

    WaitForSingleObject(one, INFINITE);

    std::string question = "stat -c '%s %Y %n'";

    for (const std::string& file : files)
    {
        question += " " + quotedThere(there(file));
    }

    for (const std::string& folder : folders)
    { // its files by the shell's *: a list of them all can be too long a line
        question += " " + quotedThere(there(folder)) + "/*";

        for (const fs::directory_entry& entry : fs::directory_iterator(folder))
        {
            if (entry.is_regular_file())
            {
                files.push_back(slashed(entry.path()));
            }
        }
    }

    // A file that is not there makes stat fail: only the lines count.
    Ended answer{};
    int attempt = 0;

    do
    {
        answer = run(adb({"shell", "-n", question + " 2>/dev/null; echo device-run"}), true);
    } while (answer.output.find("device-run") == std::string::npos && again(attempt));

    if (answer.output.find("device-run") == std::string::npos)
    {
        ReleaseMutex(one);
        fail("no answer of the device: " + answer.output);
    }

    for (const std::string& file : files)
    {
        const std::string here = file == program ? file + kAndroid : file;
        const std::string line =
            std::to_string(fs::file_size(here)) + " " + std::to_string(unixTime(here)) + " " + there(file);

        if (answer.output.find(line + "\n") == std::string::npos &&
            answer.output.find(line + "\r") == std::string::npos)
        {
            must({"push", "-z", kCompression, here, there(file)});

            if (file == program)
            {
                must({"shell", "-n", "chmod 755 " + quotedThere(there(file))});
            }
        }
    }

    ReleaseMutex(one);
    CloseHandle(one);
}

bool isOutputOption(const std::string& argument)
{
    static const std::string_view options[] = {"--trace", "--pictures", "--record", "--debriefing", "--picture"};

    return std::find(std::begin(options), std::end(options), argument) != std::end(options);
}

// Puts this program in the place of an Android one, moved beside it. The copy has the Android program's time: Ninja
// takes an output newer than what it noted at the link for one to be linked again.
void place(const fs::path& own, const fs::path& program)
{
    fs::path android = program;

    android += kAndroid;

    std::FILE* file = nullptr;
    char magic[4]{};

    if (fopen_s(&file, program.string().c_str(), "rb") == 0)
    {
        const std::size_t count = std::fread(magic, 1, sizeof magic, file);

        std::fclose(file);

        if (count == sizeof magic && std::string_view(magic, sizeof magic) == "\x7f"
                                                                              "ELF")
        {
            fs::rename(program, android); // over the one before
        }
    }

    if (!fs::exists(android))
    {
        fail(program.string() + ": neither an Android program nor one moved aside");
    }

    fs::copy_file(own, program, fs::copy_options::overwrite_existing);
    fs::last_write_time(program, fs::last_write_time(android));
    fs::copy_file(own, program.string() + ".exe", fs::copy_options::overwrite_existing);
}

} // namespace

int main(int count, char** words)
{
    char own[MAX_PATH * 4];

    GetModuleFileNameA(nullptr, own, sizeof own);

    fs::path file = own;

    if (count > 1 && std::string_view(words[1]) == "--place" && file.filename() == "device-run.exe")
    {
        try
        {
            for (int i = 2; i < count; ++i)
            {
                place(file, words[i]);
            }
        }
        catch (const fs::filesystem_error& error)
        {
            fail(error.what());
        }

        return 0;
    }

    if (file.extension() == ".exe")
    {
        file.replace_extension();
    }

    const std::string program = slashed(file);
    const std::string name = file.filename().string();

    if (!fs::exists(program + kAndroid))
    {
        fail(program + kAndroid + ": no Android program beside this one");
    }

    const std::vector<std::string> arguments(words + 1, words + count);

    if (environment("ANDROID_ADB_SERVER_PORT", "").empty())
    {
        SetEnvironmentVariableA("ANDROID_ADB_SERVER_PORT", "5047"); // this project's own (tools/android/common.sh)
    }

    // What goes there and what comes back: whole paths only; a relative one is a file of the device's own, in the
    // folder of the same name as this one's. The unit tests have whole paths compiled in.
    std::vector<std::string> inputs{program};
    std::vector<std::string> folders;
    std::vector<std::string> outputs;
    bool whole = name == "reborn_unit_tests";
    std::uintmax_t largest = 0;
    const bool samples = name.ends_with("_samples"); // their only argument is the folder they write

    for (std::size_t i = 0; i < arguments.size(); ++i)
    {
        const fs::path path = arguments[i];

        if (!path.is_absolute())
        {
            continue;
        }

        whole = true;

        std::error_code error;

        if (samples || (i > 0 && isOutputOption(arguments[i - 1])))
        {
            outputs.push_back(slashed(path));
        }
        else if (fs::is_regular_file(path, error))
        {
            if (path.filename() == "manifest.txt")
            {
                folders.push_back(slashed(path.parent_path()));
            }
            else
            {
                inputs.push_back(slashed(path));
                largest = std::max(largest, fs::file_size(path));
            }
        }
    }

    if (name == "trace-diff" && largest > kLargest && fs::exists(kPcTraceDiff))
    {
        std::vector<std::string> command{kPcTraceDiff};

        command.insert(command.end(), arguments.begin(), arguments.end());

        return run(command, false).code;
    }

    send(inputs, folders, program);

    std::string command = "mkdir -p " + quotedThere(kTemporary);

    for (const std::string& output : outputs)
    {
        command += " " + quotedThere(there(slashed(fs::path(output).parent_path())));

        if (samples || fs::is_directory(output))
        {
            command += " " + quotedThere(there(output));
        }
    }

    std::string removal;

    for (const std::string& output : outputs)
    {
        removal += " " + quotedThere(there(output));
    }

    if (!removal.empty())
    {
        command = "rm -rf" + removal + "; " + command;
    }

    const std::string folder = whole ? std::string(kRoot) : there(slashed(fs::current_path()));

    command += "; mkdir -p " + quotedThere(folder) + "; cd " + quotedThere(folder) + " && TMPDIR=" + kTemporary +
               " timeout -k 5 " + std::to_string(kSeconds) + " " + quotedThere(there(program));

    for (const std::string& argument : arguments)
    {
        command += " " + quotedThere(argument);
    }

    // The program's own small codes come back moved, so that adb's own failure (1) is not taken for one of them.
    command += "; code=$?; [ $code -lt 20 ] && code=$((code + 100)); exit $code";
    std::fflush(stdout);

    int code = 0;
    int attempt = 0;

    do
    {
        code = run(adb({"shell", "-n", command}), false).code; // under 100: adb's own
    } while (code < 100 && again(attempt));

    if (code < 100)
    {
        fail("adb shell ended with " + std::to_string(code));
    }

    if (code < 120)
    {
        code -= 100;
    }

    for (const std::string& output : outputs)
    {
        const std::string state =
            must({"shell", "-n", "stat -c '%F' " + quotedThere(there(output)) + " 2>/dev/null; true"});

        if (state.empty())
        {
            continue; // the program ended before it wrote anything
        }

        if (state.starts_with("directory"))
        {
            const fs::path parent = fs::path(output).parent_path();

            fs::create_directories(parent);
            must({"pull", "-z", kCompression, "-a", there(output), slashed(parent)});
        }
        else
        {
            must({"pull", "-z", kCompression, "-a", there(output), output});

            if (fs::file_size(output) > kLargest)
            {
                must({"shell", "-n", "rm -f " + quotedThere(there(output))});
            }
        }
    }

    return code;
}
