#include "app/GameCheck.h"

#include "data/GameFiles.h"
#include "data/Sha256.h"
#include "platform/Platform.h"

#include <array>
#include <cstdint>
#include <span>

namespace reborn::app
{
namespace
{
std::string pathIn(const std::string& folder, std::string_view name)
{
    // The folder's own separator: a path written with backslashes stays so in the messages.
    const char separator = folder.find('\\') != std::string::npos && folder.find('/') == std::string::npos ? '\\' : '/';
    std::string path = folder;
    if (!path.empty() && path.back() != '/' && path.back() != '\\')
    {
        path += separator;
    }
    path += name;
    return path;
}

std::string hex(const data::Sha256Digest& digest)
{
    std::array<char, 65> text;
    data::sha256ToHex(digest, text);
    return text.data();
}
} // namespace

GameCheck checkGameFolder(const std::string& folder)
{
    GameCheck check;
    for (const data::ExpectedFile& expected : data::sce15Files())
    {
        const std::string path = pathIn(folder, expected.name);
        platform::InputFile file;
        if (!file.open(path.c_str()))
        {
            check.problems.push_back(path + ": cannot be opened (" + platform::lastError() + ")");
            continue;
        }
        data::Sha256 hash;
        std::array<uint8_t, 64 * 1024> buffer;
        while (const size_t count = file.read(buffer.data(), buffer.size()))
        {
            hash.update(std::span<const uint8_t>(buffer.data(), count));
        }
        if (file.failed())
        {
            check.problems.push_back(path + ": cannot be read (" + platform::lastError() + ")");
            continue;
        }
        const data::Sha256Digest digest = hash.finish();
        if (digest != expected.sha256)
        {
            check.problems.push_back(path + ": not the file of " + std::string(data::kGameName) + " (SHA-256 " +
                                     hex(digest) + ", expected " + hex(expected.sha256) + ")");
        }
    }
    check.found = check.problems.empty();
    return check;
}

} // namespace reborn::app
