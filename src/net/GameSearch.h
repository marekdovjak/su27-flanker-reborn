// The games hosted on this computer's own networks, found without their addresses (.claude/docs/network.md "Finding a
// game"): the question sent to every address near this computer's own, what a host answers, the list kept of it. This
// program's own: the original answers nothing and is not disturbed. No player, no session, no window.
#pragma once

#include "core/Types.h"
#include "net/Datagrams.h"
#include "net/Packet.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::net
{

// A few words in UTF-8, kept in place; what does not fit is cut at a letter's end.
template <size_t N>
class ShortText
{
public:
    static_assert(N <= 0xFF);

    void set(std::string_view text)
    {
        size_t length = text.size() < N ? text.size() : N;
        while (length < text.size() && length > 0 && (static_cast<uint8_t>(text[length]) & 0xC0) == 0x80)
        {
            --length;
        }
        for (size_t i = 0; i < length; ++i)
        {
            // Never a line's end or another sign without a shape: it comes from another computer.
            bytes_[i] = static_cast<uint8_t>(text[i]) < 0x20 || text[i] == 0x7F ? ' ' : text[i];
        }
        length_ = static_cast<uint8_t>(length);
    }
    std::string_view view() const
    {
        return {bytes_.data(), length_};
    }
    friend bool operator==(const ShortText& a, const ShortText& b)
    {
        return a.view() == b.view();
    }

private:
    std::array<char, N> bytes_{};
    uint8_t length_ = 0;
};

// What a host tells of its game.
struct HostedGame
{
    uint32_t id = 0; // one game's, by chance: a host found at two of its addresses is one game. 0: nothing is told
    uint8_t players = 1;
    uint8_t places = kPlayers;
    bool against = false;  // who joins flies for the other side
    ShortText<16> version; // the program's
    ShortText<48> callsign;
    ShortText<120> title; // the mission's

    friend bool operator==(const HostedGame&, const HostedGame&) = default;
};

// The packets' data. A question has a number of its own (`token`), which the answer repeats.
void writeQuestion(Packet& packet, uint32_t token);
std::optional<uint32_t> readQuestion(std::span<const uint8_t> data);
void writeAnswer(Packet& packet, uint32_t token, const HostedGame& game);
std::optional<HostedGame> readAnswer(std::span<const uint8_t> data, uint32_t token);

class GameSearch
{
public:
    static constexpr size_t kGames = 16;
    static constexpr size_t kNetworks = 4;         // of this computer, the first ones given
    static constexpr uint32_t kRoundEvery = 3000;  // ms from one round of questions to the next
    static constexpr uint32_t kForgotten = 10000;  // ms without an answer: the game is not listed any more
    static constexpr size_t kQuestionsAtOnce = 32; // by one look

    struct Found
    {
        Address at;
        HostedGame game;
        uint32_t heardAt = 0;
    };

    // Looks through the networks of the addresses `own` (each the 254 addresses that share its first three numbers;
    // 127.x.x.x only when there is no other), first at `also`, when it is any (the host joined last). The datagrams
    // must live until end().
    void begin(Datagrams& datagrams, std::span<const std::array<uint8_t, 4>> own, const Address& also, uint32_t token,
               uint32_t nowMs);
    void end();
    bool looks() const
    {
        return datagrams_ != nullptr;
    }
    // Asks on and takes what was answered; true when the list is another. Call it about each frame.
    bool look(uint32_t nowMs);
    // In the order they were found.
    std::span<const Found> games() const
    {
        return std::span(games_).first(count_);
    }

private:
    bool take(const Address& from, const HostedGame& game, uint32_t nowMs);
    bool forget(uint32_t nowMs);
    void remove(size_t index);
    void ask(const Address& address);

    Datagrams* datagrams_ = nullptr;
    uint32_t token_ = 0;
    Address also_;
    std::array<std::array<uint8_t, 3>, kNetworks> networks_{};
    size_t networkCount_ = 0;
    size_t next_ = 0; // of the round's questions
    uint32_t roundAt_ = 0;
    std::array<Found, kGames> games_{};
    size_t count_ = 0;
};

} // namespace reborn::net
