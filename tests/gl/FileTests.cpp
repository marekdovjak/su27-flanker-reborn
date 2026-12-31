// Files as the backend finds them (platform.md "The files' names in any case"): a name written in another case, on any
// file system; a folder's entries listed.
#include "platform/Platform.h"
#include "platform/sdl/PathCase.h"

#include <SDL3/SDL.h>
#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

namespace platform = reborn::platform;

namespace
{
// A folder of this test's own beside the program's work, away when it ends.
struct Folder
{
    std::string path = "file-tests";

    Folder()
    {
        REQUIRE(platform::makeFolder((path + "/Mission").c_str()));
        write("/Mission/T_One.MIS", "one");
        write("/Fsim.lbb", "fsim");
    }

    ~Folder()
    {
        for (const char* name : {"/Mission/T_One.MIS", "/Fsim.lbb", "/Mission", ""})
        {
            SDL_RemovePath((path + name).c_str());
        }
    }

    Folder(const Folder&) = delete;
    Folder& operator=(const Folder&) = delete;

    void write(const char* name, const std::string& text) const
    {
        platform::OutputFile file;

        REQUIRE(file.open((path + name).c_str()));
        REQUIRE(file.write(text.data(), text.size()));
        REQUIRE(file.close());
    }
};

std::string textOf(const std::string& path)
{
    platform::InputFile file;

    if (!file.open(path.c_str()))
    {
        return "not opened";
    }

    char text[16] = {};

    return std::string(text, file.read(text, sizeof text));
}
} // namespace

TEST_CASE("files: one deleted")
{
    const Folder folder;
    const std::string path = folder.path + "/Mission/\u010Dlen.TRK";

    folder.write("/Mission/\u010Dlen.TRK", "x");
    CHECK(textOf(path) == "x");
    CHECK(platform::removeFile(path.c_str()));
    CHECK(textOf(path) == "not opened");
}

TEST_CASE("files: opened by their names in any case")
{
    const Folder folder;

    CHECK(textOf(folder.path + "/Mission/T_One.MIS") == "one");
    CHECK(textOf(folder.path + "/MISSION/t_one.mis") == "one");
    CHECK(textOf(folder.path + "/FSIM.LBB") == "fsim");
    CHECK(textOf(folder.path + "/MISSION/t_two.mis") == "not opened");
    CHECK(std::string(platform::lastError()).find("t_two") == std::string::npos); // the reason only
}

TEST_CASE("files: the path in any case is the one that is there")
{
    const Folder folder;

    // A file system that does not tell the cases apart has a folder as it is written, and it stays so.
    SDL_PathInfo info{};
    const bool toldApart = !SDL_GetPathInfo("FILE-TESTS", &info);

    CAPTURE(toldApart);

    const auto found = [&](const std::string& path, std::string there)
    {
        std::string is = platform::pathInAnyCase(path);

        if (!toldApart)
        {
            for (std::string* text : {&is, &there})
            {
                std::transform(text->begin(), text->end(), text->begin(),
                               [](char c) { return static_cast<char>(SDL_tolower(c)); });
            }
        }

        CHECK(is == there);
    };

    found(folder.path + "/mission/T_ONE.mis", folder.path + "/Mission/T_One.MIS");
    found("FILE-TESTS//mission/T_ONE.mis", folder.path + (toldApart ? "/" : "//") + "Mission/T_One.MIS");
    found("./File-Tests/../file-TESTS/mission", "./file-tests/../file-tests/Mission");
    CHECK(platform::pathInAnyCase(folder.path + "/fsim.LBB") == folder.path + "/Fsim.lbb");
    CHECK(platform::pathInAnyCase(folder.path + "/mission/none.mis").empty());
    CHECK(platform::pathInAnyCase(folder.path + "/none/T_One.MIS").empty());
    CHECK(platform::pathInAnyCase("").empty());
}

TEST_CASE("files: a folder's entries, its folders told apart")
{
    const Folder folder;
    std::vector<std::string> names;
    const auto entry = [](void* user, const char* name, bool isFolder)
    { static_cast<std::vector<std::string>*>(user)->push_back((isFolder ? "[" : "") + std::string(name)); };

    REQUIRE(platform::listFolder(folder.path.c_str(), entry, &names));
    std::sort(names.begin(), names.end());
    CHECK(names == std::vector<std::string>{"Fsim.lbb", "[Mission"});
    CHECK_FALSE(platform::listFolder("file-tests/none", entry, &names));
}
