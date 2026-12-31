// A flight run by the program (--play, --mission): the files it reads through the platform and its setup for sim's run,
// shared by the flight without a window (--headless: its steps as fast as they run, its state trace written;
// .claude/docs/app.md "A flight without a window") and the flight in the window (app.md "A flight in the window").
#pragma once

#include "app/CommandLine.h"
#include "data/Trace.h"
#include "platform/Platform.h"
#include "sim/HeadlessFlight.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reborn::app
{

// The game folder's files, each read once and kept while the flight runs.
class FolderFiles final : public sim::GameFiles
{
public:
    explicit FolderFiles(std::string folder) : folder_(std::move(folder)) {}

    std::span<const uint8_t> file(std::string_view name) override;

private:
    std::string folder_;
    std::map<std::string, std::vector<uint8_t>> files_;
};

// The run's log through the platform, its memory from the heap.
class AppHost final : public sim::FlightHost
{
public:
    void log(std::string_view line) override;
    std::span<uint8_t> memory(size_t size) override;

private:
    std::vector<std::unique_ptr<uint8_t[]>> blocks_;
};

// A trace, its head or a debriefing written into memory, then into its file at the end.
class MemorySink final : public data::TraceSink
{
public:
    bool write(std::span<const uint8_t> bytes) override
    {
        bytes_.insert(bytes_.end(), bytes.begin(), bytes.end());
        return true;
    }

    const std::vector<uint8_t>& bytes() const
    {
        return bytes_;
    }

private:
    std::vector<uint8_t> bytes_;
};

// A track written into its file as the flight goes, each record as the original's file stream writes it (a flight
// cut off leaves its track whole up to its last record).
class TrackFile final : public data::TraceSink
{
public:
    // The file made or emptied; false with the reason in error.
    bool open(const std::string& path, std::string& error);
    bool write(std::span<const uint8_t> bytes) override;
    // The file closed; false with the reason in error when a write failed.
    bool close(std::string& error);
    // The file, when it is open, closed and deleted: no flight began for it.
    void drop();

    bool isOpen() const
    {
        return open_;
    }

    const std::string& path() const
    {
        return path_;
    }

private:
    platform::OutputFile file_;
    std::string path_;
    bool open_ = false;
    bool failed_ = false;
};

// What a flight reads before it runs, kept while it runs (the setup's spans point into it).
struct FlightFiles
{
    explicit FlightFiles(const Options& options) : files(options.gameFolder) {}

    FolderFiles files;
    AppHost host;
    std::string path; // the flight's file as found
    std::vector<uint8_t> bytes;
    std::vector<uint8_t> controls;
    std::vector<uint8_t> clock;
    std::vector<uint8_t> joystickCalibration;
    std::string joystickCalibrationPath;
    std::string keys;
    std::string writer;
    MemorySink trace;
    MemorySink debriefing;
    MemorySink traceHead; // a window's flight: the trace's head, written at its end
    TrackFile track;      // the flight written as a track (--record, the settings' record)
};

// The flight's file (the path as given, else in the game folder, else in its MISSION folder), the scripted controls'
// and the clock's traces read, and the setup made from the options; false when a file cannot be read (logged).
bool readFlightFiles(const Options& options, FlightFiles& files, sim::FlightSetup& setup);

// The trace written at the flight's end (with a head of its own: the head, then the steps); false when it cannot be
// (logged).
bool writeFlightTrace(const Options& options, const FlightFiles& files, uint32_t steps);

// The debriefing of the flight written into `path`; false when it cannot be (logged).
bool writeFlightDebriefing(const std::string& path, const FlightFiles& files);

// A track of a network game, and the player who recorded it.
bool isNetworkTrack(const FlightFiles& files, int32_t& player);

// The track's file opened at `path` for the setup (sim::FlightSetup::track); false when it cannot be (logged).
bool openFlightTrack(const std::string& path, FlightFiles& files, sim::FlightSetup& setup);
// The track's file closed after the flight (when one was opened); false when it was not written whole (logged).
bool closeFlightTrack(FlightFiles& files);

// The flight of the options without a window; the exit code (0 run, 1 a file or the game's data that cannot be had
// or loaded).
int runHeadlessFlight(const Options& options);

} // namespace reborn::app
