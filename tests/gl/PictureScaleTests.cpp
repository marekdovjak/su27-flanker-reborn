// The classic pictures scaled into a window (.claude/docs/render-classic.md "The frame presenter"): the frame presenter
// (classic flat) and the smooth renderer draw into a target that stands for a window of any size (the window's
// framebuffer, 0, is turned to it), read back: filling the height every pixel of the picture keeps its colour in its
// middle and none is wider than another by more than a part of the filter's edge; a whole multiple is the nearest
// picture itself.
#include <doctest/doctest.h>

#include "gl/GlTestContext.h"
#include "render/classic/FramePresenter.h"
#include "render/classic/SmoothPicture.h"
#include "render/classic/SmoothRenderer.h"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace classic = reborn::render::classic;
namespace data = reborn::data;
namespace gl = reborn::render::gl;
using classic::PictureFit;

namespace
{

constexpr int kWide = 640;
constexpr int kHigh = 480;

gl::GLuint windowFramebuffer = 0;
void(REBORN_GL_API* realBindFramebuffer)(gl::GLenum target, gl::GLuint framebuffer) = nullptr;

void REBORN_GL_API bindWindowOrFramebuffer(gl::GLenum target, gl::GLuint framebuffer)
{
    realBindFramebuffer(target, framebuffer == 0 ? windowFramebuffer : framebuffer);
}

// The context's functions with a target in the window's place.
struct TestWindow
{
    gl::Functions f;
    gl::Target target{};
    int width = 0;
    int height = 0;
    bool made = false;

    TestWindow(int w, int h) : width(w), height(h)
    {
        if (glTestContext() == nullptr)
        {
            return;
        }

        f = *glTestContext();

        while (f.getError() != gl::kNoError)
        {
        }

        realBindFramebuffer = f.bindFramebuffer;
        made = gl::makeTarget(f, target, w, h);
        windowFramebuffer = target.framebuffer;
        f.bindFramebuffer = &bindWindowOrFramebuffer;
        f.bindFramebuffer(gl::kFramebuffer, 0);
        f.disable(gl::kDepthTest);
        f.disable(gl::kBlend);
        f.disable(gl::kScissorTest);
        f.disable(gl::kCullFace);
    }

    ~TestWindow()
    {
        if (made)
        {
            f.bindFramebuffer = realBindFramebuffer;
            gl::deleteTarget(f, target);
            f.bindFramebuffer(gl::kFramebuffer, 0);
        }

        windowFramebuffer = 0;
    }

    TestWindow(const TestWindow&) = delete;
    TestWindow& operator=(const TestWindow&) = delete;

    std::vector<uint8_t> read() const
    {
        std::vector<uint8_t> rgba(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);

        f.pixelStorei(gl::kPackAlignment, 4);
        f.readPixels(0, 0, width, height, gl::kRgba, gl::kUnsignedByte, rgba.data());

        return rgba;
    }
};

// The largest difference of a channel between the pixel (x, y) of `a` and (u, v) of `b`, both from the bottom left.
int difference(const std::vector<uint8_t>& a, int aWidth, int x, int y, const std::vector<uint8_t>& b, int bWidth,
               int u, int v)
{
    int most = 0;

    for (size_t c = 0; c < 3; ++c)
    {
        const int p = a[(static_cast<size_t>(y) * static_cast<size_t>(aWidth) + static_cast<size_t>(x)) * 4 + c];
        const int q = b[(static_cast<size_t>(v) * static_cast<size_t>(bWidth) + static_cast<size_t>(u)) * 4 + c];
        const int d = std::abs(p - q);

        most = d > most ? d : most;
    }

    return most;
}

// How many of the picture's pixels do not show their exact colour in the window's pixel under their middle.
int wrongMiddles(const std::vector<uint8_t>& picture, const std::vector<uint8_t>& window, const TestWindow& w,
                 PictureFit fit)
{
    const classic::PicturePlace place = classic::picturePlace(w.width, w.height, kWide, kHigh, fit);
    const int bottom = (w.height - place.height) / 2;
    int wrong = 0;

    for (int y = 0; y < kHigh; ++y)
    {
        for (int x = 0; x < kWide; ++x)
        {
            const int u = place.x + (2 * x + 1) * place.width / (2 * kWide);
            const int v = bottom + (2 * y + 1) * place.height / (2 * kHigh);

            wrong += difference(picture, kWide, x, y, window, w.width, u, v) != 0 ? 1 : 0;
        }
    }

    return wrong;
}

// The pixels outside the picture's place that are not the bars' grey (0.1).
int wrongBars(const std::vector<uint8_t>& window, const TestWindow& w, PictureFit fit)
{
    const classic::PicturePlace place = classic::picturePlace(w.width, w.height, kWide, kHigh, fit);
    const int bottom = (w.height - place.height) / 2;
    int wrong = 0;

    for (int y = 0; y < w.height; ++y)
    {
        for (int x = 0; x < w.width; ++x)
        {
            if (x >= place.x && x < place.x + place.width && y >= bottom && y < bottom + place.height)
            {
                continue;
            }

            const uint8_t red =
                window[(static_cast<size_t>(y) * static_cast<size_t>(w.width) + static_cast<size_t>(x)) * 4];

            wrong += red < 25 || red > 26 ? 1 : 0;
        }
    }

    return wrong;
}

struct Presenter
{
    classic::FramePresenter presenter;
    std::vector<uint8_t> indices = std::vector<uint8_t>(static_cast<size_t>(kWide) * kHigh);
    std::vector<uint8_t> picture = std::vector<uint8_t>(static_cast<size_t>(kWide) * kHigh * 4);

    ~Presenter()
    {
        presenter.destroy();
    }

    // Every pixel of another colour than its neighbours.
    bool make(const gl::Functions& f)
    {
        char log[1024] = {};
        const bool made = presenter.create(f, log, sizeof log);

        INFO(log);

        data::FramePalette palette{};

        for (size_t i = 0; i < palette.size(); ++i)
        {
            palette[i] =
                data::Rgb{static_cast<uint8_t>(i), static_cast<uint8_t>(255 - i), static_cast<uint8_t>((i * 7) & 0xFF)};
        }

        presenter.setPalette(palette);

        for (size_t i = 0; i < indices.size(); ++i)
        {
            const size_t x = i % kWide;
            const size_t y = i / kWide;

            indices[i] = static_cast<uint8_t>(x * 97 + y * 57);
        }

        presenter.setPicture(indices, kWide, kHigh);

        return made && presenter.capture(picture);
    }
};

// Columns (or rows) of black and white by turns: the width in the window's pixels each has, a pixel of the filter's
// edge counted by its share. The least and the most over the picture.
struct Widths
{
    double least = 1e9;
    double most = 0.0;
};

Widths widths(Presenter& p, TestWindow& w, bool rows)
{
    data::FramePalette palette{};

    palette[1] = data::Rgb{255, 255, 255};
    p.presenter.setPalette(palette);

    for (size_t i = 0; i < p.indices.size(); ++i)
    {
        p.indices[i] = static_cast<uint8_t>((rows ? i / kWide : i % kWide) & 1);
    }

    p.presenter.setPicture(p.indices, kWide, kHigh);
    p.presenter.draw(w.width, w.height, PictureFit::Fill);

    const std::vector<uint8_t> window = w.read();
    const classic::PicturePlace place = classic::picturePlace(w.width, w.height, kWide, kHigh, PictureFit::Fill);
    const int count = rows ? kHigh : kWide;
    const int length = rows ? place.height : place.width;
    std::vector<double> sums(static_cast<size_t>(count), 0.0);

    for (int i = 0; i < length; ++i)
    {
        const int x = rows ? w.width / 2 : place.x + i;
        const int y = rows ? place.y + place.height - 1 - i : w.height / 2; // the rows from the top
        const double white =
            window[(static_cast<size_t>(y) * static_cast<size_t>(w.width) + static_cast<size_t>(x)) * 4] / 255.0;

        // Between the middles of `low` and the next: their two shares.
        const double at = (i + 0.5) * count / length - 0.5;
        const int low = at < 0.0 ? 0 : static_cast<int>(at);
        const double ofLow = (low & 1) != 0 ? white : 1.0 - white;

        sums[static_cast<size_t>(low)] += ofLow;

        if (low + 1 < count)
        {
            sums[static_cast<size_t>(low) + 1] += 1.0 - ofLow;
        }
    }

    Widths result;

    for (const double sum : sums)
    {
        result.least = sum < result.least ? sum : result.least;
        result.most = sum > result.most ? sum : result.most;
    }

    return result;
}

} // namespace

TEST_CASE("classic picture scaled: the whole height, every pixel's middle its exact colour")
{
    for (const std::array<int, 2>& size : {std::array{1920, 1080}, std::array{1280, 720}, std::array{3840, 2160}})
    {
        CAPTURE(size[0]);

        TestWindow w(size[0], size[1]);

        REQUIRE(w.made);

        Presenter p;

        REQUIRE(p.make(w.f));
        p.presenter.draw(w.width, w.height, PictureFit::Fill);

        const std::vector<uint8_t> window = w.read();

        CHECK(wrongMiddles(p.picture, window, w, PictureFit::Fill) == 0);
        CHECK(wrongBars(window, w, PictureFit::Fill) == 0);
        CHECK(w.f.getError() == gl::kNoError);
    }
}

TEST_CASE("classic picture scaled: no column and no row wider than another by more than a part of a pixel")
{
    for (const std::array<int, 2>& size : {std::array{1920, 1080}, std::array{1280, 720}, std::array{3840, 2160}})
    {
        CAPTURE(size[0]);

        TestWindow w(size[0], size[1]);

        REQUIRE(w.made);

        Presenter p;

        REQUIRE(p.make(w.f));

        const double factor = size[1] / 480.0;

        for (const bool rows : {false, true})
        {
            CAPTURE(rows);

            const Widths found = widths(p, w, rows);

            MESSAGE(std::to_string(size[1]) << (rows ? ": the rows " : ": the columns ") << std::to_string(found.least)
                                            << " to " << std::to_string(found.most));

            // By the nearest pixel alone they are a whole pixel apart (2 and 3 at 1080).
            CHECK(found.least > factor - 0.3);
            CHECK(found.most < factor + 0.3);
        }
    }
}

TEST_CASE("classic picture scaled: a whole multiple is the nearest picture exactly, either way")
{
    TestWindow w(2560, 1440);

    REQUIRE(w.made);

    Presenter p;

    REQUIRE(p.make(w.f));
    p.presenter.draw(w.width, w.height, PictureFit::Whole);

    const std::vector<uint8_t> whole = w.read();

    p.presenter.draw(w.width, w.height, PictureFit::Fill);

    const std::vector<uint8_t> fill = w.read();
    const bool same = whole == fill; // the pictures themselves would be the failure's message

    CHECK(same);

    int wrong = 0;

    for (int y = 0; y < 1440; ++y)
    {
        for (int x = 0; x < 1920; ++x)
        {
            wrong += difference(p.picture, kWide, x / 3, y / 3, fill, w.width, 320 + x, y) != 0 ? 1 : 0;
        }
    }

    CHECK(wrong == 0);
}

TEST_CASE("classic picture scaled: by a whole factor in a window of 1080 rows, bars all round")
{
    TestWindow w(1920, 1080);

    REQUIRE(w.made);

    Presenter p;

    REQUIRE(p.make(w.f));
    p.presenter.draw(w.width, w.height, PictureFit::Whole);

    const std::vector<uint8_t> window = w.read();
    int wrong = 0;

    for (int y = 0; y < 960; ++y)
    {
        for (int x = 0; x < 1280; ++x)
        {
            wrong += difference(p.picture, kWide, x / 2, y / 2, window, w.width, 320 + x, 60 + y) != 0 ? 1 : 0;
        }
    }

    CHECK(wrong == 0);
    CHECK(wrongBars(window, w, PictureFit::Whole) == 0);
}

TEST_CASE("classic picture scaled: half its size, each pixel the mean of its four")
{
    TestWindow w(320, 240);

    REQUIRE(w.made);

    Presenter p;

    REQUIRE(p.make(w.f));
    p.presenter.draw(w.width, w.height, PictureFit::Fill);

    const std::vector<uint8_t> window = w.read();
    int wrong = 0;

    for (size_t y = 0; y < 240; ++y)
    {
        for (size_t x = 0; x < 320; ++x)
        {
            for (size_t c = 0; c < 3; ++c)
            {
                const auto at = [&](size_t i, size_t j) { return int{p.picture[(j * kWide + i) * 4 + c]}; };
                const int mean =
                    (at(2 * x, 2 * y) + at(2 * x + 1, 2 * y) + at(2 * x, 2 * y + 1) + at(2 * x + 1, 2 * y + 1) + 2) / 4;

                wrong += std::abs(mean - int{window[(y * 320 + x) * 4 + c]}) > 2 ? 1 : 0;
            }
        }
    }

    CHECK(wrong == 0);
}

TEST_CASE("classic smooth's picture scaled as classic flat's")
{
    TestWindow w(1920, 1080);

    REQUIRE(w.made);

    std::vector<classic::SmoothVertex> vertices(4096);
    std::vector<classic::SmoothCommand> commands(256);
    std::vector<classic::SmoothDriver::PicturePoint> points(16);
    std::vector<uint8_t> scratch(16);
    data::FramePalette palette{};

    for (size_t i = 0; i < palette.size(); ++i)
    {
        palette[i] = data::Rgb{static_cast<uint8_t>(i), static_cast<uint8_t>(255 - i), static_cast<uint8_t>(i / 2)};
    }

    classic::SmoothDriver driver;

    driver.setStorage(points, scratch);

    classic::SmoothPicture picture;

    picture.setStorage(vertices, commands);
    picture.begin(palette, 0, driver);

    // Triangles over one another, so their edges cross the pixels every way.
    for (int i = 0; i < 40; ++i)
    {
        const auto place = [](int v) { return static_cast<int16_t>(v); };
        const std::array<classic::Corner, 3> corners{classic::Corner{place(-300 + i * 13), place(-200 + i * 3)},
                                                     classic::Corner{place(290 - i * 5), place(-220 + i * 11)},
                                                     classic::Corner{place(-100 + i * 7), place(230 - i * 9)}};
        classic::Primitive p;

        p.kind = classic::PrimitiveKind::Polygon;
        p.centreX = 320;
        p.centreY = 240;
        p.colour = static_cast<uint8_t>(20 + i * 5);
        p.points = corners;
        picture.add(p);
    }

    classic::SmoothRenderer renderer;
    char log[1024] = {};

    REQUIRE(renderer.create(w.f, log, sizeof log));
    renderer.draw(picture);

    std::vector<uint8_t> own(static_cast<size_t>(kWide) * kHigh * 4);

    REQUIRE(renderer.capture(own));

    for (const PictureFit fit : {PictureFit::Fill, PictureFit::Whole})
    {
        renderer.present(w.width, w.height, fit);

        const std::vector<uint8_t> window = w.read();

        CHECK(wrongMiddles(own, window, w, fit) == 0);
        CHECK(wrongBars(window, w, fit) == 0);
    }

    CHECK(w.f.getError() == gl::kNoError);
    renderer.destroy();
}
