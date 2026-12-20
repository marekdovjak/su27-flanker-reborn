// Between the Symbian part of the headless program (HeadlessSymbian.cpp, the SDK's headers) and its portable part
// (HeadlessRun.cpp, sim's runner): built-in types only, so neither side sees the other's headers (A's libstdc++
// headers clash with the SDK's gcce.h).
#pragma once

namespace reborn::headless
{

// What the Symbian part gives the portable part; each function gets `context` first.
struct Io
{
    void* context;
    // A line of the log.
    void (*log)(void* context, const char* text, unsigned length);
    // Memory kept until freeAll, aligned for any object; null when there is none.
    void* (*allocate)(void* context, unsigned size);
    // The whole file into memory of allocate's; false when it cannot be read.
    bool (*readFile)(void* context, const char* path, unsigned pathLength, const unsigned char** bytes, unsigned* size);
    // The trace's file: made (its folder too), written to, closed; false on an error.
    bool (*openTrace)(void* context, const char* path, unsigned pathLength);
    bool (*writeTrace)(void* context, const unsigned char* bytes, unsigned size);
    bool (*closeTrace)(void* context);
    // A whole file made (its folder too) or emptied and written; false on an error.
    bool (*writeFile)(void* context, const char* path, unsigned pathLength, const unsigned char* bytes, unsigned size);
    // The counter's ticks (its wraps counted) and its ticks a second.
    unsigned long long (*ticks)(void* context);
    unsigned long long ticksPerSecond;
    // The game folder when the line names none, and the folder relative paths of --trace, --controls-from,
    // --clock-from, --pictures and --picture-steps are in (each ending with a backslash).
    const char* gameFolder;
    const char* testFolder;
};

// One flight's command line (sim's flightArgumentsUsage, words split at spaces; without --game the game folder of
// Io, a relative --trace, --controls-from, --clock-from, --pictures or --picture-steps in its test folder; with
// --pictures the classic renderer's frames written there); 0 when it ran and its trace was written,
// else 1 (2: a wrong command line).
int runFlightLine(Io& io, const char* line, unsigned length);

} // namespace reborn::headless
