// A picture of a phone's screen as the window server gives it (.claude/docs/player.md "A picture of the phone's
// screen"): no window of its own, so what is on the screen stays there. One picture into
//   E:\Data\Su27FlankerReborn\User\screen.bmp
// (24 bits, rows from the bottom; the program's command line names another file instead of `screen`), then its end;
// what failed goes into screen.txt beside it. No leaves.
#include <e32base.h>
#include <e32std.h>
#include <f32file.h>
#include <fbs.h>
#include <w32std.h>

namespace
{
_LIT(KFolder, "E:\\Data\\Su27FlankerReborn\\User\\");
_LIT(KPicture, "screen");
_LIT(KExtension, ".bmp");
_LIT(KReport, "E:\\Data\\Su27FlankerReborn\\User\\screen.txt");
const TInt kHeadBytes = 54;

void Put32(TUint8* at, TUint32 value)
{
    for (TInt byte = 0; byte < 4; ++byte)
    {
        at[byte] = static_cast<TUint8>(value >> (8 * byte));
    }
}

void WriteAll(RFs& fs, const TDesC& path, const TDesC8& bytes)
{
    fs.MkDirAll(path);

    RFile file;

    if (file.Replace(fs, path, EFileWrite) == KErrNone)
    {
        file.Write(bytes);
        file.Close();
    }
}

TInt Encode(const CFbsBitmap& bitmap, RBuf8& out)
{
    const TSize size = bitmap.SizeInPixels();
    const TInt row = (size.iWidth * 3 + 3) & ~3;
    const TInt error = out.CreateMax(kHeadBytes + row * size.iHeight);

    if (error != KErrNone)
    {
        return error;
    }

    out.FillZ();

    TUint8* bytes = const_cast<TUint8*>(out.Ptr());

    bytes[0] = 'B';
    bytes[1] = 'M';
    Put32(bytes + 2, static_cast<TUint32>(out.Length()));
    Put32(bytes + 10, kHeadBytes);
    Put32(bytes + 14, 40);
    Put32(bytes + 18, static_cast<TUint32>(size.iWidth));
    Put32(bytes + 22, static_cast<TUint32>(size.iHeight));
    bytes[26] = 1;
    bytes[28] = 24;
    bitmap.BeginDataAccess();

    const TUint8* pixels = reinterpret_cast<const TUint8*>(bitmap.DataAddress());
    const TInt stride = bitmap.DataStride();

    for (TInt y = 0; y < size.iHeight; ++y)
    {
        const TUint8* from = pixels + stride * y;
        TUint8* to = bytes + kHeadBytes + row * (size.iHeight - 1 - y);

        for (TInt x = 0; x < size.iWidth; ++x, from += 4, to += 3)
        {
            to[0] = from[0];
            to[1] = from[1];
            to[2] = from[2];
        }
    }

    bitmap.EndDataAccess(ETrue);

    return KErrNone;
}

TInt Take(RWsSession& ws, RFs& fs, const char*& what)
{
    CWsScreenDevice* screen = new CWsScreenDevice(ws);
    CFbsBitmap* bitmap = nullptr;
    RBuf8 file;

    what = "no screen device";

    TInt error = screen == nullptr ? KErrNoMemory : screen->Construct();

    if (error == KErrNone)
    {
        what = "no bitmap";
        bitmap = new CFbsBitmap;
        error = bitmap == nullptr ? KErrNoMemory : bitmap->Create(screen->SizeInPixels(), EColor16MU);
    }

    if (error == KErrNone)
    {
        what = "no copy of the screen";
        error = screen->CopyScreenToBitmap(bitmap);
    }

    if (error == KErrNone)
    {
        what = "no memory for the file";
        error = Encode(*bitmap, file);
    }

    if (error == KErrNone)
    {
        what = "ok";

        TBuf<32> name;

        if (User::CommandLineLength() <= name.MaxLength())
        {
            User::CommandLine(name);
            name.TrimAll();
        }

        TFileName path(KFolder);

        path.Append(name.Length() > 0 ? static_cast<const TDesC&>(name) : static_cast<const TDesC&>(KPicture()));
        path.Append(KExtension);
        WriteAll(fs, path, file);
    }

    file.Close();
    delete bitmap;
    delete screen;

    return error;
}
} // namespace

int main()
{
    RFs fs;
    TInt error = fs.Connect();

    if (error != KErrNone)
    {
        return error;
    }

    RWsSession ws;
    const char* what = "no window server";

    if ((error = ws.Connect()) == KErrNone)
    {
        error = Take(ws, fs, what);
        ws.Close();
    }

    TBuf8<96> line;

    line.Format(_L8("shot.result=%s (%d)\n"), what, error);
    WriteAll(fs, KReport, line);
    fs.Close();

    return error;
}
