// What a flight keeps beside its debriefing's file for this program's own debriefing screen
// (.claude/docs/debriefing.md "Beside the file"): the flight's end, the player's take-offs, landings and ejection, what
// each guided weapon was let go at, which object a hit on the ground met, the mission's marked targets, the other
// players' names. The original's file has none of it.
#pragma once

#include "core/Types.h"

#include <array>
#include <cstddef>
#include <string_view>

namespace reborn::data
{

struct FlightNotes
{
    enum class Player : uint8_t
    {
        InTheAir,
        OnTheGround,
        Lost, // destroyed or crashed: the events tell how
    };
    enum class Happened : uint8_t
    {
        TookOff,
        Landed,
        Ejected,
    };

    struct Moment
    {
        uint32_t clock = 0;
        Happened what = Happened::TookOff;
    };

    // A guided weapon at its launch.
    struct Aim
    {
        uint16_t weapon = 0; // its id
        uint16_t target = 0; // the target's; 0: a map's own object, or none
        uint16_t kind = 0;   // the target's kind; 0: none
        uint8_t side = 0;
    };

    // The object an event kDebriefHitAround is of: such events have an id only for some.
    struct GroundHit
    {
        uint16_t id = 0; // 0: a map's own object, known by its place alone
        int32_t x = 0;
        int32_t z = 0;
    };

    struct Mark
    {
        uint16_t id = 0;
        uint8_t side = 0; // whose it is
    };

    struct Name
    {
        uint16_t id = 0; // the aircraft's
        uint8_t length = 0;
        std::array<char, 11> letters{};

        std::string_view text() const
        {
            return {letters.data(), length};
        }
    };

    static constexpr size_t kMaxMoments = 64;
    static constexpr size_t kMaxAims = 8192;
    static constexpr size_t kMaxGroundHits = 8192;
    static constexpr size_t kMaxMarks = 256;
    static constexpr size_t kMaxNames = 32;

    uint32_t start = 0; // the simulation's clock, 1/16 s
    uint32_t end = 0;
    Player player = Player::InTheAir;
    // Each in the order it happened; what found no room is missing.
    std::array<Moment, kMaxMoments> moments{};
    size_t momentCount = 0;
    std::array<Aim, kMaxAims> aims;
    size_t aimCount = 0;
    std::array<GroundHit, kMaxGroundHits> groundHits; // the nth of the nth such event
    size_t groundHitCount = 0;
    std::array<Mark, kMaxMarks> marks{};
    size_t markCount = 0;
    std::array<Name, kMaxNames> names{};
    size_t nameCount = 0;

    void clear()
    {
        start = 0;
        end = 0;
        player = Player::InTheAir;
        momentCount = 0;
        aimCount = 0;
        groundHitCount = 0;
        markCount = 0;
        nameCount = 0;
    }

    // Added at a list's end while there is room.
    template <typename T, size_t kCount>
    static void keep(std::array<T, kCount>& list, size_t& count, const T& one)
    {
        if (count < kCount)
        {
            list[count++] = one;
        }
    }

    std::string_view nameOf(uint16_t id) const
    {
        for (size_t i = 0; i < nameCount; ++i)
        {
            if (names[i].id == id)
            {
                return names[i].text();
            }
        }

        return {};
    }
};

} // namespace reborn::data
