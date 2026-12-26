// The Symbian side of the bridge (SymbianIo.h).
#include "SymbianIo.h"

#include <e32debug.h>
#include <hal.h>

namespace reborn::symbian_io
{

namespace
{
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

void IoLog(void* context, const char* text, unsigned length)
{
    LogLine(*static_cast<IoState*>(context),
            TPtrC8(reinterpret_cast<const TUint8*>(text), static_cast<TInt>(length)));
}

// A block with 8 bytes in front: the link to the block before (8, so the block stays aligned as User::Alloc's).
void* IoAllocate(void* context, unsigned size)
{
    IoState& state = *static_cast<IoState*>(context);
    if (size > 0x7FFFFFF0u)
    {
        return nullptr;
    }
    TAny** cell = static_cast<TAny**>(User::Alloc(static_cast<TInt>(size) + 8));
    if (cell == nullptr)
    {
        return nullptr;
    }
    *cell = state.blocks;
    state.blocks = cell;
    return reinterpret_cast<TUint8*>(cell) + 8;
}

bool IoReadFile(void* context, const char* path, unsigned pathLength, const unsigned char** bytes, unsigned* size)
{
    IoState& state = *static_cast<IoState*>(context);
    TFileName name;
    if (!ToFileName(path, pathLength, name))
    {
        return false;
    }
    RFile file;
    if (file.Open(state.fs, name, EFileRead | EFileShareReadersOnly) != KErrNone)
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

bool FlushTrace(IoState& state)
{
    if (state.traceBuffer.Length() > 0 && !state.traceFailed)
    {
        state.traceFailed = state.trace.Write(state.traceBuffer) != KErrNone;
    }
    state.traceBuffer.Zero();
    return !state.traceFailed;
}

bool IoOpenTrace(void* context, const char* path, unsigned pathLength)
{
    IoState& state = *static_cast<IoState*>(context);
    TFileName name;
    if (!ToFileName(path, pathLength, name) || state.traceBuffer.MaxLength() == 0)
    {
        return false; // (without a buffer, OpenIo's, nothing could ever be written)
    }
    const TInt folder = state.fs.MkDirAll(name);
    if (folder != KErrNone && folder != KErrAlreadyExists)
    {
        return false;
    }
    if (state.trace.Replace(state.fs, name, EFileWrite) != KErrNone)
    {
        return false;
    }
    state.traceOpen = ETrue;
    state.traceFailed = EFalse;
    state.traceBuffer.Zero();
    return true;
}

bool IoWriteTrace(void* context, const unsigned char* bytes, unsigned size)
{
    IoState& state = *static_cast<IoState*>(context);
    TPtrC8 data(bytes, static_cast<TInt>(size));
    while (data.Length() > 0 && !state.traceFailed)
    {
        const TInt room = state.traceBuffer.MaxLength() - state.traceBuffer.Length();
        const TInt part = data.Length() < room ? data.Length() : room;
        state.traceBuffer.Append(data.Left(part));
        data.Set(data.Mid(part));
        if (state.traceBuffer.Length() == state.traceBuffer.MaxLength())
        {
            FlushTrace(state);
        }
    }
    return !state.traceFailed;
}

bool IoCloseTrace(void* context)
{
    IoState& state = *static_cast<IoState*>(context);
    if (!state.traceOpen)
    {
        return false;
    }
    bool ok = FlushTrace(state);
    ok = state.trace.Flush() == KErrNone && ok;
    state.trace.Close();
    state.traceOpen = EFalse;
    return ok;
}

bool IoWriteFile(void* context, const char* path, unsigned pathLength, const unsigned char* bytes, unsigned size)
{
    IoState& state = *static_cast<IoState*>(context);
    TFileName name;
    if (!ToFileName(path, pathLength, name))
    {
        return false;
    }
    const TInt folder = state.fs.MkDirAll(name);
    if (folder != KErrNone && folder != KErrAlreadyExists)
    {
        return false;
    }
    // A file of the last run can be held for a moment by the phone's own reader of pictures (the 808 refused one
    // now and then): asked again for up to 5 s.
    RFile file;
    TInt opened = file.Replace(state.fs, name, EFileWrite);
    for (TInt tries = 0; opened == KErrInUse && tries < 50; ++tries)
    {
        User::After(100000);
        opened = file.Replace(state.fs, name, EFileWrite);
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
        LogLine(state, line);
        return false;
    }
    return true;
}

unsigned long long IoTicks(void* context)
{
    IoState& state = *static_cast<IoState*>(context);
    const TUint32 now = User::FastCounter();
    if (now < state.lastTicks)
    {
        state.highTicks += static_cast<TUint64>(1) << 32; // the counter wrapped
    }
    state.lastTicks = now;
    return state.highTicks + now;
}
} // namespace

TInt OpenIo(IoState& state, const char* name, TInt logSize, TInt traceBuffer)
{
    state.name = name;
    TInt error = state.fs.Connect();
    if (error == KErrNone)
    {
        error = state.log.Create(logSize);
    }
    if (error == KErrNone && traceBuffer > 0)
    {
        error = state.traceBuffer.Create(traceBuffer);
    }
    return error;
}

void CloseIo(IoState& state)
{
    EndFlight(state);
    state.traceBuffer.Close();
    state.log.Close();
    state.fs.Close();
}

bridge::Io MakeIo(IoState& state, const char* gameFolder, const char* testFolder)
{
    TInt frequency = 0;
    if (HAL::Get(HAL::EFastCounterFrequency, frequency) != KErrNone || frequency <= 0)
    {
        frequency = 0;
    }
    return bridge::Io{&state,         &IoLog,       &IoAllocate,
                      &IoReadFile,    &IoOpenTrace, &IoWriteTrace,
                      &IoCloseTrace,  &IoWriteFile, &IoTicks,     static_cast<unsigned long long>(frequency),
                      gameFolder,     testFolder};
}

void LogLine(IoState& state, const TDesC8& line)
{
    RDebug::Printf("%s: %S", state.name, &line);
    if (line.Length() + 1 > state.log.MaxLength() - state.log.Length())
    {
        ++state.dropped;
        return;
    }
    state.log.Append(line);
    state.log.Append('\n');
}

void WriteLog(IoState& state, const TDesC& path)
{
    state.fs.MkDirAll(path);
    RFile file;
    if (file.Replace(state.fs, path, EFileWrite) == KErrNone)
    {
        file.Write(state.log);
        file.Flush();
        file.Close();
    }
}

void EndFlight(IoState& state)
{
    if (state.traceOpen)
    {
        state.trace.Close();
        state.traceOpen = EFalse;
    }
    while (state.blocks != nullptr)
    {
        TAny* before = *static_cast<TAny**>(state.blocks);
        User::Free(state.blocks);
        state.blocks = before;
    }
}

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

} // namespace reborn::symbian_io
