// Between a Symbian program's Symbian part (SymbianIo.cpp and the program's own, the SDK's headers) and its portable
// part (FlightIo.cpp and the program's own, the portable libraries): built-in types only, so neither side sees the
// other's headers (A's libstdc++ headers clash with the SDK's gcce.h). Used by the headless program and the player
// (tools/symbian/headless/, tools/symbian/player/; build.md "Building for Symbian").
#pragma once

namespace reborn::bridge
{

// What the Symbian part gives the portable part; each function gets `context` first.
struct Io
{
    void* context;
    // A line of the log.
    void (*log)(void* context, const char* text, unsigned length);
    // Memory kept until the Symbian part frees all (after a flight), aligned for any object; null when there is none.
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

    // ---- for a program that runs on after a flight (the player's menu). The paths and names are in UTF-8.

    // Everything allocate and readFile gave since the last call freed.
    void (*release)(void* context);
    // The names in a folder, in no order, each given to `found`; false when there is no such folder.
    bool (*listFolder)(void* context, const char* path, unsigned pathLength, void* user,
                       void (*found)(void* user, const char* name, unsigned length, bool isFolder));
    // A file deleted; false on an error (logged).
    bool (*removeFile)(void* context, const char* path, unsigned pathLength);
    // The log's last line, cut to `size` bytes: its length.
    unsigned (*lastLine)(void* context, char* text, unsigned size);
};

} // namespace reborn::bridge
