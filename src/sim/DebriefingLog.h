// What a flight keeps for its debriefing (.claude/docs/debriefing.md): the mission's head and title as the flight
// started and an event for every target and weapon that came into the world, every explosion, every hit and every
// target that left. Written only: no step reads it.
#pragma once

#include "data/Debriefing.h"

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::sim
{

class SimObject;
class World;

// The events of one flight, beside the world (from the host's memory: LoadOptions::debriefingLog).
class DebriefingLog
{
public:
    // This code's limit (the original writes each into its file at once); more are counted.
    static constexpr size_t kMaxEvents = 65536;

    // A flight of `world` starts, its mission's head applied and none of its records read. The title's bytes must live
    // while the log is used.
    void begin(World& world, const data::MissionHeadRecord& head, std::string_view title);

    // The event `what` (data::DebriefingWhat) of an object now. `value`: who did it, for damaged and destroyed.
    void add(uint16_t what, SimObject& object, uint16_t value = 0);
    // An object added to the world, its id given, and one taken out: an event only for a target or a weapon, and for a
    // target still with health.
    void added(SimObject& object);
    void removed(SimObject& object);

    std::span<const data::DebriefingEvent> events() const
    {
        return std::span<const data::DebriefingEvent>(events_).first(count_);
    }
    uint32_t lost() const
    {
        return lost_;
    }
    // The debriefing's file; false when the sink failed.
    bool write(data::TraceSink& sink) const;

    // The class the original names an object by (data::DebriefingClass), in the debriefing and in a network game.
    static uint16_t classOf(const World& world, const SimObject& object);

private:
    World* world_ = nullptr;
    data::MissionHeadRecord head_{};
    std::string_view title_;
    size_t count_ = 0;
    std::array<data::DebriefingEvent, kMaxEvents> events_; // the first count_ of them written
    uint32_t lost_ = 0;
};

} // namespace reborn::sim
