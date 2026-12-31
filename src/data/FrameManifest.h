// A flight's manifest of frames: a text file, a line per frame naming its step, its view and its file
// (.claude/docs/frames.md "The manifest"). The recorder and this program write the frames a manifest asks for;
// tools/frame-diff compares two flights' frames by it.
#pragma once

#include "core/Types.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::data
{

struct FrameManifestEntry
{
    uint32_t step = 0;
    std::string_view view; // empty: the view the flight flies in
    std::string_view file; // empty: frameFileName's
    // How many of the drawing's random numbers were drawn before the picture (scene.md "The drawing's random
    // numbers"): a writer draws it with the ones after them; none: with its own.
    std::optional<uint32_t> random;
    // The steps' time of the last refresh of the time of day before the picture (the original counts pictures between
    // refreshes, so its time is the wall clock's; sim.md "The time of day"): a writer lights it as then; none: its own.
    std::optional<uint32_t> refreshed;
    // How many pictures the original had drawn by this one (its frame's input `picture`): a writer moves the slip balls
    // on by the pictures the original drew between the frames (scene.md "The slip balls"); none: one a step.
    std::optional<uint32_t> pictures;
    // The steps' time the picture shows (its frame's input `time.steps`; in the clock's fast time the original's ran
    // ahead of the steps its pictures came at, scene.md "The map and the clock"): a writer shows that; none: its own.
    std::optional<uint32_t> time;
    uint32_t line = 0;
};

enum class FrameManifestError : uint8_t
{
    None,
    UnknownWord, // a word that is not step, view, file, random, refreshed, pictures or time (or craters, first in its
                 // line)
    NoValue,     // a word without its value
    BadStep,     // a step, a count of random numbers or pictures or a time that is no number
    BadName,     // a view that is no name, a file name with a slash or of more than 255 bytes
    BadHeadings, // craters' headings that are no numbers below 65536 with commas between, or too many
    Twice,       // a word twice in a line
    NoStep,      // a line without step
    Duplicate,   // the same step and view twice
    TooMany,     // more lines than FrameManifest::kMaxEntries
};

std::string_view frameManifestErrorText(FrameManifestError error);

// The file of a frame a manifest names without one: the step in five digits or more, the view after a dash, ".bmp"
// ("00080.bmp", "00080-outside.bmp"). Its length, 0 when it does not fit.
size_t frameFileName(uint32_t step, std::string_view view, std::span<char> name);

// A manifest read from its text (`#` starts a comment, blank lines skipped). The text must live as long as the
// manifest. A line `craters <heading>,...` gives the headings the flight's craters have in every picture, the first
// crater's first (the original's own are what its memory held, weapons.md "The explosion"); the others keep theirs.
class FrameManifest
{
public:
    static constexpr size_t kMaxEntries = 512;
    static constexpr size_t kMaxCraters = 64;

    FrameManifestError parse(std::string_view text);

    size_t count() const
    {
        return count_;
    }

    const FrameManifestEntry& entry(size_t index) const
    {
        return entries_[index];
    }

    std::optional<size_t> find(uint32_t step, std::string_view view) const;

    std::span<const int16_t> craterHeadings() const
    {
        return {craters_.data(), craterCount_};
    }

    // The line of the error (from 1).
    uint32_t errorLine() const
    {
        return errorLine_;
    }

private:
    std::array<FrameManifestEntry, kMaxEntries> entries_{};
    size_t count_ = 0;
    std::array<int16_t, kMaxCraters> craters_{};
    size_t craterCount_ = 0;
    uint32_t errorLine_ = 0;
};

} // namespace reborn::data
