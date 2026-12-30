// The original's mistakes put right in the simulation (.claude/docs/corrections.md): each a bit, all off in the
// faithful game. A track recorded with some on names them in a record of this program's own, so it plays back the same.
#pragma once

#include "core/Types.h"

#include <array>
#include <string_view>

namespace reborn::data
{

// A bit once given keeps its meaning (tracks hold it): a new correction takes the next one.
enum class Correction : uint32_t
{
    DropScatter = 1u << 0,   // an AI's drop bodies scattered to every side of the aim, not to one
    SearchReach = 1u << 1,   // an AI with a radar sees off its nose as far as its radar's search
    WingmanWeapon = 1u << 2, // a wingman without a task keeps its leader's weapon as the leader chose it
    ReloadDrag = 1u << 3,    // the stores' drag counted anew at a reload, not added to the drag there
    AlphaLimit = 1u << 4,    // the limits of the angle of attack and the roll by the Mach number of their own table
    SystemFailure = 1u << 5, // a system whose strength a hit takes to exactly 0 fails
    RouteRound = 1u << 6,    // after the route's last waypoint the first that is no take-off or landing
    NearestMount = 1u << 7,  // a ground unit fires from the mount nearest to its target
};

struct Corrections
{
    uint32_t bits = 0;

    constexpr bool has(Correction correction) const
    {
        return (bits & static_cast<uint32_t>(correction)) != 0;
    }
    constexpr bool any() const
    {
        return bits != 0;
    }
    bool operator==(const Corrections&) const = default;
};

inline constexpr Corrections kAllCorrections{0xFF};

struct CorrectionName
{
    Correction correction;
    std::string_view name;
};

// Each correction's name, in the bits' order.
extern const std::array<CorrectionName, 8> kCorrectionNames;

// `none`, `all`, or names with commas between them; false (and nothing set) for anything else.
bool readCorrections(std::string_view text, Corrections& corrections);

} // namespace reborn::data
