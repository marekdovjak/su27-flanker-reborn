// The portable side of the bridge (Bridge.h), shared by the headless program and the player: a flight's command line
// read in the program's folders, the flight's file found, the game's files and the flight's host through the Symbian
// part (build.md "Building for Symbian"). Built as the portable libraries are (allow-list headers).
#pragma once

#include "Bridge.h"

#include "sim/HeadlessFlight.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace reborn::bridge
{

inline constexpr size_t kMaxWords = 32;
inline constexpr size_t kMaxPath = 256;

// A path built in place: a folder, a separator, a name.
struct Path
{
    std::array<char, kMaxPath> text{};
    size_t length = 0;

    Path& add(std::string_view part);
    // The folder and a backslash after it unless it ends with one.
    Path& folder(std::string_view folder);
    // A number's decimal digits.
    Path& number(uint32_t value);
    Path& signedNumber(int32_t value);

    std::string_view view() const
    {
        return std::string_view(text.data(), length);
    }

    bool full() const
    {
        return length == text.size();
    }
};

void log(Io& io, std::string_view text);
bool readFile(Io& io, std::string_view path, std::span<const uint8_t>& bytes);

// The game folder's files, each read once while the flight runs.
class FolderFiles final : public sim::GameFiles
{
public:
    FolderFiles(Io& io, std::string_view folder) : io_(io), folder_(folder) {}
    std::span<const uint8_t> file(std::string_view name) override;

private:
    static constexpr size_t kMaxFiles = 16;
    Io& io_;
    std::string_view folder_;
    std::array<Path, kMaxFiles> names_{};
    std::array<std::span<const uint8_t>, kMaxFiles> files_{};
    size_t count_ = 0;
};

// The flight's host: the log, the memory and the counter of the Symbian part.
class Host final : public sim::FlightHost
{
public:
    explicit Host(Io& io) : io_(io) {}
    void log(std::string_view line) override;
    std::span<uint8_t> memory(size_t size) override;
    uint64_t ticks() override;
    uint64_t ticksPerSecond() override;

private:
    Io& io_;
};

// A flight's command line (sim's flightArgumentsUsage) as the Symbian programs take it: the words split at spaces and
// tabs; a program's own words taken out first (take); then without --game the game folder of Io, a relative --trace,
// --controls-from, --clock-from, --pictures or --picture-steps in its test folder (arguments). The line must live as
// long as this.
class FlightLine
{
public:
    // False (logged) with too many words.
    bool split(Io& io, std::string_view text);
    // A word of the program's own taken out of the line; with `value` also the word after it (false without one).
    bool take(std::string_view word);
    bool take(std::string_view word, std::string_view& value);
    // Whether the line has that word; a word with its value put at its end (false, logged, with too many words).
    bool has(std::string_view word) const;
    bool add(Io& io, std::string_view word, std::string_view value);
    // The arguments read; false (the reason logged) when the line cannot be run.
    bool arguments(Io& io, sim::FlightArguments& arguments);

private:
    void remove(size_t at, size_t count);

    std::array<std::string_view, kMaxWords> words_{};
    size_t count_ = 0;
    std::array<Path, 5> resolved_{};
};

// The flight's file (--play's or --mission's): the path as given, else in the game folder, else in its MISSION
// folder; false (logged) when none can be read.
bool findFlightFile(Io& io, const sim::FlightArguments& arguments, std::span<const uint8_t>& file, Path& found);

} // namespace reborn::bridge
