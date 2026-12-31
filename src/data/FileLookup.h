// Where a data file of the game is read from, as the original's loader looks for it: the libraries in their slots,
// in order, then the game folder (.claude/docs/lbb.md "Finding a game file").
#pragma once

#include "data/Library.h"

#include <array>
#include <string_view>

namespace reborn::data
{

// The libraries' files in the game folder (upper case, as on the CD).
inline constexpr std::string_view kMapLibraryName = "MAP.LBB";      // the map: slot 0
inline constexpr std::string_view kDemoMapLibraryName = "MAP0.LBB"; // the map of the FM10 tracks: slot 0 for them
inline constexpr std::string_view kFsLibraryName = "FS.LBB";        // fonts, sounds, the HUD's layouts: slot 1
inline constexpr std::string_view kShapeLibraryName = "SHPLIB.LBB"; // the models: slot 0 while the kinds load

class FileLookup
{
public:
    // The original's slots of open libraries (its count of them, read from FSIM.LBB by the local test).
    static constexpr size_t kSlots = 2;
    static constexpr size_t kMapSlot = 0;
    static constexpr size_t kFsSlot = 1;

    // A library into the slot, or nothing (null). A library that is not open finds nothing, as the original's slot
    // whose library did not open. The library must live while it is in the slot.
    void setSlot(size_t slot, const Library* library)
    {
        slots_[slot] = library;
    }

    const Library* slot(size_t slot) const
    {
        return slots_[slot];
    }

    struct Found
    {
        const Library* library = nullptr; // null: in no library, the game folder's file of the name
        LibraryEntry entry{};
    };

    // The first library, slot by slot, whose directory has the name (Library::find); else the game folder.
    Found find(std::string_view name) const;

private:
    std::array<const Library*, kSlots> slots_{};
};

} // namespace reborn::data
