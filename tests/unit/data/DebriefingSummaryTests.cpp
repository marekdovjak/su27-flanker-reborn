// A flight's debriefing put together (src/data/DebriefingSummary.h, .claude/docs/debriefing.md "The summary") on events
// made here: how it ended, the player's weapons, the sides' losses, the course's lines; every platform. The recorded
// debriefings: DebriefingSummaryGameTests.cpp.
#include "data/DebriefingSummary.h"

#include "unit/Test.h"

#include <array>
#include <cstddef>
#include <span>

using namespace reborn::data;

namespace
{
constexpr uint16_t kSu27 = 68;
constexpr uint16_t kMig = 45;
constexpr uint16_t kTank = 70;
constexpr uint16_t kBoat = 34;
constexpr uint16_t kHouse = 24;
constexpr uint16_t kRocket = 84;
constexpr uint16_t kGuided = 63;
constexpr uint16_t kDrop = 3;

constexpr uint16_t kMe = 1;
constexpr uint16_t kEnemy = 2;
constexpr uint16_t kLauncher = 3;

// A flight's events and notes with what reads them, on the heap (some megabytes).
struct Flight
{
    std::array<DebriefingEvent, 256> events{};
    size_t count = 0;
    FlightNotes notes;
    EditorObjectTable kinds{};
    DebriefingSummary summary;
    uint32_t clock = 1000;

    Flight()
    {
        kinds[kTank].places = 0x80 | kEditorStanding;
        kinds[kBoat].places = kEditorShip | kEditorStanding;
        kinds[kMig].places = kEditorAircraftKind | kEditorStanding;
        notes.start = clock;
        aircraft(kMe, kSu27, 1, kDebriefPlayer);
        aircraft(kEnemy, kMig, 2);
        add(kDebriefAdded | kDebriefWithId, 2, kDebriefLauncher, 199, kLauncher, 0);
    }

    void add(int what, uint16_t side, uint16_t objectClass, uint16_t kind, uint16_t id, uint16_t value)
    {
        events[count++] = {clock, static_cast<uint16_t>(what), side, objectClass, kind, id, value};
    }

    void aircraft(uint16_t id, uint16_t kind, uint16_t side, uint16_t objectClass = kDebriefAiAircraft)
    {
        add(kDebriefAdded | kDebriefWithId, side, objectClass, kind, id, id);
    }

    void fire(uint16_t id, uint16_t by, uint16_t kind = kGuided, uint16_t objectClass = kDebriefMissile)
    {
        add(kDebriefAdded | kDebriefWithId, 1, objectClass, kind, id, by);
    }

    void fireAt(uint16_t id, uint16_t by, uint16_t target, uint16_t kind)
    {
        fire(id, by);
        notes.aims[notes.aimCount++] = {id, target, kind, 2};
    }

    void goesOff(uint16_t id, uint16_t kind = kGuided, uint16_t objectClass = kDebriefMissile)
    {
        add(kDebriefExploded | kDebriefWithId, 1, objectClass, kind, id, 0);
    }

    void hits(uint16_t by, uint16_t id, uint16_t kind, uint16_t side, bool destroys,
              uint16_t objectClass = kDebriefAiAircraft)
    {
        add(kDebriefHit | kDebriefWithId | (destroys ? kDebriefDestroyed : kDebriefDamaged), side, objectClass, kind,
            id, by);
    }

    // A hit on the ground at a place; the object's id is known to the notes alone.
    void hitsGround(uint16_t by, uint16_t kind, uint16_t side, bool destroys, int32_t x, uint16_t id = 0, int more = 0)
    {
        add(kDebriefHitAround | (destroys ? kDebriefDestroyed : kDebriefDamaged) | more, side, kDebriefGroundObject,
            kind, 0, by);
        notes.groundHits[notes.groundHitCount++] = {id, x, 0};
    }

    const DebriefingSummary& read(bool withNotes = true)
    {
        notes.end = clock;
        summary.make(std::span<const DebriefingEvent>(events).first(count), withNotes ? &notes : nullptr, &kinds);

        return summary;
    }
};

struct Made
{
    Flight* const flight = new Flight();

    Made() = default;
    Made(const Made&) = delete;
    Made& operator=(const Made&) = delete;

    ~Made()
    {
        delete flight;
    }

    Flight* operator->() const
    {
        return flight;
    }
};

bool isLoss(const DebriefingLoss& loss, uint32_t destroyed, uint32_t damaged)
{
    return loss.destroyed == destroyed && loss.damaged == damaged;
}
} // namespace

TEST_CASE("debriefing summary: a guided weapon's launch, hit and end are one line")
{
    Made f;

    f->fireAt(10, kMe, kEnemy, kMig);
    f->clock = 1100;
    f->goesOff(10);
    f->hits(10, kEnemy, kMig, 2, true);
    f->clock = 1200;
    f->goesOff(kEnemy, kMig, kDebriefAiAircraft); // it explodes: told already

    const DebriefingSummary& s = f->read();

    REQUIRE(s.lines().size() == 1);

    const DebriefingLine& line = s.lines()[0];

    CHECK(line.what == DebriefingLine::What::Fired);
    CHECK(line.clock == 1000);
    CHECK(line.who.player);
    CHECK(line.weapon == kGuided);
    CHECK(line.count == 1);
    CHECK(line.aimed.id == kEnemy);
    CHECK(line.whom.size == 1);
    CHECK(line.whom.kinds[0].object.kind == kMig);
    CHECK(line.destroyed == 1);
    CHECK(line.damaged == 0);
    CHECK(line.going == 0);
    REQUIRE(s.weapons().size() == 1);
    CHECK(s.weapons()[0].kind == kGuided);
    CHECK(s.weapons()[0].fired == 1);
    CHECK(s.weapons()[0].hit == 1);
    CHECK(s.weapons()[0].destroyed.size == 1);
    CHECK(isLoss(s.loss(2, DebriefingGroup::Aircraft), 1, 0));
    CHECK(isLoss(s.loss(1, DebriefingGroup::Aircraft), 0, 0));
    CHECK(s.leftOut() == 0);
}

TEST_CASE("debriefing summary: rockets let go together are one line, others' that met nothing none")
{
    Made f;

    for (uint16_t i = 0; i < 6; ++i)
    {
        f->fire(static_cast<uint16_t>(10 + i), kMe, kRocket, kDebriefShell);
        f->clock += 16;
    }

    for (uint16_t i = 0; i < 6; ++i)
    {
        f->goesOff(static_cast<uint16_t>(10 + i), kRocket, kDebriefShell);
    }

    f->hitsGround(10, kTank, 2, false, 500, 40);
    f->hitsGround(11, kTank, 2, false, 500, 40);
    f->hitsGround(12, kTank, 2, true, 500, 40); // the same tank to its end
    f->hitsGround(12, kHouse, 0, true, 700);
    f->hitsGround(13, kHouse, 0, true, 700); // until its wreck stands there it is found once more
    f->hitsGround(13, kHouse, 0, false, 900);
    f->clock += 100;
    f->fire(20, kMe, kRocket, kDebriefShell); // later: another line
    f->fire(21, kEnemy, kRocket, kDebriefShell);
    f->goesOff(20, kRocket, kDebriefShell);
    f->goesOff(21, kRocket, kDebriefShell);

    const DebriefingSummary& s = f->read();

    REQUIRE(s.lines().size() == 2);

    const DebriefingLine& line = s.lines()[0];

    CHECK(line.count == 6);
    CHECK(line.whom.size == 2);
    CHECK(line.whom.kinds[0].count == 1);
    CHECK(line.whom.kinds[1].count == 2);
    CHECK(line.destroyed == 2);
    CHECK(line.damaged == 1);
    CHECK(s.lines()[1].count == 1);
    CHECK(s.lines()[1].whom.size == 0);
    REQUIRE(s.weapons().size() == 1);
    CHECK(s.weapons()[0].shell);
    CHECK(s.weapons()[0].fired == 7);
    CHECK(s.weapons()[0].hit == 4);
    CHECK(isLoss(s.loss(2, DebriefingGroup::GroundUnits), 1, 0));
    CHECK(isLoss(s.loss(0, DebriefingGroup::Objects), 1, 1));
}

TEST_CASE("debriefing summary: a released object given the id of an aircraft still flying does not take its place")
{
    // The ids are 12 bits and go round in a long flight: the enemy's shell gets the player's id, kMe.
    Made f;

    f->fire(10, kMe, kRocket, kDebriefShell);
    f->goesOff(10, kRocket, kDebriefShell);
    f->clock += 100;
    f->add(kDebriefAdded | kDebriefWithId, 2, kDebriefShell, kRocket, kMe, kEnemy);
    f->clock += 100;

    // The player goes on: what it lets go is its own, and so is what that destroys.
    f->fire(20, kMe, kRocket, kDebriefShell);
    f->goesOff(20, kRocket, kDebriefShell);
    f->hitsGround(20, kTank, 2, true, 500, 40);

    // The enemy's shell with the player's id hits the player: by the shell, and the player is the one hit.
    f->goesOff(kMe, kRocket, kDebriefShell);
    f->hits(kMe, kMe, kSu27, 1, false, kDebriefPlayer);

    const DebriefingSummary& s = f->read();

    REQUIRE(s.weapons().size() == 1);
    CHECK(s.weapons()[0].fired == 2);
    CHECK(s.weapons()[0].hit == 1);
    CHECK(isLoss(s.loss(2, DebriefingGroup::GroundUnits), 1, 0));
    CHECK(isLoss(s.loss(1, DebriefingGroup::Aircraft), 0, 1));

    // Every line of the player's is the player's: none says a shell let something go.
    size_t mine = 0;

    for (const DebriefingLine& line : s.lines())
    {
        if (line.what == DebriefingLine::What::Fired)
        {
            CHECK(line.who.group == DebriefingGroup::Aircraft);
            mine += line.who.player ? line.count : 0;
        }
    }

    CHECK(mine == 2);
}

TEST_CASE("debriefing summary: without notes each hit on the ground without an id is an object of its own")
{
    Made f;

    f->fire(10, kMe, kDrop, kDebriefBomb);
    f->goesOff(10, kDrop, kDebriefBomb);
    f->hitsGround(10, kHouse, 0, false, 700);
    f->hitsGround(10, kHouse, 0, true, 700);
    CHECK(isLoss(f->read(false).loss(0, DebriefingGroup::Objects), 1, 1));
    CHECK(f->summary.end() == DebriefingEnd::Unknown);
    CHECK(isLoss(f->read(true).loss(0, DebriefingGroup::Objects), 1, 0));
}

TEST_CASE("debriefing summary: a ship hit again while it sinks is destroyed once")
{
    Made f;

    f->fire(10, kMe);
    f->hitsGround(10, kBoat, 2, true, 501, 40);
    f->fire(11, kMe);
    f->hitsGround(11, kBoat, 0, true, 496); // its id and its side are gone, its place is the map's now
    f->fire(12, kMe);
    f->hitsGround(12, kBoat, 0, true, 900); // another

    const DebriefingSummary& s = f->read();

    CHECK(isLoss(s.loss(2, DebriefingGroup::Ships), 1, 0));
    CHECK(isLoss(s.loss(0, DebriefingGroup::Ships), 1, 0));
    REQUIRE(s.weapons().size() == 1);
    CHECK(s.weapons()[0].fired == 3);
    CHECK(s.weapons()[0].hit == 2);
}

TEST_CASE("debriefing summary: guided weapons that did nothing at the same target are one line")
{
    Made f;

    for (uint16_t i = 0; i < 4; ++i)
    {
        f->fireAt(static_cast<uint16_t>(10 + i), kLauncher, kMe, kSu27);
        f->clock += 160;
        f->goesOff(static_cast<uint16_t>(10 + i));
    }

    f->fireAt(14, kLauncher, kEnemy, kMig); // another target
    f->fireAt(15, kLauncher, kMe, kSu27);
    f->clock += 16;
    f->hits(15, kMe, kSu27, 1, false, kDebriefPlayer);

    const DebriefingSummary& s = f->read();

    REQUIRE(s.lines().size() == 3);
    CHECK(s.lines()[0].count == 4);
    CHECK(s.lines()[0].aimed.player);
    CHECK(s.lines()[1].aimed.id == kEnemy);
    CHECK(s.lines()[1].going == 1); // it neither went off nor left the world
    CHECK(s.lines()[2].damaged == 1);
}

TEST_CASE("debriefing summary: a weapon stopped in the air by another")
{
    Made f;

    f->fireAt(10, kMe, kLauncher, 199);
    f->fireAt(11, kLauncher, 10, kGuided);
    f->clock += 100;
    f->goesOff(11);
    f->hits(11, 10, kGuided, 1, true, kDebriefMissile);
    f->goesOff(10);

    const DebriefingSummary& s = f->read();

    REQUIRE(s.lines().size() == 2);
    CHECK(s.lines()[0].stopped == 1);
    CHECK(s.lines()[0].whom.size == 0);
    CHECK(s.lines()[1].destroyed == 1);
    CHECK(s.lines()[1].whom.kinds[0].object.group == DebriefingGroup::Weapon);

    for (size_t side = 0; side < kDebriefingSides; ++side)
    {
        for (size_t group = 0; group < kDebriefingLossGroups; ++group)
        {
            CHECK(isLoss(s.loss(side, static_cast<DebriefingGroup>(group)), 0, 0)); // a weapon is no loss
        }
    }
}

TEST_CASE("debriefing summary: the mission's targets")
{
    Made f;

    f->notes.marks[0] = {40, 2};
    f->notes.marks[1] = {41, 2};
    f->notes.marks[2] = {42, 1};
    f->notes.markCount = 3;
    f->fire(10, kMe, kDrop, kDebriefBomb);
    f->hitsGround(10, kBoat, 2, true, 500, 40, kDebriefMarked);
    f->hitsGround(10, kBoat, 2, true, 600, 50, kDebriefTargetKind);
    f->hitsGround(10, kHouse, 1, false, 700, 42, kDebriefMarked);
    f->fire(11, kMe);
    f->hits(11, 41, kBoat, 2, false, kDebriefGroundObject); // a direct hit: its event does not say that it is marked

    const DebriefingSummary& s = f->read();

    CHECK(s.marked(2) == 2);
    CHECK(s.marked(1) == 1);
    CHECK(isLoss(s.markedLoss(2), 1, 1));
    CHECK(isLoss(s.markedLoss(1), 0, 1));
    CHECK(isLoss(s.loss(2, DebriefingGroup::Ships), 2, 1));
}

TEST_CASE("debriefing summary: how it ended for the player")
{
    using End = DebriefingEnd;
    using Happened = FlightNotes::Happened;

    {
        Made f; // left in the air, on the ground without having flown, landed

        CHECK(f->read().end() == End::InTheAir);
        f->notes.player = FlightNotes::Player::OnTheGround;
        CHECK(f->read().end() == End::OnTheGround);
        f->notes.moments[0] = {1100, Happened::TookOff};
        f->notes.moments[1] = {1900, Happened::Landed};
        f->notes.momentCount = 2;
        CHECK(f->read().end() == End::Landed);
        CHECK(f->summary.endClock() == 1900);
        REQUIRE(f->summary.lines().size() == 2);
        CHECK(f->summary.lines()[0].what == DebriefingLine::What::TookOff);
        CHECK(f->summary.lines()[1].what == DebriefingLine::What::Landed);
        CHECK(f->summary.lines()[1].who.player);
    }

    {
        Made f; // shot down; the seat goes by itself in the same step

        f->fireAt(10, kLauncher, kMe, kSu27);
        f->clock = 1100;
        f->hits(10, kMe, kSu27, 1, true, kDebriefPlayer);
        f->notes.moments[f->notes.momentCount++] = {1101, Happened::Ejected};
        f->notes.player = FlightNotes::Player::Lost;
        f->clock = 1300;
        f->goesOff(kMe, kSu27, kDebriefPlayer);

        const DebriefingSummary& s = f->read();

        CHECK(s.end() == End::ShotDown);
        CHECK(s.endClock() == 1100);
        CHECK(s.ejected());
        CHECK(s.byWeapon() == kGuided);
        CHECK(s.by().id == kLauncher);
        CHECK(isLoss(s.loss(1, DebriefingGroup::Aircraft), 1, 0));
        CHECK(s.lines().size() == 2); // the hit and the ejection
    }

    {
        Made f; // hit, then into the ground

        f->fire(10, kEnemy);
        f->hits(10, kMe, kSu27, 1, false, kDebriefPlayer);
        f->clock = 1300;
        f->goesOff(kMe, kSu27, kDebriefPlayer);
        f->hits(kMe, kMe, kSu27, 1, true, kDebriefPlayer);

        const DebriefingSummary& s = f->read();

        CHECK(s.end() == End::Crashed);
        CHECK(s.endClock() == 1300);
        CHECK(s.byWeapon() == kGuided);
        CHECK(s.by().id == kEnemy);
        CHECK_FALSE(s.ejected());
        REQUIRE(s.lines().size() == 2);
        CHECK(s.lines()[1].what == DebriefingLine::What::Crashed);
        CHECK(isLoss(s.loss(1, DebriefingGroup::Aircraft), 1, 0));
    }

    {
        Made f; // out of a sound aircraft, which then falls

        f->notes.moments[f->notes.momentCount++] = {1100, Happened::Ejected};
        f->clock = 1300;
        f->goesOff(kMe, kSu27, kDebriefPlayer);
        CHECK(f->read().end() == End::Ejected);
        CHECK(f->summary.endClock() == 1100);
        CHECK(f->summary.byWeaponClass() == 0);
    }

    {
        Made f; // by its own weapon, and by another aircraft's explosion

        f->fire(10, kMe, kDrop, kDebriefBomb);
        f->hits(10, kMe, kSu27, 1, true, kDebriefPlayer);
        CHECK(f->read().end() == End::OwnWeapon);
        CHECK(f->summary.weapons()[0].destroyed.size == 0); // it is no success

        Made g;

        g->goesOff(kEnemy, kMig, kDebriefAiAircraft);
        g->hits(kEnemy, kMe, kSu27, 1, true, kDebriefPlayer);
        CHECK(g->read().end() == End::Blast);
        CHECK(g->summary.by().id == kEnemy);
    }
}

TEST_CASE("debriefing summary: another player's aircraft is told apart by its name")
{
    Made f;

    f->aircraft(30, kSu27, 2, kDebriefRemoteAircraft);
    f->aircraft(31, kSu27, 2);
    f->notes.names[0].id = 30;
    f->notes.names[0].length = 5;
    f->notes.names[0].letters = {'B', 'R', 'A', 'V', 'O'};
    f->notes.nameCount = 1;
    f->fire(10, kMe, kDrop, kDebriefBomb);
    f->hits(10, 30, kSu27, 2, true, kDebriefRemoteAircraft);
    f->hits(10, 31, kSu27, 2, true);

    const DebriefingSummary& s = f->read();

    REQUIRE(s.weapons().size() == 1);
    CHECK(s.weapons()[0].destroyed.size == 2);
    CHECK(isLoss(s.loss(2, DebriefingGroup::Aircraft), 2, 0));
}
