// The menu's elements (src/ui/Ui.h, .claude/docs/ui.md): each one by the mouse, a finger, the keys; the page's scale at
// the windows it is made for.
#include <doctest/doctest.h>

#include "ui/Ui.h"

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

using namespace reborn::ui;
using Kind = Input::Kind;

namespace
{

constexpr Box kLeast{0.0f, 0.0f, 1000.0f, 680.0f};
constexpr Box kUsual{0.0f, 0.0f, 1280.0f, 720.0f};

struct Page
{
    std::vector<Shape> room = std::vector<Shape>(4096);
    Canvas canvas{room};
    std::array<char, 8192> spoken{};
    std::unique_ptr<Ui> ui = std::make_unique<Ui>(canvas, spoken);
    std::function<void(Ui&)> build;
    uint64_t now = 1000;
    bool finger = false;

    explicit Page(std::function<void(Ui&)> page, const Area& area = {}) : build(std::move(page))
    {
        ui->setArea(area, kLeast, kUsual);
        send({});
    }
    void send(const Input& input)
    {
        ui->begin(input, now);
        build(*ui);
        ui->end();
        CHECK(canvas.leftOut() == 0);
    }
    void send(Kind kind)
    {
        Input input;
        input.kind = kind;
        send(input);
    }
    void go(Direction direction, bool shift = false)
    {
        Input input;
        input.kind = Kind::Go;
        input.direction = direction;
        input.shift = shift;
        send(input);
    }
    void point(Kind kind, float x, float y)
    {
        Input input;
        input.kind = kind;
        input.finger = finger;
        ui->toPixels(x, y, input.x, input.y);
        send(input);
    }
    void wheel(float x, float y, float notches)
    {
        Input input;
        input.kind = Kind::Wheel;
        input.amount = notches;
        ui->toPixels(x, y, input.x, input.y);
        send(input);
    }
    void press(float x, float y)
    {
        point(Kind::Move, x, y);
        point(Kind::Down, x, y);
        now += 60;
        point(Kind::Up, x, y);
    }
    void type(std::string_view text)
    {
        Input input;
        input.kind = Kind::Text;
        input.text = text;
        send(input);
    }
};

} // namespace

TEST_CASE("ui: a button by the mouse, let go beside it, by a finger, by the keys, one that cannot")
{
    int pressed = 0;
    int dim = 0;
    ButtonLook look;
    look.kind = ButtonKind::Dim;
    Page page(
        [&](Ui& ui)
        {
            pressed += ui.button("missions", {100, 100, 200, 54}, "MISSIONS") ? 1 : 0;
            dim += ui.button("network", {100, 164, 200, 54}, "NETWORK GAME", look) ? 1 : 0;
        });
    page.press(150, 120);
    CHECK(pressed == 1);
    page.point(Kind::Down, 150, 120);
    page.point(Kind::Move, 500, 120);
    page.point(Kind::Up, 500, 120);
    CHECK(pressed == 1); // thought better of it
    page.point(Kind::Up, 150, 120);
    CHECK(pressed == 1); // let go without a press
    page.finger = true;
    page.press(150, 120);
    CHECK(pressed == 2);
    page.press(150, 180);
    CHECK(dim == 0);
    page.ui->focus("missions");
    page.send(Kind::Press);
    CHECK(pressed == 3);
    page.send(Kind::Next); // the dim one is passed over
    CHECK(page.ui->focused("missions"));
    CHECK(page.ui->spoken() == "MISSIONS\nNETWORK GAME\n");
    Box place;
    CHECK(page.ui->find("missions", place));
    CHECK(place == Box{100, 100, 200, 54});
    CHECK_FALSE(page.ui->find("network", place));
    CHECK_FALSE(page.ui->find("nothing", place));
}

TEST_CASE("ui: nothing under a question is pressed")
{
    int pressed = 0;
    int yes = 0;
    Page page(
        [&](Ui& ui)
        {
            ui.enable(false);
            pressed += ui.button("under", {100, 100, 400, 300}, "UNDER") ? 1 : 0;
            ui.enable(true);
            yes += ui.button("yes", {150, 150, 100, 50}, "YES") ? 1 : 0;
        });
    page.press(180, 180);
    CHECK(yes == 1);
    page.press(400, 300);
    CHECK(pressed == 0);
    page.ui->focus("under");
    page.send(Kind::Press);
    CHECK(pressed == 0);
}

TEST_CASE("ui: the keys go to the nearest that way, Tab in the page's order")
{
    Page page(
        [](Ui& ui)
        {
            ui.button("a", {100, 100, 200, 50}, "A");
            ui.button("b", {100, 160, 200, 50}, "B");
            ui.button("c", {400, 160, 200, 50}, "C");
            ui.button("d", {400, 300, 200, 50}, "D");
        });
    page.go(Direction::Down); // the first press only shows where the keys are
    CHECK(page.ui->focused("a"));
    page.go(Direction::Down);
    CHECK(page.ui->focused("b"));
    page.go(Direction::Right);
    CHECK(page.ui->focused("c"));
    page.go(Direction::Down);
    CHECK(page.ui->focused("d"));
    page.go(Direction::Down); // nothing there
    CHECK(page.ui->focused("d"));
    page.go(Direction::Up);
    page.go(Direction::Left);
    CHECK(page.ui->focused("b"));
    page.send(Kind::Next);
    CHECK(page.ui->focused("c"));
    page.send(Kind::Previous);
    page.send(Kind::Previous);
    page.send(Kind::Previous);
    CHECK(page.ui->focused("d"));
}

TEST_CASE("ui: one of several, a switch, a slider, a number")
{
    size_t chosen = 7; // none of them
    bool on = false;
    float value = 0.5f;
    int number = 5;
    int changes = 0;
    static constexpr std::array<std::string_view, 3> kTexts{"LOW", "MEDIUM", "HIGH"};
    Page page(
        [&](Ui& ui)
        {
            changes += ui.choice("detail", {100, 100, 300, 48}, kTexts, chosen) ? 1 : 0;
            changes += ui.toggle("full", {100, 160, 300, 48}, on) ? 1 : 0;
            changes += ui.slider("view", {100, 220, 328, 48}, value, 0.05f) ? 1 : 0;
            const int32_t by = ui.stepper("wind", {100, 280, 200, 48}, "5");
            number += by;
            changes += by != 0 ? 1 : 0;
        });
    page.press(350, 120);
    CHECK(chosen == 2);
    page.press(350, 120);
    CHECK(changes == 1); // the same again is no change
    page.go(Direction::Left);
    CHECK(chosen == 1);
    page.go(Direction::Left);
    page.go(Direction::Left); // at its end the key looks for an element beside it
    CHECK(chosen == 0);
    CHECK(page.ui->focused("detail"));
    page.send(Kind::Press);
    CHECK(chosen == 1);

    page.press(150, 180);
    CHECK(on);
    page.send(Kind::Press);
    CHECK_FALSE(on);

    page.point(Kind::Down, 114 + 300 * 0.2f, 240);
    CHECK(value == doctest::Approx(0.2f));
    page.point(Kind::Move, 2000, 600); // held, it follows the pointer anywhere
    CHECK(value == 1.0f);
    page.point(Kind::Up, 2000, 600);
    page.point(Kind::Move, 114, 240);
    CHECK(value == 1.0f);
    page.go(Direction::Left);
    CHECK(value == doctest::Approx(0.95f));

    page.press(120, 300);
    CHECK(number == 4);
    page.press(280, 300);
    CHECK(number == 5);
    page.press(200, 300); // between them
    CHECK(number == 5);
    page.go(Direction::Right);
    CHECK(number == 6);
    page.point(Kind::Down, 280, 300);
    CHECK(page.ui->moving());
    for (int i = 0; i < 40; ++i) // held for 640 ms
    {
        page.now += 16;
        page.send({});
    }
    CHECK(number >= 9);
    const int held = number;
    page.point(Kind::Up, 280, 300);
    CHECK(number == held);
    CHECK_FALSE(page.ui->moving());
}

TEST_CASE("ui: a field of text: typed, moved in, selected, copied, full")
{
    std::array<char, 16> text{};
    size_t length = 0;
    int back = 0;
    Page page(
        [&](Ui& ui)
        {
            ui.field("search", {100, 100, 300, 48}, text, length, "Search");
            ui.button("fly", {100, 200, 300, 48}, "FLY");
            back += ui.back() ? 1 : 0;
        });
    const auto now = [&] { return std::string(text.data(), length); };
    CHECK(page.ui->spoken() == "Search\nFLY\n");
    page.type("x");
    CHECK(now().empty()); // not typed into yet
    Box place;
    float caret = 0.0f;
    CHECK_FALSE(page.ui->typing(place, caret));
    page.press(200, 120);
    CHECK(page.ui->typing(place, caret));
    CHECK(place.x == doctest::Approx(100.0f * page.ui->unit()));
    page.type("no\u010Dn\u00FD");
    CHECK(now() == "no\u010Dn\u00FD");
    page.send(Kind::Erase);
    CHECK(now() == "no\u010Dn");
    page.go(Direction::Left);
    page.go(Direction::Left);
    page.send(Kind::Delete);
    CHECK(now() == "non");
    page.type("\u010D\n");
    CHECK(now() == "no\u010D n"); // one line
    page.send(Kind::Home);
    page.go(Direction::Right, true);
    page.go(Direction::Right, true);
    page.send(Kind::Copy);
    CHECK(page.ui->takeCopied() == "no");
    CHECK(page.ui->takeCopied().empty());
    page.type("da");
    CHECK(now() == "da\u010D n");
    page.send(Kind::SelectAll);
    page.send(Kind::Cut);
    CHECK(now().empty());
    CHECK(page.ui->takeCopied() == "da\u010D n");
    page.type("0123456789abcdef");
    page.type("g");
    CHECK(now() == "0123456789abcdef"); // no room
    page.send(Kind::Back);              // the field first, then the page
    CHECK(back == 0);
    CHECK_FALSE(page.ui->typing(place, caret));
    page.send(Kind::Back);
    CHECK(back == 1);
    // Come to by a key it is all selected: what is typed replaces it.
    page.ui->focus("search");
    page.send({});
    page.type("new");
    CHECK(now() == "new");
    page.go(Direction::Down);
    CHECK(page.ui->focused("fly"));
}

TEST_CASE("ui: a list by the wheel, the keys, two presses, its bar")
{
    size_t chosen = 0;
    size_t first = 0;
    size_t last = 0;
    int activated = 0;
    int changes = 0;
    Page page(
        [&](Ui& ui)
        {
            ui.beginList("missions", {100, 100, 400, 600}, 60.0f, 221, chosen, first, last);
            for (size_t i = first; i < last; ++i)
            {
                ui.label(ui.row(i).x, ui.row(i).y + 30.0f, "row", 17.0f);
            }
            const Ui::ListResult result = ui.endList();
            activated += result.activated ? 1 : 0;
            changes += result.chosen ? 1 : 0;
        });
    CHECK(first == 0);
    CHECK(last <= 11); // only what is seen is drawn
    page.press(200, 100 + 60 * 3 + 5);
    CHECK(chosen == 3);
    CHECK(activated == 0);
    page.now += 100;
    page.press(200, 100 + 60 * 3 + 5);
    CHECK(activated == 1);
    page.now += 1000;
    page.press(200, 100 + 60 * 3 + 5);
    CHECK(activated == 1);
    page.wheel(200, 300, -3.0f);
    CHECK(first == 3);
    page.wheel(800, 300, -3.0f); // beside it
    CHECK(first == 3);
    page.send(Kind::End);
    CHECK(chosen == 220);
    CHECK(last == 221);
    page.send(Kind::Press);
    CHECK(activated == 2);
    page.send(Kind::PageUp);
    CHECK(chosen == 211);
    page.send(Kind::Home);
    page.go(Direction::Down);
    CHECK(chosen == 1);
    CHECK(first == 0);
    page.ui->show("missions", 100);
    page.send({});
    CHECK(first <= 99);
    CHECK(last > 100);
    page.ui->toStart("missions");
    page.send({});
    CHECK(first == 0);
    // The bar at the right side, taken by the mouse.
    changes = 0;
    page.point(Kind::Move, 497, 105);
    page.point(Kind::Down, 497, 105);
    page.point(Kind::Move, 497, 699);
    CHECK(last == 221);
    page.point(Kind::Up, 497, 699);
    CHECK(changes == 0);
}

TEST_CASE("ui: a list moved for a row begins with a whole row")
{
    size_t chosen = 0;
    size_t first = 0;
    size_t last = 0;
    float top = 0.0f; // of the first row drawn, from the list's top
    float bottom = 0.0f;
    Page page(
        [&](Ui& ui)
        {
            ui.beginList("missions", {100, 100, 400, 560}, 62.0f, 221, chosen, first, last);
            top = ui.row(first).y - 100.0f;
            bottom = ui.row(chosen).bottom() - 660.0f;
            ui.endList();
        });
    const auto whole = [&]
    {
        CHECK(top == doctest::Approx(0.0f).epsilon(0.001));
        CHECK(bottom <= 0.01f);
    };
    for (const size_t row : {size_t{100}, size_t{3}, size_t{57}, size_t{212}, size_t{220}})
    {
        chosen = row;
        page.ui->show("missions", row);
        page.send({});
        whole();
    }
    page.send(Kind::Home);
    for (int i = 0; i < 40; ++i)
    {
        page.go(Direction::Down);
        whole();
    }
    page.wheel(200, 300, -1.3f);
    page.go(Direction::Up);
    whole();
    page.send(Kind::End);
    CHECK(chosen == 220);
    whole();
}

TEST_CASE("ui: a list by a finger: a drag scrolls and chooses nothing, it runs on and stops")
{
    size_t chosen = 0;
    size_t first = 0;
    size_t last = 0;
    Page page(
        [&](Ui& ui)
        {
            ui.beginList("missions", {100, 100, 400, 600}, 60.0f, 221, chosen, first, last);
            ui.endList();
        });
    page.finger = true;
    page.point(Kind::Down, 200, 600);
    float y = 600.0f;
    for (int i = 0; i < 20; ++i)
    {
        page.now += 16;
        y -= 20.0f;
        page.point(Kind::Move, 200, y);
    }
    CHECK(chosen == 0);
    CHECK(first == 6); // 400 less the first step, which only made it a drag
    page.point(Kind::Up, 200, y);
    CHECK(chosen == 0);
    CHECK(page.ui->moving());
    const size_t let = first;
    int pictures = 0;
    while (page.ui->moving() && pictures < 1000)
    {
        page.now += 16;
        page.send({});
        ++pictures;
    }
    CHECK(first > let + 3);
    CHECK(pictures > 30);
    CHECK(pictures < 400);
    // A short touch chooses the row under it.
    page.press(200, 105);
    CHECK(chosen == first);
}

TEST_CASE("ui: a long text scrolls only when it is longer than its box")
{
    std::string text = "Short.";
    Page page([&](Ui& ui) { ui.longText("briefing", {100, 100, 300, 200}, text, 17.0f, 26.0f); });
    Box place;
    CHECK_FALSE(page.ui->find("briefing", place));
    const size_t few = page.canvas.shapes().size();
    for (int i = 0; i < 100; ++i)
    {
        text += " Take off, turn left and look for the target.";
    }
    page.send({});
    CHECK(page.ui->find("briefing", place));
    CHECK(page.canvas.shapes().size() > few);
    CHECK(page.canvas.shapes().size() < 700); // only what is seen
    const float before = page.canvas.shapes()[1].box.y;
    page.wheel(200, 200, -1.0f);
    CHECK(page.canvas.shapes()[1].box.y != before);
}

TEST_CASE("ui: the page's scale in the windows it is made for")
{
    struct Window
    {
        const char* name;
        Area area;
    };
    const std::array<Window, 6> windows{{
        {"PC 1280 x 720", {1280, 720, 1.0f, 0, 0, 0, 0}},
        {"PC 1920 x 1080", {1920, 1080, 1.0f, 0, 0, 0, 0}},
        {"PC 3840 x 2160 at 150 %", {3840, 2160, 1.5f, 0, 0, 0, 0}},
        {"PC 640 x 480", {640, 480, 1.0f, 0, 0, 0, 0}},
        {"an iPad", {2360, 1640, 2.0f, 0, 48, 0, 40}},
        {"wide 3440 x 1440", {3440, 1440, 1.0f, 0, 0, 0, 0}},
    }};
    for (const Window& window : windows)
    {
        CAPTURE(window.name);
        Page page([](Ui& ui) { ui.button("one", {0, 0, 100, Ui::kFinger}, "ONE"); }, window.area);
        const Ui& ui = *page.ui;
        CHECK(ui.width() >= kLeast.w - 0.01f);
        CHECK(ui.height() >= kLeast.h - 0.01f);
        // The layout fills what the system leaves.
        float x = 0.0f;
        float y = 0.0f;
        ui.toPixels(ui.width(), ui.height(), x, y);
        CHECK(x == doctest::Approx(window.area.width - window.area.right));
        CHECK(y == doctest::Approx(window.area.height - window.area.bottom));
        const Box whole = ui.window();
        CHECK(whole.h * ui.unit() == doctest::Approx(window.area.height));
    }
    // A finger's size holds on an iPad: a point of the layout is never less than a point of the screen.
    Page pad([](Ui&) {}, {2360, 1640, 2.0f, 0, 48, 0, 40});
    CHECK(pad.ui->unit() >= 2.0f);
}
