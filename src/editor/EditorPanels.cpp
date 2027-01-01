// The editor's panel for everything but a flight: units, objects and target marks, put on the map and changed; the
// mission's time and rules, its weather and failures; and the page of its title and briefing.
#include "editor/EditorPage.h"

#include "data/EditorTables.h"
#include "data/GameText.h"
#include "data/MissionSummary.h"
#include "editor/Commands.h"
#include "editor/EditorParts.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace reborn::editor
{

using data::MissionRecordType;
using ui::Align;
using ui::Box;
using ui::ButtonKind;
using ui::ButtonLook;
using ui::Input;
using ui::Weight;

namespace
{
constexpr uint32_t kMinute = 16 * 60; // in steps
constexpr std::array<const char*, 4> kToughness{"Normal", "Good", "High", "Highest"};

// What a failure's list offers: at a time, or at some time until then; minutes.
constexpr std::array<uint32_t, 7> kFailTimes{1, 2, 5, 10, 15, 20, 30};
constexpr std::array<uint32_t, 5> kFailWithin{5, 10, 20, 30, 60};
constexpr int32_t kWithin = 0x10000; // of an option's value

std::string minutesText(uint32_t steps)
{
    if (steps % kMinute == 0)
    {
        return std::to_string(steps / kMinute) + " min";
    }

    std::array<char, 24> text{};

    std::snprintf(text.data(), text.size(), "%u:%02u", steps / kMinute, steps % kMinute / 16);

    return text.data();
}

std::string failureText(const std::optional<data::FailureRecord>& failure)
{
    return !failure             ? "Works"
           : failure->time != 0 ? "Fails at " + minutesText(failure->time)
           : failure->upTo != 0 ? "Within " + minutesText(failure->upTo)
                                : "Fails at once";
}

std::optional<data::FailureRecord> failureOf(const MissionDocument& document, uint16_t system)
{
    for (const Item& item : document.items())
    {
        if (item.is(MissionRecordType::Failure))
        {
            const auto record = item.as<data::FailureRecord>();

            if ((record.failures & system) != 0)
            {
                return record;
            }
        }
    }

    return std::nullopt;
}

std::optional<data::WeatherRecord> weatherIn(const MissionDocument& document)
{
    std::optional<data::WeatherRecord> found;

    for (const Item& item : document.items())
    {
        if (item.is(MissionRecordType::Weather))
        {
            found = item.as<data::WeatherRecord>(); // the last one holds
        }
    }

    return found;
}

std::string_view kindWords(UnitSign sign)
{
    return sign == UnitSign::AirDefence ? "Air defence"
           : sign == UnitSign::Ship     ? "Ship"
           : sign == UnitSign::Radar    ? "Radar"
                                        : "Object";
}

// What one that does nothing alone needs.
std::string_view partWords(UnitPart part)
{
    return part == UnitPart::Launcher ? "Fires only with its radar within 5 km"
           : part == UnitPart::Guide  ? "Guides its launchers within 5 km"
                                      : "";
}
} // namespace

// ---- put on the map

bool EditorPage::canPlace() const
{
    return !document_.readOnly() && !facts_.units.objects.empty();
}

uint8_t EditorPage::unitSide() const
{
    // The other side's until another is chosen.
    return unitSide_ != 0 ? unitSide_ : document_.head().playerSide == 1 ? uint8_t{2} : uint8_t{1};
}

void EditorPage::addUnitAt(double x, double y)
{
    const MapPoint to = camera_.toGround(x, y, ground_);
    const uint16_t kind = newKinds_[static_cast<size_t>(newSign_)];
    data::UnitRecord unit =
        facts_.units.newUnit(newSign_, kind, unitSide(), static_cast<int32_t>(std::lround(to.north * kUnits)),
                             static_cast<int32_t>(std::lround(to.east * kUnits)));

    unit.heading = newHeading_;
    addUnit(document_, unit);
}

void EditorPage::addMarkAt(double x, double y)
{
    const MapPoint to = camera_.toGround(x, y, ground_);
    data::TargetMarkRecord mark{};

    mark.mode = newMark_;
    mark.x = static_cast<int32_t>(std::lround(to.north * kUnits));
    mark.z = static_cast<int32_t>(std::lround(to.east * kUnits));
    addTargetMark(document_, mark);
}

bool EditorPage::kindList(ui::Ui& ui, const Box& box, UnitSign sign, uint16_t& kind, int64_t whose)
{
    const UnitRules& rules = facts_.units;
    std::vector<uint16_t> kinds = rules.kindsFor(sign);

    if (std::find(kinds.begin(), kinds.end(), kind) == kinds.end())
    {
        kinds.insert(kinds.begin(), kind); // the file's own
    }

    const auto current = static_cast<size_t>(std::find(kinds.begin(), kinds.end(), kind) - kinds.begin());
    size_t chosen = current;
    size_t from = 0;
    size_t to = 0;

    if (kindsOf_ != whose)
    {
        kindsOf_ = whose;
        ui.show("kinds", current);
    }

    ui.beginList("kinds", box, facts_.touch ? 50.0f : 42.0f, kinds.size(), chosen, from, to);

    for (size_t i = from; i < to; ++i)
    {
        const Box row = ui.row(i);
        const bool on = i == chosen;

        ui.canvas().box({row.x, row.y + 2.0f, row.w - 4.0f, row.h - 4.0f},
                        on ? ui::kChosen.with(0.95f) : ui::kWell.with(0.6f), 9.0f, ui::kLight.with(on ? 0.6f : 0.22f),
                        1.2f);

        data::UnitRecord unit{};

        rules.setKind(unit, sign, kinds[i]);

        const double reach = rules.reachOf(unit);
        const uint8_t places = kinds[i] < rules.objects.size() ? rules.objects[kinds[i]].places : uint8_t{0};
        std::string more;

        if (sign != UnitSign::Object)
        {
            more = reach > 0.0 ? kilometres(reach) : "";
        }
        else
        {
            more = (places & data::kEditorAircraftKind) != 0 ? "aircraft"
                   : (places & data::kEditorAirDefence) != 0 ? "air defence"
                   : (places & data::kEditorRadar) != 0      ? "radar"
                   : (places & data::kEditorShip) != 0       ? "ship"
                                                             : "";
        }

        const float middle = row.y + row.h / 2.0f + 5.0f;

        ui.label(row.x + 14.0f, middle, rules.nameOf(unit), 16.0f, Weight::Strong, 1.0f, Align::Left,
                 row.w - 40.0f - ui::textWidth(more, 14.0f));
        ui.label(row.right() - 14.0f, middle, more, 14.0f, Weight::Regular, 0.85f, Align::Right);
    }

    ui.endList();

    if (chosen == current || chosen >= kinds.size())
    {
        return false;
    }

    kind = kinds[chosen];

    return true;
}

void EditorPage::placingPanel(ui::Ui& ui)
{
    const float x = panel_.x + 20.0f;
    const float high = facts_.touch ? 56.0f : 48.0f;
    float y = barHigh_ + 76.0f;

    if (mode_ == Mode::NewMark)
    {
        ui.label(x, barHigh_ + 34.0f, "Targets", 22.0f, Weight::Bold);
        ui.label(x, barHigh_ + 58.0f, "Tap the map: a mark lies there", 15.0f, Weight::Regular, 0.85f);
        markChoice(ui, y, newMark_);

        return;
    }

    uint16_t& kind = newKinds_[static_cast<size_t>(newSign_)];

    if (kind == 0)
    {
        kind = facts_.units.firstKind(newSign_);
    }

    ui.label(x, barHigh_ + 34.0f, kindWords(newSign_), 22.0f, Weight::Bold);

    data::UnitRecord next{};

    facts_.units.setKind(next, newSign_, kind);

    const std::string_view part = partWords(facts_.units.partOf(next));

    ui.label(x, barHigh_ + 58.0f,
             newSign_ == UnitSign::Object ? "It stands there and does not fight"
             : !part.empty()              ? part
                                          : "Choose it, then tap the map",
             15.0f, Weight::Regular, 0.85f);
    pickRow(ui, y, high, "Side", "side", data::missionSideName(unitSide(), document_.head().playerSide), Pick::NewSide);
    y += high;

    int32_t course = courseOf(newHeading_);

    if (courseRow(ui, y, high, course).any())
    {
        newHeading_ = headingOf(course);
    }

    y += high + 4.0f;
    kindList(ui, {panel_.x + 14.0f, y, panelWide_ - 28.0f, ui.height() - 14.0f - y}, newSign_, kind,
             -1 - static_cast<int64_t>(newSign_));
}

ui::Ui::NumberResult EditorPage::courseRow(ui::Ui& ui, float y, float high, int32_t& course)
{
    const auto put = ui.number("course", control(ui, y, high, "Course"), std::to_string(course) + "\u00B0", 0, 360);

    course = put.any() ? (turned(course, put, 10, 90) + 360) % 360 : course;

    return put;
}

bool EditorPage::markChoice(ui::Ui& ui, float y, uint8_t& mode)
{
    constexpr std::array<std::string_view, 2> kModes{"TO ATTACK", "TO DEFEND"};
    size_t chosen = mode == 1 ? 1 : 0;
    const float high = facts_.touch ? 54.0f : 48.0f;
    const bool changed = ui.choice("mark-mode", {panel_.x + 14.0f, y, panelWide_ - 28.0f, high}, kModes, chosen, 14.0f);

    if (changed)
    {
        mode = static_cast<uint8_t>(chosen);
    }

    ui.longText("mark-about", {panel_.x + 20.0f, y + high + 16.0f, panelWide_ - 36.0f, 170.0f},
                "The building, bridge, vehicle or ship nearest to the mark, 3 km from it at the most, becomes a target "
                "of the mission: one your side is to destroy, or one it is to keep.",
                16.0f, 24.0f, 0.9f);

    return changed;
}

// ---- one in hand

void EditorPage::unitPanel(ui::Ui& ui, const Item& item)
{
    const ItemId id = item.id;
    const float x = panel_.x + 20.0f;

    heading(ui, nameOf({id, -1}), item.is(MissionRecordType::Unit) ? item.as<data::UnitRecord>().kind : uint16_t{0});

    const float high = facts_.touch ? 56.0f : 48.0f;
    const float bottom = ui.height() - (facts_.touch ? 50.0f : 44.0f) - 22.0f;
    float y = barHigh_ + 76.0f;

    ui.enable(over_ == Over::None && !document_.readOnly());

    if (!item.is(MissionRecordType::Unit))
    {
        auto mark = item.as<data::TargetMarkRecord>();

        ui.label(x, barHigh_ + 58.0f, mark.mode == 1 ? "To defend" : "To attack", 15.0f, Weight::Regular, 0.85f);

        if (markChoice(ui, y, mark.mode))
        {
            setTargetMark(document_, id, mark);
        }

        ui.enable(over_ == Over::None);

        return;
    }

    auto unit = item.as<data::UnitRecord>();
    const UnitSign sign = facts_.units.listOf(unit);
    const bool fights = unit.type < facts_.units.units.size();
    std::string about(kindWords(sign));

    if (const double reach = facts_.units.reachOf(unit); reach > 0.0)
    {
        about += kDot + ("reach " + kilometres(reach));
    }

    if (!fights)
    {
        about += ", does not fight";
    }

    if (const std::string_view part = partWords(facts_.units.partOf(unit)); !part.empty())
    {
        about = part;
    }

    if ((unit.flags & 0x80) != 0)
    {
        about += kDot + std::string("destroyed");
    }

    const double up = groundOf({id, -1}).up;

    if (sign == UnitSign::Ship && up > 5.0)
    {
        about += kDot + std::string("on land!");
    }

    ui.label(x, barHigh_ + 58.0f, about, 15.0f, Weight::Regular, 0.85f, Align::Left,
             panelWide_ - 34.0f - kInfoWide - 8.0f);
    pickRow(ui, y, high, "Side", "side", data::missionSideName(unit.side, document_.head().playerSide), Pick::UnitSide);
    y += high;

    if (fights)
    {
        pickRow(ui, y, high, "Skill", "skill", unit.skill < 4 ? kSkills[unit.skill] : "Unknown", Pick::UnitSkill);
        y += high;
    }

    int32_t course = courseOf(unit.heading);

    if (const auto put = courseRow(ui, y, high, course); put.any())
    {
        unit.heading = headingOf(course);
        setUnit(document_, id, unit, steps(put, id, -1, 10));
    }

    y += high;

    bool chance = (unit.flags & kUnitByChance) != 0;

    if (fights)
    {
        if (ui.toggle("chance", control(ui, y, high, "By chance"), chance))
        {
            unit.flags = static_cast<uint8_t>(chance ? unit.flags | kUnitByChance : unit.flags & ~kUnitByChance);
            setUnit(document_, id, unit);
        }

        y += high;
    }

    y += 4.0f;

    uint16_t kind = unit.kind;

    if (!facts_.units.objects.empty() &&
        kindList(ui, {panel_.x + 14.0f, y, panelWide_ - 28.0f, bottom - y}, sign, kind, id))
    {
        facts_.units.setKind(unit, sign, kind);
        setUnit(document_, id, unit);
    }

    ui.enable(over_ == Over::None);
}

// ---- the mission's sheets

void EditorPage::openSheet(Sheet sheet)
{
    sheet_ = sheet_ == sheet ? Sheet::None : sheet;
    setMode(Mode::Select);
    document_.select({});
}

void EditorPage::sheetPanel(ui::Ui& ui)
{
    const float x = panel_.x + 20.0f;

    ui.label(x, barHigh_ + 38.0f,
             sheet_ == Sheet::Rules     ? "Time and rules"
             : sheet_ == Sheet::Weather ? "The weather"
                                        : "Your failures",
             22.0f, Weight::Bold);

    ButtonLook look;

    look.size = 14.0f;

    const Box corner{panel_.x + panelWide_ - 96.0f, barHigh_ + 10.0f, 82.0f, facts_.touch ? 46.0f : 40.0f};
    const float y = barHigh_ + 66.0f;
    const Sheet shown = sheet_;

    ui.enable(over_ == Over::None && !document_.readOnly());

    if (shown == Sheet::Rules)
    {
        rulesSheet(ui, y);
    }
    else if (shown == Sheet::Weather)
    {
        weatherSheet(ui, y);
    }
    else
    {
        failuresSheet(ui, y);
    }

    ui.enable(over_ == Over::None);

    if (ui.button("sheet-done", corner, shown == Sheet::Failures ? "BACK" : "DONE", look))
    {
        sheet_ = shown == Sheet::Failures ? Sheet::Rules : Sheet::None;
    }
}

float EditorPage::sheetRow(const ui::Ui& ui, float y, size_t rows) const
{
    return std::min(facts_.touch ? 56.0f : 48.0f, (ui.height() - 10.0f - y) / static_cast<float>(rows));
}

void EditorPage::rulesSheet(ui::Ui& ui, float y)
{
    constexpr float kWords = 112.0f;
    constexpr float kLong = 200.0f;
    const float high = sheetRow(ui, y, 9);
    data::MissionHeadRecord head = document_.head();
    const auto put =
        ui.clock("clock", control(ui, y, high, "Time of day", kWords), secondsOfDay(head.clock), false, 600);

    if (put.by != 0 || put.typed >= 0)
    {
        head.clock = clockPut(head.clock, put.by, put.typed);
        setHead(document_, head, steps(0, -1, 11));
    }

    y += high;

    if (somebodyPlays())
    {
        row(ui, y, "Your side", data::missionSideName(head.playerSide, document_.head().playerSide));
    }
    else
    {
        pickRow(ui, y, high, "Your side", "mission-side",
                data::missionSideName(head.playerSide, document_.head().playerSide), Pick::MissionSide, 0, kWords);
    }

    y += high;

    const auto skill = [](uint8_t value) { return value < 4 ? kSkills[value] : "Unknown"; };

    pickRow(ui, y, high, "Lowest skill", "low-skill", skill(head.minSkill), Pick::LowSkill, 0, kWords);
    y += high;
    pickRow(ui, y, high, "Highest skill", "high-skill", skill(head.maxSkill), Pick::HighSkill, 0, kWords);
    y += high;
    pickRow(ui, y, high, "Your armour", "toughness", kToughness[std::min<size_t>(head.damageLevel, 3)], Pick::Toughness,
            0, kWords);
    y += high;

    const auto option = [&](std::string_view name, std::string_view words, uint8_t bit, bool turned)
    {
        bool on = ((head.options & bit) != 0) != turned;

        if (ui.toggle(name, control(ui, y, high, words, kLong), on))
        {
            head.options = static_cast<uint8_t>(on != turned ? head.options | bit : head.options & ~bit);
            setHead(document_, head);
        }

        y += high;
    };

    option("easy-landing", "Easy landing", data::kOptionLenientTouchdown, false);
    option("view-keys", "Outside views", data::kOptionNoViewKeys, true);
    option("map-all", "Map shows everything", data::kOptionMapShowsAll, false);

    size_t failures = 0;

    for (const SystemFacts& system : kFailingSystems)
    {
        failures += failureOf(document_, system.bit) ? 1 : 0;
    }

    ButtonLook look;

    look.size = 16.0f;

    if (ui.button("failures", {panel_.x + 14.0f, y, panelWide_ - 28.0f, high - 6.0f},
                  failures == 0 ? "YOUR FAILURES: NONE" : "YOUR FAILURES: " + std::to_string(failures), look))
    {
        sheet_ = Sheet::Failures;
    }
}

void EditorPage::failuresSheet(ui::Ui& ui, float y)
{
    const float high = sheetRow(ui, y, kFailingSystems.size());

    for (size_t i = 0; i < kFailingSystems.size(); ++i)
    {
        const SystemFacts& system = kFailingSystems[i];

        pickRow(ui, y, high, system.name, "fail-" + std::to_string(i + 1),
                failureText(failureOf(document_, system.bit)), Pick::Failure, i, 126.0f);
        y += high;
    }
}

void EditorPage::weatherSheet(ui::Ui& ui, float y)
{
    constexpr float kWords = 112.0f;
    const std::optional<data::WeatherRecord> kept = weatherIn(document_);
    const float high = sheetRow(ui, y, 12);
    bool own = kept.has_value();

    if (ui.toggle("own-weather", control(ui, y, high, "Set for this mission", 200.0f), own))
    {
        setWeather(document_, own ? std::optional(usualWeather()) : std::nullopt);
    }

    y += high;

    if (!kept)
    {
        ui.longText("weather-about", {panel_.x + 20.0f, y + 8.0f, panelWide_ - 36.0f, 120.0f},
                    "The game's usual weather: no clouds, no wind.", 16.0f, 24.0f, 0.9f);

        return;
    }

    WeatherValues values = weatherOf(*kept);
    int32_t what = 20;
    int32_t changed = 0;
    ui::Ui::NumberResult by; // how it was

    // `one`: what the text counts as 1. In hand it goes by `large`.
    const auto step = [&](std::string_view name, std::string_view words, std::string_view text, int32_t& value,
                          int32_t one, int32_t each, int32_t large, int32_t least, int32_t most, bool round)
    {
        ++what;

        auto put = ui.number(name, control(ui, y, high, words, kWords), text, least / one, most / one, 16.0f);

        if (put.any())
        {
            put.value *= one;

            const int32_t next = turned(value, put, each, large);

            value = round ? (next + most) % most : std::clamp(next, least, most);
            changed = what;
            by = put;
        }

        y += high;
    };

    const auto metres = [](int32_t half)
    {
        std::array<char, 24> text{};

        std::snprintf(text.data(), text.size(), half % 2 != 0 ? "%.1f m/s" : "%.0f m/s", half / 2.0);

        return std::string(text.data());
    };

    const auto degrees = [](int32_t value) { return std::to_string(value) + "\u00B0"; };

    step("temperature", "Temperature", std::to_string(values.temperature) + " \u00B0C", values.temperature, 1, 1, 10,
         -40, 45, false);
    step("pressure", "Pressure", std::to_string(values.pressure) + " hPa", values.pressure, 1, 1, 10, 930, 1070, false);
    step("wind-low", "Wind low", metres(values.windLow), values.windLow, 2, 2, 10, 0, 60, false);
    step("wind-low-from", "blows from", degrees(values.windLowFrom), values.windLowFrom, 1, 10, 90, 0, 360, true);
    step("wind-high", "Wind high", metres(values.windHigh), values.windHigh, 2, 2, 20, 0, 120, false);
    step("wind-high-from", "blows from", degrees(values.windHighFrom), values.windHighFrom, 1, 10, 90, 0, 360, true);
    step("gusts-hills", "Gusts, hills", metres(2 * values.gusts[0]), values.gusts[0], 1, 1, 5, 0, 30, false);
    step("gusts-mid", "at 2.4 km", metres(2 * values.gusts[1]), values.gusts[1], 1, 1, 5, 0, 30, false);
    step("gusts-high", "at 8.4 km", metres(2 * values.gusts[2]), values.gusts[2], 1, 1, 5, 0, 30, false);

    bool joined = changed != 0;

    if (ui.toggle("clouds", control(ui, y, high, "Clouds", kWords), values.clouds))
    {
        changed = 1;
        joined = false;
    }

    y += high;

    if (values.clouds)
    {
        step("cloud-base", "Clouds from", number(values.cloudBase) + " m", values.cloudBase, 1, 100, 500,
             kLeastCloudBase, kMostCloudBase, false);
        joined = joined || changed == what;
    }

    if (changed != 0 && values != weatherOf(*kept))
    {
        data::WeatherRecord record = *kept;

        setWeatherValues(record, values);
        setWeather(document_, record, joined ? steps(by, 0, -1, changed) : 0);
    }
}

// ---- the lists beside the panel

void EditorPage::sheetOptions(std::vector<Option>& all) const
{
    const data::MissionHeadRecord& head = document_.head();
    const auto add = [&](std::string_view text, int32_t value, int32_t now)
    { all.push_back({std::string(text), value, value == now}); };

    const auto sides = [&](uint8_t now)
    {
        if (now == 0)
        {
            add(data::missionSideName(0, document_.head().playerSide), 0, now);
        }

        for (uint8_t side = 1; side <= data::Mission::kMaxSide; ++side)
        {
            add(data::missionSideName(side, document_.head().playerSide), side, now);
        }
    };

    const auto skills = [&](uint8_t now)
    {
        for (uint8_t skill = 0; skill < 4; ++skill)
        {
            add(kSkills[skill], skill, now);
        }
    };

    switch (pick_)
    {
    case Pick::NewSide:
        sides(unitSide());
        break;

    case Pick::MissionSide:
        sides(head.playerSide);
        break;

    case Pick::LowSkill:
        skills(head.minSkill);
        break;

    case Pick::HighSkill:
        skills(head.maxSkill);
        break;

    case Pick::Toughness:
        for (size_t i = 0; i < kToughness.size(); ++i)
        {
            add(kToughness[i], static_cast<int32_t>(i), std::min<int32_t>(head.damageLevel, 3));
        }

        break;

    case Pick::Failure:
    {
        const std::optional<data::FailureRecord> now = failureOf(document_, kFailingSystems[pickPilot_].bit);

        all.push_back({"Works", 0, !now});

        bool found = !now;

        const auto fails = [&](uint32_t minutes, bool within)
        {
            const uint32_t steps = minutes * kMinute;
            const bool on = now && (within ? now->time == 0 && now->upTo == steps : now->time == steps);

            found = found || on;
            all.push_back({(within ? "Within " : "Fails at ") + std::to_string(minutes) + " min",
                           static_cast<int32_t>(minutes) + (within ? kWithin : 0), on});
        };

        for (const uint32_t minutes : kFailTimes)
        {
            fails(minutes, false);
        }

        for (const uint32_t minutes : kFailWithin)
        {
            fails(minutes, true);
        }

        if (!found)
        {
            all.insert(all.begin() + 1, {failureText(now), -1, true});
        }

        break;
    }

    default:
    {
        const Item* item = unitInHand();

        if (item == nullptr)
        {
            break;
        }

        const auto unit = item->as<data::UnitRecord>();

        if (pick_ == Pick::UnitSide)
        {
            sides(unit.side);
        }
        else
        {
            skills(unit.skill);
        }

        break;
    }
    }
}

void EditorPage::sheetChoose(int32_t value)
{
    const auto byte = static_cast<uint8_t>(value);
    data::MissionHeadRecord head = document_.head();

    switch (pick_)
    {
    case Pick::NewSide:
        unitSide_ = byte;
        return;

    case Pick::MissionSide:
        head.playerSide = byte;
        break;

    case Pick::LowSkill:
        head.minSkill = byte;
        head.maxSkill = std::max(head.maxSkill, byte);
        break;

    case Pick::HighSkill:
        head.maxSkill = byte;
        head.minSkill = std::min(head.minSkill, byte);
        break;

    case Pick::Toughness:
        head.damageLevel = byte;
        break;

    case Pick::Failure:
    {
        if (value < 0)
        {
            return;
        }

        const uint16_t system = kFailingSystems[pickPilot_].bit;
        std::optional<data::FailureRecord> failure;

        if (value > 0)
        {
            failure = data::FailureRecord{system, 0, 0};

            const uint32_t steps = static_cast<uint32_t>(value % kWithin) * kMinute;

            (value >= kWithin ? failure->upTo : failure->time) = steps;
        }

        setSystemFailure(document_, system, failure);

        return;
    }

    default:
    {
        const Item* item = unitInHand();

        if (item != nullptr)
        {
            auto unit = item->as<data::UnitRecord>();

            (pick_ == Pick::UnitSide ? unit.side : unit.skill) = byte;
            setUnit(document_, item->id, unit);
        }

        return;
    }
    }

    setHead(document_, head);
}

const Item* EditorPage::unitInHand() const
{
    const Selection& picked = document_.selection();
    const Item* item = picked.size() == 1 ? document_.find(picked.front().id) : nullptr;

    return item != nullptr && item->is(MissionRecordType::Unit) ? item : nullptr;
}

// ---- the title and the briefing

void EditorPage::openBriefing()
{
    constexpr size_t kBytes = 3; // of a letter

    const auto fill =
        [](std::vector<char>& text, size_t& length, std::string_view game, data::GameTextLines lines, size_t most)
    {
        text.assign(std::max(most, game.size()) * kBytes + 1, '\0');
        length = data::gameTextToUtf8(game, lines, text);
    };

    fill(titleText_, titleLength_, document_.title(), data::GameTextLines::One, data::Mission::kMaxTitle);
    fill(briefText_, briefLength_, document_.briefing(), data::GameTextLines::Many, data::Mission::kMaxBriefing);
    titleWas_.assign(titleText_.data(), titleLength_);
    briefWas_.assign(briefText_.data(), briefLength_);
    setMode(Mode::Select);
    over_ = Over::Briefing;
    overNew_ = true;
}

void EditorPage::keepBriefing()
{
    size_t lost = 0;

    const auto text = [&lost](std::string_view typed, const std::string& was, data::GameTextLines lines, size_t most)
    {
        std::optional<std::string> kept;

        if (typed != was)
        {
            kept.emplace(most, '\0');

            size_t gone = 0;

            kept->resize(data::gameTextFromUtf8(typed, lines, *kept, gone));
            lost += gone;
        }

        return kept;
    };

    const std::optional<std::string> title =
        text({titleText_.data(), titleLength_}, titleWas_, data::GameTextLines::One, data::Mission::kMaxTitle - 1);
    const std::optional<std::string> briefing =
        text({briefText_.data(), briefLength_}, briefWas_, data::GameTextLines::Many, data::Mission::kMaxBriefing - 1);

    if (title || briefing)
    {
        setTexts(document_, title, briefing);
    }

    if (lost != 0)
    {
        tell("Some letters became question marks",
             "A mission's file holds only the letters of Western Europe. BRIEFING shows what was kept.");
    }
}

void EditorPage::briefingPage(ui::Ui& ui)
{
    ui.canvas().box(ui.window(), ui::kInk.with(0.45f));

    const float wide = std::min(1000.0f, ui.width() - 60.0f);
    const Box box{(ui.width() - wide) / 2.0f, 30.0f, wide, ui.height() - 60.0f};

    ui.panel(box, 1.0f, 18.0f);

    const bool first = overNew_;

    overNew_ = false;

    const float x = box.x + 28.0f;
    const float room = wide - 56.0f;
    const float high = facts_.touch ? 56.0f : 48.0f;
    ButtonLook look;

    look.size = 16.0f;
    ui.label(x, box.y + 44.0f, "Title and briefing", 24.0f, Weight::Bold);

    const Box texts{x, box.y + 70.0f, room, high};
    const Box brief{x, texts.bottom() + 12.0f, room, box.bottom() - texts.bottom() - 36.0f};

    if (document_.readOnly())
    {
        ui.label(x + 8.0f, texts.y + high / 2.0f + 6.0f, titleWas_, 18.0f, Weight::Strong, 1.0f, Align::Left, room);
        ui.longText("briefing-text", brief, briefWas_, 17.0f, 26.0f);
    }
    else
    {
        ui.field("title", texts, titleText_, titleLength_, "The mission's title", 18.0f);
        ui.textArea("briefing-text", brief, briefText_, briefLength_, "What the pilot is to know", 17.0f, 26.0f);
        look.kind = ButtonKind::Go;
    }

    const Box done{box.right() - 28.0f - 130.0f, box.y + 14.0f, 130.0f, high - 4.0f};

    if (ui.button("briefing-done", done, "DONE", look) || ui.back())
    {
        over_ = Over::None;

        if (!document_.readOnly())
        {
            keepBriefing();
        }

        return;
    }

    look.kind = ButtonKind::Plain;

    if (!document_.readOnly() &&
        ui.button("briefing-cancel", {done.x - 140.0f, done.y, 130.0f, done.h}, "CANCEL", look))
    {
        over_ = Over::None;
    }
    else if (first)
    {
        ui.focus("briefing-done");
    }
}

} // namespace reborn::editor
