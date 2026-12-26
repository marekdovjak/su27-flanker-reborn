#include "editor/EditorPage.h"

#include "data/GameText.h"
#include "data/MissionSummary.h"
#include "editor/Commands.h"
#include "editor/MissionChecks.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <span>

namespace reborn::editor
{

using data::MissionRecordType;
using ui::Align;
using ui::Box;
using ui::ButtonKind;
using ui::ButtonLook;
using ui::Colour;
using ui::Input;
using ui::Weight;

namespace
{
constexpr double kUnits = 32.0; // of the world in a metre

constexpr Colour kOwn = ui::colour(0x62B0FF);
constexpr Colour kEnemy = ui::colour(0xFF7A66);
constexpr Colour kNobody = ui::colour(0xE4E8E2);
constexpr Colour kSelected = ui::colour(0xFFD166);
constexpr Colour kDark = ui::colour(0x10201C);
constexpr Colour kLines = ui::colour(0x21302D);

constexpr const char* kDot = "  \u00B7  ";
constexpr size_t kMostWhich = 8;

constexpr std::array<const char*, 14> kTasks{
    "None",          "Escort",     "Combat air patrol", "Intercept", "Ground alert", "Close support", "Fighter sweep",
    "Ground attack", "Anti-radar", "Point target",      "Anti-ship", "AWACS",        "Runway attack", "Reconnaissance"};
constexpr std::array<const char*, 13> kActions{
    "TURN",        "TAKE OFF",  "LAND",       "DROP BOMBS",  "MISSILE, GROUND", "MISSILE, SHIP", "ROCKETS",
    "LOOP BEGINS", "LOOP ENDS", "WINGMEN ON", "WINGMEN OFF", "HEIGHT LOCKED",   "HEIGHT FREE"};
constexpr std::array<const char*, 6> kSkills{"Average", "Good", "High", "Excellent", "You", "Another player"};

std::string number(int64_t value)
{
    std::string digits = std::to_string(value < 0 ? -value : value);
    for (size_t at = digits.size(); at > 3;)
    {
        at -= 3;
        digits.insert(at, ",");
    }
    return value < 0 ? "-" + digits : digits;
}

std::string clockText(int64_t steps, bool seconds)
{
    const int64_t s = (steps / 16) % (24 * 60 * 60);
    std::array<char, 16> text{};
    if (seconds)
    {
        std::snprintf(text.data(), text.size(), "%02d:%02d:%02d", static_cast<int>(s / 3600),
                      static_cast<int>(s / 60 % 60), static_cast<int>(s % 60));
    }
    else
    {
        std::snprintf(text.data(), text.size(), "%02d:%02d", static_cast<int>(s / 3600), static_cast<int>(s / 60 % 60));
    }
    return text.data();
}

std::string kilometres(double metres)
{
    std::array<char, 32> text{};
    std::snprintf(text.data(), text.size(), metres < 10000.0 ? "%.1f km" : "%.0f km", metres / 1000.0);
    return text.data();
}

std::string plainText(const std::string& game)
{
    std::string text(game.size() * 3 + 1, '\0');
    text.resize(data::gameTextToUtf8(game, data::GameTextLines::One, text));
    return text;
}

double legMetres(const data::WaypointRecord& a, const data::WaypointRecord& b)
{
    return std::hypot((static_cast<double>(a.x) - b.x) / kUnits, (static_cast<double>(a.z) - b.z) / kUnits);
}

// The steps from a point to the next (editor.md "The route").
double legSteps(const data::WaypointRecord& a, const data::WaypointRecord& b)
{
    const double speed = b.speed < 190 ? 300.0 : b.speed;
    return legMetres(a, b) * kUnits / speed;
}

const char* faultText(MissionFault fault)
{
    switch (fault)
    {
    case MissionFault::NobodyPlayer:
        return "Nobody flies as you: no flight has the player.";
    case MissionFault::PlayerCannotFly:
        return "Your aircraft is one that you cannot fly.";
    case MissionFault::SeveralPlayers:
        return "Several flights have the player: the first is yours.";
    case MissionFault::NoRoute:
        return "A flight has no route.";
    case MissionFault::RouteTooLong:
        return "A route has more than 32 points.";
    case MissionFault::TooManyAircraft:
        return "A flight has more than 4 aircraft.";
    case MissionFault::TooManyWeapons:
        return "A flight has more weapons than the file can hold.";
    case MissionFault::StartPastRoute:
        return "A flight starts past the end of its route.";
    case MissionFault::OnePoint:
        return "A flight has a single point and does not wait on the ground.";
    }
    return "";
}

// An outline round the origin, the nose up, turned and filled.
void outline(ui::Canvas& canvas, double x, double y, double turn, double size,
             std::span<const std::array<float, 2>> corners, const Colour& fill)
{
    const double c = std::cos(turn) * size;
    const double s = std::sin(turn) * size;
    const auto placeX = [&](size_t i) { return static_cast<float>(x + corners[i][0] * c - corners[i][1] * s); };
    const auto placeY = [&](size_t i) { return static_cast<float>(y + corners[i][0] * s + corners[i][1] * c); };
    for (size_t i = 0; i < corners.size(); ++i)
    {
        const size_t next = (i + 1) % corners.size();
        canvas.triangle(static_cast<float>(x), static_cast<float>(y), placeX(i), placeY(i), placeX(next), placeY(next),
                        fill);
    }
    for (size_t i = 0; i < corners.size(); ++i)
    {
        const size_t next = (i + 1) % corners.size();
        canvas.line(placeX(i), placeY(i), placeX(next), placeY(next), 1.5f, kDark);
    }
}

void circle(ui::Canvas& canvas, double x, double y, double radius, const Colour& fill, const Colour& line, float wide)
{
    const float r = static_cast<float>(radius);
    canvas.box({static_cast<float>(x) - r, static_cast<float>(y) - r, 2.0f * r, 2.0f * r}, fill, r, line, wide);
}

// Lines of a small picture for the strip, corners after one another; a pen up between them.
constexpr float kPenUp = 1000.0f;
using Stroke = std::array<float, 2>;
constexpr std::array kSelectIcon{Stroke{-7, -10}, Stroke{8, 2},  Stroke{1, 3},  Stroke{4, 11},
                                 Stroke{0, 12},   Stroke{-3, 4}, Stroke{-7, 8}, Stroke{-7, -10}};
constexpr std::array kAircraftIcon{Stroke{0, -12}, Stroke{3, -3},  Stroke{12, 5},  Stroke{3, 4},
                                   Stroke{5, 11},  Stroke{0, 9},   Stroke{-5, 11}, Stroke{-3, 4},
                                   Stroke{-12, 5}, Stroke{-3, -3}, Stroke{0, -12}};
constexpr std::array kDefenceIcon{Stroke{-11, 9}, Stroke{11, 9}, Stroke{0, -11}, Stroke{-11, 9}};
constexpr std::array kShipIcon{Stroke{-13, -2},   Stroke{13, -2}, Stroke{8, 7},   Stroke{-8, 7}, Stroke{-13, -2},
                               Stroke{kPenUp, 0}, Stroke{-3, -2}, Stroke{-3, -9}, Stroke{4, -9}, Stroke{4, -2}};
constexpr std::array kRadarIcon{Stroke{-9, -7}, Stroke{-8, 0},     Stroke{-4, 5}, Stroke{1, 7},  Stroke{7, 7},
                                Stroke{-9, -7}, Stroke{kPenUp, 0}, Stroke{-1, 0}, Stroke{8, -9}, Stroke{kPenUp, 0},
                                Stroke{-3, 6},  Stroke{-3, 11},    Stroke{4, 11}};
constexpr std::array kObjectIcon{Stroke{-10, 10}, Stroke{-10, -3}, Stroke{0, -11},
                                 Stroke{10, -3},  Stroke{10, 10},  Stroke{-10, 10}};
constexpr std::array kTargetIcon{Stroke{0, -11},    Stroke{0, 11}, Stroke{kPenUp, 0}, Stroke{-11, 0}, Stroke{11, 0},
                                 Stroke{kPenUp, 0}, Stroke{-7, 0}, Stroke{-5, -5},    Stroke{0, -7},  Stroke{5, -5},
                                 Stroke{7, 0},      Stroke{5, 5},  Stroke{0, 7},      Stroke{-5, 5},  Stroke{-7, 0}};

struct Kind
{
    std::string_view name;
    std::string_view text;
    std::span<const Stroke> icon;
};
constexpr std::array<Kind, 7> kKinds{{{"select", "SELECT", kSelectIcon},
                                      {"aircraft", "AIRCRAFT", kAircraftIcon},
                                      {"defence", "AIR DEF.", kDefenceIcon},
                                      {"ship", "SHIP", kShipIcon},
                                      {"radar", "RADAR", kRadarIcon},
                                      {"object", "OBJECT", kObjectIcon},
                                      {"target", "TARGET", kTargetIcon}}};
} // namespace

bool isMissionName(std::string_view name)
{
    if (name.empty() || name.front() == ' ' || name.back() == ' ')
    {
        return false;
    }
    return std::all_of(name.begin(), name.end(),
                       [](char c)
                       {
                           return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                                  c == ' ' || c == '-' || c == '_';
                       });
}

// ---- what is on the map

void EditorPage::setGround(GroundHeight ground, const MapBounds& bounds)
{
    ground_ = std::move(ground);
    heights_.clear();
    camera_.setBounds(bounds);
}

double EditorPage::groundAt(double north, double east) const
{
    const auto n = static_cast<uint32_t>(static_cast<int32_t>(std::lround(north)));
    const auto e = static_cast<uint32_t>(static_cast<int32_t>(std::lround(east)));
    const uint64_t place = static_cast<uint64_t>(n) << 32 | e;
    const auto kept = heights_.find(place);
    if (kept != heights_.end())
    {
        return kept->second;
    }
    if (heights_.size() > 20000)
    {
        heights_.clear();
    }
    return heights_.emplace(place, ground_(north, east)).first->second;
}

bool EditorPage::position(const Item& item, int32_t point, int32_t& x, int32_t& z)
{
    if (item.is(MissionRecordType::FlightGroup))
    {
        const Group group = groupOf(item);
        const size_t at = point < 0 ? 0 : static_cast<size_t>(point);
        if (at >= group.route.size())
        {
            return false;
        }
        x = group.route[at].x;
        z = group.route[at].z;
        return true;
    }
    if (item.is(MissionRecordType::Unit))
    {
        const auto unit = item.as<data::UnitRecord>();
        x = unit.x;
        z = unit.z;
        return true;
    }
    if (item.is(MissionRecordType::TargetMark))
    {
        const auto mark = item.as<data::TargetMarkRecord>();
        x = mark.x;
        z = mark.z;
        return true;
    }
    return false;
}

MapPoint EditorPage::groundOf(const Picked& picked) const
{
    MapPoint point;
    const Item* item = document_.find(picked.id);
    int32_t x = 0;
    int32_t z = 0;
    if (item != nullptr && position(*item, picked.point, x, z))
    {
        point.north = x / kUnits;
        point.east = z / kUnits;
        point.up = groundAt(point.north, point.east);
    }
    return point;
}

bool EditorPage::placeOf(const Picked& picked, double& x, double& y) const
{
    const Item* item = document_.find(picked.id);
    int32_t atX = 0;
    int32_t atZ = 0;
    if (item == nullptr || !position(*item, picked.point, atX, atZ))
    {
        return false;
    }
    camera_.toPage(groundOf(picked), x, y);
    return true;
}

std::optional<Picked> EditorPage::named(std::string_view name) const
{
    const size_t space = name.find(' ');
    const std::string_view kind = name.substr(0, space);
    size_t wanted = 0;
    int32_t point = -1;
    bool past = false;
    for (const char c : space == std::string_view::npos ? std::string_view() : name.substr(space + 1))
    {
        if (c == '.' && !past)
        {
            past = true;
            point = 0;
        }
        else if (c < '0' || c > '9')
        {
            return std::nullopt;
        }
        else if (past)
        {
            point = point * 10 + (c - '0');
        }
        else
        {
            wanted = wanted * 10 + static_cast<size_t>(c - '0');
        }
    }
    const MissionRecordType type = kind == "flight" ? MissionRecordType::FlightGroup
                                   : kind == "unit" ? MissionRecordType::Unit
                                                    : MissionRecordType::TargetMark;
    if (kind != "flight" && kind != "unit" && kind != "mark")
    {
        return std::nullopt;
    }
    for (const Item& item : document_.items())
    {
        if (item.is(type) && wanted-- == 1)
        {
            return Picked{item.id, point};
        }
    }
    return std::nullopt;
}

std::string EditorPage::aircraftName(uint8_t type) const
{
    // The types past the table are the Su-27 again.
    const size_t at = type < facts_.aircraft.size() ? type : 0;
    return at < facts_.aircraft.size() ? facts_.aircraft[at] : "Aircraft " + std::to_string(type);
}

std::string EditorPage::flightName(ItemId id) const
{
    size_t count = 0;
    for (const Item& item : document_.items())
    {
        count += item.is(MissionRecordType::FlightGroup) ? 1 : 0;
        if (item.id == id)
        {
            break;
        }
    }
    return "Flight " + std::to_string(count);
}

std::string EditorPage::nameOf(const Picked& picked) const
{
    const Item* item = document_.find(picked.id);
    if (item == nullptr)
    {
        return {};
    }
    if (item->is(MissionRecordType::FlightGroup))
    {
        const Group group = groupOf(*item);
        std::string name = flightName(picked.id);
        if (picked.point > 0)
        {
            return name + ", point " + std::to_string(picked.point);
        }
        return name + ", " + aircraftName(group.record.type) + " \u00D7 " +
               std::to_string(group.record.countMinus1 + 1);
    }
    if (item->is(MissionRecordType::Unit))
    {
        const auto unit = item->as<data::UnitRecord>();
        return unit.type < facts_.units.size() ? facts_.units[unit.type].name : "Object " + std::to_string(unit.kind);
    }
    return item->is(MissionRecordType::TargetMark) ? "Target mark" : "";
}

Colour EditorPage::colourOf(uint8_t side) const
{
    return side == 0 ? kNobody : side == document_.head().playerSide ? kOwn : kEnemy;
}

void EditorPage::findMarks()
{
    marks_.clear();
    const auto add = [&](const Picked& picked)
    {
        Mark mark{picked};
        if (placeOf(picked, mark.x, mark.y))
        {
            marks_.push_back(mark);
        }
    };
    for (const Item& item : document_.items())
    {
        const bool group = item.is(MissionRecordType::FlightGroup);
        if (!group && !item.is(MissionRecordType::Unit) && !item.is(MissionRecordType::TargetMark))
        {
            continue;
        }
        add({item.id, -1});
        // The points of the flight in hand alone: the others' would lie in the way.
        const Selection& picked = document_.selection();
        if (group && std::any_of(picked.begin(), picked.end(), [&](const Picked& one) { return one.id == item.id; }))
        {
            const size_t points = groupOf(item).route.size();
            for (size_t i = 1; i < points; ++i)
            {
                add({item.id, static_cast<int32_t>(i)});
            }
        }
    }
}

// ---- opened and saved

void EditorPage::opened(std::string_view file, bool own)
{
    file_ = file;
    own_ = own;
    shown_ = false;
    over_ = Over::None;
    gesture_ = Gesture::None;
    tab_ = Tab::Route;
}

void EditorPage::savedAs(std::string_view file)
{
    file_ = file;
    own_ = true;
}

void EditorPage::tell(std::string_view title, std::string_view text)
{
    messageTitle_ = title;
    messageText_ = text;
    over_ = Over::Message;
    overNew_ = true;
}

void EditorPage::askReplace(std::string_view name, bool leaves)
{
    replaceName_ = name;
    leaves_ = leaves;
    over_ = Over::Replace;
    overNew_ = true;
}

void EditorPage::save(EditorAction& action, bool leaves)
{
    leaves_ = leaves;
    if (own_)
    {
        action.what = leaves ? EditorAction::What::SaveLeave : EditorAction::What::Save;
        action.name = file_;
        action.replace = true;
        return;
    }
    // Its first save: a name of its own, never the game's file.
    std::string name = file_.substr(0, file_.rfind('.'));
    std::erase_if(name, [](char c) { return !isMissionName(std::string_view(&c, 1)) && c != ' '; });
    name = name.empty() ? "MISSION" : name.substr(0, 32);
    nameLength_ = name.size();
    std::copy(name.begin(), name.end(), name_.begin());
    over_ = Over::Name;
    overNew_ = true;
}

EditorAction EditorPage::key(EditorKey key)
{
    EditorAction action;
    if (over_ != Over::None || gesture_ != Gesture::None)
    {
        return action;
    }
    switch (key)
    {
    case EditorKey::Undo:
        document_.undo();
        break;
    case EditorKey::Redo:
        document_.redo();
        break;
    case EditorKey::Copy:
        if (Clipboard things = copySelected(document_); !things.empty())
        {
            clipboard_ = std::move(things);
        }
        break;
    case EditorKey::Paste:
        if (!clipboard_.empty())
        {
            const auto beside = static_cast<int32_t>(std::lround(camera_.scale() * 40.0 * kUnits));
            paste(document_, clipboard_, beside, -beside);
        }
        break;
    case EditorKey::Save:
        if (!document_.readOnly() && (document_.changed() || !own_))
        {
            save(action, false);
        }
        break;
    case EditorKey::SelectAll:
        document_.selectAll();
        break;
    case EditorKey::Delete:
        deleteThem();
        break;
    }
    return action;
}

void EditorPage::deleteThem()
{
    deleteSelected(document_);
}

// ---- the page

void EditorPage::layOut(const ui::Ui& ui)
{
    barHigh_ = facts_.touch ? 68.0f : 58.0f;
    panelWide_ = facts_.touch ? 370.0f : 330.0f;
    const Box all = ui.window();
    const float right = ui.width() - panelWide_;
    panel_ = {right, barHigh_, all.right() - right, all.bottom() - barHigh_};
    map_ = {all.x, barHigh_, right - all.x, all.bottom() - barHigh_};
    const float wide = (facts_.touch ? 72.0f : 62.0f) + 12.0f;
    const float high = facts_.touch ? 66.0f : 56.0f;
    strip_ = {10.0f, barHigh_ + 12.0f, wide, static_cast<float>(kKinds.size()) * (high + 4.0f) + 8.0f};
    const float side = facts_.touch ? 56.0f : 46.0f;
    zoom_ = {right - side - 12.0f, ui.height() - 3.0f * side - 52.0f, side, 3.0f * side + 12.0f};
    camera_.setPlace(map_.x + map_.w / 2.0f, map_.y + map_.h / 2.0f, map_.w, map_.h);
}

bool EditorPage::overMap(double x, double y) const
{
    const float px = static_cast<float>(x);
    const float py = static_cast<float>(y);
    return over_ == Over::None && map_.contains(px, py) && !strip_.contains(px, py) && !zoom_.contains(px, py);
}

void EditorPage::showMission()
{
    bool any = false;
    double south = 0.0;
    double north = 0.0;
    double west = 0.0;
    double east = 0.0;
    const auto add = [&](int32_t x, int32_t z)
    {
        const double n = x / kUnits;
        const double e = z / kUnits;
        south = any ? std::min(south, n) : n;
        north = any ? std::max(north, n) : n;
        west = any ? std::min(west, e) : e;
        east = any ? std::max(east, e) : e;
        any = true;
    };
    for (const Item& item : document_.items())
    {
        if (item.is(MissionRecordType::FlightGroup))
        {
            for (const data::WaypointRecord& point : groupOf(item).route)
            {
                add(point.x, point.z);
            }
            continue;
        }
        int32_t x = 0;
        int32_t z = 0;
        if (position(item, -1, x, z))
        {
            add(x, z);
        }
    }
    if (any)
    {
        // The strip lies over the map's left side: nothing of the mission under it.
        const double under = static_cast<double>(strip_.right() - map_.x) / static_cast<double>(map_.w);
        camera_.show(south, north, east - (east - west) / (1.0 - std::clamp(under, 0.0, 0.5)), east, ground_);
    }
    else
    {
        camera_.showCrimea(static_cast<double>(strip_.right() - map_.x), ground_);
    }
}

EditorAction EditorPage::build(ui::Ui& ui)
{
    EditorAction action;
    layOut(ui);
    if (!shown_)
    {
        shown_ = true;
        showMission();
    }
    const Input& input = ui.input();
    if (input.kind == Input::Kind::Move || input.kind == Input::Kind::Down)
    {
        pointerX_ = input.x;
        pointerY_ = input.y;
    }
    if (input.kind == Input::Kind::Cancel || (input.kind == Input::Kind::Up && input.finger))
    {
        pointerX_ = -1.0;
        pointerY_ = -1.0;
    }
    drawMap(ui);
    ui.enable(over_ == Over::None);
    statusLine(ui);
    strip(ui);
    zoomBar(ui);
    panel(ui);
    topBar(ui, action);
    if (over_ != Over::None)
    {
        ui.enable(true);
        overPage(ui, action);
    }
    else
    {
        mapInput(ui);
        if (ui.back())
        {
            if (!document_.selection().empty())
            {
                document_.select({});
            }
            else if (document_.changed())
            {
                over_ = Over::Leave;
                overNew_ = true;
            }
            else
            {
                action.what = EditorAction::What::Leave;
            }
        }
    }
    return action;
}

void EditorPage::drawAircraft(ui::Canvas& canvas, double x, double y, double turn, double size, const Colour& colour)
{
    static constexpr std::array<std::array<float, 2>, 10> kPlane{
        {{0, -16}, {4, -4}, {15, 6}, {4, 5}, {6, 14}, {0, 11}, {-6, 14}, {-4, 5}, {-15, 6}, {-4, -4}}};
    outline(canvas, x, y, turn, size, kPlane, colour);
}

void EditorPage::drawSign(ui::Canvas& canvas, double x, double y, UnitSign sign, const Colour& colour)
{
    static constexpr std::array<std::array<float, 2>, 3> kDefence{{{-11, 9}, {11, 9}, {0, -12}}};
    static constexpr std::array<std::array<float, 2>, 4> kShip{{{-16, -4}, {16, -4}, {9, 7}, {-10, 7}}};
    static constexpr std::array<std::array<float, 2>, 5> kRadar{{{-9, -9}, {9, 6}, {4, 9}, {-4, 7}, {-9, 1}}};
    static constexpr std::array<std::array<float, 2>, 4> kObject{{{-7, -7}, {7, -7}, {7, 7}, {-7, 7}}};
    const double size = facts_.touch ? 1.15 : 1.0;
    switch (sign)
    {
    case UnitSign::AirDefence:
        outline(canvas, x, y, 0.0, size, kDefence, colour);
        break;
    case UnitSign::Ship:
        outline(canvas, x, y, 0.0, size, kShip, colour);
        break;
    case UnitSign::Radar:
        outline(canvas, x, y, 0.0, size, kRadar, colour);
        break;
    case UnitSign::Object:
        outline(canvas, x, y, 0.0, size * 0.8, kObject, colour);
        break;
    }
}

void EditorPage::drawRoute(ui::Canvas& canvas, const Group& group, ItemId id, bool selected)
{
    std::vector<std::array<float, 2>> places;
    for (size_t i = 0; i < group.route.size(); ++i)
    {
        double x = 0.0;
        double y = 0.0;
        placeOf({id, static_cast<int32_t>(i)}, x, y);
        places.push_back({static_cast<float>(x), static_cast<float>(y)});
    }
    const auto lines = [&](float wide, const Colour& colour)
    {
        for (size_t i = 1; i < places.size(); ++i)
        {
            canvas.line(places[i - 1][0], places[i - 1][1], places[i][0], places[i][1], wide, colour);
        }
    };
    if (!selected)
    {
        lines(1.5f, colourOf(group.record.side).with(0.55f));
        return;
    }
    lines(5.0f, kDark.with(0.75f));
    lines(2.5f, kSelected);
    const float radius = facts_.touch ? 14.0f : 9.0f;
    const float letters = facts_.touch ? 16.0f : 13.0f;
    for (size_t i = 1; i < places.size(); ++i)
    {
        const bool on = document_.isSelected(id, static_cast<int32_t>(i));
        circle(canvas, places[i][0], places[i][1], on ? radius + 5.0f : radius, on ? kSelected : ui::kLight, kDark,
               2.0f);
        canvas.text(places[i][0], places[i][1] + letters * 0.36f, std::to_string(i), letters, kDark, Weight::Bold,
                    Align::Middle);
    }
}

void EditorPage::drawMap(ui::Ui& ui)
{
    ui::Canvas& canvas = ui.canvas();
    const Box before = canvas.clip(map_);
    // The grid, its lines 80 to 200 points from each other where one of these steps gives it.
    constexpr std::array<double, 7> kGrid{1000.0, 2000.0, 5000.0, 10000.0, 20000.0, 50000.0, 100000.0};
    double grid = kGrid.back();
    for (const double step : kGrid)
    {
        if (step / camera_.scale() >= 80.0)
        {
            grid = step;
            break;
        }
    }
    const double halfEast = map_.w / 2.0 * camera_.scale();
    const double halfNorth = map_.h / 2.0 * camera_.scale();
    for (double e = std::ceil((camera_.east() - halfEast) / grid) * grid; e < camera_.east() + halfEast; e += grid)
    {
        const float x = static_cast<float>(camera_.middleX() + (e - camera_.east()) / camera_.scale());
        canvas.line(x, map_.y, x, map_.bottom(), 1.0f, kLines.with(0.16f));
    }
    for (double n = std::ceil((camera_.north() - halfNorth) / grid) * grid; n < camera_.north() + halfNorth; n += grid)
    {
        const float y = static_cast<float>(camera_.middleY() - (n - camera_.north()) / camera_.scale());
        canvas.line(map_.x, y, map_.right(), y, 1.0f, kLines.with(0.16f));
    }

    for (const AirfieldFacts& field : facts_.airfields)
    {
        double x = 0.0;
        double y = 0.0;
        camera_.toPage({field.north, field.east, groundAt(field.north, field.east)}, x, y);
        const double half = std::max(field.half / camera_.scale(), 18.0);
        const float dx = static_cast<float>(std::sin(field.course) * half);
        const float dy = static_cast<float>(-std::cos(field.course) * half);
        const float px = static_cast<float>(x);
        const float py = static_cast<float>(y);
        canvas.line(px - dx, py - dy, px + dx, py + dy, 9.0f, ui::colour(0x39433F));
        for (int i = -2; i <= 2; ++i)
        {
            const float at = static_cast<float>(i) * 0.36f;
            canvas.line(px + dx * (at - 0.08f), py + dy * (at - 0.08f), px + dx * (at + 0.08f), py + dy * (at + 0.08f),
                        1.6f, ui::kLight);
        }
    }

    // Under everything the reach of the air defence.
    for (const Item& item : document_.items())
    {
        if (!item.is(MissionRecordType::Unit))
        {
            continue;
        }
        const auto unit = item.as<data::UnitRecord>();
        const double reach = unit.type < facts_.units.size() ? facts_.units[unit.type].reach / camera_.scale() : 0.0;
        double x = 0.0;
        double y = 0.0;
        if (reach < 16.0 || reach > 4000.0 || !placeOf({item.id, -1}, x, y))
        {
            continue;
        }
        const Colour colour = colourOf(unit.side);
        circle(canvas, x, y, reach, colour.with(0.05f), colour.with(document_.isSelected(item.id) ? 0.95f : 0.45f),
               1.5f);
    }
    const Selection& picked = document_.selection();
    const auto inHand = [&](ItemId id)
    { return std::any_of(picked.begin(), picked.end(), [id](const Picked& one) { return one.id == id; }); };
    for (const bool selected : {false, true})
    {
        for (const Item& item : document_.items())
        {
            if (item.is(MissionRecordType::FlightGroup) && inHand(item.id) == selected)
            {
                drawRoute(canvas, groupOf(item), item.id, selected);
            }
        }
    }
    const double size = facts_.touch ? 1.25 : 1.0;
    for (const bool selected : {false, true})
    {
        for (const Item& item : document_.items())
        {
            double x = 0.0;
            double y = 0.0;
            if (inHand(item.id) != selected || !placeOf({item.id, -1}, x, y) || x < map_.x - 40.0 ||
                x > map_.right() + 40.0 || y < map_.y - 40.0 || y > map_.bottom() + 40.0)
            {
                continue;
            }
            if (selected && (document_.isSelected(item.id) || document_.isSelected(item.id, 0)))
            {
                circle(canvas, x, y, 26.0 * size, kSelected.with(0.28f), kSelected, 2.5f);
            }
            if (item.is(MissionRecordType::FlightGroup))
            {
                const Group group = groupOf(item);
                double turn = 0.0;
                if (group.route.size() > 1)
                {
                    turn = std::atan2(static_cast<double>(group.route[1].z) - group.route[0].z,
                                      static_cast<double>(group.route[1].x) - group.route[0].x);
                }
                drawAircraft(canvas, x, y, turn, size, colourOf(group.record.side));
            }
            else if (item.is(MissionRecordType::Unit))
            {
                const auto unit = item.as<data::UnitRecord>();
                drawSign(canvas, x, y,
                         unit.type < facts_.units.size() ? facts_.units[unit.type].sign : UnitSign::Object,
                         colourOf(unit.side));
            }
            else
            {
                circle(canvas, x, y, 9.0, {0, 0, 0, 0}, kSelected, 2.0f);
                const float px = static_cast<float>(x);
                const float py = static_cast<float>(y);
                canvas.line(px - 13.0f, py, px + 13.0f, py, 2.0f, kSelected);
                canvas.line(px, py - 13.0f, px, py + 13.0f, 2.0f, kSelected);
            }
        }
    }
    canvas.unclip(before);
}

void EditorPage::statusLine(ui::Ui& ui)
{
    double x = pointerX_;
    double y = pointerY_;
    if (!overMap(x, y))
    {
        x = camera_.middleX();
        y = camera_.middleY();
    }
    const MapPoint point = camera_.toGround(x, y, ground_);
    const auto way = [](double metres, const char* more, const char* less)
    {
        std::array<char, 32> text{};
        std::snprintf(text.data(), text.size(), "%.1f km %s", std::abs(metres) / 1000.0, metres < 0.0 ? less : more);
        return std::string(text.data());
    };
    const std::string words = way(point.north, "N", "S") + "   " + way(point.east, "E", "W") + kDot + "ground " +
                              number(std::lround(point.up)) + " m" + kDot +
                              (camera_.perspective() ? "perspective" : "flat");
    const float left = strip_.right() + 10.0f;
    const Box box{left, ui.height() - 38.0f, 400.0f, 28.0f};
    ui.panel(box, 0.85f, 7.0f);
    ui.label(box.x + 14.0f, box.y + 19.0f, words, 14.0f, Weight::Regular, 1.0f, Align::Left, box.w - 24.0f);
}

void EditorPage::strip(ui::Ui& ui)
{
    ui.panel(strip_, 0.92f, 12.0f);
    const float high = (strip_.h - 8.0f) / static_cast<float>(kKinds.size()) - 4.0f;
    for (size_t i = 0; i < kKinds.size(); ++i)
    {
        const Box box{strip_.x + 6.0f, strip_.y + 6.0f + static_cast<float>(i) * (high + 4.0f), strip_.w - 12.0f, high};
        const bool on = i == 0;
        if (on)
        {
            ui.canvas().box(box, ui::kChosen, 8.0f, ui::kLight.with(0.7f), 1.2f);
        }
        const Colour colour = ui::kLight.with(on ? 1.0f : 0.4f); // the new things are step 16's and 17's
        const float x = box.x + box.w / 2.0f;
        const float y = box.y + box.h * 0.38f;
        const std::span<const Stroke> icon = kKinds[i].icon;
        for (size_t k = 1; k < icon.size(); ++k)
        {
            if (icon[k][0] != kPenUp && icon[k - 1][0] != kPenUp)
            {
                ui.canvas().line(x + icon[k - 1][0], y + icon[k - 1][1], x + icon[k][0], y + icon[k][1], 1.8f, colour);
            }
        }
        ui.label(x, box.bottom() - 7.0f, kKinds[i].text, 11.0f, Weight::Regular, on ? 0.95f : 0.45f, Align::Middle);
    }
}

void EditorPage::zoomBar(ui::Ui& ui)
{
    const float side = zoom_.w;
    ButtonLook look;
    look.size = 24.0f;
    const double x = camera_.middleX();
    const double y = camera_.middleY();
    if (ui.button("zoom-in", {zoom_.x, zoom_.y, side, side}, "+", look))
    {
        camera_.zoom(1.5, x, y, ground_);
    }
    if (ui.button("zoom-out", {zoom_.x, zoom_.y + side + 6.0f, side, side}, "\u2212", look))
    {
        camera_.zoom(1.0 / 1.5, x, y, ground_);
    }
    look.size = 13.0f;
    if (ui.button("zoom-all", {zoom_.x, zoom_.y + 2.0f * (side + 6.0f), side, side}, "ALL", look))
    {
        showMission();
    }
}

void EditorPage::topBar(ui::Ui& ui, EditorAction& action)
{
    const Box all = ui.window();
    ui.canvas().box({all.x, all.y, all.w, barHigh_ - all.y}, ui::kPanel.with(0.94f));
    const float high = facts_.touch ? 50.0f : 42.0f;
    const float y = (barHigh_ - high) / 2.0f;
    const auto button = [&](std::string_view name, float x, float wide, std::string_view text, float size, bool can,
                            ButtonKind kind = ButtonKind::Plain)
    {
        ButtonLook look;
        look.size = size;
        look.kind = can ? kind : ButtonKind::Dim;
        return ui.button(name, {x, y, wide, high}, text, look);
    };
    if (button("menu", 10.0f, 84.0f, "\u2039  MENU", 15.0f, true))
    {
        if (document_.changed())
        {
            over_ = Over::Leave;
            overNew_ = true;
        }
        else
        {
            action.what = EditorAction::What::Leave;
        }
    }
    std::string title = plainText(document_.title());
    title = title.empty() ? (file_.empty() ? "New mission" : file_) : title;
    ui.label(110.0f, barHigh_ / 2.0f + 7.0f, title, 19.0f, Weight::Bold, 1.0f, Align::Left,
             document_.changed() ? 164.0f : 180.0f);
    if (document_.changed())
    {
        const float wide = std::min(ui::textWidth(title, 19.0f, Weight::Bold), 164.0f);
        ui.label(110.0f + wide + 6.0f, barHigh_ / 2.0f + 7.0f, "\u2022", 19.0f, Weight::Bold);
    }
    float x = 300.0f;
    if (button("undo", x, 48.0f, "\u21B6", 22.0f, document_.canUndo()))
    {
        document_.undo();
    }
    x += 54.0f;
    if (button("redo", x, 48.0f, "\u21B7", 22.0f, document_.canRedo()))
    {
        document_.redo();
    }
    x += 54.0f;
    if (button("copy", x, 66.0f, "COPY", 14.0f, !document_.selection().empty()))
    {
        key(EditorKey::Copy);
    }
    x += 72.0f;
    if (button("paste", x, 70.0f, "PASTE", 14.0f, !clipboard_.empty() && !document_.readOnly()))
    {
        key(EditorKey::Paste);
    }
    x += 90.0f;
    button("time", x, 74.0f, clockText(document_.head().clock, false), 14.0f, false);
    x += 80.0f;
    button("weather", x, 92.0f, "WEATHER", 14.0f, false);
    x += 98.0f;
    button("briefing", x, 96.0f, "BRIEFING", 14.0f, false);
    x += 102.0f;
    if (button("more", x, 68.0f, "MORE", 14.0f, true))
    {
        over_ = Over::More;
        overNew_ = true;
    }
    if (button("save", ui.width() - 256.0f, 100.0f, "SAVE", 16.0f,
               !document_.readOnly() && (document_.changed() || !own_)))
    {
        save(action, false);
    }
    if (button("fly", ui.width() - 146.0f, 136.0f, "FLY  \u203A", 20.0f, true, ButtonKind::Go))
    {
        std::string why;
        for (const FoundFault& found : checkMission(document_))
        {
            if (isGrave(found.fault))
            {
                why += (why.empty() ? "" : "\n") + std::string(faultText(found.fault));
                if (found.item != 0)
                {
                    why += " (" + nameOf({found.item, -1}) + ")";
                }
            }
        }
        if (why.empty())
        {
            action.what = EditorAction::What::Fly;
        }
        else
        {
            tell("The mission cannot be flown yet", why);
        }
    }
}

// ---- the panel

float EditorPage::row(ui::Ui& ui, float y, std::string_view name, std::string_view value)
{
    const float high = facts_.touch ? 44.0f : 38.0f;
    const float middle = y + high / 2.0f + 5.0f;
    ui.label(panel_.x + 20.0f, middle, name, 16.0f, Weight::Regular, 0.85f);
    ui.label(panel_.x + panelWide_ - 18.0f, middle, value, 16.0f, Weight::Strong, 1.0f, Align::Right,
             panelWide_ - 56.0f - ui::textWidth(name, 16.0f));
    return y + high;
}

void EditorPage::panel(ui::Ui& ui)
{
    ui.canvas().box(panel_, ui::kPanel.with(0.95f));
    const Selection& picked = document_.selection();
    if (picked.empty())
    {
        missionPanel(ui);
        return;
    }
    const ItemId first = picked.front().id;
    const bool one = std::all_of(picked.begin(), picked.end(), [first](const Picked& p) { return p.id == first; });
    const Item* item = document_.find(first);
    if (!one || item == nullptr)
    {
        ui.label(panel_.x + 20.0f, barHigh_ + 34.0f, number(static_cast<int64_t>(picked.size())) + " things selected",
                 22.0f, Weight::Bold);
        ui.label(panel_.x + 20.0f, barHigh_ + 58.0f, "Drag one of them: all of them move", 15.0f, Weight::Regular,
                 0.85f);
    }
    else if (item->is(MissionRecordType::FlightGroup))
    {
        flightPanel(ui, *item);
    }
    else
    {
        unitPanel(ui, *item);
    }
    // At the bottom: what is selected goes.
    const bool point = one && picked.front().point >= 0;
    ButtonLook look;
    look.size = 14.0f;
    look.kind = document_.readOnly() ? ButtonKind::Dim : ButtonKind::Plain;
    const float high = facts_.touch ? 50.0f : 44.0f;
    if (ui.button("delete", {panel_.x + 14.0f, ui.height() - high - 14.0f, panelWide_ - 28.0f, high},
                  point ? "DELETE POINT" : "DELETE", look))
    {
        deleteThem();
    }
}

void EditorPage::missionPanel(ui::Ui& ui)
{
    size_t flights = 0;
    size_t units = 0;
    size_t targets = 0;
    for (const Item& item : document_.items())
    {
        flights += item.is(MissionRecordType::FlightGroup) ? 1 : 0;
        units += item.is(MissionRecordType::Unit) ? 1 : 0;
        targets += item.is(MissionRecordType::TargetMark) ? 1 : 0;
    }
    const float x = panel_.x + 20.0f;
    ui.label(x, barHigh_ + 34.0f, "The mission", 22.0f, Weight::Bold);
    ui.label(x, barHigh_ + 58.0f,
             std::string(data::missionSideName(document_.head().playerSide)) + kDot +
                 (own_            ? file_
                  : file_.empty() ? "not saved yet"
                                  : "a copy of " + file_),
             15.0f, Weight::Regular, 0.85f, Align::Left, panelWide_ - 40.0f);
    float y = barHigh_ + 76.0f;
    y = row(ui, y, "Flights", number(static_cast<int64_t>(flights)));
    y = row(ui, y, "Units and objects", number(static_cast<int64_t>(units)));
    y = row(ui, y, "Target marks", number(static_cast<int64_t>(targets)));
    y += 10.0f;
    ui.line(x, y, panel_.x + panelWide_ - 16.0f);
    y += 12.0f;
    std::string words;
    if (document_.readOnly())
    {
        words = "This file is damaged at its end: it can be looked at, not changed.\n\n";
    }
    for (const FoundFault& found : checkMission(document_))
    {
        words += std::string(faultText(found.fault)) + "\n\n";
    }
    if (document_.hasTail())
    {
        words += "A longer recording lies behind the mission in its file. It is lost when a changed mission is "
                 "saved.\n\n";
    }
    words += facts_.touch
                 ? "Tap a thing on the map to select it, then drag it. One finger beside it moves the map, two "
                   "fingers zoom."
                 : "Click a thing on the map to select it, then drag it. The wheel zooms, the right button "
                   "moves the map.";
    ui.longText("about", {x, y, panelWide_ - 32.0f, ui.height() - y - 14.0f}, words, 16.0f, 24.0f, 0.9f);
}

void EditorPage::flightPanel(ui::Ui& ui, const Item& item)
{
    const Group group = groupOf(item);
    const float x = panel_.x + 20.0f;
    const bool player = std::any_of(group.record.pilots.begin(), group.record.pilots.begin() + 4,
                                    [](uint8_t skill) { return skill == 4; });
    ui.label(x, barHigh_ + 34.0f, flightName(item.id), 22.0f, Weight::Bold);
    ui.label(x, barHigh_ + 58.0f,
             aircraftName(group.record.type) + " \u00D7 " + std::to_string(group.record.countMinus1 + 1) + kDot +
                 std::string(data::missionSideName(group.record.side)) + (player ? std::string(kDot) + "you lead" : ""),
             15.0f, Weight::Regular, 0.85f, Align::Left, panelWide_ - 40.0f);
    const float high = facts_.touch ? 50.0f : 44.0f;
    constexpr std::array<std::string_view, 3> kTabs{"FLIGHT", "WEAPONS", "ROUTE"};
    size_t tab = static_cast<size_t>(tab_);
    if (ui.choice("tab", {panel_.x + 14.0f, barHigh_ + 72.0f, panelWide_ - 28.0f, high}, kTabs, tab, 14.0f))
    {
        tab_ = static_cast<Tab>(tab);
    }
    if (tab_ == Tab::Route)
    {
        routeTab(ui, item, group);
        return;
    }
    float y = barHigh_ + 72.0f + high + 14.0f;
    if (tab_ == Tab::Flight)
    {
        y = row(ui, y, "Aircraft", aircraftName(group.record.type));
        y = row(ui, y, "How many", std::to_string(group.record.countMinus1 + 1));
        y = row(ui, y, "Side", data::missionSideName(group.record.side));
        y = row(ui, y, "Task", group.record.task < kTasks.size() ? kTasks[group.record.task] : "Unknown");
        y = row(ui, y, "Comes at", clockText(int64_t{document_.head().clock} + group.record.startTime, true));
        y = row(ui, y, "By chance", (group.record.flags & 0x40) != 0 ? "yes" : "no");
        for (size_t i = 0; i <= group.record.countMinus1 && i < 4; ++i)
        {
            const uint8_t skill = group.record.pilots[i];
            y = row(ui, y, "Pilot " + std::to_string(i + 1), skill < kSkills.size() ? kSkills[skill] : "Unknown");
        }
        return;
    }
    const Box box{panel_.x + 14.0f, y, panelWide_ - 28.0f, 66.0f};
    ui.canvas().box(box, ui::kChosen.with(0.95f), 10.0f, ui::kLight.with(0.28f), 1.2f);
    ui.label(box.x + 16.0f, box.y + 28.0f, "As in the file", 17.0f, Weight::Strong);
    ui.label(box.x + 16.0f, box.y + 51.0f, "kept as they are", 14.0f, Weight::Regular, 0.8f);
    y += 80.0f;
    uint32_t fuel = 0;
    for (size_t i = 0; i < 4; ++i)
    {
        fuel |= static_cast<uint32_t>(group.record.pilots[4 + i]) << (8 * i);
    }
    row(ui, y, "Fuel", number(fuel) + " kg");
}

void EditorPage::routeTab(ui::Ui& ui, const Item& item, const Group& group)
{
    const float high = facts_.touch ? 50.0f : 44.0f;
    const float left = panel_.x + 14.0f;
    const float right = panel_.x + panelWide_ - 14.0f;
    float y = barHigh_ + 72.0f + high + 16.0f;
    const int32_t points = static_cast<int32_t>(group.route.size());
    const int32_t point = document_.selection().front().point;
    ButtonLook look;
    look.size = 22.0f;
    look.kind = point >= 0 ? ButtonKind::Plain : ButtonKind::Dim;
    if (ui.button("point-before", {left, y, 46.0f, 46.0f}, "\u2039", look))
    {
        document_.select({{item.id, point - 1}});
    }
    look.kind = point + 1 < points ? ButtonKind::Plain : ButtonKind::Dim;
    if (ui.button("point-after", {right - 46.0f, y, 46.0f, 46.0f}, "\u203A", look))
    {
        document_.select({{item.id, point + 1}});
    }
    const std::string name = point < 0    ? "Whole flight"
                             : point == 0 ? "Start"
                                          : "Point " + std::to_string(point) + " of " + std::to_string(points - 1);
    ui.label(panel_.x + panelWide_ / 2.0f, y + 30.0f, name, 19.0f, Weight::Strong, 1.0f, Align::Middle);
    y += 58.0f;
    double steps = static_cast<double>(document_.head().clock) + group.record.startTime;
    double metres = 0.0;
    double arrival = steps;
    const double begun = steps;
    for (size_t i = 0; i < group.route.size(); ++i)
    {
        if (i > 0)
        {
            metres += legMetres(group.route[i - 1], group.route[i]);
            steps += legSteps(group.route[i - 1], group.route[i]);
        }
        if (static_cast<int32_t>(i) == point)
        {
            arrival = steps;
        }
        steps += group.route[i].kind == 1 ? 960.0 : group.route[i].kind == 2 ? 3840.0 : 0.0;
    }
    if (point >= 0 && point < points)
    {
        const data::WaypointRecord& at = group.route[static_cast<size_t>(point)];
        y = row(ui, y, "Action",
                at.kind >= 0 && static_cast<size_t>(at.kind) < kActions.size() ? kActions[static_cast<size_t>(at.kind)]
                                                                               : "UNKNOWN");
        y = row(ui, y, "Height", number(std::lround(at.y / kUnits)) + " m");
        y = row(ui, y, "Speed", number(std::lround(at.speed * 1.8)) + " km/h");
        y = row(ui, y, "Arrival", clockText(static_cast<int64_t>(arrival), true));
        y += 10.0f;
        ui.line(panel_.x + 20.0f, y, right - 2.0f);
        y += 8.0f;
    }
    y = row(ui, y, "Whole route",
            kilometres(metres) + kDot + number(std::lround((steps - begun) / 16.0 / 60.0)) + " min");
}

void EditorPage::unitPanel(ui::Ui& ui, const Item& item)
{
    const float x = panel_.x + 20.0f;
    ui.label(x, barHigh_ + 34.0f, nameOf({item.id, -1}), 22.0f, Weight::Bold, 1.0f, Align::Left, panelWide_ - 40.0f);
    float y = barHigh_ + 76.0f;
    std::string_view about = "A place to attack or to defend";
    if (item.is(MissionRecordType::Unit))
    {
        const auto unit = item.as<data::UnitRecord>();
        const UnitSign sign = unit.type < facts_.units.size() ? facts_.units[unit.type].sign : UnitSign::Object;
        about = sign == UnitSign::AirDefence ? "Air defence"
                : sign == UnitSign::Ship     ? "Ship"
                : sign == UnitSign::Radar    ? "Radar"
                                             : "Object";
        y = row(ui, y, "Side", data::missionSideName(unit.side));
        y = row(ui, y, "Skill", unit.skill < 4 ? kSkills[unit.skill] : "Unknown");
        // The original's angle goes against the clock, 0x4000 a turn.
        const int32_t course = -unit.heading & 0x3FFF;
        y = row(ui, y, "Course", number(std::lround(course * 360.0 / 16384.0) % 360) + "\u00B0");
        if (unit.type < facts_.units.size() && facts_.units[unit.type].reach > 0.0)
        {
            y = row(ui, y, "Reach", kilometres(facts_.units[unit.type].reach));
        }
        y = row(ui, y, "By chance", (unit.flags & 0x40) != 0 ? "yes" : "no");
        if ((unit.flags & 0x80) != 0)
        {
            y = row(ui, y, "State", "destroyed");
        }
    }
    ui.label(x, barHigh_ + 58.0f, about, 15.0f, Weight::Regular, 0.85f);
    const MapPoint place = groundOf({item.id, -1});
    row(ui, y, "Ground", number(std::lround(place.up)) + " m");
}

// ---- over the page

void EditorPage::overPage(ui::Ui& ui, EditorAction& action)
{
    const auto close = [&] { over_ = Over::None; };
    const float high = facts_.touch ? 60.0f : 54.0f;
    if (over_ == Over::More)
    {
        const float wide = 330.0f;
        const Box box{std::min(856.0f, ui.width() - wide - 12.0f), barHigh_ + 6.0f, wide, 2.0f * high + 58.0f};
        ui.panel(box, 0.97f, 14.0f);
        ui.label(box.x + 18.0f, box.y + 28.0f, "The map from above", 15.0f, Weight::Regular, 0.85f);
        constexpr std::array<std::string_view, 2> kViews{"PERSPECTIVE", "FLAT"};
        size_t view = camera_.perspective() ? 0 : 1;
        if (ui.choice("map-view", {box.x + 12.0f, box.y + 40.0f, wide - 24.0f, high}, kViews, view, 14.0f))
        {
            camera_.setPerspective(view == 0, ground_);
            action.what = EditorAction::What::MapView;
        }
        ButtonLook look;
        look.size = 16.0f;
        if (ui.button("select-all", {box.x + 12.0f, box.y + high + 48.0f, wide - 24.0f, high - 4.0f}, "SELECT ALL",
                      look))
        {
            document_.selectAll();
            close();
        }
        const Input& input = ui.input();
        if (ui.back() || (input.kind == Input::Kind::Down && !box.contains(input.x, input.y) && !overNew_))
        {
            ui.take();
            close();
        }
        overNew_ = false;
        return;
    }
    if (over_ == Over::Which)
    {
        // Where the first of them is now: the window may have another size since the tap.
        if (!which_.empty())
        {
            placeOf(which_.front(), whichX_, whichY_);
        }
        const float wide = 270.0f;
        const float tall = 52.0f + static_cast<float>(which_.size()) * (high + 6.0f);
        const Box box{std::clamp(static_cast<float>(whichX_) + 40.0f, strip_.right() + 8.0f, panel_.x - wide - 8.0f),
                      std::clamp(static_cast<float>(whichY_) - tall / 2.0f, barHigh_ + 8.0f,
                                 std::max(ui.height() - tall - 8.0f, barHigh_ + 8.0f)),
                      wide, tall};
        circle(ui.canvas(), whichX_, whichY_, 34.0, ui::kLight.with(0.3f), ui::kLight, 2.0f);
        ui.panel(box, 0.96f, 14.0f);
        ui.label(box.x + 20.0f, box.y + 32.0f, "Which one?", 17.0f, Weight::Bold);
        ButtonLook look;
        look.size = 16.0f;
        look.align = Align::Left;
        for (size_t i = 0; i < which_.size() && over_ == Over::Which; ++i)
        {
            const std::string name = "which-" + std::to_string(i + 1);
            if (ui.button(name,
                          {box.x + 12.0f, box.y + 44.0f + static_cast<float>(i) * (high + 6.0f), wide - 24.0f, high},
                          nameOf(which_[i]), look))
            {
                document_.select({which_[i]});
                close();
            }
        }
        const Input& input = ui.input();
        if (ui.back() || (input.kind == Input::Kind::Down && !box.contains(input.x, input.y)))
        {
            ui.take();
            close();
        }
        return;
    }

    // A question or a message in the middle.
    ui.canvas().box(ui.window(), ui::kInk.with(0.45f));
    const float wide = 640.0f;
    const Box box{(ui.width() - wide) / 2.0f, (ui.height() - 330.0f) / 2.0f, wide, 330.0f};
    ui.panel(box, 1.0f, 18.0f);
    const auto head = [&](std::string_view title)
    { ui.label(box.x + 40.0f, box.y + 58.0f, title, 26.0f, Weight::Bold, 1.0f, Align::Left, wide - 80.0f); };
    const Box text{box.x + 40.0f, box.y + 78.0f, wide - 64.0f, 134.0f};
    const Box buttons{box.x + 40.0f, box.bottom() - 90.0f, wide - 80.0f, 60.0f};
    const auto button = [&](std::string_view name, size_t at, size_t of, std::string_view words, ButtonKind kind)
    {
        const float each = (buttons.w - 14.0f * static_cast<float>(of - 1)) / static_cast<float>(of);
        ButtonLook look;
        look.size = 18.0f;
        look.kind = kind;
        return ui.button(name, {buttons.x + static_cast<float>(at) * (each + 14.0f), buttons.y, each, buttons.h}, words,
                         look);
    };
    const bool first = overNew_;
    overNew_ = false;
    switch (over_)
    {
    case Over::Leave:
        if (first)
        {
            ui.focus("stay");
        }
        head("The mission is not saved");
        ui.longText("message", text, "What you changed is lost when you leave without saving it.", 17.0f, 26.0f);
        if (button("save-leave", 0, 3, "SAVE", ButtonKind::Go))
        {
            close();
            save(action, true);
        }
        else if (button("throw-away", 1, 3, "DO NOT SAVE", ButtonKind::Red))
        {
            close();
            action.what = EditorAction::What::Leave;
        }
        else if (button("stay", 2, 3, "STAY HERE", ButtonKind::On) || ui.back())
        {
            close();
        }
        break;
    case Over::Name:
    {
        if (first)
        {
            ui.focus("name");
        }
        head("Save the mission as");
        const std::string_view name{name_.data(), nameLength_};
        ui.field("name", {box.x + 40.0f, box.y + 92.0f, wide - 80.0f, 54.0f}, name_, nameLength_, "A name", 20.0f);
        const bool good = isMissionName({name_.data(), nameLength_});
        ui.label(box.x + 40.0f, box.y + 178.0f,
                 good || name.empty() ? "It goes among your own missions; the game's files are never changed."
                                      : "Plain letters, digits, spaces, - and _ only",
                 15.0f, Weight::Regular, 0.85f);
        const bool entered = ui.entered("name");
        if ((button("save-it", 0, 2, "SAVE", good ? ButtonKind::Go : ButtonKind::Dim) || entered) && good)
        {
            close();
            action.what = leaves_ ? EditorAction::What::SaveLeave : EditorAction::What::Save;
            action.name = std::string(name_.data(), nameLength_) + ".MIS";
        }
        else if (button("cancel", 1, 2, "CANCEL", ButtonKind::Plain) || ui.back())
        {
            close();
        }
        break;
    }
    case Over::Replace:
        if (first)
        {
            ui.focus("keep");
        }
        head("There is one of that name");
        ui.longText("message", text, replaceName_ + " is already among your missions. Is it to be replaced?", 17.0f,
                    26.0f);
        if (button("replace", 0, 2, "REPLACE", ButtonKind::Red))
        {
            close();
            action.what = leaves_ ? EditorAction::What::SaveLeave : EditorAction::What::Save;
            action.name = replaceName_;
            action.replace = true;
        }
        else if (button("keep", 1, 2, "KEEP IT", ButtonKind::On) || ui.back())
        {
            over_ = Over::Name; // another name
            overNew_ = true;
        }
        break;
    default:
        if (first)
        {
            ui.focus("ok");
        }
        head(messageTitle_);
        ui.longText("message", text, messageText_, 17.0f, 26.0f);
        if (button("ok", 0, 1, "OK", ButtonKind::On) || ui.back())
        {
            close();
        }
        break;
    }
}

// ---- the pointer on the map

void EditorPage::tap(double x, double y)
{
    findMarks();
    const double reach = facts_.touch ? 30.0 : 16.0;
    std::vector<Mark> near;
    for (const Mark& mark : marks_)
    {
        if (std::hypot(mark.x - x, mark.y - y) <= reach)
        {
            near.push_back(mark);
        }
    }
    const auto away = [&](const Mark& mark) { return std::hypot(mark.x - x, mark.y - y); };
    std::stable_sort(near.begin(), near.end(), [&](const Mark& a, const Mark& b) { return away(a) < away(b); });
    if (near.size() > kMostWhich)
    {
        near.resize(kMostWhich);
    }
    if (near.size() <= 1)
    {
        document_.select(near.empty() ? Selection{} : Selection{near.front().picked});
        return;
    }
    which_.clear();
    for (const Mark& mark : near)
    {
        which_.push_back(mark.picked);
    }
    whichX_ = x;
    whichY_ = y;
    over_ = Over::Which;
}

void EditorPage::beginGrab(double x, double y)
{
    if (gesture_ == Gesture::Drag && dragMoved_)
    {
        document_.undo(); // one finger had begun to move a thing: the second says the map was meant
    }
    gesture_ = Gesture::Grab;
    grabbed_ = camera_.toGround(x, y, ground_);
    grabScale_ = camera_.scale();
}

void EditorPage::grab(double x, double y, double times)
{
    if (gesture_ == Gesture::Grab && times > 0.0)
    {
        camera_.look(camera_.north(), camera_.east(), grabScale_ / times, ground_);
        camera_.put(grabbed_, x, y, ground_);
    }
}

void EditorPage::mapInput(ui::Ui& ui)
{
    using Kind = Input::Kind;
    const Input& input = ui.input();
    const double x = input.x;
    const double y = input.y;
    if (gesture_ == Gesture::None)
    {
        if (!ui.free() || !overMap(x, y))
        {
            return;
        }
        if (input.kind == Kind::Wheel)
        {
            camera_.zoom(std::pow(1.25, input.amount), x, y, ground_);
            ui.take();
        }
        else if (input.kind == Kind::Down)
        {
            downX_ = x;
            downY_ = y;
            grabbed_ = camera_.toGround(x, y, ground_);
            gesture_ = Gesture::PressMap;
            // Only what is selected can be dragged: the nearest of it under the pointer.
            findMarks();
            double nearest = facts_.touch ? 34.0 : 18.0;
            for (const Mark& mark : marks_)
            {
                const double away = std::hypot(mark.x - x, mark.y - y);
                const bool selected = document_.isSelected(mark.picked.id, mark.picked.point) ||
                                      (mark.picked.point < 0 && document_.isSelected(mark.picked.id, 0));
                if (selected && away <= nearest && !document_.readOnly())
                {
                    nearest = away;
                    gesture_ = Gesture::PressItem;
                    dragged_ = mark.picked;
                    dragX_ = mark.x - x;
                    dragY_ = mark.y - y;
                }
            }
        }
        return;
    }
    if (input.kind == Kind::Move)
    {
        const double slack = input.finger ? 10.0 : 4.0;
        const bool moved = std::hypot(x - downX_, y - downY_) > slack;
        if (gesture_ == Gesture::PressMap && moved)
        {
            gesture_ = Gesture::Pan;
        }
        else if (gesture_ == Gesture::PressItem && moved)
        {
            gesture_ = Gesture::Drag;
            dragMoved_ = false;
            ++drags_;
        }
        if (gesture_ == Gesture::Pan)
        {
            camera_.put(grabbed_, x, y, ground_);
        }
        else if (gesture_ == Gesture::Drag)
        {
            const MapPoint to = camera_.toGround(x + dragX_, y + dragY_, ground_);
            const Item* item = document_.find(dragged_.id);
            int32_t atX = 0;
            int32_t atZ = 0;
            if (item != nullptr && position(*item, dragged_.point, atX, atZ))
            {
                const auto dx = static_cast<int32_t>(std::lround(to.north * kUnits) - atX);
                const auto dz = static_cast<int32_t>(std::lround(to.east * kUnits) - atZ);
                dragMoved_ = ((dx != 0 || dz != 0) && moveSelected(document_, dx, dz, drags_)) || dragMoved_;
            }
        }
    }
    else if (input.kind == Kind::Up)
    {
        if (gesture_ == Gesture::PressMap || gesture_ == Gesture::PressItem)
        {
            tap(x, y);
        }
        gesture_ = Gesture::None;
    }
    else if (input.kind == Kind::Cancel)
    {
        if (gesture_ == Gesture::Drag && dragMoved_)
        {
            document_.undo();
        }
        gesture_ = Gesture::None;
    }
}

} // namespace reborn::editor
