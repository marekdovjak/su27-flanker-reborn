#include "data/Debriefing.h"

#include <array>
#include <bit>

namespace reborn::data
{

namespace
{
constexpr std::array<uint8_t, 4> kVersion = {'F', 'M', '1', '0'}; // whatever version the flight's file has
constexpr uint16_t kEventsType = 0xE;
constexpr size_t kBeforeTitle = kVersion.size() + 2 + sizeof(MissionHeadRecord);

template <typename T>
std::span<const uint8_t> bytesOf(const T& value)
{
    return {reinterpret_cast<const uint8_t*>(&value), sizeof(T)};
}

// A file struct from its bytes.
template <typename T>
T recordAt(std::span<const uint8_t> file, size_t at)
{
    std::array<uint8_t, sizeof(T)> plain{};

    for (size_t i = 0; i < sizeof(T); ++i)
    {
        plain[i] = file[at + i];
    }

    return std::bit_cast<T>(plain);
}

uint16_t read16(std::span<const uint8_t> file, size_t at)
{
    return static_cast<uint16_t>(file[at] | (file[at + 1] << 8));
}

uint32_t read32(std::span<const uint8_t> file, size_t at)
{
    return static_cast<uint32_t>(read16(file, at)) | (static_cast<uint32_t>(read16(file, at + 2)) << 16);
}
} // namespace

bool writeDebriefing(TraceSink& sink, const MissionHeadRecord& head, std::string_view title,
                     std::span<const DebriefingEvent> events)
{
    const uint16_t headSize = sizeof(MissionHeadRecord);
    const uint16_t titleSize = static_cast<uint16_t>(title.size());

    // The length counts itself.
    const uint32_t eventsSize = static_cast<uint32_t>(4 + events.size() * sizeof(DebriefingEvent));

    return sink.write(kVersion) && sink.write(bytesOf(headSize)) && sink.write(bytesOf(head)) &&
           sink.write(bytesOf(titleSize)) && sink.write({reinterpret_cast<const uint8_t*>(title.data()), titleSize}) &&
           sink.write(bytesOf(kEventsType)) && sink.write(bytesOf(eventsSize)) &&
           sink.write({reinterpret_cast<const uint8_t*>(events.data()), events.size() * sizeof(DebriefingEvent)});
}

bool DebriefingReader::open(std::span<const uint8_t> file)
{
    *this = DebriefingReader();

    if (file.size() < kBeforeTitle + 2)
    {
        return false;
    }

    for (size_t i = 0; i < kVersion.size(); ++i)
    {
        if (file[i] != kVersion[i])
        {
            return false;
        }
    }

    const size_t titleSize = read16(file, kBeforeTitle);
    const size_t eventsAt = kBeforeTitle + 2 + titleSize; // their type and length

    if (read16(file, kVersion.size()) != sizeof(MissionHeadRecord) || file.size() < eventsAt + 6 ||
        read16(file, eventsAt) != kEventsType)
    {
        return false;
    }

    const size_t eventsSize = read32(file, eventsAt + 2);

    if (eventsSize < 4 || (eventsSize - 4) % sizeof(DebriefingEvent) != 0 || file.size() - eventsAt - 2 < eventsSize)
    {
        return false;
    }

    head_ = recordAt<MissionHeadRecord>(file, kVersion.size() + 2);
    title_ = {reinterpret_cast<const char*>(file.data()) + kBeforeTitle + 2, titleSize};
    events_ = file.subspan(eventsAt + 6, eventsSize - 4);
    size_ = eventsAt + 2 + eventsSize;

    return true;
}

DebriefingEvent DebriefingReader::event(size_t index) const
{
    return recordAt<DebriefingEvent>(events_, index * sizeof(DebriefingEvent));
}

} // namespace reborn::data
