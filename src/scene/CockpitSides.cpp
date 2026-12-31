#include "scene/CockpitSides.h"

#include "data/Picture.h"

namespace reborn::scene
{

namespace
{
constexpr int32_t kMaxExtra = 0x3000; // far beyond any window: the clip stays within 16 bits

// A picture's box in the frame (right and bottom past it).
struct Box
{
    int32_t left = 0;
    int32_t top = 0;
    int32_t right = 0;
    int32_t bottom = 0;
};

// The picture of the bytes opened on the scratch's copy.
bool openPicture(std::span<const uint8_t> bytes, std::span<uint8_t> copy, data::Picture& picture)
{
    if (bytes.empty() || bytes.size() > copy.size())
    {
        return false;
    }

    for (size_t i = 0; i < bytes.size(); ++i)
    {
        copy[i] = bytes[i];
    }

    return picture.open(copy.first(bytes.size())) == data::PictureError::None;
}

Box boxOf(const data::Picture& picture, const OverlayState& state)
{
    const bool hot = picture.form() != data::PictureForm::Plain;
    Box box;

    box.left = int32_t{state.centreX} - (hot ? int32_t{picture.hotX()} : 0);
    box.top = int32_t{state.centreY} - (hot ? int32_t{picture.hotY()} : 0);
    box.right = box.left + int32_t{picture.width()};
    box.bottom = box.top + int32_t{picture.height()};

    return box;
}

// The box within the clip (the clip's corners inside); empty when it does not meet it.
Box within(const Box& box, const OverlayClip& clip)
{
    Box b = box;

    b.left = b.left < clip.x1 ? int32_t{clip.x1} : b.left;
    b.top = b.top < clip.y1 ? int32_t{clip.y1} : b.top;
    b.right = b.right > clip.x2 + 1 ? clip.x2 + 1 : b.right;
    b.bottom = b.bottom > clip.y2 + 1 ? clip.y2 + 1 : b.bottom;

    return b;
}

bool empty(const Box& box)
{
    return box.right <= box.left || box.bottom <= box.top;
}
} // namespace

OverlayClip widenedClip(const OverlayClip& clip, int32_t extra)
{
    extra = extra < 0 ? 0 : (extra > kMaxExtra ? kMaxExtra : extra);

    OverlayClip wide = clip;

    if (clip.x1 <= 0)
    {
        wide.x1 = static_cast<int16_t>(int32_t{clip.x1} - extra);
    }

    if (clip.x2 >= kFrameColumns - 1)
    {
        wide.x2 = static_cast<int16_t>(int32_t{clip.x2} + extra);
    }

    return wide;
}

bool composeCockpit(const CockpitRecord& record, const OverlayClip& clip, const CockpitScratch& scratch,
                    CockpitCanvas& canvas)
{
    canvas = CockpitCanvas{};

    if (!record.drawn)
    {
        return false;
    }

    // The region: the boxes of the pictures that meet the clip, within it.
    Box region;
    bool any = false;

    for (const std::span<const uint8_t> bytes : record.pictures)
    {
        data::Picture picture;

        if (bytes.empty())
        {
            continue;
        }

        if (!openPicture(bytes, scratch.bytes, picture))
        {
            return false;
        }

        const Box box = within(boxOf(picture, record.state), clip);

        if (empty(box))
        {
            continue;
        }

        if (!any)
        {
            region = box;
            any = true;

            continue;
        }

        region.left = box.left < region.left ? box.left : region.left;
        region.top = box.top < region.top ? box.top : region.top;
        region.right = box.right > region.right ? box.right : region.right;
        region.bottom = box.bottom > region.bottom ? box.bottom : region.bottom;
    }

    if (!any)
    {
        return false;
    }

    const int32_t width = region.right - region.left;
    const int32_t height = region.bottom - region.top;
    const size_t pixels = static_cast<size_t>(width) * static_cast<size_t>(height);

    if (pixels > scratch.indices.size() || pixels > scratch.drawn.size())
    {
        return false;
    }

    for (size_t i = 0; i < pixels; ++i)
    {
        scratch.indices[i] = 0;
        scratch.drawn[i] = 0;
    }

    // Each picture's pixels within the region, in the record's order.
    size_t count = 0;

    for (const std::span<const uint8_t> bytes : record.pictures)
    {
        data::Picture picture;

        if (bytes.empty())
        {
            continue;
        }

        if (!openPicture(bytes, scratch.bytes, picture))
        {
            return false;
        }

        const Box full = boxOf(picture, record.state);
        const Box box = within(full, clip);

        if (empty(box))
        {
            continue;
        }

        const int32_t pw = picture.width();
        const size_t size = static_cast<size_t>(pw) * picture.height();

        if (size > scratch.pixels.size() || size > scratch.mask.size() ||
            !picture.expand(scratch.pixels.first(size), scratch.mask.first(size)))
        {
            return false;
        }

        for (int32_t y = box.top; y < box.bottom; ++y)
        {
            const size_t from = static_cast<size_t>(y - full.top) * static_cast<size_t>(pw);
            const size_t to = static_cast<size_t>(y - region.top) * static_cast<size_t>(width);

            for (int32_t x = box.left; x < box.right; ++x)
            {
                const size_t source = from + static_cast<size_t>(x - full.left);

                if (scratch.mask[source] != 0)
                {
                    const size_t target = to + static_cast<size_t>(x - region.left);

                    scratch.indices[target] = scratch.pixels[source];
                    scratch.drawn[target] = 1;
                }
            }
        }

        ++count;
    }

    canvas.left = region.left;
    canvas.top = region.top;
    canvas.width = width;
    canvas.height = height;
    canvas.pictures = count;

    return true;
}

} // namespace reborn::scene
