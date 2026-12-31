#include "data/DebriefingSummary.h"

namespace reborn::data
{

namespace
{
// The map keeps the places of its cells' objects in units of 8 (map.md "The cells' objects"), the world in single ones.
constexpr int kPlaceShift = 3;

constexpr uint16_t kSubmarine = 69; // its kind; the player's file gives it no ship's mark

bool isWeapon(uint16_t objectClass)
{
    return objectClass == kDebriefMissile || objectClass == kDebriefBomb || objectClass == kDebriefShell;
}

bool isAircraft(uint16_t objectClass)
{
    return objectClass == kDebriefPlayer || objectClass == kDebriefAiAircraft || objectClass == kDebriefRemoteAircraft;
}

bool isUnit(uint16_t objectClass)
{
    return (objectClass >= kDebriefLauncher && objectClass <= kDebriefSamSite) || objectClass == kDebriefRemoteUnit ||
           (objectClass >= kDebriefTrackRadar && objectClass <= kDebriefEarlyWarningRadar);
}

// Rounds, rockets and bombs of others that met nothing: nobody asks for them.
bool isIdle(const DebriefingLine& line)
{
    return line.what == DebriefingLine::What::Fired && line.weaponClass != kDebriefMissile && !line.who.player &&
           line.whom.size == 0;
}

// A guided weapon that did nothing: it can be told together with the next one of the same shooter at the same target.
bool didNothing(const DebriefingLine& line)
{
    return line.what == DebriefingLine::What::Fired && line.weaponClass == kDebriefMissile && line.whom.size == 0 &&
           line.going == 0;
}
} // namespace

DebriefingGroup DebriefingSummary::groupOf(uint16_t objectClass, uint16_t kind) const
{
    if (isAircraft(objectClass))
    {
        return DebriefingGroup::Aircraft;
    }

    if (isWeapon(objectClass) || objectClass == kDebriefDroppedStore)
    {
        return DebriefingGroup::Weapon;
    }

    const uint8_t places = kinds_ != nullptr && kind < kinds_->size() ? (*kinds_)[kind].places : uint8_t{0};

    if ((places & kEditorShip) != 0 || kind == kSubmarine)
    {
        return DebriefingGroup::Ships;
    }

    if ((places & kEditorAircraftKind) != 0)
    {
        return DebriefingGroup::Aircraft; // it stands on the ground
    }

    return isUnit(objectClass) || (places & (kEditorAirDefence | kEditorRadar | kEditorStanding)) != 0
               ? DebriefingGroup::GroundUnits
               : DebriefingGroup::Objects;
}

DebriefingObject DebriefingSummary::objectOf(const DebriefingEvent& event) const
{
    DebriefingObject object;

    object.id = event.id;
    object.kind = event.kind;
    object.side = static_cast<uint8_t>(event.side < kDebriefingSides ? event.side : 0);
    object.group = groupOf(event.objectClass, event.kind);
    object.player = event.objectClass == kDebriefPlayer;
    object.known = true;

    return object;
}

void DebriefingSummary::make(std::span<const DebriefingEvent> events, const FlightNotes* notes,
                             const EditorObjectTable* kinds)
{
    kinds_ = kinds;
    notes_ = notes;
    end_ = DebriefingEnd::Unknown;
    endClock_ = 0;
    ejected_ = false;
    byWeapon_ = 0;
    byWeaponClass_ = 0;
    by_ = {};
    byClock_ = 0;
    playerSide_ = 0;
    weaponCount_ = 0;
    losses_ = {};
    marked_ = {};
    markedLosses_ = {};
    lineCount_ = 0;
    victimCount_ = 0;
    leftOut_ = 0;

    for (Known& known : known_)
    {
        known = {};
    }

    for (Known& known : released_)
    {
        known = {};
    }

    came_ = 0;

    size_t aim = 0;       // the next guided weapon's
    size_t groundHit = 0; // the next of the hits around a point

    for (const DebriefingEvent& event : events)
    {
        if ((event.what & kDebriefAdded) != 0)
        {
            Known& come = known(event.id, isWeapon(event.objectClass));

            come = {};
            come.object = objectOf(event);
            come.objectClass = event.objectClass;
            come.order = ++came_;
            playerSide_ = come.object.player ? come.object.side : playerSide_;

            if (isWeapon(event.objectClass))
            {
                const bool aimed = notes != nullptr && event.objectClass == kDebriefMissile && aim < notes->aimCount &&
                                   notes->aims[aim].weapon == event.id;

                fired(event, aimed ? &notes->aims[aim] : nullptr);
                aim += aimed ? 1u : 0u;
            }
        }
        else if ((event.what & kDebriefExploded) != 0)
        {
            wentOff(event);
        }
        else if ((event.what & kDebriefRemoved) != 0)
        {
            known(event.id, isWeapon(event.objectClass)).ended = true;
        }
        else if ((event.what & (kDebriefDamaged | kDebriefDestroyed)) != 0)
        {
            const FlightNotes::GroundHit* place = nullptr;

            if ((event.what & kDebriefHitAround) != 0)
            {
                place = notes != nullptr && groundHit < notes->groundHitCount ? &notes->groundHits[groundHit] : nullptr;
                ++groundHit;
            }

            hit(event, place);
        }
    }

    for (const Known& known : released_)
    {
        if (isWeapon(known.objectClass) && !known.ended && known.line != kNo)
        {
            ++lines_[known.line].going;
        }
    }

    if (notes != nullptr)
    {
        readNotes(*notes);
    }

    joinSalvos();
    sortLines();
    countLosses();
    notes_ = nullptr;
    kinds_ = nullptr;
}

uint16_t DebriefingSummary::addLine(uint32_t clock, DebriefingLine::What what, const DebriefingObject& who)
{
    if (lineCount_ == lines_.size())
    {
        ++leftOut_;
        return kNo;
    }

    DebriefingLine& line = lines_[lineCount_];

    line = {};
    line.clock = clock;
    line.lastClock = clock;
    line.what = what;
    line.who = who;

    return static_cast<uint16_t>(lineCount_++);
}

// The line a weapon let go now belongs to: of its shooter's last ones, not of a guided weapon's.
uint16_t DebriefingSummary::lineOfShot(const DebriefingEvent& event, const DebriefingObject& shooter, bool guided) const
{
    if (guided)
    {
        return kNo;
    }

    for (size_t i = lineCount_; i-- > 0;)
    {
        const DebriefingLine& line = lines_[i];

        if (line.what == DebriefingLine::What::Fired && line.who.known == shooter.known && line.who.id == shooter.id &&
            line.weapon == event.kind && line.weaponClass == event.objectClass)
        {
            return event.clock - line.lastClock <= kBurst ? static_cast<uint16_t>(i) : kNo;
        }
    }

    return kNo;
}

void DebriefingSummary::fired(const DebriefingEvent& event, const FlightNotes::Aim* aim)
{
    // (Who lets something go is never a released object itself.)
    const DebriefingObject shooter = event.value != 0 ? known_[event.value].object : DebriefingObject{};
    const bool guided = event.objectClass == kDebriefMissile;
    uint16_t at = lineOfShot(event, shooter, guided);

    if (at == kNo)
    {
        at = addLine(event.clock, DebriefingLine::What::Fired, shooter);

        if (at != kNo)
        {
            lines_[at].weapon = event.kind;
            lines_[at].weaponClass = event.objectClass;
        }
    }

    if (at != kNo)
    {
        DebriefingLine& line = lines_[at];

        ++line.count;
        line.lastClock = event.clock;

        if (aim != nullptr && aim->kind != 0)
        {
            // What it was let go at: of the two the id may stand for, the one of the kind the note names.
            const Known& released = released_[aim->target];
            const Known& target =
                released.object.known && released.object.kind == aim->kind ? released : known_[aim->target];

            if (aim->target != 0 && target.object.known)
            {
                line.aimed = target.object;
            }
            else
            {
                line.aimed.id = aim->target;
                line.aimed.kind = aim->kind;
                line.aimed.side = static_cast<uint8_t>(aim->side < kDebriefingSides ? aim->side : 0);
                line.aimed.group = groupOf(kDebriefObject, aim->kind);
                line.aimed.known = true;
            }
        }
    }

    released_[event.id].line = at;

    if (!shooter.player)
    {
        return;
    }

    size_t own = 0;

    while (own < weaponCount_ &&
           (weapons_[own].kind != event.kind || weapons_[own].shell != (event.objectClass == kDebriefShell)))
    {
        ++own;
    }

    if (own == weapons_.size())
    {
        ++leftOut_;
        return;
    }

    if (own == weaponCount_)
    {
        weapons_[weaponCount_++] = {};
        weapons_[own].kind = event.kind;
        weapons_[own].shell = event.objectClass == kDebriefShell;
    }

    ++weapons_[own].fired;
    released_[event.id].weapon = static_cast<uint16_t>(own);
}

void DebriefingSummary::wentOff(const DebriefingEvent& event)
{
    if (isAircraft(event.objectClass))
    {
        crashed(objectOf(event), event.clock);
        return;
    }

    known(event.id, isWeapon(event.objectClass)).ended = true;
}

// An aircraft goes off: one destroyed before burns out or falls (told already), else it met the ground or another.
void DebriefingSummary::crashed(const DebriefingObject& object, uint32_t clock)
{
    const uint16_t at = victimOf(object, nullptr);

    if (at == kNo || victims_[at].destroyed)
    {
        return;
    }

    victims_[at].destroyed = true;
    known_[object.id].line = addLine(clock, DebriefingLine::What::Crashed, object);

    if (object.player && end_ == DebriefingEnd::Unknown)
    {
        end_ = DebriefingEnd::Crashed;
        endClock_ = clock;
    }
}

void DebriefingSummary::hitPlayer(const DebriefingEvent& event, bool destroyed)
{
    if (end_ != DebriefingEnd::Unknown || event.value == 0 || event.value == event.id)
    {
        return;
    }

    const Known& by = doer(event.value);

    if (!isWeapon(by.objectClass))
    {
        if (destroyed)
        {
            end_ = DebriefingEnd::Blast;
            endClock_ = event.clock;
            by_ = by.object;
            byWeapon_ = 0;
            byWeaponClass_ = 0;
        }

        return;
    }

    byWeapon_ = by.object.kind;
    byWeaponClass_ = by.objectClass;
    by_ = by.line != kNo ? lines_[by.line].who : DebriefingObject{};
    byClock_ = event.clock;

    if (destroyed)
    {
        end_ = by_.player ? DebriefingEnd::OwnWeapon : DebriefingEnd::ShotDown;
        endClock_ = event.clock;
    }
}

void DebriefingSummary::hit(const DebriefingEvent& event, const FlightNotes::GroundHit* place)
{
    DebriefingObject object = objectOf(event);

    if (object.id == 0 && place != nullptr)
    {
        object.id = place->id;
    }

    const bool destroyed = (event.what & kDebriefDestroyed) != 0;

    if (object.player)
    {
        hitPlayer(event, destroyed);
    }

    const uint16_t at = victimOf(object, place);
    Known& by = doer(event.value);
    const bool byWeapon = event.value != 0 && isWeapon(by.objectClass);

    // What strikes the remains of a thing destroyed before did nothing.
    if (byWeapon && !by.didHit && (at == kNo || !victims_[at].destroyed))
    {
        by.didHit = true;

        if (by.weapon != kNo)
        {
            ++weapons_[by.weapon].hit;
        }
    }

    if (at == kNo)
    {
        return;
    }

    Victim& victim = victims_[at];

    victim.marked = victim.marked || (event.what & kDebriefMarked) != 0;

    if (victim.destroyed)
    {
        return; // an aircraft's own explosion after it met the ground, a building until its wreck stands there
    }

    victim.object.side = object.side; // a target mark may have given it one since
    victim.destroyed = destroyed;

    if (destroyed && byWeapon && by.weapon != kNo && !object.player)
    {
        weapons_[by.weapon].destroyed.add(object, named(object.id));
    }

    if (object.group == DebriefingGroup::Weapon && destroyed)
    {
        Known& stopped = released_[object.id];

        stopped.ended = true;

        if (stopped.line != kNo)
        {
            ++lines_[stopped.line].stopped;
        }
    }

    if (event.value == 0 || event.value == event.id)
    {
        if (destroyed && isAircraft(event.objectClass))
        {
            victim.destroyed = false;
            crashed(object, event.clock);
        }

        return;
    }

    if (by.line == kNo && isAircraft(by.objectClass))
    {
        // An aircraft destroyed before that takes something with it.
        by.line = addLine(event.clock, DebriefingLine::What::Crashed, by.object);
    }

    if (by.line != kNo)
    {
        hitOnLine(by.line, victim, destroyed);
    }
}

void DebriefingSummary::hitOnLine(uint16_t at, Victim& victim, bool destroyed)
{
    DebriefingLine& line = lines_[at];

    for (size_t i = 0; i < victim.lines.size(); ++i)
    {
        if (victim.lines[i] == at)
        {
            if (destroyed && !victim.destroyedBy[i])
            {
                victim.destroyedBy[i] = true;
                --line.damaged;
                ++line.destroyed;
            }

            return;
        }
    }

    victim.lines[victim.nextLine] = at;
    victim.destroyedBy[victim.nextLine] = destroyed;
    victim.nextLine = static_cast<uint8_t>((victim.nextLine + 1) % victim.lines.size());
    line.whom.add(victim.object, named(victim.object.id));
    ++(destroyed ? line.destroyed : line.damaged);
}

uint16_t DebriefingSummary::victimOf(const DebriefingObject& object, const FlightNotes::GroundHit* place)
{
    const auto put = [place](Victim& victim)
    {
        if (place != nullptr)
        {
            victim.x = place->x >> kPlaceShift;
            victim.z = place->z >> kPlaceShift;
            victim.placed = true;
        }
    };

    Known& own = known(object.id, object.group == DebriefingGroup::Weapon);

    if (object.id != 0 && own.victim != kNo)
    {
        put(victims_[own.victim]);
        return own.victim;
    }

    if (object.id == 0 && place != nullptr)
    {
        // One with an id has none any more while its destruction goes on (weapons.md "Hits").
        for (size_t i = 0; i < victimCount_; ++i)
        {
            const Victim& victim = victims_[i];

            if (victim.placed && victim.x == place->x >> kPlaceShift && victim.z == place->z >> kPlaceShift &&
                victim.object.kind == object.kind)
            {
                return static_cast<uint16_t>(i);
            }
        }
    }

    if (victimCount_ == victims_.size())
    {
        ++leftOut_;
        return kNo;
    }

    Victim& victim = victims_[victimCount_];

    victim = {};
    victim.object = object;
    put(victim);

    if (object.id != 0)
    {
        own.victim = static_cast<uint16_t>(victimCount_);
    }

    return static_cast<uint16_t>(victimCount_++);
}

void DebriefingSummary::readNotes(const FlightNotes& notes)
{
    DebriefingObject player;

    for (const Known& known : known_)
    {
        player = known.object.player ? known.object : player;
    }

    player.known = true;
    player.player = true;
    player.group = DebriefingGroup::Aircraft;

    bool flown = false;
    uint32_t landed = 0;
    uint32_t left = 0; // the ejection's clock

    for (size_t i = 0; i < notes.momentCount; ++i)
    {
        const FlightNotes::Moment& moment = notes.moments[i];
        using Happened = FlightNotes::Happened;

        flown = flown || moment.what != Happened::Ejected;
        landed = moment.what == Happened::Landed ? moment.clock : landed;

        if (moment.what == Happened::Ejected)
        {
            ejected_ = true;
            left = moment.clock;
        }

        addLine(moment.clock,
                moment.what == Happened::TookOff  ? DebriefingLine::What::TookOff
                : moment.what == Happened::Landed ? DebriefingLine::What::Landed
                                                  : DebriefingLine::What::Ejected,
                player);
    }

    // Left before anything destroyed the aircraft: that is how it ended for the pilot.
    if (ejected_ && (end_ == DebriefingEnd::Unknown || left + 2 < endClock_))
    {
        end_ = DebriefingEnd::Ejected;
        endClock_ = left;

        if (byClock_ > left)
        {
            byWeapon_ = 0;
            byWeaponClass_ = 0;
            by_ = {};
        }
    }

    if (end_ != DebriefingEnd::Unknown || notes.player == FlightNotes::Player::Lost)
    {
        return;
    }

    const bool stands = notes.player == FlightNotes::Player::OnTheGround;

    end_ = !stands ? DebriefingEnd::InTheAir : flown ? DebriefingEnd::Landed : DebriefingEnd::OnTheGround;
    endClock_ = stands ? landed : 0;
}

// Guided weapons that did nothing, let go by one at the same target soon after each other, are one line.
void DebriefingSummary::joinSalvos()
{
    size_t kept = 0;

    for (size_t i = 0; i < lineCount_; ++i)
    {
        const DebriefingLine& line = lines_[i];
        bool joined = isIdle(line);

        if (didNothing(line) && line.who.known && line.aimed.known)
        {
            for (size_t j = kept; j-- > 0 && !joined;)
            {
                DebriefingLine& before = lines_[j];

                if (line.clock - before.clock > kSalvo * 4)
                {
                    break; // (the lines come by their first launch)
                }

                if (didNothing(before) && before.who.id == line.who.id && before.weapon == line.weapon &&
                    before.aimed.known && before.aimed.id == line.aimed.id && before.aimed.kind == line.aimed.kind &&
                    line.clock - before.lastClock <= kSalvo)
                {
                    before.count += line.count;
                    before.stopped += line.stopped;
                    before.lastClock = line.lastClock;
                    joined = true;
                }
            }
        }

        if (!joined)
        {
            lines_[kept] = line;
            ++kept;
        }
    }

    lineCount_ = kept;
}

void DebriefingSummary::sortLines()
{
    // They are nearly so: only the notes' and another computer's come later than their time.
    for (size_t i = 1; i < lineCount_; ++i)
    {
        if (lines_[i - 1].clock <= lines_[i].clock)
        {
            continue;
        }

        const DebriefingLine line = lines_[i];
        size_t j = i;

        for (; j > 0 && lines_[j - 1].clock > line.clock; --j)
        {
            lines_[j] = lines_[j - 1];
        }

        lines_[j] = line;
    }
}

void DebriefingSummary::countLosses()
{
    for (size_t i = 0; i < victimCount_; ++i)
    {
        const Victim& victim = victims_[i];

        if (victim.object.group == DebriefingGroup::Weapon)
        {
            continue;
        }

        DebriefingLoss& loss = losses_[victim.object.side][static_cast<size_t>(victim.object.group)];

        ++(victim.destroyed ? loss.destroyed : loss.damaged);

        // Only a hit on the ground says in its event that it met a target; a ship's or a vehicle's is known by its id.
        bool marked = victim.marked;
        uint8_t side = victim.object.side;

        for (size_t j = 0; notes_ != nullptr && victim.object.id != 0 && j < notes_->markCount; ++j)
        {
            if (notes_->marks[j].id == victim.object.id)
            {
                marked = true;
                side = notes_->marks[j].side < kDebriefingSides ? notes_->marks[j].side : side;
            }
        }

        if (marked)
        {
            DebriefingLoss& markedLoss = markedLosses_[side];

            ++(victim.destroyed ? markedLoss.destroyed : markedLoss.damaged);
        }
    }

    for (size_t i = 0; notes_ != nullptr && i < notes_->markCount; ++i)
    {
        const uint8_t side = notes_->marks[i].side;

        ++marked_[side < kDebriefingSides ? side : 0];
    }
}

} // namespace reborn::data
