// The program's paths and whole files, read and written through the platform (.claude/docs/app.md "Files").
#pragma once

#include "app/CommandLine.h"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reborn::app
{

// A name in a folder, with the folder's own separator (a path written with backslashes stays so in the messages).
std::string pathIn(const std::string& folder, std::string_view name);

// A path that names its place from a root: "/x", "\x", "C:\x", "C:/x", "\\server\x".
bool isAbsolutePath(std::string_view path);

// The whole file; false with the reason (the path and the system's words) in error.
bool readWholeFile(const std::string& path, std::vector<uint8_t>& bytes, std::string& error);

// The bytes as the whole file, made or emptied; false with the reason in error.
bool writeWholeFile(const std::string& path, std::span<const uint8_t> bytes, std::string& error);

// The user's folder (platform.md "The user's folder"): --user's, made when missing, else the platform's; false when
// it cannot be had (logged).
bool userFolder(const Options& options, std::string& folder);

} // namespace reborn::app
