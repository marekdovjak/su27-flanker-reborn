#include "platform/sdl/PathCase.h"

#include <SDL3/SDL.h>

namespace reborn::platform
{

namespace
{
bool isFolder(const std::string& path)
{
    SDL_PathInfo info{};

    return SDL_GetPathInfo(path.c_str(), &info) && info.type == SDL_PATHTYPE_DIRECTORY;
}

char small(char c)
{
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

bool sameInAnyCase(std::string_view a, std::string_view b)
{
    if (a.size() != b.size())
    {
        return false;
    }

    for (size_t i = 0; i < a.size(); ++i)
    {
        if (small(a[i]) != small(b[i]))
        {
            return false;
        }
    }

    return true;
}

struct Search
{
    std::string_view name;
    std::string found;
};

SDL_EnumerationResult SDLCALL entry(void* userdata, const char* /*folder*/, const char* name)
{
    Search& search = *static_cast<Search*>(userdata);

    if (search.name == name)
    {
        search.found = name;
        return SDL_ENUM_SUCCESS; // the same as written: no better one
    }

    if (sameInAnyCase(search.name, name))
    {
        search.found = name;
    }

    return SDL_ENUM_CONTINUE;
}
} // namespace

std::string pathInAnyCase(std::string_view path)
{
    // The longest folder that is there as written; empty: the current one.
    std::string found;
    size_t rest = 0;

    for (size_t slash = path.rfind('/'); slash != std::string_view::npos;
         slash = slash == 0 ? std::string_view::npos : path.rfind('/', slash - 1))
    {
        const std::string folder(path.substr(0, slash == 0 ? 1 : slash));

        if (isFolder(folder))
        {
            found = folder;
            rest = slash + 1;

            break;
        }
    }

    while (rest < path.size())
    {
        const size_t slash = path.find('/', rest);
        const size_t end = slash == std::string_view::npos ? path.size() : slash;

        if (end > rest)
        {
            Search search{path.substr(rest, end - rest), {}};

            if (search.name == "." || search.name == "..")
            {
                search.found = search.name;
            }
            else
            {
                SDL_EnumerateDirectory(found.empty() ? "." : found.c_str(), entry, &search);
            }

            if (search.found.empty())
            {
                return {};
            }

            if (!found.empty() && found.back() != '/')
            {
                found += '/';
            }

            found += search.found;
        }

        rest = end + 1;
    }

    return found;
}

} // namespace reborn::platform
