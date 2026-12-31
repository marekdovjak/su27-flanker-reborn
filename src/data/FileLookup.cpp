#include "data/FileLookup.h"

namespace reborn::data
{

FileLookup::Found FileLookup::find(std::string_view name) const
{
    for (const Library* library : slots_)
    {
        if (library == nullptr)
        {
            continue;
        }

        if (const std::optional<LibraryEntry> entry = library->find(name))
        {
            return {library, *entry};
        }
    }

    return {};
}

} // namespace reborn::data
