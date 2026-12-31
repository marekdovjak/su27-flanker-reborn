// render/classic's picture placed in a window (src/render/classic/PicturePlace.h): the whole height or a whole
// factor, on wide, narrow and small areas, and the factor of the sharp scaling's first pass; every platform.
#include "render/classic/PicturePlace.h"

#include "unit/Test.h"

#include <cstdint>

using namespace reborn::render::classic;

namespace
{
bool placed(int32_t areaWidth, int32_t areaHeight, PictureFit fit, int32_t x, int32_t y, int32_t width, int32_t height)
{
    const PicturePlace place = picturePlace(areaWidth, areaHeight, 640, 480, fit);

    return place.x == x && place.y == y && place.width == width && place.height == height;
}

int32_t factorAt(int32_t areaWidth, int32_t areaHeight, int32_t mostTexels = 16384)
{
    return sharpFactor(picturePlace(areaWidth, areaHeight, 640, 480, PictureFit::Fill), 640, 480, mostTexels);
}
} // namespace

TEST_CASE("the picture's place: the whole height of a wide window")
{
    CHECK(placed(1920, 1080, PictureFit::Fill, 240, 0, 1440, 1080));
    CHECK(placed(2560, 1440, PictureFit::Fill, 320, 0, 1920, 1440));
    CHECK(placed(3840, 2160, PictureFit::Fill, 480, 0, 2880, 2160));
    CHECK(placed(1280, 720, PictureFit::Fill, 160, 0, 960, 720));
    CHECK(placed(640, 480, PictureFit::Fill, 0, 0, 640, 480));
}

TEST_CASE("the picture's place: by a whole factor")
{
    CHECK(placed(1920, 1080, PictureFit::Whole, 320, 60, 1280, 960));
    CHECK(placed(2560, 1440, PictureFit::Whole, 320, 0, 1920, 1440));
    CHECK(placed(3840, 2160, PictureFit::Whole, 640, 120, 2560, 1920));
    CHECK(placed(1280, 720, PictureFit::Whole, 320, 120, 640, 480));
    CHECK(placed(640, 480, PictureFit::Whole, 0, 0, 640, 480));
}

TEST_CASE("the picture's place: a narrow window, one smaller than the picture, none")
{
    CHECK(placed(800, 1000, PictureFit::Fill, 0, 200, 800, 600));
    CHECK(placed(800, 1000, PictureFit::Whole, 80, 260, 640, 480));

    // Smaller than the picture: the same either way.
    CHECK(placed(320, 200, PictureFit::Fill, 27, 0, 266, 200));
    CHECK(placed(320, 200, PictureFit::Whole, 27, 0, 266, 200));
    CHECK(placed(320, 600, PictureFit::Fill, 0, 180, 320, 240));
    CHECK(placed(0, 600, PictureFit::Fill, 0, 0, 0, 0));
    CHECK(placed(600, 0, PictureFit::Whole, 0, 0, 0, 0));
}

TEST_CASE("the sharp scaling's factor: none at a whole multiple, else the next whole one, within the texture's limit")
{
    CHECK(factorAt(640, 480) == 0);
    CHECK(factorAt(2560, 1440) == 0);
    CHECK(factorAt(0, 0) == 0);
    CHECK(factorAt(1280, 720) == 2);
    CHECK(factorAt(1920, 1080) == 3);
    CHECK(factorAt(3840, 2160) == 5);
    CHECK(factorAt(320, 200) == 1);

    // 5 x 640 = 3200 texels do not fit in 2048: 3 x 640 do.
    CHECK(factorAt(3840, 2160, 2048) == 3);
    CHECK(factorAt(3840, 2160, 512) == 1);
}
