// The network game's states of an aircraft and another computer's aircraft against the original's own routines, run
// from the player's FSIM.LBB (Windows x86, with the game folder given to CMake as REBORN_GAME_DIR; without it the cases
// say so and pass): the same aircraft written by both, byte for byte; the state read by both, whole and in parts; the
// steps flown after it (.claude/docs/network.md "Objects' states", "The other player's aircraft").
#include "data/FsimTables.h"
#include "data/SimTables.h"
#include "data/WeaponTables.h"
#include "net/ObjectStates.h"
#include "sim/AiAircraft.h"
#include "sim/GameData.h"
#include "sim/RemoteAircraft.h"
#include "sim/World.h"
#include "unit/fsimcode/AiOriginalAircraft.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#include <windows.h>

#include <array>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace reborn;
using namespace reborn::core::fixed;
using namespace reborn::sim;
using namespace reborn::test::aicode;
using reborn::net::ByteReader;
using reborn::net::ByteWriter;
using reborn::net::ObjectStates;
using reborn::test::OriginalImage;
using reborn::test::OriginalResult;

namespace
{
// The routines, thiscall on the object.
constexpr uint32_t kWriteState = 0x43A740; // an aircraft's (buffer*)
constexpr uint32_t kReadState = 0x4418D0;  // another computer's aircraft's (buffer*)
constexpr uint32_t kStep = 0x4413F0;
constexpr uint32_t kOldStep = 0x441660;
constexpr uint32_t kFlightModelStep = 0x441780;
constexpr uint32_t kOperatorNew = 0x432030;    // cdecl (size)
constexpr uint32_t kOperatorDelete = 0x432040; // cdecl (block)
// The memory.
constexpr uint32_t kAiAircraftVtable = 0x45E710;
constexpr uint32_t kRemoteAircraftVtable = 0x45E858;
constexpr uint32_t kAircraftTypes = 0x4663E0;
constexpr uint32_t kAircraftTypeSize = 0x63;
constexpr uint32_t kClock = 0x462B70;
constexpr uint32_t kPoseClock = 0x46564C; // the step the aircraft's places were counted at, and the count
constexpr uint32_t kPoseCount = 0x465650;
constexpr uint32_t kLagSteps = 0x482860 + 0x25; // in the session
constexpr uint32_t kFtolImport = 0x51C488;

constexpr size_t kRemoteSize = 0x1C4;
namespace remoteAt
{
constexpr uint32_t kChanged = 0xA1;
constexpr uint32_t kEcm = 0x8C;
constexpr uint32_t kKind = 0x7F;
constexpr uint32_t kPilot = 0x181;
constexpr uint32_t kLag = 0x182;
constexpr uint32_t kStatePosition = 0x186;
constexpr uint32_t kStateVelocity = 0x192;
constexpr uint32_t kStateAxes = 0x198;     // 2 of 3 x 16 bits
constexpr uint32_t kStateAxesFine = 0x1A4; // 2 of 3 x 32 bits
constexpr uint32_t kAirIn = 0x1BC;
constexpr uint32_t kStepsSince = 0x1C0;
} // namespace remoteAt

constexpr size_t kStates = 60000; // written and read, each flown a few steps

struct Buffer
{
    uint32_t start = 0;
    uint32_t cursor = 0;
    uint32_t size = 0;
};

// The names the original's reader makes (always empty here).
alignas(8) std::array<uint8_t, 64> g_block{};

void* __cdecl hookNew(uint32_t)
{
    return g_block.data();
}
void __cdecl hookDelete(void*) {}

struct Original
{
    OriginalImage image;
    GameData game;
    std::unique_ptr<World> world;
    std::unique_ptr<RemoteStore> remotes = std::make_unique<RemoteStore>();
    std::vector<int32_t> weapons; // the types present
    std::string error;

    template <typename T>
    void put(uint32_t place, const T& value)
    {
        std::memcpy(image.bytesAt(place), &value, sizeof(T));
    }
    uint32_t mapped(uint32_t place)
    {
        return address(image.bytesAt(place));
    }
    void lead(uint32_t place, const void* to)
    {
        uint8_t* code = image.bytesAt(place);
        const uint32_t distance = address(to) - (address(code) + 5);
        code[0] = 0xE9;
        std::memcpy(code + 1, &distance, 4);
    }
    uint32_t weapon(int32_t slot)
    {
        uint32_t at = 0;
        if (slot >= 0)
        {
            std::memcpy(&at, image.bytesAt(data::kWeaponTypesAddress + 4u * static_cast<uint32_t>(slot)), 4);
        }
        return at;
    }
};

Original& original()
{
    static Original* loaded = []
    {
        Original* o = new Original;
        const std::string folder = reborn::test::gameFolder();
        if (folder.empty())
        {
            o->error = "no game folder (REBORN_GAME_DIR)";
            return o;
        }
        const std::string path = folder + "/FSIM.LBB";
        if (!o->image.load(path))
        {
            o->error = o->image.error();
            return o;
        }
        const std::optional<std::vector<uint8_t>> bytes = readWhole(path);
        const std::optional<data::TrigTableData> trig = bytes ? data::readTrigTables(*bytes) : std::nullopt;
        const std::optional<data::SimTables> tables = bytes ? data::readSimTables(*bytes) : std::nullopt;
        const std::optional<data::WeaponTables> weapons = bytes ? data::readWeaponTables(*bytes) : std::nullopt;
        const HMODULE msvcrt = LoadLibraryA("msvcrt.dll");
        void* ftol = msvcrt != nullptr ? reinterpret_cast<void*>(GetProcAddress(msvcrt, "_ftol")) : nullptr;
        if (!trig || !tables || !weapons || ftol == nullptr)
        {
            o->error = path + ": the tables cannot be read, or no _ftol in msvcrt.dll";
            return o;
        }
        o->game.trig = *trig;
        o->game.tables = *tables;
        o->game.weapons = *weapons;
        for (size_t i = 1; i < weapons->types.size(); ++i)
        {
            if (weapons->types[i].present)
            {
                o->weapons.push_back(static_cast<int32_t>(i));
            }
        }
        // Each weapon type's own number (its first byte), which the program's start writes.
        for (const int32_t slot : o->weapons)
        {
            uint32_t type = 0;
            std::memcpy(&type, o->image.bytesAt(data::kWeaponTypesAddress + 4u * static_cast<uint32_t>(slot)), 4);
            *reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(type)) = static_cast<uint8_t>(slot);
        }
        o->put<uint32_t>(kFtolImport, address(ftol));
        o->lead(kOperatorNew, reinterpret_cast<const void*>(&hookNew));
        o->lead(kOperatorDelete, reinterpret_cast<const void*>(&hookDelete));
        o->world = std::make_unique<World>(o->game);
        o->world->remoteStore = o->remotes.get();
        return o;
    }();
    return *loaded;
}

bool available()
{
    if (!original().error.empty())
    {
        MESSAGE("skipped: " << original().error);
        return false;
    }
    return true;
}

template <typename T>
void poke(uint8_t* object, uint32_t place, const T& value)
{
    std::memcpy(object + place, &value, sizeof(T));
}

Vector3s randomVelocity(Random& random)
{
    return {static_cast<int16_t>(random.range(-1200, 1200)), static_cast<int16_t>(random.range(-600, 600)),
            static_cast<int16_t>(random.range(-1200, 1200))};
}

// An aircraft of this code with everything a state holds at random.
void randomAircraft(Random& random, AiAircraft& a, World& world, const std::vector<int32_t>& weapons)
{
    const TrigTables trig = world.game.trigTables();
    a.kind = static_cast<uint32_t>(random.range(1, static_cast<int32_t>(data::kObjectKinds) - 1));
    a.side = static_cast<uint8_t>(random.range(0, 4));
    a.health = random.range(-100, 700);
    a.flags = (random.next() & 0x000DFFFFu) | kObjectAircraft | kObjectAlive;
    a.flags &= ~uint32_t{kObjectPlayer | kObjectOnGround};
    a.ecm = static_cast<uint8_t>(random.next());
    a.reportedTo = static_cast<uint8_t>(random.next());
    a.pose.axes = axesFromAngles(trig, static_cast<int16_t>(random.range(0, 0x3FFF)),
                                 static_cast<int16_t>(random.range(-0xFFF, 0xFFF)),
                                 static_cast<int16_t>(random.range(-0x1FFF, 0x1FFF)));
    a.pose.position = {random.range(-20000000, 20000000), random.range(0, 600000), random.range(-20000000, 20000000)};
    a.velocity = randomVelocity(random);
    a.alpha = static_cast<int16_t>(random.range(-0x800, 0x1000));
    a.number = static_cast<uint8_t>(random.range(0, 99));
    a.typeIndex = static_cast<size_t>(random.range(0, 13));
    a.created = 0;
    a.switches.on = static_cast<uint16_t>(random.range(0, 0x7F));
    a.switches.moving = static_cast<uint16_t>(random.chance(30) ? Switches::kChanged : 0);
    a.stations.emptied = static_cast<uint16_t>(random.chance(30) ? random.next() & 0xFFF : 0);
    a.pilotOutToSend = random.chance(10);
    for (Station& station : a.stations.station)
    {
        station.weapon = random.chance(30) ? -1 : weapons[random.next() % static_cast<uint32_t>(weapons.size())];
        station.count = static_cast<int16_t>(random.range(0, 150));
    }
}

// The same as the original's object.
struct OriginalSender
{
    alignas(8) std::array<uint8_t, kObjectSize + 16> bytes{};

    void from(const AiAircraft& a)
    {
        Original& o = original();
        bytes.fill(0);
        poke(bytes.data(), at::kVtable, o.mapped(kAiAircraftVtable));
        poke(bytes.data(), remoteAt::kKind, a.kind);
        poke(bytes.data(), at::kSide, a.side);
        poke(bytes.data(), at::kHealth, a.health);
        poke(bytes.data(), at::kFlags, a.flags);
        poke(bytes.data(), at::kReportedTo, a.reportedTo);
        poke(bytes.data(), remoteAt::kEcm, a.ecm);
        poke(bytes.data(), at::kPose, a.pose.axes);
        poke(bytes.data(), at::kPose + 0x12, a.pose.position);
        poke(bytes.data(), at::kVelocity, a.velocity);
        poke(bytes.data(), at::kAlpha, a.alpha);
        poke(bytes.data(), at::kNumber, a.number);
        poke(bytes.data(), at::kType,
             o.mapped(kAircraftTypes + static_cast<uint32_t>(a.typeIndex) * kAircraftTypeSize));
        poke(bytes.data(), at::kSwitchesOn, a.switches.on);
        poke(bytes.data(), at::kSwitchesMoving, a.switches.moving);
        poke(bytes.data(), at::kStations, a.stations.emptied);
        poke(bytes.data(), remoteAt::kPilot, static_cast<uint8_t>(a.pilotOutToSend ? 0x80 : 0));
        poke(bytes.data(), remoteAt::kChanged, a.changed);
        for (uint32_t i = 0; i < 12; ++i)
        {
            poke(bytes.data(), at::kStation + 6 * i, a.stations.station[i].count);
            poke(bytes.data(), at::kStation + 6 * i + 2, o.weapon(a.stations.station[i].weapon));
        }
    }
};

// The fields of another computer's aircraft a state and the steps change.
std::vector<Field> fieldsOf(const RemoteAircraft& a)
{
    std::vector<Field> f;
    f.reserve(96);
    static constexpr std::array<const char*, 3> kAxes{"pose.axis0", "pose.axis1", "pose.axis2"};
    static constexpr std::array<const char*, 3> kFineAxes{"fine.axis0", "fine.axis1", "fine.axis2"};
    static constexpr std::array<const char*, 2> kStateAxes{"state.axis0", "state.axis1"};
    static constexpr std::array<const char*, 2> kStateFine{"state.fine0", "state.fine1"};
    for (uint32_t i = 0; i < 3; ++i)
    {
        addVector(f, kAxes[i], at::kPose + 6 * i, a.pose.axes.axis[i]);
        addVector(f, kFineAxes[i], at::kPoseFine + 12 * i, a.poseFine.axes.axis[i]);
    }
    for (uint32_t i = 0; i < 2; ++i)
    {
        addVector(f, kStateAxes[i], remoteAt::kStateAxes + 6 * i, a.state.axis[i]);
        addVector(f, kStateFine[i], remoteAt::kStateAxesFine + 12 * i, a.state.axisFine[i]);
    }
    addVector(f, "pose.position", at::kPose + 0x12, a.pose.position);
    addVector(f, "fine.position", at::kPoseFine + 0x24, a.poseFine.position);
    addVector(f, "state.position", remoteAt::kStatePosition, a.state.position);
    addVector(f, "state.velocity", remoteAt::kStateVelocity, a.state.velocity);
    addVector(f, "velocity", at::kVelocity, a.velocity);
    addVector(f, "rates", at::kRates, a.rates);
    f.push_back({"kind", "", remoteAt::kKind, 4, static_cast<int32_t>(a.kind)});
    f.push_back({"side", "", at::kSide, 1, static_cast<int8_t>(a.side)});
    f.push_back({"health", "", at::kHealth, 4, a.health});
    f.push_back({"flags", "", at::kFlags, 4, static_cast<int32_t>(a.flags)});
    f.push_back({"ecm", "", remoteAt::kEcm, 1, static_cast<int8_t>(a.ecm)});
    f.push_back({"reportedTo", "", at::kReportedTo, 1, static_cast<int8_t>(a.reportedTo)});
    f.push_back({"speed", "", at::kSpeed, 4, a.speed});
    f.push_back({"alpha", "", at::kAlpha, 2, a.alpha});
    f.push_back({"indicatedSpeed", "", at::kIndicatedSpeed, 2, a.indicatedSpeed});
    f.push_back({"mach", "", at::kMach, 2, a.mach});
    f.push_back({"number", "", at::kNumber, 1, static_cast<int8_t>(a.number)});
    f.push_back({"flightFlags", "", at::kFlightFlags, 2, static_cast<int16_t>(a.flightFlags)});
    f.push_back({"switches.on", "", at::kSwitchesOn, 2, static_cast<int16_t>(a.switches.on)});
    f.push_back({"lagSteps", "", remoteAt::kLag, 4, a.lagSteps});
    f.push_back({"stepsSince", "", remoteAt::kStepsSince, 4, a.stepsSince});
    f.push_back({"airIn", "", remoteAt::kAirIn, 4, a.airIn});
    for (uint32_t i = 0; i < 12; ++i)
    {
        f.push_back({"station.count", "", at::kStation + 6 * i, 2, a.stations.station[i].count});
        f.push_back({"station.weapon", "", at::kStation + 6 * i + 2, 4,
                     static_cast<int32_t>(original().weapon(a.stations.station[i].weapon))});
    }
    return f;
}
} // namespace

TEST_CASE("original: an aircraft's states written and read, another computer's aircraft flown by them")
{
    if (!available())
    {
        return;
    }
    const FpuAsTheGame fpu;
    Original& o = original();
    World& world = *o.world;
    Random random;
    Comparison written("an aircraft's state written");
    Comparison readBack("another computer's aircraft: a state read");
    Comparison flown("another computer's aircraft: its steps");
    ObjectStates states;
    states.begin();
    o.put<int32_t>(kPoseClock, 0);
    o.put<int32_t>(kPoseCount, 0);
    const auto sender = std::make_unique<AiAircraft>();
    alignas(8) static std::array<uint8_t, kRemoteSize + 16> theirs{};
    alignas(8) static std::array<uint8_t, 512> theirBytes{};
    std::array<uint8_t, 512> ourBytes{};
    RemoteAircraft* ours = nullptr;
    uint32_t clock = 1000;

    for (size_t n = 0; n < kStates; ++n)
    {
        const bool whole = ours == nullptr || random.chance(8);
        clock += 2;
        world.clock = clock;
        o.put<uint32_t>(kClock, clock);
        if (whole)
        {
            randomAircraft(random, *sender, world, o.weapons);
            sender->changed = kStateAll;
        }
        else
        {
            // Flown on a little, some things changed.
            const Vector3s v = sender->velocity;
            sender->pose.position = {sender->pose.position.x + 2 * v.x + random.range(-40, 40),
                                     sender->pose.position.y + 2 * v.y + random.range(-40, 40),
                                     sender->pose.position.z + 2 * v.z + random.range(-40, 40)};
            if (random.chance(20))
            {
                sender->velocity = randomVelocity(random);
                sender->pose.axes =
                    axesFromAngles(world.game.trigTables(), static_cast<int16_t>(random.range(0, 0x3FFF)),
                                   static_cast<int16_t>(random.range(-0xFFF, 0xFFF)),
                                   static_cast<int16_t>(random.range(-0x1FFF, 0x1FFF)));
            }
            sender->alpha = static_cast<int16_t>(random.range(-0x800, 0x1000));
            if (random.chance(10))
            {
                sender->switches.on = static_cast<uint16_t>(random.range(0, 0x7F));
                sender->switches.moving = static_cast<uint16_t>(sender->switches.moving | Switches::kChanged);
            }
            if (random.chance(10))
            {
                sender->stations.emptied = static_cast<uint16_t>(random.next() & 0xFFF);
            }
            if (random.chance(5))
            {
                sender->ecm = static_cast<uint8_t>(random.next());
                sender->reportedTo = static_cast<uint8_t>(random.next());
            }
            sender->pilotOutToSend = random.chance(2);
        }

        // Written by both.
        OriginalSender their;
        their.from(*sender);
        Buffer buffer{address(theirBytes.data()), address(theirBytes.data()), static_cast<uint32_t>(theirBytes.size())};
        const std::array<uint32_t, 1> argument{address(&buffer)};
        const OriginalResult wrote = o.image.callThis(kWriteState, address(their.bytes.data()), argument.data(), 1);
        REQUIRE(wrote.exception == 0);
        const size_t size = buffer.cursor - buffer.start;
        ByteWriter out(ourBytes);
        REQUIRE(states.write(world, *sender, out));
        written.call();
        written.same(static_cast<int64_t>(out.size()), static_cast<int64_t>(size), "size", n);
        for (size_t i = 0; i < size && i < out.size(); ++i)
        {
            written.same(ourBytes[i], theirBytes[i], text("byte %u", static_cast<unsigned>(i)).c_str(), n);
        }
        written.same(sender->changed, their.bytes[remoteAt::kChanged], "changed", n);

        // Read by both from the original's bytes.
        const int32_t lag = random.chance(10) ? random.range(-6, 0) : random.range(0, 6);
        o.put<int32_t>(kLagSteps, lag);
        ByteReader in(std::span<const uint8_t>(theirBytes).first(size));
        if (whole)
        {
            o.remotes->reset();
            ours = static_cast<RemoteAircraft*>(ObjectStates::make(world, in, lag));
            REQUIRE(ours != nullptr);
            theirs.fill(0);
            poke(theirs.data(), at::kVtable, o.mapped(kRemoteAircraftVtable));
            const Vector3i up{0, 0x20000, 0};
            poke(theirs.data(), remoteAt::kStateAxesFine, up);
            poke(theirs.data(), remoteAt::kStateAxesFine + 12, up);
        }
        else
        {
            REQUIRE(ObjectStates::read(world, *ours, in, lag) == ObjectStates::Read::Done);
        }
        CHECK(in.left() == 0);
        buffer.cursor = buffer.start;
        const OriginalResult read = o.image.callThis(kReadState, address(theirs.data()), argument.data(), 1);
        REQUIRE(read.exception == 0);
        readBack.call();
        for (const Field& field : fieldsOf(*ours))
        {
            compareField(field, theirs.data(), std::string(), readBack, n);
        }

        // Flown on by both.
        const int32_t steps = random.chance(3) ? 200 : random.range(1, 4);
        const bool older = random.chance(30);
        for (int32_t s = 0; s < steps; ++s)
        {
            const int32_t end = ours->step(world) == StepResult::Finished ? 1 : 0;
            const OriginalResult stepped = o.image.callThis(kStep, address(theirs.data()));
            flown.call();
            if (stepped.exception != 0)
            {
                flown.skip();
                continue;
            }
            flown.same(end, static_cast<int32_t>(stepped.eax), "the result", n);
            if (older)
            {
                ours->oldStep(world);
                o.image.callThis(kOldStep, address(theirs.data()));
            }
            else
            {
                for (int32_t i = 0; i < 8; ++i)
                {
                    ours->flightModelStep(world);
                    o.image.callThis(kFlightModelStep, address(theirs.data()));
                }
            }
        }
        for (const Field& field : fieldsOf(*ours))
        {
            compareField(field, theirs.data(), std::string(), flown, n);
        }
        // What differs would differ from here on: both start anew.
        if ((ours->flags & kObjectNotRemovable) == 0)
        {
            ours = nullptr;
        }
    }
    written.check();
    readBack.check();
    flown.check();
}
