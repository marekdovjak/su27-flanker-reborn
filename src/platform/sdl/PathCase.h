// The names of files in any case on a file system that tells capitals from small letters (.claude/docs/platform.md
// "The files' names in any case").
#pragma once

#include <string>
#include <string_view>

namespace reborn::platform
{

// The path of the file or folder that is there under this path's names in another case: the longest part that is there
// as written is kept, each name after it is looked for in its folder (letters A to Z alike in both cases, a name written
// the same first). Empty when none is there. The names apart by '/'.
std::string pathInAnyCase(std::string_view path);

} // namespace reborn::platform
