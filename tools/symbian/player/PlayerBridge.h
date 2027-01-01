// Between the player's Symbian part (PlayerSymbian.cpp: the window, the threads; ScreenGl.cpp) and its portable part
// (PlayerRun.cpp: the flight, its pacing, the picture's scaling; PlayerMenu.cpp: the menu; PagePainter.cpp: its pages
// drawn; LiveScene.cpp: the scene behind them): built-in types only, as the shared bridge
// (tools/symbian/shared/Bridge.h).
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
        Leave,        // a flight of the menu's is to end: a key that ends the player otherwise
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

// Whose the fingers and the keys are.
enum class Hands
{
    None,   // a flight of the player's file, only shown
    Flight, // flown by them
    Watch,  // a recording of the menu's: its views and its pause
    Menu,
};

// The landscape screen the menu's pages and the modern picture are laid out for: the display's own rows, 360 or the
// E6's 480. The rows are told before the first page or flight and stay the same until the program ends.
const int kScreenWidth = 640;
int screenHeight();
void setScreenHeight(int height);

// The tiles of the controls' layer (TouchLayer), and its pixels: 640 x 360 words.
const unsigned kLayerTiles = 144;
const unsigned kLayerPixels = 640u * 360u;
const unsigned kLayerTileRows = 9;

// The picture, palette indices: classic flat drawn at the screen's rows (render-classic.md "The small picture").
const int kPictureWidth = 480;
const int kPictureHeight = 360;

// How the flight ended.
enum class Ending
{
    Again,   // played to its end: start it again
    Ended,   // flown by hand and over (the menu's END FLIGHT, Ctrl+Q, the step limit), or left: the program ends
    Held,    // played to its end with --hold: its last picture stays until the program ends
    Stopped, // the program is ending
    Failed,  // it cannot be played (the reason logged)
};

// A picture that lies between a menu's page's shapes (the encyclopedia's model): over those before `under`.
struct PagePicture
{
    const unsigned* pixels; // 0xAARRGGBB, the colours times their alpha
    int x;                  // in the page of kScreenWidth x screenHeight() pixels
    int y;
    int width;
    int height;
    unsigned under;
    bool fresh; // other pixels than the last time
};

// What was measured of a flight's picture after its orders: the picture shown, and the chip's own work when it was
// waited for (0: it was not), in µs; then also the chip's memory, everybody's use of it and all there is, in KB (0: the
// phone does not tell).
struct FlightShown
{
    unsigned shownUs;
    unsigned chipUs;
    unsigned memoryUsed;
    unsigned memoryAll;
};

// What the Symbian part gives the flight's thread beside the bridge's Io; each function gets `context` first.
struct Screen
{
    void* context;
    // A picture drawn: kPictureWidth x kPictureHeight palette indices, its palette (256 colours, 3 bytes each: red,
    // green, blue) and the step whose state it shows; `used`: the tiles of the layer with anything drawn (kLayerTiles),
    // null without controls; `drawn`: those drawn again since the last picture (kLayerTileRows words, a bit for each
    // column), null as `used`. Copied before it returns.
    void (*show)(void* context, const unsigned char* picture, const unsigned char* palette, unsigned step,
                 const unsigned char* used, const unsigned short* drawn);
    // The program is ending: the flight stops at its next frame.
    bool (*stopping)(void* context);
    // The wall clock in ms (any origin, wrapping at 32 bits) and a wait of so many ms (ended early when stopping).
    unsigned (*milliseconds)(void* context);
    void (*sleep)(void* context, unsigned ms);
    // Another program is in front (a call, the locked keys, the phone's menu) after this one was: nothing is to be
    // drawn, heard or flown. `rest` writes the log and waits until this one is in front again or the program is ending.
    bool (*away)(void* context);
    void (*rest)(void* context);
    // Whose the fingers and the keys are from now on; what waits of them is dropped.
    void (*hands)(void* context, Hands whose);
    // The next finger or key since the last call; false: none.
    bool (*input)(void* context, Input* input);
    // The controls' layer: kLayerPixels words, written only between lock and unlock (the window's thread reads it).
    unsigned* layer;
    void (*lock)(void* context);
    void (*unlock)(void* context);

    // ---- for the menu

    // The menu's page (`count` of ui's shapes, for kScreenWidth x screenHeight() pixels) in place of the picture: drawn
    // when it returns, so that the shapes can be made anew. `picture`: null for none. `scene`: what is drawn under it
    // (a LiveScene), null for none. False: it cannot be drawn, or the program is ending.
    bool (*page)(void* context, const void* shapes, unsigned count, const PagePicture* picture, void* scene);
    // Memory that stays until the program's end, aligned for any object; null when there is none.
    void* (*keep)(void* context, unsigned size);
    // A flight of the menu's is over: its memory freed (Io::release), the log's lines of it written.
    void (*flightOver)(void* context, Ending ending);
    // The player's own folder: its missions, tracks and settings (ending with a backslash).
    const char* userFolder;
    // The phone has a keyboard with letters.
    bool letters;
    // The time of day in ms.
    unsigned (*dayMs)(void* context);
    // The system's time in whole seconds since 1970: what a mission flown takes its chance from.
    unsigned (*seconds)(void* context);
    // What the pages' scene is loaded by: `work` called on a thread of its own, quieter than this one, with an Io whose
    // memory stays until sceneEnd. One at a time; false: it cannot be begun.
    bool (*sceneBegin)(void* context, void (*work)(void* user, bridge::Io& io), void* user);
    // `work` is done: what it made is this thread's to use.
    bool (*sceneReady)(void* context);
    // The scene over, or its work stopped where it is: what draws `scene` (null: nothing) given back by the window's
    // thread (endScene), then its memory freed.
    void (*sceneEnd)(void* context, void* scene);

    // ---- for a flight in the modern look

    // Its picture (a ModernFlight's) drawn by the graphics chip in the window's thread and shown. Returns when the
    // chip has its orders, before it has drawn: what the picture is made of can then change. False: it cannot be drawn
    // (the flight says why, or the chip lost the window), or the program is ending.
    bool (*flight)(void* context, void* flight);
    // What draws it given back by the window's thread, before the flight's memory goes.
    void (*flightDrawn)(void* context, void* flight);

    // ---- a flight's sound (null: none)

    // A stream of one channel of 16-bit samples, so many a second, from a thread of its own; false: it cannot be begun.
    // Its end tells the log how it went.
    bool (*soundOpen)(void* context, unsigned rate);
    void (*soundClose)(void* context);
    void (*soundPut)(void* context, const short* samples, unsigned count);
    // The samples put and not played yet, those of them dropped, and how often there were none when they were wanted.
    unsigned (*soundQueued)(void* context);
    void (*soundClear)(void* context);
    unsigned (*soundGaps)(void* context);
    // The phone's volume keys pressed since this was asked last: up less down.
    int (*soundSteps)(void* context);
};

// The flight of the player's file (player.md: a line of a flight's command line, or only a track's file name; the
// player's own words --pacing steps and --hold) played at the original's pace, each picture handed to the screen.
Ending playFlight(bridge::Io& io, Screen& screen, const char* line, unsigned length);

// How the menu ended.
enum class MenuEnding
{
    Quit,    // by its way out
    Stopped, // the program is ending
    Failed,  // it cannot be shown (the reason logged)
};

// The game's menu and the flights from it until it ends (player.md "The menu"). The program's words: `-trace FILE`, the
// trace of the first mission flown (in the test folder when it names no drive).
MenuEnding runMenu(bridge::Io& io, Screen& screen, const char* words, unsigned length);

// A script's hand for the checks (HandScript.h), whose standard headers compiler A does not take beside Symbian's: made
// in memory of so many bytes, aligned for any object, its text the caller's while it is used; `count`: its commands;
// the number of the line that cannot be, 0: read.
enum class HandGives
{
    Nothing,
    Event,   // `input`
    Picture, // of the screen, `name` (ending with a 0)
    Away,    // another window in front for `input`'s `code` ms
};
const unsigned kHandName = 33;
unsigned handBytes();
unsigned makeHand(void* memory, const char* text, unsigned length, unsigned& count);
HandGives handNext(void* hand, Hands hands, unsigned ms, Input* input, char (&name)[kHandName]);

// The pages' painter (PagePainter.cpp), in the window's thread with its OpenGL ES 2.0 context current: made in memory
// of so many bytes that lives as long as the pages are drawn, false with the reason in `failed` (ended by a 0); a
// page's `count` shapes from the `first` on drawn into the framebuffer bound.
unsigned pagePainterBytes();
bool makePagePainter(void* memory, char* failed, unsigned size);
void drawPage(void* painter, const void* shapes, unsigned first, unsigned count);
// The pages' scene (Screen::page's) into the framebuffer bound, kScreenWidth x screenHeight() pixels with so many bits
// of depth and stencil, its times taken by a clock of µs; false: it cannot be drawn (the scene says why). What draws it
// given back.
bool drawScene(void* painter, void* scene, unsigned long long (*microseconds)(), unsigned depthBits,
               unsigned stencilBits);
// Whether the scene has another picture than the one drawn last.
bool sceneMoved(const void* scene);
void endScene(void* scene);

// A flight's picture (Screen::flight's; ModernFlight.cpp) into the framebuffer bound, as drawScene; `last`: what was
// measured of the one before. What draws it given back.
bool drawFlight(void* flight, unsigned long long (*microseconds)(), unsigned depthBits, unsigned stencilBits,
                const FlightShown& last);
void endFlight(void* flight);

// The picture's turns on the screen (render/classic's ScreenTurn).
enum class Turn
{
    None,
    Clockwise,
    Anticlockwise,
};

// The picture through its palette into the screen's 0x00RRGGBB words (render/classic's showOnScreen); false when the
// screen is too small or the words too few.
bool showOnScreen(const unsigned char* picture, const unsigned char* palette, unsigned* pixels, unsigned words,
                  int width, int height, int stride, Turn turn);
// The controls' layer over it, by the tiles `used`; false when the screen is not 640 x 360 (turned: 360 x 640).
bool showControls(const unsigned* layer, const unsigned char* used, unsigned* pixels, unsigned words, int width,
                  int height, int stride, Turn turn);

} // namespace reborn::player
