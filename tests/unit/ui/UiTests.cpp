// The menu's elements (src/ui/Ui.h, .claude/docs/ui.md): each one by the mouse, a finger, the keys; the page's scale at
// the windows it is made for.
#include "ui/Font.h"
#include "ui/TextArea.h"
#include "ui/Ui.h"

#include "unit/TestStd.h"

#include <array>
#include <string_view>

using namespace reborn::ui;
namespace test = reborn::test;
using Kind = Input::Kind;

namespace
{

constexpr Box kLeast{0.0f, 0.0f, 1000.0f, 680.0f};
constexpr Box kUsual{0.0f, 0.0f, 1280.0f, 720.0f};

struct Page
{
    test::Vector<Shape> room = test::Vector<Shape>(4096);
    Canvas canvas{room};
    std::array<char, 8192> spoken{};
    test::UniquePtr<Ui> ui = test::make_unique<Ui>(canvas, spoken);
    test::Function<void(Ui&)> build;
    uint64_t now = 1000;
    bool finger = false;

    explicit Page(test::Function<void(Ui&)> page, const Area& area = {}) : build(std::move(page))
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
        input.scroll = notches;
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
    CHECK(value == test::Approx(0.2f));
    page.point(Kind::Move, 2000, 600); // held, it follows the pointer anywhere
    CHECK(value == 1.0f);
    page.point(Kind::Up, 2000, 600);
    page.point(Kind::Move, 114, 240);
    CHECK(value == 1.0f);
    page.go(Direction::Left);
    CHECK(value == test::Approx(0.95f));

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

TEST_CASE("ui: larger letters in the same boxes: the small ones grow the most, a choice's parts as wide as their words")
{
    size_t chosen = 1;
    constexpr std::array<std::string_view, 3> kTexts{"OFF", "AS IN THE GAME", "ON"};
    float wide = 0.0f;

    Page page(
        [&](Ui& ui)
        {
            wide = ui.label(100, 60, "Volume", 13.0f);
            ui.choice("mirrors", {100, 100, 300, 48}, kTexts, chosen, 13.0f);
        });

    page.send({});
    CHECK(page.ui->letters(17.0f) == 17.0f);
    CHECK(page.ui->lines(17.0f, 26.0f) == 26.0f);

    const float usual = wide;

    page.press(210, 120); // a third each
    CHECK(chosen == 1);
    page.press(190, 120);
    CHECK(chosen == 0);

    page.ui->setLargeLetters(true);
    page.send({});
    CHECK(wide > usual * 1.5f);
    CHECK(page.ui->letters(13.0f) / 13.0f > page.ui->letters(26.0f) / 26.0f);
    CHECK(page.ui->letters(26.0f) > 26.0f);
    CHECK(page.ui->lines(17.0f, 26.0f) > 26.0f);
    CHECK(page.ui->lines(17.0f, 60.0f) == 60.0f);
    page.press(190, 120); // the long words have more than a third of the box
    CHECK(chosen == 1);
    page.press(120, 120);
    CHECK(chosen == 0);
    page.press(390, 120);
    CHECK(chosen == 2);
}

TEST_CASE("ui: a number held down goes on faster and faster")
{
    int number = 0;
    Page page([&](Ui& ui) { number += ui.stepper("wind", {100, 280, 200, 48}, "5"); });
    std::array<int, 3> after{};

    page.point(Kind::Down, 280, 300);

    for (int second = 0; second < 6; ++second)
    {
        const int before = number;

        for (int i = 0; i < 60; ++i)
        {
            page.now += 17;
            page.send({});
        }

        after[static_cast<size_t>(second) / 2] = number - before;
    }

    page.point(Kind::Up, 280, 300);
    CHECK(after[0] >= 12);
    CHECK(after[1] >= 25);
    CHECK(after[2] >= 58); // at every picture
}

TEST_CASE("ui: a number in hand: larger steps, written, held to its ends, let go")
{
    int number = 50;
    int other = 7;
    int larger = 0;
    int back = 0;

    Page page(
        [&](Ui& ui)
        {
            std::array<char, 12> text{};
            int rest = number < 0 ? -number : number;
            size_t at = text.size();

            do
            {
                text[--at] = static_cast<char>('0' + rest % 10);
                rest /= 10;
            } while (rest != 0);

            // Above the one that is written in, so built before it.
            const Ui::NumberResult above = ui.number("above", {100, 20, 246, 48}, "7", 0, 90);
            const Ui::NumberResult put =
                ui.number("height", {100, 100, 246, 48}, {&text[at], text.size() - at}, -40, 200);

            other = above.typed ? above.value : other + above.by;
            number = put.typed ? put.value : number + put.by * (put.large ? 100 : 1);
            larger += put.large ? 1 : 0;
            CHECK(put.any() == (put.by != 0 || put.typed));
            back += ui.back() ? 1 : 0;
        });

    const auto tap = [&page](float x) { page.press(x, 120); };
    constexpr float kMinus = 120;
    constexpr float kMiddle = 222;
    constexpr float kPlus = 330;
    Box place;
    float caret = 0.0f;

    tap(kPlus);
    CHECK(number == 51);
    CHECK_FALSE(page.ui->typing(place, caret));
    tap(kMiddle);
    CHECK(number == 51);
    CHECK(page.ui->typing(place, caret));
    tap(kPlus);
    CHECK(number == 151);
    page.go(Direction::Left);
    CHECK(number == 51);
    CHECK(larger == 2);
    tap(kMiddle); // let go
    tap(kMinus);
    CHECK(number == 50);
    CHECK(larger == 2);

    // Written: taken by Enter, by a press elsewhere, by going on with the keys, by − and +.
    tap(kMiddle);
    page.type("1");
    page.type("20");
    page.send({});
    CHECK(number == 50);
    CHECK(page.ui->spoken() == "7\n120_\n");
    page.send(Kind::Erase);
    page.send(Kind::Press);
    CHECK(number == 12);
    CHECK_FALSE(page.ui->typing(place, caret));
    page.type("34"); // the one the keys are at
    page.press(500, 500);
    CHECK(number == 34);
    tap(kMiddle);
    page.type("-5");
    page.go(Direction::Up);
    page.send({});
    CHECK(number == -5);
    tap(kMiddle);
    page.type("60");
    tap(kPlus);
    CHECK(number == 160);

    // Out of range: the nearest it may be; nothing and a sign alone are no number.
    page.type("5555");
    page.send(Kind::Press);
    CHECK(number == 200);
    tap(kMiddle);
    page.type("-99");
    page.send(Kind::Press);
    CHECK(number == -40);
    tap(kMiddle);
    page.type("-");
    page.send(Kind::Press);
    CHECK(number == -40);

    // Escape lets it go as it was, and is not the page's.
    tap(kMiddle);
    page.type("77");
    page.send(Kind::Back);
    CHECK(number == -40);
    CHECK(back == 0);
    page.send(Kind::Back);
    CHECK(back == 1);

    // Another number, built before it, is pressed.
    tap(kMiddle);
    page.type("88");
    page.press(222, 40);
    CHECK(number == 88);
    CHECK(other == 7);

    // By a finger the system's keyboard stays away.
    page.finger = true;
    tap(kMiddle);
    CHECK_FALSE(page.ui->typing(place, caret));
    tap(kPlus);
    CHECK(number == 188);
}

TEST_CASE("ui: a time of day: its parts pressed, turned, written, by Enter")
{
    int32_t time = 12 * 3600;
    int changes = 0;
    bool seconds = true;
    int back = 0;

    Page page(
        [&](Ui& ui)
        {
            // The ends 48 wide, each part 50 of the middle.
            const Ui::ClockResult put = ui.clock("comes", {100, 100, 246, 48}, time, seconds, 60);
            CHECK((put.by == 0 || put.typed < 0));
            changes += put.by != 0 || put.typed >= 0 ? 1 : 0;
            time = put.typed >= 0 ? put.typed : (time + put.by + 86400) % 86400;
            ui.button("fly", {100, 200, 300, 48}, "FLY");
            back += ui.back() ? 1 : 0;
        });

    const auto at = [](int32_t hour, int32_t minute, int32_t second) { return hour * 3600 + minute * 60 + second; };
    const auto tap = [&page](float x) { page.press(x, 120); };
    constexpr float kMinus = 120;
    constexpr float kHours = 170;
    constexpr float kMinutes = 222;
    constexpr float kSeconds = 272;
    constexpr float kPlus = 330;

    CHECK(page.ui->spoken() == "12:00:00\nFLY\n");

    // None in hand: the usual step. Then each by its own.
    tap(kPlus);
    CHECK(time == at(12, 1, 0));

    Box place;
    float caret = 0.0f;

    CHECK_FALSE(page.ui->typing(place, caret)); // the page's own keys stay
    tap(kHours);
    CHECK(changes == 1);
    CHECK(page.ui->typing(place, caret));
    tap(kPlus);
    tap(kPlus);
    CHECK(time == at(14, 1, 0));
    tap(kSeconds);
    tap(kMinus);
    CHECK(time == at(14, 0, 59));
    tap(kMinutes);
    tap(kMinus);
    tap(kMinus);
    CHECK(time == at(13, 58, 59));
    page.go(Direction::Right);
    CHECK(time == at(13, 59, 59));

    // Written: the hours, then it goes on by itself.
    tap(kHours);
    page.type("2");
    CHECK(time == at(13, 59, 59)); // not yet
    page.send({});
    CHECK(page.ui->spoken() == "2_:59:59\nFLY\n");
    page.type("0");
    CHECK(time == at(20, 59, 59));
    page.type("15");
    CHECK(time == at(20, 15, 59));
    page.type("00");
    CHECK(time == at(20, 15, 0));
    tap(kHours);
    page.type("6:05:07"); // no hour begins with 6
    CHECK(time == at(6, 5, 7));
    tap(kHours);
    page.type("1:2:3");
    page.send(Kind::Press); // the 3 alone
    CHECK(time == at(1, 2, 3));
    tap(kHours);
    page.type("29"); // there is no such hour
    CHECK(time == at(1, 2, 3));
    page.send(Kind::Erase);
    page.type("23");
    CHECK(time == at(23, 2, 3));

    // One digit and away: it counts, once.
    tap(kHours);
    page.type("1");

    const int before = changes;

    page.press(200, 220);
    CHECK(time == at(1, 2, 3));
    CHECK(changes == before + 1);
    CHECK_FALSE(page.ui->typing(place, caret));
    page.type("5");
    CHECK(changes == before + 1);

    // Escape lets the part go, then it is the page's.
    tap(kMinutes);
    page.send(Kind::Back);
    CHECK(back == 0);
    CHECK_FALSE(page.ui->typing(place, caret));
    page.send(Kind::Back);
    CHECK(back == 1);

    // By the keys alone: Enter takes the hours, the minutes, the seconds, none.
    page.ui->focus("comes");
    page.send(Kind::Press);
    page.go(Direction::Left);
    CHECK(time == at(0, 2, 3));
    page.send(Kind::Press);
    page.send(Kind::Press);
    page.go(Direction::Right);
    CHECK(time == at(0, 2, 4));
    page.send(Kind::Press);
    page.go(Direction::Right);
    CHECK(time == at(0, 3, 4));

    // A finger takes a part without the system's keyboard.
    page.finger = true;
    tap(kHours);
    CHECK_FALSE(page.ui->typing(place, caret));
    tap(kPlus);
    CHECK(time == at(1, 3, 4));

    // Without seconds two parts of 75.
    seconds = false;
    tap(250);
    tap(kPlus);
    CHECK(time == at(1, 4, 4));
    page.send({});
    CHECK(page.ui->spoken() == "01:04\nFLY\n");

    // Eight hours by the minutes, held: well under a quarter of a minute.
    page.press(200, 220);
    time = at(12, 0, 0);

    const uint64_t from = page.now;

    page.point(Kind::Down, kPlus, 120);

    while (time < at(20, 0, 0) && page.now < from + 60000)
    {
        page.now += 17;
        page.send({});
    }

    CHECK(page.now - from < 12000);
    page.point(Kind::Up, kPlus, 120);
}

TEST_CASE("ui: a field let go when the system's keyboard was closed")
{
    std::array<char, 16> text{};
    size_t length = 0;
    int back = 0;

    Page page(
        [&](Ui& ui)
        {
            ui.field("search", {100, 100, 300, 48}, text, length, "Search");
            back += ui.back() ? 1 : 0;
        });

    Box place;
    float caret = 0.0f;

    page.press(200, 120);
    page.type("tu");
    REQUIRE(page.ui->typing(place, caret));
    page.ui->leaveField();
    CHECK_FALSE(page.ui->typing(place, caret));

    // It stays let go, with its words; "back" is the page's again.
    page.type("x");
    CHECK_FALSE(page.ui->typing(place, caret));
    CHECK(test::String(text.data(), length) == "tu");
    CHECK(back == 0);
    page.send(Kind::Back);
    CHECK(back == 1);

    // Nothing typed into: nothing happens.
    page.ui->focus("search");
    page.ui->leaveField();
    CHECK(page.ui->focused("search"));
}

TEST_CASE("ui: a short field beside a longer text: the cursor is the one's in hand")
{
    std::array<char, 64> title{};
    std::array<char, 64> text{};
    size_t titleLength = 0;
    size_t length = 0;

    Page page(
        [&](Ui& ui)
        {
            ui.field("title", {100, 100, 300, 48}, title, titleLength, "Title");
            ui.textArea("text", {100, 200, 600, 300}, text, length, "Text");
        });

    page.press(200, 120);
    page.type("one");
    page.press(200, 400);
    page.type("a longer text");
    page.type(" goes on");
    CHECK(test::String(text.data(), length) == "a longer text goes on");
    CHECK(test::String(title.data(), titleLength) == "one");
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

    const auto now = [&] { return test::String(text.data(), length); };

    CHECK(page.ui->spoken() == "Search\nFLY\n");
    page.type("x");
    CHECK(now().empty()); // not typed into yet

    Box place;
    float caret = 0.0f;

    CHECK_FALSE(page.ui->typing(place, caret));
    page.press(200, 120);
    CHECK(page.ui->typing(place, caret));
    CHECK(place.x == test::Approx(100.0f * page.ui->unit()));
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
        CHECK(top == test::Approx(0.0f).epsilon(0.001));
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
    test::String text = "Short.";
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

TEST_CASE("ui: what the page draws in a scrolled box: by the wheel, the keys, not when it is short")
{
    float content = 300.0f;
    float at = 0.0f;

    Page page(
        [&](Ui& ui)
        {
            ui.button("before", {100, 40, 200, 40}, "BEFORE");
            at = ui.beginScroll("text", {100, 100, 200, 100}, content, 20.0f);
            ui.label(110.0f, at + 14.0f, "A line", 14.0f);
            ui.endScroll();
        });

    CHECK(at == 100.0f);
    page.wheel(150, 150, -1.0f);
    CHECK(at == 100.0f - 72.0f);
    page.wheel(150, 50, -1.0f); // beside it
    CHECK(at == 100.0f - 72.0f);
    page.press(150, 60);
    page.go(Direction::Down);
    CHECK(page.ui->focused("text"));
    page.send(Kind::Home);
    CHECK(at == 100.0f);
    page.go(Direction::Down);
    CHECK(at == 60.0f);
    page.send(Kind::End);
    CHECK(at == -100.0f);
    page.go(Direction::Up);
    CHECK(at == -60.0f);
    content = 80.0f; // another text: nothing to scroll, no element of the keys
    page.send({});
    CHECK(at == 100.0f);

    Box place;

    CHECK_FALSE(page.ui->find("text", place));
}

TEST_CASE("ui: elements in a scrolled box: seen ones are pressed, the keys bring one into view, sliders stay")
{
    bool pressed[6] = {};
    float value = 0.5f;
    bool slid = false;
    float at = 0.0f;

    Page page(
        [&](Ui& ui)
        {
            at = ui.beginElements("rows", {100, 100, 300, 120}, 6 * 50.0f, 10.0f);
            constexpr std::array<std::string_view, 5> kNames{"b0", "b1", "b2", "b3", "b4"};
            for (size_t i = 0; i < kNames.size(); ++i)
            {
                pressed[i] = ui.button(kNames[i], {110, at + 50.0f * static_cast<float>(i), 100, 40}, "B");
            }
            slid = ui.slider("slider", {110, at + 250.0f, 200, 40}, value, 0.1f);
            ui.endScroll();
            pressed[5] = ui.button("under", {110, 230, 100, 40}, "UNDER");
        });

    CHECK(at == 100.0f);
    page.press(150, 120);
    CHECK(pressed[0]);

    // The third is cut at the box's end: a press past it is the button's under it.
    page.press(150, 240);
    CHECK_FALSE(pressed[2]);
    CHECK(pressed[5]);

    // The keys, down through each: the box follows.
    page.ui->focus("b0");

    for (const std::string_view name : {"b1", "b2", "b3", "b4", "slider"})
    {
        page.go(Direction::Down);
        CHECK(page.ui->focused(name));
        page.send({});

        Box place;

        REQUIRE(page.ui->find(name, place));
        CHECK(place.y >= 100.0f);
        CHECK(place.bottom() <= 220.0f);
    }

    CHECK(at == 100.0f - 180.0f);
    page.go(Direction::Right);
    CHECK(value == test::Approx(0.6f));
    page.go(Direction::Left);

    // A finger over the slider: up and down the page moves, the slider does not; along it the slider alone.
    page.finger = true;

    Box place;

    REQUIRE(page.ui->find("slider", place));

    const float y = place.y + 20.0f;

    page.point(Kind::Down, 150, y);
    CHECK(value == test::Approx(0.5f));
    page.point(Kind::Move, 151, y + 40.0f);
    page.point(Kind::Move, 151, y + 60.0f);
    CHECK(value == test::Approx(0.5f));
    CHECK(at > 100.0f - 180.0f);
    page.point(Kind::Up, 151, y + 60.0f);
    CHECK(value == test::Approx(0.5f));
    page.now += 5000;
    page.send({});
    page.ui->focus("slider");
    page.send({});
    page.send({});
    REQUIRE(page.ui->find("slider", place));

    const float rows = at;

    page.point(Kind::Down, 150, place.y + 20.0f);
    page.point(Kind::Move, 250, place.y + 21.0f);
    CHECK(value > 0.6f);
    page.point(Kind::Move, 300, place.y + 30.0f);
    CHECK(value > 0.8f);
    page.point(Kind::Up, 300, place.y + 30.0f);
    CHECK(at == rows);
    CHECK_FALSE(slid);
}

TEST_CASE("ui: a turntable by the mouse, a finger, the wheel; the keys only when it is in hand")
{
    Ui::TurnResult all;
    int over = 0;

    Page page(
        [&](Ui& ui)
        {
            over += ui.button("over", {120, 120, 40, 40}, "+") ? 1 : 0; // lies on it: named before it
            const Ui::TurnResult now = ui.turntable("model", {100, 100, 300, 200});
            all.across += now.across;
            all.down += now.down;
            all.nearer += now.nearer;
            all.inHand = now.inHand;
            ui.button("beside", {420, 100, 100, 40}, "BESIDE");
        });

    for (const bool finger : {false, true})
    {
        CAPTURE(finger);
        all = {};
        page.finger = finger;
        page.point(Kind::Move, 180, 180); // nothing pressed
        page.point(Kind::Down, 200, 200);
        page.point(Kind::Move, 230, 190);
        page.point(Kind::Move, 900, 190); // it goes on outside the box
        page.point(Kind::Up, 910, 195);
        page.point(Kind::Move, 300, 300);
        CHECK(all.across == test::Approx(710.0f));
        CHECK(all.down == test::Approx(-5.0f));
        page.press(140, 140);
        CHECK(all.across == test::Approx(710.0f));
    }

    CHECK(over == 2);
    page.wheel(200, 200, 2.0f);
    page.wheel(450, 200, 5.0f);
    CHECK(all.nearer == 2.0f);

    // Gone (the window lost the keys, a second finger came): the next move turns nothing.
    page.finger = false;
    all = {};
    page.point(Kind::Down, 200, 200);
    page.send(Kind::Cancel);
    page.point(Kind::Move, 260, 200);
    CHECK(all.across == 0.0f);

    CHECK(page.ui->focused("model"));
    page.go(Direction::Right); // goes by
    CHECK(page.ui->focused("beside"));
    CHECK(all.across == 0.0f);
    page.go(Direction::Left);
    REQUIRE(page.ui->focused("model"));
    page.send(Kind::Press);
    CHECK(all.inHand);
    page.go(Direction::Right);
    page.go(Direction::Right);
    page.go(Direction::Up);
    page.send(Kind::PageUp);
    page.send(Kind::PageDown);
    page.send(Kind::PageDown);
    CHECK(page.ui->focused("model"));
    CHECK(all.across > 0.0f);
    CHECK(all.down == test::Approx(-all.across / 2.0f));
    CHECK(all.nearer == -1.0f);
    page.send(Kind::Back);
    CHECK_FALSE(all.inHand);
    CHECK_FALSE(page.ui->back()); // it was taken
    page.send(Kind::Press);
    CHECK(all.inHand);
    page.send(Kind::Next); // Tab leaves it
    page.send({});
    CHECK_FALSE(all.inHand);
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
        CHECK(x == test::Approx(window.area.width - window.area.right));
        CHECK(y == test::Approx(window.area.height - window.area.bottom));

        const Box whole = ui.window();

        CHECK(whole.h * ui.unit() == test::Approx(window.area.height));
    }

    // A finger's size holds on an iPad: a point of the layout is never less than a point of the screen.
    Page pad([](Ui&) {}, {2360, 1640, 2.0f, 0, 48, 0, 40});

    CHECK(pad.ui->unit() >= 2.0f);
}

TEST_CASE("ui: the lines of a long text")
{
    const auto lines = [](std::string_view text, float width)
    {
        test::Vector<test::String> out;
        TextLine line = firstLine(text, 17.0f, width);

        out.emplace_back(text.substr(line.start, line.end - line.start));

        while (!line.last)
        {
            const size_t next = line.next;

            line = lineAfter(line, text, 17.0f, width);
            CHECK(line.start == next);
            out.emplace_back(text.substr(line.start, line.end - line.start));
        }

        CHECK(line.index + 1 == out.size());

        return out;
    };

    using Lines = test::Vector<test::String>;

    CHECK(lines("", 500.0f) == Lines{""});
    CHECK(lines("one", 500.0f) == Lines{"one"});
    CHECK(lines("one\n", 500.0f) == Lines{"one", ""});
    CHECK(lines("\n\none", 500.0f) == Lines{"", "", "one"});
    CHECK(lines("one two", textWidth("one tw", 17.0f)) == Lines{"one", "two"});
    CHECK(lines("onetwo", textWidth("onet", 17.0f) + 0.1f) == Lines{"onet", "wo"});
}

namespace
{
// A field of many lines in a box of 10 lines (260 points and the edges), a button under it.
struct Writing
{
    test::Vector<char> text = test::Vector<char>(8400);
    size_t length = 0;
    int changes = 0;
    int back = 0;
    Page page;

    explicit Writing(std::string_view first)
        : page(
              [this](Ui& ui)
              {
                  changes += ui.textArea("notes", {100, 100, 600, 280}, text, length, "Write") ? 1 : 0;
                  ui.button("fly", {100, 420, 300, 48}, "FLY");
                  back += ui.back() ? 1 : 0;
              })
    {
        length = first.copy(text.data(), text.size());
        page.send({});
    }

    test::String now() const
    {
        return {text.data(), length};
    }

    test::String copied()
    {
        page.send(Kind::Copy);
        return test::String(page.ui->takeCopied());
    }

    void end(Kind kind, bool shift = false)
    {
        Input input;

        input.kind = kind;
        input.shift = shift;
        page.send(input);
    }
};

// The place of a line's letter in the field above, not scrolled.
constexpr float kFirstX = 116.0f;

float lineY(int line)
{
    return 110.0f + 26.0f * static_cast<float>(line) + 13.0f;
}
} // namespace

TEST_CASE("ui: a text of many lines by the keys")
{
    Writing w("one two\nthree\n\nfour");

    w.page.type("x");
    CHECK(w.now() == "one two\nthree\n\nfour"); // not typed into yet
    w.page.ui->focus("notes");
    w.page.send({});

    Box place;
    float caret = 0.0f;

    CHECK(w.page.ui->typing(place, caret));
    CHECK(w.page.ui->typingLines());
    CHECK(place.h < 40.0f); // the cursor's line
    w.page.type("X");       // at the start, nothing was selected
    CHECK(w.now() == "Xone two\nthree\n\nfour");
    w.page.send(Kind::Erase);

    // Down and up keep the column over a shorter line.
    w.page.send(Kind::End);
    w.page.go(Direction::Down);
    w.page.go(Direction::Down);
    w.page.go(Direction::Down);
    w.page.type("!");
    CHECK(w.now() == "one two\nthree\n\nfour!");
    w.page.send(Kind::Home);
    w.page.go(Direction::Up);
    w.page.send(Kind::Press); // Enter
    CHECK(w.now() == "one two\nthree\n\n\nfour!");
    w.page.send(Kind::Erase);
    w.page.send(Kind::Erase);
    w.page.type(" and\r\na half\r");
    CHECK(w.now() == "one two\nthree and\na half\n\nfour!");

    // Selected over lines, copied, cut, put back.
    w.page.send(Kind::SelectAll);
    CHECK(w.copied() == w.now());
    w.page.go(Direction::Left);
    w.page.go(Direction::Down, true);
    CHECK(w.copied() == "one two\n");
    w.page.send(Kind::Cut);
    CHECK(w.page.ui->takeCopied() == "one two\n");
    CHECK(w.now() == "three and\na half\n\nfour!");
    CHECK(w.copied().empty()); // nothing selected: the clipboard is left alone

    // Up in the first line and down in the last stay in the text; Tab and Escape leave it.
    w.page.go(Direction::Up);
    w.page.go(Direction::Up);
    CHECK(w.page.ui->focused("notes"));
    w.page.send(Kind::Back);
    CHECK(w.back == 0);
    CHECK_FALSE(w.page.ui->typing(place, caret));
    w.page.ui->focus("notes");
    w.page.send({});
    w.page.send(Kind::Next);
    CHECK(w.page.ui->focused("fly"));
}

TEST_CASE("ui: a text of many lines by the mouse and a finger")
{
    Writing w("one two\nthree\n\nfour");

    w.page.press(kFirstX + textWidth("on", 17.0f), lineY(0));
    w.page.type("-");
    CHECK(w.now() == "on-e two\nthree\n\nfour");
    w.page.send(Kind::Erase);
    w.page.point(Kind::Down, kFirstX + textWidth("one ", 17.0f), lineY(0));
    w.page.point(Kind::Move, kFirstX + textWidth("thr", 17.0f), lineY(1));
    w.page.point(Kind::Up, kFirstX + textWidth("thr", 17.0f), lineY(1));
    CHECK(w.copied() == "two\nthr");
    w.page.now += 1000;

    for (int i = 0; i < 2; ++i) // twice: the word
    {
        w.page.press(kFirstX + textWidth("th", 17.0f), lineY(1));
        w.page.now += 100;
    }

    CHECK(w.copied() == "three");
    w.page.press(600, 370); // under the last line
    w.page.type("!");
    CHECK(w.now() == "one two\nthree\n\nfour!");

    w.page.finger = true;
    w.page.send(Kind::None);
    w.page.point(Kind::Move, 0, 0); // now the row of buttons is above the text

    constexpr float kRow = 46.0f;

    w.page.now += 1000;
    w.page.press(kFirstX + textWidth("one ", 17.0f), lineY(0) + kRow);
    w.page.type("+");
    CHECK(w.now() == "one +two\nthree\n\nfour!");
    w.page.send(Kind::Erase);

    // Held still: the word; moved on: the selection goes with it.
    w.page.now += 1000;
    w.page.point(Kind::Down, kFirstX + textWidth("t", 17.0f), lineY(1) + kRow);
    CHECK(w.page.ui->moving());
    w.page.now += 600;
    w.page.send({});
    CHECK(w.copied() == "three");
    w.page.point(Kind::Move, kFirstX + textWidth("fo", 17.0f), lineY(3) + kRow);
    w.page.point(Kind::Up, kFirstX + textWidth("fo", 17.0f), lineY(3) + kRow);
    CHECK(w.copied() == "three\n\nfo");

    // The buttons: ALL, COPY, CUT, PASTE, DONE in a row above the text.
    const auto tool = [&](int i) { w.page.press(116.0f + 115.2f * static_cast<float>(i) + 40.0f, 130.0f); };

    tool(2);
    CHECK(w.page.ui->takeCopied() == "three\n\nfo");
    CHECK(w.now() == "one two\nur!");
    CHECK_FALSE(w.page.ui->takePaste());
    tool(3);
    CHECK(w.page.ui->takePaste());
    CHECK_FALSE(w.page.ui->takePaste());
    w.page.type("three\n\nfo");
    CHECK(w.now() == "one two\nthree\n\nfour!");
    tool(0);
    tool(1);
    CHECK(w.page.ui->takeCopied() == w.now());

    Box place;
    float caret = 0.0f;

    CHECK(w.page.ui->typing(place, caret));
    tool(4);
    CHECK_FALSE(w.page.ui->typing(place, caret));
}

TEST_CASE("ui: a text of 8,000 letters")
{
    test::String text;

    for (int i = 0; text.size() < 8000; ++i)
    {
        text += "Line " + test::to_string(i) +
                " of the briefing, long enough to be broken at its words into two or more." + (i % 3 == 0 ? "\n" : " ");
    }

    text.resize(8000);

    Writing w(text);
    Box place;
    float caret = 0.0f;

    w.page.ui->focus("notes");
    w.page.send({});

    // Down through every line and back: the cursor always in the field, no letter changed.
    size_t steps = 0;

    for (const Direction way : {Direction::Down, Direction::Up})
    {
        for (int i = 0; i < 200; ++i, ++steps)
        {
            w.page.go(way);
            REQUIRE(w.page.ui->typing(place, caret));
            CHECK(place.y >= 100.0f * w.page.ui->unit());
            CHECK(place.y + place.h <= 380.0f * w.page.ui->unit());
        }
    }

    CHECK(w.now() == text);
    CHECK(w.changes == 0);
    w.page.send(Kind::SelectAll);
    CHECK(w.copied() == text);

    // A finger's drag scrolls and moves no cursor.
    w.page.go(Direction::Left);
    w.page.finger = true;
    w.page.point(Kind::Down, 300, 300);
    w.page.point(Kind::Move, 300, 280);
    w.page.point(Kind::Move, 300, 150);
    w.page.point(Kind::Up, 300, 150);
    w.page.now += 5000;
    w.page.send({});
    w.page.type("#");
    CHECK(w.now() == "#" + text);

    // Typed into by a finger, the cursor stays in the window's upper half, above the system's keyboard, to the last
    // line.
    for (int i = 0; i < 200; ++i)
    {
        w.page.go(Direction::Down);
        REQUIRE(w.page.ui->typing(place, caret));
        CHECK(place.y + place.h <= 361.0f * w.page.ui->unit());
    }

    // Full: what does not fit is refused whole.
    const test::String before = w.now();

    w.page.type(test::String(500, 'x'));
    CHECK(w.now() == before);
    w.page.type(test::String(8400 - before.size(), 'x'));
    CHECK(w.length == 8400);
    w.page.type("y");
    CHECK(w.length == 8400);
}
