// The player's FSIM.LBB mapped into this process as its loader would map it (sections copied, relocations applied),
// so that a test can run the original's own routines (Windows x86 only; .claude/docs/verification.md "Unit tests").
// Nothing is run at load: no entry point, no imports.
#pragma once

#include <cstdint>
#include <string>

namespace reborn::test
{

// A call's result: eax, or the exception that stopped the routine (a division fault).
struct OriginalResult
{
    uint32_t eax;
    uint32_t exception; // 0, or EXCEPTION_INT_DIVIDE_BY_ZERO, EXCEPTION_INT_OVERFLOW, ...
};

class OriginalImage
{
public:
    OriginalImage() = default;
    OriginalImage(const OriginalImage&) = delete;
    OriginalImage& operator=(const OriginalImage&) = delete;
    ~OriginalImage();

    // Maps the file; false with the reason in error() when it cannot.
    bool load(const std::string& path);

    const std::string& error() const
    {
        return error_;
    }

    // The routine at an address of the image as the file names it (its preferred base included).
    const void* at(uint32_t address) const;
    // The image's bytes at an address, to set the globals a routine reads.
    uint8_t* bytesAt(uint32_t address);

    OriginalResult callRegisters(uint32_t address, uint32_t eax, uint32_t edx = 0, uint32_t ebx = 0,
                                 uint32_t ecx = 0) const;
    OriginalResult callStack(uint32_t address, const uint32_t* args, uint32_t count) const;
    // A member routine (thiscall): this in ecx, the arguments on the stack.
    OriginalResult callThis(uint32_t address, uint32_t self, const uint32_t* args = nullptr, uint32_t count = 0) const;

private:
    uint8_t* image_ = nullptr;
    uint32_t preferredBase_ = 0;
    std::string error_;
};

// The folder of the game given to CMake (REBORN_GAME_DIR); empty without it.
std::string gameFolder();

} // namespace reborn::test
