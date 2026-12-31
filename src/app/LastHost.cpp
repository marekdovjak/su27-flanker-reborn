#include "app/LastHost.h"

#include "app/Files.h"
#include "menu/Menu.h"
#include "platform/Platform.h"
#include "platform/UdpSocket.h"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace reborn::app
{

namespace
{
constexpr std::string_view kLastHostName = "last-host.txt";
} // namespace

std::string readLastHost(const Options& options)
{
    std::string user;
    platform::InputFile there;

    if (!userFolder(options, user) || !there.open(pathIn(user, kLastHostName).c_str()))
    {
        return {};
    }

    there.close();

    std::vector<uint8_t> bytes;
    std::string error;

    if (!readWholeFile(pathIn(user, kLastHostName), bytes, error))
    {
        return {};
    }

    std::string text;

    for (const uint8_t byte : bytes)
    {
        if (byte <= ' ')
        {
            break;
        }

        text += static_cast<char>(byte);
    }

    return menu::isNetworkAddress(text) ? text : std::string();
}

void keepLastHost(const Options& options, std::string_view address)
{
    std::string user;

    if (!userFolder(options, user))
    {
        return;
    }

    const std::string line = std::string(address) + "\n";
    std::string error;

    if (!writeWholeFile(pathIn(user, kLastHostName),
                        std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(line.data()), line.size()), error))
    {
        platform::log(("The host's address is not kept: " + error).c_str());
    }
}

std::string ownAddress()
{
    std::array<std::array<uint8_t, 4>, 16> own{};

    if (platform::ownAddresses(own) == 0 || own[0][0] == 127)
    {
        return {};
    }

    std::string text;

    for (const uint8_t part : own[0])
    {
        text += (text.empty() ? "" : ".") + std::to_string(part);
    }

    return text;
}

} // namespace reborn::app
