// What the host of a network game is told of the others in its flight (.claude/docs/network.md "Who is there"): that a
// player is waited for, who joined and who left. Made from the session and the host's world before a picture; it only
// reads them, so the flight and its recording are the same with it and without.
#pragma once

#include "core/Types.h"
#include "net/Packet.h"

#include <array>
#include <cstddef>
#include <string_view>

namespace reborn::sim
{
class World;
}

namespace reborn::net
{

class Session;

class PlayersNews
{
public:
    // How long one who joined or left is told of (ms), and at the least while the next one waits.
    static constexpr uint32_t kTold = 6000;
    static constexpr uint32_t kToldLeast = 2000;
    // How long a player whose aircraft has no callsign is waited for before it is told of without one.
    static constexpr uint32_t kNameWait = 3000;

    // At every picture. True when words() has just become the news of one who joined or left.
    bool look(const Session& session, const sim::World& world, uint32_t nowMs);

    // What stands there now; empty: nothing (somebody is here and it was told, or this player is not the host).
    std::string_view words() const
    {
        return {words_.data(), length_};
    }

    // The words are of one who joined or left, not the waiting.
    bool isNews() const
    {
        return told_;
    }

private:
    static constexpr size_t kName = 10; // a callsign's letters
    static constexpr size_t kNews = 2 * kPlayers;

    struct Player
    {
        bool in = false;    // it has the whole world
        bool known = false; // told of as joined
        uint32_t since = 0; // when it was in first
        std::array<char, kName> name{};
        size_t nameLength = 0;
    };

    struct News
    {
        bool joined = false;
        std::array<char, kName> name{};
        size_t nameLength = 0;
    };

    static bool nameOf(uint8_t player, const sim::World& world, Player& into);
    void add(const Player& player, bool joined);
    void say(std::string_view text);
    void clear();

    std::array<Player, kPlayers> players_{};
    std::array<News, kNews> news_{}; // those not told yet, the oldest first
    size_t newsCount_ = 0;
    bool told_ = false;
    uint32_t toldAt_ = 0;
    std::array<char, 32> words_{};
    size_t length_ = 0;
};

} // namespace reborn::net
