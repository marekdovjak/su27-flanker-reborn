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
    uint32_t line = 0;
};

enum class FrameManifestError : uint8_t
{
    None,
    UnknownWord, // a word that is not step, view or file
    NoValue,     // a word without its value
    BadStep,     // a step that is no number
    BadName,     // a view that is no name, a file name with a slash or of more than 255 bytes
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
// manifest.
class FrameManifest
{
public:
    static constexpr size_t kMaxEntries = 512;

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
    // The line of the error (from 1).
    uint32_t errorLine() const
    {
        return errorLine_;
    }

private:
    std::array<FrameManifestEntry, kMaxEntries> entries_{};
    size_t count_ = 0;
    uint32_t errorLine_ = 0;
};

} // namespace reborn::data
