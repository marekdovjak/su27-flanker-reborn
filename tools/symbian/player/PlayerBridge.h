// Between the player's Symbian part (PlayerSymbian.cpp: the window, the threads) and its portable part (PlayerRun.cpp:
// the flight, its pacing, the picture's scaling): built-in types only, as the shared bridge (tools/symbian/shared/
// Bridge.h).
#pragma once

#include "Bridge.h"

namespace reborn::player
{

// A finger or a key of the window. The fingers by their number (the window server's pointer number), their places in
// the landscape picture's pixels however the screen is turned; the keys by Symbian's codes.
struct Input
{
    enum class Kind
    {
        FingerDown,
        FingerMove,
        FingerUp,
        KeyDown,      // `scan`, `modifiers`
        KeyCharacter, // `scan`, `code`, `modifiers`, `repeated`: comes after the key's KeyDown
        KeyUp,        // `scan`
        Lost,         // every finger and key let go (the screen turned, events lost)
    };
    Kind kind;
    int finger;
    int x;
    int y;
    int scan;
    unsigned code;
    unsigned modifiers;
    bool repeated;
};

// The tiles of the controls' layer (TouchLayer), and its pixels: 640 x 360 words.
const unsigned kLayerTiles = 144;
const unsigned kLayerPixels = 640u * 360u;
const unsigned kLayerTileRows = 9;

// The picture as it is shown: the frame made smaller (render/classic's shrinkFrame), palette indices.
const int kPictureWidth = 480;
const int kPictureHeight = 360;

// What the Symbian part gives the flight's thread beside the bridge's Io; each function gets `context` first.
struct Screen
{
    void* context;
    // A picture drawn: the frame (640 x 480 palette indices), its palette (256 colours, 3 bytes each: red, green,
    // blue) and the step whose state it shows; `used`: the tiles of the layer with anything drawn (kLayerTiles), null
    // without controls; `drawn`: those drawn again since the last picture (kLayerTileRows words, a bit for each
    // column), null as `used`. Copied before it returns.
    void (*show)(void* context, const unsigned char* frame, const unsigned char* palette, unsigned step,
                 const unsigned char* used, const unsigned short* drawn);
    // The program is ending: the flight stops at its next frame.
    bool (*stopping)(void* context);
    // The wall clock in ms (any origin, wrapping at 32 bits) and a wait of so many ms (ended early when stopping).
    unsigned (*milliseconds)(void* context);
    void (*sleep)(void* context, unsigned ms);
    // The flight is flown by hand (true) or only shown: whether the fingers and the keys are the flight's.
    void (*flown)(void* context, bool byHand);
    // The next finger or key since the last call; false: none.
    bool (*input)(void* context, Input* input);
    // The controls' layer: kLayerPixels words, written only between lock and unlock (the window's thread reads it).
    unsigned* layer;
    void (*lock)(void* context);
    void (*unlock)(void* context);
};

// How the flight ended.
enum class Ending
{
    Again,   // played to its end: start it again
    Ended,   // flown by hand and over (the menu's END FLIGHT, Ctrl+Q, the step limit): the program ends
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

// The frame (640 x 480) as the picture shown (kPictureWidth x kPictureHeight bytes).
void shrinkFrame(const unsigned char* frame, unsigned char* picture);
// The picture through its palette into the screen's 0x00RRGGBB words (render/classic's showOnScreen); false when the
// screen is too small or the words too few.
bool showOnScreen(const unsigned char* picture, const unsigned char* palette, unsigned* pixels, unsigned words,
                  int width, int height, int stride, Turn turn);
// The controls' layer over it, by the tiles `used`; false when the screen is not 640 x 360 (turned: 360 x 640).
bool showControls(const unsigned* layer, const unsigned char* used, unsigned* pixels, unsigned words, int width,
                  int height, int stride, Turn turn);

} // namespace reborn::player
