#include "app/LastMission.h"

#include "app/Files.h"
#include "platform/Platform.h"

#include <cstdint>
#include <string_view>
#include <vector>

namespace reborn::app
{

namespace
{
constexpr std::string_view kGame = "game: ";
constexpr std::string_view kPlayer = "player: ";
} // namespace

LastMission readLastMission(const Options& options)
{
    LastMission last;
    std::string user;
    std::vector<uint8_t> bytes;
    std::string error;

    if (!userFolder(options, user) || !readWholeFile(pathIn(user, kLastMissionName), bytes, error))
    {
        return last; // the first start: no file yet
    }

    std::string_view line(reinterpret_cast<const char*>(bytes.data()), bytes.size());

    line = line.substr(0, line.find_first_of("\r\n"));

    const bool player = line.starts_with(kPlayer);

    if (player || line.starts_with(kGame))
    {
        last.place = player ? menu::MissionPlace::Player : menu::MissionPlace::Game;
        last.path = line.substr(player ? kPlayer.size() : kGame.size());
    }

    return last;
}

void keepLastMission(const Options& options, const LastMission& last)
{
    std::string user;

    if (!userFolder(options, user))
    {
        return;
    }

    const std::string line = std::string(last.place == menu::MissionPlace::Player ? kPlayer : kGame) + last.path + "\n";
    std::string error;

    if (!writeWholeFile(pathIn(user, kLastMissionName),
                        std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(line.data()), line.size()), error))
    {
        platform::log(("The mission flown last is not kept: " + error).c_str());
    }
}

} // namespace reborn::app
