#include "menu/DebriefingPage.h"

#include <array>

namespace reborn::menu
{

using data::DebriefingEnd;
using data::DebriefingGroup;
using data::DebriefingLine;
using data::DebriefingLoss;
using data::DebriefingObject;
using ui::Align;
using ui::Box;
using ui::Weight;

namespace
{
constexpr float kEdge = 20.0f; // a panel's inside
constexpr float kGap = 16.0f;
constexpr float kHead = 44.0f; // the columns' names over a list
constexpr float kFoot = 8.0f;

// The rows' heights and what goes with them, by the letters (Ui::largeLetters).
struct Rows
{
    float weapon = 48.0f;
    float loss = 32.0f;
    float line = 50.0f;
    float first = 0.0f; // two texts in a row: this much farther from its middle
    float side = 76.0f; // a column's width: the side, the time
    float time = 76.0f;
    float number = 84.0f; // of a loss
    float fired = 66.0f;
};

Rows rowsOf(const ui::Ui& ui)
{
    return ui.largeLetters() ? Rows{58.0f, 38.0f, 58.0f, 2.0f, 100.0f, 108.0f, 124.0f, 84.0f} : Rows{};
}

constexpr size_t kNone = static_cast<size_t>(-1);
constexpr std::string_view kDot = "  \u00B7  ";
constexpr std::string_view kTimes = "\u00D7 ";

using Side = Words<24>;
using Name = Words<32>;
using Names = Words<200>;

// "06:52:10"
Words<8> clockTime(uint32_t clock)
{
    const uint32_t second = clock / 16 % 86400;
    Words<8> words;

    words.number(second / 3600, 2).add(":").number(second / 60 % 60, 2).add(":").number(second % 60, 2);

    return words;
}

std::string_view sideName(const FlownFlight& flown, uint8_t side)
{
    const uint8_t own = flown.summary.playerSide();

    return side == 0 ? std::string_view() : own == 0 ? data::missionSideName(side) : data::missionSideName(side, own);
}

Name weaponWords(const FlownFlight& flown, uint16_t kind)
{
    const Name name = kindWords(flown.names, kind);

    if (name.text() == "Shell")
    {
        Name gun;

        gun.add("Gun");

        return gun;
    }

    return name;
}

Name objectWords(const FlownFlight& flown, const DebriefingObject& object)
{
    Name words;

    if (!object.known)
    {
        return words;
    }

    if (object.player)
    {
        words.add(flown.watched ? "The pilot" : "You");
        return words;
    }

    if (object.group == DebriefingGroup::Aircraft && object.id != 0)
    {
        words.add(flown.notes.nameOf(object.id)); // the other player of a network game
    }

    return words.empty() ? kindWords(flown.names, object.kind) : words;
}

// "2 × T-72 tank, Bridge"; of one name together, whatever their sides.
template <size_t kRoom>
Names namesOf(const FlownFlight& flown, const data::DebriefingCounts<kRoom>& counts)
{
    Names words;
    std::array<Name, kRoom> names;

    for (size_t i = 0; i < counts.size; ++i)
    {
        names[i] = objectWords(flown, counts.kinds[i].object);
    }

    for (size_t i = 0; i < counts.size; ++i)
    {
        uint32_t count = 0;
        bool told = false;

        for (size_t j = 0; j < counts.size; ++j)
        {
            if (names[j].text() == names[i].text())
            {
                told = told || j < i;
                count += counts.kinds[j].count;
            }
        }

        if (told)
        {
            continue;
        }

        words.add(words.empty() ? "" : ", ");

        if (count > 1)
        {
            words.number(count).add(" ").add(kTimes);
        }

        words.add(names[i].text());
    }

    words.add(counts.others != 0 ? ", \u2026" : "");

    return words;
}

void headline(ui::Ui& ui, float x, const Box& panel, std::string_view text, Align align = Align::Left)
{
    ui.label(x, panel.y + 27.0f, text, 13.0f, Weight::Regular, 0.65f, align);
}

// A list's rows are for reading: one is marked only where the keys are.
void endReading(ui::Ui& ui, size_t& row)
{
    if (ui.endList().tapped)
    {
        row = kNone;
    }
}

// What of a side was lost, a row of the table.
struct LossRow
{
    uint8_t side = 0;
    bool first = false; // of the side's
    bool targets = false;
    std::string_view what;
    DebriefingLoss loss;
    uint32_t of = 0; // the mission's targets
};

constexpr size_t kMostLosses = data::kDebriefingSides * (data::kDebriefingLossGroups + 1);

size_t lossRows(const data::DebriefingSummary& summary, std::array<LossRow, kMostLosses>& rows)
{
    constexpr std::array<std::string_view, data::kDebriefingLossGroups> kGroups{"Aircraft", "Ground units", "Ships",
                                                                                "Objects"};
    size_t count = 0;

    // What is nobody's (the bridges, the houses) comes last.
    for (size_t i = 1; i <= data::kDebriefingSides; ++i)
    {
        const uint8_t side = static_cast<uint8_t>(i % data::kDebriefingSides);
        bool first = true;

        for (size_t group = 0; group < kGroups.size(); ++group)
        {
            const DebriefingLoss& loss = summary.loss(side, static_cast<DebriefingGroup>(group));

            if (loss.destroyed + loss.damaged != 0)
            {
                rows[count++] = {side, first, false, kGroups[group], loss, 0};
                first = false;
            }
        }

        if (summary.marked(side) != 0)
        {
            rows[count++] = {side, first, true, "Mission targets", summary.markedLoss(side), summary.marked(side)};
        }
    }

    return count;
}

// How it ended: the words' first line and what stands under it.
struct Ending
{
    std::string_view title;
    Words<200> about;
};

Ending endingOf(const FlownFlight& flown)
{
    const data::DebriefingSummary& summary = flown.summary;
    Ending ending;
    Words<200>& about = ending.about;

    if (summary.endClock() != 0)
    {
        about.add("At ").add(clockTime(summary.endClock()).text());
    }

    // "by R-73 from MiG-29, Ukraine"
    const auto by = [&](std::string_view word)
    {
        if (summary.byWeaponClass() == 0)
        {
            return;
        }

        about.add(word).add(weaponWords(flown, summary.byWeapon()).text());

        if (summary.by().known && !summary.by().player)
        {
            about.add(" from ").add(objectWords(flown, summary.by()).text());

            const std::string_view side = sideName(flown, summary.by().side);

            about.add(side.empty() ? "" : ", ").add(side);
        }
    };

    switch (summary.end())
    {
    case DebriefingEnd::Unknown:
        ending.title = "The flight has ended";
        break;

    case DebriefingEnd::InTheAir:
        ending.title = "In the air";
        about.add(flown.watched ? "When the recording ended" : "When the flight was left");
        break;

    case DebriefingEnd::OnTheGround:
        ending.title = "On the ground";
        about.add("Without a take-off");
        break;

    case DebriefingEnd::Landed:
        ending.title = "Landed";
        break;

    case DebriefingEnd::Ejected:
        ending.title = "Ejected";
        by(", after a hit by ");
        break;

    case DebriefingEnd::Crashed:
        ending.title = "Crashed";
        by(", after a hit by ");
        break;

    case DebriefingEnd::ShotDown:
        ending.title = "Shot down";
        by(" by ");
        break;

    case DebriefingEnd::OwnWeapon:
        ending.title = flown.watched ? "Destroyed by its own weapon" : "Destroyed by your own weapon";
        by(", ");
        break;

    case DebriefingEnd::Blast:
        ending.title = "Destroyed in an explosion";
        about.add(" of ").add(objectWords(flown, summary.by()).text());
        break;
    }

    if (summary.ejected() && summary.end() != DebriefingEnd::Ejected)
    {
        about.add(about.empty() ? "" : kDot).add("Ejected");
    }

    return ending;
}
} // namespace

Words<32> kindWords(const data::EditorObjectTable& names, uint16_t kind)
{
    std::string_view name = kind < names.size() ? names[kind].nameText() : std::string_view();
    constexpr std::string_view kUnknown = "unknown ";

    if (name.starts_with(kUnknown))
    {
        name.remove_prefix(kUnknown.size());
    }

    // The aircraft of the player's own regiment have their numbers there: "Su-27 N 1".
    if (const size_t number = name.find(" N");
        number != std::string_view::npos && number + 2 < name.size() &&
        (name[number + 2] == ' ' || (name[number + 2] >= '0' && name[number + 2] <= '9')))
    {
        name = name.substr(0, number);
    }

    Words<32> words;

    if (name.empty() || name == "-")
    {
        words.add("Object ").number(kind);
        return words;
    }

    const char first = name[0] >= 'a' && name[0] <= 'z' ? static_cast<char>(name[0] - 'a' + 'A') : name[0];

    words.add({&first, 1}).add(name.substr(1));

    return words;
}

void DebriefingPage::reset()
{
    *this = {};
}

void DebriefingPage::build(ui::Ui& ui, const FlownFlight& flown, const Box& area, const Box& head, bool phone,
                           bool entered)
{
    if (phone)
    {
        constexpr std::array<std::string_view, 3> kParts{"RESULT", "LOSSES", "COURSE"};

        ui.choice("part", head, kParts, part_);

        if (entered)
        {
            ui.focus("part");
        }

        if (part_ == 0)
        {
            const Box top{area.x, area.y, area.w, ui.largeLetters() ? 106.0f : 78.0f};

            result(ui, flown, top, true);
            weapons(ui, flown, {area.x, top.bottom() + 10.0f, area.w, area.bottom() - top.bottom() - 10.0f});
        }
        else if (part_ == 1)
        {
            losses(ui, flown, area);
        }
        else
        {
            course(ui, flown, area);
        }

        return;
    }

    const Box top{area.x, area.y, area.w, 92.0f};

    result(ui, flown, top, false);

    // Left what was used and what was lost, each as high as it needs; right the course.
    const float y = top.bottom() + kGap;
    const float high = area.bottom() - y;
    const float wide = area.w * 0.38f;
    std::array<LossRow, kMostLosses> rows;
    const auto needs = [](size_t count, float row)
    { return kHead + kFoot + row * static_cast<float>(count == 0 ? 1 : count); };
    const float room = high - kGap;
    const Rows sizes = rowsOf(ui);
    const float used = needs(flown.summary.weapons().size(), sizes.weapon);
    const float lost = needs(lossRows(flown.summary, rows), sizes.loss);
    const float half = room / 2.0f;
    const float upper = used + lost <= room ? used : used < half ? used : lost < half ? room - lost : half;
    const Box own{area.x, y, wide, upper};

    weapons(ui, flown, own);
    losses(ui, flown, {area.x, own.bottom() + kGap, wide, area.bottom() - own.bottom() - kGap});
    course(ui, flown, {area.x + wide + kGap, y, area.w - wide - kGap, high});

    if (entered)
    {
        ui.focus(flown.summary.lines().empty() ? "back" : "course");
    }
}

void DebriefingPage::result(ui::Ui& ui, const FlownFlight& flown, const Box& box, bool phone) const
{
    ui.panel(box);

    const Ending ending = endingOf(flown);
    const float first = box.y + (phone ? 34.0f : 42.0f);
    const float second = box.y + (phone ? 60.0f : 70.0f);
    const float right = box.right() - kEdge;

    // The mission and its time at the right; how it ended has the most room.
    const float half = box.w * (phone ? 0.42f : 0.36f);
    Words<64> time;

    time.add(clockTime(flown.notes.start).text()).add(" \u2013 ").add(clockTime(flown.notes.end).text());
    time.add(kDot).add(duration((flown.notes.end - flown.notes.start) / 16).text());

    if (ui.largeLetters())
    {
        // Not beside each other: how it ended and when, then a line each.
        const float wide = box.w - 2.0f * kEdge;
        const float title = ui.label(box.x + kEdge, first, ending.title, 26.0f, Weight::Bold, 1.0f, Align::Left, wide);

        ui.label(right, first, time.text(), 16.0f, Weight::Regular, 0.85f, Align::Right, wide - title - 16.0f);
        ui.label(box.x + kEdge, second + 1.0f, ending.about.text(), 16.0f, Weight::Regular, 0.85f, Align::Left, wide);
        ui.label(box.x + kEdge, second + 29.0f, flown.title.text(), 16.0f, Weight::Strong, 1.0f, Align::Left, wide);

        return;
    }

    ui.label(box.x + kEdge, first, ending.title, phone ? 26.0f : 32.0f, Weight::Bold, 1.0f, Align::Left,
             box.w - half - 3.0f * kEdge);
    ui.label(box.x + kEdge, second, ending.about.text(), 16.0f, Weight::Regular, 0.85f, Align::Left,
             box.w - half - 3.0f * kEdge);
    ui.label(right, first, flown.title.text(), 18.0f, Weight::Strong, 1.0f, Align::Right, half);
    ui.label(right, second, time.text(), 16.0f, Weight::Regular, 0.85f, Align::Right, half);
}

void DebriefingPage::weapons(ui::Ui& ui, const FlownFlight& flown, const Box& box)
{
    ui.panel(box);

    const std::span<const data::DebriefingWeapon> all = flown.summary.weapons();
    const float x = box.x + kEdge;
    const float hit = box.right() - kEdge;
    const Rows sizes = rowsOf(ui);
    const float middle = sizes.weapon / 2.0f + 6.0f; // a line in a row's middle
    const float fired = hit - sizes.fired;

    headline(ui, x, box, flown.watched ? "THE PILOT\u2019S WEAPONS" : "YOUR WEAPONS");

    const float base = box.y + kHead + 28.0f;

    if (all.empty())
    {
        ui.label(x, base, "None used", 17.0f, Weight::Regular, 0.7f);
        return;
    }

    headline(ui, fired, box, "FIRED", Align::Right);
    headline(ui, hit, box, "HIT", Align::Right);

    size_t from = 0;
    size_t to = 0;

    ui.beginList("weapons", {box.x + 6.0f, box.y + kHead, box.w - 10.0f, box.h - kHead - kFoot}, sizes.weapon,
                 all.size(), weapon_, from, to);

    for (size_t i = from; i < to; ++i)
    {
        const data::DebriefingWeapon& weapon = all[i];
        const Box row = ui.row(i);
        const float widest = fired - 60.0f - x;
        const bool some = weapon.destroyed.size != 0;
        const float line = row.y + middle - (some ? 9.0f + sizes.first : 0.0f);

        ui.label(x, line, weaponWords(flown, weapon.kind).text(), 17.0f, Weight::Strong, 1.0f, Align::Left, widest);

        if (some)
        {
            Words<220> gone;

            gone.add("Destroyed ").add(namesOf(flown, weapon.destroyed).text());
            ui.label(x, row.y + middle + 10.0f + sizes.first, gone.text(), 13.0f, Weight::Regular, 0.7f, Align::Left,
                     fired - 60.0f - x);
        }

        ui.label(fired, row.y + middle, Words<12>().number(weapon.fired).text(), 17.0f, Weight::Regular, 1.0f,
                 Align::Right);
        ui.label(hit, row.y + middle, Words<12>().number(weapon.hit).text(), 17.0f, Weight::Strong, 1.0f, Align::Right);

        if (i + 1 < all.size())
        {
            ui.line(x, row.bottom() - 1.0f, hit);
        }
    }

    endReading(ui, weapon_);
}

void DebriefingPage::losses(ui::Ui& ui, const FlownFlight& flown, const Box& box)
{
    ui.panel(box);

    std::array<LossRow, kMostLosses> rows;
    const size_t count = lossRows(flown.summary, rows);
    const float x = box.x + kEdge;
    const float damaged = box.right() - kEdge;
    const Rows sizes = rowsOf(ui);
    const float destroyed = damaged - sizes.number;

    headline(ui, x, box, "LOSSES");

    if (count == 0)
    {
        ui.label(x, box.y + kHead + 24.0f, "None", 17.0f, Weight::Regular, 0.7f);
        return;
    }

    headline(ui, destroyed, box, "DESTROYED", Align::Right);
    headline(ui, damaged, box, "DAMAGED", Align::Right);

    size_t from = 0;
    size_t to = 0;

    ui.beginList("losses", {box.x + 6.0f, box.y + kHead, box.w - 10.0f, box.h - kHead - kFoot}, sizes.loss, count,
                 loss_, from, to);

    const float what = x + sizes.side;

    for (size_t i = from; i < to; ++i)
    {
        const LossRow& one = rows[i];
        const Box row = ui.row(i);
        const float base = row.y + sizes.loss / 2.0f + 6.0f;

        if (one.first && i != 0)
        {
            ui.line(x, row.y, damaged);
        }

        if (one.first || i == from)
        {
            const std::string_view side = sideName(flown, one.side);

            ui.label(x, base, side.empty() ? "No side" : side, 16.0f, Weight::Strong, 1.0f, Align::Left,
                     sizes.side - 6.0f);
        }

        ui.label(what, base, one.what, 16.0f, Weight::Regular, 0.9f, Align::Left, destroyed - 40.0f - what);

        Words<24> number;

        number.number(one.loss.destroyed);

        if (one.targets)
        {
            number.add(" of ").number(one.of);
        }

        const bool any = one.targets || one.loss.destroyed != 0;

        ui.label(destroyed, base, any ? number.text() : "\u2013", 16.0f, Weight::Strong, any ? 1.0f : 0.5f,
                 Align::Right);

        const bool hurt = one.loss.damaged != 0;

        ui.label(damaged, base, hurt ? Words<12>().number(one.loss.damaged).text() : "\u2013", 16.0f, Weight::Regular,
                 hurt ? 1.0f : 0.5f, Align::Right);
    }

    endReading(ui, loss_);
}

void DebriefingPage::course(ui::Ui& ui, const FlownFlight& flown, const Box& box)
{
    ui.panel(box);

    const std::span<const DebriefingLine> lines = flown.summary.lines();
    const float x = box.x + kEdge;
    const float right = box.right() - kEdge;

    // The columns share what the time leaves.
    const Rows sizes = rowsOf(ui);
    const float rest = right - x - sizes.time;
    const float who = x + sizes.time;
    const float with = who + rest * 0.27f;
    const float whom = with + rest * 0.21f;
    const float what = whom + rest * 0.31f;

    headline(ui, x, box, "TIME");

    if (lines.empty())
    {
        ui.label(x, box.y + kHead + 28.0f, "Nothing happened", 17.0f, Weight::Regular, 0.7f);
        return;
    }

    headline(ui, who, box, "WHO");
    headline(ui, with, box, "WEAPON");
    headline(ui, whom, box, "TARGET");
    headline(ui, what, box, "RESULT");

    size_t from = 0;
    size_t to = 0;

    ui.beginList("course", {box.x + 6.0f, box.y + kHead, box.w - 10.0f, box.h - kHead - kFoot}, sizes.line,
                 lines.size(), line_, from, to);

    for (size_t i = from; i < to; ++i)
    {
        const DebriefingLine& line = lines[i];
        const Box row = ui.row(i);
        bool own = line.who.player || line.aimed.player;

        for (size_t j = 0; j < line.whom.size; ++j)
        {
            own = own || line.whom.kinds[j].object.player;
        }

        // Two lines in a column, or one in the middle.
        const auto cell = [&](float at, float next, std::string_view first, std::string_view second, Weight weight)
        {
            const float widest = next - at - 10.0f;
            const bool two = !second.empty();
            const float middle = row.y + sizes.line / 2.0f + 6.0f;

            ui.label(at, two ? middle - 9.0f - sizes.first : middle, first, 16.0f, weight, own ? 1.0f : 0.85f,
                     Align::Left, widest);

            if (two)
            {
                ui.label(at, middle + 10.0f + sizes.first, second, 13.0f, Weight::Regular, 0.65f, Align::Left, widest);
            }
        };

        const Weight weight = own ? Weight::Strong : Weight::Regular;

        const auto under = [&](const DebriefingObject& object)
        {
            Words<64> words;
            const bool named = object.known && !object.player && object.id != 0 &&
                               object.group == DebriefingGroup::Aircraft && !flown.notes.nameOf(object.id).empty();

            if (named)
            {
                words.add(kindWords(flown.names, object.kind).text()); // under the other player's name
            }

            const std::string_view side = object.known ? sideName(flown, object.side) : std::string_view();

            words.add(!words.empty() && !side.empty() ? ", " : "").add(side);

            return words;
        };

        cell(x, who, clockTime(line.clock).text(), {}, Weight::Regular);
        cell(who, with, objectWords(flown, line.who).text(), under(line.who).text(), weight);

        using What = DebriefingLine::What;
        Words<48> first;
        Words<32> second;

        if (line.what == What::Fired)
        {
            Words<16> times;

            if (line.count > 1)
            {
                times.add(kTimes).number(line.count);
            }

            cell(with, whom, weaponWords(flown, line.weapon).text(), times.text(), weight);
        }

        if (line.whom.size != 0)
        {
            // The side of all of them, when it is one.
            Words<64> side = under(line.whom.kinds[0].object);

            for (size_t j = 1; j < line.whom.size; ++j)
            {
                if (line.whom.kinds[j].object.side != line.whom.kinds[0].object.side)
                {
                    side.clear();
                }
            }

            cell(whom, what, namesOf(flown, line.whom).text(), side.text(), weight);
        }
        else if (line.aimed.known)
        {
            cell(whom, what, objectWords(flown, line.aimed).text(), under(line.aimed).text(), weight);
        }

        const uint32_t met = line.destroyed + line.damaged;

        const auto told = [&](auto& words)
        {
            if (met == 1)
            {
                words.add(line.destroyed != 0 ? "Destroyed" : "Damaged");
                return;
            }

            if (line.destroyed != 0)
            {
                words.number(line.destroyed).add(" destroyed");
            }

            if (line.damaged != 0)
            {
                words.add(line.destroyed != 0 ? ", " : "").number(line.damaged).add(" damaged");
            }
        };

        switch (line.what)
        {
        case What::Crashed:
            first.add("Crashed");

            if (met != 0)
            {
                told(second);
            }

            break;

        case What::TookOff:
            first.add("Took off");
            break;

        case What::Landed:
            first.add("Landed");
            break;

        case What::Ejected:
            first.add("Ejected");
            break;

        case What::Fired:
            if (met != 0)
            {
                told(first);
            }
            else if (line.stopped != 0)
            {
                if (line.stopped < line.count)
                {
                    first.number(line.stopped).add(" shot down");
                }
                else
                {
                    first.add("Shot down");
                }
            }
            else
            {
                first.add(line.going == line.count ? "Still in the air" : "No hit");
            }

            break;
        }

        const bool gone = line.destroyed != 0 || line.what == What::Crashed;

        cell(what, right + 10.0f, first.text(), second.text(), gone || own ? Weight::Strong : Weight::Regular);

        if (i + 1 < lines.size())
        {
            ui.line(x, row.bottom() - 1.0f, right);
        }
    }

    endReading(ui, line_);
}

} // namespace reborn::menu
