#include "app/Callsign.h"

namespace reborn::app
{

std::string_view playerCallsign(std::string_view option, const data::ProgramSettings& settings)
{
    return option.empty() ? settings.callsignName() : option;
}

} // namespace reborn::app
