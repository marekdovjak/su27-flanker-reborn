#include "platform/sdl/HidAxes.h"

namespace reborn::platform
{

namespace
{
// The usage pages and usages of the USB's HID usage tables this reads.
constexpr uint32_t kPageDesktop = 0x01;
constexpr uint32_t kPageSimulation = 0x02;
constexpr uint32_t kUsageX = 0x30;
constexpr uint32_t kUsageTurnZ = 0x35;
constexpr uint32_t kUsageSlider = 0x36;
constexpr uint32_t kUsageWheel = 0x38;
// The simulation page's controls a system may give out as axes (the rudder, the throttle, the pedals, ...).
constexpr uint32_t kSimulationFirst = 0xB0;
constexpr uint32_t kSimulationLast = 0xCF;

constexpr uint32_t kMostFields = 4096; // of one item: more is no joystick's descriptor
constexpr size_t kMostUsages = 32;
constexpr size_t kMostPushed = 4;
constexpr size_t kMostSliders = 2;

// What the items of a descriptor keep until changed.
struct Kept
{
    uint32_t page = 0;
    int32_t lowest = 0;
    int32_t highest = 0;
    uint32_t highestUnsigned = 0;
    uint32_t bits = 0;
    uint32_t count = 0;
    uint8_t reportId = 0;
};

// What they keep until the next main item.
struct Named
{
    std::array<uint32_t, kMostUsages> usages{}; // the page in the upper half, 0: the kept one
    size_t count = 0;
    uint32_t first = 0;
    uint32_t last = 0;
    bool range = false;

    bool of(size_t field, uint32_t& usage) const
    {
        if (count > 0)
        {
            usage = usages[field < count ? field : count - 1];
            return true;
        }

        if (range)
        {
            usage = first + field <= last ? first + static_cast<uint32_t>(field) : last;
            return true;
        }

        return false;
    }
};

struct Found
{
    uint32_t usage = 0;
    HidAxis axis;
};
} // namespace

bool hidAxesOf(std::span<const uint8_t> descriptor, HidAxes& axes)
{
    axes = {};

    Kept kept;
    std::array<Kept, kMostPushed> pushed{};
    size_t pushedCount = 0;
    Named named;
    std::array<uint32_t, 256> bitsOf{}; // by the report's id: the input report's bits so far
    std::array<Found, HidAxes::kMost> found{};
    size_t foundCount = 0;

    for (size_t at = 0; at < descriptor.size();)
    {
        const uint8_t head = descriptor[at];

        if (head == 0xFE) // a long item: its size, its tag, its bytes
        {
            if (at + 2 >= descriptor.size())
            {
                return false;
            }

            at += size_t{3} + descriptor[at + 1];

            continue;
        }

        const size_t size = (head & 3) == 3 ? 4 : head & 3;
        const uint32_t type = (head >> 2) & 3;
        const uint32_t tag = head >> 4;

        if (at + 1 + size > descriptor.size())
        {
            return false;
        }

        uint32_t value = 0;

        for (size_t i = 0; i < size; ++i)
        {
            value |= uint32_t{descriptor[at + 1 + i]} << (8 * i);
        }

        const uint32_t signBit = size == 0 ? 0 : uint32_t{1} << (8 * size - 1);
        const int32_t valueSigned = size == 4 || (value & signBit) == 0
                                        ? static_cast<int32_t>(value)
                                        : static_cast<int32_t>(value) - static_cast<int32_t>(signBit) * 2;

        at += 1 + size;

        if (type == 1) // kept until changed
        {
            switch (tag)
            {
            case 0:
                kept.page = value;
                break;

            case 1:
                kept.lowest = valueSigned;
                break;

            case 2:
                kept.highest = valueSigned;
                kept.highestUnsigned = value;
                break;

            case 7:
                kept.bits = value;
                break;

            case 8:
                kept.reportId = static_cast<uint8_t>(value);
                break;

            case 9:
                kept.count = value;
                break;

            case 10:
                if (pushedCount == kMostPushed)
                {
                    return false;
                }

                pushed[pushedCount++] = kept;
                break;

            case 11:
                if (pushedCount == 0)
                {
                    return false;
                }

                kept = pushed[--pushedCount];
                break;

            default:
                break;
            }

            continue;
        }

        if (type == 2) // until the next main item
        {
            const uint32_t usage = size == 4 ? value : value & 0xFFFF;

            if (tag == 0 && named.count < kMostUsages)
            {
                named.usages[named.count++] = usage;
            }
            else if (tag == 1)
            {
                named.first = usage;
                named.range = true;
            }
            else if (tag == 2)
            {
                named.last = usage;
                named.range = true;
            }

            continue;
        }

        if (type != 0)
        {
            return false;
        }

        if (tag == 8) // an input: so many fields of so many bits
        {
            if (kept.count > kMostFields || kept.bits > kMostFields)
            {
                return false;
            }

            const bool data = (value & 1) == 0;
            const bool variable = (value & 2) != 0;

            for (uint32_t field = 0; data && variable && field < kept.count; ++field)
            {
                uint32_t usage = 0;

                if (!named.of(field, usage))
                {
                    break;
                }

                const uint32_t page = (usage >> 16) != 0 ? usage >> 16 : kept.page;

                usage &= 0xFFFF;

                if (page == kPageSimulation && usage >= kSimulationFirst && usage <= kSimulationLast)
                {
                    return false; // which axis the system makes of it is not written here
                }

                if (page != kPageDesktop || usage < kUsageX || usage > kUsageWheel)
                {
                    continue;
                }

                if (foundCount == HidAxes::kMost)
                {
                    return false;
                }

                Found& one = found[foundCount++];

                one.usage = usage;
                one.axis.reportId = kept.reportId;
                one.axis.bit = bitsOf[kept.reportId] + field * kept.bits;
                one.axis.bits = kept.bits;
                one.axis.lowest = kept.lowest;

                // (A highest written in too few bytes to hold it reads as below the lowest: meant without a sign.)
                one.axis.highest = kept.highest < kept.lowest && kept.highestUnsigned <= 0x7FFFFFFF
                                       ? static_cast<int32_t>(kept.highestUnsigned)
                                       : kept.highest;
                one.axis.known = one.axis.bits >= 1 && one.axis.bits <= 32 && one.axis.lowest < one.axis.highest;
            }

            bitsOf[kept.reportId] += kept.count * kept.bits;
        }

        named = {};
    }

    // X to the turn about Z, each once; then the sliders, the dials and the wheels as they come.
    for (uint32_t usage = kUsageX; usage <= kUsageTurnZ; ++usage)
    {
        bool had = false;

        for (size_t i = 0; i < foundCount; ++i)
        {
            if (found[i].usage != usage)
            {
                continue;
            }

            if (had)
            {
                return false;
            }

            had = true;
            axes.axes[axes.count++] = found[i].axis;
        }
    }

    size_t sliders = 0;

    for (size_t i = 0; i < foundCount; ++i)
    {
        sliders += found[i].usage >= kUsageSlider ? 1 : 0;
    }

    if (sliders > kMostSliders)
    {
        return false;
    }

    for (size_t i = 0; i < foundCount; ++i)
    {
        if (found[i].usage >= kUsageSlider)
        {
            HidAxis& axis = axes.axes[axes.count++];

            axis = found[i].axis;
            axis.known = axis.known && sliders == 1; // of two, which the system has first is not written here
        }
    }

    return true;
}

bool hidAxisValue(const HidAxis& axis, std::span<const uint8_t> report, int16_t& value)
{
    if (!axis.known || report.empty() || report[0] != axis.reportId)
    {
        return false;
    }

    const std::span<const uint8_t> fields = report.subspan(1);

    if ((uint64_t{axis.bit} + axis.bits + 7) / 8 > fields.size())
    {
        return false;
    }

    uint64_t raw = 0;

    for (uint32_t i = 0; i < axis.bits; ++i)
    {
        const uint32_t bit = axis.bit + i;

        raw |= uint64_t{(fields[bit / 8] >> (bit % 8)) & 1u} << i;
    }

    int64_t place = static_cast<int64_t>(raw);

    if (axis.lowest < 0 && (raw >> (axis.bits - 1)) != 0)
    {
        place -= int64_t{1} << axis.bits;
    }

    place = place < axis.lowest ? axis.lowest : place > axis.highest ? axis.highest : place;

    const int64_t range = int64_t{axis.highest} - axis.lowest;

    value = static_cast<int16_t>((place - axis.lowest) * 65535 / range - 32768);

    return true;
}

} // namespace reborn::platform
