// The M0 probe's Symbian part: runs the portable checks, the faulting divisions each in a thread of its own (a fault
// ends that thread, not the probe), times a fixed 1/16 s step, and writes everything into
// C:\Data\reborn-probe-<PROBE_TAG>.txt and, to read it back over USB, into E:\Data (the mass memory) when the phone
// has one. No leaves and no cleanup stack, so it needs no C++ exceptions: the same file builds with the SDK's
// toolchains (E32Main) and with symbian-platform (main()).

#include "../core/probe_core.h"

#include <e32base.h>
#include <e32debug.h>
#include <e32std.h>
#include <f32file.h>

#ifndef PROBE_TAG
#define PROBE_TAG "unknown"
#endif

namespace
{
_LIT(KResultFile, "C:\\Data\\reborn-probe-" PROBE_TAG ".txt");
_LIT(KMassMemoryFile, "E:\\Data\\reborn-probe-" PROBE_TAG ".txt");

enum class Operation : TInt
{
    kDivideByZero32,
    kRemainderByZero32,
    kMinDivMinusOne32,
    kMinRemMinusOne32,
    kDivideByZero64,
    kMinDivMinusOne64,
    kDivideByZeroUnsigned32,
};

struct FaultCase
{
    const char* name;
    Operation operation;
    int64_t result;
};

TInt RunOperation(TAny* argument)
{
    FaultCase& fault = *static_cast<FaultCase*>(argument);
    volatile int32_t zero = 0;
    volatile int32_t minusOne = -1;
    volatile int32_t min32 = INT32_MIN;
    volatile int64_t min64 = INT64_MIN;

    switch (fault.operation)
    {
    case Operation::kDivideByZero32:
        fault.result = probe::divide32(7, zero);
        break;
    case Operation::kRemainderByZero32:
        fault.result = probe::remainder32(7, zero);
        break;
    case Operation::kMinDivMinusOne32:
        fault.result = probe::divide32(min32, minusOne);
        break;
    case Operation::kMinRemMinusOne32:
        fault.result = probe::remainder32(min32, minusOne);
        break;
    case Operation::kDivideByZero64:
        fault.result = probe::divide64(7, zero);
        break;
    case Operation::kMinDivMinusOne64:
        fault.result = probe::divide64(min64, minusOne);
        break;
    case Operation::kDivideByZeroUnsigned32:
        fault.result = probe::divideUnsigned32(7u, static_cast<uint32_t>(zero));
        break;
    }

    return KErrNone;
}

// Runs one operation in its own thread and reports either its value or how the thread ended.
void RunFault(probe::Report& report, FaultCase fault, TInt index)
{
    TBuf<32> threadName;

    threadName.Format(_L("probe-fault-%d"), index);

    RThread thread;
    const TInt created = thread.Create(threadName, RunOperation, 0x4000, nullptr, &fault);

    if (created != KErrNone)
    {
        report.i64(fault.name, created);
        return;
    }

    TRequestStatus status;

    thread.Logon(status);

    if (status != KRequestPending)
    {
        // Logon failed at once (no memory): the thread never runs, so it cannot outlive "fault".
        User::WaitForRequest(status);
        thread.Kill(KErrNone);
        thread.Close();
        report.i64(fault.name, status.Int());

        return;
    }

    thread.Resume();
    User::WaitForRequest(status);

    TBuf8<96> line;

    if (thread.ExitType() == EExitKill && thread.ExitReason() == KErrNone)
    {
        line.Format(_L8("value %Ld"), fault.result);
    }
    else
    {
        const TExitCategoryName category = thread.ExitCategory();
        TBuf8<KMaxExitCategoryName> category8;

        category8.Copy(category);
        line.Format(_L8("exit type %d, category '%S', reason %d"), thread.ExitType(), &category8, thread.ExitReason());
    }

    line.ZeroTerminate();
    report.text(fault.name, reinterpret_cast<const char*>(line.Ptr()));
    thread.Close();
}

void RunFaults(probe::Report& report)
{
    const FaultCase cases[] = {
        {"fault.div32_by_zero", Operation::kDivideByZero32, 0},
        {"fault.rem32_by_zero", Operation::kRemainderByZero32, 0},
        {"fault.div32_min_by_minus_one", Operation::kMinDivMinusOne32, 0},
        {"fault.rem32_min_by_minus_one", Operation::kMinRemMinusOne32, 0},
        {"fault.div64_by_zero", Operation::kDivideByZero64, 0},
        {"fault.div64_min_by_minus_one", Operation::kMinDivMinusOne64, 0},
        {"fault.udiv32_by_zero", Operation::kDivideByZeroUnsigned32, 0},
    };
    TInt index = 0;

    for (const FaultCase& fault : cases)
    {
        RunFault(report, fault, index++);
    }
}

TInt64 MicrosecondsSince(const TTime& start)
{
    TTime now;

    now.UniversalTime();

    return now.MicroSecondsFrom(start).Int64();
}

// 80 steps of 1/16 s (5 s): once waiting a fixed 62,500 us after each step, once waiting until each step's deadline.
void RunTimer(probe::Report& report)
{
    const TInt kSteps = 80;
    const TInt kStepMicroseconds = 62500;
    TTime start;

    start.UniversalTime();

    const TUint32 ticksAtStart = User::NTickCount();

    for (TInt i = 0; i < kSteps; ++i)
    {
        User::After(kStepMicroseconds);
    }

    report.i64("timer.relative_80_steps_us", MicrosecondsSince(start));
    report.i64("timer.relative_80_steps_nticks", static_cast<TInt64>(User::NTickCount() - ticksAtStart));

    start.UniversalTime();

    TInt64 longestLate = 0;

    for (TInt i = 1; i <= kSteps; ++i)
    {
        const TInt64 deadline = static_cast<TInt64>(i) * kStepMicroseconds;
        const TInt64 now = MicrosecondsSince(start);

        if (deadline > now)
        {
            User::After(static_cast<TInt>(deadline - now));
        }

        const TInt64 late = MicrosecondsSince(start) - deadline;

        if (late > longestLate)
        {
            longestLate = late;
        }
    }

    report.i64("timer.deadline_80_steps_us", MicrosecondsSince(start));
    report.i64("timer.deadline_longest_late_us", longestLate);
}

TInt WriteReport(const probe::Report& report, const TDesC& path)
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
            const TPtrC8 text(reinterpret_cast<const TUint8*>(report.data()), static_cast<TInt>(report.size()));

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

void ShowNote(TInt error, TInt massMemoryError, TInt bytes)
{
    RNotifier notifier;

    if (notifier.Connect() != KErrNone)
    {
        return;
    }

    TBuf<64> line2;

    line2.Format(_L("%d bytes, C: %d, E: %d"), bytes, error, massMemoryError);

    TInt button = 0;
    TRequestStatus status;

    notifier.Notify(_L("Reborn probe " PROBE_TAG), line2, _L("OK"), KNullDesC, button, status);
    User::WaitForRequest(status);
    notifier.Close();
}

// "-quiet" on the command line (as a CODA run gives it): no note at the end, so the probe ends without a hand.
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

// One report for the whole run: the buffer is large, so it lives in the heap, not on the small stack.
TInt RunProbe()
{
    probe::Report* report = new probe::Report;

    if (report == nullptr)
    {
        return KErrNoMemory;
    }

    report->text("probe.tag", PROBE_TAG);
    probe::runCore(*report);
    RunFaults(*report);
    RunTimer(*report);
    report->flag("probe.report_overflowed", report->overflowed());
    report->text("probe.end", "ok");

    const TInt error = WriteReport(*report, KResultFile);
    const TInt massMemoryError = WriteReport(*report, KMassMemoryFile);

    RDebug::Printf("reborn_probe %s: %d bytes, write C: %d, E: %d", PROBE_TAG, static_cast<TInt>(report->size()), error,
                   massMemoryError);

    if (!IsQuiet())
    {
        ShowNote(error, massMemoryError, static_cast<TInt>(report->size()));
    }

    delete report;

    return error;
}
} // namespace

#if defined(PROBE_ENTRY_MAIN)
int main()
{
    return RunProbe();
}
#else
GLDEF_C TInt E32Main()
{
    return RunProbe();
}
#endif
