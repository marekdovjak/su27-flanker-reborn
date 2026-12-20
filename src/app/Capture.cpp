#include "app/Capture.h"

#include "app/Files.h"
#include "platform/Platform.h"

namespace reborn::app
{
namespace
{
// The user's folder's parts on the platform (Windows: %APPDATA%\<organisation>\<application>).
constexpr const char* kUserOrganisation = "Su27 Flanker Reborn";
constexpr const char* kUserApplication = "Reborn";

void put16(std::vector<uint8_t>& out, uint32_t value)
{
    out.push_back(static_cast<uint8_t>(value));
    out.push_back(static_cast<uint8_t>(value >> 8));
}

void put32(std::vector<uint8_t>& out, uint32_t value)
{
    put16(out, value & 0xFFFF);
    put16(out, value >> 16);
}
} // namespace

std::vector<uint8_t> bmpFromBottomUpRgba(std::span<const uint8_t> rgba, int32_t width, int32_t height)
{
    constexpr uint32_t kFileHead = 14;
    constexpr uint32_t kInfoHead = 40;
    constexpr uint32_t kPixelsPerMetre = 2835; // 72 dots per inch
    const uint32_t rowBytes = (static_cast<uint32_t>(width) * 3 + 3) & ~3u;
    const uint32_t pixelBytes = rowBytes * static_cast<uint32_t>(height);

    std::vector<uint8_t> bmp;
    bmp.reserve(kFileHead + kInfoHead + pixelBytes);
    bmp.push_back('B');
    bmp.push_back('M');
    put32(bmp, kFileHead + kInfoHead + pixelBytes); // the file's size
    put32(bmp, 0);                                  // reserved
    put32(bmp, kFileHead + kInfoHead);              // where the pixels start
    put32(bmp, kInfoHead);
    put32(bmp, static_cast<uint32_t>(width));
    put32(bmp, static_cast<uint32_t>(height)); // positive: the bottom row first
    put16(bmp, 1);                             // planes
    put16(bmp, 24);                            // bits per pixel
    put32(bmp, 0);                             // BI_RGB: not compressed
    put32(bmp, pixelBytes);
    put32(bmp, kPixelsPerMetre);
    put32(bmp, kPixelsPerMetre);
    put32(bmp, 0); // colours used: none (no palette)
    put32(bmp, 0); // colours important: all
    for (int32_t y = 0; y < height; ++y)
    {
        const size_t row = static_cast<size_t>(y) * static_cast<size_t>(width) * 4;
        for (int32_t x = 0; x < width; ++x)
        {
            const size_t at = row + static_cast<size_t>(x) * 4;
            bmp.push_back(rgba[at + 2]);
            bmp.push_back(rgba[at + 1]);
            bmp.push_back(rgba[at]);
        }
        for (uint32_t pad = static_cast<uint32_t>(width) * 3; pad < rowBytes; ++pad)
        {
            bmp.push_back(0);
        }
    }
    return bmp;
}

bool capturePath(const Options& options, std::string& path)
{
    path.clear();
    if (options.capture.empty())
    {
        return true;
    }
    if (isAbsolutePath(options.capture))
    {
        path = options.capture;
        return true;
    }
    std::string folder = options.userFolder;
    if (folder.empty())
    {
        const char* platformFolder = platform::userFolder(kUserOrganisation, kUserApplication);
        if (platformFolder == nullptr)
        {
            platform::log((std::string("The user's folder cannot be had: ") + platform::lastError()).c_str());
            return false;
        }
        folder = platformFolder;
    }
    else if (!platform::makeFolder(folder.c_str()))
    {
        platform::log((folder + ": the user's folder cannot be made (" + platform::lastError() + ")").c_str());
        return false;
    }
    path = pathIn(folder, options.capture);
    return true;
}

} // namespace reborn::app
