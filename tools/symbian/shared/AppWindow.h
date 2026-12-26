// A full-screen window straight from the window server (no Avkon, no application framework), shared by the window
// test (tools/symbian/gles/) and the player (tools/symbian/player/): the session, the screen device, the window group
// (named as applications are, for the task list, where the caller asks and only with compiler A, whose start-up
// survives the name's leave),
// the window over the whole screen in the current screen mode, and the screen's turns followed (architecture.md "A
// window with EGL and OpenGL ES 2.0"). The SDK's headers: only the programs' Symbian parts include this. No leaves
// of its own.
#pragma once

#include <e32base.h>
#include <e32std.h>
#include <w32std.h>

namespace reborn::symbian_window
{

class AppWindow
{
public:
    AppWindow() = default;
    AppWindow(const AppWindow&) = delete;
    AppWindow& operator=(const AppWindow&) = delete;

    // Everything made, the window activated over the whole screen: KErrNone, else the system's error with what
    // failed in `failed` (a short text). With `nameForTaskList` the group gets the application's UID and caption
    // under a TRAP of its own (nameError: its result); else only `caption` as the group's name. The group asks for
    // the screen's change events, the window for its visibility's. With `everyFinger` its pointer events tell the
    // fingers apart (TAdvancedPointerEvent::PointerNumber); without it only the first finger comes.
    TInt Open(TUid uid, const TDesC& caption, TBool nameForTaskList, const char*& failed, TBool everyFinger = EFalse);
    // The screen turned (EEventScreenDeviceChanged: the E7's keyboard slid out, the 808 on its side): the window
    // server hides a group whose screen mode is not the current one and takes its focus, so the application follows
    // the mode and the window takes the mode's size. Returns the mode's size and rotation.
    TPixelsAndRotation FollowScreen();
    // Whether the group has the focus now (a locked phone, a start behind another application: not).
    TBool Focused();
    void Close();

    RWsSession ws;
    CWsScreenDevice* screen = nullptr;
    // Made for the session once it is connected (a window's handle takes the session's buffer when constructed).
    RWindowGroup group;
    RWindow window;
    TSize size;
    TInt nameError = KErrNotSupported;

private:
    TBool connected_ = EFalse;
    TBool groupMade_ = EFalse;
    TBool windowMade_ = EFalse;
};

} // namespace reborn::symbian_window
