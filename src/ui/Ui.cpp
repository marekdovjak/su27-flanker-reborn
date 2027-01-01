#include "ui/Ui.h"

#include "ui/TextArea.h"

namespace reborn::ui
{

namespace
{
constexpr float kLine = 1.2f;         // a border's width
constexpr float kDragFrom = 8.0f;     // a finger that moved so far scrolls and presses nothing
constexpr float kBarWide = 14.0f;     // where the mouse takes a list's bar
constexpr uint64_t kTwice = 450;      // ms between the two presses of a row
constexpr uint64_t kRepeatFrom = 400; // ms a number's button is held before it goes on
constexpr uint64_t kRepeatEach = 70;
constexpr uint64_t kRepeatLarge = 160; // the hours, of which a day has only 24, and a number's larger steps
constexpr float kNotch = 72.0f;        // points a notch of the wheel scrolls

float least(float a, float b)
{
    return a < b ? a : b;
}

float most(float a, float b)
{
    return a > b ? a : b;
}

float within(float v, float low, float high)
{
    return v < low ? low : v > high ? high : v;
}

float away(float v)
{
    return v < 0.0f ? -v : v;
}

// The least height of whole rows that holds `height`.
float wholeRows(float height, float row)
{
    const float rows = static_cast<float>(static_cast<int32_t>(height / row));

    return rows * row + 0.01f < height ? (rows + 1.0f) * row : rows * row;
}
} // namespace

Ui::Ui(Canvas& canvas, std::span<char> spoken) : canvas_(canvas), spoken_(spoken) {}

Ui::Id Ui::idOf(std::string_view name)
{
    uint32_t hash = 2166136261U;

    for (const char c : name)
    {
        hash = (hash ^ static_cast<uint8_t>(c)) * 16777619U;
    }

    return hash != 0 ? hash : 1;
}

void Ui::setArea(const Area& area, const Box& leastSize, const Box& usual)
{
    area_ = area;

    const float scale = area.scale > 0.0f ? area.scale : 1.0f;
    const float wide = most(1.0f, area.width - area.left - area.right) / scale;
    const float high = most(1.0f, area.height - area.top - area.bottom) / scale;
    const float fits = least(wide / leastSize.w, high / leastSize.h);
    const float room = least(wide / usual.w, high / usual.h);

    // A large window shows more and shows it larger, each by a part of what it has more.
    float factor = room > 1.0f ? 1.0f + (room - 1.0f) * 0.6f : 1.0f;

    factor = least(factor, fits);
    unit_ = scale * factor;
    width_ = wide / factor;
    height_ = high / factor;
    left_ = area.left;
    top_ = area.top;
}

Box Ui::window() const
{
    return {-left_ / unit_, -top_ / unit_, area_.width / unit_, area_.height / unit_};
}

float Ui::letters(float size) const
{
    return large_ ? 14.0f + 0.66f * size : size;
}

float Ui::lines(float size, float high) const
{
    // Closer than the letters have grown: a small display has few lines.
    const float needs = letters(size) * 1.25f;

    return large_ && needs > high ? needs : high;
}

void Ui::toPixels(float x, float y, float& px, float& py) const
{
    px = left_ + x * unit_;
    py = top_ + y * unit_;
}

void Ui::begin(const Input& input, uint64_t milliseconds)
{
    canvas_.begin(unit_, left_, top_, area_.width, area_.height);
    input_ = input;
    now_ = milliseconds;
    ++builds_;
    itemCount_ = 0;
    spokenSize_ = 0;
    used_ = false;
    enabled_ = true;
    moving_ = false;
    typing_ = false;
    entered_ = 0;
    list_.id = 0;
    elements_ = {};

    using Kind = Input::Kind;

    switch (input.kind)
    {
    case Kind::Move:
    case Kind::Down:
    case Kind::Up:
        input_.x = (input.x - left_) / unit_;
        input_.y = (input.y - top_) / unit_;
        x_ = input_.x;
        y_ = input_.y;
        finger_ = input.finger;

        if (input.kind == Kind::Down)
        {
            downX_ = x_;
            downY_ = y_;
            dragY_ = y_;
            dragTime_ = now_;
            held_ = 0;
            dragged_ = 0;
            bar_ = 0;
            slides_ = false;
            heldSince_ = now_;
            repeated_ = 0;
            keys_ = false;
        }

        break;

    case Kind::Wheel:
        input_.x = (input.x - left_) / unit_;
        input_.y = (input.y - top_) / unit_;
        break;

    case Kind::Go:
    case Kind::Next:
    case Kind::Previous:
    case Kind::PageUp:
    case Kind::PageDown:
        keys_ = true;
        break;

    default:
        break;
    }
}

void Ui::end()
{
    using Kind = Input::Kind;

    if (!used_ && (input_.kind == Kind::Go || input_.kind == Kind::Next || input_.kind == Kind::Previous))
    {
        moveFocus();
    }

    if (input_.kind == Kind::Down && held_ == 0 && !used_)
    {
        focus_ = 0; // a press beside everything lets a field go
    }

    if (input_.kind == Kind::Up || input_.kind == Kind::Cancel)
    {
        held_ = 0;
        dragged_ = 0;
        bar_ = 0;

        if (finger_ || input_.kind == Kind::Cancel)
        {
            // Nothing is under a finger that is gone.
            x_ = -1.0f;
            y_ = -1.0f;
        }
    }

    typedInto_ = typing_ ? typedInto_ : 0;
    last_ = now_;
}

bool Ui::back()
{
    if (used_ || !enabled_ || input_.kind != Input::Kind::Back)
    {
        return false;
    }

    used_ = true;

    return true;
}

bool Ui::over(const Box& box) const
{
    return box.contains(x_, y_) && inView(x_, y_);
}

bool Ui::inView(float x, float y) const
{
    return !scrolled_.elements || scrolled_.box.contains(x, y);
}

bool Ui::add(Id id, const Box& box, bool usable)
{
    usable = usable && enabled_;

    if (itemCount_ < items_.size())
    {
        items_[itemCount_++] = {id, box, usable, scrolled_.elements};
    }

    return usable;
}

bool Ui::pressed(Id id, const Box& box)
{
    using Kind = Input::Kind;

    if (used_)
    {
        return false;
    }

    if (input_.kind == Kind::Down && box.contains(input_.x, input_.y) && inView(input_.x, input_.y))
    {
        held_ = id;
        focus_ = id;
        used_ = true;

        return false;
    }

    if (input_.kind == Kind::Up && held_ == id)
    {
        used_ = true;
        return box.contains(input_.x, input_.y) && inView(input_.x, input_.y);
    }

    if (input_.kind == Kind::Press && focus_ == id)
    {
        keys_ = true;
        used_ = true;

        return true;
    }

    return false;
}

void Ui::ring(Id id, const Box& box, float radius)
{
    if (keys_ && focus_ == id && enabled_)
    {
        canvas_.box(box.inner(-3.0f), {0, 0, 0, 0}, radius + 3.0f, kLight.with(0.95f), 2.0f);
    }
}

void Ui::say(std::string_view text)
{
    if (spoken_.size() - spokenSize_ > text.size())
    {
        for (const char c : text)
        {
            spoken_[spokenSize_++] = c;
        }

        spoken_[spokenSize_++] = '\n';
    }
}

float Ui::label(float x, float y, std::string_view text, float size, Weight weight, float opacity, Align align,
                float widest)
{
    // Larger letters keep the line's middle.
    const float drawn = letters(size);

    return write(x, y + (drawn - size) * 0.35f, text, drawn, weight, opacity, align, widest);
}

float Ui::write(float x, float y, std::string_view text, float size, Weight weight, float opacity, Align align,
                float widest)
{
    say(text);
    return canvas_.text(x, y, text, size, kLight.with(opacity), weight, align, widest);
}

void Ui::panel(const Box& box, float opacity, float radius)
{
    canvas_.box(box, kPanel.with(opacity), radius, kLight.with(0.28f), kLine);
}

void Ui::line(float x0, float y, float x1)
{
    canvas_.box({x0, y, x1 - x0, 1.0f}, kLight.with(0.12f));
}

bool Ui::button(std::string_view name, const Box& box, std::string_view text, const ButtonLook& look)
{
    const Id id = idOf(name);
    const bool usable = add(id, box, look.kind != ButtonKind::Dim);
    const bool done = usable && pressed(id, box);
    Colour fill = kPanel.with(0.78f);
    float edge = 0.3f;

    switch (look.kind)
    {
    case ButtonKind::Plain:
        break;

    case ButtonKind::On:
        fill = kChosen.with(0.95f);
        edge = 0.7f;
        break;

    case ButtonKind::Go:
        fill = kGreen;
        edge = 0.85f;
        break;

    case ButtonKind::Red:
        fill = colour(0xA5341A, 0.9f);
        edge = 0.7f;
        break;

    case ButtonKind::Dim:
        fill = kPanel.with(0.4f);
        edge = 0.15f;
        break;

    case ButtonKind::Bare:
        break;
    }

    const bool bare = look.kind == ButtonKind::Bare;

    if (!bare)
    {
        canvas_.box(box, fill, 10.0f, kLight.with(edge), kLine);
    }

    if (usable && over(box))
    {
        const bool down = held_ == id;

        canvas_.box(box, down ? kInk.with(0.35f) : kLight.with(finger_ ? 0.0f : 0.07f), 10.0f);
    }

    const float opacity = look.kind == ButtonKind::Dim ? 0.45f : look.opacity;
    const float in = bare ? 0.0f : 20.0f;
    const float x = look.align == Align::Middle ? box.x + box.w / 2.0f : box.x + in;
    const float widest = box.w - (bare ? 0.0f : look.align == Align::Middle ? 16.0f : 36.0f);
    const Weight weight = look.kind == ButtonKind::Bare ? Weight::Regular : Weight::Strong;
    const float middle = box.y + box.h / 2.0f;
    const float size = letters(look.size);

    if (look.sub.empty())
    {
        write(x, middle + size * 0.35f, text, size, weight, opacity, look.align, widest);
    }
    else
    {
        write(x, middle - 4.0f, text, size, Weight::Strong, opacity, look.align, widest);
        write(x, middle + size * 0.95f, look.sub, letters(most(13.0f, look.size * 0.62f)), Weight::Regular,
              0.8f * opacity, look.align, widest);
    }

    ring(id, box, 10.0f);

    return done;
}

bool Ui::choice(std::string_view name, const Box& box, std::span<const std::string_view> texts, size_t& chosen,
                float size)
{
    const Id id = idOf(name);
    const bool usable = add(id, box, true);
    const size_t before = chosen;

    size = letters(size);

    // Where each part begins, and the last one's end: all as wide as one another, with larger letters as their words
    // are.
    const float each = box.w / static_cast<float>(texts.size());
    std::array<float, 9> begins{};
    const bool own = large_ && texts.size() < begins.size();

    if (own)
    {
        float words = 0.0f;

        for (size_t i = 0; i < texts.size(); ++i)
        {
            begins[i] = words;
            words += textWidth(texts[i], size, Weight::Strong);
        }

        const float spare = (box.w - words) / static_cast<float>(texts.size());

        for (size_t i = 0; i < texts.size(); ++i)
        {
            begins[i] += spare * static_cast<float>(i);
        }

        begins[texts.size()] = box.w;
    }

    const auto begin = [&](size_t i) { return own ? begins[i] : static_cast<float>(i) * each; };
    const auto wide = [&](size_t i) { return own ? begins[i + 1] - begins[i] : each; };

    if (usable && !used_ && focus_ == id && input_.kind == Input::Kind::Go)
    {
        if (input_.direction == Direction::Left && chosen > 0 && chosen < texts.size())
        {
            --chosen;
            used_ = true;
        }
        else if (input_.direction == Direction::Right && (chosen + 1 < texts.size() || chosen >= texts.size()))
        {
            chosen = chosen < texts.size() ? chosen + 1 : 0;
            used_ = true;
        }
    }

    const bool byKey = input_.kind == Input::Kind::Press;

    if (usable && pressed(id, box))
    {
        if (byKey)
        {
            chosen = chosen + 1 < texts.size() ? chosen + 1 : 0;
        }
        else
        {
            chosen = 0;

            while (chosen + 1 < texts.size() && input_.x - box.x >= begin(chosen + 1))
            {
                ++chosen;
            }
        }
    }

    canvas_.box(box, kWell.with(0.8f), 9.0f, kLight.with(0.28f), kLine);

    for (size_t i = 0; i < texts.size(); ++i)
    {
        const Box part{box.x + begin(i) + 3.0f, box.y + 3.0f, wide(i) - 6.0f, box.h - 6.0f};
        const bool on = i == chosen;

        if (on)
        {
            canvas_.box(part, kChosen, 7.0f, kLight.with(0.6f), kLine);
        }
        else if (usable && !finger_ && over(part))
        {
            canvas_.box(part, kLight.with(0.07f), 7.0f);
        }

        write(part.x + part.w / 2.0f, box.y + box.h / 2.0f + size * 0.35f, texts[i], size,
              on ? Weight::Strong : Weight::Regular, on ? 1.0f : 0.8f, Align::Middle, part.w - 4.0f);
    }

    ring(id, box, 9.0f);

    return chosen != before;
}

bool Ui::toggle(std::string_view name, const Box& box, bool& on)
{
    const Id id = idOf(name);
    const bool usable = add(id, box, true);
    const bool done = usable && pressed(id, box);

    on = done ? !on : on;

    const Box place{box.right() - 56.0f, box.y + (box.h - 30.0f) / 2.0f, 56.0f, 30.0f};

    canvas_.box(place, on ? kGreen : colour(0x33413E), 15.0f, kLight.with(0.5f), kLine);
    canvas_.box({place.x + (on ? 30.0f : 4.0f), place.y + 4.0f, 22.0f, 22.0f}, kLight, 11.0f);
    say(on ? "on" : "off");
    ring(id, place, 15.0f);

    return done;
}

bool Ui::slider(std::string_view name, const Box& box, float& value, float step)
{
    const Id id = idOf(name);
    const bool usable = add(id, box, true);
    const float before = value;
    constexpr float kKnob = 14.0f;
    const float from = box.x + kKnob;
    const float wide = box.w - 2.0f * kKnob;

    if (usable)
    {
        if (!used_ && focus_ == id && input_.kind == Input::Kind::Go &&
            (input_.direction == Direction::Left || input_.direction == Direction::Right))
        {
            value = within(value + (input_.direction == Direction::Left ? -step : step), 0.0f, 1.0f);
            used_ = true;
        }

        const bool down = input_.kind == Input::Kind::Down && !used_ && over(box);
        const bool tapped = pressed(id, box) && input_.kind == Input::Kind::Up && !slides_;

        // Where the page scrolls, a finger put on it may be about to drag the page.
        const bool waits = finger_ && scrolled_.elements && scrollOf(scrolled_.id).most > 0.0f;
        const bool moves = held_ == id && input_.kind == Input::Kind::Move;

        slides_ = (down && !waits) || (moves && away(x_ - downX_) > kDragFrom) || (slides_ && held_ == id);

        if ((down && !waits) || (moves && slides_) || (tapped && waits))
        {
            const float steps = within((x_ - from) / wide, 0.0f, 1.0f) / step;

            value = within(static_cast<float>(static_cast<int32_t>(steps + 0.5f)) * step, 0.0f, 1.0f);
            used_ = true;
        }
    }

    const float middle = box.y + box.h / 2.0f;

    canvas_.box({box.x, middle - 4.0f, box.w, 8.0f}, colour(0x33413E), 4.0f, kLight.with(0.2f), kLine);
    canvas_.box({box.x, middle - 4.0f, kKnob + wide * value, 8.0f}, colour(0x4FAE7D), 4.0f);

    const Box knob{from + wide * value - kKnob, middle - kKnob, 2.0f * kKnob, 2.0f * kKnob};

    canvas_.box(knob, kLight, kKnob);
    ring(id, knob, kKnob);

    return value != before;
}

float Ui::endWide(const Box& box) const
{
    return large_ && box.h > kFinger ? kFinger : box.h;
}

int32_t Ui::ends(Id id, const Box& box, bool usable, uint64_t each)
{
    const float end = endWide(box);
    const Box minus{box.x, box.y, end, box.h};
    const Box plus{box.right() - end, box.y, end, box.h};
    int32_t by = 0;

    if (usable)
    {
        if (!used_ && focus_ == id && input_.kind == Input::Kind::Go &&
            (input_.direction == Direction::Left || input_.direction == Direction::Right))
        {
            by = input_.direction == Direction::Left ? -1 : 1;
            used_ = true;
        }

        const bool key = input_.kind == Input::Kind::Press;

        if (pressed(id, box) && !key && repeated_ == 0)
        {
            by = minus.contains(downX_, downY_) && over(minus) ? -1
                 : plus.contains(downX_, downY_) && over(plus) ? 1
                                                               : 0;
        }

        if (held_ == id && input_.kind != Input::Kind::Up && (over(minus) || over(plus)))
        {
            moving_ = true;

            const uint64_t held = now_ - heldSince_;
            const uint64_t pause = each != 0 ? each : held < 1500 ? kRepeatEach : held < 3000 ? kRepeatEach / 2 : 14;

            if (held >= kRepeatFrom && now_ >= repeated_ + pause)
            {
                repeated_ = now_;
                by = over(minus) ? -1 : 1;
            }
        }
    }

    canvas_.box(box, kWell.with(0.8f), 9.0f, kLight.with(0.28f), kLine);

    for (const Box& side : {minus, plus})
    {
        canvas_.box(side, colour(held_ == id && over(side) ? 0x1C2826 : 0x2A3936), 9.0f, kLight.with(0.28f), kLine);
    }

    const float middle = box.y + box.h / 2.0f;

    canvas_.text(minus.x + minus.w / 2.0f, middle + 8.0f, "\u2212", 24.0f, kLight, Weight::Regular, Align::Middle);
    canvas_.text(plus.x + plus.w / 2.0f, middle + 8.0f, "+", 24.0f, kLight, Weight::Regular, Align::Middle);
    ring(id, box, 9.0f);

    return by;
}

int32_t Ui::stepper(std::string_view name, const Box& box, std::string_view text, float size)
{
    const Id id = idOf(name);
    const int32_t by = ends(id, box, add(id, box, true), 0);

    size = letters(size);
    write(box.x + box.w / 2.0f, box.y + box.h / 2.0f + size * 0.35f, text, size, Weight::Strong, 1.0f, Align::Middle,
          box.w - 2.0f * endWide(box) - (large_ ? 4.0f : 8.0f));

    return by;
}

Ui::NumberResult Ui::number(std::string_view name, const Box& box, std::string_view text, int32_t low, int32_t high,
                            float size)
{
    using Kind = Input::Kind;
    const Id id = idOf(name);
    const bool usable = add(id, box, true);
    const auto inHand = [&] { return number_.id == id; };
    NumberResult result;

    const auto put = [&](int32_t value)
    {
        result.typed = true;
        result.value = value < low ? low : value > high ? high : value;
    };

    // What is written is the number once the person goes on.
    const auto finish = [&]
    {
        const bool written = number_.digits != 0;
        const int32_t value = number_.minus ? -number_.value : number_.value;

        if (written && inHand())
        {
            put(value);
        }
        else if (written)
        {
            written_ = {number_.id, value};
        }

        number_ = {number_.id};

        return written && inHand();
    };

    if (usable && written_.id == id)
    {
        put(written_.value);
        written_ = {};
    }

    if (usable && inHand() && (focus_ != id || (input_.kind == Kind::Down && !over(box))))
    {
        finish();
        number_ = {};
    }

    const bool enter = usable && !used_ && focus_ == id && input_.kind == Kind::Press;
    const bool down = usable && !used_ && input_.kind == Kind::Down && over(box);
    const int32_t turned = ends(id, box, usable, inHand() ? kRepeatLarge : 0);
    const float end = endWide(box);
    const Box middle{box.x + end, box.y, box.w - 2.0f * end, box.h};

    if (enter || (down && (inHand() || over(middle))))
    {
        finish();

        if (enter || over(middle))
        {
            number_ = {inHand() ? Id{0} : id};
        }
    }
    else if (turned != 0 && !(inHand() && finish()))
    {
        result.by = turned;
        result.large = inHand();
    }
    else if (usable && !used_ && focus_ == id)
    {
        if (input_.kind == Kind::Text)
        {
            used_ = true;
            number_ = inHand() ? number_ : decltype(number_){id};

            const int32_t longest = -low > high ? -low : high;

            for (const char c : input_.text)
            {
                if (c == '-' && low < 0 && number_.digits == 0)
                {
                    number_.minus = !number_.minus;
                }
                else if (c >= '0' && c <= '9' && number_.value <= longest) // one digit too many: held to the highest
                {
                    number_.digits += number_.digits == 0 || number_.value != 0 ? 1 : 0; // no 0 before the others
                    number_.value = 10 * number_.value + (c - '0');
                }
            }
        }
        else if (inHand() && (input_.kind == Kind::Erase || input_.kind == Kind::Delete))
        {
            used_ = true;
            number_.minus = number_.minus && number_.digits != 0;
            number_.digits -= number_.digits != 0 ? 1 : 0;
            number_.value /= 10;
        }
        else if (inHand() && input_.kind == Kind::Back)
        {
            used_ = true;
            number_ = {};
        }
    }

    const bool taken = usable && focus_ == id && inHand();
    std::array<char, 16> words{};
    size_t at = words.size();

    if (taken && (number_.digits != 0 || number_.minus))
    {
        int32_t rest = number_.value;

        words[--at] = '_';

        for (int32_t i = 0; i < number_.digits; ++i, rest /= 10)
        {
            words[--at] = static_cast<char>('0' + rest % 10);
        }

        if (number_.minus)
        {
            words[--at] = '-';
        }

        text = {&words[at], words.size() - at};
    }

    size = letters(size);

    const float room = middle.w - (large_ ? 4.0f : 8.0f);
    const float line = box.y + box.h / 2.0f;

    if (taken || (usable && !finger_ && over(middle)))
    {
        const float wide = least(textWidth(text, size, Weight::Strong) + 12.0f, room);

        canvas_.box({middle.x + (middle.w - wide) / 2.0f, line - size * 0.75f, wide, size * 1.5f},
                    taken ? kGreen.with(0.9f) : kLight.with(0.12f), 5.0f);
    }

    write(box.x + box.w / 2.0f, line + size * 0.35f, text, size, Weight::Strong, 1.0f, Align::Middle, room);

    if (taken && !finger_)
    {
        typing_ = true;
        typingLines_ = false;
        typedInto_ = id;
        typingBox_ = box;
        typingCaret_ = box.w / 2.0f;
    }

    return result;
}

Ui::ClockResult Ui::clock(std::string_view name, const Box& box, int32_t now, bool seconds, int32_t usual, float size)
{
    using Kind = Input::Kind;
    constexpr std::array<int32_t, 3> kEach{3600, 60, 1};
    constexpr std::array<int32_t, 3> kMany{24, 60, 60};
    const Id id = idOf(name);
    const bool usable = add(id, box, true);
    const size_t parts = seconds ? 3 : 2;
    const float from = box.x + box.h;
    const float each = (box.w - 2.0f * box.h) / static_cast<float>(parts);
    const auto inHand = [&] { return clock_.id == id && clock_.part < parts; };
    ClockResult result;
    int32_t time = now;

    const auto write = [&](int32_t value)
    {
        time += (value - time / kEach[clock_.part] % kMany[clock_.part]) * kEach[clock_.part];
        result.typed = time;
        clock_.digit = -1;
    };

    // A digit alone is a number too, once the person goes on.
    const auto finish = [&]
    {
        const bool alone = inHand() && clock_.digit >= 0;

        if (alone)
        {
            write(clock_.digit);
        }

        return alone;
    };

    const auto next = [&] { clock_.part = clock_.part + 1 < parts ? clock_.part + 1 : clock_.part; };

    if (usable && clock_.id == id && (focus_ != id || (input_.kind == Kind::Down && !over(box))))
    {
        finish();
        clock_ = {};
    }

    const bool enter = usable && !used_ && focus_ == id && input_.kind == Kind::Press;
    const bool down = usable && !used_ && input_.kind == Kind::Down && over(box);
    const int32_t turned = ends(id, box, usable, inHand() && clock_.part == 0 ? kRepeatLarge : 0);

    if (down)
    {
        finish();

        const float in = (x_ - from) / each;

        if (in >= 0.0f && in < static_cast<float>(parts))
        {
            clock_ = {id, static_cast<size_t>(in), -1};
        }
        else if (clock_.id != id)
        {
            clock_ = {id, kNone, -1};
        }
    }
    else if (enter)
    {
        const bool alone = finish();

        if (!inHand())
        {
            clock_ = {id, 0, -1};
        }
        else if (alone || clock_.part + 1 < parts)
        {
            next();
        }
        else
        {
            clock_ = {};
        }
    }
    else if (turned != 0 && !finish())
    {
        result.by = turned * (inHand() ? kEach[clock_.part] : usual);
    }
    else if (usable && !used_ && focus_ == id)
    {
        if (input_.kind == Kind::Text)
        {
            used_ = true;
            clock_ = inHand() ? clock_ : decltype(clock_){id, 0, -1};

            for (const char c : input_.text)
            {
                const int32_t digit = c - '0';

                if (digit < 0 || digit > 9)
                {
                    if (finish()) // a colon after a single digit
                    {
                        next();
                    }
                }
                else if (clock_.digit < 0 && 10 * digit < kMany[clock_.part])
                {
                    clock_.digit = digit;
                }
                else if (const int32_t both = 10 * (clock_.digit < 0 ? 0 : clock_.digit) + digit;
                         both < kMany[clock_.part])
                {
                    write(both);
                    next();
                }
            }
        }
        else if (inHand() && (input_.kind == Kind::Erase || input_.kind == Kind::Delete))
        {
            used_ = true;
            clock_.digit = -1;
        }
        else if (inHand() && input_.kind == Kind::Back)
        {
            used_ = true;
            clock_ = {};
        }
    }

    size = letters(size);

    const float two = textWidth("00", size, Weight::Strong);
    const float colon = textWidth(":", size, Weight::Strong) + 2.0f;
    const float middle = box.y + box.h / 2.0f;
    float x = box.x + box.w / 2.0f - (two * static_cast<float>(parts) + colon * static_cast<float>(parts - 1)) / 2.0f;
    std::array<char, 8> words{};

    for (size_t i = 0; i < parts; ++i)
    {
        const int32_t value = time / kEach[i] % kMany[i];
        const bool taken = usable && focus_ == id && inHand() && clock_.part == i;
        const bool begun = taken && clock_.digit >= 0;
        char* text = &words[i * 3];

        text[0] = static_cast<char>('0' + (begun ? clock_.digit : value / 10));
        text[1] = begun ? '_' : static_cast<char>('0' + value % 10);

        const float at = from + each * static_cast<float>(i);
        const bool under = usable && !finger_ && over({at, box.y, each, box.h});

        if (taken || under)
        {
            canvas_.box({x - 4.0f, middle - size * 0.75f, two + 8.0f, size * 1.5f},
                        taken ? kGreen.with(0.9f) : kLight.with(0.12f), 5.0f);
        }

        const float line = middle + size * 0.35f;

        canvas_.text(x + two / 2.0f, line, {text, 2}, size, kLight, Weight::Strong, Align::Middle);
        x += two;

        if (i + 1 < parts)
        {
            text[2] = ':';
            canvas_.text(x + colon / 2.0f, line, ":", size, kLight, Weight::Strong, Align::Middle);
            x += colon;
        }
    }

    say({words.data(), parts * 3 - 1});

    if (usable && focus_ == id && inHand() && !finger_)
    {
        typing_ = true;
        typingLines_ = false;
        typedInto_ = id;
        typingBox_ = box;
        typingCaret_ = box.w / 2.0f;
    }

    return result;
}

bool Ui::field(std::string_view name, const Box& box, std::span<char> text, size_t& length, std::string_view empty,
               float size)
{
    using Kind = Input::Kind;
    const Id id = idOf(name);
    const bool usable = add(id, box, true);
    constexpr float kIn = 20.0f;
    const float seen = box.w - 2.0f * kIn;
    const bool was = typedInto_ == id;

    size = letters(size);

    EditedText edited{text, length, caret_, anchor_};
    const auto words = [&] { return edited.words(); };

    if (usable)
    {
        const bool down = input_.kind == Kind::Down && !used_ && over(box);
        const bool enter = input_.kind == Kind::Press;

        entered_ = pressed(id, box) && enter ? id : entered_;

        if (focus_ == id && !was)
        {
            caret_ = length;
            anchor_ = 0; // all of it, so that typing begins anew
            fieldShift_ = 0.0f;
        }

        if (focus_ == id || down) // else they are another field's
        {
            caret_ = caret_ < length ? caret_ : length;
            anchor_ = anchor_ < length ? anchor_ : length;
        }

        if (down || (held_ == id && input_.kind == Kind::Move))
        {
            const float at = x_ - box.x - kIn + fieldShift_;

            caret_ = at <= 0.0f ? 0 : textFitting(words(), size, at + size * 0.25f);
            anchor_ = down ? caret_ : anchor_;
            used_ = true;
        }

        if (focus_ == id && !used_)
        {
            used_ = true;

            const auto moveTo = [&](size_t at) { edited.moveTo(at, input_.shift); };

            switch (input_.kind)
            {
            case Kind::Text:
                edited.put(input_.text, false);
                break;

            case Kind::Erase:
                edited.erase();
                break;

            case Kind::Delete:
                edited.deleteAfter();
                break;

            case Kind::Home:
                moveTo(0);
                break;

            case Kind::End:
                moveTo(length);
                break;

            case Kind::SelectAll:
                anchor_ = 0;
                caret_ = length;
                break;

            case Kind::Copy:
            case Kind::Cut:
                if (keepCopy(words().substr(edited.low(), edited.high() - edited.low())) && input_.kind == Kind::Cut)
                {
                    edited.take(edited.low(), edited.high());
                }

                break;

            case Kind::Go:
                if (input_.direction == Direction::Left)
                {
                    moveTo(edited.selected() && !input_.shift ? edited.low() : letterBefore(words(), caret_));
                }
                else if (input_.direction == Direction::Right)
                {
                    moveTo(edited.selected() && !input_.shift ? edited.high() : letterAfter(words(), caret_));
                }
                else
                {
                    used_ = false; // up and down leave it
                }

                break;

            case Kind::Back:
                focus_ = 0;
                break;

            default:
                used_ = false;
                break;
            }
        }
    }

    canvas_.box(box, kWell.with(0.8f), 10.0f, kLight.with(focus_ == id ? 0.75f : 0.28f), kLine);

    const float line = box.y + box.h / 2.0f + size * 0.35f;
    const Box before = canvas_.clip({box.x + kIn - 4.0f, box.y, seen + 8.0f, box.h});

    if (length == 0)
    {
        write(box.x + kIn, line, empty, size, Weight::Regular, 0.6f);
    }

    if (focus_ == id && enabled_)
    {
        const float at = textWidth(words().substr(0, caret_), size);

        fieldShift_ = within(fieldShift_, at - seen, at);
        fieldShift_ = most(0.0f, least(fieldShift_, most(0.0f, textWidth(words(), size) - seen)));

        const float x = box.x + kIn - fieldShift_;

        if (edited.selected())
        {
            const float a = textWidth(words().substr(0, edited.low()), size);
            const float b = textWidth(words().substr(0, edited.high()), size);

            canvas_.box({x + a, line - size, b - a, size * 1.3f}, kGreen.with(0.8f), 2.0f);
        }

        write(x, line, words(), size);
        canvas_.box({x + at - 0.75f, line - size, 1.5f, size * 1.3f}, kLight);
        typing_ = true;
        typingLines_ = false;
        typedInto_ = id;
        typingBox_ = box;
        typingCaret_ = kIn + at - fieldShift_;
    }
    else if (length != 0)
    {
        write(box.x + kIn, line, words(), size, Weight::Regular, 1.0f, Align::Left, seen);
    }

    canvas_.unclip(before);

    return edited.changed;
}

bool Ui::typing(Box& place, float& caret) const
{
    if (!typing_)
    {
        return false;
    }

    place = inPixels(typingBox_);
    caret = typingCaret_ * unit_;

    return true;
}

bool Ui::keepCopy(std::string_view words)
{
    if (words.empty() || words.size() >= copied_.size())
    {
        return false;
    }

    copiedSize_ = 0;

    for (const char c : words)
    {
        copied_[copiedSize_++] = c;
    }

    return true;
}

bool Ui::takePaste()
{
    const bool wanted = pasteWanted_;

    pasteWanted_ = false;

    return wanted;
}

std::string_view Ui::takeCopied()
{
    const std::string_view text(copied_.data(), copiedSize_);

    copied_[copiedSize_] = '\0';
    copiedSize_ = 0;

    return text;
}

// ---- what is scrolled

Ui::Scroll& Ui::scrollOf(Id id)
{
    Scroll* oldest = &scrolls_[0];

    for (Scroll& scroll : scrolls_)
    {
        if (scroll.id == id)
        {
            scroll.used = builds_;
            return scroll;
        }

        oldest = scroll.used < oldest->used ? &scroll : oldest;
    }

    *oldest = Scroll{};
    oldest->id = id;
    oldest->used = builds_;

    return *oldest;
}

void Ui::scrollBy(Scroll& scroll, const Box& box, float content, bool elements)
{
    using Kind = Input::Kind;

    // A slider under the finger is moved, not the page, when the finger goes along it.
    const bool along = elements && held_ != 0 && (slides_ || away(x_ - downX_) > away(y_ - downY_));

    scroll.most = most(0.0f, content - box.h);

    const float passed =
        static_cast<float>(now_ > last_ ? least(static_cast<float>(now_ - last_), 100.0f) : 0.0f) / 1000.0f;

    if (enabled_ && !used_)
    {
        if (input_.kind == Kind::Wheel && box.contains(input_.x, input_.y))
        {
            scroll.at -= input_.scroll * kNotch;
            scroll.speed = 0.0f;
            used_ = true;
        }
        else if (input_.kind == Kind::Down && over(box))
        {
            scroll.speed = 0.0f; // a finger put on it stops it

            if (!finger_ && scroll.most > 0.0f && x_ >= box.right() - kBarWide)
            {
                bar_ = scroll.id;
                used_ = true;
            }
        }
        else if (input_.kind == Kind::Move && bar_ == scroll.id)
        {
            const float bar = most(30.0f, box.h * box.h / content);

            scroll.at = scroll.most * within((y_ - box.y - bar / 2.0f) / most(1.0f, box.h - bar), 0.0f, 1.0f);
            used_ = true;
        }
        else if (input_.kind == Kind::Move && finger_ && box.contains(downX_, downY_))
        {
            if (dragged_ == 0 && away(y_ - downY_) > kDragFrom && !along)
            {
                dragged_ = scroll.id;
                held_ = 0;
                dragY_ = y_;
                dragTime_ = now_;
            }
            else if (dragged_ == scroll.id)
            {
                const float by = dragY_ - y_;
                const float time = static_cast<float>(now_ - dragTime_) / 1000.0f;

                scroll.at += by;

                if (time > 0.0f)
                {
                    scroll.speed = scroll.speed * 0.4f + by / time * 0.6f;
                }

                dragY_ = y_;
                dragTime_ = now_;
                used_ = true;
            }
        }
        else if (input_.kind == Kind::Up && dragged_ == scroll.id)
        {
            // Held still before it was let go: it stays where it is.
            scroll.speed = now_ - dragTime_ > 80 ? 0.0f : scroll.speed;
            moving_ = moving_ || scroll.speed != 0.0f;
            used_ = true;
        }
    }

    if (dragged_ != scroll.id && scroll.speed != 0.0f)
    {
        scroll.at += scroll.speed * passed;
        scroll.speed -= scroll.speed * least(1.0f, 2.8f * passed);

        if (away(scroll.speed) < 12.0f || scroll.at <= 0.0f || scroll.at >= scroll.most)
        {
            scroll.speed = 0.0f;
        }

        moving_ = moving_ || scroll.speed != 0.0f;
    }

    scroll.at = within(scroll.at, 0.0f, scroll.most);
}

void Ui::scrollBar(const Scroll& scroll, const Box& box, float content)
{
    if (scroll.most <= 0.0f)
    {
        return;
    }

    const float bar = most(30.0f, box.h * box.h / content);
    const bool held = bar_ == scroll.id || (!finger_ && box.contains(x_, y_) && x_ >= box.right() - kBarWide);
    const float wide = held ? 8.0f : 4.0f;

    canvas_.box({box.right() - wide, box.y + (box.h - bar) * scroll.at / scroll.most, wide, bar},
                kLight.with(held ? 0.7f : 0.5f), wide / 2.0f);
}

void Ui::toStart(std::string_view name)
{
    Scroll& scroll = scrollOf(idOf(name));

    scroll.at = 0.0f;
    scroll.speed = 0.0f;
}

void Ui::show(std::string_view name, size_t index)
{
    scrollOf(idOf(name)).wanted = index;
}

void Ui::beginList(std::string_view name, const Box& box, float rowHeight, size_t count, size_t& chosen, size_t& first,
                   size_t& last)
{
    using Kind = Input::Kind;
    const Id id = idOf(name);
    const bool usable = add(id, box, count != 0);
    Scroll& scroll = scrollOf(id);

    list_.id = id;
    list_.box = box;
    list_.rowHeight = rowHeight;
    list_.count = count;
    list_.chosen = &chosen;
    list_.result = {};

    // Its end lies on a whole row at the top too.
    const float beyond = rowHeight * static_cast<float>(count) - box.h;

    list_.content = beyond > 0.0f ? box.h + wholeRows(beyond, rowHeight) : box.h;
    scrollBy(scroll, box, list_.content);

    if (usable && !used_ && focus_ == id && count != 0)
    {
        const size_t page = static_cast<size_t>(most(1.0f, box.h / rowHeight - 1.0f));
        size_t to = chosen < count ? chosen : 0;
        bool moved = true;
        const bool none = chosen >= count;

        switch (input_.kind)
        {
        case Kind::Go:
            if (input_.direction == Direction::Up && (to > 0 || none))
            {
                to = none ? 0 : to - 1;
            }
            else if (input_.direction == Direction::Down && (to + 1 < count || none))
            {
                to = none ? 0 : to + 1;
            }
            else
            {
                moved = false;
            }

            break;

        case Kind::PageUp:
            to = to > page ? to - page : 0;
            break;

        case Kind::PageDown:
            to = to + page < count ? to + page : count - 1;
            break;

        case Kind::Home:
            to = 0;
            break;

        case Kind::End:
            to = count - 1;
            break;

        case Kind::Press:
            keys_ = true;
            list_.result.activated = chosen < count;
            used_ = true;
            moved = false;
            break;

        default:
            moved = false;
            break;
        }

        if (moved)
        {
            list_.result.chosen = to != chosen;
            chosen = to;
            scroll.wanted = to;
            scroll.speed = 0.0f;
            used_ = true;
        }
    }

    if (usable && input_.kind != Kind::Press && pressed(id, box))
    {
        const size_t at = static_cast<size_t>(most(0.0f, (y_ - box.y + scroll.at) / rowHeight));

        if (at < count)
        {
            const bool twice = lastRowList_ == id && lastRow_ == at && now_ - lastRowTime_ < kTwice;

            list_.result.chosen = true;
            list_.result.tapped = true;
            list_.result.activated = twice;
            chosen = at;
            lastRowList_ = id;
            lastRow_ = twice ? kNone : at;
            lastRowTime_ = now_;
        }
    }

    if (scroll.wanted != kNone)
    {
        const float top = rowHeight * static_cast<float>(scroll.wanted);

        if (scroll.wanted < count)
        {
            // A row beside it stays seen, so that it is plain that the list goes on.
            scroll.at = within(scroll.at, top + 2.0f * rowHeight - box.h, top - rowHeight);

            // Moved for it, the list begins with a whole row.
            scroll.at = within(wholeRows(scroll.at, rowHeight), 0.0f, scroll.most);
        }

        scroll.wanted = kNone;
    }

    list_.at = scroll.at;
    first = static_cast<size_t>(scroll.at / rowHeight);
    last = static_cast<size_t>((scroll.at + box.h) / rowHeight) + 1;
    last = last < count ? last : count;
    first = first < last ? first : last;
    list_.clipBefore = canvas_.clip(box);

    if (usable && !finger_ && over(box) && bar_ == 0)
    {
        const size_t at = static_cast<size_t>(most(0.0f, (y_ - box.y + scroll.at) / rowHeight));

        if (at < count && at != chosen)
        {
            canvas_.box(row(at).inner(1.0f), kLight.with(0.05f), 8.0f);
        }
    }

    if (chosen >= first && chosen < last)
    {
        canvas_.box(row(chosen).inner(1.0f), kChosen.with(0.95f), 8.0f, kLight.with(0.6f), kLine);
    }
}

Box Ui::row(size_t index) const
{
    return {list_.box.x, list_.box.y + list_.rowHeight * static_cast<float>(index) - list_.at, list_.box.w - 6.0f,
            list_.rowHeight};
}

Ui::ListResult Ui::endList()
{
    canvas_.unclip(list_.clipBefore);
    scrollBar(scrollOf(list_.id), list_.box, list_.content);
    ring(list_.id, list_.box, 8.0f);
    list_.id = 0;

    return list_.result;
}

float Ui::beginScroll(std::string_view name, const Box& box, float content, float lineHeight)
{
    using Kind = Input::Kind;
    const Id id = idOf(name);
    Scroll& scroll = scrollOf(id);

    scrollBy(scroll, box, content);

    const bool usable = scroll.most > 0.0f && add(id, box, true);

    if (usable && !used_ && focus_ == id)
    {
        const float before = scroll.at;
        float by = 0.0f;

        switch (input_.kind)
        {
        case Kind::Go:
            by = input_.direction == Direction::Up     ? -lineHeight * 2.0f
                 : input_.direction == Direction::Down ? lineHeight * 2.0f
                                                       : 0.0f;
            break;
        case Kind::PageUp:
            by = lineHeight - box.h;
            break;
        case Kind::PageDown:
            by = box.h - lineHeight;
            break;
        case Kind::Home:
            by = -scroll.at;
            break;
        case Kind::End:
            by = scroll.most - scroll.at;
            break;
        default:
            break;
        }

        scroll.at = within(scroll.at + by, 0.0f, scroll.most);
        used_ = scroll.at != before; // at its end the next element's turn comes
    }

    if (usable && !used_ && input_.kind == Kind::Down && over(box))
    {
        focus_ = id;
        used_ = true;
    }

    scrolled_ = {id, box, canvas_.clip(box), content, usable, false};

    return box.y - scroll.at;
}

float Ui::beginElements(std::string_view name, const Box& box, float content, float around)
{
    const Id id = idOf(name);
    Scroll& scroll = scrollOf(id);

    scrollBy(scroll, box, content, true);
    scrolled_ = {id, box, canvas_.clip(box), content, false, true};
    elements_ = {id, box, around};

    return box.y - scroll.at;
}

void Ui::endScroll()
{
    canvas_.unclip(scrolled_.clipBefore);
    scrollBar(scrollOf(scrolled_.id), scrolled_.box, scrolled_.content);

    if (scrolled_.usable)
    {
        ring(scrolled_.id, scrolled_.box.inner(-6.0f), 8.0f);
    }

    scrolled_ = {};
}

void Ui::longText(std::string_view name, const Box& box, std::string_view text, float size, float lineHeight,
                  float opacity)
{
    const float wide = box.w - 18.0f;

    lineHeight = lines(size, lineHeight);
    size = letters(size);

    float content = 0.0f;

    for (size_t at = 0; at < text.size();)
    {
        size_t next = 0;

        lineOfText(text.substr(at), size, wide, next);
        at += next;
        content += lineHeight;
    }

    say(text);

    float y = beginScroll(name, box, content, lineHeight);

    for (size_t at = 0; at < text.size() && y < box.bottom();)
    {
        size_t next = 0;
        const std::string_view rest = text.substr(at);
        const size_t length = lineOfText(rest, size, wide, next);

        if (y + lineHeight > box.y)
        {
            canvas_.text(box.x, y + lineHeight * 0.5f + size * 0.35f, rest.substr(0, length), size,
                         kLight.with(opacity));
        }

        y += lineHeight;
        at += next;
    }

    endScroll();
}

Ui::TurnResult Ui::turntable(std::string_view name, const Box& box)
{
    using Kind = Input::Kind;
    constexpr float kKeyTurn = 30.0f; // points an arrow is worth
    const Id id = idOf(name);
    TurnResult result;
    const bool usable = add(id, box, true);

    if (focus_ != id)
    {
        inHand_ = inHand_ == id ? 0 : inHand_;
    }

    if (usable && !used_)
    {
        if (held_ == id && (input_.kind == Kind::Move || input_.kind == Kind::Up))
        {
            result.across = input_.x - turnedX_;
            result.down = input_.y - turnedY_;
            turnedX_ = input_.x;
            turnedY_ = input_.y;
            used_ = true;
        }
        else if (input_.kind == Kind::Down && over(box))
        {
            turnedX_ = input_.x;
            turnedY_ = input_.y;
            held_ = id;
            focus_ = id;
            used_ = true;
        }
        else if (input_.kind == Kind::Wheel && box.contains(input_.x, input_.y))
        {
            result.nearer = input_.amount;
            used_ = true;
        }
        else if (focus_ == id && input_.kind == Kind::Press)
        {
            inHand_ = inHand_ == id ? 0 : id;
            keys_ = true;
            used_ = true;
        }
        else if (inHand_ == id)
        {
            used_ = true;

            switch (input_.kind)
            {
            case Kind::Go:
                result.across = input_.direction == Direction::Left    ? -kKeyTurn
                                : input_.direction == Direction::Right ? kKeyTurn
                                                                       : 0.0f;
                result.down = input_.direction == Direction::Up     ? -kKeyTurn
                              : input_.direction == Direction::Down ? kKeyTurn
                                                                    : 0.0f;
                break;

            case Kind::PageUp:
                result.nearer = 1.0f;
                break;

            case Kind::PageDown:
                result.nearer = -1.0f;
                break;

            case Kind::Back:
                inHand_ = 0;
                break;

            default:
                used_ = false;
                break;
            }
        }
    }

    result.inHand = inHand_ == id;

    if (result.inHand)
    {
        canvas_.box(box.inner(2.0f), {0, 0, 0, 0}, 10.0f, kGreen, 2.0f);
    }
    else
    {
        ring(id, box.inner(5.0f), 8.0f);
    }

    return result;
}

// ---- the keys

void Ui::leaveField()
{
    if (typing_)
    {
        focus_ = 0;
        typing_ = false;
    }
}

void Ui::focus(std::string_view name)
{
    focus_ = idOf(name);
}

bool Ui::focused(std::string_view name) const
{
    return focus_ == idOf(name);
}

bool Ui::find(std::string_view name, Box& place) const
{
    const Id id = idOf(name);

    for (size_t i = 0; i < itemCount_; ++i)
    {
        if (items_[i].id == id)
        {
            place = items_[i].box;
            return items_[i].usable;
        }
    }

    return false;
}

// The box of elements moved so that the element the keys came to is seen: from the next build on.
void Ui::follow(const Item& item)
{
    if (!item.scrolled || elements_.id == 0)
    {
        return;
    }

    Scroll& scroll = scrollOf(elements_.id);
    const float above = item.box.y - elements_.around - elements_.box.y;
    const float below = item.box.bottom() + elements_.around - elements_.box.bottom();

    scroll.speed = 0.0f;
    scroll.at = within(scroll.at + (above < 0.0f ? above : below > 0.0f ? below : 0.0f), 0.0f, scroll.most);
}

void Ui::moveFocus()
{
    size_t at = kNone;
    size_t first = kNone;
    size_t last = kNone;

    for (size_t i = 0; i < itemCount_; ++i)
    {
        if (items_[i].usable)
        {
            first = first == kNone ? i : first;
            last = i;
            at = items_[i].id == focus_ ? i : at;
        }
    }

    if (first == kNone)
    {
        return;
    }

    if (at == kNone)
    {
        const Item& to = items_[input_.kind == Input::Kind::Previous ? last : first];

        focus_ = to.id;
        follow(to);

        return;
    }

    if (input_.kind != Input::Kind::Go)
    {
        const bool on = input_.kind == Input::Kind::Next;
        size_t i = at;

        do
        {
            i = on ? (i + 1) % itemCount_ : (i + itemCount_ - 1) % itemCount_;
        } while (!items_[i].usable);

        focus_ = items_[i].id;
        follow(items_[i]);

        return;
    }

    // The nearest that way: how far its edge is, and how far aside it lies.
    const Box& from = items_[at].box;
    const bool across = input_.direction == Direction::Left || input_.direction == Direction::Right;
    const bool forward = input_.direction == Direction::Right || input_.direction == Direction::Down;
    float best = 0.0f;
    size_t found = kNone;

    for (size_t i = 0; i < itemCount_; ++i)
    {
        if (i == at || !items_[i].usable)
        {
            continue;
        }

        const Box& to = items_[i].box;
        const float ahead = across ? (forward ? to.x - from.right() : from.x - to.right())
                                   : (forward ? to.y - from.bottom() : from.y - to.bottom());

        if (ahead < -4.0f)
        {
            continue;
        }

        const float aside = across ? most(0.0f, most(to.y - from.bottom(), from.y - to.bottom()))
                                   : most(0.0f, most(to.x - from.right(), from.x - to.right()));
        const float middles = across ? away(to.y + to.h / 2.0f - from.y - from.h / 2.0f)
                                     : away(to.x + to.w / 2.0f - from.x - from.w / 2.0f);
        const float cost = most(0.0f, ahead) + aside * 3.0f + middles * 0.1f;

        if (found == kNone || cost < best)
        {
            best = cost;
            found = i;
        }
    }

    if (found != kNone)
    {
        focus_ = items_[found].id;
        follow(items_[found]);
    }
}

} // namespace reborn::ui
