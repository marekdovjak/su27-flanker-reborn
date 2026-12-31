// The simulation's tables in the player's FSIM.LBB, read at their places (.claude/docs/data.md "FSIM.LBB as data"):
// the aircraft types (the AI's numbers too), the airfields, the weapon types, the gear's contact, the moving parts'
// travel, the clouds' generator's first state and the clouds' kinds. Only what the simulation reads of each; nothing of
// the original is copied.
#pragma once

#include "core/FixedMath.h"
#include "core/Pose.h"
#include "core/Types.h"
#include "data/Mission.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>

namespace reborn::data
{

// The places of the tables in SCE 1.5's FSIM.LBB: addresses of its loaded image.
inline constexpr uint32_t kAircraftTypesAddress = 0x4663E0;   // 14 records
inline constexpr uint32_t kAirfieldSlotsAddress = 0x463708;   // 6 addresses of airfield records
inline constexpr uint32_t kOlderAirfieldAddress = 0x463608;   // the sixth slot's airfield for files below FM15
inline constexpr uint32_t kWeaponTypesAddress = 0x467D30;     // 70 addresses of weapon type records (0: none)
inline constexpr uint32_t kGearContactAddress = 0x463B84;     // the contact height, the pose's height, the point
inline constexpr uint32_t kSwitchTravelAddress = 0x465948;    // 7 16-bit travels
inline constexpr uint32_t kSideKindsAddress = 0x465918;       // three tables of 8 words: the kinds of a side's models
inline constexpr uint32_t kCloudGeneratorAddress = 0x47BAA0;  // the clouds' generator's state before any flight
inline constexpr uint32_t kCloudKindsAddress = 0x47BA80;      // 8 object kinds a cloud is drawn from
inline constexpr uint32_t kEngineNozzlesAddress = 0x4638B8;   // the player's two engines' nozzles, 6 bytes each
inline constexpr uint32_t kSmokeOffsetsAddress = 0x4638C8;    // the T key's two smoke trails' offsets, 8 bytes apart
inline constexpr uint32_t kCollisionPointsAddress = 0x4638D8; // the player's five collision points, 6 bytes each

// The ejection seat's motion, then (+0x10) its parachute's.
inline constexpr uint32_t kSeatMotionsAddress = 0x465718;
inline constexpr uint32_t kAiRadarModesAddress = 0x47BB00; // the AI aircraft's 6 radar modes, 0x10 bytes each

// The player's flight model's tables and its state before any flight (.claude/docs/flight-model.md).
inline constexpr uint32_t kSwitchEffectsAddress = 0x463868;  // 4 parts' {drag, lift, pitch moment} at full travel
inline constexpr uint32_t kThrustTableAddress = 0x463928;    // the engines' thrust by Mach
inline constexpr uint32_t kDragTableAddress = 0x4639C8;      // the drag polar and the lift slope by Mach
inline constexpr uint32_t kEmptyMassAddress = 0x463B70;      // the empty mass << 12, then the pressure's area factor
inline constexpr uint32_t kGroundAlphaMaxAddress = 0x463B92; // the largest angle of attack on the wheels
inline constexpr uint32_t kLimitTableAddress = 0x463B98;     // the roll gain and the angle of attack's limit by Mach
inline constexpr uint32_t kFlightDataAddress = 0x463C50;     // the engines' and the aerodynamics' state
inline constexpr uint32_t kAtmosphereAddress = 0x465770;     // the atmosphere before any weather record

// The pictures' pacing (.claude/docs/sim.md "The time loop").
inline constexpr uint32_t kFrameLevelsAddress = 0x462BB0;  // 18 levels {period, spare, times} (32-bit ms and counts)
inline constexpr uint32_t kFastTimeStepAddress = 0x462BA4; // the fast time's first advance a picture (ms)

inline constexpr size_t kAircraftTypes = 14;
inline constexpr size_t kAirfieldSlots = 6;
inline constexpr size_t kWeaponTypes = 70;
inline constexpr size_t kSwitchParts = 7;
inline constexpr size_t kCloudKinds = 8;
inline constexpr size_t kSwitchEffects = 4; // the gear, the flaps, the air brake, the chute
inline constexpr size_t kThrustRows = 8;    // the rows up to the next table; the last one's Mach above any flight's
inline constexpr size_t kDragRows = 15;
inline constexpr size_t kLimitRows = 9;
inline constexpr size_t kFrameLevels = 18;
inline constexpr size_t kAiRadarModes = 6;

#pragma pack(push, 1)

// An aircraft type (0x63 bytes). Speeds in the AI's speed units (an AI aircraft's speed), sines and cosines 2.14.
struct REBORN_PACKED AircraftTypeRecord
{
    uint32_t kind;               // the object kind its aircraft get
    uint32_t flags;              // the class (low 4 bits) and AircraftTypeFlag bits
    std::array<char, 8> name;    // up to its first 0 byte
    uint8_t unused10;            // read by nothing found
    uint16_t radarKind;          // the AI's radar (0: none; its low 4 bits the radar warning's kind of it)
    int32_t turnFactor;          // the AI's turn: its radius per speed squared, the bank it leans by
    int32_t rollRate;            // the AI's largest roll rate
    int32_t climbSine;           // the sine of the AI's steepest climb
    int32_t diveSine;            // of its steepest dive (negative)
    int32_t rotateSpeed;         // the take-off's speed where the nose comes up
    int32_t approachSpeed;       // the landing's speed at the runway (more by the final's distance)
    int32_t takeOffAcceleration; // the speed's change on the take-off roll
    int32_t brakeAcceleration;   // on the roll-out (negative)
    int32_t rotateAlpha;         // the angle of attack at the rotation and the touchdown
    int32_t acceleration;        // the speed's change the AI flies with
    int32_t groundHeight;        // the height its aircraft stand at on the ground
    int32_t ceiling;             // the highest the AI climbs to, in 192 units
    int32_t minSpeed;            // the AI's least indicated speed high up
    int32_t pitchRate;           // the AI's pitch limit at sea level
    int32_t cornerSpeed;         // the AI's pitch limit is highest at it
    int32_t unused4F;            // read by nothing found
    int32_t fuel;                // the AI's fuel at the start, in seconds
    uint32_t maxSpeeds;          // 8 x 16-bit: the AI's largest speed by its height's band (height >> 16, at most 7)
    uint32_t stationLayout;      // its stations' layout
    uint32_t pieceKinds;         // 4 x 16-bit: the kinds of its pieces when it breaks apart
};

// An airfield's first part (its record is 0x80 bytes): when its runway is free again and its approach's base.
struct REBORN_PACKED AirfieldRecord
{
    int32_t unused0;
    int16_t unused4;
    int32_t busyUntil; // the clock its runway is free again
    int32_t x;         // the runway's reference point
    int32_t y;
    int32_t z;
    int32_t length; // from the reference point to the touchdown, along the heading
    int32_t unused1A;
    int16_t heading; // the runway's heading (14 bits)
};

// A weapon type's first part, as far as its stations read it.
struct REBORN_PACKED WeaponTypeRecord
{
    uint8_t index;
    uint32_t kind; // its category in bits 8..15 (1 a gun, 2 a bomb, 3 rockets, 4 a missile, ...)
    std::array<char, 12> label;
    std::array<char, 12> name;
    uint8_t fireInterval;
    int32_t mass;
    uint8_t drag;      // the drag a store of it adds
    int32_t pylonKind; // the kind of the pylon it hangs on
    std::array<uint8_t, 6> warhead;
    int16_t shotKind; // the kind of what it fires or drops (read as 32 bits for a bomb)
    uint16_t shotKindHigh;
};

// The gear's contact with the ground (regime 0): the flight path's height there, the drawn pose's height, and the
// contact point in the aircraft's axes.
struct REBORN_PACKED GearContactRecord
{
    int32_t contactHeight;
    int32_t poseHeight;
    int16_t pointX;
    int16_t pointY;
    int16_t pointZ;
};

// A row of a table by Mach: the Mach number (0x1000 = 1) it starts at, then pairs of a value there and its change per
// 0x1000 of Mach above it.
template <size_t Pairs>
struct REBORN_PACKED MachRowRecord
{
    int32_t mach;
    std::array<int32_t, 2 * Pairs> values;
};

// The flight model's state as FSIM.LBB holds it before any flight (0x9C bytes): the engines' part, then the
// aerodynamics' (the addresses are the tables' rows in the loaded image).
struct REBORN_PACKED FlightDataRecord
{
    uint32_t thrustRow;      // the thrust table's row the engines start from
    int32_t afterburnerFuel; // the fuel flow per thrust with the afterburner
    int32_t fuelFlow;        // without it, scaled by the atmosphere
    int32_t deadEngineDrag;  // the drag of an engine without thrust
    int32_t maxThrust;
    int32_t afterburnerThrust;
    std::array<int32_t, 2> engineDrag;
    int32_t engineDragMean;
    std::array<int32_t, 2> thrust;
    int32_t meanThrust;
    int32_t fuel;
    std::array<int32_t, 2> rpm;
    std::array<int32_t, 2> temperature;
    std::array<uint32_t, 2> engineStep; // the engines' step routines (none before a flight)
    int32_t unused4C;
    uint32_t dragRow;
    uint32_t limitRow;
    int32_t betaSideForce;        // the side force per sideslip
    int32_t unused5C;             // read by nothing
    int32_t rudderYaw;            // the sideslip per rudder
    int32_t pitchStabilityBase;   // the pitch stability away from the ground
    int32_t pitchDamping;         // the damping of alpha's rate
    int32_t groundLift;           // the ground effect on the lift slope
    int32_t groundPitch;          // on the pitch stability
    std::array<int32_t, 10> aero; // the values the flight model computes (0 before a flight)
};

// A mode of an AI aircraft's radar.
struct REBORN_PACKED AiRadarModeRecord
{
    int32_t period;
    int16_t searchCosine;
    int16_t trackCosine;
    int16_t searchRange;
    int16_t trackRange;
    int32_t unusedC;
};

#pragma pack(pop)

static_assert(sizeof(AiRadarModeRecord) == 0x10);
static_assert(sizeof(AircraftTypeRecord) == 0x63);
static_assert(offsetof(AircraftTypeRecord, kind) == 0x00);
static_assert(offsetof(AircraftTypeRecord, flags) == 0x04);
static_assert(offsetof(AircraftTypeRecord, name) == 0x08);
static_assert(offsetof(AircraftTypeRecord, unused10) == 0x10);
static_assert(offsetof(AircraftTypeRecord, radarKind) == 0x11);
static_assert(offsetof(AircraftTypeRecord, turnFactor) == 0x13);
static_assert(offsetof(AircraftTypeRecord, rollRate) == 0x17);
static_assert(offsetof(AircraftTypeRecord, climbSine) == 0x1B);
static_assert(offsetof(AircraftTypeRecord, diveSine) == 0x1F);
static_assert(offsetof(AircraftTypeRecord, rotateSpeed) == 0x23);
static_assert(offsetof(AircraftTypeRecord, approachSpeed) == 0x27);
static_assert(offsetof(AircraftTypeRecord, takeOffAcceleration) == 0x2B);
static_assert(offsetof(AircraftTypeRecord, brakeAcceleration) == 0x2F);
static_assert(offsetof(AircraftTypeRecord, rotateAlpha) == 0x33);
static_assert(offsetof(AircraftTypeRecord, acceleration) == 0x37);
static_assert(offsetof(AircraftTypeRecord, groundHeight) == 0x3B);
static_assert(offsetof(AircraftTypeRecord, ceiling) == 0x3F);
static_assert(offsetof(AircraftTypeRecord, minSpeed) == 0x43);
static_assert(offsetof(AircraftTypeRecord, pitchRate) == 0x47);
static_assert(offsetof(AircraftTypeRecord, cornerSpeed) == 0x4B);
static_assert(offsetof(AircraftTypeRecord, unused4F) == 0x4F);
static_assert(offsetof(AircraftTypeRecord, fuel) == 0x53);
static_assert(offsetof(AircraftTypeRecord, maxSpeeds) == 0x57);
static_assert(offsetof(AircraftTypeRecord, stationLayout) == 0x5B);
static_assert(offsetof(AircraftTypeRecord, pieceKinds) == 0x5F);
static_assert(sizeof(AirfieldRecord) == 0x20);
static_assert(offsetof(AirfieldRecord, busyUntil) == 0x06);
static_assert(offsetof(AirfieldRecord, x) == 0x0A);
static_assert(offsetof(AirfieldRecord, y) == 0x0E);
static_assert(offsetof(AirfieldRecord, z) == 0x12);
static_assert(offsetof(AirfieldRecord, length) == 0x16);
static_assert(offsetof(AirfieldRecord, unused1A) == 0x1A);
static_assert(offsetof(AirfieldRecord, heading) == 0x1E);
static_assert(sizeof(WeaponTypeRecord) == 0x31);
static_assert(offsetof(WeaponTypeRecord, kind) == 0x01);
static_assert(offsetof(WeaponTypeRecord, label) == 0x05);
static_assert(offsetof(WeaponTypeRecord, name) == 0x11);
static_assert(offsetof(WeaponTypeRecord, fireInterval) == 0x1D);
static_assert(offsetof(WeaponTypeRecord, mass) == 0x1E);
static_assert(offsetof(WeaponTypeRecord, drag) == 0x22);
static_assert(offsetof(WeaponTypeRecord, pylonKind) == 0x23);
static_assert(offsetof(WeaponTypeRecord, warhead) == 0x27);
static_assert(offsetof(WeaponTypeRecord, shotKind) == 0x2D);
static_assert(offsetof(WeaponTypeRecord, shotKindHigh) == 0x2F);
static_assert(sizeof(GearContactRecord) == 14);
static_assert(offsetof(GearContactRecord, poseHeight) == 4);
static_assert(offsetof(GearContactRecord, pointX) == 8);
static_assert(sizeof(MachRowRecord<2>) == 0x14);
static_assert(sizeof(MachRowRecord<3>) == 0x1C);
static_assert(offsetof(MachRowRecord<2>, values) == 4);
static_assert(sizeof(FlightDataRecord) == 0x9C);
static_assert(offsetof(FlightDataRecord, afterburnerFuel) == 0x4);
static_assert(offsetof(FlightDataRecord, fuelFlow) == 0x8);
static_assert(offsetof(FlightDataRecord, deadEngineDrag) == 0xC);
static_assert(offsetof(FlightDataRecord, maxThrust) == 0x10);
static_assert(offsetof(FlightDataRecord, engineDrag) == 0x18);
static_assert(offsetof(FlightDataRecord, engineDragMean) == 0x20);
static_assert(offsetof(FlightDataRecord, thrust) == 0x24);
static_assert(offsetof(FlightDataRecord, meanThrust) == 0x2C);
static_assert(offsetof(FlightDataRecord, fuel) == 0x30);
static_assert(offsetof(FlightDataRecord, rpm) == 0x34);
static_assert(offsetof(FlightDataRecord, temperature) == 0x3C);
static_assert(offsetof(FlightDataRecord, engineStep) == 0x44);
static_assert(offsetof(FlightDataRecord, dragRow) == 0x50);
static_assert(offsetof(FlightDataRecord, limitRow) == 0x54);
static_assert(offsetof(FlightDataRecord, betaSideForce) == 0x58);
static_assert(offsetof(FlightDataRecord, rudderYaw) == 0x60);
static_assert(offsetof(FlightDataRecord, pitchStabilityBase) == 0x64);
static_assert(offsetof(FlightDataRecord, pitchDamping) == 0x68);
static_assert(offsetof(FlightDataRecord, groundLift) == 0x6C);
static_assert(offsetof(FlightDataRecord, groundPitch) == 0x70);
static_assert(offsetof(FlightDataRecord, aero) == 0x74);

// The aircraft type flag the spawn reads: the group's aircraft are made together, each following the one before.
inline constexpr uint32_t kAircraftTypeFlightTogether = 0x100;

inline constexpr size_t kAircraftSpeedBands = 8; // the AI's largest speed by the height's band
inline constexpr size_t kAircraftPieces = 4;     // the pieces an aircraft breaks into

// What an AI aircraft of a type flies by (AircraftTypeRecord's fields of the same names).
struct AircraftAiData
{
    uint16_t radarKind = 0;
    int32_t turnFactor = 0;
    int32_t rollRate = 0;
    int32_t climbSine = 0;
    int32_t diveSine = 0;
    int32_t rotateSpeed = 0;
    int32_t approachSpeed = 0;
    int32_t takeOffAcceleration = 0;
    int32_t brakeAcceleration = 0;
    int32_t rotateAlpha = 0;
    int32_t acceleration = 0;
    int32_t ceiling = 0;
    int32_t minSpeed = 0;
    int32_t pitchRate = 0;
    int32_t cornerSpeed = 0;
    int32_t fuel = 0;
    std::array<int16_t, kAircraftSpeedBands> maxSpeeds{};
    // The words before the table, which a height below 0 reads as its band (-8..-1: the original's slip, kept).
    std::array<int16_t, kAircraftSpeedBands> belowMaxSpeeds{};
    std::array<int16_t, kAircraftPieces> pieceKinds{};
};

struct AircraftTypeData
{
    uint32_t kind = 0;
    uint32_t flags = 0;
    std::array<char, 8> name{}; // up to its first 0 byte (the status line names its aircraft by it)
    int32_t groundHeight = 0;
    int16_t stationCount = 0; // its stations' layout's count (the picture's state words name their stores)
    AircraftAiData ai{};
};

struct AirfieldData
{
    int32_t busyUntil = 0;
    core::fixed::Vector3i position{};
    int32_t length = 0;
    int16_t heading = 0;
};

struct WeaponTypeData
{
    bool present = false; // the table's address is not 0
    uint32_t kind = 0;
    uint8_t drag = 0;
    int32_t pylonKind = 0;
    int16_t shotKind = 0;      // as 16 bits (guns, rockets)
    int32_t shotKindWhole = 0; // the same 2 bytes and the 2 after them as 32 bits (bombs)
    int32_t mass = 0;          // kg
};

struct GearContact
{
    int32_t contactHeight = 0;
    int32_t poseHeight = 0;
    core::fixed::Vector3s point{};
};

// A row of a table by Mach: its Mach number, then each value at it and its change per 0x1000 of Mach above it.
struct ThrustRow
{
    int32_t mach = 0;
    int32_t maxThrust = 0; // at military power
    int32_t maxThrustSlope = 0;
    int32_t afterburnerThrust = 0;
    int32_t afterburnerThrustSlope = 0;
};

struct DragRow
{
    int32_t mach = 0;
    int32_t zeroLiftDrag = 0;
    int32_t zeroLiftDragSlope = 0;
    int32_t liftSlope = 0;
    int32_t liftSlopeSlope = 0;
    int32_t inducedDrag = 0;
    int32_t inducedDragSlope = 0;
};

struct LimitRow
{
    int32_t mach = 0;
    int32_t rollGain = 0;
    int32_t rollGainSlope = 0;
    int32_t alphaLimit = 0;
    int32_t alphaLimitSlope = 0;
};

// What a moving part adds at its full travel.
struct SwitchEffect
{
    int32_t drag = 0;
    int32_t lift = 0;
    int32_t pitchMoment = 0;
};

// The player's flight model's tables, constants and the state its engines start a first flight with.
struct FlightModelTables
{
    std::array<ThrustRow, kThrustRows> thrustRows{};
    std::array<DragRow, kDragRows> dragRows{};
    std::array<LimitRow, kLimitRows> limitRows{};
    std::array<SwitchEffect, kSwitchEffects> switchEffects{};
    int32_t emptyMass = 0;      // << 12, in 4 kg units
    int32_t areaFactor = 0;     // the dynamic pressure times it is the pressure on the wing
    int32_t groundAlphaMax = 0; // the largest angle of attack on the wheels
    // The engines before any flight.
    size_t thrustRow = 0; // the thrust table's row they start from
    int32_t afterburnerFuel = 0;
    int32_t fuelFlow = 0;
    int32_t deadEngineDrag = 0;
    std::array<int32_t, 2> engineDrag{};
    int32_t engineDragMean = 0;
    std::array<int32_t, 2> engineThrust{};
    int32_t meanThrust = 0;
    std::array<int32_t, 2> rpm{};
    std::array<int32_t, 2> temperature{};
    // The aerodynamics' constants.
    int32_t betaSideForce = 0;
    int32_t rudderYaw = 0;
    int32_t pitchStabilityBase = 0;
    int32_t pitchDamping = 0;
    int32_t groundLift = 0;
    int32_t groundPitch = 0;
};

// A level of the pictures' pacing: the period from one picture to the next, and when to go a level faster: more than
// `times` pictures in a row with more than `spare` ms left.
struct FrameLevel
{
    int32_t period = 0;
    int32_t spare = 0;
    int32_t times = 0;
};

// A mode of an AI aircraft's radar (or, without one, of its pilot's eyes): how often it looks, and how wide (the cosine
// off its nose, 2.14) and far (the distance >> 8) it finds a target and then keeps it locked.
struct AiRadarMode
{
    int32_t period = 0; // the steps from one look to the next while nothing is locked
    int16_t searchCosine = 0;
    int16_t trackCosine = 0;
    int16_t searchRange = 0;
    int16_t trackRange = 0;
};

// How an ejection seat (or its parachute) moves: its rocket's push and steps, then its drag.
struct SeatMotion
{
    int32_t thrust = 0;      // along its up axis, on the velocity << 14 each step
    int32_t rocketSteps = 0; // the steps the rocket burns
    int16_t drag = 0;        // of 0x4000 a step
};

struct SimTables
{
    std::array<AircraftTypeData, kAircraftTypes> aircraftTypes{};
    std::array<AirfieldData, kAirfieldSlots> airfields{}; // the six slots
    AirfieldData olderAirfield{};                         // the sixth slot of the files below FM15
    std::array<WeaponTypeData, kWeaponTypes> weaponTypes{};
    GearContact gearContact{};
    std::array<int16_t, kSwitchParts> switchTravel{}; // each moving part's whole travel
    // The kinds a model shows for its side, by the side (none where the file does not hold them): an aircraft's
    // state words 10 and 11 (tables 0 and 1), a ground unit's word after its antennae (table 2).
    std::array<std::array<int16_t, 8>, 3> sideKinds{};
    uint32_t cloudGenerator = 0;
    std::array<uint32_t, kCloudKinds> cloudKinds{};
    // Where the T key's two smoke trails follow the player's aircraft, in its axes (world units: x, y, z of 16 bits).
    std::array<core::fixed::Vector3s, 2> smokeOffsets{};
    // The player's engines' nozzles in its axes (world units), the left and the right: where a burning engine's trail
    // is.
    std::array<core::fixed::Vector3s, 2> engineNozzles{};
    // The points of the player's aircraft the collision check moves against the other objects' boxes, in its axes.
    std::array<core::fixed::Vector3s, 5> collisionPoints{};
    std::array<SeatMotion, 2> seatMotions{}; // the ejection seat's, its parachute's
    std::array<AiRadarMode, kAiRadarModes> aiRadarModes{};
    FlightModelTables flight{};
    WeatherRecord atmosphere{}; // the atmosphere of a flight without a weather record
    std::array<FrameLevel, kFrameLevels> frameLevels{};
    uint32_t fastTimeStep = 0; // ms
};

// The tables from the bytes of FSIM.LBB; nothing when the file is not a PE file holding them all (an address of a
// slot outside the image included, an aircraft type's speeds or pieces among them).
std::optional<SimTables> readSimTables(std::span<const uint8_t> fsim);

} // namespace reborn::data
