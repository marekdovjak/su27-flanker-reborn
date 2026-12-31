#include "app/NoonLight.h"

#include "data/FsimTables.h"
#include "data/TimeOfDay.h"

#include <array>
#include <optional>
#include <vector>

namespace reborn::app
{

Noon readNoon(const data::Library& library, std::span<const uint8_t> fsim, const data::GamePalette& palette)
{
    Noon noon;

    noon.palette = palette;

    const std::optional<data::TimeOfDayTables> tables = data::readTimeOfDayTables(fsim);
    const std::optional<data::TrigTableData> trig = data::readTrigTables(fsim);

    if (!tables || !trig)
    {
        return noon;
    }

    std::array<data::TimeKeyRecord, data::kTimeKeys> keys{};

    for (size_t i = 0; i < keys.size(); ++i)
    {
        const std::optional<data::LibraryEntry> entry = library.find(data::timeKeyName(tables->keys[i]));
        std::vector<uint8_t> file(entry ? entry->size : 0);

        if (!entry || library.read(*entry, file) != data::LibraryRead::Ok)
        {
            return noon;
        }

        const std::optional<data::TimeKeyRecord> key = data::readTimeKey(file);

        if (!key)
        {
            return noon;
        }

        keys[i] = *key;
    }

    noon.palette = sim::paletteAt(palette, *tables, keys.data(), *trig, sim::kNoonSteps);

    sim::TimeOfDay time;

    time.setData(&*tables, keys.data(), &*trig, {});
    time.start();
    time.refresh(sim::kNoonSteps);
    noon.light = time.state;

    return noon;
}

} // namespace reborn::app
