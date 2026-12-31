// A full-screen window from the window server (AppWindow.h).
#include "AppWindow.h"

// Compiler B (REBORN_ENTRY_MAIN: symbian-platform's main() start-up) has no TTrap to link, and its plain start-up does
// not survive a leave from system code (it ended the window test without a report on the 808): no task list name.
#if !defined(REBORN_ENTRY_MAIN)
#include <apgwgnam.h>
#endif

namespace reborn::symbian_window
{

#if !defined(REBORN_ENTRY_MAIN)
namespace
{
// Names the window group as applications do (its application's UID and caption), so the task switcher lists it and
// starting it again from the menu brings this one to the front instead of a second copy. Leaves on no memory.
void NameForTaskList(RWsSession& ws, RWindowGroup& group, TUid uid, const TDesC& caption)
{
    CApaWindowGroupName* name = CApaWindowGroupName::NewLC(ws);

    name->SetAppUid(uid);
    name->SetCaptionL(caption);
    name->SetHidden(EFalse);
    name->SetSystem(EFalse);
    name->SetWindowGroupName(group);
    CleanupStack::PopAndDestroy(name);
}
} // namespace
#endif

TInt AppWindow::Open(TUid uid, const TDesC& caption, TBool nameForTaskList, const char*& failed, TBool everyFinger)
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

#if !defined(REBORN_ENTRY_MAIN)
    if (nameForTaskList)
    {
        // Without memory for the name the program goes on unnamed.
        TRAP(nameError, NameForTaskList(ws, group, uid, caption));
    }
    else
#else
    (void)uid;
    (void)nameForTaskList;
#endif

    {
        group.SetName(caption);
    }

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
