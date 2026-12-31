#include "net/Session.h"

#include "core/X86.h"
#include "sim/GroundObjects.h"
#include "sim/Hits.h"
#include "sim/RemoteAircraft.h"

namespace reborn::net
{

namespace x86 = core::x86;
using core::fixed::Vector3i;
using sim::SimObject;

// What a control item says: its kind follows the id 0xF000.
enum class ControlKind : uint8_t
{
    Quit = 0x0,
    Text = 0x1,
    Hello = 0x2,
    MissionStarts = 0x3,
    Head = 0x4,
    Weather = 0x5,
    Clock = 0x9,
    Skipped = 0xA,
    Running = 0xD,
    ObjectAsked = 0xF,
    Damage = 0x10,
    DamageAround = 0x11,
    Destroyed = 0x12,
    Runway = 0x13,
    StatesEnd = 0x14,
    StillObject = 0x15,
    TargetMark = 0x16,
    KnownSides = 0x17,
    Ping = 0x18,
    Pong = 0x19,
    // This program's own, which the original walks past.
    TakesGroup = 0x52, // a joiner: it takes its flight group from the host
    Group = 0x53,
    GroupWaypoint = 0x54,
};

namespace
{
// An item begins with a text of the original's: its length, then four bytes.
constexpr std::array<uint8_t, 6> kItemStart{0x04, 0x00, 0xD1, 0xD3, 0x32, 0x37};
constexpr size_t kLeastItem = kItemStart.size() + 1;
constexpr uint16_t kControlId = 0xF000;
constexpr uint16_t kQuitCode = 0x413;
constexpr std::string_view kHello = "SU27_12"; // the original's own word for itself

// The longest item: the start, the id and an aircraft's whole state; no control item is longer but the mission's head
// with its title and the flight group, each first in its packet.
constexpr size_t kMostItem = kItemStart.size() + sizeof(uint16_t) + ObjectStates::kMostBytes;

constexpr int32_t kMostLagSteps = 6;     // a new object flies on by at most this
constexpr int32_t kLagToPing = 300;      // ms
constexpr uint32_t kPingEvery = 1200;    // ms
constexpr int32_t kMostRoundTrip = 1000; // ms: a slower answer says nothing of the time
constexpr int32_t kMostSetBack = -500;   // ms at once
constexpr int32_t kMostSetOn = 500;
constexpr uint32_t kAskAgain = 500; // ms until an unknown object is asked for again
constexpr int32_t kSubSteps = 8;    // the flight-model steps of a step

constexpr uint32_t kFirstContacts = 0x20;  // steps after a player is fed
constexpr uint32_t kSecondContacts = 0xA0; // steps after those
constexpr uint8_t kSides = 7;
constexpr uint16_t kContactSame = 2; // the marks of an aircraft told to its own side, and to another
constexpr uint16_t kContactOther = 1;
constexpr uint16_t kContactTold = 8;

constexpr int32_t kMarkReach = 0xC80; // a target mark's object is within this of its place

constexpr uint8_t kTrailMissileColour = 0xF;

uint8_t slotOf(uint8_t player)
{
    return static_cast<uint8_t>(player & 0xF);
}

bool isItemStart(std::span<const uint8_t> bytes)
{
    for (size_t i = 0; i < kItemStart.size(); ++i)
    {
        if (bytes[i] != kItemStart[i])
        {
            return false;
        }
    }

    return true;
}

template <typename Record>
std::array<uint8_t, sizeof(Record)> bytesOf(const Record& record)
{
    return std::bit_cast<std::array<uint8_t, sizeof(Record)>>(record);
}

template <typename Record>
bool readRecord(ByteReader& in, Record& record)
{
    const std::span<const uint8_t> bytes = in.take(sizeof(Record));

    if (bytes.size() != sizeof(Record))
    {
        return false;
    }

    std::array<uint8_t, sizeof(Record)> copy{};

    for (size_t i = 0; i < bytes.size(); ++i)
    {
        copy[i] = bytes[i];
    }

    record = std::bit_cast<Record>(copy);

    return true;
}

void putText(ByteWriter& out, std::string_view text)
{
    out.put<uint16_t>(static_cast<uint16_t>(text.size()));

    for (const char letter : text)
    {
        out.put<uint8_t>(static_cast<uint8_t>(letter));
    }
}

// The objects a player tells whole to one who joins: the aircraft and the ground units, never the weapons in the air.
bool isToldWhole(const SimObject& object)
{
    if ((object.flags & sim::kObjectRemote) != 0)
    {
        return false;
    }

    const sim::GroundObject* const ground = object.groundObject();

    return (object.flags & sim::kObjectAircraft) != 0 ||
           (ground != nullptr && ground->isUnit() && ground->unitClass != sim::GroundClass::SamSite);
}

uint8_t ownerOf(uint16_t id)
{
    return static_cast<uint8_t>(id >> 12);
}
} // namespace

// ---- The start ----

void Session::reset()
{
    world_ = nullptr;
    states_.begin();
    stage_ = Stage::Closed;
    end_ = End::None;
    on_ = false;
    plays_ = false;
    running_ = false;
    isHost_ = false;
    missionHere_ = false;
    own_ = 0;
    reliable_.data.backTo(0);
    quick_.data.backTo(0);
    sender_ = 0;
    lagSteps_ = 0;
    lastPingMs_ = 0;
    lastClockSentMs_ = 0;
    lastSetMs_ = 0;
    lastStates_ = 0;
    helloAtMs_ = 0;
    said_ = false;
    ownFile_ = nullptr;
    mission_ = {};
    waypointsHere_ = 0;
    groupHere_ = false;
    restSize_ = 0;
    feeds_ = {};
    takesGroups_ = 0;
    fileTitle_ = {};
    otherGroup_ = {};
    hasOtherGroup_ = false;
    groundHitCount_ = 0;
    contactsAt_ = {};
    early_ = {};
    asked_ = {};
    nextAsked_ = 0;
}

void Session::host(Datagrams& datagrams, uint32_t nowMs)
{
    reset();
    nowMs_ = nowMs;
    transport_.host(datagrams, nowMs);
    isHost_ = true;
    on_ = true;
    stage_ = Stage::Hosting;
}

void Session::join(Datagrams& datagrams, const Address& address, const data::Mission* own, uint32_t nowMs)
{
    reset();
    nowMs_ = nowMs;
    ownFile_ = own;
    transport_.join(datagrams, address, nowMs);
    stage_ = Stage::Joining;
}

void Session::play(int32_t player)
{
    reset();
    plays_ = true;
    on_ = true;
    own_ = slotOf(static_cast<uint8_t>(player));
    isHost_ = own_ == 0;
    stage_ = isHost_ ? Stage::Hosting : Stage::MissionReady;
}

void Session::leave()
{
    if (stage_ == Stage::Closed)
    {
        return;
    }

    if (on_ && transport_.state() == Transport::State::Open)
    {
        control(true, ControlKind::Quit).put<uint16_t>(kQuitCode);
        sendAll();
    }

    transport_.leave();
    on_ = false;
    running_ = false;
    stage_ = Stage::Closed;

    // The world goes on alone (its flight's end is still written), whether this session lives on or not.
    if (world_ != nullptr && world_->network == this)
    {
        world_->network = nullptr;
        world_->objects.setNetwork(nullptr);
        world_->messages.setNetwork(nullptr);
    }
}

size_t Session::others() const
{
    size_t count = 0;

    for (uint8_t player = 0; player < kPlayers; ++player)
    {
        count += player != transport_.ownPlayer() && transport_.active(player) ? 1u : 0u;
    }

    return count;
}

bool Session::flies(uint8_t player) const
{
    return isHost_ && transport_.active(player) && feeds_[slotOf(player)] == Feed::Fed;
}

bool Session::otherPlayersGroup(const data::Mission& mission, data::MissionFlightGroup& group)
{
    data::MissionRecordCursor records = mission.records();
    data::MissionRecord record;

    while (records.next(record))
    {
        if (!record.is(data::MissionRecordType::FlightGroup))
        {
            continue;
        }

        const data::MissionFlightGroup read = record.flightGroup();

        if (read.group.type == 0 && read.group.pilots[0] == sim::FlightGroup::kPilotOtherPlayer)
        {
            group = read;
            return true;
        }
    }

    return false;
}

void Session::poll(uint32_t nowMs)
{
    nowMs_ = nowMs;

    if (isHost_ || plays_ || stage_ == Stage::Closed || stage_ == Stage::Ended || stage_ == Stage::MissionReady)
    {
        return;
    }

    receiveAll();

    if (stage_ == Stage::Joining && transport_.state() == Transport::State::Open)
    {
        if (!on_)
        {
            on_ = true;
            own_ = transport_.ownPlayer();
        }

        if (!said_ || nowMs_ - helloAtMs_ >= kHelloAgain)
        {
            // First what this program adds: the host knows it when it hears the hello.
            control(false, ControlKind::TakesGroup).put<uint8_t>(uint8_t{1});
            putText(control(false, ControlKind::Hello), kHello);
            said_ = true;
            helloAtMs_ = nowMs_;
        }
    }

    sendAll();
    transport_.repeat(nowMs_);

    if (transport_.state() == Transport::State::Lost)
    {
        hostGone(End::HostLost);
    }
}

void Session::begin(sim::World& world)
{
    world_ = &world;
    states_.begin();
    missionHere_ = true;
}

void Session::loaded(const data::Mission* file)
{
    if (isHost_)
    {
        fileTitle_ = file != nullptr ? file->title().substr(0, kMostTitle) : std::string_view{};
        hasOtherGroup_ = file != nullptr && otherPlayersGroup(*file, otherGroup_);
        running_ = true;
        stage_ = Stage::Flying;

        return;
    }

    stage_ = Stage::Loaded;

    // What came behind the word that the mission starts; a track being written begins with it.
    if (restSize_ != 0 && world_->recorder != nullptr)
    {
        std::array<uint8_t, sizeof(uint32_t) + kPacketBytes> bytes{};
        ByteWriter whole(bytes);

        whole.put<uint32_t>(simMs());
        whole.bytes(std::span<const uint8_t>(rest_).first(restSize_));
        record(0, std::span<const uint8_t>(bytes).first(whole.size()));
    }

    takeItems(std::span<const uint8_t>(rest_).first(restSize_), 0);
    restSize_ = 0;
}

// ---- What comes ----

uint32_t Session::simMs() const
{
    return world_ != nullptr ? static_cast<uint32_t>(world_->frameClock.timeMs) : 0u;
}

void Session::stepBegins()
{
    receiveAll();
    giveBackEarly();
}

void Session::receiveAll()
{
    if (plays_)
    {
        return;
    }

    while (stage_ != Stage::MissionReady && stage_ != Stage::Ended)
    {
        const std::optional<Transport::Received> received = transport_.receive(nowMs_);

        if (!received)
        {
            break;
        }

        record(received->from, received->packet.data());
        takePacket(received->packet.data(), received->from, simMs());
    }

    for (uint16_t gone = transport_.takeGone(); gone != 0; gone = static_cast<uint16_t>(gone & (gone - 1)))
    {
        const uint8_t player = static_cast<uint8_t>(std::countr_zero(gone));

        if (world_ != nullptr && world_->recorder != nullptr)
        {
            // Nobody said it, so the track could not know: as if the player had.
            std::array<uint8_t, 32> bytes{};
            ByteWriter quit(bytes);

            quit.put<uint32_t>(simMs());
            quit.bytes(kItemStart);
            quit.put<uint16_t>(kControlId);
            quit.put<uint8_t>(static_cast<uint8_t>(ControlKind::Quit));
            quit.put<uint16_t>(kQuitCode);
            record(player, std::span<const uint8_t>(bytes).first(quit.size()));
        }

        playerGone(player);
    }
}

void Session::record(uint8_t from, std::span<const uint8_t> bytes)
{
    if (world_ != nullptr && world_->recorder != nullptr && missionHere_)
    {
        world_->recorder->packet(from, simMs(), bytes);
    }
}

void Session::packetPlayed(int32_t sender, uint32_t timeMs, std::span<const uint8_t> bytes)
{
    takePacket(bytes, static_cast<uint8_t>(sender & 0xF), timeMs);
}

void Session::takePacket(std::span<const uint8_t> data, uint8_t from, uint32_t ownMs)
{
    ByteReader in(data);
    const uint32_t sentMs = in.get<uint32_t>();

    if (in.failed())
    {
        return;
    }

    sender_ = from;

    const int32_t lagMs = static_cast<int32_t>(ownMs - sentMs);

    lagSteps_ = x86::mul(lagMs, 16) / 1000;

    if (!isHost_ && running_ && (lagMs < -kLagToPing || lagMs > kLagToPing))
    {
        ping();
    }

    takeItems(data, in.at());
}

void Session::takeItems(std::span<const uint8_t> data, size_t at)
{
    while (data.size() - at >= kLeastItem)
    {
        const std::span<const uint8_t> here = data.subspan(at);

        if (!isItemStart(here))
        {
            ++at;
            continue;
        }

        at += kItemStart.size();

        ByteReader in(data.subspan(at));
        const uint16_t id = in.get<uint16_t>();

        if ((id & sim::ObjectList::kIdNumberMask) == 0)
        {
            takeControl(static_cast<ControlKind>(in.get<uint8_t>()), in);
        }
        else
        {
            takeObject(id, in);
        }

        // A broken item: the next start is looked for right behind this one's.
        at += in.failed() ? 0 : in.at();

        if (stage_ == Stage::MissionReady)
        {
            restSize_ = 0;

            for (const uint8_t byte : data.subspan(at))
            {
                if (restSize_ < rest_.size())
                {
                    rest_[restSize_++] = byte;
                }
            }

            return;
        }

        if (stage_ == Stage::Ended)
        {
            return;
        }
    }
}

void Session::takeControl(ControlKind kind, ByteReader& in)
{
    switch (kind)
    {
    case ControlKind::Quit:
        if (in.get<uint16_t>() == kQuitCode)
        {
            if (sender_ == 0)
            {
                hostGone(End::HostLeft);
            }
            else
            {
                playerGone(sender_);
            }
        }

        return;

    case ControlKind::Text:
        in.skip(in.get<uint16_t>());
        return;

    case ControlKind::TakesGroup:
        in.skip(1);
        takesGroups_ = static_cast<uint16_t>(takesGroups_ | (1u << slotOf(sender_)));

        return;

    case ControlKind::Hello:
        in.skip(in.get<uint16_t>());

        if (isHost_ && on_ && feeds_[slotOf(sender_)] == Feed::None)
        {
            feeds_[slotOf(sender_)] = Feed::Hello;
        }

        return;

    case ControlKind::MissionStarts:
    case ControlKind::Head:
    case ControlKind::Weather:
    case ControlKind::Group:
    case ControlKind::GroupWaypoint:
        takeMissionPart(kind, in);
        return;

    default:
        break;
    }

    if (world_ == nullptr || !missionHere_)
    {
        return;
    }

    sim::World& world = *world_;

    switch (kind)
    {
    case ControlKind::Clock:
    {
        const uint32_t ms = in.get<uint32_t>();

        if (!in.failed() && !isHost_ && !running_)
        {
            setTime(ms);
            world.clock = world.frameClock.steps;
        }

        return;
    }

    case ControlKind::Skipped:
        in.skip(2);
        return;

    case ControlKind::Running:
        running_ = true;

        if (stage_ == Stage::Loaded)
        {
            stage_ = Stage::Flying;
        }

        if (on_)
        {
            for (SimObject* object = world.objects.first(); object != nullptr; object = object->next())
            {
                if (isToldWhole(*object))
                {
                    object->changed = sim::kStateAll;
                }
            }
        }

        return;

    case ControlKind::ObjectAsked:
    {
        const uint16_t id = in.get<uint16_t>();
        SimObject* const object = world.objects.find(id);

        if (on_ && !in.failed() && object != nullptr && world.objects.isOwn(id))
        {
            object->changed = sim::kStateAll;
            putState(reliable_, kEveryone, true, *object);
        }

        return;
    }

    case ControlKind::Damage:
    {
        const uint16_t id = in.get<uint16_t>();
        const int16_t damage = in.get<int16_t>();
        const uint16_t fromId = in.get<uint16_t>();
        SimObject* const object = world.objects.find(id);

        if (!in.failed() && object != nullptr)
        {
            sim::damageObject(world, *object, damage, fromId);
        }

        return;
    }

    case ControlKind::DamageAround:
    {
        const int32_t x = in.get<int32_t>();
        const int32_t y = in.get<int32_t>();
        const Vector3i at{x, y, in.get<int32_t>()};
        data::Warhead warhead{};

        warhead.damage = in.get<int16_t>();
        warhead.radius = in.get<int16_t>();
        warhead.kind = in.get<int16_t>();

        const uint16_t fromId = in.get<uint16_t>();

        if (!in.failed())
        {
            sim::damageAround(world, at, warhead, fromId);
        }

        return;
    }

    case ControlKind::Destroyed:
        if (SimObject* const object = world.objects.find(in.get<uint16_t>());
            object != nullptr && !in.failed() && (object->flags & sim::kObjectRemote) != 0)
        {
            world.debrief(data::kDebriefExploded | data::kDebriefWithId, *object);
            world.objects.removeIfDead(*object);
        }

        return;

    case ControlKind::Runway:
    {
        const uint8_t slot = in.get<uint8_t>();
        const uint32_t busyUntil = in.get<uint32_t>();

        if (!in.failed() && slot < data::kAirfieldSlots)
        {
            world.airfields.holdRunway(slot, busyUntil, 0);
        }

        return;
    }

    case ControlKind::StillObject:
    {
        const uint16_t objectKind = in.get<uint16_t>();
        const int32_t x = in.get<int32_t>();
        const int32_t y = in.get<int32_t>();
        const Vector3i at{x, y, in.get<int32_t>()};
        const int16_t heading = in.get<int16_t>();
        const uint8_t side = in.get<uint8_t>();

        if (!in.failed() && objectKind != 0 && objectKind < world.game.kinds.size() && side < sim::kMostSides)
        {
            sim::addStillObject(world, objectKind, at, heading, side);
        }

        return;
    }

    case ControlKind::TargetMark:
    {
        const int32_t x = in.get<int32_t>();

        in.skip(sizeof(int32_t));

        const int32_t z = in.get<int32_t>();
        const uint8_t side = in.get<uint8_t>();

        if (!in.failed() && side < sim::kMostSides && world.groundStore != nullptr)
        {
            const sim::NearestGround nearest = sim::findNearestGround(world.groundStore->cells, world.game.kinds, z, x,
                                                                      kMarkReach, sim::kObjectTarget, 0);

            if (nearest.object != nullptr)
            {
                nearest.object->side = side;
                nearest.object->flags |= sim::kObjectMarked;

                if (world.debriefing != nullptr)
                {
                    world.debriefing->marked(*nearest.object);
                }
            }
        }

        return;
    }

    case ControlKind::KnownSides:
        takeContacts(in);
        return;

    case ControlKind::Ping:
        in.skip(sizeof(uint32_t));

        if (isHost_ && on_)
        {
            Outgoing answer;

            control(answer, sender_, false, ControlKind::Pong).put<uint32_t>(simMs());
            send(answer, sender_, false);
        }

        return;

    case ControlKind::Pong:
    {
        const uint32_t hostMs = in.get<uint32_t>();

        if (!isHost_ && !in.failed())
        {
            takePong(hostMs);
        }

        return;
    }

    default:
        // The states' end (no data), and what this program does not know.
        return;
    }
}

void Session::takeMissionPart(ControlKind kind, ByteReader& in)
{
    if (isHost_ || missionHere_ || stage_ != Stage::Joining)
    {
        return;
    }

    switch (kind)
    {
    case ControlKind::Head:
    {
        data::MissionHeadRecord head{};
        const bool whole = readRecord(in, head);
        const std::span<const uint8_t> text = in.take(in.get<uint16_t>());

        if (!whole || in.failed())
        {
            return;
        }

        mission_.head = head;

        size_t length = 0;

        while (length < text.size() && length < title_.size() && text[length] != 0)
        {
            title_[length] = static_cast<char>(text[length]);
            ++length;
        }

        mission_.title = {title_.data(), length};

        return;
    }

    case ControlKind::Weather:
        if (readRecord(in, weather_))
        {
            mission_.weather = &weather_;
        }

        return;

    case ControlKind::Group:
    {
        data::MissionFlightGroup group{};

        if (!readRecord(in, group.group))
        {
            return;
        }

        for (uint32_t& value : group.extra)
        {
            value = in.get<uint32_t>();
        }

        group.startWaypoint = in.get<uint16_t>();

        if (in.failed() || data::checkFlightGroup(group.group) != data::MissionError::None)
        {
            return;
        }

        if (group.startWaypoint >= data::Mission::kMaxWaypoints)
        {
            group.startWaypoint = 1;
        }

        group.route =
            std::span<const uint8_t>(route_).first(size_t{group.group.waypoints} * sizeof(data::WaypointRecord));
        mission_.group = group;
        groupHere_ = true;

        return;
    }

    case ControlKind::GroupWaypoint:
    {
        const uint8_t index = in.get<uint8_t>();
        const std::span<const uint8_t> bytes = in.take(sizeof(data::WaypointRecord));

        if (in.failed() || index >= data::Mission::kMaxWaypoints)
        {
            return;
        }

        for (size_t i = 0; i < bytes.size(); ++i)
        {
            route_[index * sizeof(data::WaypointRecord) + i] = bytes[i];
        }

        waypointsHere_ |= 1u << index;

        return;
    }

    case ControlKind::MissionStarts:
        missionStarts();
        return;

    default:
        return;
    }
}

void Session::missionStarts()
{
    // The group the host sent, or that of this player's own file of the mission.
    const uint8_t waypoints = mission_.group.group.waypoints;
    const uint32_t wanted = waypoints >= 32 ? 0xFFFFFFFFu : (1u << waypoints) - 1;
    bool found = groupHere_ && (waypointsHere_ & wanted) == wanted;

    if (!found && ownFile_ != nullptr)
    {
        found = otherPlayersGroup(*ownFile_, mission_.group);
    }

    if (!found)
    {
        hostGone(End::NoPlace);
        return;
    }

    mission_.group.group.pilots[0] = sim::FlightGroup::kPilotPlayer;
    mission_.group.group.number = static_cast<uint8_t>(sim::FlightGroup::kJoinedNumber | (ownPlayer() & 0xF));
    mission_.head.playerSide = mission_.group.group.side;
    stage_ = Stage::MissionReady;
}

void Session::takeObject(uint16_t id, ByteReader& in)
{
    if (world_ == nullptr || !missionHere_)
    {
        return;
    }

    sim::World& world = *world_;

    if (ownerOf(id) != sender_)
    {
        // A message, taken only by the object's own computer.
        sim::Message message;

        message.to = id;
        message.from = in.get<uint16_t>();
        message.kind = in.get<int16_t>();
        message.arg = in.get<int16_t>();

        if (!in.failed() && world.objects.isOwn(id))
        {
            world.messages.queue(message);
        }

        return;
    }

    if (world.objects.isOwn(id))
    {
        return;
    }

    if (SimObject* const object = world.objects.find(id))
    {
        if ((object->flags & sim::kObjectRemote) != 0 &&
            ObjectStates::read(world, *object, in, lagSteps_) == ObjectStates::Read::Gone)
        {
            world.objects.removeIfDead(*object);
        }

        return;
    }

    newObject(id, in);
}

void Session::newObject(uint16_t id, ByteReader& in)
{
    sim::World& world = *world_;
    ByteReader ahead = in;
    const uint8_t parts = ahead.get<uint8_t>();

    if (parts != sim::kStateAll)
    {
        if (parts != 0 && !ahead.failed())
        {
            askFor(id);
        }

        return;
    }

    SimObject* const object = ObjectStates::make(world, in, lagSteps_);

    if (object == nullptr)
    {
        return;
    }

    object->flags |= sim::kObjectAlive;

    if (sim::GroundObject* const ground = object->groundObject();
        ground != nullptr && (object->flags & sim::kObjectOnGround) != 0 && world.groundStore != nullptr)
    {
        sim::updateCell(world, *ground);
    }

    world.objects.addWithId(*object, id);

    if (object->isMissile())
    {
        if (sim::Trail* const trail = world.newTrail())
        {
            trail->make(world, object, kTrailMissileColour, 0, 0, sim::kTrailMissile | sim::kTrailShort);
            world.objects.add(*trail);
        }
    }

    // On by the steps it took to come; one that came before its time here waits.
    int32_t steps = running_ || world.sendStatesNow ? lagSteps_ : 0;

    if (steps < -kMostLagSteps || steps > kMostLagSteps)
    {
        steps = 0;
    }

    if (steps < 0)
    {
        for (Early& early : early_)
        {
            if (early.id == 0)
            {
                early = {id, world.clock + static_cast<uint32_t>(-steps)};
                object->flags &= ~uint32_t{sim::kObjectSteps | sim::kObjectFlightModel};

                break;
            }
        }

        return;
    }

    for (; steps > 0; --steps)
    {
        if ((object->flags & sim::kObjectSteps) != 0)
        {
            object->step(world);
        }

        for (int32_t i = 0; i < kSubSteps && (object->flags & sim::kObjectFlightModel) != 0; ++i)
        {
            object->flightModelStep(world);
        }
    }
}

void Session::giveBackEarly()
{
    for (Early& early : early_)
    {
        if (early.id != 0 && static_cast<int32_t>(world_->clock - early.until) >= 0)
        {
            if (SimObject* const object = world_->objects.find(early.id))
            {
                object->flags |= sim::kObjectSteps | sim::kObjectFlightModel;
            }

            early = {};
        }
    }
}

void Session::askFor(uint16_t id)
{
    if (!on_ || !running_)
    {
        return;
    }

    for (Asked& asked : asked_)
    {
        if (asked.id == id)
        {
            if (nowMs_ - asked.atMs < kAskAgain)
            {
                return;
            }

            asked = {};
        }
    }

    asked_[nextAsked_] = {id, nowMs_};
    nextAsked_ = (nextAsked_ + 1) % asked_.size();
    control(true, ControlKind::ObjectAsked).put<uint16_t>(id);
}

void Session::takeContacts(ByteReader& in)
{
    const uint16_t id = in.get<uint16_t>();
    const uint8_t sides = in.get<uint8_t>();
    SimObject* const object = in.failed() ? nullptr : world_->objects.find(id);

    if (object == nullptr)
    {
        return;
    }

    for (uint8_t side = 0; side < kSides; ++side)
    {
        if (((sides >> side) & 1) == 0)
        {
            continue;
        }

        uint16_t marks = kContactTold;

        if ((object->flags & sim::kObjectAircraft) != 0)
        {
            marks = static_cast<uint16_t>(marks | (object->side == side ? kContactSame : kContactOther));
        }

        world_->contacts.forSide(*world_, static_cast<uint8_t>(side | sim::SideContacts::kRefreshed))
            .report(*world_, *object, marks);
    }
}

// ---- The time ----

void Session::setTime(int64_t ms)
{
    world_->frameClock.setMs(ms);
}

void Session::ping()
{
    const uint32_t ms = simMs();

    if (!on_ || ms - lastPingMs_ < kPingEvery)
    {
        return;
    }

    lastPingMs_ = ms;

    Outgoing out;

    control(out, 0, false, ControlKind::Ping).put<uint32_t>(ms);
    send(out, 0, false);
}

void Session::takePong(uint32_t hostMs)
{
    if (plays_ || nowMs_ - lastSetMs_ < kPingEvery)
    {
        return;
    }

    lastSetMs_ = nowMs_;

    const uint32_t ms = simMs();
    const int32_t roundTrip = static_cast<int32_t>(ms - lastPingMs_);

    if (roundTrip > kMostRoundTrip)
    {
        return;
    }

    int32_t change = static_cast<int32_t>(hostMs - ms) + (roundTrip >> 1);

    change = change < kMostSetBack ? kMostSetBack : (change > kMostSetOn ? kMostSetOn : change);
    setTime(world_->frameClock.timeMs + change);
}

// ---- Who goes ----

void Session::playerGone(uint8_t player)
{
    if (player == 0 && !isHost_)
    {
        hostGone(End::HostLost);
        return;
    }

    feeds_[slotOf(player)] = Feed::None;
    takesGroups_ = static_cast<uint16_t>(takesGroups_ & ~(1u << slotOf(player)));

    if (world_ == nullptr)
    {
        return;
    }

    // Its aircraft goes; what it had in the air and on the ground is this world's own from now on.
    for (SimObject* object = world_->objects.first(); object != nullptr; object = object->next())
    {
        if ((object->flags & sim::kObjectRemote) == 0 || ownerOf(object->id) != player)
        {
            continue;
        }

        object->flags &= ~uint32_t{sim::kObjectRemote | sim::kObjectNotRemovable};

        if (object->remoteAircraft() != nullptr)
        {
            object->flags &= ~uint32_t{sim::kObjectTarget | sim::kObjectAlive};
        }
    }
}

void Session::hostGone(End end)
{
    if (stage_ == Stage::Ended)
    {
        return;
    }

    end_ = end;

    if (world_ != nullptr && running_)
    {
        world_->flightEnd = sim::kFlightOtherQuit;
    }

    stage_ = Stage::Ended;
}

// ---- What goes out ----

ByteWriter& Session::item(Outgoing& out, uint8_t to, bool reliable, uint16_t id)
{
    if (out.data.size() != 0 && out.data.left() < kMostItem)
    {
        send(out, to, reliable);
    }

    if (out.data.size() == 0)
    {
        out.data.put<uint32_t>(simMs());
    }

    out.data.bytes(kItemStart);
    out.data.put<uint16_t>(id);

    return out.data;
}

ByteWriter& Session::control(Outgoing& out, uint8_t to, bool reliable, ControlKind kind)
{
    ByteWriter& data = item(out, to, reliable, kControlId);

    data.put<uint8_t>(static_cast<uint8_t>(kind));

    return data;
}

ByteWriter& Session::control(bool reliable, ControlKind kind)
{
    return control(reliable ? reliable_ : quick_, kEveryone, reliable, kind);
}

void Session::send(Outgoing& out, uint8_t to, bool reliable)
{
    if (out.data.size() != 0)
    {
        if (!plays_)
        {
            out.packet.size = static_cast<uint16_t>(sizeof(PacketHead) + out.data.size());
            transport_.send(out.packet, to, reliable, nowMs_);
        }

        out.data.backTo(0);
    }
}

void Session::sendAll()
{
    send(reliable_, kEveryone, true);
    send(quick_, kEveryone, false);
}

void Session::putState(Outgoing& out, uint8_t to, bool reliable, SimObject& object)
{
    states_.write(*world_, object, item(out, to, reliable, object.id));
}

void Session::frameEnds()
{
    sim::World& world = *world_;

    if (isHost_)
    {
        for (uint8_t player = 1; player < kPlayers; ++player)
        {
            if (!transport_.active(player))
            {
                feeds_[player] = Feed::None;
            }
            else if (feeds_[player] != Feed::None && feeds_[player] != Feed::Fed)
            {
                feed(player);
            }
        }

        for (uint32_t& at : contactsAt_)
        {
            if (at != 0 && static_cast<int32_t>(world.clock - at) >= 0)
            {
                at = 0;
                sendContacts();
            }
        }
    }

    // Every second step, or at once when the steps have something the others must know.
    const bool now = world.sendStatesNow;

    if (now || (world.clock != lastStates_ && world.clock != lastStates_ + 1))
    {
        for (SimObject* object = world.objects.first(); object != nullptr; object = object->next())
        {
            if (object->changed != 0 && (object->flags & sim::kObjectRemote) == 0)
            {
                putState(now ? reliable_ : quick_, kEveryone, now, *object);
            }
        }

        lastStates_ = world.clock;
        control(false, ControlKind::StatesEnd);
    }

    sendAll();

    if (!plays_)
    {
        transport_.repeat(nowMs_);
    }

    world.sendStatesNow = false;

    if (transport_.state() == Transport::State::Lost)
    {
        hostGone(End::HostLost);
    }
}

void Session::objectAdded(SimObject& object)
{
    if (world_ == nullptr)
    {
        return;
    }

    // A shell or an effect not come is no loss.
    const sim::Weapon* const weapon = object.weapon();
    const bool brief = object.effect() != nullptr || (weapon != nullptr && weapon->shell() != nullptr);

    putState(brief ? quick_ : reliable_, kEveryone, !brief, object);
}

void Session::objectRemoved(const SimObject& object)
{
    item(reliable_, kEveryone, true, object.id).put<uint8_t>(uint8_t{0});
}

void Session::sendMessage(const sim::Message& message)
{
    const auto put = [&](ByteWriter& out)
    {
        out.put<uint16_t>(message.from);
        out.put<int16_t>(message.kind);
        out.put<int16_t>(message.arg);
    };

    put(item(reliable_, kEveryone, true, message.to));

    // The original sends those of a lock and of a weapon on its way twice, the second time without waiting.
    if ((message.kind >= 1 && message.kind <= 4) || message.kind == 8)
    {
        put(item(quick_, kEveryone, false, message.to));
    }
}

void Session::wentOff(const SimObject& source)
{
    control(true, ControlKind::Destroyed).put<uint16_t>(source.id);
}

void Session::damaged(const SimObject& object, int16_t damage, uint16_t fromId)
{
    ByteWriter& out = control(true, ControlKind::Damage);

    out.put<uint16_t>(object.id);
    out.put<int16_t>(damage);
    out.put<uint16_t>(fromId);
}

void Session::putGroundHit(ByteWriter& out, const GroundHit& hit)
{
    out.put<int32_t>(hit.at.x);
    out.put<int32_t>(hit.at.y);
    out.put<int32_t>(hit.at.z);
    out.put<int16_t>(hit.damage);
    out.put<int16_t>(hit.radius);
    out.put<int16_t>(hit.kind);
    out.put<uint16_t>(hit.fromId);
}

void Session::damagedAround(const Vector3i& at, const data::Warhead& warhead, uint16_t fromId)
{
    putGroundHit(control(true, ControlKind::DamageAround), {at, warhead.damage, warhead.radius, warhead.kind, fromId});
}

void Session::groundHit(const Vector3i& at, const data::Warhead& warhead, uint16_t fromId)
{
    if (groundHitCount_ < groundHits_.size())
    {
        groundHits_[groundHitCount_++] = {at, warhead.damage, warhead.radius, warhead.kind, fromId};
    }
}

void Session::runwayTaken(size_t slot, int32_t busyUntil)
{
    ByteWriter& out = control(true, ControlKind::Runway);

    out.put<uint8_t>(static_cast<uint8_t>(slot));
    out.put<int32_t>(busyUntil);
}

void Session::targetMarked(const SimObject& object)
{
    ByteWriter& out = control(true, ControlKind::TargetMark);

    out.put<int32_t>(object.pose.position.x);
    out.put<int32_t>(object.pose.position.y);
    out.put<int32_t>(object.pose.position.z);
    out.put<uint8_t>(object.side);
}

void Session::knownSidesChanged(const SimObject& object)
{
    ByteWriter& out = control(true, ControlKind::KnownSides);

    out.put<uint16_t>(object.id);
    out.put<uint8_t>(object.reportedTo);
}

void Session::sendContacts()
{
    for (const SimObject* object = world_->objects.first(); object != nullptr; object = object->next())
    {
        if (object->reportedTo != 0)
        {
            knownSidesChanged(*object);
        }
    }
}

// ---- The host feeds a player that joins ----

void Session::feed(uint8_t player)
{
    Feed& state = feeds_[slotOf(player)];
    const auto done = [this, player] { return transport_.waiting(player) == 0; };

    if (state == Feed::Hello)
    {
        feedHead(player);
        state = Feed::Head;
    }

    if (state == Feed::Head && done())
    {
        Outgoing out;

        control(out, player, true, ControlKind::MissionStarts);
        send(out, player, true);
        state = Feed::Start;
    }

    if (state == Feed::Start && done())
    {
        feedObjects(player);
        state = Feed::Objects;
    }

    if (state == Feed::Objects && done())
    {
        Outgoing out;

        control(out, player, true, ControlKind::Clock).put<uint32_t>(simMs());
        control(out, player, true, ControlKind::Running);
        send(out, player, true);
        contactsAt_ = {world_->clock + kFirstContacts, world_->clock + kFirstContacts + kSecondContacts};
        state = Feed::Fed;
    }
}

void Session::feedHead(uint8_t player)
{
    Outgoing out;
    data::MissionHeadRecord head = world_->head;

    head.clock = world_->clock;

    ByteWriter& first = control(out, player, true, ControlKind::Head);

    first.bytes(bytesOf(head));
    putText(first, fileTitle_);
    control(out, player, true, ControlKind::Weather).bytes(bytesOf(world_->atmosphere));

    if (hasOtherGroup_ && ((takesGroups_ >> player) & 1) != 0)
    {
        ByteWriter& group = control(out, player, true, ControlKind::Group);

        group.bytes(bytesOf(otherGroup_.group));

        for (const uint32_t value : otherGroup_.extra)
        {
            group.put<uint32_t>(value);
        }

        group.put<uint16_t>(otherGroup_.startWaypoint);

        for (uint8_t i = 0; i < otherGroup_.group.waypoints; ++i)
        {
            ByteWriter& waypoint = control(out, player, true, ControlKind::GroupWaypoint);

            waypoint.put<uint8_t>(i);
            waypoint.bytes(
                otherGroup_.route.subspan(size_t{i} * sizeof(data::WaypointRecord), sizeof(data::WaypointRecord)));
        }
    }

    send(out, player, true);
}

void Session::feedObjects(uint8_t player)
{
    sim::World& world = *world_;
    Outgoing out;

    for (const SimObject* object = world.objects.firstStill(); object != nullptr; object = object->next())
    {
        const sim::GroundObject* const ground = object->groundObject();
        ByteWriter& still = control(out, player, true, ControlKind::StillObject);

        still.put<int16_t>(static_cast<int16_t>(object->kind));
        still.put<int32_t>(object->pose.position.x);
        still.put<int32_t>(object->pose.position.y);
        still.put<int32_t>(object->pose.position.z);
        still.put<int16_t>(static_cast<int16_t>(ground != nullptr ? ground->heading : 0));
        still.put<uint8_t>(object->side);
    }

    for (size_t i = 0; i < groundHitCount_; ++i)
    {
        putGroundHit(control(out, player, true, ControlKind::DamageAround), groundHits_[i]);
    }

    for (SimObject* object = world.objects.first(); object != nullptr; object = object->next())
    {
        if (isToldWhole(*object))
        {
            object->changed = sim::kStateAll;
            putState(out, player, true, *object);

            if ((object->flags & sim::kObjectAircraft) != 0)
            {
                // The others may not know yet what this state told of what changed.
                object->changed |= sim::kStateEcm | sim::kStateSwitches | sim::kStateStations;
            }
        }
    }

    send(out, player, true);
}

} // namespace reborn::net
