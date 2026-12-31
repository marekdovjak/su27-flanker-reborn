// The Symbian side of the bridge (SymbianIo.h).
#include "SymbianIo.h"

#include <e32debug.h>
#include <hal.h>

namespace reborn::symbian_io
{

namespace
{
// The path in UTF-8 as a file name, false when it does not fit or is not UTF-8.
TBool ToFileName(const char* path, unsigned length, TFileName& name)
{
    name.Zero();

    for (unsigned at = 0; at < length;)
    {
        const TUint first = static_cast<TUint8>(path[at++]);
        const TInt more = first < 0x80 ? 0 : (first & 0xE0) == 0xC0 ? 1 : (first & 0xF0) == 0xE0 ? 2 : -1;
        TUint letter = more == 0 ? first : more == 1 ? first & 0x1F : first & 0x0F;

        if (more < 0 || at + static_cast<unsigned>(more) > length || name.Length() == name.MaxLength())
        {
            return EFalse;
        }

        for (TInt i = 0; i < more; ++i)
        {
            letter = letter << 6 | (static_cast<TUint8>(path[at++]) & 0x3Fu);
        }

        name.Append(static_cast<TText>(letter));
    }

    return ETrue;
}

// A file's name in UTF-8 (its 16-bit letters each by itself).
void ToUtf8(const TDesC& name, TBuf8<KMaxFileName * 3>& out)
{
    out.Zero();

    for (TInt i = 0; i < name.Length(); ++i)
    {
        const TUint letter = name[i];

        if (letter < 0x80)
        {
            out.Append(static_cast<TUint8>(letter));
            continue;
        }

        if (letter < 0x800)
        {
            out.Append(static_cast<TUint8>(0xC0 | letter >> 6));
        }
        else
        {
            out.Append(static_cast<TUint8>(0xE0 | letter >> 12));
            out.Append(static_cast<TUint8>(0x80 | (letter >> 6 & 0x3F)));
        }

        out.Append(static_cast<TUint8>(0x80 | (letter & 0x3F)));
    }
}

void IoLog(void* context, const char* text, unsigned length)
{
    LogLine(*static_cast<IoState*>(context), TPtrC8(reinterpret_cast<const TUint8*>(text), static_cast<TInt>(length)));
}

// A block with 8 bytes in front: the link to the block before (8, so the block stays aligned as User::Alloc's).
void* IoAllocate(void* context, unsigned size)
{
    IoState& state = *static_cast<IoState*>(context);

    if (size > 0x7FFFFFF0u)
    {
        return nullptr;
    }

    TAny** cell = static_cast<TAny**>(state.heap->Alloc(static_cast<TInt>(size) + 8));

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

void IoRelease(void* context)
{
    EndFlight(*static_cast<IoState*>(context));
}

bool IoListFolder(void* context, const char* path, unsigned pathLength, void* user,
                  void (*found)(void* user, const char* name, unsigned length, bool isFolder))
{
    IoState& state = *static_cast<IoState*>(context);
    TFileName name;

    if (!ToFileName(path, pathLength, name))
    {
        return false;
    }

    if (name.Length() == 0 || name[name.Length() - 1] != '\\')
    {
        if (name.Length() == name.MaxLength())
        {
            return false;
        }

        name.Append('\\');
    }

    RDir folder;

    if (folder.Open(state.fs, name, KEntryAttDir) != KErrNone)
    {
        return false;
    }

    TEntry entry;
    TBuf8<KMaxFileName * 3> utf8;
    TInt error = KErrNone;

    while ((error = folder.Read(entry)) == KErrNone)
    {
        ToUtf8(entry.iName, utf8);
        found(user, reinterpret_cast<const char*>(utf8.Ptr()), static_cast<unsigned>(utf8.Length()),
              entry.IsDir() != EFalse);
    }

    folder.Close();

    return error == KErrEof;
}

bool IoRemoveFile(void* context, const char* path, unsigned pathLength)
{
    IoState& state = *static_cast<IoState*>(context);
    TFileName name;
    const TInt error = ToFileName(path, pathLength, name) ? state.fs.Delete(name) : KErrBadName;

    if (error != KErrNone)
    {
        TBuf8<64> line;

        line.Format(_L8("A file not deleted: the system's error %d"), error);
        LogLine(state, line);
    }

    return error == KErrNone;
}

unsigned IoLastLine(void* context, char* text, unsigned size)
{
    const IoState& state = *static_cast<IoState*>(context);
    TPtrC8 lines(state.log);

    if (lines.Length() > 0)
    {
        lines.Set(lines.Left(lines.Length() - 1)); // its line end
    }

    const TInt before = lines.LocateReverse('\n');
    const TPtrC8 last(lines.Mid(before + 1));
    const TInt length = Min(last.Length(), static_cast<TInt>(size));

    Mem::Copy(text, last.Ptr(), length);

    return static_cast<unsigned>(length);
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
    state.heap = &User::Heap();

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

    return bridge::Io{
        &state,        &IoLog,        &IoAllocate,  &IoReadFile,   &IoOpenTrace,
        &IoWriteTrace, &IoCloseTrace, &IoWriteFile, &IoTicks,      static_cast<unsigned long long>(frequency),
        gameFolder,    testFolder,    &IoRelease,   &IoListFolder, &IoRemoveFile,
        &IoLastLine};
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

        state.heap->Free(state.blocks);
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
