// What an editor does with a mission's things, each one command in the document's history (MissionDocument.h). A
// command that would break one of the file's limits does nothing and says so (false, 0). No command but setWeapons
// and setAircraft touches a group's weapons: they are the file's bytes until the player chooses others. `joins`: a
// number of the caller's, what belongs together one step of the history (Command).
#pragma once

#include "editor/MissionDocument.h"

namespace reborn::editor
{

// The selected things and points moved, all by the same way, cut where the first of them reaches the numbers' end.
// `joins`: a drag's number, its moves one command.
bool moveSelected(MissionDocument& document, int32_t dx, int32_t dz, uint32_t joins = 0);
// The selected things and points deleted; a group whose last point goes goes too.
bool deleteSelected(MissionDocument& document, uint32_t joins = 0);

// The new item, selected. After the last of its kind, so that the records stay in their order.
ItemId addGroup(MissionDocument& document, const Group& group);
ItemId addUnit(MissionDocument& document, const data::UnitRecord& unit);
ItemId addTargetMark(MissionDocument& document, const data::TargetMarkRecord& mark);
ItemId addFailure(MissionDocument& document, const data::FailureRecord& failure);

// Things copied: of one document, pasted into any. A group of which only points are selected is copied whole.
using Clipboard = std::vector<Item>;
Clipboard copySelected(const MissionDocument& document);
// Pasted beside where they were copied, selected. A mission has one player: a group of the player's pasted where there
// is one already gets a computer's pilot of the highest skill.
bool paste(MissionDocument& document, const Clipboard& things, int32_t dx, int32_t dz, uint32_t joins = 0);
// Whether one of them, pasted so, would lie on a thing of its kind that is there already: within `reach` of it, a group
// by any of its points (a take-off and a landing are always an airfield's).
bool wouldCover(const MissionDocument& document, const Clipboard& things, int32_t dx, int32_t dz, int32_t reach);

// A group's own numbers: all of the record but the counts of its weapons and its route. The player's group takes the
// mission's side with it, as the simulation does when it places it.
bool setGroup(MissionDocument& document, ItemId id, const data::FlightGroupRecord& record, uint32_t joins = 0);
// The whole flight, for another aircraft: its numbers, weapons (at most 12 values) and route (1 to 32 points).
bool setAircraft(MissionDocument& document, ItemId id, const Group& flight);
// The player flies the group's first aircraft; whoever he was before gets a computer's pilot of the highest skill.
bool setPlayer(MissionDocument& document, ItemId id);
// The mission begins at `clock` (the time of day in steps) and the player's flight with it, neither later nor by
// chance. Who came some time after the player still does, who came sooner begins with him; so do the failures.
bool beginWithFlight(MissionDocument& document, ItemId id, uint32_t clock, uint32_t joins = 0);
bool setWeapons(MissionDocument& document, ItemId id, std::span<const uint32_t> load);
// The route. A point put in or taken out before the starting waypoint moves that with it.
bool addPoint(MissionDocument& document, ItemId id, size_t before, const data::WaypointRecord& point);
bool setPoint(MissionDocument& document, ItemId id, size_t index, const data::WaypointRecord& point,
              uint32_t joins = 0);
// The whole route, 1 to 32 points. `kind`: whose command it completes by `joins`.
bool setRoute(MissionDocument& document, ItemId id, std::span<const data::WaypointRecord> route, uint32_t joins = 0,
              CommandKind kind = CommandKind::ChangeRoute);
bool setStart(MissionDocument& document, ItemId id, uint16_t start);

bool setUnit(MissionDocument& document, ItemId id, const data::UnitRecord& unit, uint32_t joins = 0);
bool setTargetMark(MissionDocument& document, ItemId id, const data::TargetMarkRecord& mark);
bool setFailure(MissionDocument& document, ItemId id, const data::FailureRecord& failure);
// The mission's one weather; nothing: none.
bool setWeather(MissionDocument& document, const std::optional<data::WeatherRecord>& weather, uint32_t joins = 0);
// One system's failure, its bit of FailureRecord::failures; nothing: it does not fail. A record of several systems
// keeps the others.
bool setSystemFailure(MissionDocument& document, uint16_t system, const std::optional<data::FailureRecord>& failure,
                      uint32_t joins = 0);

bool setHead(MissionDocument& document, const data::MissionHeadRecord& head, uint32_t joins = 0);
// In the game's letters (data::gameTextFromUtf8), cut to what the original reads.
bool setTitle(MissionDocument& document, std::string_view title);
bool setBriefing(MissionDocument& document, std::string_view briefing);
// Both at once; nothing: left as it is.
bool setTexts(MissionDocument& document, const std::optional<std::string>& title,
              const std::optional<std::string>& briefing);

} // namespace reborn::editor
