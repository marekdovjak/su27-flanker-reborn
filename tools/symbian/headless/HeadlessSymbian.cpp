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
#include "HeadlessBridge.h"

#include <e32base.h>
#include <e32debug.h>
#include <e32std.h>
#include <f32file.h>
#include <hal.h>

#ifndef REBORN_HEADLESS_TAG
#define REBORN_HEADLESS_TAG "unknown"
#endif

namespace
{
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

// Everything a run keeps (on the thread's stack; its buffers in the thread's heap).
struct Run
{
    RFs fs;
    RBuf8 log;
    TInt dropped = 0;
    // The blocks of a flight, each with a link to the one before, freed after the flight.
    TAny* blocks = nullptr;
    // The trace being written and its buffer.
    RFile trace;
    TBool traceOpen = EFalse;
    RBuf8 traceBuffer;
    TBool traceFailed = EFalse;
    // The fast counter, its wraps counted.
    TUint32 lastTicks = 0;
    TUint64 highTicks = 0;
};

void LogLine(Run& run, const TDesC8& line)
{
    RDebug::Printf("reborn_headless %s: %S", REBORN_HEADLESS_TAG, &line);
    if (line.Length() + 1 > run.log.MaxLength() - run.log.Length())
    {
        ++run.dropped;
        return;
    }
    run.log.Append(line);
    run.log.Append('\n');
}

void WriteLog(Run& run)
{
    run.fs.MkDirAll(KLogFile);
    RFile file;
    if (file.Replace(run.fs, KLogFile, EFileWrite) == KErrNone)
    {
        file.Write(run.log);
        file.Flush();
        file.Close();
    }
}

// The 8-bit path as a file name (ASCII), false when it does not fit.
TBool ToFileName(const char* path, unsigned length, TFileName& name)
{
    if (length > static_cast<unsigned>(name.MaxLength()))
    {
        return EFalse;
    }
    name.Copy(TPtrC8(reinterpret_cast<const TUint8*>(path), static_cast<TInt>(length)));
    return ETrue;
}

// --- the portable part's Io ------------------------------------------------------------------------------------

void IoLog(void* context, const char* text, unsigned length)
{
    LogLine(*static_cast<Run*>(context), TPtrC8(reinterpret_cast<const TUint8*>(text), static_cast<TInt>(length)));
}

// A block with 8 bytes in front: the link to the block before (8, so the block stays aligned as User::Alloc's).
void* IoAllocate(void* context, unsigned size)
{
    Run& run = *static_cast<Run*>(context);
    TAny** cell = static_cast<TAny**>(User::Alloc(static_cast<TInt>(size) + 8));
    if (cell == nullptr || size > 0x7FFFFFF0u)
    {
        User::Free(cell);
        return nullptr;
    }
    *cell = run.blocks;
    run.blocks = cell;
    return reinterpret_cast<TUint8*>(cell) + 8;
}

void FreeAll(Run& run)
{
    while (run.blocks != nullptr)
    {
        TAny* before = *static_cast<TAny**>(run.blocks);
        User::Free(run.blocks);
        run.blocks = before;
    }
}

bool IoReadFile(void* context, const char* path, unsigned pathLength, const unsigned char** bytes, unsigned* size)
{
    Run& run = *static_cast<Run*>(context);
    TFileName name;
    if (!ToFileName(path, pathLength, name))
    {
        return false;
    }
    RFile file;
    if (file.Open(run.fs, name, EFileRead | EFileShareReadersOnly) != KErrNone)
    {
        return false;
    }
    TInt fileSize = 0;
    bool ok = file.Size(fileSize) == KErrNone;
    TUint8* memory = ok ? static_cast<TUint8*>(IoAllocate(context, static_cast<unsigned>(fileSize) + 1)) : nullptr;
    if (memory != nullptr)
    {
        TPtr8 into(memory, 0, fileSize);
        ok = file.Read(into, fileSize) == KErrNone && into.Length() == fileSize;
        *bytes = memory;
        *size = static_cast<unsigned>(fileSize);
    }
    else
    {
        ok = false;
    }
    file.Close();
    return ok;
}

bool FlushTrace(Run& run)
{
    if (run.traceBuffer.Length() > 0 && !run.traceFailed)
    {
        run.traceFailed = run.trace.Write(run.traceBuffer) != KErrNone;
    }
    run.traceBuffer.Zero();
    return !run.traceFailed;
}

bool IoOpenTrace(void* context, const char* path, unsigned pathLength)
{
    Run& run = *static_cast<Run*>(context);
    TFileName name;
    if (!ToFileName(path, pathLength, name))
    {
        return false;
    }
    const TInt folder = run.fs.MkDirAll(name);
    if (folder != KErrNone && folder != KErrAlreadyExists)
    {
        return false;
    }
    if (run.trace.Replace(run.fs, name, EFileWrite) != KErrNone)
    {
        return false;
    }
    run.traceOpen = ETrue;
    run.traceFailed = EFalse;
    run.traceBuffer.Zero();
    return true;
}

bool IoWriteTrace(void* context, const unsigned char* bytes, unsigned size)
{
    Run& run = *static_cast<Run*>(context);
    TPtrC8 data(bytes, static_cast<TInt>(size));
    while (data.Length() > 0 && !run.traceFailed)
    {
        const TInt room = run.traceBuffer.MaxLength() - run.traceBuffer.Length();
        const TInt part = data.Length() < room ? data.Length() : room;
        run.traceBuffer.Append(data.Left(part));
        data.Set(data.Mid(part));
        if (run.traceBuffer.Length() == run.traceBuffer.MaxLength())
        {
            FlushTrace(run);
        }
    }
    return !run.traceFailed;
}

bool IoCloseTrace(void* context)
{
    Run& run = *static_cast<Run*>(context);
    if (!run.traceOpen)
    {
        return false;
    }
    bool ok = FlushTrace(run);
    ok = run.trace.Flush() == KErrNone && ok;
    run.trace.Close();
    run.traceOpen = EFalse;
    return ok;
}

bool IoWriteFile(void* context, const char* path, unsigned pathLength, const unsigned char* bytes, unsigned size)
{
    Run& run = *static_cast<Run*>(context);
    TFileName name;
    if (!ToFileName(path, pathLength, name))
    {
        return false;
    }
    const TInt folder = run.fs.MkDirAll(name);
    if (folder != KErrNone && folder != KErrAlreadyExists)
    {
        return false;
    }
    // A file of the last run can be held for a moment by the phone's own reader of pictures (the 808 refused one
    // now and then): asked again for up to 5 s.
    RFile file;
    TInt opened = file.Replace(run.fs, name, EFileWrite);
    for (TInt tries = 0; opened == KErrInUse && tries < 50; ++tries)
    {
        User::After(100000);
        opened = file.Replace(run.fs, name, EFileWrite);
    }
    TInt error = opened;
    if (opened == KErrNone)
    {
        error = file.Write(TPtrC8(bytes, static_cast<TInt>(size)));
        const TInt flushed = file.Flush();
        error = error != KErrNone ? error : flushed;
        file.Close();
    }
    if (error != KErrNone)
    {
        TBuf8<64> line;
        line.Format(_L8("A file not written: the system's error %d"), error);
        LogLine(run, line);
        return false;
    }
    return true;
}

unsigned long long IoTicks(void* context)
{
    Run& run = *static_cast<Run*>(context);
    const TUint32 now = User::FastCounter();
    if (now < run.lastTicks)
    {
        run.highTicks += static_cast<TUint64>(1) << 32; // the counter wrapped
    }
    run.lastTicks = now;
    return run.highTicks + now;
}

// --- the flights ---------------------------------------------------------------------------------------------

// The command line in 8 bits; empty when it does not fit.
void CommandLine8(RBuf8& line)
{
    const TInt length = User::CommandLineLength();
    RBuf wide;
    if (wide.Create(length) != KErrNone || line.Create(length) != KErrNone)
    {
        wide.Close();
        return;
    }
    User::CommandLine(wide);
    line.Copy(wide);
    wide.Close();
}

TInt RunFlights(Run& run)
{
    TInt frequency = 0;
    if (HAL::Get(HAL::EFastCounterFrequency, frequency) != KErrNone || frequency <= 0)
    {
        frequency = 0;
    }
    reborn::headless::Io io{&run,          &IoLog,       &IoAllocate,
                            &IoReadFile,   &IoOpenTrace, &IoWriteTrace,
                            &IoCloseTrace, &IoWriteFile, &IoTicks,     static_cast<unsigned long long>(frequency),
                            kGameFolder,   kTestFolder};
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
            WriteLog(run);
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
        if (run.traceOpen)
        {
            run.trace.Close();
            run.traceOpen = EFalse;
        }
        const TInt heap = User::Heap().Size();
        TBuf8<96> after;
        after.Format(_L8("headless.result=%d, the heap %d KB"), result, heap / 1024);
        LogLine(run, after);
        FreeAll(run);
        if (result != 0)
        {
            ++failures;
        }
        WriteLog(run);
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
    WriteLog(run);
    return failures;
}

// The thread's function: the run on its stack, its buffers and blocks in its heap.
TInt FlightsThread(TAny*)
{
    Run run;
    TInt result = KErrNoMemory;
    if (run.fs.Connect() == KErrNone && run.log.Create(kLogSize) == KErrNone &&
        run.traceBuffer.Create(kTraceBuffer) == KErrNone)
    {
        result = RunFlights(run);
    }
    run.traceBuffer.Close();
    run.log.Close();
    run.fs.Close();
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
