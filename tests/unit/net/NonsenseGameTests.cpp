// Packets with a right head and a right sum whose content has no sense (.claude/docs/network.md "Tests"): two flights
// of the game's own missions in one program, their packets spoiled on the way and mixed with made up items, in every
// stage of a session. Nothing may be read or written out of its place, no step may last, no list may lose its end.
//
// REBORN_NONSENSE_ROUNDS and REBORN_NONSENSE_FIRST in the environment: more rounds, from another one (a round's number
// is its generator's seed).
#define _CRT_SECURE_NO_WARNINGS // std::fopen, std::getenv, as the other platforms have them
#include "scene/FrameSnapshot.h"
#include "scene/OverlayData.h"
#include "scene/Scene.h"
#include "sim/Keys.h"
#include "unit/net/TwoFlights.h"

#include <chrono>
#include <limits>
#include <type_traits>

using namespace reborn;
using namespace reborn::net;
using namespace reborn::test::flights;

namespace
{
constexpr std::array<uint8_t, 6> kStart{0x04, 0x00, 0xD1, 0xD3, 0x32, 0x37}; // of an item
constexpr size_t kHead = sizeof(PacketHead);

class Nonsense final : public test::MadeNetwork::OnTheWay
{
public:
    explicit Nonsense(uint32_t seed) : random_(seed * 2654435761u + 1) {}

    uint32_t dataOf256 = 0;   // of the packets of the sessions
    uint32_t othersOf256 = 0; // of the tables, the askings in and the leavings
    // The world at each address: its objects' ids make some of what is made up have an effect.
    std::map<uint8_t, const World*> worlds;
    uint32_t spoiled = 0;

    void pass(const Address& to, std::array<uint8_t, kPacketBytes>& bytes, size_t& size) override
    {
        const std::optional<PacketHead> head = openPacket(std::span(bytes).first(size));

        if (!head || head->kind == PacketKind::Ack || !chance(head->kind == PacketKind::Data ? dataOf256 : othersOf256))
        {
            return;
        }

        ++spoiled;
        data_.assign(bytes.begin() + kHead, bytes.begin() + static_cast<std::ptrdiff_t>(size));
        world_ = nullptr;

        if (const auto at = worlds.find(to.ip[3]); at != worlds.end())
        {
            world_ = at->second;
        }

        sender_ = to.ip[3] == 10 ? uint8_t{1} : uint8_t{0};

        for (uint32_t i = below(3) + 1; i > 0; --i)
        {
            head->kind == PacketKind::Data ? spoilData() : oddSomewhere(0, data_.size());
        }

        data_.resize(std::min(data_.size(), kPacketBytes - kHead));

        Packet packet;

        std::copy(data_.begin(), data_.end(), packet.dataRoom().begin());
        packet.size = static_cast<uint16_t>(kHead + data_.size());
        packet.close(head->kind, head->reliable == 1, head->number);
        bytes = packet.bytes;
        size = packet.size;
    }

    uint32_t below(uint32_t count)
    {
        random_ ^= random_ << 13;
        random_ ^= random_ >> 17;
        random_ ^= random_ << 5;

        return count == 0 ? 0 : (random_ >> 4) % count;
    }

    bool chance(uint32_t of256)
    {
        return below(256) < of256;
    }

private:
    // A value at an edge, or any.
    uint32_t odd()
    {
        static constexpr std::array<uint32_t, 22> kEdges{
            0,     1,     2,      7,      8,      0xF,     0x10,       0x7F,       0x80,       0xFF,       0x100,
            0x1FF, 0x200, 0x7FFF, 0x8000, 0xFFFF, 0x10000, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0xFFFFFF80, 0xFFFF8000};

        return chance(160) ? kEdges[below(static_cast<uint32_t>(kEdges.size()))] : any();
    }

    uint32_t any()
    {
        return below(0x10000) << 16 | below(0x10000);
    }

    // Mostly a value the game could send, else an odd one.
    uint32_t mostly(uint32_t usual)
    {
        return chance(208) ? usual : odd();
    }

    template <typename T>
    void put(uint32_t value)
    {
        for (size_t i = 0; i < sizeof(T); ++i)
        {
            data_.push_back(static_cast<uint8_t>(value >> (8 * i)));
        }
    }

    void put8(uint32_t value)
    {
        put<uint8_t>(value);
    }

    void put16(uint32_t value)
    {
        put<uint16_t>(value);
    }

    void put32(uint32_t value)
    {
        put<uint32_t>(value);
    }

    void oddSomewhere(size_t from, size_t to)
    {
        const size_t width = size_t{1} << below(3);

        if (from + width > to)
        {
            return;
        }

        const size_t at = from + below(static_cast<uint32_t>(to - from - width + 1));
        const uint32_t value = odd();

        for (size_t i = 0; i < width; ++i)
        {
            data_[at + i] = static_cast<uint8_t>(value >> (8 * i));
        }
    }

    void spoilData()
    {
        switch (below(8))
        {
        case 0:
        case 1:
        {
            // An item's own bytes.
            std::vector<size_t> starts;

            for (size_t at = 0; at + kStart.size() < data_.size(); ++at)
            {
                if (std::equal(kStart.begin(), kStart.end(), data_.begin() + static_cast<std::ptrdiff_t>(at)))
                {
                    starts.push_back(at + kStart.size());
                }
            }

            if (!starts.empty())
            {
                const size_t from = starts[below(static_cast<uint32_t>(starts.size()))];

                oddSomewhere(from, std::min(from + 60, data_.size()));
            }

            return;
        }

        case 2:
            oddSomewhere(0, data_.size());
            return;

        case 3:
            oddSomewhere(0, std::min<size_t>(4, data_.size())); // the time it was sent at
            return;

        case 4:
            data_.resize(below(static_cast<uint32_t>(data_.size() + 1)));
            return;

        case 5:
            data_.resize(std::min<size_t>(4, data_.size()));
            [[fallthrough]];

        default:
            for (uint32_t i = below(5) + 1; i > 0; --i)
            {
                const size_t before = data_.size();

                item();

                if (data_.size() > kPacketBytes - kHead)
                {
                    data_.resize(before);
                }
            }

            return;
        }
    }

    // ---- What is made up ----

    const SimObject* anyObject(bool remote)
    {
        const SimObject* chosen = nullptr;
        uint32_t count = 0;

        for (const SimObject* object = world_ != nullptr ? world_->objects.first() : nullptr; object != nullptr;
             object = object->next())
        {
            if (((object->flags & sim::kObjectRemote) != 0) == remote && below(++count) == 0)
            {
                chosen = object;
            }
        }

        return chosen;
    }

    uint32_t idOf(bool remote)
    {
        const SimObject* const object = anyObject(remote);

        return object != nullptr && chance(200) ? object->id : (chance(200) ? newId() : odd());
    }

    uint32_t newId()
    {
        return uint32_t{sender_} << 12 | (below(0xFFF) + 1);
    }

    uint32_t near(int32_t core::fixed::Vector3i::* axis, uint32_t reach)
    {
        const int32_t at = world_ != nullptr ? world_->player.pose.position.*axis : 0;

        return mostly(static_cast<uint32_t>(at) + below(2 * reach) - reach);
    }

    void place(uint32_t reach)
    {
        put32(near(&core::fixed::Vector3i::x, reach));
        put32(near(&core::fixed::Vector3i::y, reach / 8));
        put32(near(&core::fixed::Vector3i::z, reach));
    }

    void some16(size_t count, uint32_t reach)
    {
        for (size_t i = 0; i < count; ++i)
        {
            put16(mostly(below(2 * reach) - reach));
        }
    }

    void item()
    {
        data_.insert(data_.end(), kStart.begin(), kStart.end());

        const uint32_t what = below(10);

        if (what < 5)
        {
            state();
        }
        else if (what < 7)
        {
            // A message to an object of the receiver.
            put16(idOf(false));
            put16(chance(128) ? idOf(true) : idOf(false));
            put16(mostly(below(0x16)));
            put16(chance(128) ? idOf(chance(128)) : odd());
        }
        else
        {
            control();
        }
    }

    void state()
    {
        const bool whole = chance(150);
        const SimObject* const known = whole ? nullptr : anyObject(true);

        put16(known != nullptr ? known->id : newId());

        const uint32_t parts = whole ? 0xFF : (chance(200) ? below(256) : 1u << below(8));

        put8(parts);

        static constexpr std::array<uint8_t, 14> kClasses{0x05, 0x06, 0x07, 0x07, 0x08, 0x08, 0x0F,
                                                          0x0F, 0x10, 0x10, 0x16, 0x17, 0x09, 0x13};
        const uint32_t objectClass = mostly(kClasses[below(static_cast<uint32_t>(kClasses.size()))]);

        if ((parts & 1) != 0)
        {
            const SimObject* const like = anyObject(chance(128));

            put8(objectClass);
            put32(mostly(like != nullptr ? like->kind : below(0x200)));
            put8(mostly(below(4)));
            put32(mostly(below(300)));
            put32(like != nullptr && chance(150) ? like->flags : any());
        }

        if ((parts & 4) != 0)
        {
            place(chance(128) ? 2000 : 200000);
            some16(3, 1200);
            some16(3, 0x8000);
        }

        if ((parts & 2) != 0)
        {
            put8(mostly(below(4)));
            put8(mostly(below(16)));
        }

        if (whole)
        {
            wholeOf(objectClass);
        }
        else
        {
            for (uint32_t i = below(24); i > 0; --i)
            {
                put16(odd());
            }
        }
    }

    uint32_t weapon()
    {
        return mostly(below(40) + 1);
    }

    void collision()
    {
        put8(odd());
        put16(mostly(below(32)));
    }

    // What the class adds to a whole state.
    void wholeOf(uint32_t objectClass)
    {
        const uint32_t clock = world_ != nullptr ? world_->clock : 0;

        switch (objectClass)
        {
        case 0x05:
        case 0x06:
        {
            put32(mostly(clock));
            put8(odd());
            put8(mostly(below(14)));

            const uint32_t name = chance(200) ? below(11) : below(80);

            put16(mostly(name));

            for (uint32_t i = 0; i < name; ++i)
            {
                put8(chance(128) ? 'A' + below(26) : odd());
            }

            put8(odd());
            put8(odd());

            const uint32_t stations = mostly(0x0FFF);

            put16(stations);

            for (uint32_t i = 0; i < 12; ++i)
            {
                put8(weapon());
                put16(mostly(below(6)));
            }

            return;
        }

        case 0x07:
            put32(mostly(clock));
            put16(idOf(chance(128)));
            collision();
            put32(odd());
            put32(idOf(chance(128)));
            put8(weapon());
            put8(odd());
            some16(3, 0x200);
            put32(idOf(chance(100)));
            put32(near(&core::fixed::Vector3i::z, 20000));

            return;

        case 0x08:
            put32(mostly(clock));
            some16(2, 0x4000);
            put16(idOf(chance(128)));
            put32(odd());
            put32(near(&core::fixed::Vector3i::x, 20000));
            put32(near(&core::fixed::Vector3i::z, 20000));
            collision();
            put8(weapon());
            put8(odd());
            some16(3, 0x100);

            return;

        case 0x0F:
            put32(odd());
            put32(mostly(clock));
            put32(mostly(below(64)));
            put8(weapon());
            collision();
            put16(idOf(chance(128)));

            return;

        case 0x10:
        case 0x16:
            put32(mostly(clock));
            some16(4, 0x80);

            for (int i = 0; i < 3; ++i)
            {
                put32(odd());
            }

            return;

        case 0x17:
            put32(mostly(clock));
            return;

        default:
            put8(mostly(below(60)));
            return;
        }
    }

    template <typename Record>
    void record(const Record& usual)
    {
        const size_t from = data_.size();
        const auto bytes = std::bit_cast<std::array<uint8_t, sizeof(Record)>>(usual);

        data_.insert(data_.end(), bytes.begin(), bytes.end());

        for (uint32_t i = below(4); i > 0; --i)
        {
            oddSomewhere(from, data_.size());
        }
    }

    void control()
    {
        put16(uint32_t{chance(200) ? 0xFu : below(16)} << 12);

        static constexpr std::array<uint8_t, 24> kKinds{0x01, 0x02, 0x03, 0x04, 0x05, 0x09, 0x0A, 0x0D,
                                                        0x0F, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16,
                                                        0x17, 0x18, 0x19, 0x52, 0x53, 0x54, 0x11, 0x15};
        const uint32_t kind = mostly(kKinds[below(static_cast<uint32_t>(kKinds.size()))]);

        put8(kind);

        switch (kind)
        {
        case 0x01:
        case 0x02:
            put16(odd());
            return;

        case 0x04:
        {
            data::MissionHeadRecord head{};

            head.clock = 691200;
            head.stamp = any();
            head.playerSide = 1;
            head.maxSkill = 3;
            record(head);

            const uint32_t title = below(100);

            put16(mostly(title));

            for (uint32_t i = 0; i < title; ++i)
            {
                put8(chance(200) ? ' ' + below(90) : odd());
            }

            return;
        }

        case 0x05:
        {
            data::WeatherRecord weather{};

            weather.density = 0x4000;
            weather.soundSpeed = 340;
            weather.fuelScale = 0x4000;
            weather.thrustScale = 0x4000;
            weather.clouds = 1;
            record(weather);

            return;
        }

        case 0x53:
        {
            data::FlightGroupRecord group{};

            group.side = 1;
            group.waypoints = static_cast<uint8_t>(below(5));
            group.pilots[0] = 5;
            record(group);

            for (int i = 0; i < 12; ++i)
            {
                put32(chance(128) ? 0 : odd());
            }

            put16(mostly(below(4)));

            return;
        }

        case 0x54:
        {
            put8(mostly(below(4)));

            data::WaypointRecord point{};

            point.x = 0x100000;
            point.y = 0x8000;
            point.z = 0x100000;
            point.speed = 600;
            record(point);

            return;
        }

        case 0x09:
        case 0x18:
        case 0x19:
            put32(odd());
            return;

        case 0x0F:
        case 0x12:
            put16(idOf(chance(128)));
            return;

        case 0x10:
            put16(idOf(chance(128)));
            put16(chance(200) ? below(5) : odd());
            put16(idOf(chance(128)));

            return;

        case 0x11:
            place(20000);
            put16(mostly(below(200)));
            put16(mostly(below(200)));
            put16(mostly(below(4)));
            put16(idOf(chance(128)));

            return;

        case 0x13:
            put8(mostly(below(16)));
            put32(odd());

            return;

        case 0x15:
            put16(mostly(below(0x16A)));
            place(100000);
            put16(any());
            put8(mostly(below(4)));

            return;

        case 0x16:
            place(20000);
            put8(mostly(below(4)));

            return;

        case 0x17:
            put16(idOf(chance(128)));
            put8(odd());

            return;

        default:
            for (uint32_t i = below(16); i > 0; --i)
            {
                put8(odd());
            }

            return;
        }
    }

    uint32_t random_;
    std::vector<uint8_t> data_;
    const World* world_ = nullptr;
    uint8_t sender_ = 0;
};

class Host final : public sim::FlightHost
{
public:
    void log(std::string_view) override {}
    std::span<uint8_t> memory(size_t size) override
    {
        blocks_.push_back(std::make_unique<uint8_t[]>(size));
        return {blocks_.back().get(), size};
    }

private:
    std::vector<std::unique_ptr<uint8_t[]>> blocks_;
};

// The pictures of a flight with their instruments, map and names, made but not drawn: what they read of the objects.
struct Pictures
{
    void after(World& world, Nonsense& nonsense)
    {
        if (!begun_)
        {
            REQUIRE(data_->load(game().folder, world.game, host_, scene_.cockpitPictures, world.mirrors) ==
                    scene::OverlayDataError::None);
            scene_.overlayData = data_.get();
            scene_.overlay = overlay_.get();
            scene_.attach(world, snapshot_.get());
            scene_.firstPicture(world);
            begun_ = true;
        }

        if (nonsense.below(40) == 0)
        {
            scene_.views.viewKey(world, static_cast<uint8_t>(sim::kKeyF1 + nonsense.below(10)));
        }

        scene_.picture(world);
        world.player.fireControl.radarScreenPicture(world);

        const bool coloursChanged = world.endPicture();

        scene_.pictureEnd(world, coloursChanged);
    }

private:
    scene::Scene scene_;
    Host host_;
    std::unique_ptr<scene::FrameSnapshot> snapshot_ = std::make_unique<scene::FrameSnapshot>();
    std::unique_ptr<scene::OverlayData> data_ = std::make_unique<scene::OverlayData>();
    std::unique_ptr<scene::OverlayList> overlay_ = std::make_unique<scene::OverlayList>();
    bool begun_ = false;
};

// The classes of another computer's objects in a world, a bit each.
uint32_t classesHere(const World& world)
{
    uint32_t classes = 0;

    for (const SimObject* object = world.objects.first(); object != nullptr; object = object->next())
    {
        if ((object->flags & sim::kObjectRemote) == 0)
        {
            continue;
        }

        const sim::Weapon* const weapon = object->weapon();

        classes |= object->remoteAircraft() != nullptr                    ? 1u
                   : object->groundObject() != nullptr                    ? 2u
                   : weapon != nullptr && weapon->shell() != nullptr      ? 4u
                   : weapon != nullptr && weapon->dropBody() != nullptr   ? 8u
                   : weapon != nullptr && weapon->guidedBody() != nullptr ? 0x10u
                   : object->effect() != nullptr                          ? 0x20u
                   : object->ejectionSeat() != nullptr                    ? 0x40u
                                                                          : 0u;
    }

    return classes;
}

constexpr uint32_t kEveryClass = 0x7F;

// Every object of the list with an id by which it is found, the list with an end.
bool listsWhole(const World& world)
{
    size_t count = 0;

    for (const SimObject* object = world.objects.first(); object != nullptr; object = object->next())
    {
        if (++count > 20000 || object->id == 0 || world.objects.find(object->id) == nullptr)
        {
            return false;
        }
    }

    return true;
}

uint32_t fromEnvironment(const char* name, uint32_t usual)
{
    const char* const given = std::getenv(name);

    return given != nullptr ? static_cast<uint32_t>(std::strtoul(given, nullptr, 10)) : usual;
}

struct Rounds
{
    uint32_t first = fromEnvironment("REBORN_NONSENSE_FIRST", 1);
    uint32_t count;

    explicit Rounds(uint32_t usual) : count(fromEnvironment("REBORN_NONSENSE_ROUNDS", usual)) {}
};

// Two flights from the host's start on: `quietMs` with their packets as they are, then `ms` spoiled.
struct Spoiled
{
    uint32_t spoiled = 0;
    double longestMs = 0; // of a frame of both, its pictures too
    bool whole = true;    // the lists
    bool flew = false;    // the one who joined got into the flight
    uint32_t classes = 0; // of the objects taken from the other
};

Spoiled fly(const char* mission, uint32_t seed, uint32_t dataOf256, uint32_t othersOf256, uint32_t quietMs, uint32_t ms)
{
    using Clock = std::chrono::steady_clock;
    Spoiled result;

    if (std::getenv("REBORN_NONSENSE_ROUNDS") != nullptr)
    {
        std::fprintf(stderr, "round %u, %s\n", seed, mission); // the last one named is the one that failed
    }

    const auto flights = std::make_unique<TwoFlights>(mission);
    TwoFlights& f = *flights;
    Nonsense nonsense(seed);

    f.network.onTheWay = &nonsense;
    nonsense.worlds = {{uint8_t{10}, f.host.world.get()}, {uint8_t{11}, f.guest.world.get()}};
    REQUIRE(f.startHost());
    f.join();

    Pictures hosts;
    Pictures guests;

    for (uint32_t passed = 0; passed < quietMs + ms; passed += TwoFlights::kFrame)
    {
        if (passed >= quietMs)
        {
            nonsense.dataOf256 = dataOf256;
            nonsense.othersOf256 = othersOf256;
        }

        const Clock::time_point from = Clock::now();

        f.run(TwoFlights::kFrame);

        if (f.hostEnd == sim::FrameEnd::Going)
        {
            hosts.after(*f.host.world, nonsense);
        }

        const bool flies = f.guest.session->stage() == Session::Stage::Flying && f.guestEnd == sim::FrameEnd::Going;

        if (flies)
        {
            guests.after(*f.guest.world, nonsense);
            result.flew = true;
        }

        result.longestMs =
            std::max(result.longestMs, std::chrono::duration<double, std::milli>(Clock::now() - from).count());
        result.classes |= classesHere(*f.host.world) | classesHere(*f.guest.world);
        result.whole = result.whole && listsWhole(*f.host.world) && listsWhole(*f.guest.world);

        if (!result.whole || (f.hostEnd != sim::FrameEnd::Going && !flies))
        {
            break;
        }
    }

    result.spoiled = nonsense.spoiled;

    return result;
}

constexpr std::array<const char*, 3> kMissions{"MISSION/NO_A2A1.MIS", "MISSION/NC_A2G1.MIS", "MISSION/NC_A2A1.MIS"};
constexpr double kLongestFrameMs = 4000; // far above any frame, also a checked build's

// The classes of the objects taken in all the rounds.
uint32_t manyRounds(uint32_t usualRounds, uint32_t dataOf256, uint32_t othersOf256, uint32_t quietMs, uint32_t ms)
{
    REQUIRE(game().result.error == sim::GameDataError::None);

    const Rounds rounds(usualRounds);
    uint32_t spoiled = 0;
    uint32_t flew = 0;
    uint32_t classes = 0;
    double longest = 0;

    for (uint32_t seed = rounds.first; seed < rounds.first + rounds.count; ++seed)
    {
        CAPTURE(seed);

        const Spoiled one = fly(kMissions[seed % kMissions.size()], seed, dataOf256, othersOf256, quietMs, ms);

        CHECK(one.whole);
        CHECK(one.longestMs < kLongestFrameMs);
        spoiled += one.spoiled;
        flew += one.flew ? 1u : 0u;
        classes |= one.classes;
        longest = std::max(longest, one.longestMs);
    }

    MESSAGE(rounds.count, " rounds, ", flew, " with both in the flight, ", spoiled,
            " packets spoiled, a frame at most ", longest, " ms");
    CHECK(spoiled > rounds.count);

    return classes;
}
} // namespace

TEST_CASE("net (game): packets without sense in a flight of two")
{
    if (!noGame())
    {
        CHECK(manyRounds(6, 100, 0, 3000, 15000) == kEveryClass); // what is made up is also taken
    }
}

TEST_CASE("net (game): packets without sense recorded, each flight played is the same after every step")
{
    if (noGame())
    {
        return;
    }

    const Rounds rounds(3);

    for (uint32_t seed = rounds.first; seed < rounds.first + rounds.count; ++seed)
    {
        CAPTURE(seed);

        const auto flights = std::make_unique<TwoFlights>(kMissions[seed % kMissions.size()]);
        TwoFlights& f = *flights;
        Nonsense nonsense(seed + 0x10000);

        f.network.onTheWay = &nonsense;
        nonsense.worlds = {{uint8_t{10}, f.host.world.get()}, {uint8_t{11}, f.guest.world.get()}};
        f.recorded = true;
        REQUIRE(f.startHost());
        f.join();
        f.run(3000);
        nonsense.dataOf256 = 60;
        f.run(8000);

        // One leaves; what it made up stays at the other.
        f.guest.session->leave();
        f.guestEnd = sim::FrameEnd::FlightEnded;
        f.run(3000);
        CHECK(listsWhole(*f.host.world));
        checkPlayed(f.host, 0, 60);

        if (f.guest.track != nullptr)
        {
            checkPlayed(f.guest, 1);
        }
    }
}

TEST_CASE("net (game): packets without sense while a player joins")
{
    if (!noGame())
    {
        manyRounds(8, 90, 0, 0, 5000);
    }
}

TEST_CASE("net (game): tables of players without sense")
{
    if (!noGame())
    {
        manyRounds(6, 10, 128, 0, 5000);
    }
}
