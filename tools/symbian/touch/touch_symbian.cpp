// The fingers and the keys of a phone, by hand (.claude/docs/player.md "The fingers' test"): a full-screen
// window that draws a disc under each finger, in a colour of its own, and a bar at the top for each finger down at
// once; every finger put down and let go, every tenth move and every key goes into the log
//   E:\Data\Su27FlankerReborn\User\reborn-touch-<tag>.txt
// written every second and at the end. It answers whether the window server tells two fingers apart
// (RWindowBase::EnableAdvancedPointers, TAdvancedPointerEvent) and what the keyboard's keys send. The red key or the
// menu key ends it, or three minutes. No leaves.
#include "AppWindow.h"

#include <e32base.h>
#include <e32debug.h>
#include <e32keys.h>
#include <e32std.h>
#include <f32file.h>
#include <hal.h>
#include <w32std.h>

#ifndef REBORN_TOUCH_TAG
#define REBORN_TOUCH_TAG "unknown"
#endif

#ifndef REBORN_TOUCH_UID3
#define REBORN_TOUCH_UID3 0
#endif

namespace
{
using reborn::symbian_window::AppWindow;

_LIT(KLogFile, "E:\\Data\\Su27FlankerReborn\\User\\reborn-touch-" REBORN_TOUCH_TAG ".txt");
_LIT(KCaption, "Reborn touch " REBORN_TOUCH_TAG);
const TInt kFingers = 8;
const TInt kLogSize = 64 * 1024;
const TInt kTickUs = 1000000;
const TInt kMostSeconds = 180;
const TInt kDisc = 90;
const TInt kMoveEvery = 10;

const TUint32 kColours[kFingers] = {0xFF4040, 0x40C0FF, 0x50E060, 0xFFD040, 0xD070FF, 0xFF9040, 0x40FFE0, 0xFFFFFF};

struct Finger
{
    TBool down = EFalse;
    TPoint at;
    TInt moves = 0;
};

class Test
{
public:
    ~Test()
    {
        delete gc_;
        app_.Close();
        log_.Close();
        fs_.Close();
    }

    TInt Run();

private:
    void Line(const TDesC8& line);
    void WriteLog();
    void Pointer(const TAdvancedPointerEvent& pointer);
    void Key(const char* what, const TKeyEvent& key, TInt repeats);
    void Draw();

    TUint32 Ms() const
    {
        return (User::NTickCount() - start_) * static_cast<TUint32>(tickUs_) / 1000;
    }

    AppWindow app_;
    CWindowGc* gc_ = nullptr;
    RFs fs_;
    RBuf8 log_;
    Finger fingers_[kFingers];
    TInt most_ = 0;
    TInt pointers_ = 0;
    TInt advanced_ = 0;
    TInt keys_ = 0;
    TUint32 start_ = 0;
    TInt tickUs_ = 1000;
};

void Test::Line(const TDesC8& line)
{
    RDebug::Printf("reborn_touch: %S", &line);

    if (log_.Length() + line.Length() + 1 <= log_.MaxLength())
    {
        log_.Append(line);
        log_.Append('\n');
    }
}

void Test::WriteLog()
{
    fs_.MkDirAll(KLogFile);

    RFile file;

    if (file.Replace(fs_, KLogFile, EFileWrite) == KErrNone)
    {
        file.Write(log_);
        file.Flush();
        file.Close();
    }
}

void Test::Pointer(const TAdvancedPointerEvent& pointer)
{
    ++pointers_;

    if (pointer.IsAdvancedPointerEvent())
    {
        ++advanced_;
    }

    const TInt number = pointer.PointerNumber();

    if (number < 0 || number >= kFingers)
    {
        return;
    }

    Finger& finger = fingers_[number];

    finger.at = pointer.iPosition;

    const char* what = nullptr;

    switch (pointer.iType)
    {
    case TPointerEvent::EButton1Down:
        what = "down";
        finger.down = ETrue;
        finger.moves = 0;
        break;

    case TPointerEvent::EButton1Up:
        what = "up";
        finger.down = EFalse;
        break;

    case TPointerEvent::EDrag:
        if (finger.moves++ % kMoveEvery == 0)
        {
            what = "move";
        }

        break;

    default:
        what = "other";
        break;
    }

    TInt count = 0;

    for (TInt i = 0; i < kFingers; ++i)
    {
        count += fingers_[i].down ? 1 : 0;
    }

    most_ = count > most_ ? count : most_;

    if (what != nullptr)
    {
        TBuf8<128> line;

        line.Format(_L8("touch.finger=%d %s at %d,%d, %d ms, type %d, moves %d, down at once %d"), number, what,
                    finger.at.iX, finger.at.iY, Ms(), static_cast<TInt>(pointer.iType), finger.moves, count);
        Line(line);
    }
}

void Test::Key(const char* what, const TKeyEvent& key, TInt repeats)
{
    ++keys_;

    TBuf8<128> line;

    line.Format(_L8("touch.key=%s, scan %d, code %u, modifiers 0x%x, repeats %d, %d ms"), what, key.iScanCode,
                key.iCode, key.iModifiers, repeats, Ms());
    Line(line);
}

void Test::Draw()
{
    app_.window.Invalidate();
    app_.window.BeginRedraw();
    gc_->Activate(app_.window);
    gc_->SetPenStyle(CGraphicsContext::ENullPen);
    gc_->SetBrushStyle(CGraphicsContext::ESolidBrush);
    gc_->SetBrushColor(KRgbBlack);
    gc_->DrawRect(TRect(app_.size));

    TInt bar = 0;

    for (TInt i = 0; i < kFingers; ++i)
    {
        if (!fingers_[i].down)
        {
            continue;
        }

        const TUint32 c = kColours[i];

        gc_->SetBrushColor(TRgb((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF));

        const TPoint half(kDisc / 2, kDisc / 2);

        gc_->DrawEllipse(TRect(fingers_[i].at - half, fingers_[i].at + half));
        gc_->DrawRect(TRect(TPoint(10 + bar * 44, 6), TSize(36, 14)));
        ++bar;
    }

    gc_->Deactivate();
    app_.window.EndRedraw();
    app_.ws.Flush();
}

TInt Test::Run()
{
    TInt error = fs_.Connect();

    if (error == KErrNone)
    {
        error = log_.Create(kLogSize);
    }

    if (error != KErrNone)
    {
        return error;
    }

    HAL::Get(HAL::ENanoTickPeriod, tickUs_);
    start_ = User::NTickCount();

    const char* failed = "no graphics context";

    error = app_.Open(TUid::Uid(REBORN_TOUCH_UID3), KCaption, EFalse, failed, ETrue);

    if (error == KErrNone)
    {
        error = app_.screen->CreateContext(gc_);
    }

    TBuf8<128> line;

    if (error != KErrNone)
    {
        line.Format(_L8("touch.error=%s, %d"), failed, error);
        Line(line);
        WriteLog();

        return error;
    }

    TInt has = -1;
    TInt most = -1;
    TInt has3d = -1;

    HAL::Get(HAL::EPointerNumberOfPointers, has);
    HAL::Get(HAL::EPointerMaxPointers, most);
    HAL::Get(HAL::EPointer3D, has3d);
    line.Format(_L8("touch.device=%d fingers at once, at most %d, 3D %d; the screen %dx%d"), has, most, has3d,
                app_.size.iWidth, app_.size.iHeight);
    Line(line);
    Line(_L8("touch.ready=yes"));
    WriteLog();
    Draw();

    RTimer timer;

    error = timer.CreateLocal();

    if (error != KErrNone)
    {
        return error;
    }

    TRequestStatus eventStatus;
    TRequestStatus timerStatus;

    app_.ws.EventReady(&eventStatus);
    timer.After(timerStatus, kTickUs);

    TBool focused = app_.Focused();
    const char* ending = nullptr;
    TInt written = log_.Length();

    for (TInt seconds = 0; ending == nullptr;)
    {
        User::WaitForAnyRequest();

        if (timerStatus != KRequestPending)
        {
            User::ResetInactivityTime();

            if (log_.Length() != written)
            {
                WriteLog();
                written = log_.Length();
            }

            if (++seconds >= kMostSeconds)
            {
                ending = "three minutes";
            }

            timer.After(timerStatus, kTickUs);
        }
        else if (eventStatus != KRequestPending)
        {
            TWsEvent event;

            app_.ws.GetEvent(event);
            app_.ws.EventReady(&eventStatus);

            switch (event.Type())
            {
            case EEventPointer:
                Pointer(*event.Pointer());
                Draw();
                break;

            case EEventKeyDown:
                Key("down", *event.Key(), 0);
                break;

            case EEventKeyUp:
                Key("up", *event.Key(), 0);
                break;

            case EEventKey:
                Key("key", *event.Key(), event.Key()->iRepeats);
                break;

            case EEventFocusGained:
                focused = ETrue;
                break;

            case EEventFocusLost:
                if (focused)
                {
                    ending = "sent to the background";
                }

                break;

            case EEventScreenDeviceChanged:
                app_.FollowScreen();
                line.Format(_L8("touch.screen=%dx%d"), app_.size.iWidth, app_.size.iHeight);
                Line(line);
                Draw();
                break;

            default:
                break;
            }
        }
    }

    app_.ws.EventReadyCancel();
    User::WaitForRequest(eventStatus);
    timer.Cancel();
    User::WaitForRequest(timerStatus);
    timer.Close();
    line.Format(_L8("touch.most_at_once=%d; %d pointer events, %d of them advanced; %d key events"), most_, pointers_,
                advanced_, keys_);
    Line(line);
    line.Format(_L8("touch.exit=%s"), ending);
    Line(line);
    Line(_L8("touch.end=ok"));
    WriteLog();

    return KErrNone;
}
} // namespace

int main()
{
    Test test;

    return test.Run();
}
