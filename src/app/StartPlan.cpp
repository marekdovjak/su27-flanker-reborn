#include "app/StartPlan.h"

#include <algorithm>
#include <array>

namespace reborn::app
{

bool attendedStart(std::span<const char* const> arguments, bool dialogsOff)
{
    constexpr std::array<std::string_view, 11> kNobody{"--play", "--mission", "--headless",      "--frames",
                                                       "--view", "--capture", "--hidden-window", "--pictures",
                                                       "--help", "-h",        "--version"};
    bool named = false;

    for (const std::string_view argument : arguments)
    {
        if (argument == "--dialog-answers" || argument == "--menu-script")
        {
            return true;
        }

        named = named || std::find(kNobody.begin(), kNobody.end(), argument) != kNobody.end();
    }

    return !named && !dialogsOff;
}

uint32_t menuFlightSeed(bool given, uint32_t seed, bool scripted, uint32_t now)
{
    return given || scripted ? seed : now;
}

int32_t menuFlightObjectDetail(bool given, int32_t detail, bool scripted, int32_t setting)
{
    return given ? detail : scripted ? -1 : setting;
}

StartPlan planStart(const StartFacts& facts)
{
    StartPlan plan;

    plan.run = facts.flight     ? (facts.staysOpen && !facts.script ? StartRun::AskedFlights : StartRun::Flight)
               : facts.view     ? StartRun::Viewer
               : facts.attended ? StartRun::AskedFlights
               : facts.frames   ? StartRun::EmptyWindow
                                : StartRun::Nothing;

    if (facts.gameGiven)
    {
        plan.game = StartGame::Given;
    }
    else if (plan.run == StartRun::EmptyWindow || plan.run == StartRun::Nothing)
    {
        plan.game = StartGame::None;
    }
    else
    {
        plan.game = facts.gameInSettings  ? StartGame::Settings
                    : facts.gameByProgram ? StartGame::Program
                    : facts.attended      ? StartGame::Ask
                                          : StartGame::Missing;
    }

    return plan;
}

FlightKind flightKindOf(std::string_view path)
{
    if (path.size() < 4)
    {
        return FlightKind::None;
    }

    std::array<char, 4> end{};

    for (size_t i = 0; i < end.size(); ++i)
    {
        const char c = path[path.size() - end.size() + i];

        end[i] = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    }

    const std::string_view extension(end.data(), end.size());

    return extension == ".mis" ? FlightKind::Mission : extension == ".trk" ? FlightKind::Track : FlightKind::None;
}

} // namespace reborn::app
