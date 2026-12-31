// The portable unit tests on Symbian (.claude/docs/build.md "Symbian"): runs every case of tests/unit/Test.h with
// the small runner and writes the report to C:\Data\reborn-unit-<REBORN_UNIT_TAG>.txt and E:\Data (the mass memory,
// readable over USB); every line also goes to RDebug. "-quiet": no note at the end; "-list": the cases'
// names only, none run. The cases run in a thread with 256 KB of stack and a heap of up to 64 MB; a panic there is
// written as the report (unit.panic=<category> <reason>). Ends with the number of failed checks (0: all passed). No
// leaves: the same file builds with compiler A (E32Main) and B (main()).
#include "unit/TestRunner.h"

#include <e32base.h>
#include <e32debug.h>
#include <e32std.h>
#include <f32file.h>

#ifndef REBORN_UNIT_TAG
#define REBORN_UNIT_TAG "unknown"
#endif

namespace
{
_LIT(KResultFile, "C:\\Data\\reborn-unit-" REBORN_UNIT_TAG ".txt");
_LIT(KMassMemoryFile, "E:\\Data\\reborn-unit-" REBORN_UNIT_TAG ".txt");

const TInt kReportSize = 128 * 1024;

// The report: one line per call; a line that does not fit is dropped and counted, never a panic.
class Report
{
public:
    TBool Create()
    {
        return iText.Create(kReportSize) == KErrNone;
    }

    void Close()
    {
        iText.Close();
    }

    const TDesC8& Text() const
    {
        return iText;
    }

    TInt Dropped() const
    {
        return iDropped;
    }

    void Line(const char* text)
    {
        const TPtrC8 line(reinterpret_cast<const TUint8*>(text));

        if (line.Length() + 1 > iText.MaxLength() - iText.Length())
        {
            ++iDropped;
            return;
        }

        iText.Append(line);
        iText.Append('\n');
    }

private:
    RBuf8 iText;
    TInt iDropped = 0;
};

void ReportLine(const char* line, void* context)
{
    static_cast<Report*>(context)->Line(line);

    // Every line also to RDebug: a run that stops halfway still shows the last case it finished.
    RDebug::Printf("reborn_unit %s: %s", REBORN_UNIT_TAG, line);
}

// Whether the command line has the option ("-quiet", "-list").
TBool HasOption(const TDesC& option)
{
    TBuf<64> line;

    if (User::CommandLineLength() > line.MaxLength())
    {
        return EFalse;
    }

    User::CommandLine(line);

    return line.Find(option) != KErrNotFound;
}

TInt WriteFile(const TDesC8& text, const TDesC& path)
{
    RFs fs;
    TInt error = fs.Connect();

    if (error != KErrNone)
    {
        return error;
    }

    error = fs.MkDirAll(path);

    if (error == KErrNone || error == KErrAlreadyExists)
    {
        RFile file;

        error = file.Replace(fs, path, EFileWrite);

        if (error == KErrNone)
        {
            error = file.Write(text);

            if (error == KErrNone)
            {
                error = file.Flush();
            }

            file.Close();
        }
    }

    fs.Close();

    return error;
}

void ShowNote(const reborn::test::Summary& summary, TInt written)
{
    RNotifier notifier;

    if (notifier.Connect() != KErrNone)
    {
        return;
    }

    TBuf<96> line;

    line.Format(_L("%d cases, %d failed checks; report %d"), summary.cases, summary.failures, written);

    TInt button = 0;
    TRequestStatus status;

    notifier.Notify(_L("Reborn unit tests " REBORN_UNIT_TAG), line, _L("OK"), KNullDesC, button, status);
    User::WaitForRequest(status);
    notifier.Close();
}

TInt Run()
{
    Report report;

    if (!report.Create())
    {
        return KErrNoMemory;
    }

    report.Line("unit.tag=" REBORN_UNIT_TAG);
    RDebug::Printf("reborn_unit %s: start", REBORN_UNIT_TAG);

    const reborn::test::Summary summary = HasOption(_L("-list")) ? reborn::test::listAll(&ReportLine, &report)
                                                                 : reborn::test::runAll(&ReportLine, &report);

    TBuf8<48> dropped;

    dropped.Format(_L8("unit.lines_dropped=%d"), report.Dropped());
    dropped.ZeroTerminate();
    report.Line(reinterpret_cast<const char*>(dropped.Ptr()));
    report.Line("unit.end=ok");

    const TInt written = WriteFile(report.Text(), KResultFile);
    const TInt massMemory = WriteFile(report.Text(), KMassMemoryFile);

    RDebug::Printf("reborn_unit %s: %d cases, %d checks, %d failed; write C: %d, E: %d", REBORN_UNIT_TAG, summary.cases,
                   summary.checks, summary.failures, written, massMemory);

    if (!HasOption(_L("-quiet")))
    {
        ShowNote(summary, written);
    }

    report.Close();

    return summary.failures;
}

// The cases run in a thread of their own: the stack and the heap of the budgets (architecture.md "The budgets"), more
// than a program's main thread has (the cases keep their worlds to the end).
_LIT(KThreadName, "reborn-unit");
const TInt kStack = 256 * 1024;
const TInt kHeapMax = 64 * 1024 * 1024;

TInt RunThread(TAny*)
{
    return Run();
}

// A panic of the cases' thread: said in the report's place (the report itself is lost with the thread's heap).
void ReportPanic(const TDesC8& category, TInt reason)
{
    TBuf8<KMaxExitCategoryName + 64> text;

    text.Format(_L8("unit.tag=%s\nunit.panic=%S %d\n"), REBORN_UNIT_TAG, &category, reason);
    WriteFile(text, KResultFile);
    WriteFile(text, KMassMemoryFile);
}

TInt Main()
{
    RDebug::Printf("reborn_unit %s: main", REBORN_UNIT_TAG);

    RThread thread;
    const TInt created = thread.Create(KThreadName, RunThread, kStack, KMinHeapSize, kHeapMax, nullptr, EOwnerThread);

    if (created != KErrNone)
    {
        RDebug::Printf("reborn_unit %s: the thread cannot be made: %d", REBORN_UNIT_TAG, created);
        return created;
    }

    TRequestStatus status;

    thread.Logon(status);
    thread.Resume();
    User::WaitForRequest(status);

    const TExitType type = thread.ExitType();
    const TInt reason = thread.ExitReason();
    TBuf8<KMaxExitCategoryName + 1> category;

    category.Copy(thread.ExitCategory());
    thread.Close();

    if (type != EExitKill)
    {
        category.ZeroTerminate();
        RDebug::Printf("reborn_unit %s: the thread ended with %d, '%s' %d", REBORN_UNIT_TAG, type, category.Ptr(),
                       reason);
        ReportPanic(category, reason);

        return KErrGeneral;
    }

    return reason;
}
} // namespace

#if defined(REBORN_ENTRY_MAIN)
// Compiler B's `new` and `delete` (tools/symbian/player/Heap.cpp).
extern "C" void* reborn_player_allocate(unsigned size)
{
    return User::Alloc(static_cast<TInt>(size));
}

extern "C" void reborn_player_free(void* block)
{
    User::Free(block);
}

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
