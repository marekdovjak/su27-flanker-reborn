#include "app/NumpadByAlt.h"

namespace reborn::app
{

namespace
{
constexpr uint16_t kExtended = 0x100;
constexpr uint16_t kAlt = 0x38;
constexpr uint16_t kLeftShift = 0x2A;
constexpr uint16_t kRightShift = 0x36;

uint8_t altBit(uint16_t place)
{
    return place == kAlt ? 1 : place == (kExtended | kAlt) ? 2 : 0;
}
} // namespace

uint16_t NumpadByAlt::numpadPlace(uint16_t place)
{
    // 1..9 and 0 of the top row.
    static constexpr uint8_t kDigits[10] = {0x4F, 0x50, 0x51, 0x4B, 0x4C, 0x4D, 0x47, 0x48, 0x49, 0x52};

    if (place >= 0x02 && place <= 0x0B)
    {
        return kDigits[place - 0x02];
    }

    switch (place)
    {
    case kExtended | 0x48: // the arrows: up, down, left, right
        return 0x48;
    case kExtended | 0x50:
        return 0x50;
    case kExtended | 0x4B:
        return 0x4B;
    case kExtended | 0x4D:
        return 0x4D;
    case 0x0D: // =
        return 0x4E;
    case 0x0C: // -
        return 0x4A;
    case 0x35: // /
        return kExtended | 0x35;
    case 0x34: // .
        return 0x53;
    case 0x19: // P
        return 0x37;
    default:
        return 0;
    }
}

uint16_t NumpadByAlt::throttlePlace(uint16_t place)
{
    return place == 0x13 ? 0x4E : place == 0x20 ? 0x4A : 0; // R, D
}

NumpadByAlt::Given NumpadByAlt::pressed(uint16_t place)
{
    const uint8_t alt = altBit(place);

    if (alt != 0)
    {
        alts_ = static_cast<uint8_t>(alts_ | alt);
        return {place, false};
    }

    for (size_t i = 0; i < count_; ++i)
    {
        if (held_[i].place == place)
        {
            return {held_[i].given, held_[i].given != place || alts_ != 0}; // its repeat
        }
    }

    const uint16_t numpad = alts_ != 0 ? numpadPlace(place) : throttlePlace(place);

    // The Shifts keep the window's own rule (one's letting go lets both go), and so does a system's key.
    if (place == kLeftShift || place == kRightShift || (alts_ != 0 && numpad == 0) || count_ == kKeys)
    {
        return {place, false};
    }

    const uint16_t given = numpad != 0 ? numpad : place;

    held_[count_++] = {place, given};

    return {given, numpad != 0};
}

NumpadByAlt::Given NumpadByAlt::released(uint16_t place)
{
    const uint8_t alt = altBit(place);

    if (alt != 0)
    {
        alts_ = static_cast<uint8_t>(alts_ & ~alt);
        return {place, false};
    }

    for (size_t i = 0; i < count_; ++i)
    {
        if (held_[i].place == place)
        {
            const uint16_t given = held_[i].given;

            held_[i] = held_[--count_];

            return {given, given != place || alts_ != 0};
        }
    }

    return {place, false};
}

void NumpadByAlt::clear()
{
    count_ = 0;
    alts_ = 0;
}

} // namespace reborn::app
