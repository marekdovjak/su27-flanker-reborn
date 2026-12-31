// The headless simulation on Symbian (.claude/docs/sim.md "A flight run headless", build.md "Building for Symbian"):
// flights run by sim's runner in a thread of its own (256 KB of stack, a heap up to 64 MB: architecture.md "The
// budgets"). The program's folders on the memory card (architecture.md "Data"): the game's files in
// E:\Data\Su27FlankerReborn\Game\ (the default --game), the user's folder User\ (made; nothing in it yet), the
// development's Test\ (where a relative --trace, --controls-from, --clock-from or @ file is, and the log).
//   reborn_headless_<tag>.exe <a flight's command line>      one flight
//   reborn_headless_<tag>.exe @<file>                        each line of the file a flight ('#' starts a comment)
//   reborn_headless_<tag>.exe                                @flights.txt
// The log: Test\reborn-headless-<tag>.txt (and RDebug), rewritten after each flight: the runner's lines, the heap's
// size after each flight, then headless.flights=, headless.failures=, headless.end=ok. Ends with the number of flights
// that failed. No leaves: the same file builds with compiler A (E32Main) and B (main()).
#include "HeadlessRun.h"
#include "SymbianIo.h"

#include <e32base.h>
#include <e32debug.h>
#include <e32std.h>
#include <f32file.h>

#ifndef REBORN_HEADLESS_TAG
#define REBORN_HEADLESS_TAG "unknown"
#endif

namespace
{
using namespace reborn::symbian_io;

// The program's folders (the same on every phone and in EKA2L1); no spaces, so CODA's command lines take them. (_LIT
// pastes L to its first token, so each starts with the whole literal.)
const char kGameFolder[] = "E:\\Data\\Su27FlankerReborn\\Game\\";
const char kTestFolder[] = "E:\\Data\\Su27FlankerReborn\\Test\\";
_LIT(KUserFolder, "E:\\Data\\Su27FlankerReborn\\User\\");
_LIT(KTestFolder, "E:\\Data\\Su27FlankerReborn\\Test\\");
_LIT(KLogFile, "E:\\Data\\Su27FlankerReborn\\Test\\reborn-headless-" REBORN_HEADLESS_TAG ".txt");
_LIT8(KDefaultList, "@flights.txt");
_LIT(KThreadName, "reborn-headless");
const TInt kStack = 256 * 1024;
const TInt kHeapMax = 64 * 1024 * 1024;
const TInt kLogSize = 64 * 1024;
const TInt kTraceBuffer = 64 * 1024;
const TInt kMaxLine = 1024;

TInt RunFlights(IoState& run)
{
    reborn::bridge::Io io = MakeIo(run, kGameFolder, kTestFolder);

    run.fs.MkDirAll(KUserFolder);
    run.fs.MkDirAll(KTestFolder);

    RBuf8 commandLine;

    CommandLine8(commandLine);
    commandLine.TrimAll();

    if (commandLine.Length() == 0)
    {
        commandLine.Close();
        commandLine.Create(KDefaultList);
    }

    // The flights: the command line, or the lines of the file after '@' (a relative one in the test folder).
    RBuf8 list;

    if (commandLine.Length() > 1 && commandLine[0] == '@')
    {
        TFileName name;
        TFileName given;

        given.Copy(commandLine.Mid(1).Left(given.MaxLength()));

        if (given.Length() < 2 || given[1] != ':')
        {
            name.Copy(KTestFolder);
        }

        if (name.Length() + given.Length() <= name.MaxLength())
        {
            name.Append(given);
        }

        RFile file;
        TInt size = 0;

        if (file.Open(run.fs, name, EFileRead | EFileShareReadersOnly) != KErrNone || file.Size(size) != KErrNone ||
            list.Create(size) != KErrNone || file.Read(list, size) != KErrNone)
        {
            TBuf8<300> line;

            line.Append(_L8("headless.error=the list cannot be read: "));
            line.Append(commandLine.Mid(1).Left(250));
            LogLine(run, line);
            WriteLog(run, KLogFile);
            file.Close();
            list.Close();
            commandLine.Close();

            return 1;
        }

        file.Close();
    }
    else
    {
        list.Create(commandLine);
    }

    commandLine.Close();

    TInt flights = 0;
    TInt failures = 0;
    TPtrC8 rest(list);

    while (rest.Length() > 0)
    {
        TInt end = rest.Locate('\n');

        if (end < 0)
        {
            end = rest.Length();
        }

        TPtrC8 line(rest.Left(end));

        rest.Set(end < rest.Length() ? rest.Mid(end + 1) : TPtrC8());

        const TInt comment = line.Locate('#');

        if (comment >= 0)
        {
            line.Set(line.Left(comment));
        }

        while (line.Length() > 0 &&
               (line[line.Length() - 1] == '\r' || line[line.Length() - 1] == ' ' || line[line.Length() - 1] == '\t'))
        {
            line.Set(line.Left(line.Length() - 1));
        }

        while (line.Length() > 0 && (line[0] == ' ' || line[0] == '\t'))
        {
            line.Set(line.Mid(1));
        }

        if (line.Length() == 0)
        {
            continue;
        }

        if (line.Length() > kMaxLine)
        {
            LogLine(run, _L8("headless.error=a flight's line is too long"));
            ++failures;

            continue;
        }

        ++flights;

        TBuf8<kMaxLine + 32> head;

        head.Append(_L8("headless.flight="));
        head.Append(line);
        LogLine(run, head);

        const int result = reborn::headless::runFlightLine(io, reinterpret_cast<const char*>(line.Ptr()),
                                                           static_cast<unsigned>(line.Length()));
        const TInt heap = User::Heap().Size();
        TBuf8<96> after;

        after.Format(_L8("headless.result=%d, the heap %d KB"), result, heap / 1024);
        LogLine(run, after);
        EndFlight(run);

        if (result != 0)
        {
            ++failures;
        }

        WriteLog(run, KLogFile);
    }

    list.Close();

    TBuf8<64> line;

    line.Format(_L8("headless.flights=%d"), flights);
    LogLine(run, line);
    line.Format(_L8("headless.failures=%d"), failures);
    LogLine(run, line);
    line.Format(_L8("headless.lines_dropped=%d"), run.dropped);
    LogLine(run, line);
    LogLine(run, _L8("headless.end=ok"));
    WriteLog(run, KLogFile);

    return failures;
}

// The thread's function: the run on its stack, its buffers and blocks in its heap.
TInt FlightsThread(TAny*)
{
    IoState run;
    TInt result = KErrNoMemory;

    if (OpenIo(run, "reborn_headless " REBORN_HEADLESS_TAG, kLogSize, kTraceBuffer) == KErrNone)
    {
        result = RunFlights(run);
    }

    CloseIo(run);

    return result;
}

TInt Main()
{
    RDebug::Printf("reborn_headless %s: start", REBORN_HEADLESS_TAG);

    RThread thread;
    const TInt created =
        thread.Create(KThreadName, FlightsThread, kStack, KMinHeapSize, kHeapMax, nullptr, EOwnerThread);

    if (created != KErrNone)
    {
        RDebug::Printf("reborn_headless %s: the thread cannot be made: %d", REBORN_HEADLESS_TAG, created);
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
    category.ZeroTerminate();
    thread.Close();

    if (type != EExitKill)
    {
        // A panic: said in the log's file after what the run wrote.
        RDebug::Printf("reborn_headless %s: the thread ended with %d, '%s' %d", REBORN_HEADLESS_TAG, type,
                       category.Ptr(), reason);

        RFs fs;

        if (fs.Connect() == KErrNone)
        {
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

                TBuf8<128> line;

                line.Format(_L8("headless.panic=%s %d\n"), category.Ptr(), reason);
                file.Write(line);
                file.Close();
            }

            fs.Close();
        }

        return KErrGeneral;
    }

    RDebug::Printf("reborn_headless %s: ended with %d", REBORN_HEADLESS_TAG, reason);

    return reason;
}
} // namespace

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
