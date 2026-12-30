#include "data/Corrections.h"

namespace reborn::data
{

const std::array<CorrectionName, 8> kCorrectionNames{{
    {Correction::DropScatter, "drop-scatter"},
    {Correction::SearchReach, "search-reach"},
    {Correction::WingmanWeapon, "wingman-weapon"},
    {Correction::ReloadDrag, "reload-drag"},
    {Correction::AlphaLimit, "alpha-limit"},
    {Correction::SystemFailure, "system-failure"},
    {Correction::RouteRound, "route-round"},
    {Correction::NearestMount, "nearest-mount"},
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
