// A page of the menu drawn (render/ui, .claude/docs/ui.md "What is drawn"): boxes, a gradient, sloping ground, letters
// and the clip drawn into a target of the context and read back; more letters than their picture holds; what a renderer
// draws after them unchanged.
#include <doctest/doctest.h>

#include "gl/GlTestContext.h"
#include "render/classic/FramePresenter.h"
#include "render/ui/UiPainter.h"
#include "ui/Ui.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace gl = reborn::render::gl;
using namespace reborn::ui;
using reborn::render::ui::UiPainter;

namespace
{

struct Drawing
{
    const gl::Functions& f;
    gl::Target target{};
    int width;
    int height;
    std::vector<Shape> room = std::vector<Shape>(16384);
    Canvas canvas{room};
    std::unique_ptr<UiPainter> painter = std::make_unique<UiPainter>();

    Drawing(int w, int h) : f(*glTestContext()), width(w), height(h)
    {
        while (f.getError() != gl::kNoError)
        {
        }

        std::array<char, 1024> log{};
        const bool made = gl::makeTarget(f, target, w, h) && painter->create(f, log.data(), log.size());

        INFO(log.data());
        REQUIRE(made);
        begin();
    }

    ~Drawing()
    {
        painter->destroy();
        gl::deleteTarget(f, target);
        f.bindFramebuffer(gl::kFramebuffer, f.windowFramebuffer);
    }

    void begin()
    {
        canvas.begin(1.0f, 0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
    }

    std::vector<uint8_t> drawn()
    {
        f.bindFramebuffer(gl::kFramebuffer, target.framebuffer);
        f.viewport(0, 0, width, height);
        f.clearColor(0.0f, 0.0f, 0.0f, 1.0f);
        f.clear(gl::kColorBufferBit);
        painter->draw(canvas.shapes(), width, height);

        std::vector<uint8_t> rgba(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);

        f.pixelStorei(gl::kPackAlignment, 4);
        f.readPixels(0, 0, width, height, gl::kRgba, gl::kUnsignedByte, rgba.data());
        CHECK(f.getError() == gl::kNoError);

        return rgba;
    }

    int at(const std::vector<uint8_t>& rgba, int x, int y, int channel) const
    {
        return rgba[(static_cast<size_t>(height - 1 - y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4 +
                    static_cast<size_t>(channel)];
    }

    double sum(const std::vector<uint8_t>& rgba) const
    {
        double all = 0.0;

        for (size_t i = 0; i < rgba.size(); i += 4)
        {
            all += rgba[i] / 255.0;
        }

        return all;
    }
};

constexpr double kPi = 3.14159265358979;

} // namespace

TEST_CASE("ui painter: boxes, round corners, a border, a gradient, a slope, the clip")
{
    if (glTestContext() == nullptr)
    {
        return;
    }

    Drawing a(200, 100);

    a.canvas.box({20, 10, 60, 40}, kLight.with(0.5f));

    std::vector<uint8_t> rgba = a.drawn();

    CHECK(a.at(rgba, 20, 10, 0) == doctest::Approx(128).epsilon(0.01));
    CHECK(a.at(rgba, 79, 49, 0) == doctest::Approx(128).epsilon(0.01));
    CHECK(a.at(rgba, 19, 30, 0) == 0);
    CHECK(a.at(rgba, 80, 30, 0) == 0);
    CHECK(a.at(rgba, 50, 50, 0) == 0);
    CHECK(a.at(rgba, 50, 30, 3) == 255);

    a.begin();
    a.canvas.box({20, 10, 80, 80}, kLight, 40.0f);
    CHECK(a.sum(a.drawn()) == doctest::Approx(kPi * 1600.0).epsilon(0.005));
    a.begin();
    a.canvas.box({20, 10, 80, 80}, {0, 0, 0, 0}, 40.0f, kLight, 3.0f);
    CHECK(a.sum(a.drawn()) == doctest::Approx(kPi * (1600.0 - 37.0 * 37.0)).epsilon(0.01));

    a.begin();
    a.canvas.gradient({0, 0, 200, 100}, {0, 0, 0, 1}, kLight);
    rgba = a.drawn();
    CHECK(a.at(rgba, 100, 25, 0) == doctest::Approx(65).epsilon(0.03));
    CHECK(a.at(rgba, 100, 75, 0) == doctest::Approx(192).epsilon(0.03));

    a.begin();
    a.canvas.gradientAcross({0, 0, 200, 100}, kLight, kLight.with(0.0f));
    rgba = a.drawn();
    CHECK(a.at(rgba, 50, 25, 0) == doctest::Approx(192).epsilon(0.03));
    CHECK(a.at(rgba, 150, 75, 0) == doctest::Approx(64).epsilon(0.03));

    a.begin();
    a.canvas.slope(0, 60, 100, 20, 100, kLight);
    rgba = a.drawn();
    CHECK(a.sum(rgba) == doctest::Approx(100.0 * 60.0).epsilon(0.02)); // 40 high at the left, 80 at the right
    CHECK(a.at(rgba, 50, 35, 0) == 0);
    CHECK(a.at(rgba, 50, 45, 0) == 255);

    a.begin();

    const Box before = a.canvas.clip({30, 20, 10, 10});

    a.canvas.box({0, 0, 200, 100}, kLight);
    a.canvas.unclip(before);
    CHECK(a.sum(a.drawn()) == doctest::Approx(100.0).epsilon(0.001));
}

TEST_CASE("ui painter: letters where the pen puts them, cut at the clip, more than their picture holds")
{
    if (glTestContext() == nullptr)
    {
        return;
    }

    Drawing a(1280, 720);

    a.canvas.text(100, 100, "I", 60.0f, kLight, Weight::Bold);

    std::vector<uint8_t> rgba = a.drawn();
    const int middle = 100 + static_cast<int>(glyphAdvance(U'I') * 60.0f / 2.0f);

    CHECK(a.at(rgba, middle, 80, 0) == 255);
    CHECK(a.at(rgba, middle, 99, 0) == 255);
    CHECK(a.at(rgba, middle, 106, 0) == 0);
    CHECK(a.at(rgba, middle, 50, 0) == 0);

    const double whole = a.sum(rgba);

    // The same share of the pixels wherever between them it stands.
    for (const float x : {100.25f, 100.5f, 100.75f})
    {
        a.begin();
        a.canvas.text(x, 100, "I", 60.0f, kLight, Weight::Bold);
        CHECK(a.sum(a.drawn()) == doctest::Approx(whole).epsilon(0.01));
    }

    a.begin();

    const Box before = a.canvas.clip({0, 80, 1280, 100});

    a.canvas.text(100, 100, "I", 60.0f, kLight, Weight::Bold);
    a.canvas.unclip(before);

    const double cut = a.sum(a.drawn());

    CHECK(cut < whole * 0.7);
    CHECK(cut > whole * 0.3);

    // Letters of many sizes, more than the picture has room for: each is drawn all the same.
    a.begin();

    for (int i = 0; i < 24; ++i)
    {
        a.canvas.text(0, 60.0f + 28.0f * static_cast<float>(i), "ABCDEFGHIJKLMNOPQRSTUVWXYZ",
                      50.0f + static_cast<float>(i), kLight.with(0.5f));
    }

    const std::vector<uint8_t> once = a.drawn();

    CHECK(a.sum(once) > 10000.0);
    CHECK(a.drawn() == once);
}

TEST_CASE("ui painter: every element on one page")
{
    if (glTestContext() == nullptr)
    {
        return;
    }

    Drawing a(1280, 720);
    const auto ui = std::make_unique<Ui>(a.canvas);

    ui->setArea({1280, 720, 1.0f, 0, 0, 0, 0}, {0, 0, 1000, 680}, {0, 0, 1280, 720});

    std::array<char, 64> typed{'D', 'a', 'w', 'n'};
    size_t length = 4;
    size_t chosen = 1;
    size_t row = 2;
    size_t first = 0;
    size_t last = 0;
    bool on = true;
    float value = 0.6f;
    static constexpr std::array<std::string_view, 3> kTexts{"MODERN", "CLASSIC", "CLASSIC SMOOTH"};

    ui->focus("search");
    ui->begin({}, 0);
    a.canvas.gradient({0, 0, 1280, 720}, colour(0x2F5F8F), colour(0xB9D0DA));
    a.canvas.slope(0, 460, 640, 430, 720, colour(0x55706B));
    a.canvas.slope(640, 430, 1280, 470, 720, colour(0x55706B));
    ui->label(70, 88, "SU-27 FLANKER", 40, Weight::Bold);

    ButtonLook look;

    look.kind = ButtonKind::Go;
    look.align = Align::Left;
    look.size = 26;
    look.sub = "Dawn Patrol \u00B7 06:40 \u00B7 Su-27 \u00D7 2";
    ui->button("go", {70, 150, 400, 92}, "CONTINUE", look);
    look = {};
    look.align = Align::Left;
    look.size = 20;
    ui->button("missions", {70, 252, 400, 54}, "MISSIONS", look);
    look.kind = ButtonKind::Dim;
    ui->button("network", {70, 316, 400, 54}, "NETWORK GAME", look);
    look.kind = ButtonKind::Red;
    ui->button("delete", {70, 380, 400, 54}, "DELETE", look);
    ui->choice("picture", {520, 40, 480, 48}, kTexts, chosen);
    ui->toggle("full", {520, 100, 200, 48}, on);
    ui->slider("view", {520, 160, 300, 48}, value, 0.05f);
    ui->stepper("wind", {520, 220, 240, 48}, "5 m/s");
    ui->field("search", {860, 100, 396, 48}, typed, length, "Search");
    ui->panel({520, 290, 300, 400});
    ui->beginList("list", {526, 296, 288, 388}, 62, 40, row, first, last);

    for (size_t i = first; i < last; ++i)
    {
        ui->label(ui->row(i).x + 16, ui->row(i).y + 38, "Mission \u010Cerven\u00FD \u0160\u00EDp 12:30", 17);
    }

    ui->endList();
    ui->panel({860, 170, 396, 520});
    ui->longText("text", {884, 190, 356, 480},
                 "The quick brown fox jumps over the lazy dog. PACK MY BOX WITH FIVE DOZEN LIQUOR JUGS. 0123456789 "
                 "(1/2) [a-z] {x} <y> & @ # $ % ^ * + = ~ ` ' \" ! ? ; : , .\n\n\u00C1\u00C4\u010C\u010E\u00C9\u00CD"
                 "\u0139\u013D\u0147\u00D3\u00D4\u0154\u0160\u0164\u00DA\u00DD\u017D \u00E1\u00E4\u010D\u010F\u00E9"
                 "\u00ED\u013A\u013E\u0148\u00F3\u00F4\u0155\u0161\u0165\u00FA\u00FD\u017E \u0158\u0159\u016E\u016F"
                 "\u011A\u011B \u00DF \u0141\u00F3d\u017A \u20AC \u00A3 \u201CTake off,\u201D he said \u2013 it\u2019s "
                 "15 \u00B0C \u2026 \u2039 \u203A",
                 17, 26);
    ui->end();
    CHECK(a.canvas.leftOut() == 0);

    const std::vector<uint8_t> rgba = a.drawn();

    CHECK(a.at(rgba, 80, 160, 1) > a.at(rgba, 80, 160, 0)); // the green button

    // For a look at the elements: the folder named gets the page as a BMP.
    const char* const folder = reborn::platform::environment("REBORN_UI_PICTURES");

    if (folder != nullptr)
    {
        std::vector<uint8_t> bmp(54);

        const auto put = [&bmp](size_t at, uint32_t v)
        {
            for (size_t i = 0; i < 4; ++i)
            {
                bmp[at + i] = static_cast<uint8_t>(v >> (8 * i));
            }
        };

        bmp[0] = 'B';
        bmp[1] = 'M';
        put(2, static_cast<uint32_t>(54 + rgba.size()));
        put(10, 54);
        put(14, 40);
        put(18, static_cast<uint32_t>(a.width));
        put(22, static_cast<uint32_t>(a.height));
        bmp[26] = 1;
        bmp[28] = 32;

        for (size_t i = 0; i < rgba.size(); i += 4)
        {
            bmp.insert(bmp.end(), {rgba[i + 2], rgba[i + 1], rgba[i], 255});
        }

        std::FILE* file = nullptr;
        const std::string path = std::string(folder) + (a.f.es ? "/ui-es2.bmp" : "/ui.bmp");

#ifdef _WIN32
        fopen_s(&file, path.c_str(), "wb");
#else
        file = std::fopen(path.c_str(), "wb");
#endif

        REQUIRE(file != nullptr);
        std::fwrite(bmp.data(), 1, bmp.size(), file);
        std::fclose(file);
    }
}

TEST_CASE("ui painter: the picture drawn after it is the same")
{
    if (glTestContext() == nullptr)
    {
        return;
    }

    Drawing a(640, 480);
    reborn::render::classic::FramePresenter presenter;
    std::array<char, 1024> log{};

    REQUIRE(presenter.create(a.f, log.data(), log.size()));

    std::vector<uint8_t> indices(640 * 480);
    reborn::data::FramePalette palette{};

    for (size_t i = 0; i < indices.size(); ++i)
    {
        indices[i] = static_cast<uint8_t>(i * 7 + i / 640);
    }

    for (size_t i = 0; i < palette.size(); ++i)
    {
        palette[i] = {static_cast<uint8_t>(i), static_cast<uint8_t>(255 - i), 90};
    }

    presenter.setPalette(palette);
    presenter.setPicture(indices, 640, 480);

    std::vector<uint8_t> first(640 * 480 * 4);
    std::vector<uint8_t> second(first.size());

    REQUIRE(presenter.capture(first));
    a.canvas.box({100, 100, 300, 200}, kLight.with(0.5f), 20.0f);
    a.canvas.text(120, 200, "MISSIONS", 40.0f, kLight);
    CHECK(a.sum(a.drawn()) > 1000.0);
    REQUIRE(presenter.capture(second));
    CHECK(first == second);
    presenter.destroy();
}
