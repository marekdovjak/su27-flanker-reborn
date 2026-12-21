// Between the player's Symbian part (PlayerSymbian.cpp: the window, the threads) and its portable part (PlayerRun.cpp:
// the flight, its pacing, the picture's scaling): built-in types only, as the shared bridge (tools/symbian/shared/
// Bridge.h).
#pragma once

#include "Bridge.h"

namespace reborn::player
{

// What the Symbian part gives the flight's thread beside the bridge's Io; each function gets `context` first.
struct Screen
{
    void* context;
    // A picture drawn: the frame (640 x 480 palette indices), its palette (256 colours, 3 bytes each: red, green,
    // blue) and the step whose state it shows. Copied before it returns.
    void (*show)(void* context, const unsigned char* frame, const unsigned char* palette, unsigned step);
    // The program is ending: the flight stops at its next frame.
    bool (*stopping)(void* context);
    // The wall clock in ms (any origin, wrapping at 32 bits) and a wait of so many ms (ended early when stopping).
    unsigned (*milliseconds)(void* context);
    void (*sleep)(void* context, unsigned ms);
};

// How the flight ended.
enum class Ending
{
    Again,   // played to its end: start it again
    Held,    // played to its end with --hold: its last picture stays until the program ends
    Stopped, // the program is ending
    Failed,  // it cannot be played (the reason logged)
};

// The flight of the player's file (player.md: a line of a flight's command line, or only a track's file name; the
// player's own words --pacing steps and --hold) played at the original's pace, each picture handed to the screen.
Ending playFlight(bridge::Io& io, Screen& screen, const char* line, unsigned length);

// The picture's turns on the screen (render/classic's ScreenTurn).
enum class Turn
{
    None,
    Clockwise,
    Anticlockwise,
};

// The frame through its palette into the screen's 0x00RRGGBB words (render/classic's showOnScreen); false when the
// screen is too small or the words too few.
bool showOnScreen(const unsigned char* frame, const unsigned char* palette, unsigned* pixels, unsigned words,
                  int width, int height, int stride, Turn turn);

} // namespace reborn::player
