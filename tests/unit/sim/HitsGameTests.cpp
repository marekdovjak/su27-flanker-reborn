// sim's hits against the recordings of the original's ground attack tracks (the desktop, with REBORN_GAME_DIR and
// REBORN_TRACES_DIR; without them the case says so and passes). The weapons themselves are not flown: each bomb and
// rocket the recording loses in a step is put into the track's world as its last step holds it, looked at by the
// collision check and exploded; the destructions run by the world's events. Compared at every step with the recording:
// the effects and the plumes the hits made (kind, place, age, scale, in the object list's order), and the hits and the
// craters the map keeps, places and all, by their hashes (.claude/docs/weapons.md "Tests").
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/Trace.h"
#include "sim/Collision.h"
#include "sim/EjectionSeat.h"
#include "sim/Ground.h"
#include "sim/Hits.h"
#include "sim/Trail.h"
#include "sim/World.h"

#include <doctest/doctest.h>

#include <algorithm>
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

class LibraryBlocks final : public MapFiles
{
public:
    explicit LibraryBlocks(const data::Library& library) : library_(library) {}

    std::span<const uint8_t> mapFile(std::string_view name) override
    {
        auto kept = files_.find(std::string(name));
        if (kept == files_.end())
        {
            std::vector<uint8_t> file;
            if (const std::optional<data::LibraryEntry> entry = library_.find(name))
            {
                file.resize(entry->size);
                if (library_.read(*entry, file) != data::LibraryRead::Ok)
                {
                    file.clear();
                }
            }
            kept = files_.emplace(std::string(name), std::move(file)).first;
        }
        return kept->second;
    }

private:
    const data::Library& library_;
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

class RecordedBody final : public SimObject
{
};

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

// A rocket's fall in the units its velocity is kept in (1 << 14 a unit): what its recorded velocities leave its first
// one between, so that the next is known.
class Fall
{
public:
    static constexpr int64_t kGravity = 0x4E7A;

    void add(int32_t velocityY)
    {
        const int64_t fallen = steps_ * kGravity;
        const int64_t low = int64_t{velocityY} * 16384 + fallen;
        low_ = low > low_ ? low : low_;
        high_ = low + 16383 < high_ ? low + 16383 : high_;
        ++steps_;
    }
    // The next step's; whether both ends agree in it.
    int32_t next(bool& known) const
    {
        const int64_t fallen = steps_ * kGravity;
        const int32_t low = static_cast<int32_t>((low_ - fallen) >> 14);
        known = low == static_cast<int32_t>((high_ - fallen) >> 14);
        return low;
    }

private:
    int64_t low_ = INT64_MIN;
    int64_t high_ = INT64_MAX;
    int64_t steps_ = 0;
};

// What a hit makes in the object list: the explosions' and the destructions' effects.
bool madeByHits(uint32_t kind)
{
    return (kind >= 0x104 && kind <= 0x107) || (kind >= 0x10A && kind <= 0x10D) || kind == 0x111 || kind == 0x112;
}

bool samePlace(const Vector3i& a, const Vector3i& b)
{
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

struct Flight
{
    const char* name;
    uint32_t until;               // compared to this step (0: the recording's end)
    const char* weapon = nullptr; // the weapon by its name, where two types' objects are of one kind
};
} // namespace

TEST_CASE("hits (game): the recorded ground attacks' hits, effects, plumes and craters")
{
    if (kGameDir == nullptr || kTracesDir == nullptr)
    {
        MESSAGE("REBORN_GAME_DIR or REBORN_TRACES_DIR not given: the recorded hits are not compared");
        return;
    }
    Game& g = game();
    REQUIRE(g.result.error == GameDataError::None);
    auto groundStore = std::make_unique<GroundStore>();
    auto aiStore = std::make_unique<AiStore>();
    auto trailStore = std::make_unique<TrailStore>();
    auto effectStore = std::make_unique<EffectStore>();
    auto hitStore = std::make_unique<HitStore>();
    // CAS_3 to 1,166: the player, destroyed by the bombs' explosions (its health is the recording's from there), burns
    // (M6d). PINPOINT to 1,595: its missile (M6c step 5).
    for (const Flight& flight :
         {Flight{"GATTACK1", 0}, Flight{"GATTACK2", 0}, Flight{"GATTACK3", 0, "BRAB-25"}, Flight{"CAS_1", 0},
          Flight{"CAS_2", 0}, Flight{"CAS_3", 1166}, Flight{"PINPOINT", 1595}})
    {
        INFO(std::string(flight.name));
        const std::optional<std::vector<uint8_t>> traceBytes =
            readFile(std::filesystem::path(kTracesDir) / (std::string(flight.name) + "-a.trace"));
        if (!traceBytes)
        {
            MESSAGE(std::string(flight.name), ": no recording");
            continue;
        }
        data::TraceReader reader;
        REQUIRE(reader.open(*traceBytes) == data::TraceError::None);
        const std::optional<std::vector<uint8_t>> bytes =
            readFile(std::filesystem::path(kGameDir) / "MISSION" / (std::string(flight.name) + ".TRK"));
        REQUIRE(bytes.has_value());
        data::Mission mission;
        REQUIRE(mission.open(*bytes, data::MissionStart::Play) == data::MissionError::None);
        LibraryBlocks blocks(usesDemoMap(mission, data::MissionStart::Play) ? g.data.demoMapLibrary
                                                                            : g.data.mapLibrary);
        auto ground = std::make_unique<Ground>(blocks);
        auto world = std::make_unique<World>(g.data);
        LoadOptions options;
        options.start = data::MissionStart::Play;
        options.mapFiles = &blocks;
        options.ground = ground.get();
        options.groundStore = groundStore.get();
        options.aiStore = aiStore.get();
        options.trailStore = trailStore.get();
        options.effectStore = effectStore.get();
        options.hitStore = hitStore.get();
        REQUIRE(world->load(mission, options).error == LoadError::None);
        // Only the hits' objects in the list.
        while (SimObject* object = world->objects.first())
        {
            object->flags &= ~kObjectNotRemovable;
            world->objects.remove(*object);
        }

        const Fields steps(reader.stepFields());
        const Fields objects(reader.objectFields());
        std::map<int32_t, Fall> falls;
        std::map<int32_t, Collision> checks;
        data::TraceCursor cursor = reader.steps();
        data::TraceStep before;
        data::TraceStep step;
        bool hasBefore = false;
        size_t weapons = 0;
        size_t compared = 0;
        size_t unknown = 0;
        bool same = true;
        while (same && cursor.next(step) && (flight.until == 0 || step.number < flight.until))
        {
            INFO("step ", step.number);
            const uint32_t clock = static_cast<uint32_t>(steps.number(step.values, "clock"));
            world->clock = clock - 1; // the step's own: the recording's is the one after it
            world->events.runDue(*world);
            SimObject* const firstBefore = world->objects.first();
            for (SimObject* object = firstBefore; object != nullptr; object = object->next())
            {
                if (object->step(*world) == StepResult::Finished)
                {
                    object->flags &= ~uint32_t{kObjectAlive};
                }
            }
            for (uint32_t i = 0; hasBefore && i < before.objectCount; ++i)
            {
                const std::span<const uint8_t> record = before.object(i);
                const int32_t id = objects.number(record, "id");
                bool still = false;
                for (uint32_t j = 0; j < step.objectCount && !still; ++j)
                {
                    still = objects.number(step.object(j), "id") == id;
                }
                const uint32_t kind = static_cast<uint32_t>(objects.value(record, "kind"));
                const data::WeaponType* type = nullptr;
                for (const data::WeaponType& t : g.data.weapons.types)
                {
                    const bool bomb = t.category() == data::WeaponCategory::Bomb;
                    if (t.present && type == nullptr && (flight.weapon == nullptr || t.nameText() == flight.weapon) &&
                        ((bomb && static_cast<uint32_t>(t.shotKindWhole()) == kind) ||
                         (t.category() == data::WeaponCategory::Rocket && static_cast<uint32_t>(t.shotKind) == kind)))
                    {
                        type = &t;
                    }
                }
                if (type == nullptr)
                {
                    continue;
                }
                const bool rocket = type->category() == data::WeaponCategory::Rocket;
                if (rocket)
                {
                    falls[id].add(objects.number(record, "velocity.y"));
                }
                if (still && rocket)
                {
                    continue;
                }
                RecordedBody weapon;
                weapon.id = static_cast<uint16_t>(id);
                weapon.kind = kind;
                weapon.side = static_cast<uint8_t>(objects.number(record, "side"));
                weapon.flags = static_cast<uint32_t>(objects.value(record, "flags"));
                weapon.health = objects.number(record, "health");
                weapon.pose.position = objects.vector(record, "position");
                for (size_t a = 0; a < 3; ++a)
                {
                    weapon.pose.axes.axis[a] = objects.vectorShort(record, "pose.axis" + std::to_string(a));
                }
                weapon.velocity = objects.vectorShort(record, "velocity");
                weapon.speed = objects.number(record, "speed");
                if (rocket)
                {
                    bool known = false;
                    weapon.velocity.y = static_cast<int16_t>(falls[id].next(known));
                    unknown += known ? 0 : 1;
                    weapon.speed = core::fixed::approxLength3(weapon.velocity.x, weapon.velocity.y, weapon.velocity.z);
                }
                CollisionHit met = CollisionHit::None;
                if (rocket)
                {
                    // Its check's counters depend on the aircraft around it: every look due.
                    Collision collision;
                    collision.init(kCollideTerrain | kCollideCellObjects | kCollideSkipKinds, 0);
                    collision.groundIn = 0;
                    collision.cellObjectsIn = 0;
                    met = collision.check(*world, weapon);
                    CHECK(met != CollisionHit::None);
                }
                else
                {
                    // Its own check, from its release on.
                    const auto [found, made] = checks.try_emplace(id);
                    if (made)
                    {
                        found->second.init(kCollideTerrain | kCollideCellObjects, 0x10);
                        --found->second.countdown; // it was released in the step before, and stepped in it
                    }
                    Collision& collision = found->second;
                    if (--collision.countdown <= 0)
                    {
                        met = collision.check(*world, weapon);
                    }
                    CHECK(still == (met == CollisionHit::None && weapon.pose.position.y > type->burstHeight()));
                    if (still)
                    {
                        continue;
                    }
                }
                explode(*world, weapon, weapon.pose.position, type->warhead, nullptr);
                ++weapons;
            }
            // The objects made step once in their step.
            for (SimObject* object = world->objects.first(); object != firstBefore; object = object->next())
            {
                object->step(*world);
            }
            for (SimObject* object = world->objects.first(); object != nullptr;)
            {
                SimObject* const next = object->next();
                if ((object->flags & kObjectAlive) == 0)
                {
                    world->objects.remove(*object);
                }
                object = next;
            }
            world->messages.clear();
            for (SimObject* object = world->objects.first(); object != nullptr; object = object->next())
            {
                if ((object->flags & kObjectFlightModel) != 0)
                {
                    object->oldStep(*world);
                }
            }

            const SimObject* ours = world->objects.first();
            for (uint32_t i = 0; i < step.objectCount && same; ++i)
            {
                const std::span<const uint8_t> record = step.object(i);
                const uint32_t kind = static_cast<uint32_t>(objects.value(record, "kind"));
                const bool plume = objects.number(record, "plume.size") != 0;
                if (!plume && !madeByHits(kind))
                {
                    continue;
                }
                REQUIRE(ours != nullptr);
                CHECK(ours->kind == kind);
                CHECK(ours->flags == static_cast<uint32_t>(objects.value(record, "flags")));
                CHECK(ours->health == objects.number(record, "health"));
                CHECK(samePlace(ours->pose.position, objects.vector(record, "position")));
                same = same && ours->kind == kind && samePlace(ours->pose.position, objects.vector(record, "position"));
                if (plume)
                {
                    REQUIRE(ours->plume() != nullptr);
                    CHECK(ours->plume()->size == objects.number(record, "plume.size"));
                    CHECK(ours->plume()->age == objects.number(record, "plume.age"));
                }
                else
                {
                    REQUIRE(ours->effect() != nullptr);
                    CHECK(ours->effect()->age == objects.number(record, "effect.age"));
                    CHECK(ours->effect()->lifetime == objects.number(record, "effect.lifetime"));
                    CHECK(ours->effect()->scale == objects.number(record, "effect.scale"));
                }
                ++compared;
                ours = ours->next();
            }
            CHECK(ours == nullptr);
            CHECK(static_cast<int32_t>(hitStore->mapHitCount) == steps.number(step.values, "map.hits.count"));
            CHECK(hitsHash(*hitStore) == static_cast<uint32_t>(steps.value(step.values, "map.hits.hash")));
            CHECK(static_cast<int32_t>(hitStore->craterCount) == steps.number(step.values, "map.craters.count"));
            CHECK(cratersHash(*hitStore) == static_cast<uint32_t>(steps.value(step.values, "map.craters.hash")));
            same = same && ours == nullptr &&
                   hitsHash(*hitStore) == static_cast<uint32_t>(steps.value(step.values, "map.hits.hash")) &&
                   cratersHash(*hitStore) == static_cast<uint32_t>(steps.value(step.values, "map.craters.hash"));
            before = step;
            hasBefore = true;
        }
        MESSAGE(std::string(flight.name), ": ", weapons, " weapons' hits (", unknown, " with the last fall unsure), ",
                compared, " objects compared, to step ", step.number);
        CHECK(weapons > 0);
    }
}

namespace
{
// A track's world with stores of its own, beside its recording.
struct Recorded
{
    std::optional<std::vector<uint8_t>> traceBytes;
    std::optional<std::vector<uint8_t>> bytes;
    data::TraceReader reader;
    data::Mission mission;
    data::TrackSteps track;
    std::unique_ptr<LibraryBlocks> blocks;
    std::unique_ptr<Ground> ground;
    std::unique_ptr<GroundStore> groundStore = std::make_unique<GroundStore>();
    std::unique_ptr<AiStore> aiStore = std::make_unique<AiStore>();
    std::unique_ptr<TrailStore> trailStore = std::make_unique<TrailStore>();
    std::unique_ptr<EffectStore> effectStore = std::make_unique<EffectStore>();
    std::unique_ptr<HitStore> hitStore = std::make_unique<HitStore>();
    std::unique_ptr<World> world;

    bool load(const std::string& name)
    {
        Game& g = game();
        traceBytes = readFile(std::filesystem::path(kTracesDir) / (name + "-a.trace"));
        bytes = readFile(std::filesystem::path(kGameDir) / "MISSION" / (name + ".TRK"));
        if (g.result.error != GameDataError::None || !traceBytes || !bytes ||
            reader.open(*traceBytes) != data::TraceError::None ||
            mission.open(*bytes, data::MissionStart::Play) != data::MissionError::None ||
            track.open(*bytes, mission.stepsOffset()) != data::TrackError::None)
        {
            return false;
        }
        blocks = std::make_unique<LibraryBlocks>(usesDemoMap(mission, data::MissionStart::Play) ? g.data.demoMapLibrary
                                                                                                : g.data.mapLibrary);
        ground = std::make_unique<Ground>(*blocks);
        world = std::make_unique<World>(g.data);
        LoadOptions options;
        options.start = data::MissionStart::Play;
        options.track = &track;
        options.mapFiles = blocks.get();
        options.ground = ground.get();
        options.groundStore = groundStore.get();
        options.aiStore = aiStore.get();
        options.trailStore = trailStore.get();
        options.effectStore = effectStore.get();
        options.hitStore = hitStore.get();
        return world->load(mission, options).error == LoadError::None;
    }
};

bool isSeat(const Fields& objects, std::span<const uint8_t> record)
{
    const uint32_t kind = static_cast<uint32_t>(objects.value(record, "kind"));
    return kind == EjectionSeat::kKindSeat || kind == EjectionSeat::kKindParachute;
}

// What a destroyed aircraft's effects are in a recording: its pilot's seat, the fire moving with it, the plume it has,
// its trail, a burning engine's trail.
bool madeByDestruction(const Fields& objects, std::span<const uint8_t> record)
{
    const int32_t width = objects.number(record, "trail.width");
    return isSeat(objects, record) ||
           (objects.number(record, "kind") == 0x112 && objects.number(record, "effect.drag") == 0) ||
           objects.number(record, "plume.object") != 0 ||
           (objects.number(record, "trail.colour") == 8 && (width == 4 || width == 9));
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

// The world's next id the one after `last`.
void giveIdsUpTo(World& world, int32_t last)
{
    RecordedBody object;
    object.flags = kObjectSteps;
    while (world.objects.lastId() < last)
    {
        world.objects.add(object);
        world.objects.remove(object);
    }
    CHECK(world.objects.lastId() == last);
}

// A hit of a recording that leaves the player flying.
struct RecordedHit
{
    uint32_t step = 0;
    int32_t damage = 0;       // the health it took
    uint32_t random = 0;      // the generator when the player is told
    uint32_t randomAfter = 0; // the recording's at the step's end
};

// The recording's hits on the player, each given to a player of this program with the systems' strengths the hits
// before left it: it must end at the recorded generator with the recorded failures. Each is a missile's; its explosion
// draws first in that step (the four pieces' three numbers each) and nothing else does.
// `loaded`: the flight's world as loaded; `playerFlag`: the player's object's (from FM15 on), else its id is 1.
std::vector<RecordedHit> recordedHits(const data::TraceReader& reader, const World& loaded,
                                      data::MissionVersion version, int64_t playerFlag = 0)
{
    std::vector<RecordedHit> hits;
    const Fields steps(reader.stepFields());
    const Fields objects(reader.objectFields());
    auto world = std::make_unique<World>(game().data);
    world->version = version;
    world->systemStrengths = loaded.systemStrengths;
    PlayerAircraft& p = world->player;
    p.health = loaded.player.health;
    data::TraceCursor cursor = reader.steps();
    data::TraceStep step;
    uint32_t random = 0;
    while (cursor.next(step))
    {
        const uint32_t after = static_cast<uint32_t>(steps.value(step.values, "random.sim"));
        for (uint32_t i = 0; i < step.objectCount; ++i)
        {
            const std::span<const uint8_t> record = step.object(i);
            const bool own = playerFlag != 0 ? (objects.value(record, "flags") & playerFlag) != 0
                                             : objects.number(record, "id") == 1;
            const int32_t health = own ? objects.number(record, "health") : p.health;
            if (health == p.health)
            {
                continue;
            }
            INFO("step ", step.number);
            const int32_t damage = p.health - health;
            p.health = health;
            if (health <= 0)
            {
                return hits;
            }
            core::random::SimRandom before(random);
            for (int n = 0; n < 4 * 3; ++n)
            {
                before.draw(1);
            }
            hits.push_back({step.number, damage, before.state(), after});
            world->random.seed(before.state());
            p.receive(*world, {0, p.id, kMessageDamaged, static_cast<int16_t>(damage)});
            CHECK(world->random.state() == after);
            CHECK(p.failures == static_cast<uint32_t>(steps.value(step.values, "player.failures")));
        }
        random = after;
    }
    return hits;
}

// Gives the player the recorded hits in their steps: told itself first, so that the hit's message is sent and delivered
// at the step's end with the recording's generator.
class HitsAt final : public SimObject
{
public:
    explicit HitsAt(const std::vector<RecordedHit>& recorded) : hits(recorded) {}

    StepResult step(World& world) override
    {
        if (next < hits.size() && steps == hits[next].step)
        {
            world.messages.send({id, id, kMessageDamaged, 0});
        }
        ++steps;
        return StepResult::Going;
    }
    void receive(World& world, const Message&) override
    {
        world.random.seed(hits[next].random);
        damageObject(world, world.player, hits[next].damage);
        ++next;
    }
    const std::vector<RecordedHit>& hits;
    size_t next = 0;
    uint32_t steps = 0;
};
} // namespace

// The hits that leave the player flying in the recordings: this program's draws, its systems' strengths and the systems
// that fail end each at the recorded generator with the recorded failures.
TEST_CASE("hits (game): the recorded hits on the player's systems")
{
    if (kGameDir == nullptr || kTracesDir == nullptr)
    {
        MESSAGE("REBORN_GAME_DIR or REBORN_TRACES_DIR not given: the recorded hits are not compared");
        return;
    }
    struct Hit
    {
        const char* name;
        size_t hits;
        const char* live; // the same mission flown live, at 128 Hz
        size_t liveHits;
    };
    for (const Hit& h : {Hit{"SWEEP1", 2, nullptr, 0}, Hit{"SHIP1", 2, "SHIP1_LIVE", 1}})
    {
        INFO(std::string(h.name));
        Recorded flight;
        if (!flight.load(h.name))
        {
            MESSAGE(std::string(h.name), ": no recording");
            continue;
        }
        const auto report = [](const char* name, const std::vector<RecordedHit>& hits)
        {
            for (const RecordedHit& hit : hits)
            {
                MESSAGE(std::string(name), ": step ", hit.step, ", damage ", hit.damage);
            }
        };
        const std::vector<RecordedHit> hits = recordedHits(flight.reader, *flight.world, flight.world->version);
        CHECK(hits.size() == h.hits);
        report(h.name, hits);
        if (h.live == nullptr)
        {
            continue;
        }
        const std::optional<std::vector<uint8_t>> live =
            readFile(std::filesystem::path(kTracesDir) / (std::string(h.live) + "-a.trace"));
        data::TraceReader reader;
        if (!live || reader.open(*live) != data::TraceError::None)
        {
            MESSAGE(std::string(h.live), ": no recording");
            continue;
        }
        const std::vector<RecordedHit> liveHits =
            recordedHits(reader, *flight.world, data::MissionVersion::FM15, kObjectPlayer);
        CHECK(liveHits.size() == h.liveHits);
        report(h.live, liveHits);
    }
}

// SWEEP1's player is hit by missiles at step 859 (its autopilot and one more system fail) and at 983 (the left engine
// on fire and the decoys): flown by the track with those hits' damage given to it there, its flight is the recording's
// to its crash at step 1,061, the burning engine's trail and the crash's effects with it. The flight goes on without it
// to the recording's end: its last state kept, the track's keys and controls still read, the crash's effects ageing.
TEST_CASE("hits (game): SWEEP1's player hit: its failures, its engine's fire, its crash")
{
    Recorded flight;
    if (kGameDir == nullptr || kTracesDir == nullptr || !flight.load("SWEEP1"))
    {
        MESSAGE("no recording of SWEEP1: its player's hits are not compared");
        return;
    }
    World& world = *flight.world;
    const std::vector<RecordedHit> hits = recordedHits(flight.reader, world, world.version);
    REQUIRE(hits.size() == 2);
    HitsAt given(hits);
    given.flags = kObjectSteps;
    world.objects.add(given);
    const Fields steps(flight.reader.stepFields());
    const Fields objects(flight.reader.objectFields());
    data::TraceCursor cursor = flight.reader.steps();
    data::TraceStep step;
    world.beginFrame();
    size_t trails = 0;
    std::array<const SimObject*, 2> crash{};
    uint32_t last = 0;
    while (cursor.next(step))
    {
        INFO("step ", step.number);
        REQUIRE(world.step());
        last = step.number;
        const PlayerAircraft& p = world.player;
        const auto same = [&](int64_t ours, const char* field)
        {
            INFO(std::string(field));
            CHECK(ours == steps.value(step.values, field));
        };
        if (step.number == 1061)
        {
            CHECK(world.flightEnd == kFlightCrashed);
            CHECK(p.id == 0);
            crash = {world.objects.first(), world.objects.first()->next()};
        }
        for (const RecordedHit& hit : hits)
        {
            CHECK((hit.step != step.number || world.random.state() == hit.randomAfter));
        }
        const bool ended = world.endFrame();
        CHECK(ended == (world.flightEnd == kFlightQuit));
        same(p.regime, "player.regime");
        same(p.alpha, "player.alpha");
        same(p.beta, "player.beta");
        same(p.speedFine, "player.speed.fine");
        same(p.massFine, "player.mass.fine");
        same(p.accel.x, "player.accel.x");
        same(p.accel.y, "player.accel.y");
        same(p.autopilot.bankGain, "player.autopilot.gain.bank");
        same(p.autopilot.pitchGain, "player.autopilot.gain.pitch");
        same(p.switches.on, "player.switches.on");
        same(p.failures, "player.failures");
        same(p.lamps, "player.lamps");
        same(p.decoys.count, "player.decoys.count");
        same(static_cast<int64_t>(p.engines.state[0]), "player.engine.left.state");
        same(p.engines.rpm[0], "player.engine.left.rpm");
        same(p.engines.thrust[0], "player.engine.left.thrust");
        same(p.engines.temperature[0], "player.engine.left.temperature");
        same(p.engines.thrust[1], "player.engine.right.thrust");
        same(p.cockpit, "player.cockpit");
        same(world.input.pitch, "player.input.pitch");
        same(world.input.throttle, "player.input.throttle");
        bool found = false;
        size_t effects = 0;
        for (uint32_t i = 0; i < step.objectCount; ++i)
        {
            const std::span<const uint8_t> record = step.object(i);
            const uint32_t kind = static_cast<uint32_t>(objects.value(record, "kind"));
            if (objects.number(record, "id") == 1)
            {
                found = true;
                CHECK(samePlace(p.pose.position, objects.vector(record, "position")));
                CHECK(p.speed == objects.number(record, "speed"));
                CHECK(p.health == objects.number(record, "health"));
            }
            else if (objects.number(record, "trail.colour") == 8 && objects.number(record, "trail.width") == 9)
            {
                const Trail* trail = world.engineTrails[0];
                REQUIRE(trail != nullptr);
                compareTrail(objects, record, *trail);
                ++trails;
            }
            else if (step.number >= 1061 && (objects.number(record, "id") == 38 || objects.number(record, "id") == 39))
            {
                // The crash's two, at the list's head in the recording and here.
                const SimObject* ours = crash[objects.number(record, "id") == 39 ? 0 : 1];
                ++effects;
                REQUIRE(ours->effect() != nullptr);
                CHECK(ours->kind == kind);
                CHECK(samePlace(ours->pose.position, objects.vector(record, "position")));
                CHECK(ours->effect()->age == objects.number(record, "effect.age"));
                CHECK(ours->effect()->lifetime == objects.number(record, "effect.lifetime"));
                CHECK(ours->effect()->scale == objects.number(record, "effect.scale"));
                CHECK(ours->effect()->drag == objects.number(record, "effect.drag"));
            }
        }
        CHECK(found == (step.number < 1061));
        size_t left = 0;
        for (const SimObject* object : crash)
        {
            left += object != nullptr && object->id != 0 ? 1 : 0;
        }
        CHECK(effects == left);
        if (step.number == 1061)
        {
            CHECK(effects == 2);
            CHECK(static_cast<int32_t>(flight.hitStore->mapHitCount) == steps.number(step.values, "map.hits.count"));
            CHECK(hitsHash(*flight.hitStore) == static_cast<uint32_t>(steps.value(step.values, "map.hits.hash")));
            CHECK(cratersHash(*flight.hitStore) == static_cast<uint32_t>(steps.value(step.values, "map.craters.hash")));
        }
    }
    MESSAGE("SWEEP1: the player's flight compared to step ", last, ", its engine's trail in ", trails, " steps");
    CHECK(trails > 1061 - 983);
}

// The player destroyed in three recordings, its own place, axes and velocity the recording's at every step (its weapons
// and those that hit it are not flown): what the message does to it, the fire, the plume and the trail that follow it.
TEST_CASE("hits (game): a recorded aircraft's destruction: what it is told, its fire, plume and trail")
{
    if (kGameDir == nullptr || kTracesDir == nullptr)
    {
        MESSAGE("REBORN_GAME_DIR or REBORN_TRACES_DIR not given: the recorded destructions are not compared");
        return;
    }
    struct Destroyed
    {
        const char* name;
        uint32_t from;  // the step its health goes in
        uint32_t until; // its crash, or the recording's end (0)
    };
    for (const Destroyed& d :
         {Destroyed{"SHIP1", 3308, 3500}, Destroyed{"GATTACK4", 442, 0}, Destroyed{"CAS_3", 1164, 0}})
    {
        INFO(std::string(d.name));
        Recorded flight;
        if (!flight.load(d.name))
        {
            MESSAGE(std::string(d.name), ": no recording");
            continue;
        }
        World& world = *flight.world;
        PlayerAircraft& p = world.player;
        while (SimObject* object = world.objects.first() != &p ? world.objects.first() : p.next())
        {
            object->flags &= ~kObjectNotRemovable;
            world.objects.remove(*object);
        }
        world.events.clear();
        const Fields steps(flight.reader.stepFields());
        const Fields objects(flight.reader.objectFields());
        data::TraceCursor cursor = flight.reader.steps();
        data::TraceStep step;
        uint32_t random = 0;
        size_t compared = 0;
        size_t seats = 0;
        int32_t lastId = 0; // the last id given in the recording before the step
        while (cursor.next(step) && (d.until == 0 || step.number < d.until))
        {
            INFO("step ", step.number);
            if (step.number == d.from)
            {
                // What hit it explodes in the objects' steps, before the messages: the ids of its effects come first.
                int32_t effects = 0;
                for (uint32_t i = 0; i < step.objectCount; ++i)
                {
                    const std::span<const uint8_t> record = step.object(i);
                    effects += objects.number(record, "id") > lastId && !isSeat(objects, record) ? 1 : 0;
                }
                giveIdsUpTo(world, lastId + effects);
            }
            std::span<const uint8_t> own;
            for (uint32_t i = 0; i < step.objectCount; ++i)
            {
                lastId = std::max(lastId, objects.number(step.object(i), "id"));
                if (objects.number(step.object(i), "id") == 1)
                {
                    own = step.object(i);
                }
            }
            REQUIRE(!own.empty());
            if (step.number >= d.from)
            {
                world.clock = static_cast<uint32_t>(steps.number(step.values, "clock")) - 1;
                world.random.seed(random);
                world.events.runDue(world);
                for (SimObject* object = world.objects.first(); object != nullptr; object = object->next())
                {
                    if (object != &p && object->step(world) == StepResult::Finished)
                    {
                        object->flags &= ~uint32_t{kObjectAlive};
                    }
                }
            }
            // The player's own step: faster, not yet moved and turned.
            const Vector3i place = p.pose.position;
            p.velocity = objects.vectorShort(own, "velocity");
            p.speed = objects.number(own, "speed");
            if (step.number == d.from)
            {
                p.cockpit = kCockpitMessages | kCockpitTrimmed;
                p.accel = {1, 2, 3};
                p.alphaTarget = 4;
                p.betaTarget = 5;
                damageObject(world, p, p.health - objects.number(own, "health"));
                REQUIRE(!world.messages.empty());
                p.receive(world, world.messages.take());
                CHECK(world.messages.empty());
                CHECK(p.regime == steps.number(step.values, "player.regime"));
                CHECK(p.rates.x == steps.number(step.values, "player.rates.x"));
                CHECK(p.alphaTarget == steps.number(step.values, "player.alpha.target"));
                CHECK(p.betaTarget == steps.number(step.values, "player.beta.target"));
                CHECK(p.accel.x == steps.number(step.values, "player.accel.x"));
                CHECK(p.accel.y == steps.number(step.values, "player.accel.y"));
                CHECK(p.accel.z == steps.number(step.values, "player.accel.z"));
                CHECK((p.cockpit & (kCockpitMessages | kCockpitEjected)) ==
                      (steps.number(step.values, "player.cockpit") & (kCockpitMessages | kCockpitEjected)));
                CHECK(p.flags == static_cast<uint32_t>(objects.value(own, "flags")));
                CHECK(world.flightEnd == kFlightEjected);
            }
            CHECK(samePlace(place, p.pose.position));
            for (SimObject* object = world.objects.first(); object != nullptr;)
            {
                SimObject* const next = object->next();
                if ((object->flags & kObjectAlive) == 0)
                {
                    world.objects.remove(*object);
                }
                else if (object != &p && (object->flags & kObjectFlightModel) != 0)
                {
                    object->oldStep(world);
                }
                object = next;
            }
            for (size_t a = 0; a < 3; ++a)
            {
                p.pose.axes.axis[a] = objects.vectorShort(own, "pose.axis" + std::to_string(a));
            }
            p.pose.position = objects.vector(own, "position");
            p.health = objects.number(own, "health");
            random = static_cast<uint32_t>(steps.value(step.values, "random.sim"));
            if (step.number < d.from)
            {
                continue;
            }

            const SimObject* ours = world.objects.first();
            for (uint32_t i = 0; i < step.objectCount; ++i)
            {
                const std::span<const uint8_t> record = step.object(i);
                if (!madeByDestruction(objects, record))
                {
                    continue;
                }
                REQUIRE(ours != nullptr);
                REQUIRE(ours != &p);
                CHECK(ours->kind == static_cast<uint32_t>(objects.value(record, "kind")));
                CHECK(ours->flags == static_cast<uint32_t>(objects.value(record, "flags")));
                CHECK(samePlace(ours->pose.position, objects.vector(record, "position")));
                if (step.number < d.from + 3)
                {
                    CHECK(ours->id == objects.number(record, "id"));
                }
                if (const Trail* trail = ours->trail())
                {
                    compareTrail(objects, record, *trail);
                }
                else if (const EjectionSeat* seat = ours->ejectionSeat())
                {
                    compareSeat(objects, record, *seat);
                    ++seats;
                }
                else if (const SmokePlume* plume = ours->plume())
                {
                    CHECK(plume->size == objects.number(record, "plume.size"));
                    CHECK(plume->age == objects.number(record, "plume.age"));
                }
                else
                {
                    REQUIRE(ours->effect() != nullptr);
                    CHECK(ours->velocity.y == objects.number(record, "velocity.y"));
                    CHECK(ours->effect()->age == objects.number(record, "effect.age"));
                    CHECK(ours->effect()->lifetime == objects.number(record, "effect.lifetime"));
                    CHECK(ours->effect()->scale == objects.number(record, "effect.scale"));
                    CHECK(ours->effect()->drag == objects.number(record, "effect.drag"));
                }
                ++compared;
                ours = ours->next();
            }
            CHECK(ours == &p);
        }
        MESSAGE(std::string(d.name), ": ", compared, " objects compared from step ", d.from, " to ", step.number, ", ",
                seats, " times a seat");
        CHECK(compared > 0);
        CHECK(seats > 0);
    }
}

// The four seats of the recordings and their two parachutes, from the player's place, axes, velocity and speed as
// recorded in the step it is destroyed in: every later step this code's own, the ends too.
TEST_CASE("hits (game): the recorded ejection seats and their parachutes to their end")
{
    if (kGameDir == nullptr || kTracesDir == nullptr)
    {
        MESSAGE("REBORN_GAME_DIR or REBORN_TRACES_DIR not given: the recorded seats are not compared");
        return;
    }
    struct Ejected
    {
        const char* name;
        uint32_t from;
        int64_t playerFlag; // the player's object's (from FM15 on), else its id is 1
    };
    for (const Ejected& e : {Ejected{"SHIP1", 3308, 0}, Ejected{"GATTACK4", 442, 0}, Ejected{"CAS_3", 1164, 0},
                             Ejected{"SHIP1_LIVE", 2304, kObjectPlayer}})
    {
        INFO(std::string(e.name));
        const std::optional<std::vector<uint8_t>> traceBytes =
            readFile(std::filesystem::path(kTracesDir) / (std::string(e.name) + "-a.trace"));
        data::TraceReader reader;
        if (!traceBytes || reader.open(*traceBytes) != data::TraceError::None)
        {
            MESSAGE(std::string(e.name), ": no recording");
            continue;
        }
        REQUIRE(game().result.error == GameDataError::None);
        auto hitStore = std::make_unique<HitStore>();
        auto world = std::make_unique<World>(game().data);
        world->hitStore = hitStore.get();
        PlayerAircraft& p = world->player;
        const bool fine = e.playerFlag != 0; // the 128 Hz moves, before the objects' steps (the split 0)
        const Fields objects(reader.objectFields());
        data::TraceCursor cursor = reader.steps();
        data::TraceStep step;
        size_t compared = 0;
        size_t parachutes = 0;
        while (cursor.next(step))
        {
            INFO("step ", step.number);
            std::span<const uint8_t> own;
            for (uint32_t i = 0; i < step.objectCount && step.number <= e.from; ++i)
            {
                const std::span<const uint8_t> record = step.object(i);
                if (fine ? (objects.value(record, "flags") & e.playerFlag) != 0 : objects.number(record, "id") == 1)
                {
                    own = record;
                }
            }
            // Told before the step's moves, which below FM15 are the older ones: its place and axes the step before's.
            if (step.number == (fine ? e.from : e.from - 1))
            {
                REQUIRE(!own.empty());
                p.pose.position = objects.vector(own, "position");
                for (size_t a = 0; a < 3; ++a)
                {
                    p.pose.axes.axis[a] = objects.vectorShort(own, "pose.axis" + std::to_string(a));
                }
            }
            if (step.number < e.from)
            {
                continue;
            }
            if (step.number == e.from)
            {
                REQUIRE(!own.empty());
                p.side = static_cast<uint8_t>(objects.number(own, "side"));
                p.velocity = objects.vectorShort(own, "velocity");
                p.speed = objects.number(own, "speed");
                p.eject(*world);
            }
            else
            {
                for (int n = 0; fine && n < 8; ++n)
                {
                    for (SimObject* object = world->objects.first(); object != nullptr; object = object->next())
                    {
                        object->flightModelStep(*world);
                    }
                }
                // The world's order: those of the step's begin, then those made in it, then the finished gone.
                SimObject* const first = world->objects.first();
                for (SimObject* object = first; object != nullptr; object = object->next())
                {
                    if (object->step(*world) == StepResult::Finished)
                    {
                        object->flags &= ~uint32_t{kObjectAlive};
                    }
                }
                for (SimObject* object = world->objects.first(); object != first; object = object->next())
                {
                    CHECK(object->step(*world) == StepResult::Going);
                    ++parachutes;
                }
                for (SimObject* object = world->objects.first(); object != nullptr;)
                {
                    SimObject* const next = object->next();
                    if ((object->flags & kObjectAlive) == 0)
                    {
                        world->objects.remove(*object);
                    }
                    object = next;
                }
            }
            for (SimObject* object = world->objects.first(); !fine && object != nullptr; object = object->next())
            {
                object->oldStep(*world);
            }
            const SimObject* ours = world->objects.first();
            for (uint32_t i = 0; i < step.objectCount; ++i)
            {
                if (isSeat(objects, step.object(i)))
                {
                    REQUIRE(ours != nullptr);
                    REQUIRE(ours->ejectionSeat() != nullptr);
                    compareSeat(objects, step.object(i), *ours->ejectionSeat());
                    ++compared;
                    ours = ours->next();
                }
            }
            CHECK(ours == nullptr);
        }
        MESSAGE(std::string(e.name), ": ", compared, " times a seat or a parachute compared from step ", e.from, " to ",
                step.number, ", ", parachutes, " parachutes made, ", world->objects.count(),
                " in the world at the end");
        CHECK(compared > 0);
    }
}
