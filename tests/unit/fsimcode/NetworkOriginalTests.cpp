// The network game's states of the objects and another computer's aircraft against the original's own routines, run
// from the player's FSIM.LBB (Windows x86, with the game folder given to CMake as REBORN_GAME_DIR; without it the cases
// say so and pass): the same object written by both, byte for byte; the state read by both, whole and in parts; an
// aircraft's steps flown after it (.claude/docs/network.md "Objects' states", "The other player's aircraft").
#include "data/FsimTables.h"
#include "data/SimTables.h"
#include "data/WeaponTables.h"
#include "net/ObjectStates.h"
#include "sim/AiAircraft.h"
#include "sim/DropBody.h"
#include "sim/Effect.h"
#include "sim/EjectionSeat.h"
#include "sim/GameData.h"
#include "sim/GroundObjects.h"
#include "sim/GuidedBody.h"
#include "sim/Hits.h"
#include "sim/MapCells.h"
#include "sim/RemoteAircraft.h"
#include "sim/Shell.h"
#include "sim/Trail.h"
#include "sim/WeaponStore.h"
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
#include <type_traits>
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
constexpr uint32_t kNewDrawn = 0x419E00;       // cdecl (size): a decoy's trail
constexpr uint32_t kAddObject = 0x42E120;      // cdecl (object*)
constexpr uint32_t kFindObject = 0x42E490;     // cdecl (id)
constexpr uint32_t kFindNearest = 0x403A90;    // cdecl (reference* out, z, x, radius, flags, not flags)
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
constexpr uint32_t kViewObject = 0x51AFDC; // the outside view's object, a counted reference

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

// ---- The other classes: the ground units, the weapons, the effects, the ejection seat ----

namespace
{
constexpr size_t kBodies = 20000; // states of a class written and read
constexpr uint32_t kRefusedByOriginal = 0xFFFFFF00;

// The classes' virtual tables and their slots of the states.
constexpr uint32_t kShellVtable = 0x45EBB0;
constexpr uint32_t kDropBodyVtable = 0x45E1E8;
constexpr uint32_t kGuidedBodyVtable = 0x45E4B0;
constexpr uint32_t kEffectVtable = 0x45E670;
constexpr uint32_t kDroppedStoreVtable = 0x45E6C0;
constexpr uint32_t kSeatVtable = 0x45E808;
constexpr uint32_t kReadUnitVtable = 0x45E2A8; // what another computer's unit is read into
// GroundClass from Combat on; without the SAM site, which neither program sends or makes from a state.
constexpr std::array<uint32_t, 7> kUnitVtables{0x45E2F8, 0x45E8C0, 0x45E960, 0x45E9B0, 0x45E910, 0x45EA50, 0x45EA00};
constexpr uint32_t kWriteSlot = 0x18;
constexpr uint32_t kReadSlot = 0x1C;
constexpr uint32_t kGroundUnitTypeSize = 0x24;

// The fields' places the aircraft's list does not name.
namespace bodyAt
{
constexpr uint32_t kDrawn = 0x31;
constexpr uint32_t kHeading = 0x8D;
constexpr uint32_t kCreated = 0xA2;
constexpr uint32_t kUnitType = 0xBF; // an address
constexpr uint32_t kShellLifetime = 0xA6;
constexpr uint32_t kShellVelocityFine = 0xAA;
constexpr uint32_t kShellWeapon = 0xB6; // an address
constexpr uint32_t kShellCollision = 0xBA;
constexpr uint32_t kShellShooter = 0xC0;
constexpr uint32_t kDropState = 0xA6;
constexpr uint32_t kDropDirection = 0xA8;
constexpr uint32_t kDropFallFine = 0xAE;
constexpr uint32_t kDropWeapon = 0xB2; // an address
constexpr uint32_t kDropFastestFall = 0xB6;
constexpr uint32_t kDropNoseTurn = 0xBA;
constexpr uint32_t kDropDeceleration = 0xBE;
constexpr uint32_t kDropLevelSpeed = 0xC2;
constexpr uint32_t kDropAge = 0xC6;
constexpr uint32_t kDropLevelSteps = 0xCA;
constexpr uint32_t kDropReleaseX = 0xCE;
constexpr uint32_t kDropReleaseZ = 0xD2;
constexpr uint32_t kDropCollision = 0xD6;
constexpr uint32_t kDropShooter = 0xDC;
constexpr uint32_t kGuidedAge = 0xA6;
constexpr uint32_t kGuidedTerrainIn = 0xAA;
constexpr uint32_t kGuidedState = 0xAE;
constexpr uint32_t kGuidedTarget = 0xB0; // an address
constexpr uint32_t kGuidedOwner = 0xB4;  // an address
constexpr uint32_t kGuidedTargetDistance = 0xB8;
constexpr uint32_t kGuidedHoldHeight = 0xBC;
constexpr uint32_t kGuidedCollision = 0xC0;
constexpr uint32_t kGuidedWeapon = 0xC6; // an address
constexpr uint32_t kGuidedMotor = 0xCA;  // an address
constexpr uint32_t kGuidedShooter = 0xCE;
constexpr uint32_t kEffectAge = 0xA6;
constexpr uint32_t kEffectLifetime = 0xAA;
constexpr uint32_t kEffectScale = 0xAE;
constexpr uint32_t kEffectDrag = 0xB2;
constexpr uint32_t kEffectFine = 0xB6;
constexpr uint32_t kSeatState = 0xA6; // 16 bits: bit 0 a parachute to come
constexpr uint32_t kSeatPhase = 0xA8;
constexpr uint32_t kSeatAge = 0xA9;
constexpr uint32_t kSeatFine = 0xAD;
} // namespace bodyAt

class Mark final : public SimObject
{
};

// The objects a guided body names: three both computers know, one only its own computer does, and an object of the map
// (the point on the ground it goes to). Each with an object of the original's layout.
struct Named
{
    static constexpr size_t kKnown = 3;
    std::array<Mark, kKnown + 1> ours;
    alignas(8) std::array<std::array<uint8_t, 0x100>, kKnown + 1> theirs{};
    // The sender's point, and the map's object as the original's query gives it.
    Mark point;
    alignas(8) std::array<uint8_t, 0x100> theirPoint{};
    alignas(8) std::array<uint8_t, 0x100> theirMapObject{};
    Vector3i mapObject{}; // where it stands
    uint32_t queries = 0;
    uint32_t trails = 0; // asked for by the original
};

Named& named()
{
    static Named* n = new Named;

    return *n;
}

uint32_t theirsOf(const SimObject* object)
{
    const Named& n = named();

    for (size_t i = 0; i < n.ours.size(); ++i)
    {
        if (object == &n.ours[i])
        {
            return address(n.theirs[i].data());
        }
    }

    if (object == &n.point)
    {
        return address(n.theirPoint.data());
    }

    return object != nullptr && object->groundObject() != nullptr ? address(n.theirMapObject.data()) : 0;
}

void* __cdecl hookFindObject(int32_t id)
{
    Named& n = named();

    for (size_t i = 0; i < Named::kKnown; ++i)
    {
        if (n.ours[i].id == static_cast<uint16_t>(id))
        {
            return n.theirs[i].data();
        }
    }

    return nullptr;
}

void __cdecl hookFindNearest(uint32_t* out, int32_t z, int32_t x, int32_t radius, uint32_t flags, uint32_t notFlags)
{
    Named& n = named();

    ++n.queries;
    CHECK(radius == 0xA0);
    CHECK((flags & 0xFFFF) == 0);
    CHECK((notFlags & 0xFFFF) == 0);
    *out = x == n.mapObject.x && z == n.mapObject.z ? address(n.theirMapObject.data()) : 0;
}

void* __cdecl hookNewDrawn(uint32_t)
{
    ++named().trails;
    return nullptr;
}

void __cdecl hookAddObject(void*) {}

// The image and the world with what these classes need besides.
struct Bodies
{
    std::unique_ptr<WeaponStore> weapons = std::make_unique<WeaponStore>();
    std::unique_ptr<TrailStore> trails = std::make_unique<TrailStore>();
    std::unique_ptr<EffectStore> effects = std::make_unique<EffectStore>();
    std::unique_ptr<HitStore> hits = std::make_unique<HitStore>();
    std::unique_ptr<GroundStore> ground = std::make_unique<GroundStore>();
    std::vector<uint8_t> shells; // the weapon types by what they make
    std::vector<uint8_t> dropBodies;
    std::vector<uint8_t> guidedBodies;

    // A weapon type the tables do not have: its number is all of it that is read.
    alignas(8) std::array<std::array<uint8_t, 8>, 256> noTypes{};
};

Bodies& bodies()
{
    static Bodies* loaded = []
    {
        Bodies* b = new Bodies;
        Original& o = original();
        World& w = *o.world;

        w.version = data::MissionVersion::FM12;
        w.weaponStore = b->weapons.get();
        w.trailStore = b->trails.get();
        w.effectStore = b->effects.get();
        w.hitStore = b->hits.get();
        w.groundStore = b->ground.get();

        for (const int32_t slot : o.weapons)
        {
            switch (o.game.weapons.types[static_cast<size_t>(slot)].category())
            {
            case data::WeaponCategory::Gun:
            case data::WeaponCategory::Rocket:
                b->shells.push_back(static_cast<uint8_t>(slot));
                break;
            case data::WeaponCategory::Bomb:
                b->dropBodies.push_back(static_cast<uint8_t>(slot));
                break;
            case data::WeaponCategory::Missile:
                b->guidedBodies.push_back(static_cast<uint8_t>(slot));
                break;
            default:
                break;
            }
        }

        for (size_t i = 0; i < b->noTypes.size(); ++i)
        {
            b->noTypes[i][0] = static_cast<uint8_t>(i);
        }

        o.lead(kNewDrawn, reinterpret_cast<const void*>(&hookNewDrawn));
        o.lead(kAddObject, reinterpret_cast<const void*>(&hookAddObject));
        o.lead(kFindObject, reinterpret_cast<const void*>(&hookFindObject));
        o.lead(kFindNearest, reinterpret_cast<const void*>(&hookFindNearest));
        o.put<uint32_t>(kViewObject, 1); // no body's owner

        Named& n = named();

        for (size_t i = 0; i < n.ours.size(); ++i)
        {
            if (i < Named::kKnown)
            {
                w.objects.add(n.ours[i]);
            }
            else
            {
                n.ours[i].id = 0x7ABC;
            }

            poke(n.theirs[i].data(), at::kRefCount, 1000000);
            poke(n.theirs[i].data(), at::kId, n.ours[i].id);
        }

        poke(n.theirPoint.data(), at::kRefCount, 1000000);
        poke(n.theirMapObject.data(), at::kRefCount, 1000000);

        // One object of the map, where the reader looks for the point.
        b->ground->reset(nullptr, &o.game.kinds, 0);

        const Vector3i at{0x00500000, 0, 0x00700000};

        b->ground->cells.addObject(5, at, 0, 0);

        const NearestGround nearest = findNearestGround(b->ground->cells, o.game.kinds, at.z, at.x, 0xA0, 0, 0);

        REQUIRE(nearest.entry != nullptr);
        n.mapObject = nearest.position;

        return b;
    }();

    return *loaded;
}

uint32_t weaponAddress(uint8_t slot)
{
    const uint32_t type = slot < 0x45 ? original().weapon(slot) : 0u;

    return type != 0 ? type : address(bodies().noTypes[slot].data());
}

// ---- The fields as the original holds them ----

int64_t signed16(uint16_t value)
{
    return static_cast<int16_t>(value);
}

int64_t signed32(uint32_t value)
{
    return static_cast<int32_t>(value);
}

void addObject(std::vector<Field>& f, const SimObject& a)
{
    f.reserve(96);

    static constexpr std::array<const char*, 3> kAxes{"pose.axis0", "pose.axis1", "pose.axis2"};
    static constexpr std::array<const char*, 3> kDrawnAxes{"drawn.axis0", "drawn.axis1", "drawn.axis2"};
    static constexpr std::array<const char*, 3> kFineAxes{"fine.axis0", "fine.axis1", "fine.axis2"};

    for (uint32_t i = 0; i < 3; ++i)
    {
        addVector(f, kAxes[i], at::kPose + 6 * i, a.pose.axes.axis[i]);
        addVector(f, kDrawnAxes[i], bodyAt::kDrawn + 6 * i, a.drawn.axes.axis[i]);
        addVector(f, kFineAxes[i], at::kPoseFine + 12 * i, a.poseFine.axes.axis[i]);
    }

    addVector(f, "pose.position", at::kPose + 0x12, a.pose.position);
    addVector(f, "drawn.position", bodyAt::kDrawn + 0x12, a.drawn.position);
    addVector(f, "fine.position", at::kPoseFine + 0x24, a.poseFine.position);
    addVector(f, "velocity", at::kVelocity, a.velocity);
    f.push_back({"kind", "", remoteAt::kKind, 4, signed32(a.kind)});
    f.push_back({"side", "", at::kSide, 1, static_cast<int8_t>(a.side)});
    f.push_back({"health", "", at::kHealth, 4, a.health});
    f.push_back({"flags", "", at::kFlags, 4, signed32(a.flags)});
    f.push_back({"ecm", "", remoteAt::kEcm, 1, static_cast<int8_t>(a.ecm)});
    f.push_back({"reportedTo", "", at::kReportedTo, 1, static_cast<int8_t>(a.reportedTo)});
    f.push_back({"speed", "", at::kSpeed, 4, a.speed});
}

void addCollision(std::vector<Field>& f, uint32_t place, const Collision& c)
{
    f.push_back({"collision.countdown", "", place, 2, c.countdown});
    f.push_back({"collision.flags", "", place + 2, 1, static_cast<int8_t>(c.flags)});
    f.push_back({"collision.groundIn", "", place + 3, 1, static_cast<int8_t>(c.groundIn)});
    f.push_back({"collision.cellObjectsIn", "", place + 4, 1, static_cast<int8_t>(c.cellObjectsIn)});
    f.push_back({"collision.objectsIn", "", place + 5, 1, static_cast<int8_t>(c.objectsIn)});
}

std::vector<Field> bodyFields(const GroundObject& a)
{
    std::vector<Field> f;

    addObject(f, a);
    f.push_back({"type", "", bodyAt::kUnitType, 4,
                 signed32(original().mapped(data::kGroundUnitTypesAddress) + a.type * kGroundUnitTypeSize)});
    f.push_back({"heading", "", bodyAt::kHeading, 4, a.heading});

    return f;
}

std::vector<Field> bodyFields(const Shell& a)
{
    std::vector<Field> f;

    addObject(f, a);
    f.push_back({"created", "", bodyAt::kCreated, 4, signed32(a.created)});
    f.push_back({"lifetime", "", bodyAt::kShellLifetime, 4, a.lifetime});
    addVector(f, "velocityFine", bodyAt::kShellVelocityFine, a.velocityFine);
    f.push_back({"weapon", "", bodyAt::kShellWeapon, 4, signed32(weaponAddress(a.weaponType))});
    addCollision(f, bodyAt::kShellCollision, a.collision);
    f.push_back({"shooter", "", bodyAt::kShellShooter, 2, signed16(a.shooterId)});

    return f;
}

std::vector<Field> bodyFields(const DropBody& a)
{
    std::vector<Field> f;

    addObject(f, a);
    f.push_back({"created", "", bodyAt::kCreated, 4, signed32(a.created)});
    f.push_back({"state", "", bodyAt::kDropState, 2, a.state});
    addVector(f, "direction", bodyAt::kDropDirection, a.direction);
    f.push_back({"fallFine", "", bodyAt::kDropFallFine, 4, a.fallFine});
    f.push_back({"weapon", "", bodyAt::kDropWeapon, 4, signed32(weaponAddress(a.weaponType))});
    f.push_back({"fastestFall", "", bodyAt::kDropFastestFall, 4, a.fastestFall});
    f.push_back({"noseTurn", "", bodyAt::kDropNoseTurn, 4, a.noseTurn});
    f.push_back({"deceleration", "", bodyAt::kDropDeceleration, 4, a.deceleration});
    f.push_back({"levelSpeed", "", bodyAt::kDropLevelSpeed, 4, a.levelSpeed});
    f.push_back({"age", "", bodyAt::kDropAge, 4, a.age});
    f.push_back({"levelSteps", "", bodyAt::kDropLevelSteps, 4, a.levelSteps});
    f.push_back({"releaseX", "", bodyAt::kDropReleaseX, 4, a.releaseX});
    f.push_back({"releaseZ", "", bodyAt::kDropReleaseZ, 4, a.releaseZ});
    addCollision(f, bodyAt::kDropCollision, a.collision);
    f.push_back({"shooter", "", bodyAt::kDropShooter, 2, signed16(a.shooterId)});

    return f;
}

std::vector<Field> bodyFields(const GuidedBody& a)
{
    std::vector<Field> f;

    addObject(f, a);
    f.push_back({"created", "", bodyAt::kCreated, 4, signed32(a.created)});
    f.push_back({"age", "", bodyAt::kGuidedAge, 4, a.age});
    f.push_back({"terrainIn", "", bodyAt::kGuidedTerrainIn, 4, a.terrainIn});
    f.push_back({"state", "", bodyAt::kGuidedState, 2, signed16(a.state)});
    f.push_back({"target", "", bodyAt::kGuidedTarget, 4, signed32(theirsOf(a.target.get()))});
    f.push_back({"owner", "", bodyAt::kGuidedOwner, 4, signed32(theirsOf(a.owner.get()))});
    f.push_back({"targetDistance", "", bodyAt::kGuidedTargetDistance, 4, a.targetDistance});
    f.push_back({"holdHeight", "", bodyAt::kGuidedHoldHeight, 4, a.holdHeight});
    addCollision(f, bodyAt::kGuidedCollision, a.collision);
    f.push_back({"weapon", "", bodyAt::kGuidedWeapon, 4, signed32(weaponAddress(a.weaponType))});
    f.push_back({"motor", "", bodyAt::kGuidedMotor, 4,
                 signed32(original().mapped(data::kMotorTablesAddress) + static_cast<uint32_t>(a.motor))});
    f.push_back({"shooter", "", bodyAt::kGuidedShooter, 2, signed16(a.shooterId)});

    return f;
}

std::vector<Field> bodyFields(const Effect& a)
{
    std::vector<Field> f;

    addObject(f, a);
    f.push_back({"created", "", bodyAt::kCreated, 4, signed32(a.created)});
    f.push_back({"age", "", bodyAt::kEffectAge, 4, a.age});
    f.push_back({"lifetime", "", bodyAt::kEffectLifetime, 4, a.lifetime});
    f.push_back({"scale", "", bodyAt::kEffectScale, 4, a.scale});
    f.push_back({"drag", "", bodyAt::kEffectDrag, 4, a.drag});
    addVector(f, "velocityFine", bodyAt::kEffectFine, a.velocityFine);

    return f;
}

std::vector<Field> bodyFields(const EjectionSeat& a)
{
    std::vector<Field> f;

    addObject(f, a);
    f.push_back({"created", "", bodyAt::kCreated, 4, signed32(a.created)});
    f.push_back({"state", "", bodyAt::kSeatState, 2, a.parachuteToCome ? 1 : 0});
    f.push_back({"phase", "", bodyAt::kSeatPhase, 1, static_cast<int8_t>(a.phase)});
    f.push_back({"age", "", bodyAt::kSeatAge, 4, a.age});
    addVector(f, "velocityFine", bodyAt::kSeatFine, a.velocityFine);

    return f;
}

// ---- The objects sent, everything of them at random ----

// Now and then more than the 16 bits sent.
int32_t randomShort(Random& r)
{
    return r.chance(10) ? static_cast<int32_t>(r.next()) : r.range(-0x8000, 0x7FFF);
}

Vector3i randomFine(Random& r)
{
    return {static_cast<int32_t>(r.next()), static_cast<int32_t>(r.next()), static_cast<int32_t>(r.next())};
}

void randomPlace(Random& r, SimObject& a)
{
    a.pose.axes =
        axesFromAngles(original().world->game.trigTables(), static_cast<int16_t>(r.range(0, 0x3FFF)),
                       static_cast<int16_t>(r.range(-0xFFF, 0xFFF)), static_cast<int16_t>(r.range(-0x1FFF, 0x1FFF)));
    a.pose.position = {r.range(-20000000, 20000000), r.range(-100, 600000), r.range(-20000000, 20000000)};
    a.velocity = randomVelocity(r);
}

void randomObject(Random& r, SimObject& a)
{
    a.kind = static_cast<uint32_t>(r.range(1, static_cast<int32_t>(data::kObjectKinds) - 1));
    a.side = static_cast<uint8_t>(r.range(0, 4));
    a.health = r.range(-100, 700);
    a.flags = r.next() & ~uint32_t{kObjectAircraft | kObjectPlayer | kObjectOnGround};
    a.ecm = static_cast<uint8_t>(r.next());
    a.reportedTo = static_cast<uint8_t>(r.next());
    randomPlace(r, a);
}

void randomWeapon(Random& r, Weapon& a, const std::vector<uint8_t>& types)
{
    randomObject(r, a);
    a.created = r.next();
    a.weaponType = types[r.next() % types.size()];
    a.shooterId = static_cast<uint16_t>(r.next());
    a.collision.countdown = static_cast<int16_t>(r.next());
    a.collision.flags = static_cast<uint8_t>(r.next());
}

// A number that is no weapon type's: refused by both.
void sometimesNoType(Random& r, Weapon& a)
{
    if (r.chance(4))
    {
        a.weaponType = static_cast<uint8_t>(r.chance(30) ? 0 : r.range(0x45, 0xFF));
    }
}

void randomBody(Random& r, GroundObject& a)
{
    randomObject(r, a);
    a.flags |= r.chance(50) ? uint32_t{kObjectOnGround} : 0u;
    a.unitClass = static_cast<GroundClass>(r.range(1, static_cast<int32_t>(kUnitVtables.size())));
    a.type = static_cast<uint8_t>(r.chance(96) ? r.range(0, 0x1D) : r.range(0x1E, 0x60));
}

void randomBody(Random& r, Shell& a)
{
    randomWeapon(r, a, bodies().shells);
    sometimesNoType(r, a);
    a.lifetime = static_cast<int32_t>(r.next());
    a.velocityFine = randomFine(r);
}

void randomBody(Random& r, DropBody& a)
{
    randomWeapon(r, a, bodies().dropBodies); // (the original takes any number here: this program refuses it)
    a.state = static_cast<int16_t>(r.range(0, 2));
    a.direction = {static_cast<int16_t>(r.next()), 0, static_cast<int16_t>(r.next())};
    a.fallFine = static_cast<int32_t>(r.next());
    a.deceleration = randomShort(r);
    a.levelSteps = randomShort(r);
    a.age = randomShort(r);
    a.releaseX = static_cast<int32_t>(r.next());
    a.releaseZ = static_cast<int32_t>(r.next());
}

void randomTarget(Random& r, GuidedBody& a)
{
    Named& n = named();

    if ((a.state & GuidedBody::kAtPoint) != 0)
    {
        n.point.pose.position = n.mapObject;

        if (r.chance(20))
        {
            n.point.pose.position.x += r.range(0x200, 100000) * 8; // out of the reader's reach
        }

        a.target.set(&n.point);
        poke(n.theirPoint.data(), at::kPose + 0x12, n.point.pose.position);

        return;
    }

    const int32_t which = r.range(0, 9);

    a.target.set(which == 0   ? nullptr
                 : which == 1 ? &n.ours[Named::kKnown]
                              : &n.ours[static_cast<size_t>(which) % Named::kKnown]);
}

void randomBody(Random& r, GuidedBody& a)
{
    Named& n = named();

    randomWeapon(r, a, bodies().guidedBodies);
    sometimesNoType(r, a);
    a.age = randomShort(r);
    a.terrainIn = randomShort(r);
    a.state = static_cast<uint16_t>(r.range(0, 0x1F));
    a.targetDistance = static_cast<int32_t>(r.next());
    a.holdHeight = randomShort(r);
    randomTarget(r, a);
    a.owner.set(&n.ours[r.next() % n.ours.size()]);
}

void randomBody(Random& r, Effect& a)
{
    randomObject(r, a);
    a.kind = r.chance(30) ? uint32_t{kKindDecoy} : a.kind;
    a.created = r.next();
    a.age = randomShort(r);
    a.lifetime = randomShort(r);
    a.scale = randomShort(r);
    a.drag = randomShort(r);
    a.velocityFine = randomFine(r);
    a.droppedStore = r.chance(30);
}

void randomBody(Random& r, EjectionSeat& a)
{
    randomObject(r, a);
    a.created = r.next();
}

uint32_t vtableOf(const GroundObject& a)
{
    return kUnitVtables[static_cast<size_t>(a.unitClass) - 1];
}

uint32_t vtableOf(const Shell&)
{
    return kShellVtable;
}

uint32_t vtableOf(const DropBody&)
{
    return kDropBodyVtable;
}

uint32_t vtableOf(const GuidedBody&)
{
    return kGuidedBodyVtable;
}

uint32_t vtableOf(const Effect& a)
{
    return a.droppedStore ? kDroppedStoreVtable : kEffectVtable;
}

uint32_t vtableOf(const EjectionSeat&)
{
    return kSeatVtable;
}

// What is sent of an object known already, with some of it changed.
uint8_t changeSome(Random& r, SimObject& a)
{
    randomPlace(r, a);
    a.ecm = static_cast<uint8_t>(r.next());
    a.reportedTo = static_cast<uint8_t>(r.next());

    return static_cast<uint8_t>(r.next() & (kStateEcm | kStatePose));
}

uint8_t changeMore(Random& r, SimObject& a)
{
    return changeSome(r, a);
}

uint8_t changeMore(Random& r, GuidedBody& a)
{
    const uint8_t parts = changeSome(r, a);

    // (Another target is another object: the original sends an object's id here, never a point.)
    a.state = static_cast<uint16_t>(r.range(0, 0xF));
    a.age = randomShort(r);
    randomTarget(r, a);

    return static_cast<uint8_t>(parts | (r.next() & kStateTarget));
}

// The object read is let go: its slot, what it held and its trail.
template <typename T>
void letGo(World& world, T& object)
{
    if constexpr (std::is_same_v<T, GuidedBody>)
    {
        object.target.set(nullptr);
        object.owner.set(nullptr);
    }

    for (SimObject* other = world.objects.first(); other != nullptr;)
    {
        SimObject* const next = other->next();

        if (other->trail() != nullptr)
        {
            other->flags &= ~uint32_t{kObjectNotRemovable};
            world.objects.remove(*other);
        }

        other = next;
    }

    Bodies& b = bodies();

    b.trails->made = {};
    b.effects->made = {};
    b.hits->seats.made = {};
    b.weapons->shells.made = {};
    b.weapons->dropBodies.made = {};
    b.weapons->guidedBodies.made = {};
    b.ground->objectCount = 0;
}

// The original's routine in a slot of a class's virtual table, as its file names it.
uint32_t routineOf(uint32_t vtable, uint32_t slot)
{
    Original& o = original();
    uint32_t routine = 0;

    std::memcpy(&routine, o.image.bytesAt(vtable + slot), 4);

    return routine - o.mapped(kOperatorNew) + kOperatorNew;
}

uint32_t trailsOf(const World& world)
{
    uint32_t count = 0;

    for (const SimObject* object = world.objects.first(); object != nullptr; object = object->next())
    {
        count += object->trail() != nullptr ? 1u : 0u;
    }

    return count;
}

template <typename T>
void compareClass(const char* name, uint32_t readVtable)
{
    if (!available())
    {
        return;
    }

    const FpuAsTheGame fpu;
    Original& o = original();
    World& world = *o.world;

    bodies();

    Random random;
    const std::string writtenName = std::string(name) + ": a state written";
    const std::string readName = std::string(name) + ": a state read";
    Comparison written(writtenName.c_str());
    Comparison readBack(readName.c_str());
    ObjectStates states;

    states.begin();

    const auto sender = std::make_unique<T>();

    alignas(8) std::array<uint8_t, 0x100> theirSender{};
    alignas(8) std::array<uint8_t, 0x100> theirs{};
    alignas(8) std::array<uint8_t, 256> theirBytes{};

    std::array<uint8_t, 256> ourBytes{};
    T* ours = nullptr;
    size_t refusals = 0;
    size_t parts = 0;

    for (size_t n = 0; n < kBodies; ++n)
    {
        const bool whole = ours == nullptr || random.chance(30);

        if (whole)
        {
            randomBody(random, *sender);
            sender->changed = kStateAll;
        }
        else
        {
            sender->changed = changeMore(random, *sender);
        }

        // Written by both.
        theirSender.fill(0);

        for (const Field& field : bodyFields(*sender))
        {
            writeField(theirSender.data(), field);
        }

        const uint32_t vtable = vtableOf(*sender);

        poke(theirSender.data(), at::kVtable, o.mapped(vtable));
        poke(theirSender.data(), remoteAt::kChanged, sender->changed);

        Buffer buffer{address(theirBytes.data()), address(theirBytes.data()), static_cast<uint32_t>(theirBytes.size())};
        const std::array<uint32_t, 1> argument{address(&buffer)};
        const OriginalResult wrote =
            o.image.callThis(routineOf(vtable, kWriteSlot), address(theirSender.data()), argument.data(), 1);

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

        written.same(sender->changed, theirSender[remoteAt::kChanged], "changed", n);

        int32_t theirFlags = 0;

        std::memcpy(&theirFlags, theirSender.data() + at::kFlags, 4);
        written.same(signed32(sender->flags), theirFlags, "the sender's flags", n);

        // Read by both from the original's bytes.
        const int32_t lag = random.chance(10) ? random.range(-6, 0) : random.range(0, 6);

        o.put<int32_t>(kLagSteps, lag);

        ByteReader in(std::span<const uint8_t>(theirBytes).first(size));
        ObjectStates::Read result = ObjectStates::Read::Done;

        named().trails = 0;

        if (whole)
        {
            if (ours != nullptr)
            {
                letGo(world, *ours);
            }

            ours = static_cast<T*>(ObjectStates::make(world, in, lag));
            result = ours != nullptr ? ObjectStates::Read::Done : ObjectStates::Read::Refused;
            theirs.fill(0);
            poke(theirs.data(), at::kVtable, o.mapped(readVtable != 0 ? readVtable : vtable));
            poke(theirs.data(), at::kRefCount, 1000000);
        }
        else
        {
            result = ObjectStates::read(world, *ours, in, lag);
            ++parts;
        }

        buffer.cursor = buffer.start;

        const OriginalResult read = o.image.callThis(routineOf(readVtable != 0 ? readVtable : vtable, kReadSlot),
                                                     address(theirs.data()), argument.data(), 1);

        REQUIRE(read.exception == 0);
        readBack.call();
        readBack.same(result == ObjectStates::Read::Refused, read.eax == kRefusedByOriginal, "refused", n);
        readBack.same(result == ObjectStates::Read::Gone, (read.eax & 0xFF) == 0 && read.eax != kRefusedByOriginal,
                      "gone", n);

        if (result == ObjectStates::Read::Refused || ours == nullptr)
        {
            ++refusals;
            ours = nullptr;
            letGo(world, *sender);

            continue;
        }

        CHECK(in.left() == 0);
        readBack.same(whole ? trailsOf(world) : 0u, named().trails, "a trail made", n);

        for (const Field& field : bodyFields(*ours))
        {
            compareField(field, theirs.data(), std::string(), readBack, n);
        }
    }

    MESSAGE(std::string(name) << ": " << refusals << " refused by both, " << parts << " read in parts");
    CHECK(parts > 1000);

    if (ours != nullptr)
    {
        letGo(world, *ours);
    }

    letGo(world, *sender);
    written.check();
    readBack.check();
}
} // namespace

TEST_CASE("original: a ground unit's states written and read")
{
    compareClass<GroundObject>("a ground unit", kReadUnitVtable);
}

TEST_CASE("original: a shell's or a rocket's states written and read")
{
    compareClass<Shell>("a shell", 0);
}

TEST_CASE("original: a falling weapon's states written and read")
{
    compareClass<DropBody>("a falling weapon", 0);
}

TEST_CASE("original: a guided weapon's states written and read, its target an object or a point on the ground")
{
    compareClass<GuidedBody>("a guided weapon", 0);

    if (available())
    {
        CHECK(named().queries > 1000);
    }
}

TEST_CASE("original: an effect's states written and read, a decoy's trail made")
{
    compareClass<Effect>("an effect", 0);
}

TEST_CASE("original: the ejection seat's states written and read")
{
    compareClass<EjectionSeat>("the ejection seat", 0);
}
