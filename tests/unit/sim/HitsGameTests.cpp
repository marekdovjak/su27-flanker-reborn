// sim's hits against the recordings of the original's ground attack tracks (the desktop, with REBORN_GAME_DIR and
// REBORN_TRACES_DIR; without them the case says so and passes). The weapons themselves are not flown: each bomb and
// rocket the recording loses in a step is put into the track's world as its last step holds it, looked at by the
// collision check and exploded; the destructions run by the world's events. Compared at every step with the recording:
// the effects and the plumes the hits made (kind, place, age, scale, in the object list's order), and the hits and the
// craters the map keeps, places and all, by their hashes (.claude/docs/weapons.md "Tests").
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/Trace.h"
#include "sim/Collision.h"
#include "sim/Ground.h"
#include "sim/Hits.h"
#include "sim/World.h"

#include <doctest/doctest.h>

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

class Weapon final : public SimObject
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
                Weapon weapon;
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
