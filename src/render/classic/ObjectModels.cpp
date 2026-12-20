#include "render/classic/ObjectModels.h"

#include "data/FileLookup.h"

namespace reborn::render::classic
{

namespace
{
// A data file found as the original's loader finds it: a library's file read into `into`, or the game folder's.
bool fetch(const data::FileLookup& lookup, sim::GameFiles& files, std::string_view name, std::span<uint8_t> into,
           std::span<const uint8_t>& bytes, bool& damaged)
{
    damaged = false;
    const data::FileLookup::Found found = lookup.find(name);
    if (found.library == nullptr)
    {
        bytes = files.file(name);
        return !bytes.empty();
    }
    if (found.entry.size > into.size() || found.library->read(found.entry, into.first(found.entry.size)) !=
                                              data::LibraryRead::Ok)
    {
        damaged = true;
        return false;
    }
    bytes = into.first(found.entry.size);
    return true;
}

// The kinds' lookup: each model found is copied into the arena, in the order of the list's records (kind 1 on).
class ArenaShapes final : public data::ShapeLookup
{
public:
    ArenaShapes(const data::FileLookup& lookup, sim::GameFiles& files, std::span<uint8_t> arena,
                std::array<std::span<const uint8_t>, data::kObjectKinds>& bytes)
        : lookup_(lookup), files_(files), arena_(arena), bytes_(bytes)
    {
    }

    Result find(std::string_view fileName, uint8_t& byte7) override
    {
        ++kind_;
        std::span<const uint8_t> found;
        bool damaged = false;
        if (!fetch(lookup_, files_, fileName, arena_.subspan(used_), found, damaged))
        {
            full_ = full_ || damaged;
            return damaged ? Result::Damaged : Result::Missing;
        }
        if (found.size() < 8)
        {
            return Result::Damaged;
        }
        if (found.data() != arena_.data() + used_)
        {
            // The game folder's file: copied into the arena too.
            if (found.size() > arena_.size() - used_)
            {
                full_ = true;
                return Result::Damaged;
            }
            for (size_t i = 0; i < found.size(); ++i)
            {
                arena_[used_ + i] = found[i];
            }
        }
        byte7 = found[7];
        if (kind_ < bytes_.size())
        {
            bytes_[kind_] = arena_.subspan(used_, found.size());
        }
        used_ += found.size();
        return Result::Found;
    }

    size_t used() const
    {
        return used_;
    }
    bool full() const
    {
        return full_;
    }

private:
    const data::FileLookup& lookup_;
    sim::GameFiles& files_;
    std::span<uint8_t> arena_;
    std::array<std::span<const uint8_t>, data::kObjectKinds>& bytes_;
    size_t kind_ = 0;
    size_t used_ = 0;
    bool full_ = false;
};
} // namespace

ObjectModelsResult loadObjectModels(sim::GameFiles& files, const sim::GameData& game, std::span<uint8_t> arena,
                                    ObjectModels& out)
{
    ObjectModelsResult result;
    out.trig = &game.trig;
    out.present = {};
    data::FileLookup lookup;
    lookup.setSlot(data::FileLookup::kMapSlot, &game.shapeLibrary);
    lookup.setSlot(data::FileLookup::kFsSlot, &game.fsLibrary);

    // The list's bytes at the arena's end for the while (the models fill it from its start).
    const data::FileLookup::Found listFound = lookup.find(data::kShapeListName);
    std::span<const uint8_t> list;
    if (listFound.library == nullptr)
    {
        list = files.file(data::kShapeListName);
    }
    else if (listFound.entry.size <= arena.size())
    {
        const std::span<uint8_t> room = arena.last(listFound.entry.size);
        if (listFound.library->read(listFound.entry, room) == data::LibraryRead::Ok)
        {
            list = room;
        }
    }
    if (list.empty())
    {
        result.error = ObjectModelsError::NoShapeList;
        return result;
    }
    // The models fill the arena from its start, short of the list at its end.
    const size_t room = list.data() == arena.data() + (arena.size() - list.size()) ? arena.size() - list.size()
                                                                                     : arena.size();
    std::array<std::span<const uint8_t>, data::kObjectKinds> bytes{};
    ArenaShapes shapes(lookup, files, arena.first(room), bytes);
    const data::ObjectKindsResult kinds = data::readObjectKinds(list, shapes, out.kinds);
    result.bytes = shapes.used();
    if (shapes.full())
    {
        result.error = ObjectModelsError::ArenaFull;
        return result;
    }
    if (kinds.error != data::ObjectKindsError::None)
    {
        result.error = ObjectModelsError::ShapeList;
        return result;
    }
    for (size_t kind = 1; kind < data::kObjectKinds; ++kind)
    {
        if (!out.kinds[kind].hasShape || bytes[kind].empty())
        {
            continue;
        }
        if (out.models[kind].open(bytes[kind]) == data::ModelError::None)
        {
            out.present[kind] = true;
            ++result.kept;
        }
        else if (result.refused++ == 0)
        {
            result.firstRefused = kind;
        }
    }
    return result;
}

} // namespace reborn::render::classic
