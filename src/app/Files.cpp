#include "app/Files.h"

#include "platform/Platform.h"

#include <array>

namespace reborn::app
{

std::string pathIn(const std::string& folder, std::string_view name)
{
    const char separator = folder.find('\\') != std::string::npos && folder.find('/') == std::string::npos ? '\\' : '/';
    std::string path = folder;

    if (!path.empty() && path.back() != '/' && path.back() != '\\')
    {
        path += separator;
    }

    path += name;

    return path;
}

bool isAbsolutePath(std::string_view path)
{
    if (!path.empty() && (path[0] == '/' || path[0] == '\\'))
    {
        return true;
    }

    const bool drive = path.size() >= 3 && ((path[0] >= 'A' && path[0] <= 'Z') || (path[0] >= 'a' && path[0] <= 'z')) &&
                       path[1] == ':' && (path[2] == '/' || path[2] == '\\');

    return drive;
}

bool readWholeFile(const std::string& path, std::vector<uint8_t>& bytes, std::string& error)
{
    bytes.clear();

    platform::InputFile file;

    if (!file.open(path.c_str()))
    {
        error = path + ": cannot be opened (" + platform::lastError() + ")";
        return false;
    }

    std::array<uint8_t, 64 * 1024> buffer;

    while (const size_t count = file.read(buffer.data(), buffer.size()))
    {
        bytes.insert(bytes.end(), buffer.data(), buffer.data() + count);
    }

    if (file.failed())
    {
        error = path + ": cannot be read (" + platform::lastError() + ")";
        return false;
    }

    return true;
}

bool writeWholeFile(const std::string& path, std::span<const uint8_t> bytes, std::string& error)
{
    platform::OutputFile file;

    if (!file.open(path.c_str()))
    {
        error = path + ": cannot be made (" + platform::lastError() + ")";
        return false;
    }

    if (!file.write(bytes.data(), bytes.size()))
    {
        error = path + ": cannot be written (" + platform::lastError() + ")";
        file.close();

        return false;
    }

    if (!file.close())
    {
        error = path + ": cannot be written (" + platform::lastError() + ")";
        return false;
    }

    return true;
}

namespace
{
// The user's folder's parts on the platform (Windows: %APPDATA%\<organisation>\<application>).
constexpr const char* kUserOrganisation = "Su27 Flanker Reborn";
constexpr const char* kUserApplication = "Reborn";
} // namespace

bool userFolder(const Options& options, std::string& folder)
{
    folder = options.userFolder;

    if (folder.empty())
    {
        const char* platformFolder = platform::userFolder(kUserOrganisation, kUserApplication);

        if (platformFolder == nullptr)
        {
            platform::log((std::string("The user's folder cannot be had: ") + platform::lastError()).c_str());
            return false;
        }

        folder = platformFolder;
    }
    else if (!platform::makeFolder(folder.c_str()))
    {
        platform::log((folder + ": the user's folder cannot be made (" + platform::lastError() + ")").c_str());
        return false;
    }

    return true;
}

bool trackPathFor(const Options& options, std::string_view flightPath, std::string& path)
{
    std::string user;

    if (!userFolder(options, user))
    {
        return false;
    }

    const std::string folder = pathIn(user, "tracks");

    if (!platform::makeFolder(folder.c_str()))
    {
        platform::log((folder + ": the folder of the tracks cannot be made (" + platform::lastError() + ")").c_str());
        return false;
    }

    std::string_view name = flightPath;
    const size_t slash = name.find_last_of("/\\");

    if (slash != std::string_view::npos)
    {
        name = name.substr(slash + 1);
    }

    const size_t dot = name.find_last_of('.');

    if (dot != std::string_view::npos && dot != 0)
    {
        name = name.substr(0, dot);
    }

    for (uint32_t number = 1; number < 100000; ++number)
    {
        const std::string candidate = pathIn(folder, std::string(name) + "-" + std::to_string(number) + ".TRK");
        platform::InputFile file;

        if (!file.open(candidate.c_str()))
        {
            path = candidate;
            return true;
        }
    }

    platform::log((folder + ": no free name for the track of " + std::string(name)).c_str());

    return false;
}

} // namespace reborn::app
