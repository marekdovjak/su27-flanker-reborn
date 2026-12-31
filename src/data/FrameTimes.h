// The frame times of a flight in the window (reborn's --frame-times), this project's own text format: a head (the
// format's name and version, the writer, the display's rate, the loop's clock), the columns' line, then a line per
// refresh of the display: its time, the swap's interval, the renderer's CPU and GPU time, the simulation frame's time,
// the step drawn and the time since it, the refreshes missed, the picture's mode and an F12 switch, the smooth motion's
// way, how far the drawn state is behind the picture's moment and prediction's correction when a step came
// and the modern picture's parts' times (.claude/docs/app.md "The frame times"). Written line by line and read back
// (versions 1 and 2 too); portable.
#pragma once

#include "core/Types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace reborn::data
{

inline constexpr std::string_view kFrameTimesMagic = "reborn-frame-times";
inline constexpr uint32_t kFrameTimesVersion = 3;
// The columns of a record's line, in order (version 1: up to `switch`; version 2: up to `jump_mdeg`).
inline constexpr std::string_view kFrameTimesColumns =
    "columns refresh time_us interval_us swap cpu_us gpu_us frame_us step since_us missed mode switch smooth behind_us "
    "jump_mm jump_mdeg ground_us build_us objects_us passes_us overlay_us models";
inline constexpr std::string_view kFrameTimesColumnsVersion2 =
    "columns refresh time_us interval_us swap cpu_us gpu_us frame_us step since_us missed mode switch smooth behind_us "
    "jump_mm jump_mdeg";
inline constexpr std::string_view kFrameTimesColumnsVersion1 =
    "columns refresh time_us interval_us swap cpu_us gpu_us frame_us step since_us missed mode switch";

// How the refresh's swap waited (platform's SwapInterval), or the display clock (--display-clock: no wait).
enum class FrameTimesSwap : uint8_t
{
    Off,
    Vsync,
    Adaptive,
    Clock
};

// The smooth motion's way a refresh drew by (off for classic flat).
enum class FrameTimesSmooth : uint8_t
{
    Off,
    Interpolate,
    Predict
};

// The picture's mode a refresh drew.
enum class FrameTimesMode : uint8_t
{
    Modern,
    Classic,       // classic flat
    ClassicSmooth, // classic smooth
};

struct FrameTimesHead
{
    std::string_view writer;     // "reborn <version>"
    uint32_t displayMilliHz = 0; // the display's refresh rate in 1/1000 Hz as the system gives it; 0 unknown
    uint32_t displayClockHz = 0; // --display-clock's rate; 0: the wall clock
};

struct FrameTimeRecord
{
    uint64_t refresh = 0;   // from 0
    int64_t timeUs = 0;     // the loop's clock at the refresh's start, from the first refresh's
    int64_t intervalUs = 0; // the wall clock from the swap before to this refresh's swap (0 at the first)
    FrameTimesSwap swap = FrameTimesSwap::Vsync;
    int64_t cpuUs = 0;    // the renderer's CPU time
    int64_t gpuUs = -1;   // the renderer's GPU time; -1 not measured (no timer queries, or a disjoint result)
    int64_t frameUs = -1; // the simulation frame's time run in this refresh; -1 none ran
    uint32_t step = 0;    // the step the picture drew (the trace's number of the last step run)
    int64_t sinceUs = 0;  // the loop's clock since that step's frame ran
    uint32_t missed = 0;  // refreshes missed before this one's swap (by the swap's interval; 0 with the clock)
    FrameTimesMode mode = FrameTimesMode::Modern;
    bool switched = false; // F12 switched the mode at this refresh
    FrameTimesSmooth smooth = FrameTimesSmooth::Off;
    int64_t behindUs = -1; // the drawn state's moment behind the picture's (the modern picture's); -1 not measured
    int64_t jumpMm = 0;    // prediction's correction of the camera's subject when a step came: mm, 1/1000 degree
    int64_t jumpMilliDegrees = 0;
    // The modern picture's parts' CPU times (render-modern.md "Drawing and capturing"), µs, -1 not measured (classic
    // flat, or a file of version 2 or earlier): the ground chosen and built, its building alone, the objects decided,
    // the depth's passes drawn, the overlay drawn; and the models drawn (-1 the same).
    int64_t groundUs = -1;
    int64_t buildUs = -1;
    int64_t objectsUs = -1;
    int64_t passesUs = -1;
    int64_t overlayUs = -1;
    int64_t models = -1;
};

std::string_view frameTimesSwapName(FrameTimesSwap swap);
std::string_view frameTimesModeName(FrameTimesMode mode);
std::string_view frameTimesSmoothName(FrameTimesSmooth smooth);

// The head's lines (with the columns' line) into `out`: their length, 0 when it does not fit.
size_t formatFrameTimesHead(const FrameTimesHead& head, std::span<char> out);
// A record's line (with its end) into `out`: its length, 0 when it does not fit (kMaxFrameTimeLine always does).
inline constexpr size_t kMaxFrameTimeLine = 448;
size_t formatFrameTimeRecord(const FrameTimeRecord& record, std::span<char> out);

enum class FrameTimesError : uint8_t
{
    None,
    NotFrameTimes, // the first line is not the format's name
    NewerVersion,  // a version this program does not read
    BadHead,       // a head line that is no known word with its value
    NoColumns,     // the columns' line missing or other than this version's
    BadRecord,     // a record's line with a field missing, too many or one that does not read
};

std::string_view frameTimesErrorText(FrameTimesError error);

// The frame times read from their text (which must live as long as the reader and the head's views): the head by
// open, then the records one by one.
class FrameTimesReader
{
public:
    FrameTimesError open(std::string_view text, FrameTimesHead& head);

    // The file's version (a record of version 1 has the newer columns' defaults).
    uint32_t version() const
    {
        return version_;
    }

    // The next record: false at the end or on an error (error() says which).
    bool next(FrameTimeRecord& record);

    FrameTimesError error() const
    {
        return error_;
    }

    // The line of the error, from 1.
    uint32_t line() const
    {
        return line_;
    }

private:
    bool nextLine(std::string_view& line);

    std::string_view rest_;
    uint32_t version_ = kFrameTimesVersion;
    FrameTimesError error_ = FrameTimesError::None;
    uint32_t line_ = 0;
};

} // namespace reborn::data
