// The M0 debugging test: a program that fails on purpose, so the console debugger (tools/symbian/coda/coda.py debug)
// can be checked on it. The first argument chooses what it does, always three calls deep (CrashOuter, CrashMiddle,
// CrashInner), so a stack trace has names to show:
//   log      five RDebug lines, 200 ms apart, through BreakHere(i) (a place for a breakpoint); ends with 0
//   panic    User::Panic("REBORN-TEST", 42)
//   null     a write to address 0 (an abort, KERN-EXEC 3)
//   div0     an integer division by zero (the run-time library's panic)
//   stack    a recursion with 4 KB on the stack each, until the stack ends
//   leave    User::Leave(-5) with no trap around it
//   exit     ends with the code 7
// The same file builds with the SDK's toolchain (E32Main) and with symbian-platform (main()).

#include <e32base.h>
#include <e32debug.h>
#include <e32std.h>

#ifndef CRASH_TAG
#define CRASH_TAG "unknown"
#endif

#define CRASH_NOINLINE __attribute__((noinline))

namespace
{
volatile TInt g_zero = 0;
volatile TInt g_sink = 0;

enum class Mode
{
    Log,
    Panic,
    Null,
    Divide,
    Stack,
    Leave,
    Exit,
    Unknown
};

Mode ModeAsked()
{
    TBuf<64> line;

    if (User::CommandLineLength() > line.MaxLength())
    {
        return Mode::Unknown;
    }

    User::CommandLine(line);
    line.Trim();

    const TInt space = line.Locate(' ');
    const TPtrC word = space < 0 ? TPtrC(line) : line.Left(space);

    struct Name
    {
        const TText* text;
        Mode mode;
    };

    static const Name names[] = {{_S("log"), Mode::Log},     {_S("panic"), Mode::Panic}, {_S("null"), Mode::Null},
                                 {_S("div0"), Mode::Divide}, {_S("stack"), Mode::Stack}, {_S("leave"), Mode::Leave},
                                 {_S("exit"), Mode::Exit}};

    for (const Name& name : names)
    {
        if (word.Compare(TPtrC(name.text)) == 0)
        {
            return name.mode;
        }
    }

    return word.Length() == 0 ? Mode::Log : Mode::Unknown;
}

// A place for a breakpoint: called once a line in "log".
extern "C" CRASH_NOINLINE void BreakHere(TInt index)
{
    g_sink = g_sink + index;
    RDebug::Printf("reborn_crash %s: line %d", CRASH_TAG, index);
}

CRASH_NOINLINE TInt Recurse(TInt depth)
{
    volatile TUint8 block[4096];

    block[depth & 4095] = static_cast<TUint8>(depth);

    return Recurse(depth + 1) + block[(depth * 7) & 4095];
}

CRASH_NOINLINE TInt CrashInner(Mode mode)
{
    switch (mode)
    {
    case Mode::Log:
        for (TInt i = 1; i <= 5; ++i)
        {
            BreakHere(i);
            User::After(200000);
        }

        return KErrNone;

    case Mode::Panic:
        User::Panic(_L("REBORN-TEST"), 42);
        break;

    case Mode::Null:
        *reinterpret_cast<volatile TInt*>(g_zero) = 0x5A5A;
        break;

    case Mode::Divide:
        return 100 / g_zero;

    case Mode::Stack:
        return Recurse(0);

    case Mode::Leave:
        User::Leave(-5);
        break;

    case Mode::Exit:
        return 7;

    case Mode::Unknown:
        break;
    }

    return KErrArgument;
}

CRASH_NOINLINE TInt CrashMiddle(Mode mode)
{
    const TInt result = CrashInner(mode);

    g_sink = g_sink + 1;

    return result;
}

CRASH_NOINLINE TInt CrashOuter(Mode mode)
{
    RDebug::Printf("reborn_crash %s: mode %d", CRASH_TAG, static_cast<TInt>(mode));

    const TInt result = CrashMiddle(mode);

    g_sink = g_sink + 1;

    return result;
}
} // namespace

#if defined(CRASH_ENTRY_MAIN)
int main()
{
    return CrashOuter(ModeAsked());
}
#else
// No trap here on purpose: "leave" leaves with nothing to catch it. The cleanup stack is there, as for any EXE.
GLDEF_C TInt E32Main()
{
    CTrapCleanup* cleanup = CTrapCleanup::New();
    const TInt result = CrashOuter(ModeAsked());

    delete cleanup;

    return result;
}
#endif
