// The M0 budget's Symbian part: how much a phone gives the game. The workload's time per body (budget_core.h), the
// free RAM and how much the heap and operator new really give (in the main thread with the EXE's heap, and in a
// thread made with a large heap), the stack the main thread has, which stack sizes a new thread may get, and how much
// stack one step of the workload uses (the stack is painted first and scanned after). Each test that could fault runs
// in a thread of its own. Report: C:\Data\reborn-budget-<BUDGET_TAG>.txt and E:\Data. "-quiet": no note at the end.
// No leaves: the same file builds with the SDK's toolchain (E32Main) and with symbian-platform (main()).

#include "../core/budget_core.h"

#include <e32base.h>
#include <e32debug.h>
#include <e32std.h>
#include <f32file.h>
#include <hal.h>

// libstdc++'s <new> clashes with the SDK's gcce.h (std::nothrow_t), so with the SDK's toolchain the SDK's own
// operator new is used: Symbian's returns null when there is no memory. symbian-platform's is the C++ one.
#if defined(BUDGET_ENTRY_MAIN)
#include <new>
#define BUDGET_NEW_BLOCK(size) ::operator new(size, std::nothrow)
#else
#define BUDGET_NEW_BLOCK(size) ::operator new(size)
#endif

#ifndef BUDGET_TAG
#define BUDGET_TAG "unknown"
#endif

#define BUDGET_NOINLINE __attribute__((noinline))

namespace
{
_LIT(KResultFile, "C:\\Data\\reborn-budget-" BUDGET_TAG ".txt");
_LIT(KMassMemoryFile, "E:\\Data\\reborn-budget-" BUDGET_TAG ".txt");

const TInt kReportSize = 16 * 1024;
const TInt kBlock = 256 * 1024;           // allocation probes take memory in blocks of this size
const TInt kMaxBlocks = 512;              // at most 128 MB, so a probe never takes all of a phone
const TInt kLargeHeap = 64 * 1024 * 1024; // the heap of the thread made for the heap probe
const TUint32 kPattern = 0xA5A5A5A5u;

// The report: "name=value" lines; a line that does not fit is dropped and counted, never a panic.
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

    // Format(...), not FormatList(VA_LIST): symbian-platform's headers mangle VA_LIST unlike the phone's euser.
    template <typename... Arguments>
    void Line(const char* format, Arguments... arguments)
    {
        TBuf8<256> line;
        const TPtrC8 pattern(reinterpret_cast<const TUint8*>(format));

        line.Format(pattern, arguments...);
        line.Append('\n');

        if (line.Length() > iText.MaxLength() - iText.Length())
        {
            ++iDropped;
            return;
        }

        iText.Append(line);
    }

private:
    RBuf8 iText;
    TInt iDropped = 0;
};

TBool IsQuiet()
{
    TBuf<64> line;

    if (User::CommandLineLength() > line.MaxLength())
    {
        return EFalse;
    }

    User::CommandLine(line);

    return line.Find(_L("-quiet")) != KErrNotFound;
}

// The fast counter's frequency, read once; 0 when HAL does not give it (the CPU test then reports no times).
TInt FastCounterFrequency()
{
    static TInt frequency = -1;

    if (frequency < 0 && (HAL::Get(HAL::EFastCounterFrequency, frequency) != KErrNone || frequency <= 0))
    {
        frequency = 0;
    }

    return frequency;
}

// Microseconds from the fast counter, counting its wraps (it must be read more often than once a wrap).
TInt64 Microseconds()
{
    const TInt frequency = FastCounterFrequency();

    static TUint32 last = 0;
    static TInt64 high = 0;
    const TUint32 now = User::FastCounter();

    if (now < last)
    {
        high += static_cast<TInt64>(1) << 32; // the counter wrapped
    }

    last = now;

    return ((high + now) * 1000000) / frequency;
}

// --- the workload ---------------------------------------------------------------------------------------------

void RunCpu(Report& report)
{
    const TInt frequency = FastCounterFrequency();

    report.Line("cpu.fast_counter_hz=%d", frequency);

    const TInt sizes[] = {64, 256, 1024};

    for (TInt bodies : sizes)
    {
        budget::World world;

        if (!world.create(static_cast<size_t>(bodies)))
        {
            report.Line("cpu.%d.error=no memory", bodies);
            continue;
        }

        uint32_t checksum = 0;

        for (TInt i = 0; i < 160; ++i)
        {
            checksum = world.step();
        }

        report.Line("cpu.%d.checksum_160=0x%08X", bodies, checksum);

        if (frequency == 0)
        {
            report.Line("cpu.%d.error=no fast counter frequency", bodies);
            world.destroy();

            continue;
        }

        // At least one step, so a thread held up for the whole 2 s still divides by something.
        const TInt64 start = Microseconds();
        TInt steps = 0;

        do
        {
            world.step();
            ++steps;
        } while (Microseconds() - start < 2000000);

        const TInt64 us = (Microseconds() - start) / steps;

        report.Line("cpu.%d.us_per_step=%Ld", bodies, us);
        report.Line("cpu.%d.ns_per_body=%Ld", bodies, us * 1000 / bodies);
        world.destroy();
    }
}

// --- memory --------------------------------------------------------------------------------------------------

struct HeapProbe
{
    TInt heapMax;     // this thread's heap's maximum
    TInt userAlloc;   // bytes User::Alloc gave in blocks, until it failed or the cap
    TInt operatorNew; // bytes operator new (nothrow) gave in blocks
};

void ProbeHeap(HeapProbe& probe)
{
    probe.heapMax = User::Heap().MaxLength();

    TAny* blocks[kMaxBlocks];
    TInt count = 0;

    while (count < kMaxBlocks && (blocks[count] = User::Alloc(kBlock)) != nullptr)
    {
        ++count;
    }

    probe.userAlloc = count * kBlock;

    for (TInt i = 0; i < count; ++i)
    {
        User::Free(blocks[i]);
    }

    count = 0;

    while (count < kMaxBlocks && (blocks[count] = BUDGET_NEW_BLOCK(kBlock)) != nullptr)
    {
        ++count;
    }

    probe.operatorNew = count * kBlock;

    for (TInt i = 0; i < count; ++i)
    {
        ::operator delete(blocks[i]);
    }
}

TInt HeapThread(TAny* argument)
{
    ProbeHeap(*static_cast<HeapProbe*>(argument));
    return KErrNone;
}

// --- stack ---------------------------------------------------------------------------------------------------

struct StackProbe
{
    TInt size;    // the thread's stack, from StackInfo
    TInt used;    // the deepest the workload's step reached, from the thread's start
    TBool atMost; // the step stayed above the painted part: "used" is then an upper bound
    uint32_t checksum;
};

TInt StackSize()
{
    TThreadStackInfo info;

    if (RThread().StackInfo(info) != KErrNone)
    {
        return -1;
    }

    return static_cast<TInt>(info.iBase - info.iLimit);
}

BUDGET_NOINLINE uint32_t OneStep(budget::World& world)
{
    return world.step();
}

// Paints the free part of the stack below this frame, runs one step, and finds the deepest word it changed.
BUDGET_NOINLINE void MeasureStack(StackProbe& probe)
{
    TThreadStackInfo info;

    probe.size = -1;
    probe.used = -1;

    if (RThread().StackInfo(info) != KErrNone)
    {
        return;
    }

    probe.size = static_cast<TInt>(info.iBase - info.iLimit);

    // Only the step is measured: the world is made before the painting and freed after the scan.
    budget::World world;

    if (!world.create(256))
    {
        return;
    }

    // Volatile, so the compiler keeps every write and read of the pattern around the call.
    volatile TUint32 here = 0;
    volatile TUint32* const low = reinterpret_cast<volatile TUint32*>(info.iLimit + 64);
    volatile TUint32* const high = reinterpret_cast<volatile TUint32*>(reinterpret_cast<TLinAddr>(&here) - 512);

    for (volatile TUint32* word = low; word < high; ++word)
    {
        *word = kPattern;
    }

    probe.checksum = OneStep(world);

    volatile TUint32* word = low;

    while (word < high && *word == kPattern)
    {
        ++word;
    }

    // Untouched paint up to the reserve below this frame: the step used at most what lies above it.
    probe.atMost = word == high;
    probe.used = static_cast<TInt>(info.iBase - reinterpret_cast<TLinAddr>(word));
    world.destroy();
}

TInt StackThread(TAny* argument)
{
    MeasureStack(*static_cast<StackProbe*>(argument));
    return KErrNone;
}

// --- threads -------------------------------------------------------------------------------------------------

// Runs one function in a thread of its own with the given stack and heap; logs how it ended.
TInt RunThread(Report& report, const char* name, TThreadFunction function, TAny* argument, TInt stack, TInt heapMax)
{
    static TInt serial = 0;
    TBuf<32> threadName;

    threadName.Format(_L("budget-%d"), ++serial);

    RThread thread;
    const TInt created = thread.Create(threadName, function, stack, KMinHeapSize, heapMax, argument, EOwnerThread);

    if (created != KErrNone)
    {
        report.Line("%s.create=%d", name, created);
        return created;
    }

    TRequestStatus status;

    thread.Logon(status);

    if (status != KRequestPending)
    {
        User::WaitForRequest(status);
        thread.Kill(KErrNone);
        thread.Close();
        report.Line("%s.logon=%d", name, status.Int());

        return status.Int();
    }

    thread.Resume();
    User::WaitForRequest(status);

    const TExitType type = thread.ExitType();
    const TExitCategoryName category = thread.ExitCategory();
    const TInt reason = thread.ExitReason();

    thread.Close();

    if (type != EExitKill || reason != KErrNone)
    {
        TBuf8<KMaxExitCategoryName + 1> category8; // room for the terminating zero

        category8.Copy(category);
        category8.ZeroTerminate();
        report.Line("%s.exit=type %d, category '%s', reason %d", name, type, category8.Ptr(), reason);

        return KErrGeneral;
    }

    return KErrNone;
}

void RunMemory(Report& report)
{
    TInt value = 0;

    HAL::Get(HAL::EMemoryRAM, value);
    report.Line("memory.ram=%d", value);
    HAL::Get(HAL::EMemoryRAMFree, value);
    report.Line("memory.ram_free=%d", value);

    HeapProbe main = {};

    ProbeHeap(main);
    report.Line("heap.main.max=%d", main.heapMax);
    report.Line("heap.main.user_alloc=%d", main.userAlloc);
    report.Line("heap.main.operator_new=%d", main.operatorNew);

    HeapProbe large = {};

    if (RunThread(report, "heap.thread", HeapThread, &large, 0x10000, kLargeHeap) == KErrNone)
    {
        report.Line("heap.thread.max=%d", large.heapMax);
        report.Line("heap.thread.user_alloc=%d", large.userAlloc);
        report.Line("heap.thread.operator_new=%d", large.operatorNew);
    }

    HAL::Get(HAL::EMemoryRAMFree, value);
    report.Line("memory.ram_free_after=%d", value);
}

void RunStack(Report& report)
{
    report.Line("stack.main=%d", StackSize());

    const TInt sizes[] = {0x10000, 0x40000, 0x100000, 0x400000, 0x1000000};

    for (TInt size : sizes)
    {
        StackProbe probe = {};
        TBuf8<32> name;

        name.Format(_L8("stack.thread_%dk"), size / 1024);
        name.ZeroTerminate();

        const char* cname = reinterpret_cast<const char*>(name.Ptr());

        if (RunThread(report, cname, StackThread, &probe, size, 0x400000) == KErrNone)
        {
            report.Line("%s=size %d used %s%d checksum 0x%08X", cname, probe.size, probe.atMost ? "at most " : "",
                        probe.used, probe.checksum);
        }
    }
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

void ShowNote(TInt error)
{
    RNotifier notifier;

    if (notifier.Connect() != KErrNone)
    {
        return;
    }

    TBuf<64> line;

    line.Format(_L("report written: %d"), error);

    TInt button = 0;
    TRequestStatus status;

    notifier.Notify(_L("Reborn budget " BUDGET_TAG), line, _L("OK"), KNullDesC, button, status);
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

    report.Line("budget.tag=%s", BUDGET_TAG);
    RunCpu(report);
    RunMemory(report);
    RunStack(report);
    report.Line("budget.lines_dropped=%d", report.Dropped());
    report.Line("budget.end=ok");

    const TInt written = WriteFile(report.Text(), KResultFile);
    const TInt massMemory = WriteFile(report.Text(), KMassMemoryFile);

    RDebug::Printf("reborn_budget %s: write C: %d, E: %d", BUDGET_TAG, written, massMemory);

    if (!IsQuiet())
    {
        ShowNote(written);
    }

    report.Close();

    return written;
}
} // namespace

#if defined(BUDGET_ENTRY_MAIN)
int main()
{
    return Run();
}
#else
GLDEF_C TInt E32Main()
{
    return Run();
}
#endif
