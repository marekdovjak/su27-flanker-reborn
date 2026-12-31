#include "menu/EncyclopediaPage.h"

#include "data/GameText.h"
#include "ui/Font.h"

namespace reborn::menu
{

using ui::Align;
using ui::Box;
using ui::ButtonLook;
using ui::Weight;

namespace
{
constexpr float kGap = 16.0f;
constexpr float kInside = 20.0f;  // a panel's inside
constexpr float kHeading = 52.0f; // the look an object is first seen in: its length and its front
constexpr float kPitch = 18.0f;
constexpr float kDegrees = 0.4f; // a point turns it by
constexpr float kNotch = 0.15f;  // a notch or a press brings it nearer by
constexpr float kFarthest = 0.5f;
constexpr float kNearest = 8.0f;
constexpr std::string_view kDot = "  \u00B7  ";
constexpr std::string_view kList = "objects";
constexpr std::string_view kText = "object-text";

char small(char c)
{
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

bool holds(std::string_view text, std::string_view part)
{
    for (size_t at = 0; at + part.size() <= text.size(); ++at)
    {
        size_t i = 0;

        while (i < part.size() && small(text[at + i]) == small(part[i]))
        {
            ++i;
        }

        if (i == part.size())
        {
            return true;
        }
    }

    return false;
}

float notches(float count)
{
    return count >= 0.0f ? 1.0f + kNotch * count : 1.0f / (1.0f - kNotch * count);
}

// A text's lines in two columns from (x, y), broken where they are too wide; the height they take. Not drawn: measured.
float columns(ui::Ui& ui, std::string_view lines, float x, float y, float wide, float size, float high, bool drawn)
{
    std::array<char, 256> bytes{};
    const auto words = [&](std::string_view text)
    { return std::string_view(bytes.data(), data::gameTextToUtf8(text, data::GameTextLines::One, bytes)); };
    constexpr float kBetween = 14.0f;
    constexpr float kDeeper = 12.0f;
    const float letters = ui.letters(size);
    data::TechLine line;
    float column = 0.0f;

    for (std::string_view rest = lines; data::nextTechLine(rest, line);)
    {
        if (!line.label.empty() && !line.value.empty())
        {
            const float end = ui::textWidth(words(line.label), letters) + (line.deeper ? kDeeper : 0.0f) + kBetween;

            column = end > column ? end : column;
        }
    }

    column = column < wide * 0.5f ? column : wide * 0.5f;

    const float start = y;

    // Their height; `left` where they begin.
    const auto put = [&](std::string_view text, float left, float at, Weight weight, float opacity)
    {
        const std::string_view all = words(text);
        float down = 0.0f;

        for (size_t from = 0; from < all.size();)
        {
            size_t next = 0;
            const size_t length = ui::lineOfText(all.substr(from), letters, wide - left, next, weight);

            if (drawn)
            {
                ui.label(x + left, at + down + size * 1.1f, all.substr(from, length), size, weight, opacity);
            }

            down += high;
            from += next;
        }

        return down;
    };

    for (std::string_view rest = lines; data::nextTechLine(rest, line);)
    {
        const float deeper = line.deeper && !line.label.empty() ? kDeeper : 0.0f;
        float down = high * 0.5f; // an empty line

        if (!line.label.empty() && line.value.empty())
        {
            const bool head = line.label.back() == ':';

            down = put(line.label, deeper, y, head ? Weight::Strong : Weight::Regular, 1.0f);
        }
        else if (!line.value.empty())
        {
            down = 0.0f;

            if (!line.label.empty())
            {
                // Cut by its column, never over the other one.
                const std::string_view label = words(line.label);

                if (drawn)
                {
                    ui.label(x + deeper, y + size * 1.1f, label, size, Weight::Regular, 0.65f, Align::Left,
                             column - deeper - kBetween * 0.5f);
                }
            }

            down = put(line.value, column, y, Weight::Regular, 1.0f);
        }

        y += down;
    }

    return y - start;
}
} // namespace

void EncyclopediaPage::resetLook()
{
    heading_ = kHeading;
    pitch_ = kPitch;
    nearer_ = 1.0f;
}

void EncyclopediaPage::turn(float across, float down, float times)
{
    const float each = kDegrees / (nearer_ > 1.0f ? nearer_ : 1.0f);

    heading_ += across * each;

    while (heading_ >= 360.0f)
    {
        heading_ -= 360.0f;
    }

    while (heading_ < 0.0f)
    {
        heading_ += 360.0f;
    }

    pitch_ += down * each;
    pitch_ = pitch_ > 85.0f ? 85.0f : pitch_ < -85.0f ? -85.0f : pitch_;
    nearer_ *= times > 0.0f ? times : 1.0f;
    nearer_ = nearer_ > kNearest ? kNearest : nearer_ < kFarthest ? kFarthest : nearer_;
}

void EncyclopediaPage::choose(ui::Ui& ui, size_t entry)
{
    if (entry == entry_)
    {
        return;
    }

    entry_ = entry;
    version_ = 0;
    resetLook();
    ui.toStart(kText);
}

void EncyclopediaPage::holdGroup(const Encyclopedia& book)
{
    for (const Encyclopedia::Entry& entry : book.entries())
    {
        if (entry.group == group_)
        {
            return;
        }
    }

    group_ = book.entries()[0].group; // without SU27.EXE all is in one group, and not in the aircraft's
    sorted_ = false;
}

void EncyclopediaPage::find(const Encyclopedia& book)
{
    const std::string_view search(search_.data(), searchLength_);
    const std::span<const Encyclopedia::Entry> entries = book.entries();

    rowCount_ = 0;

    for (size_t i = 0; i < entries.size(); ++i)
    {
        bool here = search.empty() ? entries[i].group == group_ : holds(entries[i].title.text(), search);

        for (size_t version = 0; !here && !search.empty() && version < entries[i].count; ++version)
        {
            here = holds(book.name(book.kind(entries[i], version)), search);
        }

        if (here)
        {
            rows_[rowCount_++] = static_cast<uint16_t>(i);
        }
    }

    sorted_ = true;
}

void EncyclopediaPage::groups(ui::Ui& ui, const Encyclopedia& book, const Box& box)
{
    std::array<std::string_view, kEncyclopediaGroups> names;
    std::array<EncyclopediaGroup, kEncyclopediaGroups> which{};
    size_t count = 0;
    size_t chosen = kNone;

    for (const Encyclopedia::Entry& entry : book.entries())
    {
        if (count == 0 || which[count - 1] != entry.group)
        {
            chosen = entry.group == group_ && searchLength_ == 0 ? count : chosen;
            which[count] = entry.group;
            names[count++] = encyclopediaGroupName(entry.group);
        }
    }

    if (count > 1 &&
        ui.choice("groups", box, std::span(names).first(count), chosen,
                  ui.largeLetters() ? 11.0f
                  : box.w < 760.0f  ? 13.0f
                                    : 15.0f) &&
        chosen < count)
    {
        group_ = which[chosen];
        searchLength_ = 0;
        sorted_ = false;
        ui.toStart(kList);
    }
}

void EncyclopediaPage::list(ui::Ui& ui, const Encyclopedia& book, const Box& panel, const Frame& frame)
{
    ui.panel(panel);

    const std::span<const Encyclopedia::Entry> entries = book.entries();
    const size_t searched = searchLength_;
    float top = panel.y + 8.0f;

    if (!frame.phone)
    {
        Box field{panel.x + 10.0f, panel.y + 10.0f, panel.w - 20.0f, frame.headHigh};

        if (searchLength_ != 0)
        {
            field.w -= frame.headHigh + 6.0f;

            if (ui.button("clear-objects", {field.right() + 6.0f, field.y, frame.headHigh, frame.headHigh}, "\u00D7"))
            {
                searchLength_ = 0;
                sorted_ = false;
                ui.focus(kList);
            }
        }

        if (ui.field("search-objects", field, search_, searchLength_, "Search"))
        {
            sorted_ = false;
        }

        if (ui.entered("search-objects"))
        {
            ui.focus(kList);
        }

        top = field.bottom() + 8.0f;
    }

    const bool other = !sorted_;

    if (other)
    {
        if (searched != 0 && searchLength_ == 0 && entry_ < entries.size())
        {
            group_ = entries[entry_].group; // the search ended: the group of what it found
        }

        find(book);
    }

    size_t chosen = kNone;

    for (size_t i = 0; i < rowCount_; ++i)
    {
        chosen = rows_[i] == entry_ ? i : chosen;
    }

    if (chosen == kNone && rowCount_ != 0)
    {
        chosen = 0;
    }

    if (other && chosen != kNone)
    {
        ui.show(kList, chosen);
    }

    const Box rows{panel.x + 8.0f, top, panel.w - 12.0f, panel.bottom() - 8.0f - top};
    const float high = frame.touch ? 50.0f : 44.0f;
    const float left = panel.x + kInside;
    const float right = panel.right() - kInside - 4.0f;
    size_t from = 0;
    size_t to = 0;

    ui.beginList(kList, rows, high, rowCount_, chosen, from, to);

    for (size_t i = from; i < to; ++i)
    {
        const Encyclopedia::Entry& entry = entries[rows_[i]];
        const Box row = ui.row(i);
        const float base = row.y + high * 0.5f + 6.0f;
        float widest = right - left;

        if (entry.count > 1)
        {
            Words<16> count;

            count.add("\u00D7 ").number(entry.count);
            widest -= ui.label(right, base, count.text(), 14.0f, Weight::Regular, 0.65f, Align::Right) + 10.0f;
        }

        ui.label(left, base, entry.title.text(), 16.0f, Weight::Strong, 1.0f, Align::Left, widest);
    }

    const ui::Ui::ListResult result = ui.endList();

    if (rowCount_ == 0)
    {
        ui.label(left, top + 30.0f, "Nothing found", 16.0f, Weight::Regular, 0.7f);
    }

    choose(ui, chosen < rowCount_ ? rows_[chosen] : kNone);

    if (frame.phone && (result.tapped || result.activated) && entry_ != kNone)
    {
        alone_ = true;
        straight_ = false;
    }
}

void EncyclopediaPage::object(ui::Ui& ui, const Encyclopedia& book, const Box& box, const Box& cut, const Frame& frame)
{
    const Encyclopedia::Entry& entry = book.entries()[entry_];
    const float high = frame.touch ? 50.0f : 46.0f;
    const Box controls{box.x, box.bottom() - high, box.w, high};
    const float hint = controls.y - 12.0f;

    // They lie on what is turned, so they come first.
    constexpr float kBetween = 10.0f;
    constexpr float kReset = 84.0f;
    const float size = ui.largeLetters() ? 12.0f : 16.0f; // a stepper's number between its ends
    float each = (box.w - kReset - 2.0f * kBetween) / 2.0f;

    each = each < 200.0f ? each : 200.0f;

    int32_t version = 0;

    if (entry.count > 1)
    {
        Words<24> words;

        words.number(static_cast<uint32_t>(version_ + 1)).add(" of ").number(entry.count);
        version = ui.stepper("version", {controls.x, controls.y, each, high}, words.text(), size);
    }

    if (version != 0)
    {
        version_ = version > 0 ? (version_ + 1 < entry.count ? version_ + 1 : 0)
                               : (version_ > 0 ? version_ - 1 : entry.count - 1u);
        ui.toStart(kText);
    }

    const uint16_t kind = book.kind(entry, version_);
    ui::Ui::TurnResult turned;

    if (frame.problem.empty())
    {
        ButtonLook look;

        look.size = 14.0f;

        if (ui.button("reset-look", {controls.right() - kReset, controls.y, kReset, high}, "RESET", look))
        {
            resetLook();
        }

        Words<16> percent;

        percent.number(static_cast<uint32_t>(nearer_ * 100.0f + 0.5f)).add(" %");

        const int32_t by = ui.stepper("nearer", {controls.right() - kReset - kBetween - each, controls.y, each, high},
                                      percent.text(), size);

        turn(0.0f, 0.0f, notches(static_cast<float>(by)));

        const float left = cut.x > 0.0f ? cut.x : 0.0f; // not under the system's edge
        const Box all{left, frame.panelTop, cut.right() - left, box.bottom() - frame.panelTop};

        turned = ui.turntable("model", all);
        turn(turned.across, turned.down, notches(turned.nearer));
    }

    // Its name: over the model, on a phone in the row above.
    Words<128> about;

    about.add(encyclopediaGroupName(entry.group));

    const std::string_view name = book.name(kind);

    if (entry.count > 1 && !name.empty() && !holds(entry.title.text(), name))
    {
        about.add(kDot).add(name);
    }

    model_ = {};
    model_.under = ui.canvas().shapes().size();

    float top = box.y;

    if (frame.phone)
    {
        const float x = frame.edge + 126.0f;
        const float apart = ui.largeLetters() ? 3.0f : 0.0f;

        ui.label(x, frame.headTop + 22.0f - apart, entry.title.text(), 20.0f, Weight::Bold, 1.0f, Align::Left,
                 ui.width() - frame.edge - x);
        ui.label(x, frame.headTop + 42.0f + apart, about.text(), 13.0f, Weight::Regular, 0.7f);
    }
    else
    {
        ui.label(box.x, box.y + 24.0f, entry.title.text(), 24.0f, Weight::Bold, 1.0f, Align::Left, box.w);
        ui.label(box.x, box.y + 46.0f, about.text(), 14.0f, Weight::Regular, 0.75f, Align::Left, box.w);
        top = box.y + 56.0f;
    }

    const float middle = box.x + box.w / 2.0f;

    if (!frame.problem.empty())
    {
        ui.longText("no-models", {box.x, top + 20.0f, box.w, hint - top - 40.0f}, frame.problem, 16.0f, 24.0f);
        return;
    }

    ui.label(middle, hint,
             turned.inHand ? "The arrows turn it, Page Up and Page Down go nearer and farther"
             : frame.touch ? "Drag to turn it, two fingers bring it nearer"
                           : "Drag to turn it, the wheel brings it nearer",
             13.0f, Weight::Regular, 0.65f, Align::Middle, box.w);
    model_.kind = kind;
    model_.fit = {box.x, top, box.w, hint - 20.0f - top};
    model_.cut = cut;
    model_.heading = heading_;
    model_.pitch = pitch_;
    model_.nearer = nearer_;
}

void EncyclopediaPage::text(ui::Ui& ui, const Encyclopedia& book, const Box& panel, const Frame& frame) const
{
    ui.panel(panel);

    const float inside = frame.phone ? 14.0f : kInside;
    const float size = 15.0f;
    const float high = ui.lines(size, frame.phone ? 21.0f : 23.0f);
    const Box box{panel.x + inside, panel.y + inside - 4.0f, panel.w - 2.0f * inside + 8.0f,
                  panel.h - 2.0f * inside + 8.0f};
    const float wide = box.w - 12.0f; // the bar's room
    const std::string_view lines = book.lines(book.entries()[entry_], version_);

    if (lines.empty())
    {
        ui.longText(
            kText, box,
            book.texts().count() == 0
                ? "The texts about the objects are read from TECH.DAT in the game\u2019s folder. It is not there, "
                  "or it cannot be read."
                : "The game has no text about this object.",
            size, high, 0.75f);

        return;
    }

    const float content = columns(ui, lines, box.x, 0.0f, wide, size, high, false);
    const float y = ui.beginScroll(kText, box, content, high);

    (void)columns(ui, lines, box.x, y, wide, size, high, true);
    ui.endScroll();
}

bool EncyclopediaPage::build(ui::Ui& ui, const Encyclopedia* book, const Frame& frame)
{
    model_ = {};
    missed_ = false;

    const bool there = book != nullptr && !book->entries().empty();

    if (there && wanted_ != kNone)
    {
        // Opened at an object: the list's search and group give way to it.
        if (const std::optional<Encyclopedia::Place> place = book->find(wanted_))
        {
            entry_ = place->entry;
            version_ = place->version;
            group_ = book->entries()[entry_].group;
            searchLength_ = 0;
            sorted_ = false;
            alone_ = true;
            straight_ = true;
            resetLook();
            ui.toStart(kText);
        }
        else
        {
            missed_ = true;
        }

        wanted_ = kNone;
    }

    if (there)
    {
        holdGroup(*book);
    }

    const bool alone = there && frame.phone && alone_ && entry_ < book->entries().size();

    if (frame.entered)
    {
        ui.focus(alone ? std::string_view("model") : kList);
    }

    const bool leave = ui.button("back", {frame.edge, frame.headTop, 110.0f, frame.headHigh},
                                 alone && !straight_ ? std::string_view("\u2039  BACK") : frame.back);
    const float wide = ui.width() - 2.0f * frame.edge;
    const Box all{frame.edge, frame.panelTop, wide, ui.height() - frame.panelTop - frame.edge};

    if (!alone)
    {
        float from = frame.edge + 126.0f;

        if (!frame.phone || !there)
        {
            from += 34.0f + ui.label(frame.edge + 136.0f, frame.headTop + 33.0f, "ENCYCLOPEDIA", 26.0f, Weight::Bold);
        }

        if (there)
        {
            groups(ui, *book, {from, frame.headTop, ui.width() - frame.edge - from, frame.headHigh});
        }
    }

    if (!there)
    {
        ui.panel(all);
        ui.longText("no-objects", {all.x + 24.0f, all.y + 24.0f, all.w - 48.0f, all.h - 48.0f},
                    book == nullptr ? "The game\u2019s models are being read \u2026"
                                    : "The game\u2019s folder has no names of its objects and no texts about them.",
                    17.0f, 26.0f);

        return ui.back() || leave;
    }

    if (alone)
    {
        const float words = wide * 0.42f;
        const Box right{all.right() - words, all.y, words, all.h};
        const Box left{all.x, all.y, right.x - kGap - all.x, all.h};
        const Box window = ui.window();

        object(ui, *book, left, {window.x, all.y - 4.0f, right.x - window.x, window.bottom() - all.y + 4.0f}, frame);
        text(ui, *book, right, frame);

        if (ui.back() || leave)
        {
            alone_ = false;
            sorted_ = false;
            ui.focus(kList);

            return straight_;
        }

        return false;
    }

    if (frame.phone)
    {
        list(ui, *book, all, frame);

        if (alone_)
        {
            ui.focus("model");
        }

        return ui.back() || leave;
    }

    const float listWide = wide * 0.235f > 236.0f ? wide * 0.235f : 236.0f;
    const float textWide = wide * 0.27f > 280.0f ? wide * 0.27f : 280.0f;
    const Box left{all.x, all.y, listWide < 340.0f ? listWide : 340.0f, all.h};
    const float words = textWide < 380.0f ? textWide : 380.0f;
    const Box right{all.right() - words, all.y, words, all.h};

    list(ui, *book, left, frame);

    if (entry_ < book->entries().size())
    {
        const Box middle{left.right() + kGap, all.y, right.x - left.right() - 2.0f * kGap, all.h};
        const Box window = ui.window();

        object(ui, *book, middle,
               {left.right() + 1.0f, all.y - 8.0f, right.x - left.right() - 2.0f, window.bottom() - all.y + 8.0f},
               frame);
        text(ui, *book, right, frame);
    }

    return ui.back() || leave;
}

} // namespace reborn::menu
