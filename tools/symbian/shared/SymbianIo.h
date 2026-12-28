// The Symbian side of the bridge (Bridge.h), shared by the headless program and the player: the file server, the
// log kept in memory and written whole, the blocks of a flight from the thread's heap (each with a link to the one
// before, all freed after the flight), the trace's file through a buffer, the fast counter with its wraps counted
// (build.md "Building for Symbian"). The SDK's headers: only the programs' Symbian parts include this. No leaves: the
// same code builds with compiler A (E32Main) and B (main()).
#pragma once

#include "Bridge.h"

#include <e32base.h>
#include <e32std.h>
#include <f32file.h>

namespace reborn::symbian_io
{

// Everything the bridge's functions keep (in the thread that runs the flights; its buffers and blocks in its heap).
struct IoState
{
    const char* name = "reborn"; // the RDebug lines' prefix: the program and its compiler's tag
    RFs fs;
    RBuf8 log;
    TInt dropped = 0;
    RHeap* heap = nullptr; // where the blocks lie: that of the thread that opened it, whichever thread asks
    TAny* blocks = nullptr;
    RFile trace;
    TBool traceOpen = EFalse;
    RBuf8 traceBuffer;
    TBool traceFailed = EFalse;
    TUint32 lastTicks = 0;
    TUint64 highTicks = 0;
};

// The file server connected, the log's (logSize) and the trace's buffers made; an error of the system otherwise.
TInt OpenIo(IoState& state, const char* name, TInt logSize, TInt traceBuffer);
void CloseIo(IoState& state);

// The bridge for the portable part: its folders (each ending with a backslash, living as long as the Io).
bridge::Io MakeIo(IoState& state, const char* gameFolder, const char* testFolder);

// A line of the log (and RDebug); a line that does not fit any more is counted in `dropped`.
void LogLine(IoState& state, const TDesC8& line);
// The log as kept so far written as the whole file (its folder made).
void WriteLog(IoState& state, const TDesC& path);
// The blocks of the flight freed; an open trace closed.
void EndFlight(IoState& state);

// The program's command line in 8 bits (ASCII); empty when it does not fit.
void CommandLine8(RBuf8& line);

} // namespace reborn::symbian_io
