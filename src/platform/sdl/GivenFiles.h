// The files the system gave the program, held until the program takes them (.claude/docs/platform.md "A file given by
// the system"): each system's own part puts them in, platform::nextGivenFile takes them out. From any thread.
#pragma once

#include "platform/Platform.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reborn::platform
{

struct HeldFile
{
    bool dropped = false;
    GivenState state = GivenState::Unreadable;
    uint32_t count = 1;
    std::string name;
    std::string error;
    std::vector<uint8_t> bytes;
};

// Whether a file dropped onto the window is wanted now.
void wantDrops(bool wanted);
bool dropsWanted();

// The file or folder at the path read now and held; the path is not kept.
void holdFileAt(const char* path, bool dropped);
// So many files are being read elsewhere (more, or with a minus fewer): what is held waits for them, so that files
// given together are taken together.
void countReading(int by);

} // namespace reborn::platform
