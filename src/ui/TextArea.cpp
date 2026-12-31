#include "ui/TextArea.h"

#include "ui/Font.h"
#include "ui/Ui.h"

#include <iterator>

namespace reborn::ui
{

namespace
{
constexpr float kIn = 16.0f;           // from the field's edge to the text
constexpr float kAboveKeyboard = 0.5f; // of the window's height
constexpr float kTools = 56.0f;        // the row of a finger's buttons
constexpr uint64_t kTwice = 450;       // ms between two presses that take a word
constexpr uint64_t kHeldLong = 500;    // ms a finger is held before it takes a word
constexpr float kPageOverlap = 1.0f;   // lines seen on both pages
constexpr std::string_view kToolNames[] = {"ALL", "COPY", "CUT", "PASTE", "DONE"};

bool ofWord(char c)
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' ||
           static_cast<uint8_t>(c) >= 0x80;
}

float between(float v, float low, float high)
{
    return v < low ? low : v > high ? high : v;
}

float most0(float v)
{
    return v > 0.0f ? v : 0.0f;
}

TextLine lineFrom(size_t start, size_t index, std::string_view text, float size, float width)
{
    size_t next = 0;
    const size_t bytes = lineOfText(text.substr(start), size, width, next);
    TextLine line{start, start + bytes, start + next, index, false};

    line.last = line.next >= text.size() && !(next > 0 && text[line.next - 1] == '\n');

    return line;
}

// The byte of the line under `x` from the text's left edge.
size_t placeIn(const TextLine& line, std::string_view text, float size, float x)
{
    const std::string_view words = text.substr(line.start, line.end - line.start);
    size_t at = x <= 0.0f ? 0 : textFitting(words, size, x);

    if (at < words.size() && x > 0.0f)
    {
        // In a letter's later half it is behind it.
        const size_t after = letterAfter(words, at);
        const float half = (textWidth(words.substr(0, at), size) + textWidth(words.substr(0, after), size)) / 2.0f;

        at = x > half ? after : at;
    }

    // The end of a word cut in two is the next line's start: here the place before its last letter.
    return line.start + at == line.next && !line.last ? letterBefore(text, line.next) : line.start + at;
}
} // namespace

void EditedText::take(size_t from, size_t to)
{
    for (size_t i = to; i < length; ++i)
    {
        room[from + i - to] = room[i];
    }

    length -= to - from;
    caret = from;
    anchor = from;
    changed = changed || to != from;
}

bool EditedText::put(std::string_view more, bool lines)
{
    const auto dropped = [&](size_t i)
    { return lines && more[i] == '\r' && i + 1 < more.size() && more[i + 1] == '\n'; };
    size_t bytes = 0;

    for (size_t i = 0; i < more.size(); ++i)
    {
        bytes += dropped(i) ? 0 : 1;
    }

    if (length - (high() - low()) + bytes > room.size())
    {
        return false; // nothing of it, so that no letter is cut
    }

    take(low(), high());

    for (size_t i = length; i > caret; --i)
    {
        room[i - 1 + bytes] = room[i - 1];
    }

    for (size_t i = 0; i < more.size(); ++i)
    {
        if (!dropped(i))
        {
            const bool end = more[i] == '\n' || more[i] == '\r';

            room[caret++] = end ? (lines ? '\n' : ' ') : more[i] == '\t' ? ' ' : more[i];
        }
    }

    length += bytes;
    anchor = caret;
    changed = changed || bytes != 0;

    return true;
}

void EditedText::erase()
{
    take(selected() ? low() : letterBefore(words(), caret), high());
}

void EditedText::deleteAfter()
{
    const size_t from = low();

    take(from, selected() ? high() : letterAfter(words(), caret));
}

void EditedText::selectWord(size_t at)
{
    anchor = at;
    caret = at;

    while (anchor > 0 && ofWord(room[anchor - 1]))
    {
        --anchor;
    }

    while (caret < length && ofWord(room[caret]))
    {
        ++caret;
    }
}

TextLine firstLine(std::string_view text, float size, float width)
{
    return lineFrom(0, 0, text, size, width);
}

TextLine lineAfter(const TextLine& line, std::string_view text, float size, float width)
{
    return lineFrom(line.next, line.index + 1, text, size, width);
}

bool Ui::textArea(std::string_view name, const Box& box, std::span<char> text, size_t& length, std::string_view empty,
                  float size, float lineHeight)
{
    using Kind = Input::Kind;
    const Id id = idOf(name);
    const bool usable = add(id, box, true);
    const bool was = typedInto_ == id;

    // A finger has no keys to copy with: a row of buttons above the text, where the system's keyboard never is.
    const bool row = finger_;
    const bool tools = usable && row && focus_ == id;
    const float head = row ? kTools : 10.0f;
    const Box view{box.x + kIn, box.y + head, box.w - 2.0f * kIn + 10.0f, box.h - head - 10.0f}; // the bar at its right
    const float wide = view.w - 14.0f;
    EditedText edited{text, length, caret_, anchor_};

    const auto lineWith = [&](const auto& found)
    {
        TextLine line = firstLine(edited.words(), size, wide);

        while (!line.last && !found(line))
        {
            line = lineAfter(line, edited.words(), size, wide);
        }

        return line;
    };

    const auto caretLine = [&] { return lineWith([&](const TextLine& line) { return line.has(caret_); }); };
    const auto lineNumber = [&](size_t index)
    { return lineWith([&](const TextLine& line) { return line.index == index; }); };
    const auto content = [&]
    { return static_cast<float>(lineWith([](const TextLine&) { return false; }).index + 1) * lineHeight; };
    const auto across = [&](const TextLine& line)
    { return textWidth(edited.words().substr(line.start, caret_ - line.start), size); };

    // The system's keyboard takes the window's lower half: typed into by a finger, the cursor is kept above it, and the
    // text's end can be scrolled there.
    const auto spare = [&]
    {
        const float open = height_ * kAboveKeyboard - view.y;

        return row && focus_ == id && open >= 2.0f * lineHeight && open < view.h ? view.h - open : 0.0f;
    };

    Scroll& scroll = scrollOf(id);

    const auto underPointer = [&]
    {
        const float line = (y_ - view.y + scroll.at) / lineHeight;

        return placeIn(lineNumber(line > 0.0f ? static_cast<size_t>(line) : 0), edited.words(), size, x_ - view.x);
    };

    const auto toolBox = [&](size_t i)
    {
        const float each = (box.w - 2.0f * kIn + 8.0f) / 5.0f;

        return Box{box.x + kIn + each * static_cast<float>(i), box.y + 6.0f, each - 8.0f, 46.0f};
    };

    bool follow = false; // the cursor brought into view

    if (usable)
    {
        if (focus_ == id && !was)
        {
            // Come to: at its start, nothing selected (a whole briefing is not to be lost by one letter).
            caret_ = 0;
            anchor_ = 0;
            areaColumn_ = -1.0f;
        }

        if (focus_ == id)
        {
            caret_ = caret_ < length ? caret_ : length;
            anchor_ = anchor_ < length ? anchor_ : length;
        }

        for (size_t i = 0; tools && !used_ && i < std::size(kToolNames); ++i)
        {
            const Id tool = id + 1 + static_cast<Id>(i);

            if (input_.kind == Kind::Down && over(toolBox(i)))
            {
                held_ = tool;
                used_ = true;
            }
            else if (input_.kind == Kind::Up && held_ == tool)
            {
                used_ = true;

                if (over(toolBox(i)))
                {
                    constexpr Kind kDoes[] = {Kind::SelectAll, Kind::Copy, Kind::Cut, Kind::None, Kind::Back};

                    pasteWanted_ = pasteWanted_ || kDoes[i] == Kind::None;
                    input_.kind = kDoes[i];
                    used_ = kDoes[i] == Kind::None;
                    held_ = 0;

                    break;
                }
            }
        }

        // A finger held still takes the word under it; moved on, the selection goes with it in place of the text.
        const bool holds = held_ == id && finger_;

        if (holds && !selecting_ && now_ >= heldSince_ + kHeldLong)
        {
            edited.selectWord(underPointer());
            selecting_ = true;
        }

        const bool drags = held_ == id && (!finger_ || selecting_);

        if (drags && !used_ && input_.kind == Kind::Move)
        {
            caret_ = underPointer();
            follow = true;
            used_ = true;
        }

        scrollBy(scroll, view, content() + spare());

        if (!used_ && input_.kind == Kind::Down && over(box))
        {
            const bool first = focus_ != id;

            held_ = id;
            focus_ = id;
            used_ = true;
            selecting_ = false;

            if (first)
            {
                caret_ = 0;
                anchor_ = 0;
            }

            if (!finger_)
            {
                edited.moveTo(underPointer(), input_.shift);
            }
        }
        else if (!used_ && input_.kind == Kind::Up && held_ == id)
        {
            used_ = true;

            const size_t at = underPointer();

            if (now_ < areaPressed_ + kTwice && at == areaPlace_)
            {
                edited.selectWord(at);
            }
            else if (finger_ && !selecting_)
            {
                edited.moveTo(at, false);
                follow = true;
            }

            areaPressed_ = now_;
            areaPlace_ = at;
            areaColumn_ = -1.0f;
            selecting_ = false;
        }

        moving_ = moving_ || (held_ == id && finger_ && !selecting_); // the time it is held has to be seen

        if (focus_ == id && !used_)
        {
            used_ = true;
            follow = true;

            bool keepsColumn = false;

            const auto down = [&](float lines)
            {
                const TextLine line = caretLine();

                areaColumn_ = areaColumn_ < 0.0f ? across(line) : areaColumn_;

                const float to = most0(static_cast<float>(line.index) + lines);

                edited.moveTo(placeIn(lineNumber(static_cast<size_t>(to)), edited.words(), size, areaColumn_),
                              input_.shift);
                keepsColumn = true;
            };

            const float page = most0(view.h / lineHeight - kPageOverlap - 1.0f) + 1.0f;

            switch (input_.kind)
            {
            case Kind::Text:
                edited.put(input_.text, true);
                break;

            case Kind::Press:
                edited.put("\n", true);
                break;

            case Kind::Erase:
                edited.erase();
                break;

            case Kind::Delete:
                edited.deleteAfter();
                break;

            case Kind::SelectAll:
                anchor_ = 0;
                caret_ = length;
                follow = false;
                break;

            case Kind::Copy:
            case Kind::Cut:
                if (keepCopy(edited.words().substr(edited.low(), edited.high() - edited.low())) &&
                    input_.kind == Kind::Cut)
                {
                    edited.take(edited.low(), edited.high());
                }

                break;

            case Kind::Home:
                edited.moveTo(caretLine().start, input_.shift);
                break;

            case Kind::End:
            {
                const TextLine line = caretLine();

                edited.moveTo(placeIn(line, edited.words(), size, wide * 2.0f), input_.shift);

                break;
            }

            case Kind::PageUp:
                down(-page);
                break;

            case Kind::PageDown:
                down(page);
                break;

            case Kind::Go:
                switch (input_.direction)
                {
                case Direction::Left:
                    edited.moveTo(edited.selected() && !input_.shift ? edited.low()
                                                                     : letterBefore(edited.words(), caret_),
                                  input_.shift);
                    break;
                case Direction::Right:
                    edited.moveTo(edited.selected() && !input_.shift ? edited.high()
                                                                     : letterAfter(edited.words(), caret_),
                                  input_.shift);
                    break;
                case Direction::Up:
                    down(-1.0f);
                    break;
                case Direction::Down:
                    down(1.0f);
                    break;
                }

                break;

            case Kind::Back:
                focus_ = 0;
                break;

            default:
                used_ = false;
                follow = false;
                break;
            }

            areaColumn_ = keepsColumn || !used_ ? areaColumn_ : -1.0f;
        }
    }

    const bool typed = focus_ == id && enabled_;
    const float high = content() + spare();

    scroll.most = most0(high - view.h);

    TextLine at;

    if (typed)
    {
        at = caretLine();

        const float top = static_cast<float>(at.index) * lineHeight;

        if (follow)
        {
            scroll.at = between(scroll.at, top + lineHeight - view.h + (selecting_ ? 0.0f : spare()), top);
            scroll.speed = 0.0f;
        }
    }

    scroll.at = between(scroll.at, 0.0f, scroll.most);

    canvas_.box(box, kWell.with(0.8f), 10.0f, kLight.with(typed ? 0.75f : 0.28f), 1.2f);
    say(length != 0 ? edited.words() : empty);

    const Box before = canvas_.clip({view.x - 4.0f, view.y, view.w + 8.0f, view.h});
    const auto baseline = [&](float top) { return top + lineHeight * 0.5f + size * 0.35f; };

    if (length == 0)
    {
        canvas_.text(view.x, baseline(view.y), empty, size, kLight.with(0.6f));
    }

    for (TextLine line = firstLine(edited.words(), size, wide);;)
    {
        const float top = view.y + static_cast<float>(line.index) * lineHeight - scroll.at;

        if (top >= view.bottom())
        {
            break;
        }

        if (top + lineHeight > view.y)
        {
            const std::string_view words = edited.words().substr(line.start, line.end - line.start);
            const size_t from = edited.low() > line.start ? edited.low() : line.start;
            const size_t to = edited.high() < line.next ? edited.high() : line.next;

            if (typed && from < to)
            {
                const auto x = [&](size_t place)
                { return textWidth(words.substr(0, (place < line.end ? place : line.end) - line.start), size); };
                const float past = to > line.end ? size * 0.4f : 0.0f; // the line's end is selected too

                canvas_.box({view.x + x(from), top, x(to) - x(from) + past, lineHeight}, kGreen.with(0.8f), 2.0f);
            }

            canvas_.text(view.x, baseline(top), words, size, kLight);
        }

        if (line.last)
        {
            break;
        }

        line = lineAfter(line, edited.words(), size, wide);
    }

    if (typed)
    {
        const float x = across(at);
        const float top = view.y + static_cast<float>(at.index) * lineHeight - scroll.at;

        canvas_.box({view.x + x - 0.75f, top + 1.0f, 1.5f, lineHeight - 2.0f}, kLight);
        typing_ = true;
        typingLines_ = true;
        typedInto_ = id;

        // The system's keyboard keeps clear of the cursor's line, not of the whole field.
        typingBox_ = {box.x, between(top, view.y, view.bottom() - lineHeight), box.w, lineHeight};
        typingCaret_ = kIn + x;
    }

    canvas_.unclip(before);
    scrollBar(scroll, view, high);

    for (size_t i = 0; row && i < std::size(kToolNames); ++i)
    {
        const Box tool = toolBox(i);
        const bool held = held_ == id + 1 + static_cast<Id>(i);
        const bool does = typed && (edited.selected() || (i != 1 && i != 2));

        canvas_.box(tool, held ? kGreen.with(0.8f) : kWell.with(0.9f), 8.0f, kLight.with(0.35f), 1.2f);
        canvas_.text(tool.x + (tool.w - textWidth(kToolNames[i], 15.0f, Weight::Strong)) / 2.0f,
                     tool.y + tool.h / 2.0f + 15.0f * 0.35f, kToolNames[i], 15.0f, kLight.with(does ? 1.0f : 0.4f),
                     Weight::Strong);
    }

    if (usable)
    {
        ring(id, box, 10.0f);
    }

    return edited.changed;
}

} // namespace reborn::ui
