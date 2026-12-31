#include "data/FrameCompare.h"

#include "data/TraceCompare.h"

namespace reborn::data
{

namespace
{

bool sameSize(const FramePixels& a, const FramePixels& b)
{
    return a.width == b.width && a.height == b.height;
}

// An integer input's value, or nothing.
std::optional<int64_t> intInput(const FrameReader& frame, std::string_view name)
{
    const std::optional<FrameInput> input = frame.input(name);

    if (!input || !input->value.isInteger())
    {
        return std::nullopt;
    }

    return input->value.asInt();
}

// Gives the differences to the sink until it says stop.
class Giver
{
public:
    Giver(FrameDifferenceSink& sink, FrameComparison& result) : sink_(sink), result_(result) {}

    bool stopped() const
    {
        return stopped_;
    }

    void give(const FrameDifference& difference)
    {
        if (stopped_)
        {
            return;
        }

        ++result_.differences;
        stopped_ = !sink_.difference(difference);
    }

private:
    FrameDifferenceSink& sink_;
    FrameComparison& result_;
    bool stopped_ = false;
};

void compareProperties(const FrameReader& a, const FrameReader& b, Giver& giver)
{
    for (uint16_t i = 0; i < a.propertyCount() && !giver.stopped(); ++i)
    {
        const TraceProperty property = a.property(i);

        if (isTraceWriterProperty(property.key))
        {
            continue;
        }

        const std::optional<std::string_view> other = b.property(property.key);

        if (!other || *other != property.value)
        {
            FrameDifference d;

            d.kind = FrameDifferenceKind::Property;
            d.name = property.key;
            d.textA = property.value;
            d.hasB = other.has_value();
            d.textB = other.value_or(std::string_view());
            giver.give(d);
        }
    }

    for (uint16_t i = 0; i < b.propertyCount() && !giver.stopped(); ++i)
    {
        const TraceProperty property = b.property(i);

        if (!isTraceWriterProperty(property.key) && !a.property(property.key))
        {
            FrameDifference d;

            d.kind = FrameDifferenceKind::Property;
            d.name = property.key;
            d.hasA = false;
            d.textB = property.value;
            giver.give(d);
        }
    }
}

void compareInputs(const FrameReader& a, const FrameReader& b, const FrameReader* pair, FrameComparison& result,
                   Giver& giver)
{
    for (uint16_t i = 0; i < a.inputCount() && !giver.stopped(); ++i)
    {
        const FrameInput input = a.input(i);
        const std::optional<FrameInput> other = b.input(input.name);

        if (!other)
        {
            continue; // only in A: named by the tool, not compared
        }

        FrameDifference d;

        d.name = input.name;
        d.valueA = input.value;
        d.valueB = other->value;

        if (input.value.type != other->value.type || input.value.bytes.size() != other->value.bytes.size())
        {
            d.kind = FrameDifferenceKind::InputType;
            giver.give(d);

            continue;
        }

        if (pair != nullptr)
        {
            const std::optional<FrameInput> second = pair->input(input.name);

            if (second && !sameTraceValue(input.value, second->value))
            {
                ++result.inputsNoise;
                continue;
            }
        }

        ++result.inputsCompared;

        if (!sameTraceValue(input.value, other->value))
        {
            d.kind = FrameDifferenceKind::Input;
            giver.give(d);
        }
    }
}

// The fields of a record both kinds name, in A's order; with the pair's record, those A and the pair disagree on are
// noise. `point`: the points' fields.
void compareRecords(const FrameKind& kindA, std::span<const uint8_t> recordA, const FrameKind& kindB,
                    std::span<const uint8_t> recordB, const FrameKind* kindP, std::span<const uint8_t> recordP,
                    bool point, FrameDifference& d, FrameComparison& result, Giver& giver)
{
    const uint16_t count = point ? kindA.pointFieldCount : kindA.fieldCount;

    for (size_t f = 0; f < count && !giver.stopped(); ++f)
    {
        const TraceField fieldA = point ? kindA.pointField(f) : kindA.field(f);
        const std::optional<size_t> inB = point ? kindB.findPointField(fieldA.name) : kindB.findField(fieldA.name);

        if (!inB)
        {
            continue;
        }

        const TraceField fieldB = point ? kindB.pointField(*inB) : kindB.field(*inB);
        const TraceValue valueA = traceValue(fieldA, recordA);
        const TraceValue valueB = traceValue(fieldB, recordB);

        if (kindP != nullptr)
        {
            const std::optional<size_t> inP =
                point ? kindP->findPointField(fieldA.name) : kindP->findField(fieldA.name);

            if (inP)
            {
                const TraceField fieldP = point ? kindP->pointField(*inP) : kindP->field(*inP);

                if (!sameTraceValue(valueA, traceValue(fieldP, recordP)))
                {
                    ++result.valuesNoise;
                    continue;
                }
            }
        }

        ++result.itemValues;

        if (!sameTraceValue(valueA, valueB))
        {
            d.kind = point ? FrameDifferenceKind::PointField : FrameDifferenceKind::ItemField;
            d.name = fieldA.name;
            d.valueA = valueA;
            d.valueB = valueB;
            giver.give(d);
        }
    }
}

void compareItems(const FrameReader& a, const FrameReader& b, const FrameReader* pair, FrameComparison& result,
                  Giver& giver)
{
    result.itemsCompared = true;

    FrameItemCursor cursorA = a.items();
    FrameItemCursor cursorB = b.items();
    FrameItemCursor cursorP = pair != nullptr ? pair->items() : FrameItemCursor();
    FrameItem itemA;
    FrameItem itemB;
    FrameItem itemP;

    while (!giver.stopped() && cursorA.next(itemA) && cursorB.next(itemB))
    {
        const bool havePair = pair != nullptr && cursorP.next(itemP);

        ++result.items;

        const FrameKind& kindA = a.kind(itemA.kind);
        const FrameKind& kindB = b.kind(itemB.kind);
        const FrameKind* kindP = havePair ? &pair->kind(itemP.kind) : nullptr;

        if (pair != nullptr && (!havePair || kindP->name != kindA.name || itemP.pointCount != itemA.pointCount))
        {
            ++result.itemsNoise; // the two runs of the reference disagree on this item
            continue;
        }

        FrameDifference d;

        d.index = itemA.index;
        d.kindA = kindA.name;
        d.kindB = kindB.name;

        if (kindA.name != kindB.name)
        {
            d.kind = FrameDifferenceKind::ItemKind;
            giver.give(d);

            continue;
        }

        compareRecords(kindA, itemA.record, kindB, itemB.record, kindP, havePair ? itemP.record : itemA.record, false,
                       d, result, giver);

        if (itemA.pointCount != itemB.pointCount)
        {
            d.kind = FrameDifferenceKind::ItemPoints;
            d.countA = itemA.pointCount;
            d.countB = itemB.pointCount;
            giver.give(d);

            continue;
        }

        for (uint16_t p = 0; p < itemA.pointCount && !giver.stopped(); ++p)
        {
            d.point = p;
            compareRecords(kindA, itemA.point(p), kindB, itemB.point(p), kindP,
                           havePair ? itemP.point(p) : itemA.point(p), true, d, result, giver);
        }
    }

    const bool pairLength = pair != nullptr && pair->itemCount() != a.itemCount();

    if (!giver.stopped() && a.itemCount() != b.itemCount() && !pairLength)
    {
        FrameDifference d;

        d.kind = FrameDifferenceKind::ItemCount;
        d.countA = a.itemCount();
        d.countB = b.itemCount();
        d.index = a.itemCount() < b.itemCount() ? a.itemCount() : b.itemCount();
        giver.give(d);
    }
}

} // namespace

void frameMaskRect(std::span<uint8_t> mask, uint32_t width, uint32_t height, const FrameRect& rect, uint8_t value)
{
    if (mask.size() != static_cast<size_t>(width) * height)
    {
        return;
    }

    const int64_t left = rect.left < 0 ? 0 : rect.left;
    const int64_t top = rect.top < 0 ? 0 : rect.top;
    const int64_t right = rect.right >= static_cast<int64_t>(width) ? static_cast<int64_t>(width) - 1 : rect.right;
    const int64_t bottom = rect.bottom >= static_cast<int64_t>(height) ? static_cast<int64_t>(height) - 1 : rect.bottom;

    for (int64_t y = top; y <= bottom; ++y)
    {
        for (int64_t x = left; x <= right; ++x)
        {
            mask[static_cast<size_t>(y) * width + static_cast<size_t>(x)] = value;
        }
    }
}

std::optional<FrameRect> frameViewRect(const FrameReader& frame)
{
    const std::optional<int64_t> left = intInput(frame, "view.left");
    const std::optional<int64_t> top = intInput(frame, "view.top");
    const std::optional<int64_t> right = intInput(frame, "view.right");
    const std::optional<int64_t> bottom = intInput(frame, "view.bottom");

    if (!left || !top || !right || !bottom)
    {
        return std::nullopt;
    }

    const auto clamp = [](int64_t value)
    {
        return static_cast<int32_t>(value < INT32_MIN ? INT32_MIN : value > INT32_MAX ? INT32_MAX : value);
    };

    return FrameRect{clamp(*left), clamp(*top), clamp(*right), clamp(*bottom)};
}

FrameColourComparison compareFrameColours(const FramePixels& a, const FramePalette& colours, const BmpRgb& b,
                                          std::span<const uint8_t> mask, std::span<uint8_t> states)
{
    FrameColourComparison result;

    if (a.width != b.width || a.height != b.height)
    {
        result.sameSize = false;
        return result;
    }

    const size_t pixels = static_cast<size_t>(a.width) * a.height;
    const bool useMask = mask.size() == pixels;
    const bool useStates = states.size() == pixels;

    for (uint32_t y = 0; y < a.height; ++y)
    {
        for (uint32_t x = 0; x < a.width; ++x)
        {
            const size_t at = static_cast<size_t>(y) * a.width + x;
            FramePixelState state = FramePixelState::Same;

            if (useMask && mask[at] == 0)
            {
                state = FramePixelState::LeftOut;
                ++result.leftOut;
            }
            else
            {
                ++result.compared;

                const Rgb colourA = colours[a.at(x, y)];
                const Rgb colourB = b.at(x, y);

                if (colourA == colourB)
                {
                    ++result.agree;
                }
                else
                {
                    if (result.differ() == 1)
                    {
                        result.firstX = x;
                        result.firstY = y;
                        result.firstA = colourA;
                        result.firstB = colourB;
                    }

                    state = FramePixelState::Differs;
                }
            }

            if (useStates)
            {
                states[at] = static_cast<uint8_t>(state);
            }
        }
    }

    return result;
}

RgbPictureComparison compareRgbPictures(const BmpRgb& a, const BmpRgb& b, uint8_t within)
{
    RgbPictureComparison result;
    FrameColourComparison& colours = result.colours;

    if (a.width != b.width || a.height != b.height)
    {
        colours.sameSize = false;
        return result;
    }

    const auto apart = [](uint8_t x, uint8_t y) { return static_cast<uint8_t>(x > y ? x - y : y - x); };

    for (uint32_t y = 0; y < a.height; ++y)
    {
        for (uint32_t x = 0; x < a.width; ++x)
        {
            ++colours.compared;

            const Rgb colourA = a.at(x, y);
            const Rgb colourB = b.at(x, y);
            uint8_t most = apart(colourA.r, colourB.r);
            const uint8_t g = apart(colourA.g, colourB.g);
            const uint8_t blue = apart(colourA.b, colourB.b);

            most = g > most ? g : most;
            most = blue > most ? blue : most;
            result.largest = most > result.largest ? most : result.largest;

            if (most <= within)
            {
                ++colours.agree;
            }
            else if (colours.differ() == 1)
            {
                colours.firstX = x;
                colours.firstY = y;
                colours.firstA = colourA;
                colours.firstB = colourB;
            }
        }
    }

    return result;
}

FramePixelComparison compareFramePixels(const FramePixels& a, const FramePixels& b, const FramePixels* pair,
                                        std::span<const uint8_t> mask, std::span<uint8_t> states)
{
    FramePixelComparison result;

    if (!sameSize(a, b))
    {
        result.sameSize = false;
        return result;
    }

    const size_t pixels = static_cast<size_t>(a.width) * a.height;
    const bool useMask = mask.size() == pixels;
    const bool useStates = states.size() == pixels;
    const bool usePair = pair != nullptr && sameSize(a, *pair);

    for (uint32_t y = 0; y < a.height; ++y)
    {
        for (uint32_t x = 0; x < a.width; ++x)
        {
            const size_t at = static_cast<size_t>(y) * a.width + x;
            const uint8_t valueA = a.at(x, y);
            FramePixelState state = FramePixelState::Same;

            if (useMask && mask[at] == 0)
            {
                state = FramePixelState::LeftOut;
                ++result.leftOut;
            }
            else if (usePair && pair->at(x, y) != valueA)
            {
                state = FramePixelState::Noise;
                ++result.noise;
            }
            else
            {
                ++result.compared;

                const uint8_t valueB = b.at(x, y);

                if (valueA != valueB)
                {
                    if (result.differ == 0)
                    {
                        result.firstX = x;
                        result.firstY = y;
                        result.firstA = valueA;
                        result.firstB = valueB;
                    }

                    ++result.differ;
                    state = FramePixelState::Differs;
                }
            }

            if (useStates)
            {
                states[at] = static_cast<uint8_t>(state);
            }
        }
    }

    return result;
}

FrameComparison compareFrames(const FrameReader& a, const FrameReader& b, const FrameCompareOptions& options,
                              FrameDifferenceSink& sink)
{
    FrameComparison result;
    Giver giver(sink, result);
    const FrameReader* pair =
        options.pair != nullptr && options.pair->width() == a.width() && options.pair->height() == a.height()
            ? options.pair
            : nullptr;

    compareProperties(a, b, giver);

    const bool size = a.width() == b.width() && a.height() == b.height();

    if (!size)
    {
        FrameDifference d;

        d.kind = FrameDifferenceKind::Size;
        d.countA = a.width();
        d.countB = b.width();
        d.pointA = a.height();
        d.pointB = b.height();
        giver.give(d);
    }

    if (size && options.parts.frame)
    {
        result.frameCompared = true;
        result.frame = compareFramePixels(a.frame(), b.frame(), pair != nullptr ? &pair->frame() : nullptr,
                                          options.mask, options.frameStates);
    }

    if (size && options.parts.world && a.hasWorld() && b.hasWorld())
    {
        result.worldCompared = true;

        const FramePixels* pairWorld = pair != nullptr && pair->hasWorld() ? &pair->world() : nullptr;

        result.world = compareFramePixels(a.world(), b.world(), pairWorld, options.mask, options.worldStates);
    }

    if (options.parts.palette)
    {
        for (uint32_t i = 0; i < 256 && !giver.stopped(); ++i)
        {
            const uint8_t index = static_cast<uint8_t>(i);

            if (pair != nullptr && pair->colour(index) != a.colour(index))
            {
                ++result.coloursNoise;
                continue;
            }

            ++result.coloursCompared;

            if (a.colour(index) != b.colour(index))
            {
                FrameDifference d;

                d.kind = FrameDifferenceKind::Colour;
                d.index = i;
                d.colourA = a.colour(index);
                d.colourB = b.colour(index);
                giver.give(d);
            }
        }
    }

    if (options.parts.inputs && !giver.stopped())
    {
        compareInputs(a, b, pair, result, giver);
    }

    if (options.parts.items && a.hasItems() && b.hasItems() && !giver.stopped())
    {
        compareItems(a, b, pair != nullptr && pair->hasItems() ? pair : nullptr, result, giver);
    }

    return result;
}

} // namespace reborn::data
