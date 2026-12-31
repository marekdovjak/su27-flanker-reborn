#include "data/Corrections.h"

namespace reborn::data
{

const std::array<CorrectionName, 24> kCorrectionNames{{
    {Correction::DropScatter, "drop-scatter"},
    {Correction::SearchReach, "search-reach"},
    {Correction::WingmanWeapon, "wingman-weapon"},
    {Correction::ReloadDrag, "reload-drag"},
    {Correction::AlphaLimit, "alpha-limit"},
    {Correction::SystemFailure, "system-failure"},
    {Correction::RouteRound, "route-round"},
    {Correction::NearestMount, "nearest-mount"},
    {Correction::LockSearch, "lock-search"},
    {Correction::GroundPoint, "ground-point"},
    {Correction::SpentStations, "spent-stations"},
    {Correction::AimMarks, "aim-marks"},
    {Correction::Rounding, "rounding"},
    {Correction::TakeoffLoad, "takeoff-load"},
    {Correction::WarningLamp, "warning-lamp"},
    {Correction::WingmanHit, "wingman-hit"},
    {Correction::FlightOrders, "flight-orders"},
    {Correction::GunnerWait, "gunner-wait"},
    {Correction::GroundClaim, "ground-claim"},
    {Correction::FirstTurn, "first-turn"},
    {Correction::AntennaAim, "antenna-aim"},
    {Correction::GunCone, "gun-cone"},
    {Correction::Destruction, "destruction"},
    {Correction::HighGround, "high-ground"},
}};

bool readCorrections(std::string_view text, Corrections& corrections)
{
    if (text == "none" || text == "all")
    {
        corrections = text == "all" ? kAllCorrections : Corrections{};
        return true;
    }

    Corrections read;

    for (;;)
    {
        const size_t comma = text.find(',');
        const std::string_view name = text.substr(0, comma);
        bool known = false;

        for (const CorrectionName& one : kCorrectionNames)
        {
            if (one.name == name)
            {
                read.bits |= static_cast<uint32_t>(one.correction);
                known = true;
            }
        }

        if (!known)
        {
            return false;
        }

        if (comma == std::string_view::npos)
        {
            break;
        }

        text.remove_prefix(comma + 1);
    }

    corrections = read;

    return true;
}

} // namespace reborn::data
