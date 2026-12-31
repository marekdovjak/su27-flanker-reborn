#include "unit/fsimcode/OriginalImage.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <vector>

extern "C" uint32_t rebornCallRegisters(const void* routine, uint32_t eaxIn, uint32_t edxIn, uint32_t ebxIn,
                                        uint32_t ecxIn);
extern "C" uint32_t rebornCallStack(const void* routine, const uint32_t* args, uint32_t count);
extern "C" uint32_t rebornCallThis(const void* routine, uint32_t self, const uint32_t* args, uint32_t count);

namespace reborn::test
{

namespace
{
uint32_t read32(const std::vector<uint8_t>& bytes, size_t offset)
{
    uint32_t value = 0;

    std::memcpy(&value, bytes.data() + offset, 4);

    return value;
}

uint16_t read16(const std::vector<uint8_t>& bytes, size_t offset)
{
    uint16_t value = 0;

    std::memcpy(&value, bytes.data() + offset, 2);

    return value;
}

// The calls in functions of their own: structured exception handling cannot share a function with objects to unwind.
OriginalResult guardedRegisters(const void* routine, uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ecx)
{
    __try
    {
        return {rebornCallRegisters(routine, eax, edx, ebx, ecx), 0};
    }

    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return {0, GetExceptionCode()};
    }
}

OriginalResult guardedStack(const void* routine, const uint32_t* args, uint32_t count)
{
    __try
    {
        return {rebornCallStack(routine, args, count), 0};
    }

    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return {0, GetExceptionCode()};
    }
}

OriginalResult guardedThis(const void* routine, uint32_t self, const uint32_t* args, uint32_t count)
{
    __try
    {
        return {rebornCallThis(routine, self, args, count), 0};
    }

    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return {0, GetExceptionCode()};
    }
}
} // namespace

OriginalImage::~OriginalImage()
{
    if (image_ != nullptr)
    {
        VirtualFree(image_, 0, MEM_RELEASE);
    }
}

bool OriginalImage::load(const std::string& path)
{
    std::FILE* file = nullptr;

    if (fopen_s(&file, path.c_str(), "rb") != 0 || file == nullptr)
    {
        error_ = path + ": cannot be opened";
        return false;
    }

    std::vector<uint8_t> bytes;
    uint8_t buffer[65536];
    size_t got = 0;

    while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0)
    {
        bytes.insert(bytes.end(), buffer, buffer + got);
    }

    std::fclose(file);

    if (bytes.size() < 0x40 || read16(bytes, 0) != 0x5A4D)
    {
        error_ = path + ": not a PE file";
        return false;
    }

    const size_t pe = read32(bytes, 0x3C);
    const size_t optional = pe + 24;
    const uint16_t sections = read16(bytes, pe + 6);
    const uint16_t optionalSize = read16(bytes, pe + 20);

    preferredBase_ = read32(bytes, optional + 28);

    const uint32_t imageSize = read32(bytes, optional + 56);
    const uint32_t headersSize = read32(bytes, optional + 60);
    const uint32_t relocations = read32(bytes, optional + 96 + 5 * 8);
    const uint32_t relocationsSize = read32(bytes, optional + 96 + 5 * 8 + 4);

    image_ = static_cast<uint8_t*>(VirtualAlloc(nullptr, imageSize, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));

    if (image_ == nullptr)
    {
        error_ = "no memory for the image";
        return false;
    }

    std::memcpy(image_, bytes.data(), headersSize);

    for (uint16_t i = 0; i < sections; ++i)
    {
        const size_t header = optional + optionalSize + i * 40;
        const uint32_t virtualSize = read32(bytes, header + 8);
        const uint32_t address = read32(bytes, header + 12);
        const uint32_t rawSize = read32(bytes, header + 16);
        const uint32_t rawOffset = read32(bytes, header + 20);
        const uint32_t copied = rawSize < virtualSize ? rawSize : virtualSize;

        std::memcpy(image_ + address, bytes.data() + rawOffset, copied);
    }

    // The relocations: every 32-bit absolute address moved by the difference of the bases.
    const uint32_t delta = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(image_)) - preferredBase_;

    for (uint32_t block = 0; block < relocationsSize;)
    {
        const uint8_t* entry = image_ + relocations + block;
        uint32_t page = 0;
        uint32_t blockSize = 0;

        std::memcpy(&page, entry, 4);
        std::memcpy(&blockSize, entry + 4, 4);

        if (blockSize < 8)
        {
            break;
        }

        for (uint32_t i = 8; i + 2 <= blockSize; i += 2)
        {
            uint16_t item = 0;

            std::memcpy(&item, entry + i, 2);

            if ((item >> 12) == IMAGE_REL_BASED_HIGHLOW)
            {
                uint8_t* target = image_ + page + (item & 0xFFF);
                uint32_t value = 0;

                std::memcpy(&value, target, 4);
                value += delta;
                std::memcpy(target, &value, 4);
            }
        }

        block += blockSize;
    }

    FlushInstructionCache(GetCurrentProcess(), image_, imageSize);

    return true;
}

const void* OriginalImage::at(uint32_t address) const
{
    return image_ + (address - preferredBase_);
}

uint8_t* OriginalImage::bytesAt(uint32_t address)
{
    return image_ + (address - preferredBase_);
}

OriginalResult OriginalImage::callRegisters(uint32_t address, uint32_t eax, uint32_t edx, uint32_t ebx,
                                            uint32_t ecx) const
{
    return guardedRegisters(at(address), eax, edx, ebx, ecx);
}

OriginalResult OriginalImage::callStack(uint32_t address, const uint32_t* args, uint32_t count) const
{
    return guardedStack(at(address), args, count);
}

OriginalResult OriginalImage::callThis(uint32_t address, uint32_t self, const uint32_t* args, uint32_t count) const
{
    return guardedThis(at(address), self, args, count);
}

std::string gameFolder()
{
#ifdef REBORN_GAME_DIR_STRING
    return REBORN_GAME_DIR_STRING;
#else
    return {};
#endif
}

} // namespace reborn::test
