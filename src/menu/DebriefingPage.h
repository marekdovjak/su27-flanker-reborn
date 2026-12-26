// The debriefing's page (.claude/docs/menu.md "The debriefing"): how the flight ended for the player, the weapons, the
// losses of each side, the course in time. Built of ui's elements from the summary the application made after the
// flight; the words are here. Portable.
#pragma once

#include "core/Types.h"
#include "data/DebriefingSummary.h"
#include "data/EditorTables.h"
#include "data/FlightNotes.h"
#include "data/MissionSummary.h"
#include "menu/Words.h"
#include "ui/Ui.h"

#include <cstddef>
#include <string_view>

namespace reborn::menu
{

// The flight flown last, for its debriefing: the application's, on the heap (some megabytes).
struct FlownFlight
{
    data::DebriefingSummary summary;
    data::FlightNotes notes;
    data::EditorObjectTable names{}; // of the player's SU27.EXE; without it kinds have numbers
    Words<data::MissionSummary::kMaxTitle> title;
    bool watched = false; // a recording: another may have flown it
    bool network = false;
};

class DebriefingPage
{
public:
    // Another flight's: from its start.
    void reset();
    // The page's part under its row of buttons. `head`: the row's room at the right, for the parts of a phone's page.
    // `entered`: built the first time since it was opened.
    void build(ui::Ui& ui, const FlownFlight& flown, const ui::Box& area, const ui::Box& head, bool phone,
               bool entered);

private:
    void result(ui::Ui& ui, const FlownFlight& flown, const ui::Box& box, bool phone) const;
    void weapons(ui::Ui& ui, const FlownFlight& flown, const ui::Box& box);
    void losses(ui::Ui& ui, const FlownFlight& flown, const ui::Box& box);
    void course(ui::Ui& ui, const FlownFlight& flown, const ui::Box& box);

    size_t part_ = 0; // of a phone's page
    size_t weapon_ = static_cast<size_t>(-1);
    size_t loss_ = static_cast<size_t>(-1);
    size_t line_ = static_cast<size_t>(-1);
};

// An object's kind as the page says it: the name in the player's file with a capital, "Object 77" without one.
Words<32> kindWords(const data::EditorObjectTable& names, uint16_t kind);

} // namespace reborn::menu
