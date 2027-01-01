#include "editor/EditorPage.h"

#include "data/GameText.h"
#include "data/MissionSummary.h"
#include "editor/Commands.h"
#include "editor/EditorParts.h"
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
constexpr Colour kOwn = ui::colour(0x62B0FF);
constexpr Colour kEnemy = ui::colour(0xFF7A66);
constexpr Colour kNobody = ui::colour(0xE4E8E2);
constexpr Colour kSelected = ui::colour(0xFFD166);
constexpr Colour kDark = ui::colour(0x10201C);
constexpr Colour kLines = ui::colour(0x21302D);

constexpr size_t kMostWhich = 8;
constexpr uint8_t kGroundAlertTask = 4; // editor.md "The tasks"

constexpr std::array<const char*, 14> kTasks{
    "None",          "Escort",     "Combat air patrol", "Intercept", "Ground alert", "Close support", "Fighter sweep",
    "Ground attack", "Anti-radar", "Point target",      "Anti-ship", "AWACS",        "Runway attack", "Reconnaissance"};
constexpr std::array<const char*, 13> kActions{
    "TURN",        "TAKE OFF",  "LAND",       "DROP BOMBS",  "MISSILE, GROUND", "MISSILE, SHIP", "ROCKETS",
    "LOOP BEGINS", "LOOP ENDS", "WINGMEN ON", "WINGMEN OFF", "HEIGHT LOCKED",   "HEIGHT FREE"};

// What is taken of a height and a speed written, in m and km/h; what the type can fly is held to after it.
constexpr int32_t kMostHeight = 30000;
constexpr int32_t kMostSpeed = 3000;

// 1/2 m/s and km/h, as the original's editor turns one into the other: 800 km/h is 444.
int32_t speedOf(int32_t kmh)
{
    return kmh * 5 / 9;
}

int32_t kmhOf(int32_t speed)
{
    const int32_t round = (speed * 9 / 5 + 5) / 10 * 10;

    return speedOf(round) == speed ? round : static_cast<int32_t>(std::lround(speed * 1.8));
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
        return "A flight has a single point and does not wait on the ground: it does not come. Add a point.";
    case MissionFault::GroundAlertRoute:
        return "A flight on ground alert has a route: it would not wait on the ground. Choose its task again, or "
               "another one.";
    case MissionFault::PlayerLater:
        return "Your flight comes after the mission begins: until then you only watch.";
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
constexpr std::array kBoxIcon{Stroke{-11, -5}, Stroke{-11, -10},  Stroke{-5, -10},   Stroke{kPenUp, 0}, Stroke{5, -10},
                              Stroke{11, -10}, Stroke{11, -5},    Stroke{kPenUp, 0}, Stroke{11, 5},     Stroke{11, 10},
                              Stroke{5, 10},   Stroke{kPenUp, 0}, Stroke{-5, 10},    Stroke{-11, 10},   Stroke{-11, 5}};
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

constexpr std::array<Kind, 8> kKinds{{{"select", "SELECT", kSelectIcon},
                                      {"box", "BOX", kBoxIcon},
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
    const AircraftFacts* of = facts_.rules.typeOf(type);

    return of != nullptr ? std::string(of->nameText()) : "Aircraft " + std::to_string(type);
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
        return facts_.units.nameOf(item->as<data::UnitRecord>());
    }

    return item->is(MissionRecordType::TargetMark) ? "Target" : "";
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

void EditorPage::opened(std::string_view file, bool own, bool recordingBehind)
{
    file_ = file;
    own_ = own;
    recordingBehind_ = recordingBehind;
    shown_ = false;
    over_ = Over::None;
    gesture_ = Gesture::None;
    tab_ = Tab::Route;
    mode_ = Mode::Select;
    sheet_ = Sheet::None;
    unitSide_ = 0;
    kindsOf_ = 0;
    made_.clear();
    stepsOf_ = {};
}

void EditorPage::savedAs(std::string_view file)
{
    file_ = file;
    own_ = true;
    recordingBehind_ = false;
}

void EditorPage::tell(std::string_view title, std::string_view text)
{
    messageTitle_ = title;
    messageText_ = text;
    over_ = Over::Message;
    overNew_ = true;
}

void EditorPage::askReplace(std::string_view name, EditorAction::What saves)
{
    replaceName_ = name;
    saves_ = saves;
    over_ = Over::Replace;
    overNew_ = true;
}

void EditorPage::save(EditorAction& action, EditorAction::What how)
{
    saves_ = how;

    if (!own_)
    {
        askName(""); // its first save: a name of its own, never the game's file
    }
    else if (recordingBehind() && document_.changed())
    {
        over_ = Over::Recording;
        overNew_ = true;
    }
    else
    {
        saveInto(action);
    }
}

void EditorPage::saveInto(EditorAction& action)
{
    action.what = saves_;
    action.name = file_;
    action.replace = true;
}

void EditorPage::askName(std::string_view more)
{
    constexpr size_t kLongest = 32;
    std::string name = file_.substr(0, file_.rfind('.'));

    name.erase(0, name.find_last_of("/\\") + 1); // the folder's name is not the mission's
    std::erase_if(name, [](char c) { return !isMissionName(std::string_view(&c, 1)) && c != ' '; });
    name = name.empty() ? "MISSION" : name.substr(0, kLongest - more.size());
    name += more;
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
            // Farther with each that lies there already: two things in one place look as one.
            const auto step = static_cast<int32_t>(std::lround(camera_.scale() * 40.0 * kUnits));
            constexpr int32_t kMostSteps = 64;
            int32_t beside = step;

            while (beside < kMostSteps * step && wouldCover(document_, clipboard_, beside, -beside, step / 4))
            {
                beside += step;
            }

            ++joins_;
            paste(document_, clipboard_, beside, -beside, joins_);
            settle(flightsInHand(), CommandKind::Paste, joins_);
        }

        break;

    case EditorKey::Save:
        if (!document_.readOnly() && (document_.changed() || !own_))
        {
            save(action, EditorAction::What::Save);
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
    const Selection picked = document_.selection();
    const std::vector<ItemId> flights = flightsInHand();

    ++joins_;

    if (deleteSelected(document_, joins_))
    {
        settle(flights, CommandKind::Delete, joins_);

        if (picked.size() == 1 && picked.front().point >= 0)
        {
            // The flight stays in hand, at the point before.
            document_.select({{picked.front().id, std::max(picked.front().point - 1, 0)}});
        }
    }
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

    return over_ == Over::None && map_.contains(px, py) && !strip_.contains(px, py) && !zoom_.contains(px, py) &&
           !banner_.contains(px, py);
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

    if (mode_ == Mode::AddPoints && flightInHand() == nullptr)
    {
        mode_ = Mode::Select; // taken back, or let go
    }

    drawMap(ui);
    ui.enable(over_ == Over::None);
    banner(ui);
    statusLine(ui);
    strip(ui);
    zoomBar(ui);
    asked_ = 0;
    panel(ui);

    if (asked_ != 0)
    {
        action.what = EditorAction::What::Show;
        action.kind = asked_;
    }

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
            if (gesture_ == Gesture::PressBox || gesture_ == Gesture::Box)
            {
                dropBox();
            }
            else if (mode_ != Mode::Select)
            {
                setMode(Mode::Select);
            }
            else if (sheet_ != Sheet::None)
            {
                sheet_ = Sheet::None;
            }
            else if (!document_.selection().empty())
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
    case UnitSign::Parked:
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

    for (const AirfieldFacts& field : facts_.rules.airfields)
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
        const double reach = facts_.units.reachOf(unit) / camera_.scale();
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

    if (mode_ == Mode::AddPoints && overMap(pointerX_, pointerY_))
    {
        const Item& flight = *flightInHand();
        double x = 0.0;
        double y = 0.0;

        if (placeOf({flight.id, static_cast<int32_t>(pointBefore(groupOf(flight)))}, x, y))
        {
            const double dx = pointerX_ - x;
            const double dy = pointerY_ - y;
            const double length = std::hypot(dx, dy);
            constexpr double kDash = 8.0;

            for (double at = 0.0; at < length && at < 400.0 * kDash; at += 2.0 * kDash)
            {
                const double to = std::min(at + kDash, length);

                canvas.line(static_cast<float>(x + dx * at / length), static_cast<float>(y + dy * at / length),
                            static_cast<float>(x + dx * to / length), static_cast<float>(y + dy * to / length), 2.0f,
                            kSelected.with(0.9f));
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

            if ((selected && (document_.isSelected(item.id) || document_.isSelected(item.id, 0))) ||
                (gesture_ == Gesture::Box && inBox(x, y)))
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
                const UnitSign sign = facts_.units.signOf(unit);
                const double turn = courseOf(unit.heading) * 3.14159265358979 / 180.0;

                if (selected)
                {
                    // Where it is turned to.
                    const double c = -std::cos(turn);
                    const double s = std::sin(turn);

                    canvas.line(static_cast<float>(x + 26.0 * size * s), static_cast<float>(y + 26.0 * size * c),
                                static_cast<float>(x + 42.0 * size * s), static_cast<float>(y + 42.0 * size * c), 3.0f,
                                kSelected);
                }

                if (sign == UnitSign::Parked)
                {
                    drawAircraft(canvas, x, y, turn, size * 0.7, colourOf(unit.side));
                }
                else
                {
                    drawSign(canvas, x, y, sign, colourOf(unit.side));
                }
            }
            else
            {
                const bool defend = item.as<data::TargetMarkRecord>().mode == 1;
                const Colour colour = defend ? kOwn : kSelected;

                circle(canvas, x, y, 9.0, {0, 0, 0, 0}, colour, 2.0f);

                const float px = static_cast<float>(x);
                const float py = static_cast<float>(y);

                canvas.line(px - 13.0f, py, px + 13.0f, py, 2.0f, colour);
                canvas.line(px, py - 13.0f, px, py + 13.0f, 2.0f, colour);
            }
        }
    }

    if (gesture_ == Gesture::Box)
    {
        const Box box{static_cast<float>(std::min(downX_, boxX_)), static_cast<float>(std::min(downY_, boxY_)),
                      static_cast<float>(std::abs(boxX_ - downX_)), static_cast<float>(std::abs(boxY_ - downY_))};

        canvas.box(box, kSelected.with(0.1f), 0.0f, kSelected, 1.5f);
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
        constexpr std::array<Mode, 8> kModes{Mode::Select,  Mode::Box,     Mode::NewFlight, Mode::NewUnit,
                                             Mode::NewUnit, Mode::NewUnit, Mode::NewUnit,   Mode::NewMark};
        constexpr size_t kFirstUnit = 3;
        const Mode mode = kModes[i];
        const auto sign = static_cast<UnitSign>(mode == Mode::NewUnit ? i - kFirstUnit : 0);
        const bool on = mode == Mode::NewUnit ? mode_ == mode && newSign_ == sign
                        : i == 0              ? mode_ == Mode::Select || mode_ == Mode::AddPoints
                                              : mode_ == mode;
        const bool usable = mode == Mode::Select || mode == Mode::Box ? true
                            : mode == Mode::NewFlight                 ? canAdd()
                            : mode == Mode::NewUnit                   ? canPlace()
                                                                      : !document_.readOnly();
        ButtonLook look;

        look.kind = on ? ButtonKind::On : usable ? ButtonKind::Bare : ButtonKind::Dim;

        if (ui.button(kKinds[i].name, box, "", look))
        {
            newSign_ = mode == Mode::NewUnit ? sign : newSign_;
            setMode(mode);
        }

        const Colour colour = ui::kLight.with(usable ? 1.0f : 0.4f);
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

        ui.label(x, box.bottom() - 7.0f, kKinds[i].text, 11.0f, Weight::Regular, usable ? 0.95f : 0.45f, Align::Middle);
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

    if (button("undo", x, 46.0f, "\u21B6", 22.0f, document_.canUndo()))
    {
        document_.undo();
    }

    x += 50.0f;

    if (button("redo", x, 46.0f, "\u21B7", 22.0f, document_.canRedo()))
    {
        document_.redo();
    }

    x += 50.0f;

    if (button("copy", x, 60.0f, "COPY", 14.0f, !document_.selection().empty()))
    {
        key(EditorKey::Copy);
    }

    x += 66.0f;

    if (button("paste", x, 64.0f, "PASTE", 14.0f, !clipboard_.empty() && !document_.readOnly()))
    {
        key(EditorKey::Paste);
    }

    x += 78.0f;

    const auto kindOf = [](bool on) { return on ? ButtonKind::On : ButtonKind::Plain; };

    if (button("time", x, 66.0f, clockText(document_.head().clock, false), 14.0f, true,
               kindOf(sheet_ == Sheet::Rules || sheet_ == Sheet::Failures)))
    {
        openSheet(sheet_ == Sheet::Failures ? Sheet::Failures : Sheet::Rules);
    }

    x += 72.0f;

    if (button("weather", x, 86.0f, "WEATHER", 14.0f, true, kindOf(sheet_ == Sheet::Weather)))
    {
        openSheet(Sheet::Weather);
    }

    x += 92.0f;

    if (button("briefing", x, 90.0f, "BRIEFING", 14.0f, true))
    {
        openBriefing();
    }

    x += 96.0f;

    if (button("more", x, 62.0f, "MORE", 14.0f, true))
    {
        over_ = Over::More;
        overNew_ = true;
    }

    if (button("share", ui.width() - 302.0f, 70.0f, "SHARE", 14.0f, !document_.readOnly()))
    {
        // What is given on is the file, so the work goes into it first.
        if (!own_)
        {
            save(action, EditorAction::What::SaveShare);
        }
        else if (document_.changed())
        {
            over_ = Over::Share;
            overNew_ = true;
        }
        else
        {
            action.what = EditorAction::What::Share;
        }
    }

    if (button("save", ui.width() - 226.0f, 84.0f, "SAVE", 16.0f,
               !document_.readOnly() && (document_.changed() || !own_)))
    {
        save(action, EditorAction::What::Save);
    }

    if (button("fly", ui.width() - 132.0f, 122.0f, "FLY  \u203A", 20.0f, true, ButtonKind::Go))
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

        if (why.empty() && playerLater() != 0)
        {
            over_ = Over::Later;
            overNew_ = true;
        }
        else if (why.empty())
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

    if (mode_ == Mode::NewUnit || mode_ == Mode::NewMark)
    {
        placingPanel(ui);
        return;
    }

    kindsOf_ = document_.selection().empty() ? 0 : kindsOf_;

    const Selection& picked = document_.selection();

    if (!picked.empty())
    {
        sheet_ = Sheet::None;
    }

    if (sheet_ != Sheet::None)
    {
        sheetPanel(ui);
        return;
    }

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
    ButtonLook look;

    look.size = 14.0f;
    look.kind = document_.readOnly() ? ButtonKind::Dim : ButtonKind::Plain;

    const float high = facts_.touch ? 50.0f : 44.0f;
    const bool flight = one && item != nullptr && item->is(MissionRecordType::FlightGroup);
    const bool point = one && picked.front().point >= 0 && tab_ == Tab::Route;
    Box bottom{panel_.x + 14.0f, ui.height() - high - 14.0f, panelWide_ - 28.0f, high};

    if (flight && tab_ == Tab::Route)
    {
        bottom.w = (bottom.w - 6.0f) / 2.0f;

        if (ui.button("add-points", bottom, mode_ == Mode::AddPoints ? "DONE" : "ADD POINTS", look))
        {
            setMode(mode_ == Mode::AddPoints ? Mode::Select : Mode::AddPoints);
        }

        bottom.x += bottom.w + 6.0f;
    }

    if (ui.button("delete", bottom, point ? "DELETE POINT" : flight ? "DELETE FLIGHT" : "DELETE", look))
    {
        if (flight && !point)
        {
            document_.select({{first, -1}}); // the whole of it, whichever point was in hand
        }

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
             std::string(data::missionSideName(document_.head().playerSide, document_.head().playerSide)) + kDot +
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

    if (recordingBehind())
    {
        words += "A longer recording lies behind the mission in its file. It is lost when a changed mission is "
                 "saved.\n\n";
    }

    words += facts_.touch
                 ? "Tap a thing on the map to select it, then drag it. BOX selects several. One finger beside them "
                   "moves the map, two fingers zoom."
                 : "Click a thing on the map to select it, then drag it. With Shift a click adds another, a drag all "
                   "in a box. The wheel zooms, the right button moves the map.";

    float bottom = ui.height() - 14.0f;

    if (canAdd() && !somebodyPlays())
    {
        const float high = facts_.touch ? 60.0f : 54.0f;

        bottom -= high + 12.0f;

        ButtonLook look;

        look.kind = ButtonKind::Go;

        if (ui.button("add-flight", {panel_.x + 14.0f, bottom + 12.0f, panelWide_ - 28.0f, high}, "ADD YOUR FLIGHT",
                      look))
        {
            setMode(Mode::NewFlight);
        }
    }

    ui.longText("about", {x, y, panelWide_ - 32.0f, bottom - y}, words, 16.0f, 24.0f, 0.9f);
}

void EditorPage::flightPanel(ui::Ui& ui, const Item& item)
{
    const Group group = groupOf(item);
    const float x = panel_.x + 20.0f;
    const bool player = std::any_of(group.record.pilots.begin(), group.record.pilots.begin() + 4,
                                    [](uint8_t skill) { return skill == 4; });

    heading(ui, flightName(item.id), facts_.rules.kindOf(group.record.type));
    ui.label(x, barHigh_ + 58.0f,
             aircraftName(group.record.type) + " \u00D7 " + std::to_string(group.record.countMinus1 + 1) + kDot +
                 std::string(data::missionSideName(group.record.side, document_.head().playerSide)) +
                 (player ? std::string(kDot) + "you lead" : ""),
             15.0f, Weight::Regular, 0.85f, Align::Left, panelWide_ - 34.0f - kInfoWide - 8.0f);

    const float high = facts_.touch ? 50.0f : 44.0f;
    constexpr std::array<std::string_view, 3> kTabs{"FLIGHT", "WEAPONS", "ROUTE"};
    size_t tab = static_cast<size_t>(tab_);

    if (ui.choice("tab", {panel_.x + 14.0f, barHigh_ + 72.0f, panelWide_ - 28.0f, high}, kTabs, tab, 14.0f))
    {
        tab_ = static_cast<Tab>(tab);
    }

    const float y = barHigh_ + 72.0f + high + 14.0f;

    loadsOf_ = tab_ == Tab::Weapons ? loadsOf_ : 0;

    // Of a damaged file it can only be looked at.
    ui.enable(over_ == Over::None && !document_.readOnly());

    if (tab_ == Tab::Route)
    {
        routeTab(ui, item, group, y);
    }
    else if (tab_ == Tab::Flight)
    {
        flightTab(ui, item, group, y);
    }
    else
    {
        weaponsTab(ui, item, group, y);
    }

    ui.enable(over_ == Over::None);
}

void EditorPage::heading(ui::Ui& ui, std::string_view name, uint16_t kind)
{
    ui.label(panel_.x + 20.0f, barHigh_ + 34.0f, name, 22.0f, Weight::Bold, 1.0f, Align::Left,
             panelWide_ - 34.0f - kInfoWide - 8.0f);

    ButtonLook look;

    look.size = 14.0f;

    if (kind != 0 && ui.button("info", {panel_.x + panelWide_ - 14.0f - kInfoWide, barHigh_ + 14.0f, kInfoWide, 44.0f},
                               "INFO", look))
    {
        asked_ = kind;
    }
}

Box EditorPage::control(ui::Ui& ui, float y, float high, std::string_view name, float words)
{
    ui.label(panel_.x + 20.0f, y + high / 2.0f + 3.0f, name, 16.0f, Weight::Regular, 0.9f, Align::Left, words);
    return {panel_.x + 20.0f + words, y, panelWide_ - 34.0f - words, high - 6.0f};
}

void EditorPage::pickRow(ui::Ui& ui, float y, float high, std::string_view label, std::string_view name,
                         std::string_view value, Pick pick, size_t pilot, float words)
{
    const Box box = control(ui, y, high, label, words);
    ButtonLook look;

    look.size = 16.0f;
    look.align = Align::Left;

    if (ui.button(name, box, value, look))
    {
        over_ = Over::Pick;
        overNew_ = true;
        pick_ = pick;
        pickPilot_ = pilot;
        pickY_ = y;

        if (pick != Pick::NewSide)
        {
            setMode(Mode::Select);
        }
    }

    const float x = box.right() - 18.0f;
    const float middle = box.y + box.h / 2.0f;

    ui.canvas().triangle(x - 5.0f, middle - 3.0f, x + 5.0f, middle - 3.0f, x, middle + 4.0f, ui::kLight.with(0.8f));
}

std::vector<EditorPage::Option> EditorPage::options() const
{
    std::vector<Option> all;

    if (pick_ >= Pick::NewSide)
    {
        sheetOptions(all);
        return all;
    }

    const Item* item = flightInHand();

    if (item == nullptr)
    {
        return all;
    }

    const Group group = groupOf(*item);
    const FlightRules& rules = facts_.rules;
    const auto add = [&](std::string_view text, int32_t value, int32_t now)
    { all.push_back({std::string(text), value, value == now}); };

    switch (pick_)
    {
    case Pick::Aircraft:
        for (size_t i = 0; i < rules.aircraft.size(); ++i)
        {
            add(rules.aircraft[i].nameText(), static_cast<int32_t>(i), group.record.type);
        }

        break;

    case Pick::Side:
        for (uint8_t side = 1; side <= data::Mission::kMaxSide; ++side)
        {
            add(data::missionSideName(side, document_.head().playerSide), side, group.record.side);
        }

        break;

    case Pick::Task:
        for (size_t i = 0; i < kTasks.size(); ++i)
        {
            if (rules.canTask(group.record.type, static_cast<uint8_t>(i)) || i == group.record.task)
            {
                add(kTasks[i], static_cast<int32_t>(i), group.record.task);
            }
        }

        break;

    case Pick::Pilot:
        for (size_t i = 0; i < kSkills.size(); ++i)
        {
            // The player, here or on another computer, flies the first aircraft of a Su-27's flight.
            if (i < kPilotYou || (pickPilot_ == 0 && rules.isPlayers(group.record.type)))
            {
                add(kSkills[i], static_cast<int32_t>(i), group.record.pilots[pickPilot_]);
            }
        }

        break;

    case Pick::Action:
    {
        const int32_t point = document_.selection().front().point;

        if (point < 0 || static_cast<size_t>(point) >= group.route.size())
        {
            break;
        }

        const int16_t now = group.route[static_cast<size_t>(point)].kind;
        const bool last = static_cast<size_t>(point) + 1 == group.route.size();

        for (size_t i = 0; i < kActions.size(); ++i)
        {
            const auto kind = static_cast<int16_t>(i);

            if (point == 0 ? kind <= kPointTakeOff : kind != kPointTakeOff && (kind != kPointLand || last))
            {
                add(point == 0 && kind == kPointTurn ? "IN THE AIR" : kActions[i], kind, now);
            }
        }

        break;
    }

    default:
        break;
    }

    return all;
}

void EditorPage::choose(int32_t value)
{
    if (pick_ >= Pick::NewSide)
    {
        sheetChoose(value);
        return;
    }

    const Item* item = flightInHand();

    if (item == nullptr)
    {
        return;
    }

    const ItemId id = item->id;
    Group group = groupOf(*item);
    const FlightRules& rules = facts_.rules;
    const auto byte = static_cast<uint8_t>(value);

    switch (pick_)
    {
    case Pick::Aircraft:
        if (byte != group.record.type)
        {
            rules.changeType(group, byte);
            setAircraft(document_, id, group);
            newType_ = byte;
        }

        break;

    case Pick::Side:
        group.record.side = byte;
        setGroup(document_, id, group.record);
        newSide_ = byte == document_.head().playerSide ? 0 : byte;
        break;

    case Pick::Task:
    {
        const data::EditorLoad* before = rules.usualLoad(group.record.type, group.record.task);
        const data::EditorLoad* after = rules.usualLoad(group.record.type, byte);
        const bool follows = std::find(made_.begin(), made_.end(), id) != made_.end() && before != nullptr &&
                             after != nullptr && valuesOf(*before) == group.load;

        group.record.task = byte;

        // On ground alert a flight waits at its first point and has no other, as the original's editor keeps it.
        const bool waits = byte == kGroundAlertTask && group.route.size() > 1;

        if (waits)
        {
            group.route.resize(1);
            group.start = 0;
        }

        if (follows || waits)
        {
            group.load = follows ? valuesOf(*after) : group.load;
            setAircraft(document_, id, group);
        }
        else
        {
            setGroup(document_, id, group.record);
        }

        break;
    }

    case Pick::Pilot:
        if (byte == kPilotYou)
        {
            setPlayer(document_, id);
        }
        else
        {
            group.record.pilots[pickPilot_] = byte;
            setGroup(document_, id, group.record);
        }

        break;

    case Pick::Action:
    {
        const int32_t point = document_.selection().front().point;

        if (point >= 0 && static_cast<size_t>(point) < group.route.size())
        {
            group.route[static_cast<size_t>(point)].kind = static_cast<int16_t>(value);
            rules.settle(group.record.type, group.route);
            setRoute(document_, id, group.route);
        }

        break;
    }

    default:
        break;
    }
}

uint32_t EditorPage::steps(ItemId id, int32_t point, int32_t what)
{
    const std::array<int64_t, 3> of{id, point, what};

    if (stepsOf_ != of)
    {
        stepsOf_ = of;
        stepsJoin_ = ++joins_;
    }

    return stepsJoin_;
}

uint32_t EditorPage::steps(const ui::Ui::NumberResult& put, ItemId id, int32_t point, int32_t what)
{
    if (!put.typed)
    {
        return steps(id, point, what);
    }

    stepsOf_ = {}; // the presses after it are another step

    return ++joins_;
}

void EditorPage::flightTab(ui::Ui& ui, const Item& item, const Group& group, float y)
{
    const size_t pilots = std::min<size_t>(group.record.countMinus1 + size_t{1}, MissionDocument::kMaxGroupAircraft);
    const float bottom = ui.height() - (facts_.touch ? 50.0f : 44.0f) - 22.0f;
    const float high = std::min(facts_.touch ? 56.0f : 48.0f,
                                (bottom - y) / static_cast<float>(6 + MissionDocument::kMaxGroupAircraft));

    pickRow(ui, y, high, "Aircraft", "type", aircraftName(group.record.type), Pick::Aircraft);
    y += high;
    pickRow(ui, y, high, "Side", "side", data::missionSideName(group.record.side, document_.head().playerSide),
            Pick::Side);
    y += high;
    pickRow(ui, y, high, "Task", "task", group.record.task < kTasks.size() ? kTasks[group.record.task] : "Unknown",
            Pick::Task);
    y += high;

    data::FlightGroupRecord record = group.record;

    if (const int32_t by = ui.stepper("count", control(ui, y, high, "How many"), std::to_string(pilots)); by != 0)
    {
        const int32_t count = std::clamp<int32_t>(record.countMinus1 + by, 0, MissionDocument::kMaxGroupAircraft - 1);

        record.countMinus1 = static_cast<uint8_t>(count);
        setGroup(document_, item.id, record, steps(item.id, -1, 0));
    }

    y += high;

    // The mission waits for nobody: the player's own time is the mission's.
    const bool yours = record.pilots[0] == kPilotYou;
    const int64_t begins = document_.head().clock;
    const auto comes = ui.clock("comes", control(ui, y, high, yours ? "Starts at" : "Comes at"),
                                secondsOfDay(begins + record.startTime), true, 60, 16.0f);

    if (yours && (comes.by != 0 || comes.typed >= 0))
    {
        beginWithFlight(document_, item.id, clockPut(begins + record.startTime, comes.by, comes.typed),
                        steps(item.id, -1, 1));
    }
    else if (comes.by != 0 || comes.typed >= 0)
    {
        record.startTime = comes.typed >= 0 ? waitUntil(begins, comes.typed)
                                            : static_cast<int32_t>(std::clamp<int64_t>(
                                                  int64_t{record.startTime} + int64_t{16} * comes.by, 0, kDaySteps));
        setGroup(document_, item.id, record, steps(item.id, -1, 1));
    }

    y += high;

    constexpr uint8_t kByChance = 0x40;
    bool chance = (record.flags & kByChance) != 0;

    if (!yours || chance) // the player's own is not to be left to chance
    {
        if (ui.toggle("chance", control(ui, y, high, "By chance"), chance))
        {
            record.flags = static_cast<uint8_t>(chance ? record.flags | kByChance : record.flags & ~kByChance);
            setGroup(document_, item.id, record);
        }

        y += high;
    }

    for (size_t i = 0; i < pilots; ++i)
    {
        const std::string number = std::to_string(i + 1);
        const uint8_t skill = group.record.pilots[i];

        pickRow(ui, y, high, "Pilot " + number, "pilot-" + number, skill < kSkills.size() ? kSkills[skill] : "Unknown",
                Pick::Pilot, i);
        y += high;
    }
}

void EditorPage::weaponsTab(ui::Ui& ui, const Item& item, const Group& group, float y)
{
    const FlightRules& rules = facts_.rules;
    const AircraftFacts* type = rules.typeOf(group.record.type);
    const float left = panel_.x + 14.0f;
    const float wide = panelWide_ - 28.0f;
    const float bottom = ui.height() - (facts_.touch ? 50.0f : 44.0f) - 22.0f;
    const float under = bottom - 142.0f;

    // The loads of the task; what the flight has first when it is none of them.
    std::vector<const data::EditorLoad*> loads;
    const data::EditorLoad* now = rules.loadOf(group.record.type, group.record.task, group.load);
    const uint32_t task = group.record.task < 16 ? 1U << group.record.task : 0;

    if (now == nullptr || (now->tasks & task) == 0)
    {
        loads.push_back(nullptr);
    }

    if (type != nullptr)
    {
        for (const data::EditorLoad& load : type->loads)
        {
            if ((load.tasks & task) != 0)
            {
                loads.push_back(&load);
            }
        }
    }

    const auto place = std::find(loads.begin(), loads.end(), now);
    const auto current = static_cast<size_t>((place != loads.end() ? place : loads.begin()) - loads.begin());
    size_t chosen = current;
    size_t from = 0;
    size_t to = 0;
    constexpr float kRow = 64.0f;

    if (loadsOf_ != item.id)
    {
        loadsOf_ = item.id;
        ui.show("loads", current);
    }

    ui.beginList("loads", {left, y, wide, under - y}, kRow, loads.size(), chosen, from, to);

    for (size_t i = from; i < to; ++i)
    {
        const Box row = ui.row(i);
        const data::EditorLoad* load = loads[i];
        const bool on = i == chosen;

        ui.canvas().box({row.x, row.y + 2.0f, row.w - 4.0f, row.h - 4.0f},
                        on ? ui::kChosen.with(0.95f) : ui::kWell.with(0.6f), 10.0f, ui::kLight.with(on ? 0.6f : 0.22f),
                        1.2f);

        const std::span<const uint32_t> values =
            load != nullptr ? std::span<const uint32_t>(load->values) : std::span<const uint32_t>(group.load);
        const std::string kg = number(rules.loadKg(values)) + " kg";
        const float room = row.w - 44.0f - ui::textWidth(kg, 15.0f);

        ui.label(row.x + 14.0f, row.y + 27.0f,
                 load != nullptr  ? load->nameText()
                 : now != nullptr ? now->nameText()
                                  : "As in the file",
                 17.0f, Weight::Strong, 1.0f, Align::Left, room);
        ui.label(row.x + 14.0f, row.y + 49.0f,
                 load != nullptr ? rules.loadWords(values) : "kept, not one of this task's", 14.0f, Weight::Regular,
                 0.8f, Align::Left, row.w - 28.0f);
        ui.label(row.right() - 14.0f, row.y + 27.0f, kg, 15.0f, Weight::Regular, 0.9f, Align::Right);
    }

    ui.endList();

    if (chosen != current && chosen < loads.size() && loads[chosen] != nullptr)
    {
        setWeapons(document_, item.id, valuesOf(*loads[chosen]));
    }

    y = under + 14.0f;

    const uint32_t fuel = fuelOf(group.record);
    const uint32_t full = type != nullptr ? type->fuelKg : 0;

    ui.label(left + 6.0f, y + 14.0f, "Fuel", 17.0f, Weight::Regular, 0.9f);
    ui.label(left + wide - 6.0f, y + 14.0f,
             number(fuel) + " kg" +
                 (full != 0 ? kDot + number(std::lround(100.0 * fuel / static_cast<double>(full))) + " %" : ""),
             16.0f, Weight::Strong, 1.0f, Align::Right);

    if (full != 0)
    {
        constexpr float kSteps = static_cast<float>(kMostFuel - kLeastFuel);
        const float tenths = std::clamp(10.0f * static_cast<float>(fuel) / static_cast<float>(full),
                                        static_cast<float>(kLeastFuel), static_cast<float>(kMostFuel));
        float value = (tenths - static_cast<float>(kLeastFuel)) / kSteps;

        if (ui.slider("fuel", {left + 6.0f, y + 24.0f, wide - 12.0f, 40.0f}, value, 1.0f / kSteps))
        {
            data::FlightGroupRecord record = group.record;

            setFuel(record, full / 10 * static_cast<uint32_t>(std::lround(value * kSteps) + kLeastFuel));
            setGroup(document_, item.id, record, steps(item.id, -1, 2));
        }

        y += 82.0f;

        const uint32_t kg = type->emptyKg + fuel + rules.loadKg(group.load);
        std::array<char, 24> tonnes{};

        std::snprintf(tonnes.data(), tonnes.size(), "%.1f t", kg / 1000.0);
        ui.label(left + 6.0f, y + 14.0f, "Take-off weight", 17.0f, Weight::Regular, 0.9f);
        ui.label(left + wide - 6.0f, y + 14.0f, tonnes.data(), 16.0f, Weight::Strong, 1.0f, Align::Right);
    }
}

void EditorPage::routeTab(ui::Ui& ui, const Item& item, const Group& group, float y)
{
    const FlightRules& rules = facts_.rules;
    const AircraftFacts* type = rules.typeOf(group.record.type);
    const float right = panel_.x + panelWide_ - 14.0f;
    const int32_t points = static_cast<int32_t>(group.route.size());
    const int32_t point = document_.selection().front().point;
    ButtonLook look;

    look.size = 22.0f;
    look.kind = point >= 0 ? ButtonKind::Plain : ButtonKind::Dim;

    if (ui.button("point-before", {panel_.x + 14.0f, y, 46.0f, 46.0f}, "\u2039", look))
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

    // When the flight is at each point and when it leaves it.
    std::vector<double> arrivals;
    double steps16 = static_cast<double>(document_.head().clock) + group.record.startTime;
    const double begun = steps16;
    double leaves = steps16; // the point before the one shown
    double metres = 0.0;

    for (size_t i = 0; i < group.route.size(); ++i)
    {
        if (static_cast<int32_t>(i) == point)
        {
            leaves = steps16;
        }

        if (i > 0)
        {
            metres += legMetres(group.route[i - 1], group.route[i]);
            steps16 += legSteps(group.route[i - 1], group.route[i]);
        }

        arrivals.push_back(steps16);
        steps16 += group.route[i].kind == kPointTakeOff ? 960.0 : group.route[i].kind == kPointLand ? 3840.0 : 0.0;
    }

    const float high = facts_.touch ? 56.0f : 50.0f;

    if (point >= 0 && point < points)
    {
        const auto at = static_cast<size_t>(point);
        data::WaypointRecord now = group.route[at];
        const bool known = now.kind >= 0 && static_cast<size_t>(now.kind) < kActions.size();

        pickRow(ui, y, high, "Action", "action",
                point == 0 && now.kind == kPointTurn ? "IN THE AIR"
                : known                              ? kActions[static_cast<size_t>(now.kind)]
                                                     : "UNKNOWN",
                Pick::Action);
        y += high;

        if (now.kind == kPointTakeOff || now.kind == kPointLand)
        {
            row(ui, y, "Height", "on the airfield");
            y += high;
        }
        else
        {
            const auto up = static_cast<int32_t>(std::lround(now.y / kUnits));

            if (const auto put = ui.number("height", control(ui, y, high, "Height"), number(up) + " m", 0, kMostHeight);
                put.any())
            {
                // The step grows with the height; a height between two steps goes to the nearer one that way.
                const int32_t below = up + (put.by < 0 ? -1 : 0);
                const int32_t step = below < 200 ? 10 : below < 2000 ? 50 : below < 6000 ? 100 : 500;

                now.y = std::max(turned(up, put, step, 1000), 0) * 32;
                rules.holdPoint(group.record.type, now);
                setPoint(document_, item.id, at, now, steps(put, item.id, point, 3));
            }

            y += high;

            const int32_t kmh = kmhOf(now.speed);

            if (const auto put =
                    ui.number("speed", control(ui, y, high, "Speed"), number(kmh) + " km/h", 0, kMostSpeed);
                put.any())
            {
                now.speed = static_cast<int16_t>(speedOf(turned(kmh, put, 10, 100)));
                rules.holdPoint(group.record.type, now);
                setPoint(document_, item.id, at, now, steps(put, item.id, point, 4));
            }

            y += high;
        }

        const std::string arrival = clockText(static_cast<int64_t>(arrivals[at]), true);

        if (point == 0)
        {
            row(ui, y, group.record.pilots[0] == kPilotYou ? "Starts at" : "Comes at", arrival);
        }
        else if (now.kind == kPointLand)
        {
            row(ui, y, "Arrival", arrival);
        }
        else
        {
            const int32_t shown = secondsOfDay(static_cast<int64_t>(arrivals[at]));
            const auto put = ui.clock("arrival", control(ui, y, high, "Arrival"), shown, true, 10);
            int32_t by = put.by;

            if (put.typed >= 0) // the nearer way round the day
            {
                constexpr int32_t kHalf = 12 * 60 * 60;

                by = (put.typed - shown + 3 * kHalf) % (2 * kHalf) - kHalf;
            }

            if (by != 0)
            {
                // The speed there that gives it; the ten seconds of − and + are whole ones.
                constexpr double kTen = 160.0;
                const double to = put.typed < 0 && std::abs(by) == 10
                                      ? (std::floor(arrivals[at] / kTen) + by / 10) * kTen
                                      : arrivals[at] + 16.0 * by;
                const double leg = legMetres(group.route[at - 1], now) * kUnits;
                const auto speed =
                    static_cast<int32_t>(std::lround(std::min(leg / std::max(to - leaves, 1.0), 30000.0)));
                const int32_t before = now.speed;

                now.speed = static_cast<int16_t>(by > 0 ? std::min(speed, before - 1) : std::max(speed, before + 1));
                rules.holdPoint(group.record.type, now);
                setPoint(document_, item.id, at, now, steps(item.id, point, 5));
            }
        }

        y += high + 4.0f;
        ui.line(panel_.x + 20.0f, y, right - 2.0f);
        y += 4.0f;
    }

    y = row(ui, y, "Whole route",
            kilometres(metres) + kDot + number(std::lround((steps16 - begun) / 16.0 / 60.0)) + " min");

    if (type != nullptr && type->rangeKm != 0)
    {
        const double left = fuelOf(group.record) - metres / 1000.0 / type->rangeKm * type->fuelKg;

        row(ui, y, "Fuel at the end",
            left > 0.0 ? "about " + number(std::lround(left / 100.0) * 100) + " kg" : "too little");
    }
}

// ---- new things

bool EditorPage::canAdd() const
{
    return !document_.readOnly() && !facts_.rules.aircraft.empty();
}

ItemId EditorPage::playerLater() const
{
    for (const FoundFault& found : checkMission(document_))
    {
        if (found.fault == MissionFault::PlayerLater)
        {
            return found.item;
        }
    }

    return 0;
}

bool EditorPage::somebodyPlays() const
{
    return std::any_of(document_.items().begin(), document_.items().end(),
                       [](const Item& item)
                       {
                           if (!item.is(MissionRecordType::FlightGroup))
                           {
                               return false;
                           }
                           const auto pilots = groupOf(item).record.pilots;
                           return std::find(pilots.begin(), pilots.begin() + MissionDocument::kMaxGroupAircraft,
                                            kPilotYou) != pilots.begin() + MissionDocument::kMaxGroupAircraft;
                       });
}

const Item* EditorPage::flightInHand() const
{
    const Selection& picked = document_.selection();
    const bool one = !picked.empty() && std::all_of(picked.begin(), picked.end(), [&picked](const Picked& other)
                                                    { return other.id == picked.front().id; });
    const Item* item = one ? document_.find(picked.front().id) : nullptr;

    return item != nullptr && item->is(MissionRecordType::FlightGroup) ? item : nullptr;
}

std::vector<ItemId> EditorPage::flightsInHand() const
{
    std::vector<ItemId> flights;

    for (const Picked& picked : document_.selection())
    {
        const Item* item = document_.find(picked.id);

        if (item != nullptr && item->is(MissionRecordType::FlightGroup) &&
            std::find(flights.begin(), flights.end(), picked.id) == flights.end())
        {
            flights.push_back(picked.id);
        }
    }

    return flights;
}

void EditorPage::settle(const std::vector<ItemId>& flights, CommandKind kind, uint32_t joins)
{
    for (const ItemId id : flights)
    {
        if (const Item* item = document_.find(id))
        {
            Group group = groupOf(*item);

            facts_.rules.settle(group.record.type, group.route);
            setRoute(document_, id, group.route, joins, kind);
        }
    }
}

void EditorPage::setMode(Mode mode)
{
    mode_ = mode;

    if (mode != Mode::Select && mode != Mode::Box && mode != Mode::AddPoints)
    {
        sheet_ = Sheet::None;
        document_.select({});
    }
}

void EditorPage::banner(ui::Ui& ui)
{
    banner_ = {};

    if (mode_ == Mode::Select)
    {
        return;
    }

    const bool box = mode_ == Mode::Box;
    const bool flight = mode_ == Mode::NewFlight;
    const bool unit = mode_ == Mode::NewUnit;
    const bool mark = mode_ == Mode::NewMark;
    std::string more = box      ? "Then they are moved, copied or deleted together"
                       : flight ? "On an airfield it takes off"
                                : "On an airfield it lands. Drag a point to move it.";

    if (unit)
    {
        data::UnitRecord record{};

        facts_.units.setKind(record, newSign_, newKinds_[static_cast<size_t>(newSign_)]);
        more = facts_.units.nameOf(record) + kDot +
               std::string(data::missionSideName(unitSide(), document_.head().playerSide));
    }
    else if (mark)
    {
        more = newMark_ == 1 ? "What is nearest is to be defended" : "What is nearest is to be attacked";
    }

    const float left = strip_.right() + 10.0f;
    const float wide = std::min(500.0f, panel_.x - left - 10.0f);

    banner_ = {left + (panel_.x - left - wide) / 2.0f, barHigh_ + 12.0f, wide, 64.0f};
    ui.panel(banner_, 0.95f, 14.0f);
    ui.label(banner_.x + 22.0f, banner_.y + 28.0f,
             box               ? "Drag a box over what you want to select"
             : unit            ? "Tap the map where it stands"
             : mark            ? "Tap the map at the target"
             : !flight         ? "Tap the map to add points"
             : somebodyPlays() ? "Tap the map where the flight begins"
                               : "Tap the map where your flight begins",
             18.0f, Weight::Strong, 1.0f, Align::Left, wide - 160.0f);
    ui.label(banner_.x + 22.0f, banner_.y + 50.0f, more, 14.0f, Weight::Regular, 0.85f, Align::Left, wide - 160.0f);

    ButtonLook look;

    look.kind = flight || box ? ButtonKind::Plain : ButtonKind::Go;

    if (ui.button("mode-done", {banner_.right() - 126.0f, banner_.y + 8.0f, 118.0f, 48.0f},
                  flight || box ? "CANCEL" : "DONE", look))
    {
        setMode(Mode::Select);
    }
}

size_t EditorPage::pointBefore(const Group& group) const
{
    const size_t last = group.route.empty() ? 0 : group.route.size() - 1;
    const int32_t point = document_.selection().empty() ? -1 : document_.selection().front().point;
    const size_t at = point < 0 ? last : std::min(static_cast<size_t>(point), last);

    // Nothing comes after a landing.
    return at == last && at > 0 && group.route[at].kind == kPointLand ? at - 1 : at;
}

const AirfieldFacts* EditorPage::airfieldAt(double x, double y) const
{
    const double reach = facts_.touch ? 36.0 : 24.0;

    for (const AirfieldFacts& field : facts_.rules.airfields)
    {
        double atX = 0.0;
        double atY = 0.0;

        camera_.toPage({field.north, field.east, groundAt(field.north, field.east)}, atX, atY);

        if (std::hypot(atX - x, atY - y) <= reach)
        {
            return &field;
        }
    }

    return nullptr;
}

void EditorPage::addFlightAt(double x, double y)
{
    const MapPoint to = camera_.toGround(x, y, ground_);
    const bool yours = !somebodyPlays();
    const uint8_t side = newSide_ != 0 && !yours ? newSide_ : std::max<uint8_t>(document_.head().playerSide, 1);
    Group group = facts_.rules.newFlight(yours ? uint8_t{0} : newType_, side,
                                         static_cast<int32_t>(std::lround(to.north * kUnits)),
                                         static_cast<int32_t>(std::lround(to.east * kUnits)));

    if (yours)
    {
        group.record.pilots[0] = kPilotYou;
    }

    if (airfieldAt(x, y) != nullptr)
    {
        group.route[0].kind = kPointTakeOff;
        facts_.rules.settle(group.record.type, group.route);
    }

    const ItemId id = addGroup(document_, group);

    if (id == 0)
    {
        return;
    }

    made_.push_back(id);
    document_.select({{id, 0}});
    tab_ = Tab::Route;
    mode_ = Mode::AddPoints;
}

void EditorPage::addPointAt(double x, double y)
{
    const Item* item = flightInHand();

    if (item == nullptr)
    {
        return;
    }

    const ItemId id = item->id;
    const Group group = groupOf(*item);
    const size_t before = pointBefore(group);
    double atX = 0.0;
    double atY = 0.0;

    if (placeOf({id, static_cast<int32_t>(before)}, atX, atY) && std::hypot(atX - x, atY - y) < 12.0)
    {
        return; // pressed twice in one place
    }

    // On a point of the route: that one is meant, not another in its place. But the end on the airfield it began from
    // is a landing there.
    const bool lands = before + 1 == group.route.size() && airfieldAt(x, y) != nullptr;
    size_t meant = group.route.size();
    double nearest = facts_.touch ? 30.0 : 16.0;

    for (size_t i = 0; i < group.route.size(); ++i)
    {
        if (i != before && !(i == 0 && lands) && placeOf({id, static_cast<int32_t>(i)}, atX, atY) &&
            std::hypot(atX - x, atY - y) <= nearest)
        {
            nearest = std::hypot(atX - x, atY - y);
            meant = i;
        }
    }

    if (meant != group.route.size())
    {
        document_.select({{id, static_cast<int32_t>(meant)}});
        return;
    }

    if (group.route.size() >= data::Mission::kMaxWaypoints)
    {
        tell("The route is full", "A route has at most 32 points.");
        return;
    }

    if (group.record.task == kGroundAlertTask)
    {
        tell("On ground alert",
             "This flight waits on the ground at its one point. Give it another task to plan a route.");

        return;
    }

    const MapPoint to = camera_.toGround(x, y, ground_);
    const FlightRules& rules = facts_.rules;
    data::WaypointRecord point =
        rules.usualPoint(group.record.type, static_cast<int32_t>(std::lround(to.north * kUnits)),
                         static_cast<int32_t>(std::lround(to.east * kUnits)));

    if (group.route[before].kind != kPointTakeOff)
    {
        point.y = group.route[before].y;
        point.speed = group.route[before].speed;
        rules.holdPoint(group.record.type, point);
    }

    if (lands)
    {
        point.kind = kPointLand;
        rules.putOnAirfield(point);
    }

    if (addPoint(document_, id, before + 1, point))
    {
        document_.select({{id, static_cast<int32_t>(before) + 1}});
    }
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

    if (over_ == Over::Briefing)
    {
        briefingPage(ui);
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

    if (over_ == Over::Pick)
    {
        const std::vector<Option> all = options();
        const float room = ui.height() - barHigh_ - 32.0f;
        const float each =
            std::min(facts_.touch ? 54.0f : 46.0f, room / static_cast<float>(std::max<size_t>(all.size(), 1)));
        const float wide = facts_.touch ? 300.0f : 260.0f;
        const float tall = each * static_cast<float>(all.size()) + 16.0f;
        const Box box{panel_.x - wide - 8.0f,
                      std::clamp(pickY_ - 8.0f, barHigh_ + 8.0f, std::max(ui.height() - tall - 8.0f, barHigh_ + 8.0f)),
                      wide, tall};

        ui.panel(box, 0.98f, 14.0f);

        const bool first = overNew_;

        overNew_ = false;

        for (size_t i = 0; i < all.size() && over_ == Over::Pick; ++i)
        {
            ButtonLook look;

            look.size = 16.0f;
            look.align = Align::Left;
            look.kind = all[i].on ? ButtonKind::On : ButtonKind::Plain;

            const std::string name = "pick-" + std::to_string(all[i].value);

            if (ui.button(name,
                          {box.x + 8.0f, box.y + 8.0f + static_cast<float>(i) * each + 2.0f, wide - 16.0f, each - 4.0f},
                          all[i].text, look))
            {
                close();
                choose(all[i].value);
            }
            else if (first && all[i].on)
            {
                ui.focus(name);
            }
        }

        const Input& input = ui.input();

        if (over_ == Over::Pick &&
            (ui.back() || (input.kind == Input::Kind::Down && !box.contains(input.x, input.y) && !first)))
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
            save(action, EditorAction::What::SaveLeave);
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

    case Over::Share:
        if (first)
        {
            ui.focus("save-share");
        }

        head("The mission is not saved");
        ui.longText("message", text,
                    "You changed it since it was saved. Save the changes first? Without them it is shared as it was.",
                    17.0f, 26.0f);

        if (button("save-share", 0, 3, "SAVE", ButtonKind::Go))
        {
            close();
            save(action, EditorAction::What::SaveShare);
        }
        else if (button("share-saved", 1, 3, "DO NOT SAVE", ButtonKind::Plain))
        {
            close();
            action.what = EditorAction::What::Share;
        }
        else if (button("not-shared", 2, 3, "CANCEL", ButtonKind::Plain) || ui.back())
        {
            close();
        }

        break;

    case Over::Recording:
        if (first)
        {
            ui.focus("save-new");
        }

        head("A recording would be lost");
        ui.longText("message", text,
                    file_ + " has a longer recording behind its mission, which is lost when the changed mission is "
                            "saved over it. Saved as new, that file stays as it is.",
                    17.0f, 26.0f);

        if (button("save-anyway", 0, 3, "SAVE ANYWAY", ButtonKind::Red))
        {
            close();
            saveInto(action);
        }
        else if (button("save-new", 1, 3, "SAVE AS NEW", ButtonKind::Go))
        {
            askName(" 2");
        }
        else if (button("not-saved", 2, 3, "CANCEL", ButtonKind::Plain) || ui.back())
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

        const bool shares = saves_ == EditorAction::What::SaveShare;

        head(shares ? "Save the mission, then share it" : "Save the mission as");

        const std::string_view name{name_.data(), nameLength_};

        ui.field("name", {box.x + 40.0f, box.y + 92.0f, wide - 80.0f, 54.0f}, name_, nameLength_, "A name", 20.0f);

        if (facts_.touch)
        {
            ui.keepWithField(box.bottom() + 10.0f); // the buttons, not the field alone
        }

        const bool good = isMissionName({name_.data(), nameLength_});

        ui.label(box.x + 40.0f, box.y + 178.0f,
                 good || name.empty() ? "It goes among your own missions; the game's files are never changed."
                                      : "Plain letters, digits, spaces, - and _ only",
                 15.0f, Weight::Regular, 0.85f);

        const bool entered = ui.entered("name");

        if ((button("save-it", 0, 2, "SAVE", good ? ButtonKind::Go : ButtonKind::Dim) || entered) && good)
        {
            close();
            action.what = saves_;
            action.name = std::string(name_.data(), nameLength_) + ".MIS";
        }
        else if (button("cancel", 1, 2, "CANCEL", ButtonKind::Plain) || ui.back())
        {
            close();
        }

        break;
    }

    case Over::Later:
    {
        const Item* item = document_.find(playerLater());

        if (item == nullptr)
        {
            close();
            break;
        }

        if (first)
        {
            ui.focus("start-now");
        }

        const data::FlightGroupRecord record = groupOf(*item).record;
        const int64_t begins = document_.head().clock;
        const int64_t comes = begins + record.startTime;

        head(record.startTime > 0 ? "You come only at " + clockText(comes, true) : "You come by chance only");
        ui.longText("message", text,
                    record.startTime > 0
                        ? "The mission begins at " + clockText(begins, true) + ". Until you come you only watch."
                        : std::string("Your flight can come up to 4 minutes later, or not at all. Until you come you "
                                      "only watch."),
                    17.0f, 26.0f);

        if (button("start-now", 0, 3, "START WITH ME", ButtonKind::Go))
        {
            close();
            beginWithFlight(document_, item->id, clockPut(comes, 0, -1));
            action.what = EditorAction::What::Fly;
        }
        else if (button("wait-for-me", 1, 3, "FLY IT AS IT IS", ButtonKind::Plain))
        {
            close();
            action.what = EditorAction::What::Fly;
        }
        else if (button("not-yet", 2, 3, "CANCEL", ButtonKind::Plain) || ui.back())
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
            action.what = saves_;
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

void EditorPage::tapBeside(double x, double y)
{
    findMarks();

    double nearest = facts_.touch ? 30.0 : 16.0;
    ItemId id = 0;

    for (const Mark& mark : marks_)
    {
        const double away = std::hypot(mark.x - x, mark.y - y);

        if (mark.picked.point < 0 && away <= nearest)
        {
            nearest = away;
            id = mark.picked.id;
        }
    }

    if (id != 0)
    {
        document_.toggle(id);
    }
}

void EditorPage::dropBox()
{
    if (gesture_ == Gesture::PressBox || gesture_ == Gesture::Box)
    {
        gesture_ = Gesture::None;
    }
}

bool EditorPage::inBox(double x, double y) const
{
    return x >= std::min(downX_, boxX_) && x <= std::max(downX_, boxX_) && y >= std::min(downY_, boxY_) &&
           y <= std::max(downY_, boxY_);
}

void EditorPage::selectBox()
{
    // What is seen in it: a thing's own mark, a flight's its aircraft.
    std::vector<ItemId> caught;

    findMarks();

    for (const Mark& mark : marks_)
    {
        if (mark.picked.point < 0 && inBox(mark.x, mark.y))
        {
            caught.push_back(mark.picked.id);
        }
    }

    document_.selectThings(caught, boxAdds_);
    mode_ = caught.empty() ? mode_ : Mode::Select; // the next drag moves them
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

    if (gesture_ == Gesture::Grab)
    {
        return; // the program's until endGrab: the press of the first finger is cancelled after the grab began
    }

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

            if (mode_ == Mode::Box || (mode_ == Mode::Select && input.shift))
            {
                gesture_ = Gesture::PressBox;
                boxAdds_ = input.shift;

                return;
            }

            // Only what is selected can be dragged: the nearest of it under the pointer.
            if (mode_ != Mode::Select && mode_ != Mode::AddPoints)
            {
                return; // a tap puts something down, a drag moves the map
            }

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
            ++joins_;
        }
        else if (gesture_ == Gesture::PressBox && moved)
        {
            gesture_ = Gesture::Box;
        }

        if (gesture_ == Gesture::Box)
        {
            boxX_ = std::clamp<double>(x, map_.x, map_.right());
            boxY_ = std::clamp<double>(y, map_.y, map_.bottom());
        }
        else if (gesture_ == Gesture::Pan)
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

                dragMoved_ = ((dx != 0 || dz != 0) && moveSelected(document_, dx, dz, joins_)) || dragMoved_;
            }
        }
    }
    else if (input.kind == Kind::Up)
    {
        if (gesture_ == Gesture::PressMap || gesture_ == Gesture::PressItem)
        {
            if (mode_ == Mode::NewFlight)
            {
                addFlightAt(x, y);
            }
            else if (mode_ == Mode::AddPoints)
            {
                addPointAt(x, y);
            }
            else if (mode_ == Mode::NewUnit)
            {
                addUnitAt(x, y);
            }
            else if (mode_ == Mode::NewMark)
            {
                addMarkAt(x, y);
            }
            else
            {
                tap(x, y);
            }
        }
        else if (gesture_ == Gesture::PressBox && boxAdds_)
        {
            tapBeside(x, y);
        }
        else if (gesture_ == Gesture::PressBox)
        {
            tap(x, y);
            mode_ = document_.selection().empty() && over_ == Over::None ? mode_ : Mode::Select;
        }
        else if (gesture_ == Gesture::Box)
        {
            selectBox();
        }
        else if (gesture_ == Gesture::Drag && dragMoved_)
        {
            settle(flightsInHand(), CommandKind::Move, joins_); // a take-off stands on an airfield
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
