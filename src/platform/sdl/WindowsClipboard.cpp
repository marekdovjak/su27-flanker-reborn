// The clipboard's picture on Windows (.claude/docs/platform.md "The clipboard"): a device-independent bitmap
// (CF_DIB, which every program reads) and the PNG's bytes in the registered format "PNG" (which browsers and
// editors prefer), both set at once while the window owns the clipboard.
#if defined(_WIN32)

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cstdint>
#include <cstring>
#include <span>

namespace reborn::platform
{

namespace
{
HGLOBAL globalCopy(const void* bytes, size_t size, size_t headSize = 0, const void* head = nullptr)
{
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, headSize + size);

    if (memory == nullptr)
    {
        return nullptr;
    }

    auto* to = static_cast<uint8_t*>(GlobalLock(memory));

    if (to == nullptr)
    {
        GlobalFree(memory);
        return nullptr;
    }

    if (headSize != 0)
    {
        std::memcpy(to, head, headSize);
    }

    std::memcpy(to + headSize, bytes, size);
    GlobalUnlock(memory);

    return memory;
}
} // namespace

// The picture (RGBA, the bottom row first) and its PNG onto the clipboard, owned by the window `hwnd`.
bool setWindowsClipboardPicture(void* hwnd, std::span<const uint8_t> rgbaBottomUp, int32_t width, int32_t height,
                                std::span<const uint8_t> png)
{
    const size_t pixels = static_cast<size_t>(width) * static_cast<size_t>(height);

    if (width <= 0 || height <= 0 || rgbaBottomUp.size() < pixels * 4)
    {
        return false;
    }

    // The DIB: 32 bits a pixel, BI_RGB (blue, green, red, unused), the bottom row first as the picture's.
    BITMAPINFOHEADER head{};

    head.biSize = sizeof head;
    head.biWidth = width;
    head.biHeight = height;
    head.biPlanes = 1;
    head.biBitCount = 32;
    head.biCompression = BI_RGB;
    head.biSizeImage = static_cast<DWORD>(pixels * 4);

    HGLOBAL dib = GlobalAlloc(GMEM_MOVEABLE, sizeof head + pixels * 4);

    if (dib == nullptr)
    {
        return false;
    }

    auto* to = static_cast<uint8_t*>(GlobalLock(dib));

    if (to == nullptr)
    {
        GlobalFree(dib);
        return false;
    }

    std::memcpy(to, &head, sizeof head);

    uint8_t* out = to + sizeof head;

    for (size_t i = 0; i < pixels; ++i)
    {
        out[4 * i] = rgbaBottomUp[4 * i + 2];
        out[4 * i + 1] = rgbaBottomUp[4 * i + 1];
        out[4 * i + 2] = rgbaBottomUp[4 * i];
        out[4 * i + 3] = 0;
    }

    GlobalUnlock(dib);

    HGLOBAL pngMemory = png.empty() ? nullptr : globalCopy(png.data(), png.size());

    // Another program may hold the clipboard for a moment: a few tries.
    bool open = false;

    for (int attempt = 0; attempt < 10 && !open; ++attempt)
    {
        open = OpenClipboard(static_cast<HWND>(hwnd)) != 0;

        if (!open)
        {
            Sleep(10);
        }
    }

    if (!open)
    {
        GlobalFree(dib);

        if (pngMemory != nullptr)
        {
            GlobalFree(pngMemory);
        }

        return false;
    }

    EmptyClipboard();

    bool ok = SetClipboardData(CF_DIB, dib) != nullptr;

    if (!ok)
    {
        GlobalFree(dib);
    }

    if (pngMemory != nullptr)
    {
        const UINT format = RegisterClipboardFormatW(L"PNG");

        if (format == 0 || SetClipboardData(format, pngMemory) == nullptr)
        {
            GlobalFree(pngMemory);
        }
    }

    CloseClipboard();

    return ok;
}

} // namespace reborn::platform

#endif
