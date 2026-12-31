// A joystick's axes read from the device's own report (.claude/docs/platform.md "The axes before the device's first
// report"): where they lie in it, by the device's report descriptor, and what a report says of one. Without SDL and
// without the system: tested alone.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::platform
{

struct HidAxis
{
    uint8_t reportId = 0;
    uint32_t bit = 0; // its first bit in the report, counted after the report's id byte
    uint32_t bits = 0;
    int32_t lowest = 0;
    int32_t highest = 0;
    // False: an axis is there, but which of the report's is not sure (one of two sliders).
    bool known = false;
};

struct HidAxes
{
    static constexpr size_t kMost = 8;
    std::array<HidAxis, kMost> axes{};
    size_t count = 0;
};

// The axes a report descriptor tells of, in the order Windows numbers a joystick's: X, Y, Z, the turns about X, Y
// and Z, then the sliders. False when the descriptor does not read or the order cannot be told from it (an axis
// twice, an axis named as a simulation's control, more than two sliders).
bool hidAxesOf(std::span<const uint8_t> descriptor, HidAxes& axes);

// An axis's place in a report (the report's id byte first, 0 without ids), its range made -32768..32767. False when
// the axis is not known or the report is another's or too short.
bool hidAxisValue(const HidAxis& axis, std::span<const uint8_t> report, int16_t& value);

} // namespace reborn::platform
