// The player on Symbian (.claude/docs/player.md): the game's menu with the flights from it, or the flight the player's
// file names; a track played at the original's pace with classic flat's picture, a mission flown by the fingers and the
// keyboard, with the sound. Two threads: the flight's (256 KB of stack, a heap up to 64 MB: architecture.md "The
// budgets") runs the menu (PlayerMenu.cpp) and the simulation, draws each picture (PlayerRun.cpp) and hands it over,
// made 480 x 360; the window's (begun by the program's main thread, which only waits for its end: that one's stack is
// too small for the menu's live scene) owns the window (the shared AppWindow) and has the graphics chip show the latest
// picture (ScreenGl): its colours, black bars beside, turned a quarter when the screen is in portrait, so the picture
// always lies in landscape, over it the flown flight's controls. Where the chip cannot, the same goes into a bitmap of
// the screen's size. A third thread loads the menu's scene (LiveScene.cpp), quietly beside them. The window's fingers
// and keys go through a queue to the flight's thread. The red key (the program sent to the background), Escape and
// the right soft key end it; a flight only shown also Backspace and a tap in the corner. In the menu's flights these
// lead back to the menu (but for the red key). Another program in front (a call, the locked keys, the red or the menu
// key) makes this one rest until it is in front again; the phone's list of programs ends it.
//   reborn_player_<tag>.exe    the flight of E:\Data\Su27FlankerReborn\player.txt, else (or with -menu there) the menu;
//                              without a graphics chip to show it the first track (*.TRK by name) of Game\MISSION\
// The log: User\reborn-player-<tag>.txt (and RDebug), written every 5 s and at the end. No leaves: the same file builds
// with compiler A (E32Main) and B (main()).
#include "AppWindow.h"
#include "PlayerBridge.h"
#include "ScreenGl.h"
#include "SoundStream.h"
#include "SymbianIo.h"

#include <e32base.h>
#include <e32debug.h>
#include <e32keys.h>
#include <e32std.h>
#include <f32file.h>
#include <fbs.h>
#include <hal.h>
#include <w32std.h>

#ifndef REBORN_PLAYER_TAG
#define REBORN_PLAYER_TAG "unknown"
#endif

#ifndef REBORN_PLAYER_UID3
#define REBORN_PLAYER_UID3 0
#endif

// PlayerKeys.h's codes are the system's.
__ASSERT_COMPILE(EStdKeyBackspace == 0x01 && EStdKeyEnter == 0x03 && EStdKeySpace == 0x05);
__ASSERT_COMPILE(EStdKeyLeftArrow == 0x0E && EStdKeyRightArrow == 0x0F && EStdKeyUpArrow == 0x10 &&
                 EStdKeyDownArrow == 0x11);
__ASSERT_COMPILE(EStdKeyEscape == 0x04 && EStdKeyDevice1 == 0xA5 && EStdKeyDevice3 == 0xA7);
__ASSERT_COMPILE(EStdKeyTab == 0x02 && EStdKeyHome == 0x08 && EStdKeyEnd == 0x09 && EStdKeyPageUp == 0x0A &&
                 EStdKeyPageDown == 0x0B && EStdKeyInsert == 0x0C && EStdKeyDelete == 0x0D && EStdKeyNumLock == 0x1B);
__ASSERT_COMPILE(EStdKeyF1 == 0x60 && EStdKeyF11 == 0x6A && EStdKeyXXX == 0x78);
__ASSERT_COMPILE(EStdKeyNkpForwardSlash == 0x84 && EStdKeyNkpEnter == 0x88 && EStdKeyNkp1 == 0x89 &&
                 EStdKeyNkp0 == 0x92 && EStdKeyNkpFullStop == 0x93);
__ASSERT_COMPILE((EModifierLeftCtrl | EModifierRightCtrl | EModifierCtrl) == 0xE0);
__ASSERT_COMPILE((EModifierLeftShift | EModifierRightShift | EModifierShift) == 0x700);

namespace
{
using namespace reborn::symbian_io;
using reborn::symbian_window::AppWindow;

const char kGameFolder[] = "E:\\Data\\Su27FlankerReborn\\Game\\";
const char kTracks[] = "E:\\Data\\Su27FlankerReborn\\Game\\MISSION\\";
const char kTestFolder[] = "E:\\Data\\Su27FlankerReborn\\Test\\";
const char kUserFolder[] = "E:\\Data\\Su27FlankerReborn\\User\\";
_LIT8(KMenuWord, "-menu");
_LIT(KPlayerFile, "E:\\Data\\Su27FlankerReborn\\player.txt");
_LIT(KHandFile, "E:\\Data\\Su27FlankerReborn\\hand.txt");
_LIT(KShotProgram, "reborn_shot_clang.exe"); // tools/symbian/shot, when it is on the phone
_LIT(KLogFile, "E:\\Data\\Su27FlankerReborn\\User\\reborn-player-" REBORN_PLAYER_TAG ".txt");
_LIT(KThreadName, "reborn-player-flight");
_LIT(KWindowThreadName, "reborn-player-window");
_LIT(KSceneThreadName, "reborn-player-scene");
_LIT(KOtherThreadName, "reborn-player-other");
_LIT(KCaption, "Su-27 Flanker Reborn");
// What the phone's list of programs and the system short of memory send to close a program (apgtask.h's
// EApaSystemEventShutdown and EApaSystemEventSecureShutdown; compiler B's platform headers have no such file).
const TInt kSystemShutdown = 1;
const TInt kSystemSecureShutdown = 100;
const TInt kStack = 256 * 1024;
const TInt kWindowStack = 192 * 1024; // the modern renderer's (LiveScene.cpp)
const TInt kHeapMax = 64 * 1024 * 1024;
const TInt kSceneLogSize = 4 * 1024;
const TInt kLogSize = 64 * 1024;
const TInt kTraceSize = 64 * 1024; // what --trace gathers before each write to the card
const TInt kPictureBytes = reborn::player::kPictureWidth * reborn::player::kPictureHeight;
const TInt kMaxLine = 1024;
const TUint32 kLogEveryMs = 5000;
const TInt kStopWaitUs = 5000000;
const TInt kExitCorner = 64; // the top right corner's pixels that end the player when tapped
const TInt kInputs = 64;     // the fingers' and keys' events waiting for the flight's next frame
const TInt kFingers = 8;     // the fingers told apart

// Between the two threads, under `lock`.
struct Shared
{
    RMutex lock;
    TThreadId ui;
    TUint8* picture = nullptr; // the latest picture (in the flight thread's heap; valid while that thread lives)
    TUint8 palette[768];
    TUint step = 0;
    TBool any = EFalse;                       // a picture came
    TBool fresh = EFalse;                     // a picture not shown yet
    TRequestStatus* waiting = nullptr;        // the main thread's request for the next picture
    TBool stop = EFalse;                      // the program is ending
    TBool away = EFalse;                      // another program is in front, after this one was
    RSemaphore back;                          // signalled when it is no more, and at the end
    TUint32* layer = nullptr;                 // the controls' pixels (in the flight thread's heap, as `picture`)
    TUint8 used[reborn::player::kLayerTiles]; // the layer's tiles with anything drawn
    TUint16 drawn[reborn::player::kLayerTileRows] = {}; // its tiles drawn again that the window has not taken yet
    TBool controls = EFalse;                            // the picture has controls over it
    // The menu's page (its shapes in the flight thread's heap, which waits for `pageDone` until they are drawn).
    const void* page = nullptr;
    TUint pageShapes = 0;
    const reborn::player::PagePicture* pagePicture = nullptr;
    TAny* pageScene = nullptr; // drawn under it
    TAny* sceneOver = nullptr; // a scene whose drawing is to be given back, in place of a page
    TAny* flown = nullptr;     // a flight's picture in the modern look, in place of a page
    TAny* flownOver = nullptr; // a flight whose drawing is to be given back
    TAny* painter = nullptr;   // the pages' painter's memory, in the same heap
    TBool pageDrawn = EFalse;
    RSemaphore pageDone;
    reborn::player::Hands hands = reborn::player::Hands::None; // whose the fingers and the keys are
    TBool menu = EFalse;                                       // the menu is there: the flights are its own
    reborn::player::Input inputs[kInputs];                     // the oldest first
    TInt inputCount = 0;
    TInt inputMost = 0;  // the most that waited, for the log
    TBuf8<1024> uiLines; // the main thread's lines for the log
};

// The thread that loads the menu's scene (Screen::sceneBegin), and holds its memory, in its own heap, until it is told
// to end.
struct SceneThread
{
    RThread thread;
    TBool made = EFalse;
    TInt begun = 0; // how many there have been
    TRequestStatus ended;
    RSemaphore end;
    void (*work)(void* user, reborn::bridge::Io& io) = nullptr;
    void* user = nullptr;
    RMutex* lock = nullptr; // Shared's
    TBool ready = EFalse;   // under it
    IoState io;
    reborn::bridge::Io bridge{};
};

// The flight thread's own.
struct Flight
{
    Shared* shared = nullptr;
    SceneThread scene;
    IoState io;
    reborn::bridge::Io bridge{};
    RThread ui;
    TUint32 lastLog = 0;
    RTimer timer;
    TBool timerMade = EFalse;
    RBuf8 handText; // the checks' script and its reader (PlayerBridge.h); none without the file
    TAny* hand = nullptr;
    reborn::player::SoundStream sound;
};

// A wait of the flight's thread through its own timer (User::After waited a minute and more now and then in EKA2L1).
void Wait(Flight& flight, TInt microseconds)
{
    if (!flight.timerMade)
    {
        User::After(microseconds);
        return;
    }

    TRequestStatus status;

    flight.timer.HighRes(status, microseconds);
    User::WaitForRequest(status);
}

TBool Stopping(Shared& shared)
{
    shared.lock.Wait();

    const TBool stop = shared.stop;

    shared.lock.Signal();

    return stop;
}

// Another program is in front and this one is not ending.
TBool Away(Shared& shared)
{
    shared.lock.Wait();

    const TBool away = shared.away && !shared.stop;

    shared.lock.Signal();

    return away;
}

// The wall clock in ms from the fast counter (its wraps counted), else the system's ticks.
TUint32 FlightMs(Flight& flight)
{
    const unsigned long long perSecond = flight.bridge.ticksPerSecond;

    return perSecond == 0 ? User::NTickCount()
                          : static_cast<TUint32>(flight.bridge.ticks(&flight.io) * 1000u / perSecond);
}

// The main thread's lines taken into the log, the log written.
void FlushLog(Flight& flight)
{
    Shared& shared = *flight.shared;
    TBuf8<1024> lines;

    shared.lock.Wait();
    lines.Copy(shared.uiLines);
    shared.uiLines.Zero();
    shared.lock.Signal();

    TPtrC8 rest(lines);

    while (rest.Length() > 0)
    {
        TInt end = rest.Locate('\n');

        if (end < 0)
        {
            end = rest.Length();
        }

        LogLine(flight.io, rest.Left(end));
        rest.Set(end < rest.Length() ? rest.Mid(end + 1) : TPtrC8());
    }

    WriteLog(flight.io, KLogFile);
    flight.lastLog = FlightMs(flight);
}

// --- the portable part's Screen ------------------------------------------------------------------------------------

void ScreenShow(void* context, const unsigned char* picture, const unsigned char* palette, unsigned step,
                const unsigned char* used, const unsigned short* drawn)
{
    Flight& flight = *static_cast<Flight*>(context);
    Shared& shared = *flight.shared;

    shared.lock.Wait();
    Mem::Copy(shared.picture, picture, kPictureBytes);
    Mem::Copy(shared.palette, palette, sizeof(shared.palette));
    shared.step = step;
    shared.controls = used != nullptr;

    if (used != nullptr)
    {
        Mem::Copy(shared.used, used, sizeof(shared.used));

        for (TUint row = 0; row < reborn::player::kLayerTileRows; ++row)
        {
            shared.drawn[row] |= drawn[row];
        }
    }

    shared.any = ETrue;
    shared.fresh = ETrue;

    if (shared.waiting != nullptr)
    {
        TRequestStatus* status = shared.waiting;

        shared.waiting = nullptr;
        flight.ui.RequestComplete(status, KErrNone);
    }

    shared.lock.Signal();
}

bool ScreenStopping(void* context)
{
    return Stopping(*static_cast<Flight*>(context)->shared);
}

unsigned ScreenMilliseconds(void* context)
{
    return FlightMs(*static_cast<Flight*>(context));
}

// Waits, at most 50 ms at a time so that the end is seen; the log written every 5 s.
void ScreenSleep(void* context, unsigned ms)
{
    Flight& flight = *static_cast<Flight*>(context);
    const TUint32 until = FlightMs(flight) + ms;

    for (;;)
    {
        const TInt left = static_cast<TInt>(until - FlightMs(flight));

        if (left <= 0 || Stopping(*flight.shared))
        {
            break;
        }

        Wait(flight, (left < 50 ? left : 50) * 1000);
    }

    if (FlightMs(flight) - flight.lastLog >= kLogEveryMs)
    {
        FlushLog(flight);
    }
}

bool ScreenAway(void* context)
{
    return Away(*static_cast<Flight*>(context)->shared);
}

// Nothing runs while it waits: the phone's processor is the other program's.
void ScreenRest(void* context)
{
    Flight& flight = *static_cast<Flight*>(context);

    if (!Away(*flight.shared))
    {
        return;
    }

    FlushLog(flight);

    while (Away(*flight.shared))
    {
        flight.shared->back.Wait();
    }
}

void ScreenHands(void* context, reborn::player::Hands whose)
{
    Shared& shared = *static_cast<Flight*>(context)->shared;

    shared.lock.Wait();
    shared.hands = whose;
    shared.menu = shared.menu || whose == reborn::player::Hands::Menu;
    shared.inputCount = 0;
    shared.lock.Signal();
}

// The checks' other program: a window group in front of the player's for so many ms, without a window, as a call's
// takes the focus.
TInt OtherMain(TAny* ms)
{
    CTrapCleanup* const cleanup = CTrapCleanup::New();
    RWsSession ws;
    TInt error = cleanup == nullptr ? KErrNoMemory : ws.Connect();

    if (error == KErrNone)
    {
        RWindowGroup group(ws);
        RTimer timer;

        error = group.Construct(reinterpret_cast<TUint32>(&group), ETrue);

        if (error == KErrNone && (error = timer.CreateLocal()) == KErrNone)
        {
            TRequestStatus status;

            group.SetOrdinalPosition(0);
            ws.Flush();
            timer.HighRes(status, reinterpret_cast<TInt>(ms) * 1000);
            User::WaitForRequest(status);
            timer.Close();
        }

        group.Close();
        ws.Close();
    }

    delete cleanup;

    return error;
}

void HandAway(Flight& flight, TInt ms)
{
    RThread other;
    const TInt error = other.Create(KOtherThreadName, OtherMain, KDefaultStackSize, KMinHeapSize, 0x40000,
                                    reinterpret_cast<TAny*>(ms), EOwnerThread);

    if (error == KErrNone)
    {
        other.Resume();
        other.Close();
    }

    TBuf8<64> line;

    line.Format(_L8("player.hand_away=%d ms, error %d"), ms, error);
    LogLine(flight.io, line);
}

// The checks' script: what it gives now beside the window's own fingers and keys; its pictures of the screen are taken
// by a program of their own.
bool HandInput(Flight& flight, reborn::player::Hands hands, reborn::player::Input* input)
{
    typedef reborn::player::HandGives Gives;

    for (;;)
    {
        char called[reborn::player::kHandName];
        const Gives given = reborn::player::handNext(flight.hand, hands, FlightMs(flight), input, called);

        if (given == Gives::Away)
        {
            HandAway(flight, static_cast<TInt>(input->code));
            continue;
        }

        if (given != Gives::Picture)
        {
            return given == Gives::Event;
        }

        TBuf<reborn::player::kHandName> name;

        name.Copy(TPtrC8(reinterpret_cast<const TUint8*>(called)));

        RProcess shot;
        const TInt error = shot.Create(KShotProgram, name);

        if (error == KErrNone)
        {
            shot.Resume();
            shot.Close();
        }

        TBuf8<96> line;

        line.Format(_L8("player.hand_picture="));
        line.Append(name);
        line.AppendFormat(_L8(", error %d"), error);
        LogLine(flight.io, line);
    }
}

// The script read; without its file nothing of it is there.
void OpenHand(Flight& flight)
{
    RFile file;
    TInt size = 0;

    if (file.Open(flight.io.fs, KHandFile, EFileRead | EFileShareReadersOnly) == KErrNone)
    {
        if (file.Size(size) == KErrNone && size > 0 && flight.handText.Create(size) == KErrNone &&
            file.Read(flight.handText, size) == KErrNone)
        {
            flight.hand = User::Alloc(static_cast<TInt>(reborn::player::handBytes()));
        }

        file.Close();
    }

    if (flight.hand != nullptr)
    {
        unsigned count = 0;
        const unsigned wrong =
            reborn::player::makeHand(flight.hand, reinterpret_cast<const char*>(flight.handText.Ptr()),
                                     static_cast<unsigned>(flight.handText.Length()), count);
        TBuf8<64> line;

        line.Format(_L8("player.hand=%u commands, wrong line %u"), count, wrong);
        LogLine(flight.io, line);
    }
}

void CloseHand(Flight& flight)
{
    User::Free(flight.hand);
    flight.hand = nullptr;
    flight.handText.Close();
}

bool ScreenInput(void* context, reborn::player::Input* input)
{
    Flight& flight = *static_cast<Flight*>(context);
    Shared& shared = *flight.shared;

    shared.lock.Wait();

    const reborn::player::Hands hands = shared.hands;
    const TBool any = shared.inputCount > 0;

    if (any)
    {
        *input = shared.inputs[0];
        --shared.inputCount;

        for (TInt i = 0; i < shared.inputCount; ++i)
        {
            shared.inputs[i] = shared.inputs[i + 1];
        }
    }

    shared.lock.Signal();

    return any || (flight.hand != nullptr && HandInput(flight, hands, input));
}

void ScreenLock(void* context)
{
    static_cast<Flight*>(context)->shared->lock.Wait();
}

void ScreenUnlock(void* context)
{
    static_cast<Flight*>(context)->shared->lock.Signal();
}

// A page or a flight's picture, or a scene or a flight over, given to the window's thread: this one waits until it is
// done with it.
bool Ask(Flight& flight, const void* shapes, unsigned count, const reborn::player::PagePicture* picture, TAny* scene,
         TAny* sceneOver, TAny* flown = nullptr, TAny* flownOver = nullptr)
{
    Shared& shared = *flight.shared;

    shared.lock.Wait();

    const TBool stop = shared.stop;

    if (!stop)
    {
        shared.page = shapes;
        shared.pageShapes = count;
        shared.pagePicture = picture;
        shared.pageScene = scene;
        shared.sceneOver = sceneOver;
        shared.flown = flown;
        shared.flownOver = flownOver;
        shared.pageDrawn = EFalse;
        shared.fresh = ETrue;

        if (shared.waiting != nullptr)
        {
            TRequestStatus* status = shared.waiting;

            shared.waiting = nullptr;
            flight.ui.RequestComplete(status, KErrNone);
        }
    }

    shared.lock.Signal();

    if (stop)
    {
        return false;
    }

    shared.pageDone.Wait(); // the end signals it too
    shared.lock.Wait();
    shared.page = nullptr;
    shared.sceneOver = nullptr;
    shared.flown = nullptr;
    shared.flownOver = nullptr;

    const TBool drawn = shared.pageDrawn && !shared.stop;

    shared.lock.Signal();

    return drawn;
}

bool ScreenPage(void* context, const void* shapes, unsigned count, const reborn::player::PagePicture* picture,
                void* scene)
{
    Flight& flight = *static_cast<Flight*>(context);

    if (flight.shared->painter == nullptr)
    {
        flight.shared->painter = User::Alloc(static_cast<TInt>(reborn::player::pagePainterBytes()));
    }

    return Ask(flight, shapes, count, picture, scene, nullptr);
}

bool ScreenFlight(void* context, void* flown)
{
    Flight& flight = *static_cast<Flight*>(context);

    // Here too: a flight the phone does not keep up with never waits for its next step.
    if (FlightMs(flight) - flight.lastLog >= kLogEveryMs)
    {
        FlushLog(flight);
    }

    return Ask(flight, nullptr, 0, nullptr, nullptr, nullptr, flown);
}

void ScreenFlightDrawn(void* context, void* flown)
{
    Ask(*static_cast<Flight*>(context), nullptr, 0, nullptr, nullptr, nullptr, nullptr, flown);
}

unsigned ScreenDayMs(void*)
{
    TTime now;

    now.HomeTime();

    const TDateTime at = now.DateTime();

    return ((at.Hour() * 60 + at.Minute()) * 60 + at.Second()) * 1000u + at.MicroSecond() / 1000u;
}

unsigned ScreenSeconds(void*)
{
    _LIT(KFrom, "19700000:"); // the 1st of January

    TTime now;

    now.UniversalTime();

    return static_cast<unsigned>((now.Int64() - TTime(KFrom).Int64()) / 1000000);
}

TInt SceneMain(TAny* any)
{
    SceneThread& scene = *static_cast<SceneThread*>(any);
    TInt result = OpenIo(scene.io, "reborn_player_scene " REBORN_PLAYER_TAG, kSceneLogSize, 0);

    if (result == KErrNone)
    {
        // The flight's thread reads what is asked for later.
        result = scene.io.fs.ShareAuto();
        scene.bridge = MakeIo(scene.io, kGameFolder, kTestFolder);
        scene.work(scene.user, scene.bridge);
    }

    scene.lock->Wait();
    scene.ready = ETrue;
    scene.lock->Signal();
    scene.end.Wait();
    CloseIo(scene.io);

    return result;
}

bool ScreenSceneBegin(void* context, void (*work)(void* user, reborn::bridge::Io& io), void* user)
{
    Flight& flight = *static_cast<Flight*>(context);
    SceneThread& scene = flight.scene;

    if (scene.made || scene.end.CreateLocal(0) != KErrNone)
    {
        return false;
    }

    scene.io = IoState();
    scene.work = work;
    scene.user = user;
    scene.lock = &flight.shared->lock;
    scene.ready = EFalse;

    // A name of its own: the system may still hold the one of a scene that has just ended.
    TBuf<48> name;

    name.Format(_L("%S-%d"), &KSceneThreadName(), ++scene.begun);

    const TInt made = scene.thread.Create(name, SceneMain, kStack, KMinHeapSize, kHeapMax, &scene, EOwnerThread);

    if (made != KErrNone)
    {
        TBuf8<48> line;

        line.Format(_L8("player.scene_thread=error %d"), made);
        LogLine(flight.io, line);
        scene.end.Close();

        return false;
    }

    scene.made = ETrue;
    scene.thread.SetPriority(EPriorityLess);
    scene.thread.Logon(scene.ended);
    scene.thread.Resume();

    return true;
}

bool ScreenSceneReady(void* context)
{
    Flight& flight = *static_cast<Flight*>(context);

    flight.shared->lock.Wait();

    const TBool ready = flight.scene.made && flight.scene.ready;

    flight.shared->lock.Signal();

    return ready;
}

void ScreenSceneEnd(void* context, void* drawn)
{
    Flight& flight = *static_cast<Flight*>(context);
    SceneThread& scene = flight.scene;

    if (!scene.made)
    {
        return;
    }

    if (drawn != nullptr)
    {
        Ask(flight, nullptr, 0, nullptr, nullptr, drawn);
    }

    if (ScreenSceneReady(context))
    {
        scene.end.Signal();
    }
    else
    {
        // Stopped where it is; its files and its heap go with it.
        scene.thread.Kill(KErrCancel);
    }

    User::WaitForRequest(scene.ended);

    if (scene.thread.ExitType() == EExitPanic)
    {
        TBuf8<KMaxExitCategoryName + 48> line;
        TBuf8<KMaxExitCategoryName> category;

        category.Copy(scene.thread.ExitCategory());
        line.Format(_L8("player.scene_panic=%S %d"), &category, scene.thread.ExitReason());
        LogLine(flight.io, line);
    }

    scene.thread.Close();
    scene.end.Close();
    scene.made = EFalse;
}

void* ScreenKeep(void*, unsigned size)
{
    return User::Alloc(static_cast<TInt>(size));
}

// The phones with a keyboard: the E7's system does not tell of it (HAL::EKeyboard: -5).
const TInt kMachineE7 = 0x2002BF96;
const TInt kMachineE6 = 0x20023767;

// Whether the phone has a keyboard with letters: without one there is nothing to type with here.
bool HasLetters(Flight& flight)
{
    TInt keyboard = 0;
    TInt machine = 0;
    const TInt error = HAL::Get(HAL::EKeyboard, keyboard);

    HAL::Get(HAL::EMachineUid, machine);

    TBuf8<80> line;

    line.Format(_L8("player.keyboard=%d, error %d, machine 0x%08x"), keyboard, error, machine);
    LogLine(flight.io, line);

    return machine == kMachineE7 || machine == kMachineE6 || (error == KErrNone && (keyboard & EKeyboard_Full) != 0);
}

void LogFlightEnd(Flight& flight, reborn::player::Ending ending)
{
    TInt used = 0;

    User::Heap().AllocSize(used);

    TBuf8<128> after;

    after.Format(_L8("player.flight_end=%d, the heap %d KB, %d KB of it used, at most %d events waited"),
                 static_cast<TInt>(ending), User::Heap().Size() / 1024, used / 1024, flight.shared->inputMost);
    LogLine(flight.io, after);
}

void ScreenFlightOver(void* context, reborn::player::Ending ending)
{
    Flight& flight = *static_cast<Flight*>(context);

    EndFlight(flight.io);
    LogFlightEnd(flight, ending);
    FlushLog(flight);

    // The log's memory is for a program of many flights too: what is long over goes.
    RBuf8& log = flight.io.log;

    if (log.Length() > log.MaxLength() / 2)
    {
        const TInt half = log.Length() / 2;
        const TInt line = log.Mid(half).Locate('\n');

        log.Delete(0, half + line + 1);
        LogLine(flight.io, _L8("player.log=its older half left out"));
    }
}

// The line of player.txt: its first one that is not empty or a comment.
TBool PlayerLine(Flight& flight, RBuf8& line)
{
    RFs& fs = flight.io.fs;
    RFile file;
    TInt size = 0;

    if (file.Open(fs, KPlayerFile, EFileRead | EFileShareReadersOnly) == KErrNone && file.Size(size) == KErrNone &&
        size > 0)
    {
        RBuf8 text;

        if (text.Create(size) == KErrNone && file.Read(text, size) == KErrNone)
        {
            TPtrC8 rest(text);

            while (rest.Length() > 0)
            {
                TInt end = rest.Locate('\n');

                if (end < 0)
                {
                    end = rest.Length();
                }

                TPtrC8 candidate(rest.Left(end));

                rest.Set(end < rest.Length() ? rest.Mid(end + 1) : TPtrC8());

                const TInt comment = candidate.Locate('#');

                if (comment >= 0)
                {
                    candidate.Set(candidate.Left(comment));
                }

                TBuf8<kMaxLine> trimmed;

                trimmed.Copy(candidate.Left(kMaxLine));
                trimmed.TrimAll();

                if (trimmed.Length() > 0 && line.Create(trimmed) == KErrNone)
                {
                    text.Close();
                    file.Close();

                    return ETrue;
                }
            }
        }

        text.Close();
    }

    file.Close();

    return EFalse;
}

// Whether the program was started with -menu on its command line (the checks', through CODA: the phone's player.txt
// stays as it is).
TBool MenuOrdered()
{
    TBuf<16> words;

    if (User::CommandLineLength() <= words.MaxLength())
    {
        User::CommandLine(words);
        words.TrimAll();
    }

    return words == _L("-menu");
}

// The first track of the game by its name.
TBool FirstTrack(Flight& flight, RBuf8& line)
{
    TBuf8<KMaxFileName> first;

    flight.bridge.listFolder(flight.bridge.context, kTracks, sizeof(kTracks) - 1, &first,
                             [](void* user, const char* name, unsigned length, bool isFolder)
                             {
                                 TBuf8<KMaxFileName>& least = *static_cast<TBuf8<KMaxFileName>*>(user);
                                 const TPtrC8 one(reinterpret_cast<const TUint8*>(name), static_cast<TInt>(length));
                                 if (!isFolder && one.Length() > 4 && one.Length() <= least.MaxLength() &&
                                     one.Right(4).CompareF(_L8(".trk")) == 0 &&
                                     (least.Length() == 0 || one.CompareF(least) < 0))
                                 {
                                     least = one;
                                 }
                             });

    return first.Length() > 0 && line.Create(first) == KErrNone;
}

// --- a flight's sound (SoundStream.h)

bool ScreenSoundOpen(void* context, unsigned rate)
{
    Flight& flight = *static_cast<Flight*>(context);
    const TInt error = flight.sound.Open(static_cast<TInt>(rate));

    if (error != KErrNone)
    {
        TBuf8<48> line;

        line.Format(_L8("player.sound_error=%d"), error);
        LogLine(flight.io, line);
    }

    return error == KErrNone;
}

void ScreenSoundClose(void* context)
{
    Flight& flight = *static_cast<Flight*>(context);

    if (!flight.sound.IsOpen())
    {
        return;
    }

    TBuf8<160> line;

    line.Format(_L8("player.sound_end=opened %d times, %d samples, %d gaps, the last error %d, the volume keys' %d"),
                flight.sound.Opened(), flight.sound.Given(), flight.sound.Gaps(), flight.sound.Error(),
                flight.sound.KeysError());

    const TInt ended = flight.sound.Close();

    if (ended != KErrNone)
    {
        line.AppendFormat(_L8(", its thread ended by itself %d"), ended);
    }

    LogLine(flight.io, line);
}

void ScreenSoundPut(void* context, const short* samples, unsigned count)
{
    static_cast<Flight*>(context)->sound.Put(samples, static_cast<TInt>(count));
}

unsigned ScreenSoundQueued(void* context)
{
    return static_cast<unsigned>(static_cast<Flight*>(context)->sound.Queued());
}

void ScreenSoundClear(void* context)
{
    static_cast<Flight*>(context)->sound.Clear();
}

unsigned ScreenSoundGaps(void* context)
{
    return static_cast<unsigned>(static_cast<Flight*>(context)->sound.Gaps());
}

int ScreenSoundSteps(void* context)
{
    return static_cast<Flight*>(context)->sound.Steps();
}

TInt PlayFlights(Flight& flight)
{
    Shared& shared = *flight.shared;
    reborn::bridge::Io& io = flight.bridge;
    reborn::player::Screen screen{&flight,
                                  &ScreenShow,
                                  &ScreenStopping,
                                  &ScreenMilliseconds,
                                  &ScreenSleep,
                                  &ScreenAway,
                                  &ScreenRest,
                                  &ScreenHands,
                                  &ScreenInput,
                                  reinterpret_cast<unsigned*>(shared.layer),
                                  &ScreenLock,
                                  &ScreenUnlock,
                                  &ScreenPage,
                                  &ScreenKeep,
                                  &ScreenFlightOver,
                                  kUserFolder,
                                  HasLetters(flight),
                                  &ScreenDayMs,
                                  &ScreenSeconds,
                                  &ScreenSceneBegin,
                                  &ScreenSceneReady,
                                  &ScreenSceneEnd,
                                  &ScreenFlight,
                                  &ScreenFlightDrawn,
                                  &ScreenSoundOpen,
                                  &ScreenSoundClose,
                                  &ScreenSoundPut,
                                  &ScreenSoundQueued,
                                  &ScreenSoundClear,
                                  &ScreenSoundGaps,
                                  &ScreenSoundSteps};
    RBuf8 line;
    const TBool named = !MenuOrdered() && PlayerLine(flight, line);
    const TBool asked = named && line.Left(KMenuWord().Length()) == KMenuWord;

    if (!named || asked)
    {
        const TPtrC8 words(asked ? line.Mid(KMenuWord().Length()) : TPtrC8());
        const reborn::player::MenuEnding ending = reborn::player::runMenu(
            io, screen, reinterpret_cast<const char*>(words.Ptr()), static_cast<unsigned>(words.Length()));

        EndFlight(flight.io);
        line.Close();
        FlushLog(flight);

        if (ending != reborn::player::MenuEnding::Failed)
        {
            return KErrNone;
        }

        ScreenHands(&flight, reborn::player::Hands::None);
        shared.lock.Wait();
        shared.menu = EFalse; // the keys end the program again
        shared.lock.Signal();
    }

    if ((!named || asked) && !FirstTrack(flight, line))
    {
        LogLine(flight.io, _L8("player.error=no player.txt and no track in Game\\MISSION\\"));
        FlushLog(flight);

        return KErrNotFound;
    }

    TBuf8<kMaxLine + 32> head;

    head.Append(_L8("player.flight="));
    head.Append(line.Left(kMaxLine));
    LogLine(flight.io, head);

    TInt result = KErrNone;

    for (TInt played = 1;; ++played)
    {
        const reborn::player::Ending ending = reborn::player::playFlight(
            io, screen, reinterpret_cast<const char*>(line.Ptr()), static_cast<unsigned>(line.Length()));

        EndFlight(flight.io);
        LogFlightEnd(flight, ending);

        if (ending == reborn::player::Ending::Again && !Stopping(shared))
        {
            TBuf8<32> after;

            after.Format(_L8("player.again=%d"), played + 1);
            LogLine(flight.io, after);
            FlushLog(flight);

            continue;
        }

        if (ending == reborn::player::Ending::Held)
        {
            LogLine(flight.io, _L8("player.held=yes"));
            FlushLog(flight);

            while (!Stopping(shared))
            {
                ScreenRest(&flight);
                Wait(flight, 100000);

                if (FlightMs(flight) - flight.lastLog >= kLogEveryMs)
                {
                    FlushLog(flight);
                }
            }
        }

        result = ending == reborn::player::Ending::Failed ? KErrGeneral : KErrNone;

        break;
    }

    line.Close();
    FlushLog(flight);

    return result;
}

TInt FlightThread(TAny* any)
{
    Flight flight;

    flight.shared = static_cast<Shared*>(any);

    TInt result = OpenIo(flight.io, "reborn_player " REBORN_PLAYER_TAG, kLogSize, kTraceSize);
    TUint8* picture = result == KErrNone ? static_cast<TUint8*>(User::AllocZ(kPictureBytes)) : nullptr;
    TUint32* layer = picture == nullptr
                         ? nullptr
                         : static_cast<TUint32*>(User::AllocZ(reborn::player::kLayerPixels * sizeof(TUint32)));

    if (layer != nullptr && flight.ui.Open(flight.shared->ui) == KErrNone)
    {
        flight.shared->lock.Wait();
        flight.shared->picture = picture;
        flight.shared->layer = layer;
        flight.shared->lock.Signal();
        flight.bridge = MakeIo(flight.io, kGameFolder, kTestFolder);
        flight.timerMade = flight.timer.CreateLocal() == KErrNone;
        flight.lastLog = FlightMs(flight);
        OpenHand(flight);
        result = PlayFlights(flight);
        CloseHand(flight);

        if (flight.timerMade)
        {
            flight.timer.Close();
        }

        flight.ui.Close();
    }
    else
    {
        result = KErrNoMemory;
    }

    CloseIo(flight.io);

    return result;
}

// --- the main thread: the window -----------------------------------------------------------------------------------

void UiLine(Shared& shared, const TDesC8& line)
{
    RDebug::Printf("reborn_player %s: %S", REBORN_PLAYER_TAG, &line);
    shared.lock.Wait();

    if (shared.uiLines.Length() + line.Length() + 1 <= shared.uiLines.MaxLength())
    {
        shared.uiLines.Append(line);
        shared.uiLines.Append('\n');
    }

    shared.lock.Signal();
}

// The picture's turn on a screen of this mode: none in landscape; in portrait the quarter that takes it to a
// landscape mode's lie (the modes' rotations differ by it), clockwise when no mode tells.
reborn::player::Turn TurnFor(AppWindow& app, const TPixelsAndRotation& now)
{
    if (now.iPixelSize.iWidth >= now.iPixelSize.iHeight)
    {
        return reborn::player::Turn::None;
    }

    for (TInt mode = 0; mode < app.screen->NumScreenModes(); ++mode)
    {
        TPixelsAndRotation other;

        app.screen->GetScreenModeSizeAndRotation(mode, other);

        if (other.iPixelSize.iWidth > other.iPixelSize.iHeight)
        {
            const TInt quarters = (static_cast<TInt>(other.iRotation) - static_cast<TInt>(now.iRotation) + 4) % 4;

            if (quarters == 3)
            {
                return reborn::player::Turn::Anticlockwise;
            }

            return reborn::player::Turn::Clockwise;
        }
    }

    return reborn::player::Turn::Clockwise;
}

// An event for the flight. A finger's move takes the place of its move still waiting; with no room left everything
// waiting is dropped for one "all let go", so no finger or key stays held.
void Give(Shared& shared, const reborn::player::Input& input)
{
    typedef reborn::player::Input::Kind Kind;

    shared.lock.Wait();

    TBool taken = EFalse;

    if (input.kind == Kind::FingerMove)
    {
        for (TInt i = shared.inputCount - 1; i >= 0 && shared.inputs[i].kind == Kind::FingerMove && !taken; --i)
        {
            if (shared.inputs[i].finger == input.finger)
            {
                shared.inputs[i] = input;
                taken = ETrue;
            }
        }
    }

    if (!taken)
    {
        if (shared.inputCount == kInputs)
        {
            shared.inputs[0] = reborn::player::Input();
            shared.inputs[0].kind = Kind::Lost;
            shared.inputCount = 1;
        }

        shared.inputs[shared.inputCount++] = input;
        shared.inputMost = Max(shared.inputMost, shared.inputCount);
    }

    shared.lock.Signal();
}

void GiveLost(Shared& shared)
{
    reborn::player::Input input = reborn::player::Input();

    input.kind = reborn::player::Input::Kind::Lost;
    Give(shared, input);
}

// Another program came in front of this one, or went: every finger and key is let go, the flight's thread rests or
// goes on.
void SetAway(Shared& shared, TBool away)
{
    GiveLost(shared);
    shared.lock.Wait();

    const TBool was = shared.away;

    shared.away = away;
    shared.lock.Signal();

    if (was && !away)
    {
        shared.back.Signal();
    }
}

// The menu's flight is to end and the program to go on: no ending.
const char* Leave(Shared& shared)
{
    reborn::player::Input input = reborn::player::Input();

    input.kind = reborn::player::Input::Kind::Leave;
    Give(shared, input);

    return nullptr;
}

void GiveKey(Shared& shared, reborn::player::Input::Kind kind, const TKeyEvent& key)
{
    reborn::player::Input input = reborn::player::Input();

    input.kind = kind;
    input.scan = key.iScanCode;
    input.code = key.iCode;
    input.modifiers = key.iModifiers;
    input.repeated = key.iRepeats > 0;
    Give(shared, input);
}

class Window
{
public:
    Window(Shared& shared) : shared_(shared) {}
    ~Window()
    {
        gl_.Close(); // before its window
        delete gc_;
        delete bitmap_;
        app_.Close();
    }

    TInt Open(const char*& failed)
    {
        TInt error = app_.Open(TUid::Uid(REBORN_PLAYER_UID3), KCaption, failed, ETrue);

        if (error == KErrNone)
        {
            app_.window.SetBackgroundColor(KRgbBlack);
            error = app_.screen->CreateContext(gc_);
            failed = "no graphics context";
        }

        if (error == KErrNone)
        {
            const char* reason = "";
            const TBool byChip = gl_.Open(app_.window, reason);

            if (byChip)
            {
                reason = "";
            }

            TBuf8<160> line;

            line.Format(_L8("player.shown_by=%s%s"),
                        byChip ? "OpenGL ES 2.0, version " : "the window server: ", reason);

            if (byChip)
            {
                line.Append(TPtrC8(glGetString(GL_VERSION)).Left(80));
            }

            UiLine(shared_, line);
            error = FollowScreen();
            failed = "no bitmap";
        }

        return error;
    }

    // The screen's mode followed: the window, the chip's surface or the bitmap of its size, the picture's turn.
    TInt FollowScreen()
    {
        const TPixelsAndRotation now = app_.FollowScreen();

        turn_ = TurnFor(app_, now);
        delete bitmap_;
        bitmap_ = nullptr;

        const TBool byChip = gl_.Ready() && gl_.Follow(app_.window);
        const TInt error = byChip ? KErrNone : MakeBitmap();
        TBuf8<128> line;

        line.Format(_L8("player.screen=mode %d of %d, %dx%d, rotation %d, the picture turned %d, bitmap %d"),
                    app_.screen->CurrentScreenMode(), app_.screen->NumScreenModes(), app_.size.iWidth,
                    app_.size.iHeight, static_cast<TInt>(now.iRotation), static_cast<TInt>(turn_), error);
        UiLine(shared_, line);

        return error;
    }

    // The latest picture shown, or the menu's page: `again`, the page drawn last once more (the screen turned).
    void Draw(TBool again = EFalse)
    {
        shared_.lock.Wait();

        const void* const page = again ? nullptr : shared_.page;
        TAny* const sceneOver = again ? nullptr : shared_.sceneOver;
        TAny* const flown = again ? nullptr : shared_.flown;
        TAny* const flownOver = again ? nullptr : shared_.flownOver;

        shared_.lock.Signal();

        if (sceneOver != nullptr || flownOver != nullptr)
        {
            if (gl_.Ready() && sceneOver != nullptr)
            {
                reborn::player::endScene(sceneOver);
            }

            if (gl_.Ready() && flownOver != nullptr)
            {
                TInt flown = 0;
                TInt left = 0;

                User::Heap().AllocSize(flown);
                reborn::player::endFlight(flownOver);
                User::Heap().AllocSize(left);

                TBuf8<96> line;

                line.Format(_L8("player.drawn_with=%d KB of the window's heap, %d KB after"), flown / 1024,
                            left / 1024);
                UiLine(shared_, line);
            }

            PageDone(ETrue);

            return;
        }

        if (flown != nullptr)
        {
            DrawFlight(flown);
            return;
        }

        if (page != nullptr || (again && pageShown_))
        {
            DrawPage(page);
            return;
        }

        pageShown_ = EFalse;

        if (gl_.Ready())
        {
            if (DrawByChip())
            {
                Shown();
                return;
            }

            // The chip lost the window: the window server's way from here on.
            UiLine(shared_, _L8("player.shown_by=the window server: the chip's picture failed"));
            gl_.Close();
            MakeBitmap();
        }

        if (bitmap_ != nullptr && DrawBitmap())
        {
            Shown();
        }
    }

    // A finger's event for the flight, its place on the landscape picture.
    void GiveFinger(TInt finger, const TPointerEvent& pointer)
    {
        typedef reborn::player::Input::Kind Kind;
        reborn::player::Input input = reborn::player::Input();

        switch (pointer.iType)
        {
        case TPointerEvent::EButton1Down:
            input.kind = Kind::FingerDown;
            break;
        case TPointerEvent::EButton1Up:
            input.kind = Kind::FingerUp;
            break;
        case TPointerEvent::EDrag:
            input.kind = Kind::FingerMove;
            break;
        default:
            return;
        }

        if (finger < 0 || finger >= kFingers)
        {
            return;
        }

        const TPoint at = pointer.iPosition;

        input.finger = finger;
        input.x = turn_ == reborn::player::Turn::None        ? at.iX
                  : turn_ == reborn::player::Turn::Clockwise ? at.iY
                                                             : app_.size.iHeight - 1 - at.iY;
        input.y = turn_ == reborn::player::Turn::None        ? at.iY
                  : turn_ == reborn::player::Turn::Clockwise ? app_.size.iWidth - 1 - at.iX
                                                             : at.iX;
        Give(shared_, input);
    }

    AppWindow& App()
    {
        return app_;
    }

private:
    TInt MakeBitmap()
    {
        bitmap_ = new CFbsBitmap;

        const TInt error = bitmap_ == nullptr ? KErrNoMemory : bitmap_->Create(app_.size, EColor16MU);

        if (error != KErrNone)
        {
            delete bitmap_;
            bitmap_ = nullptr;
        }

        return error;
    }

    void Shown()
    {
        // Keeps the screen lit and the phone from locking itself while the flight plays.
        if (++shown_ % 32 == 0)
        {
            User::ResetInactivityTime();
        }
    }

    // The page's shapes, its picture and its scene stay until `pageDone` is signalled: their thread waits for it.
    void PageDone(TBool drawn)
    {
        shared_.lock.Wait();
        shared_.fresh = EFalse;
        shared_.pageDrawn = drawn;
        shared_.lock.Signal();
        shared_.pageDone.Signal();
    }

    void DrawPage(const void* page)
    {
        const char* failed = "no graphics chip";
        TBool drawn = gl_.Ready();

        if (drawn && page != nullptr)
        {
            drawn =
                gl_.DrawPage(shared_.painter, page, shared_.pageShapes, shared_.pagePicture, shared_.pageScene, failed);
        }

        if (drawn)
        {
            failed = "the chip lost the window";
            drawn = gl_.ShowPage(turn_);
        }

        pageShown_ = drawn;

        if (!drawn)
        {
            TBuf8<256> line;

            line.Append(_L8("player.error=the menu's page cannot be drawn: "));
            line.Append(TPtrC8(reinterpret_cast<const TUint8*>(failed)).Left(200));
            UiLine(shared_, line);
        }

        if (page != nullptr)
        {
            PageDone(drawn);
        }
    }

    // A flight's picture in the modern look: its thread goes on once the chip has its orders, while it is shown.
    void DrawFlight(TAny* flown)
    {
        const char* failed = "no graphics chip";
        const TBool drawn = gl_.Ready() && !chipLost_ && gl_.DrawFlight(flown, turn_, failed);

        if (!drawn && failed[0] != '\0')
        {
            FlightFailed(failed);
        }

        PageDone(drawn);

        if (!drawn)
        {
            return;
        }

        const TBool shown = gl_.ShowFlight(turn_);

        pageShown_ = shown && !gl_.Straight();
        chipLost_ = !shown;

        if (chipLost_)
        {
            FlightFailed("the chip lost the window");
            return;
        }

        Shown();
    }

    void FlightFailed(const char* why)
    {
        TBuf8<256> line;

        line.Append(_L8("player.error=the flight cannot be drawn: "));
        line.Append(TPtrC8(reinterpret_cast<const TUint8*>(why)).Left(200));
        UiLine(shared_, line);
    }

    // The picture's data to the chip (under the lock: the flight thread may be copying the next), then drawn there.
    // EFalse only when the chip failed.
    TBool DrawByChip()
    {
        shared_.lock.Wait();

        const TBool any = shared_.any;
        const TBool controls = shared_.controls;

        if (any)
        {
            gl_.Take(shared_.picture, shared_.palette, reinterpret_cast<const unsigned*>(shared_.layer), shared_.drawn);
            shared_.fresh = EFalse;
        }

        shared_.lock.Signal();

        return !any || gl_.Show(turn_, controls);
    }

    // The picture into the bitmap (under the lock too), then to the window server.
    TBool DrawBitmap()
    {
        const TSize size = bitmap_->SizeInPixels();
        const TInt stride = CFbsBitmap::ScanLineLength(size.iWidth, EColor16MU) / 4;
        TBool converted = EFalse;
        TBool noControls = EFalse;

        shared_.lock.Wait();

        if (!shared_.any)
        {
            // No picture yet (a screen's change before the flight's first): nothing to show, nothing wrong.
            shared_.lock.Signal();

            return EFalse;
        }

        {
            bitmap_->BeginDataAccess();
            converted = reborn::player::showOnScreen(
                shared_.picture, shared_.palette, reinterpret_cast<unsigned*>(bitmap_->DataAddress()),
                static_cast<unsigned>(stride * size.iHeight), size.iWidth, size.iHeight, stride, turn_);

            if (converted && shared_.controls &&
                !reborn::player::showControls(reinterpret_cast<const unsigned*>(shared_.layer), shared_.used,
                                              reinterpret_cast<unsigned*>(bitmap_->DataAddress()),
                                              static_cast<unsigned>(stride * size.iHeight), size.iWidth, size.iHeight,
                                              stride, turn_))
            {
                noControls = ETrue;
            }

            bitmap_->EndDataAccess(EFalse);
        }

        shared_.fresh = EFalse;
        shared_.lock.Signal();

        if (noControls && !noControlsLogged_)
        {
            UiLine(shared_, _L8("player.error=the controls do not fit the screen"));
            noControlsLogged_ = ETrue;
        }

        if (!converted)
        {
            if (!refusedLogged_)
            {
                UiLine(shared_, _L8("player.error=the picture does not fit the screen"));
                refusedLogged_ = ETrue;
            }

            return EFalse;
        }

        app_.window.Invalidate();
        app_.window.BeginRedraw();
        gc_->Activate(app_.window);
        gc_->BitBlt(TPoint(0, 0), bitmap_);
        gc_->Deactivate();
        app_.window.EndRedraw();
        app_.ws.Flush();

        return ETrue;
    }

    Shared& shared_;
    AppWindow app_;
    reborn::player::ScreenGl gl_; // how the picture is shown; where it cannot be had, the bitmap
    CWindowGc* gc_ = nullptr;
    CFbsBitmap* bitmap_ = nullptr;
    reborn::player::Turn turn_ = reborn::player::Turn::None;
    TInt shown_ = 0;
    TBool pageShown_ = EFalse; // the menu's page, or a flight in the modern look, is on the screen
    TBool chipLost_ = EFalse;
    TBool refusedLogged_ = EFalse;
    TBool noControlsLogged_ = EFalse;
};

// Asks for the next picture: completed now when one waits, else by the flight thread when it has one.
void AskForPicture(Shared& shared, TRequestStatus& status)
{
    status = KRequestPending;
    shared.lock.Wait();

    if (shared.fresh)
    {
        TRequestStatus* own = &status;

        User::RequestComplete(own, KErrNone);
    }
    else
    {
        shared.waiting = &status;
    }

    shared.lock.Signal();
}

// A line added at the end of the log's file (after the flight thread's last write).
void AppendToLog(const TDesC8& line)
{
    RFs fs;

    if (fs.Connect() != KErrNone)
    {
        return;
    }

    RFile file;
    TInt error = file.Open(fs, KLogFile, EFileWrite);

    if (error == KErrNotFound)
    {
        fs.MkDirAll(KLogFile);
        error = file.Create(fs, KLogFile, EFileWrite);
    }

    if (error == KErrNone)
    {
        TInt end = 0;

        file.Seek(ESeekEnd, end);
        file.Write(line);
        file.Close();
    }

    fs.Close();
}

// The window's loop until the end: the window server's events, the flight's pictures, the flight thread's end. Each
// request is waited for once its signal is taken (User::WaitForRequest takes a signal even of a request completed
// before): `armed` says which are outstanding. The events before the pictures: a flight that draws all it can has the
// next one ready as soon as one is shown, and a finger would wait for ever.
const char* Loop(Shared& shared, Window& window, RThread& thread, TRequestStatus& threadStatus)
{
    AppWindow& app = window.App();
    TRequestStatus eventStatus;
    TRequestStatus pictureStatus;

    app.ws.EventReady(&eventStatus);

    TBool eventArmed = ETrue;

    AskForPicture(shared, pictureStatus);

    TBool pictureArmed = ETrue;
    TBool threadArmed = ETrue;
    TBool focused = app.Focused();
    TInt keysLogged = 0;
    const char* ending = nullptr;

    while (ending == nullptr)
    {
        User::WaitForAnyRequest();

        if (threadArmed && threadStatus != KRequestPending)
        {
            threadArmed = EFalse;
            ending = "the flight's thread ended";
        }
        else if (eventArmed && eventStatus != KRequestPending)
        {
            if (eventStatus.Int() != KErrNone)
            {
                eventArmed = EFalse;
                ending = "the window server's events failed";

                break;
            }

            TWsEvent event;

            app.ws.GetEvent(event);
            app.ws.EventReady(&eventStatus);

            TBuf8<96> line;

            shared.lock.Wait();

            const reborn::player::Hands hands = shared.hands;
            const TBool menu = shared.menu;

            shared.lock.Signal();

            const TBool shown = hands == reborn::player::Hands::None;
            const TBool back = shown || hands == reborn::player::Hands::Watch; // Backspace is no key of a pilot's

            switch (event.Type())
            {
            case EEventKey:
            {
                const TUint code = event.Key()->iCode;

                if (keysLogged < 20)
                {
                    ++keysLogged;
                    line.Format(_L8("player.key=code %u scan %d"), code, event.Key()->iScanCode);
                    UiLine(shared, line);
                }

                if (code == EKeyNo)
                {
                    ending = "a key";
                }
                else if (hands != reborn::player::Hands::Menu &&
                         (code == EKeyEscape || code == EKeyDevice1 || (code == EKeyBackspace && back)))
                {
                    ending = menu ? Leave(shared) : "a key";
                }
                else if (!shown)
                {
                    GiveKey(shared, reborn::player::Input::Kind::KeyCharacter, *event.Key());
                }

                break;
            }

            case EEventKeyDown:
            {
                // Some keys come only as a key down (the emulator's back key, as it seems): their scan codes.
                const TInt scan = event.Key()->iScanCode;

                if (keysLogged < 20)
                {
                    ++keysLogged;
                    line.Format(_L8("player.key_down=scan %d"), scan);
                    UiLine(shared, line);
                }

                if (scan == EStdKeyNo)
                {
                    ending = "a key";
                }
                else if (hands != reborn::player::Hands::Menu &&
                         (scan == EStdKeyEscape || scan == EStdKeyDevice1 || (scan == EStdKeyBackspace && back)))
                {
                    ending = menu ? Leave(shared) : "a key";
                }
                else if (!shown)
                {
                    GiveKey(shared, reborn::player::Input::Kind::KeyDown, *event.Key());
                }

                break;
            }

            case EEventKeyUp:
                if (!shown)
                {
                    GiveKey(shared, reborn::player::Input::Kind::KeyUp, *event.Key());
                }

                break;

            case EEventPointer:
                if (!shown)
                {
                    window.GiveFinger(event.Pointer()->PointerNumber(), *event.Pointer());
                    break;
                }

                // A tap in the screen's top right corner (touch phones, the emulator).
                if (event.Pointer()->iType == TPointerEvent::EButton1Up &&
                    event.Pointer()->iPosition.iX >= app.size.iWidth - kExitCorner &&
                    event.Pointer()->iPosition.iY < kExitCorner)
                {
                    UiLine(shared, _L8("player.tap=the corner"));
                    ending = "a tap in the corner";
                }

                break;

            case EEventFocusGained:
                focused = ETrue;
                UiLine(shared, _L8("player.focus=gained"));
                SetAway(shared, EFalse);
                window.Draw(ETrue); // what was there, until the next picture
                break;

            case EEventFocusLost:
                // A call, the locked keys, or the red or the menu key sent the program behind (the red key itself never
                // reaches it): it rests. One started without the focus goes on until it has had it.
                UiLine(shared, _L8("player.focus=lost"));

                if (focused)
                {
                    SetAway(shared, ETrue);
                }

                focused = EFalse;
                break;

            case EEventUser:
            {
                // The phone's list of programs, or the system short of memory, closes this one.
                const TInt what = *reinterpret_cast<const TInt*>(event.EventData());

                if (what == kSystemShutdown || what == kSystemSecureShutdown)
                {
                    ending = "closed by the system";
                }

                break;
            }

            case EEventScreenDeviceChanged:
                GiveLost(shared); // the fingers' places are the old mode's

                if (window.FollowScreen() != KErrNone)
                {
                    ending = "no bitmap for the screen";
                }
                else
                {
                    window.Draw(ETrue); // the latest picture again, in the new mode
                }

                break;

            default:
                break;
            }
        }
        else if (pictureArmed && pictureStatus != KRequestPending)
        {
            window.Draw();
            AskForPicture(shared, pictureStatus);
        }
    }

    // The flight stops; its thread is waited for (at most 5 s, then ended).
    shared.lock.Wait();
    shared.stop = ETrue;

    const TBool waiting = shared.waiting == &pictureStatus;

    shared.waiting = nullptr;
    shared.lock.Signal();
    shared.pageDone.Signal(); // the menu may be waiting for its page
    shared.back.Signal();     // or the flight to go on

    if (pictureArmed)
    {
        if (waiting)
        {
            TRequestStatus* own = &pictureStatus;

            User::RequestComplete(own, KErrCancel);
        }

        User::WaitForRequest(pictureStatus);
    }

    if (eventArmed)
    {
        app.ws.EventReadyCancel();
        User::WaitForRequest(eventStatus);
    }

    if (threadArmed)
    {
        RTimer timer;

        if (timer.CreateLocal() == KErrNone)
        {
            TRequestStatus timerStatus;

            timer.After(timerStatus, kStopWaitUs);
            User::WaitForRequest(threadStatus, timerStatus);

            if (threadStatus == KRequestPending)
            {
                thread.Kill(KErrTimedOut);
                User::WaitForRequest(threadStatus);
            }

            if (timerStatus == KRequestPending)
            {
                timer.Cancel();
                User::WaitForRequest(timerStatus);
            }

            timer.Close();
        }
        else
        {
            User::WaitForRequest(threadStatus);
        }
    }

    return ending;
}

TInt RunWindow()
{
    RDebug::Printf("reborn_player %s: start", REBORN_PLAYER_TAG);

    Shared shared;

    shared.ui = RThread().Id();

    if (shared.lock.CreateLocal() != KErrNone || shared.pageDone.CreateLocal(0) != KErrNone ||
        shared.back.CreateLocal(0) != KErrNone)
    {
        return KErrNoMemory;
    }

    TInt result = RFbsSession::Connect();
    const char* ending = "the bitmap server cannot be had";

    if (result == KErrNone)
    {
        Window window(shared);
        const char* failed = "";

        result = window.Open(failed);

        if (result != KErrNone)
        {
            ending = failed;
        }
        else
        {
            RThread thread;

            result = thread.Create(KThreadName, FlightThread, kStack, KMinHeapSize, kHeapMax, &shared, EOwnerThread);

            if (result != KErrNone)
            {
                ending = "the flight's thread cannot be made";
            }
            else
            {
                TRequestStatus threadStatus;

                thread.Logon(threadStatus);

                // Before the flight's thread, which may take all the rest: each picture shown, each finger's move
                // passed on as it comes.
                RThread().SetPriority(EPriorityMore);
                thread.Resume();
                ending = Loop(shared, window, thread, threadStatus);

                TBuf8<KMaxExitCategoryName + 64> line;
                TBuf8<KMaxExitCategoryName> category;

                category.Copy(thread.ExitCategory());
                line.Format(_L8("player.thread=exit type %d, reason %d, '%S'\n"), static_cast<TInt>(thread.ExitType()),
                            thread.ExitReason(), &category);
                AppendToLog(line);
                result = thread.ExitType() == EExitKill ? thread.ExitReason() : KErrGeneral;
                thread.Close();
            }
        }

        RFbsSession::Disconnect();
    }

    TBuf8<160> line;

    line.Format(_L8("player.exit=%s\nplayer.end=ok\n"), ending);
    AppendToLog(line);
    RDebug::Printf("reborn_player %s: %s, %d", REBORN_PLAYER_TAG, ending, result);
    shared.pageDone.Close();
    shared.back.Close();
    shared.lock.Close();

    return result;
}

// The window server's own code uses the cleanup stack, so the thread needs one and a trap around the run (without
// them: panic E32USER-CBase 69).
TInt WindowMain(TAny*)
{
    CTrapCleanup* cleanup = CTrapCleanup::New();

    if (cleanup == nullptr)
    {
        return KErrNoMemory;
    }

#if defined(REBORN_ENTRY_MAIN)
    // What TRAP does without its catch, which compiler B's headers have not: a leave ends the thread.
    TTrapHandler* const mark = User::MarkCleanupStack();
    const TInt result = RunWindow();

    User::UnMarkCleanupStack(mark);
#else
    TInt result = KErrNone;

    TRAPD(leave, result = RunWindow());
    result = leave != KErrNone ? leave : result;
#endif

    delete cleanup;
    return result;
}

TInt Main()
{
    // The E6's display has 480 rows, every other phone's 360; which side it calls its width is no matter.
    TInt across = 0;
    TInt down = 0;

    if (HAL::Get(HAL::EDisplayXPixels, across) == KErrNone && HAL::Get(HAL::EDisplayYPixels, down) == KErrNone &&
        Max(across, down) == reborn::player::kScreenWidth && Min(across, down) == 480)
    {
        reborn::player::setScreenHeight(480);
    }

    RThread thread;
    TInt result =
        thread.Create(KWindowThreadName, WindowMain, kWindowStack, KMinHeapSize, kHeapMax, nullptr, EOwnerThread);

    if (result != KErrNone)
    {
        return result;
    }

    TRequestStatus status;

    thread.Logon(status);
    thread.Resume();
    User::WaitForRequest(status);
    result = thread.ExitReason();

    if (thread.ExitType() != EExitKill)
    {
        TBuf8<KMaxExitCategoryName + 64> line;
        TBuf8<KMaxExitCategoryName> category;

        category.Copy(thread.ExitCategory());
        line.Format(_L8("player.window_thread=exit type %d, reason %d, '%S'\n"), static_cast<TInt>(thread.ExitType()),
                    result, &category);
        AppendToLog(line);
        result = KErrGeneral;
    }

    thread.Close();

    return result;
}
} // namespace

// Compiler B's `new` and `delete` (Heap.cpp).
extern "C" void* reborn_player_allocate(unsigned size)
{
    return User::Alloc(static_cast<TInt>(size));
}

extern "C" void reborn_player_free(void* block)
{
    User::Free(block);
}

#if defined(REBORN_ENTRY_MAIN)
int main()
{
    return Main();
}
#else
GLDEF_C TInt E32Main()
{
    return Main();
}
#endif
