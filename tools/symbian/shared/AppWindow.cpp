// A full-screen window from the window server (AppWindow.h).
#include "AppWindow.h"

namespace reborn::symbian_window
{

namespace
{
// Names the window group as applications do (its application's UID and caption), so the phone's list of programs has it
// and starting it again from the menu brings this one to the front instead of a second copy. The name as
// CApaWindowGroupName writes it, a 0 between its parts: the status (two hexadecimal digits: nothing set), the UID
// (eight), the caption, no document. By itself and not by that class, whose calls leave: compiler B's plain start-up
// does not survive a leave.
TInt NameForTaskList(RWindowGroup& group, TUid uid, const TDesC& caption)
{
    TBuf<96> name;

    name.Format(_L("%02x"), 0);
    name.Append(TChar(0));
    name.AppendFormat(_L("%08x"), uid.iUid);
    name.Append(TChar(0));
    name.Append(caption.Left(name.MaxLength() - name.Length() - 1));
    name.Append(TChar(0));

    return group.SetName(name);
}
} // namespace

TInt AppWindow::Open(TUid uid, const TDesC& caption, const char*& failed, TBool everyFinger)
{
    TInt error = ws.Connect();

    if (error != KErrNone)
    {
        failed = "no window server";
        return error;
    }

    connected_ = ETrue;
    group = RWindowGroup(ws);
    window = RWindow(ws);
    screen = new CWsScreenDevice(ws);

    if (screen == nullptr)
    {
        failed = "no screen device";
        return KErrNoMemory;
    }

    if ((error = screen->Construct()) != KErrNone)
    {
        failed = "no screen device";
        return error;
    }

    if ((error = group.Construct(reinterpret_cast<TUint32>(&group), ETrue)) != KErrNone)
    {
        failed = "no window group";
        return error;
    }

    groupMade_ = ETrue;

    nameError = NameForTaskList(group, uid, caption); // without memory for it the program goes on unnamed

    group.SetOrdinalPosition(0);
    group.EnableScreenChangeEvents();
    screen->SetAppScreenMode(screen->CurrentScreenMode());
    size = screen->SizeInPixels();

    if ((error = window.Construct(group, reinterpret_cast<TUint32>(&window))) != KErrNone)
    {
        failed = "no window";
        return error;
    }

    windowMade_ = ETrue;
    window.SetExtent(TPoint(0, 0), size);
    window.PointerFilter(EPointerFilterDrag, 0);
    window.EnableVisibilityChangeEvents();

    if (everyFinger)
    {
        window.EnableAdvancedPointers(); // before the window is activated, as the window server asks
    }

    window.Activate();
    ws.Flush();

    return KErrNone;
}

TPixelsAndRotation AppWindow::FollowScreen()
{
    const TInt mode = screen->CurrentScreenMode();

    screen->SetAppScreenMode(mode);

    TPixelsAndRotation sizeAndRotation;

    screen->GetScreenModeSizeAndRotation(mode, sizeAndRotation);
    size = sizeAndRotation.iPixelSize;
    window.SetExtent(TPoint(0, 0), size);
    ws.Flush();

    return sizeAndRotation;
}

TBool AppWindow::Focused()
{
    return ws.GetFocusWindowGroup() == group.Identifier();
}

void AppWindow::Close()
{
    if (windowMade_)
    {
        window.Close();
        windowMade_ = EFalse;
    }

    if (groupMade_)
    {
        group.Close();
        groupMade_ = EFalse;
    }

    delete screen;
    screen = nullptr;

    if (connected_)
    {
        ws.Close();
        connected_ = EFalse;
    }
}

} // namespace reborn::symbian_window
