// The reference frames a frame flight's unit cases compare: those of the steps its simulation agrees to, the step of
// its gate (`tests/tracks/<flight>.txt`'s `until`, or its `frames` where the picture's own parts still to build come
// earlier; a flight's outside view `<flight>-outside` its flight's; without those of its `frames-without`), so that a
// flight whose simulation or picture stops agreeing (the parts M6 has still to build) is compared as far as it agrees
// and the comparison grows as the gate's step is raised (.claude/docs/verification.md "M6a's references", "M6c's
// references"). A flight without a gate's file is compared whole (and so is every flight when the folder is not found:
// nothing is hidden). Desktop only (the game's tests).
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace reborn::test
{

// The gates' files: tests/tracks beside this header's folder (the compilers name a header by its whole path here).
inline std::filesystem::path tracksFolder()
{
    return std::filesystem::path(__FILE__).parent_path().parent_path() / "tracks";
}

inline constexpr uint32_t kWholeFlight = std::numeric_limits<uint32_t>::max();

// A frame flight recorded with the rear-view mirrors on (the option of the harness's copy of the game): its name says
// so, `<flight>-mirrors...` (the list's lines have no word for it; .claude/docs/scene.md "The mirrors").
inline bool mirrorsFlight(const std::string& name)
{
    return name.find("-mirrors") != std::string::npos;
}

// A frame flight's gate file as text and whether the flight is its flight's outside view; empty without a file.
struct FrameFlightGate
{
    std::string text;
    bool outside = false;
};

inline FrameFlightGate frameFlightGate(const std::string& frameFlight)
{
    FrameFlightGate gate;
    std::string flight = frameFlight;
    const std::string outside = "-outside";

    if (flight.size() > outside.size() && flight.compare(flight.size() - outside.size(), outside.size(), outside) == 0)
    {
        flight.resize(flight.size() - outside.size());
        gate.outside = true;
    }

    const std::filesystem::path path = tracksFolder() / (flight + ".txt");
    std::FILE* file = std::fopen(path.string().c_str(), "rb");

    if (file == nullptr)
    {
        return gate;
    }

    char buffer[4096];
    size_t got = 0;

    while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0)
    {
        gate.text.append(buffer, got);
    }

    std::fclose(file);

    return gate;
}

// The step before which the frame flight's simulation agrees with its reference; kWholeFlight without a gate's file.
inline uint32_t agreedSteps(const std::string& frameFlight)
{
    std::istringstream lines(frameFlightGate(frameFlight).text);
    std::string line;
    uint32_t limit = kWholeFlight;

    while (std::getline(lines, line))
    {
        // `until <step>`: the simulation's gate; `frames <step>`: the frames' own, where it is the earlier.
        size_t skip = 0;

        if (line.rfind("until ", 0) == 0)
        {
            skip = 6;
        }
        else if (line.rfind("frames ", 0) == 0)
        {
            skip = 7;
        }

        if (skip != 0)
        {
            const auto step = static_cast<uint32_t>(std::strtoul(line.c_str() + skip, nullptr, 10));

            limit = step < limit ? step : limit;
        }
    }

    return limit;
}

// The steps of `frames-without <step> ...`: frames of the flight itself (not of its outside view) that show a view
// this program does not have yet.
inline std::vector<uint32_t> framesWithout(const std::string& frameFlight)
{
    std::vector<uint32_t> steps;
    const FrameFlightGate gate = frameFlightGate(frameFlight);
    std::istringstream lines(gate.text);
    std::string line;
    const std::string word = "frames-without ";

    while (!gate.outside && std::getline(lines, line))
    {
        if (line.rfind(word, 0) == 0)
        {
            std::istringstream numbers(line.substr(word.size()));
            uint32_t step = 0;

            while (numbers >> step)
            {
                steps.push_back(step);
            }
        }
    }

    return steps;
}

// The text of a frame flight's manifest with only the frames its unit cases compare: those before `limit` and not
// left out (its comments and other lines kept).
inline std::string framesCompared(const std::string& manifest, const std::string& frameFlight, uint32_t limit)
{
    const std::vector<uint32_t> without = framesWithout(frameFlight);
    std::istringstream lines(manifest);
    std::string line;
    std::string kept;

    while (std::getline(lines, line))
    {
        if (line.rfind("step ", 0) == 0)
        {
            const auto step = static_cast<uint32_t>(std::strtoul(line.c_str() + 5, nullptr, 10));

            if (step >= limit || std::find(without.begin(), without.end(), step) != without.end())
            {
                continue;
            }
        }

        kept += line;
        kept += '\n';
    }

    return kept;
}

} // namespace reborn::test
