#include "app/FilmHand.h"

#include "app/Files.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace reborn::app
{

namespace
{
constexpr uint64_t kMs = 1000;
constexpr uint64_t kRingUs = 380 * kMs;
constexpr uint64_t kLabelUs = 1500 * kMs;
constexpr uint64_t kNoteUs = 5600 * kMs;
constexpr uint32_t kThinkMs = 190;   // before the hand leaves for another place
constexpr uint32_t kSettleMs = 150;  // on a place before it presses
constexpr uint32_t kPressedMs = 110; // a button held
constexpr uint32_t kLetterMs = 50;

// Slow at both ends, as a hand moves.
float eased(float part)
{
    return part * part * part * (part * (part * 6.0f - 15.0f) + 10.0f);
}
} // namespace

void FilmHand::start(float width, float height, float scale)
{
    on_ = true;
    width_ = width;
    height_ = height;
    scale_ = scale;
    x_ = width * 0.62f;
    y_ = height * 0.68f;
    acts_.clear();
    begun_ = false;
    down_ = false;
    startUs_ = 0;
    nowUs_ = 0;
    ringUs_ = 0;
    labelUs_ = 0;
    noteUs_ = 0;
    heard_.clear();
    shapes_.resize(256);
}

void FilmHand::stop()
{
    on_ = false;
    acts_.clear();
}

void FilmHand::go(float x, float y, uint32_t ms)
{
    Act act;

    act.what = Act::What::Go;
    act.us = ms * kMs;
    act.x = x;
    act.y = y;
    acts_.push_back(act);
}

void FilmHand::press()
{
    Act act;

    act.what = Act::What::Down;
    acts_.push_back(act);
}

void FilmHand::release()
{
    Act act;

    act.what = Act::What::Up;
    acts_.push_back(act);
}

void FilmHand::rest(uint32_t ms)
{
    Act act;

    act.us = ms * kMs;
    acts_.push_back(act);
}

void FilmHand::wheel(float notches, uint32_t ms)
{
    Act act;

    act.what = Act::What::Wheel;
    act.us = ms * kMs;
    act.notches = notches;
    acts_.push_back(act);
}

void FilmHand::click(float x, float y)
{
    rest(kThinkMs);
    go(x, y);
    rest(kSettleMs);
    press();
    rest(kPressedMs);
    release();
}

void FilmHand::drag(float x, float y, float toX, float toY, uint32_t ms)
{
    rest(kThinkMs);
    go(x, y);
    rest(kSettleMs);
    press();
    rest(kPressedMs);
    go(toX, toY, ms != 0 ? ms : 900);
    rest(kSettleMs);
    release();
}

void FilmHand::event(const platform::Event& event)
{
    Act act;

    act.what = Act::What::Event;
    act.event = event;
    acts_.push_back(act);
}

void FilmHand::type(std::string_view text)
{
    rest(kThinkMs);

    for (const char letter : text)
    {
        platform::Event event;

        event.type = platform::EventType::Text;
        event.text[0] = letter;
        this->event(event);
        rest(kLetterMs);
    }
}

void FilmHand::label(std::string_view text)
{
    Act act;

    act.what = Act::What::Label;
    act.text = text;
    acts_.push_back(act);
}

void FilmHand::moved(float x, float y, std::deque<platform::Event>& events)
{
    if (x == x_ && y == y_)
    {
        return;
    }

    platform::Event event;

    event.type = platform::EventType::MouseMotion;
    event.buttons = down_ ? static_cast<uint8_t>(1u << static_cast<uint32_t>(platform::MouseButton::Left)) : 0;
    event.x = x;
    event.y = y;
    event.dx = x - x_;
    event.dy = y - y_;
    x_ = x;
    y_ = y;
    events.push_back(event);
}

// What an act needs to know of the moment it begins.
void FilmHand::begin(Act& act)
{
    begun_ = true;
    turned_ = 0;

    if (act.what != Act::What::Go)
    {
        return;
    }

    fromX_ = x_;
    fromY_ = y_;

    const float points = std::hypot(act.x - x_, act.y - y_) / scale_;

    if (act.us == 0)
    {
        act.us = points < 1.0f ? 0 : static_cast<uint64_t>(260.0f + 26.0f * std::sqrt(points)) * kMs;
    }

    bend_ = down_ ? 0.0f : std::min(points * 0.05f, 22.0f) * scale_;
}

void FilmHand::step(uint64_t us, std::deque<platform::Event>& events)
{
    if (startUs_ == 0)
    {
        startUs_ = us;
        actUs_ = us;
    }

    nowUs_ = us;

    const auto seconds = [this](uint64_t at) { return static_cast<double>(at - startUs_) / 1000000.0; };

    if (acts_.empty())
    {
        actUs_ = us; // what is asked for next begins then
        return;
    }

    while (!acts_.empty())
    {
        Act& act = acts_.front();

        if (!begun_)
        {
            begin(act);
        }

        const bool over = us >= actUs_ + act.us;
        const float part =
            over ? 1.0f : static_cast<float>(us - actUs_) / static_cast<float>(std::max<uint64_t>(act.us, 1));

        switch (act.what)
        {
        case Act::What::Go:
        {
            const float way = eased(part);
            const float aside = bend_ * 4.0f * way * (1.0f - way);
            const float dx = act.x - fromX_;
            const float dy = act.y - fromY_;
            const float length = std::max(std::hypot(dx, dy), 1.0f);

            moved(fromX_ + dx * way + aside * dy / length, fromY_ + dy * way - aside * dx / length, events);

            break;
        }

        case Act::What::Down:
        case Act::What::Up:
        {
            platform::Event event;

            down_ = act.what == Act::What::Down;
            event.type = down_ ? platform::EventType::MouseDown : platform::EventType::MouseUp;
            event.button = platform::MouseButton::Left;
            event.x = x_;
            event.y = y_;
            events.push_back(event);
            heard_.push_back({seconds(us), down_ ? 'd' : 'u'});

            if (down_)
            {
                ringX_ = x_;
                ringY_ = y_;
                ringUs_ = us;
            }

            break;
        }

        case Act::What::Wheel:
        {
            const int whole = static_cast<int>(std::lround(std::abs(act.notches) * part));

            for (; turned_ < whole; ++turned_)
            {
                platform::Event event;

                event.type = platform::EventType::MouseWheel;
                event.wheel = act.notches < 0.0f ? -1.0f : 1.0f;
                event.x = x_;
                event.y = y_;
                events.push_back(event);
            }

            break;
        }

        case Act::What::Event:
            events.push_back(act.event);

            if (act.event.type == platform::EventType::KeyDown || act.event.type == platform::EventType::Text)
            {
                heard_.push_back({seconds(us), 'k'});
            }

            break;

        case Act::What::Label:
            label_ = act.text;
            labelUs_ = us;
            heard_.push_back({seconds(us), 'k'});
            break;

        case Act::What::Rest:
            break;
        }

        if (!over)
        {
            return;
        }

        actUs_ += act.us;
        acts_.pop_front();
        begun_ = false;
    }
}

void FilmHand::draw(render::ui::UiPainter& painter, int32_t width, int32_t height)
{
    if (!on_)
    {
        return;
    }

    ui::Canvas canvas(shapes_);

    canvas.begin(scale_, 0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));

    const float wide = width_ / scale_;
    const float high = height_ / scale_;
    const bool noted = noteUs_ != 0 && nowUs_ - noteUs_ < kNoteUs;

    if (noted)
    {
        const float age = static_cast<float>(nowUs_ - noteUs_) / 1000.0f;
        const float left = static_cast<float>(kNoteUs / kMs) - age;
        const float alpha = std::clamp(std::min(age, left) / 450.0f, 0.0f, 1.0f);

        // A light band over the page darkened: the pages are dark, so it is not taken for a part of them.
        canvas.box({0.0f, 0.0f, wide, high}, ui::colour(0x000000, 0.42f * alpha));

        const size_t bar = note_.find(" | ");
        const std::string_view all = note_;
        const std::string_view head = all.substr(0, bar);
        const std::string_view line = bar == std::string::npos ? std::string_view{} : all.substr(bar + 3);
        const float tall = line.empty() ? 76.0f : 116.0f;
        const ui::Box band{0.0f, high * 0.70f - tall / 2.0f, wide, tall};

        canvas.box(band, ui::colour(0xF1EEE4, 0.96f * alpha));
        canvas.text(wide / 2.0f, band.y + 50.0f, head, 36.0f, ui::colour(0x14201F, alpha), ui::Weight::Bold,
                    ui::Align::Middle);

        if (!line.empty())
        {
            canvas.text(wide / 2.0f, band.y + 90.0f, line, 25.0f, ui::colour(0x2B3A39, alpha), ui::Weight::Regular,
                        ui::Align::Middle);
        }
    }

    if (labelUs_ != 0 && nowUs_ - labelUs_ < kLabelUs)
    {
        const float age = static_cast<float>(nowUs_ - labelUs_) / 1000.0f;
        const float left = static_cast<float>(kLabelUs / kMs) - age;
        const float alpha = std::clamp(std::min(age / 80.0f, left / 300.0f), 0.0f, 1.0f);
        const float w = std::max(46.0f, 26.0f + 11.0f * static_cast<float>(label_.size()));
        const ui::Box box{wide / 2.0f - w / 2.0f, high - 62.0f, w, 38.0f};

        canvas.box(box, ui::colour(0x10181A, 0.82f * alpha), 8.0f, ui::colour(0xD8E2E0, 0.75f * alpha), 1.5f);
        canvas.text(wide / 2.0f, box.y + 25.5f, label_, 18.0f, ui::colour(0xFFFFFF, alpha), ui::Weight::Regular,
                    ui::Align::Middle);
    }

    if (shown_ && !noted) // the pointer not over the band's words
    {
        const float x = x_ / scale_;
        const float y = y_ / scale_;

        if (ringUs_ != 0 && nowUs_ - ringUs_ < kRingUs)
        {
            const float part = static_cast<float>(nowUs_ - ringUs_) / static_cast<float>(kRingUs);
            const float r = 7.0f + 13.0f * part;
            const float rx = ringX_ / scale_;
            const float ry = ringY_ / scale_;

            canvas.box({rx - r, ry - r, 2.0f * r, 2.0f * r}, ui::colour(0xFFFFFF, 0.18f * (1.0f - part)), r,
                       ui::colour(0xFFFFFF, 0.9f * (1.0f - part)), 2.0f);
        }

        // The arrow every desktop has: its point is the place.
        constexpr float kSize = 1.25f;
        constexpr std::array<std::array<float, 2>, 7> kArrow{
            {{0.0f, 0.0f}, {0.0f, 17.0f}, {3.9f, 13.4f}, {6.6f, 19.6f}, {9.2f, 18.5f}, {6.5f, 12.4f}, {12.0f, 12.0f}}};
        const auto at = [&](size_t i, float dx = 0.0f, float dy = 0.0f)
        { return std::array<float, 2>{x + kArrow[i][0] * kSize + dx, y + kArrow[i][1] * kSize + dy}; };

        const auto outline = [&](float dx, float dy, float thick, const ui::Colour& colour)
        {
            for (size_t i = 0; i < kArrow.size(); ++i)
            {
                const auto a = at(i, dx, dy);
                const auto b = at((i + 1) % kArrow.size(), dx, dy);

                canvas.line(a[0], a[1], b[0], b[1], thick, colour);
            }
        };

        outline(1.2f, 1.6f, 4.0f, ui::colour(0x000000, 0.18f)); // its shadow
        outline(0.0f, 0.0f, 3.4f, ui::colour(0x000000));

        constexpr std::array<std::array<size_t, 3>, 5> kParts{{{0, 1, 2}, {0, 2, 5}, {0, 5, 6}, {2, 3, 4}, {2, 4, 5}}};

        for (const auto& part : kParts)
        {
            const auto a = at(part[0]);
            const auto b = at(part[1]);
            const auto c = at(part[2]);

            canvas.triangle(a[0], a[1], b[0], b[1], c[0], c[1], ui::colour(0xFFFFFF));
        }

        outline(0.0f, 0.0f, 0.8f, ui::colour(0xFFFFFF));
    }

    painter.draw(canvas.shapes(), width, height);
}

bool writeHeard(const std::string& path, const FilmHand& hand, std::string& error)
{
    std::string text;

    for (const FilmHand::Heard& heard : hand.heard())
    {
        text += std::to_string(heard.seconds) + " " + heard.what + "\n";
    }

    return writeWholeFile(path, {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, error);
}

} // namespace reborn::app
