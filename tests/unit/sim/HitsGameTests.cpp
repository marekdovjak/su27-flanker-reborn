// sim's hits against the recordings of the original's tracks (the desktop, with REBORN_GAME_DIR and REBORN_TRACES_DIR;
// without them the case says so and passes): the ground attacks, the demos with opponents and a live flight flown whole
// with this program's own weapons and its own computer's opponents, every object and the hits and craters the map keeps
// (by their hashes) compared at every step (.claude/docs/weapons.md "Tests").
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/Trace.h"
#include "scene/FlightViews.h"
#include "sim/Effect.h"
#include "sim/EjectionSeat.h"
#include "sim/HeadlessFlight.h"
#include "sim/Hits.h"
#include "sim/SmokePlume.h"
#include "sim/Trail.h"
#include "sim/World.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace reborn;
using namespace reborn::sim;
using reborn::core::fixed::Vector3i;
using reborn::core::fixed::Vector3s;

namespace
{
#if defined(REBORN_GAME_DIR_STRING)
const char* const kGameDir = REBORN_GAME_DIR_STRING;
#else
const char* kGameDir = nullptr; // not const: MSVC 14.44 (VS 2022) warns C4127 on a constant test
#endif

#if defined(REBORN_TRACES_DIR_STRING)
const char* const kTracesDir = REBORN_TRACES_DIR_STRING;
#else
const char* kTracesDir = nullptr;
#endif

std::optional<std::vector<uint8_t>> readFile(const std::filesystem::path& path)
{
    std::FILE* file = std::fopen(path.string().c_str(), "rb");

    if (file == nullptr)
    {
        return std::nullopt;
    }

    std::vector<uint8_t> bytes;
    uint8_t buffer[65536];
    size_t got = 0;

    while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0)
    {
        bytes.insert(bytes.end(), buffer, buffer + got);
    }

    std::fclose(file);

    return bytes;
}

class Folder final : public GameFiles
{
public:
    std::span<const uint8_t> file(std::string_view name) override
    {
        auto found = files_.find(std::string(name));

        if (found == files_.end())
        {
            std::optional<std::vector<uint8_t>> bytes = readFile(std::filesystem::path(kGameDir) / std::string(name));

            found = files_.emplace(std::string(name), bytes ? std::move(*bytes) : std::vector<uint8_t>()).first;
        }

        return found->second;
    }

private:
    std::map<std::string, std::vector<uint8_t>> files_;
};

struct Game
{
    Folder folder;
    GameData data;
    GameDataResult result;
};

Game& game()
{
    static std::unique_ptr<Game> loaded;

    if (!loaded)
    {
        loaded = std::make_unique<Game>();

        std::vector<uint8_t> scratch(2 * 0x10000);

        loaded->result = loadGameData(loaded->folder, loaded->data, scratch);
    }

    return *loaded;
}

// The trace's hash of a list (trace.md): FNV-1a over the values' bytes.
class Hash
{
public:
    void add(uint64_t value, int bytes)
    {
        for (int i = 0; i < bytes; ++i)
        {
            hash_ = (hash_ ^ static_cast<uint8_t>(value >> (8 * i))) * 0x01000193u;
        }
    }

    void add(const Vector3i& v)
    {
        add(static_cast<uint32_t>(v.x), 4);
        add(static_cast<uint32_t>(v.y), 4);
        add(static_cast<uint32_t>(v.z), 4);
    }

    uint32_t value() const
    {
        return hash_;
    }

private:
    uint32_t hash_ = 0x811C9DC5u;
};

uint32_t hitsHash(const HitStore& store)
{
    Hash hash;

    for (size_t n = store.mapHitCount; n-- > 0;)
    {
        const MapHit& hit = store.mapHits[n];

        hash.add(hit.position);
        hash.add(static_cast<uint16_t>(hit.damage), 2);
        hash.add(static_cast<uint16_t>(hit.radius), 2);
        hash.add(hit.clock, 4);
    }

    return hash.value();
}

uint32_t cratersHash(const HitStore& store)
{
    Hash hash;

    for (size_t n = store.craterCount; n-- > 0;)
    {
        const Crater& crater = store.craters[n];

        hash.add(crater.kind, 2);
        hash.add(crater.position);
        hash.add(crater.clock, 4);
    }

    return hash.value();
}

// The values of the recording's fields by their names.
class Fields
{
public:
    explicit Fields(const data::TraceFieldTable& table)
    {
        for (size_t i = 0; i < table.count(); ++i)
        {
            fields_.emplace(std::string(table.field(i).name), table.field(i));
        }
    }

    int64_t value(std::span<const uint8_t> record, const std::string& name) const
    {
        return data::traceValue(fields_.at(name), record).asInt();
    }

    int32_t number(std::span<const uint8_t> record, const std::string& name) const
    {
        return static_cast<int32_t>(value(record, name));
    }

    Vector3i vector(std::span<const uint8_t> record, const std::string& name) const
    {
        return {number(record, name + ".x"), number(record, name + ".y"), number(record, name + ".z")};
    }

    Vector3s vectorShort(std::span<const uint8_t> record, const std::string& name) const
    {
        const Vector3i v = vector(record, name);

        return {static_cast<int16_t>(v.x), static_cast<int16_t>(v.y), static_cast<int16_t>(v.z)};
    }

private:
    std::map<std::string, data::TraceField> fields_;
};

bool samePlace(const Vector3i& a, const Vector3i& b)
{
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

void compareSeat(const Fields& objects, std::span<const uint8_t> record, const EjectionSeat& ours)
{
    CHECK(ours.kind == static_cast<uint32_t>(objects.value(record, "kind")));
    CHECK(ours.side == objects.number(record, "side"));
    CHECK(ours.flags == static_cast<uint32_t>(objects.value(record, "flags")));
    CHECK(ours.health == objects.number(record, "health"));
    CHECK(samePlace(ours.pose.position, objects.vector(record, "position")));

    for (size_t a = 0; a < 3; ++a)
    {
        const Vector3s axis = objects.vectorShort(record, "pose.axis" + std::to_string(a));

        CHECK(ours.pose.axes.axis[a].x == axis.x);
        CHECK(ours.pose.axes.axis[a].y == axis.y);
        CHECK(ours.pose.axes.axis[a].z == axis.z);
    }

    const Vector3s velocity = objects.vectorShort(record, "velocity");

    CHECK(ours.velocity.x == velocity.x);
    CHECK(ours.velocity.y == velocity.y);
    CHECK(ours.velocity.z == velocity.z);
    CHECK(ours.speed == objects.number(record, "speed"));
}

void compareTrail(const Fields& objects, std::span<const uint8_t> record, const Trail& ours)
{
    CHECK(samePlace(ours.pose.position, objects.vector(record, "position")));
    CHECK(ours.kindFlags == objects.number(record, "trail.flags"));
    CHECK(ours.widthShift == objects.number(record, "trail.width_shift"));
    CHECK(ours.colour == objects.number(record, "trail.colour"));
    CHECK(ours.width == objects.number(record, "trail.width"));
    CHECK(ours.offset.x == objects.number(record, "trail.offset.x"));
    CHECK(ours.offset.y == objects.number(record, "trail.offset.y"));
    CHECK(ours.offset.z == objects.number(record, "trail.offset.z"));
    CHECK(static_cast<int32_t>(ours.steps) == objects.number(record, "trail.steps"));
    CHECK(static_cast<int32_t>(ours.age) == objects.number(record, "trail.age"));
    CHECK((ours.followed != nullptr ? ours.followed->id : 0) == objects.number(record, "trail.object"));
    CHECK(ours.head == objects.number(record, "trail.head"));

    const Vector3s point = ours.steps == Trail::kFirstSteps ? Vector3s{} : ours.points[static_cast<size_t>(ours.head)];

    CHECK(point.x == objects.number(record, "trail.point.x"));
    CHECK(point.y == objects.number(record, "trail.point.y"));
    CHECK(point.z == objects.number(record, "trail.point.z"));
}

// Memory from the heap, no log: a flight run as the programs run it.
class Heap final : public FlightHost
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

// An object of a flight against the recording's.
void compareObject(const Fields& objects, std::span<const uint8_t> record, const SimObject& ours)
{
    CHECK(ours.id == objects.number(record, "id"));
    CHECK(ours.kind == static_cast<uint32_t>(objects.value(record, "kind")));
    CHECK(ours.flags == static_cast<uint32_t>(objects.value(record, "flags")));
    CHECK(ours.health == objects.number(record, "health"));
    CHECK(samePlace(ours.pose.position, objects.vector(record, "position")));

    if (const Trail* trail = ours.trail())
    {
        compareTrail(objects, record, *trail);
    }
    else if (const EjectionSeat* seat = ours.ejectionSeat())
    {
        compareSeat(objects, record, *seat);
    }
    else if (const SmokePlume* plume = ours.plume())
    {
        CHECK(plume->size == objects.number(record, "plume.size"));
        CHECK(plume->age == objects.number(record, "plume.age"));
        CHECK((plume->followed != nullptr ? plume->followed->id : 0) == objects.number(record, "plume.object"));
    }
    else if (const Effect* effect = ours.effect())
    {
        CHECK(effect->age == objects.number(record, "effect.age"));
        CHECK(effect->lifetime == objects.number(record, "effect.lifetime"));
        CHECK(effect->scale == objects.number(record, "effect.scale"));
        CHECK(effect->drag == objects.number(record, "effect.drag"));
    }
}

// A flight the recordings have.
struct Flown
{
    const char* name;
    const char* file;           // in the game's folder
    const char* keys = nullptr; // a mission flown live with the references' seed and these keys, else a track
    int32_t hits = 0;           // the hits that leave the player flying
    int32_t destroyed = 0;      // the aircraft destroyed
    bool seats = false;         // a pilot leaves on its seat
};

constexpr uint32_t kReferenceSeed = 1234;
constexpr int64_t kLiveSteps = 3200;
} // namespace

// The flights with hits flown whole by this program, its own weapons, opponents, hits and destructions: every object of
// the list in the recording's order with what its class keeps, the hits and craters the map keeps, the simulation's
// generator and the player's failures. CAS_3's player is destroyed by its own bombs and burns; SWEEP1's is hit by
// missiles at steps 859 (its autopilot and one more system fail) and 983 (the left engine on fire, the decoys) and
// crashes at 1,061; SHIP1's (hit twice before), GATTACK4's and the live flight's (once) leave on their seats at 3,308,
// 442 and 2,304, the live flight's aircraft exploding to its pieces in the air, as two of T_A2A's three do.
TEST_CASE("hits (game): the flights with hits whole: their effects, plumes, craters, destructions and seats")
{
    if (kGameDir == nullptr || kTracesDir == nullptr)
    {
        MESSAGE("REBORN_GAME_DIR or REBORN_TRACES_DIR not given: the recorded hits are not compared");
        return;
    }

    for (const Flown& flight :
         {Flown{"GATTACK1", "MISSION/GATTACK1.TRK"}, Flown{"GATTACK2", "MISSION/GATTACK2.TRK"},
          Flown{"GATTACK3", "MISSION/GATTACK3.TRK"}, Flown{"CAS_1", "MISSION/CAS_1.TRK"},
          Flown{"CAS_2", "MISSION/CAS_2.TRK"}, Flown{"CAS_3", "MISSION/CAS_3.TRK", nullptr, 0, 1, true},
          Flown{"PINPOINT", "MISSION/PINPOINT.TRK"}, Flown{"SWEEP1", "MISSION/SWEEP1.TRK", nullptr, 2, 0, false},
          Flown{"SHIP1", "MISSION/SHIP1.TRK", nullptr, 2, 1, true},
          Flown{"GATTACK4", "MISSION/GATTACK4.TRK", nullptr, 0, 1, true},
          Flown{"T_A2A", "New missions/MISSIONS/DOGFIGHT/T_A2A.TRK", nullptr, 0, 3, true},
          Flown{"SHIP1_LIVE_HIT", "MISSION/SHIP1.MIS", "H@8", 1, 1, true}})
    {
        INFO(std::string(flight.name));

        const std::optional<std::vector<uint8_t>> traceBytes =
            readFile(std::filesystem::path(kTracesDir) / (std::string(flight.name) + "-a.trace"));
        const std::optional<std::vector<uint8_t>> bytes = readFile(std::filesystem::path(kGameDir) / flight.file);
        data::TraceReader reader;

        if (!traceBytes || !bytes || reader.open(*traceBytes) != data::TraceError::None)
        {
            MESSAGE(std::string(flight.name), ": no recording");
            continue;
        }

        Heap heap;
        scene::FlightViews views;
        FlightSetup setup;

        setup.play = flight.keys == nullptr;
        setup.path = flight.name;
        setup.file = *bytes;
        setup.pictures = &views;

        if (flight.keys != nullptr)
        {
            setup.keys = flight.keys;
            setup.seed = kReferenceSeed;
            setup.split = 0;
            setup.steps = kLiveSteps;
        }

        FlightRun run(game().folder, setup, heap);

        REQUIRE(run.open());

        World& world = run.world();
        const Fields steps(reader.stepFields());
        const Fields objects(reader.objectFields());
        data::TraceCursor cursor = reader.steps();
        data::TraceStep step;
        size_t compared = 0;
        size_t seats = 0;
        int32_t hits = 0;
        int32_t destroyed = 0;
        std::map<int32_t, int32_t> healths; // the aircraft's, by their ids

        while (cursor.next(step))
        {
            INFO("step ", step.number);
            run.headlessFrame();
            REQUIRE(run.stepsDone() == step.number + 1);
            CHECK(world.random.state() == static_cast<uint32_t>(steps.value(step.values, "random.sim")));
            CHECK(world.player.failures == static_cast<uint32_t>(steps.value(step.values, "player.failures")));

            const SimObject* ours = world.objects.first();

            for (uint32_t i = 0; i < step.objectCount; ++i)
            {
                REQUIRE(ours != nullptr);
                compareObject(objects, step.object(i), *ours);
                ++compared;
                seats += ours->ejectionSeat() != nullptr ? 1 : 0;

                if ((ours->flags & kObjectAircraft) != 0)
                {
                    const auto [kept, isNew] = healths.try_emplace(ours->id, ours->health);

                    if (!isNew && ours->health < kept->second)
                    {
                        hits += ours == &world.player && ours->health > 0 ? 1 : 0;
                        destroyed += kept->second > 0 && ours->health <= 0 ? 1 : 0;
                    }

                    kept->second = ours->health;
                }

                ours = ours->next();
            }

            REQUIRE(ours == nullptr);
            REQUIRE(world.hitStore != nullptr);

            const HitStore& store = *world.hitStore;

            CHECK(static_cast<int32_t>(store.mapHitCount) == steps.number(step.values, "map.hits.count"));
            REQUIRE(hitsHash(store) == static_cast<uint32_t>(steps.value(step.values, "map.hits.hash")));
            CHECK(static_cast<int32_t>(store.craterCount) == steps.number(step.values, "map.craters.count"));
            REQUIRE(cratersHash(store) == static_cast<uint32_t>(steps.value(step.values, "map.craters.hash")));
        }

        MESSAGE(std::string(flight.name), ": ", compared, " objects compared in ", run.stepsDone(), " steps, ", hits,
                " hits on the player, ", destroyed, " aircraft destroyed, ", seats, " times a seat");
        CHECK(world.hitStore->mapHitCount > 0);
        CHECK(hits == flight.hits);
        CHECK(destroyed == flight.destroyed);
        CHECK((seats > 0) == flight.seats);
        run.finish();
    }
}
