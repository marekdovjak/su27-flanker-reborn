// The M0 hello world for Symbian Belle. It computes a known number, writes it into C:\data\reborn-hello.txt, sends it
// to the debug output and shows it in a note. Known-good path: .claude/docs/architecture.md "Building for Symbian".

#include <e32base.h>
#include <e32debug.h>
#include <f32file.h>

namespace
{
_LIT(KResultFile, "C:\\data\\reborn-hello.txt");

// 1^2 + 2^2 + ... + n^2; for n = 1000 it is 333,833,500. A loop to step through in the debugger.
TInt64 SumOfSquares(TInt aCount)
{
    TInt64 sum = 0;

    for (TInt i = 1; i <= aCount; ++i)
    {
        const TInt64 square = TInt64(i) * i;

        sum += square;
    }

    return sum;
}

void WriteResultL(TInt64 aSum)
{
    RFs fs;

    User::LeaveIfError(fs.Connect());
    CleanupClosePushL(fs);

    const TInt dirError = fs.MkDirAll(KResultFile);

    if (dirError != KErrNone && dirError != KErrAlreadyExists)
    {
        User::Leave(dirError);
    }

    RFile file;

    User::LeaveIfError(file.Replace(fs, KResultFile, EFileWrite));
    CleanupClosePushL(file);

    TBuf8<128> text;

    text.Format(_L8("reborn_hello ok\r\nsum of squares 1..1000 = %Ld\r\n"), aSum);
    User::LeaveIfError(file.Write(text));
    User::LeaveIfError(file.Flush());
    CleanupStack::PopAndDestroy(2, &fs);
}

void ShowNote(TInt64 aSum)
{
    RNotifier notifier;

    if (notifier.Connect() != KErrNone)
    {
        return;
    }

    TBuf<64> line2;

    line2.Format(_L("sum = %Ld"), aSum);

    TInt button = 0;
    TRequestStatus status;

    notifier.Notify(_L("Reborn hello"), line2, _L("OK"), KNullDesC, button, status);
    User::WaitForRequest(status);
    notifier.Close();
}

void RunL()
{
    const TInt64 sum = SumOfSquares(1000);

    RDebug::Printf("reborn_hello: sum of squares 1..1000 = %Ld", sum);
    WriteResultL(sum);
    ShowNote(sum);
}
} // namespace

GLDEF_C TInt E32Main()
{
    __UHEAP_MARK;

    CTrapCleanup* cleanup = CTrapCleanup::New();
    TInt error = KErrNoMemory;

    if (cleanup)
    {
        TRAP(error, RunL());
        delete cleanup;
    }

    if (error != KErrNone)
    {
        RDebug::Printf("reborn_hello: failed with %d", error);
    }

    __UHEAP_MARKEND;

    return error;
}
