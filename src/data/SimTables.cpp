#include "data/SimTables.h"

#include "data/PeImage.h"

#include <bit>

namespace reborn::data
{

namespace
{
// A packed record at an address of the image, or nothing.
template <typename Record>
std::optional<Record> recordAt(const PeImage& image, uint32_t address)
{
    const std::optional<std::span<const uint8_t>> bytes = image.bytesAt(address, static_cast<uint32_t>(sizeof(Record)));

    if (!bytes)
    {
        return std::nullopt;
    }

    std::array<uint8_t, sizeof(Record)> plain{};

    for (size_t i = 0; i < plain.size(); ++i)
    {
        plain[i] = (*bytes)[i];
    }

    return std::bit_cast<Record>(plain);
}

std::optional<uint32_t> wordAt(const PeImage& image, uint32_t address)
{
    const std::optional<std::span<const uint8_t>> bytes = image.bytesAt(address, 4);

    if (!bytes)
    {
        return std::nullopt;
    }

    return static_cast<uint32_t>((*bytes)[0]) | static_cast<uint32_t>((*bytes)[1]) << 8 |
           static_cast<uint32_t>((*bytes)[2]) << 16 | static_cast<uint32_t>((*bytes)[3]) << 24;
}

std::optional<AirfieldData> airfieldAt(const PeImage& image, uint32_t address)
{
    const std::optional<AirfieldRecord> record = recordAt<AirfieldRecord>(image, address);

    if (!record)
    {
        return std::nullopt;
    }

    AirfieldData airfield;

    airfield.busyUntil = record->busyUntil;
    airfield.position = {record->x, record->y, record->z};
    airfield.length = record->length;
    airfield.heading = record->heading;

    return airfield;
}

// The rows of a table by Mach, one after another from its place.
template <size_t Pairs, typename Row, size_t Count>
bool readMachRows(const PeImage& image, uint32_t address, std::array<Row, Count>& rows)
{
    for (size_t i = 0; i < Count; ++i)
    {
        const std::optional<MachRowRecord<Pairs>> record =
            recordAt<MachRowRecord<Pairs>>(image, address + static_cast<uint32_t>(i * sizeof(MachRowRecord<Pairs>)));

        if (!record)
        {
            return false;
        }

        std::array<int32_t, 1 + 2 * Pairs> values{};

        values[0] = record->mach;

        for (size_t j = 0; j < 2 * Pairs; ++j)
        {
            values[1 + j] = record->values[j];
        }

        rows[i] = std::bit_cast<Row>(values);
    }

    return true;
}

std::optional<int32_t> intAt(const PeImage& image, uint32_t address)
{
    const std::optional<uint32_t> word = wordAt(image, address);

    if (!word)
    {
        return std::nullopt;
    }

    return static_cast<int32_t>(*word);
}

bool readFlightModelTables(const PeImage& image, FlightModelTables& flight)
{
    if (!readMachRows<2>(image, kThrustTableAddress, flight.thrustRows) ||
        !readMachRows<3>(image, kDragTableAddress, flight.dragRows) ||
        !readMachRows<2>(image, kLimitTableAddress, flight.limitRows))
    {
        return false;
    }

    for (size_t i = 0; i < kSwitchEffects; ++i)
    {
        const uint32_t at = kSwitchEffectsAddress + static_cast<uint32_t>(i * 12);
        const std::optional<int32_t> drag = intAt(image, at);
        const std::optional<int32_t> lift = intAt(image, at + 4);
        const std::optional<int32_t> moment = intAt(image, at + 8);

        if (!drag || !lift || !moment)
        {
            return false;
        }

        flight.switchEffects[i] = {*drag, *lift, *moment};
    }

    const std::optional<int32_t> emptyMass = intAt(image, kEmptyMassAddress);
    const std::optional<int32_t> areaFactor = intAt(image, kEmptyMassAddress + 4);
    const std::optional<int32_t> groundAlphaMax = intAt(image, kGroundAlphaMaxAddress);
    const std::optional<FlightDataRecord> data = recordAt<FlightDataRecord>(image, kFlightDataAddress);

    if (!emptyMass || !areaFactor || !groundAlphaMax || !data)
    {
        return false;
    }

    // The engines' first row is an address in the thrust table.
    const uint32_t row = data->thrustRow - kThrustTableAddress;

    if (data->thrustRow < kThrustTableAddress || row % sizeof(MachRowRecord<2>) != 0 ||
        row / sizeof(MachRowRecord<2>) >= kThrustRows)
    {
        return false;
    }

    flight.emptyMass = *emptyMass;
    flight.areaFactor = *areaFactor;
    flight.groundAlphaMax = *groundAlphaMax;
    flight.thrustRow = row / sizeof(MachRowRecord<2>);
    flight.afterburnerFuel = data->afterburnerFuel;
    flight.fuelFlow = data->fuelFlow;
    flight.deadEngineDrag = data->deadEngineDrag;
    flight.engineDrag = data->engineDrag;
    flight.engineDragMean = data->engineDragMean;
    flight.engineThrust = data->thrust;
    flight.meanThrust = data->meanThrust;
    flight.rpm = data->rpm;
    flight.temperature = data->temperature;
    flight.betaSideForce = data->betaSideForce;
    flight.rudderYaw = data->rudderYaw;
    flight.pitchStabilityBase = data->pitchStabilityBase;
    flight.pitchDamping = data->pitchDamping;
    flight.groundLift = data->groundLift;
    flight.groundPitch = data->groundPitch;

    return true;
}
} // namespace

std::optional<SimTables> readSimTables(std::span<const uint8_t> fsim)
{
    const std::optional<PeImage> image = PeImage::parse(fsim);

    if (!image)
    {
        return std::nullopt;
    }

    SimTables tables;

    for (size_t i = 0; i < kAircraftTypes; ++i)
    {
        const std::optional<AircraftTypeRecord> record = recordAt<AircraftTypeRecord>(
            *image, kAircraftTypesAddress + static_cast<uint32_t>(i * sizeof(AircraftTypeRecord)));

        if (!record)
        {
            return std::nullopt;
        }

        // The count of its stations' layout (its first word; a layout that does not read: none).
        const std::optional<int16_t> stations =
            record->stationLayout != 0 ? recordAt<int16_t>(*image, record->stationLayout) : std::nullopt;
        const std::optional<std::array<int16_t, kAircraftSpeedBands>> maxSpeeds =
            recordAt<std::array<int16_t, kAircraftSpeedBands>>(*image, record->maxSpeeds);
        const std::optional<std::array<int16_t, kAircraftSpeedBands>> belowMaxSpeeds =
            recordAt<std::array<int16_t, kAircraftSpeedBands>>(
                *image, record->maxSpeeds - static_cast<uint32_t>(kAircraftSpeedBands * sizeof(int16_t)));
        const std::optional<std::array<int16_t, kAircraftPieces>> pieceKinds =
            recordAt<std::array<int16_t, kAircraftPieces>>(*image, record->pieceKinds);

        if (!maxSpeeds || !belowMaxSpeeds || !pieceKinds)
        {
            return std::nullopt;
        }

        AircraftTypeData& type = tables.aircraftTypes[i];

        type.kind = record->kind;
        type.flags = record->flags;
        type.name = record->name;
        type.groundHeight = record->groundHeight;
        type.stationCount = stations ? *stations : int16_t{0};

        AircraftAiData& ai = type.ai;

        ai.radarKind = record->radarKind;
        ai.turnFactor = record->turnFactor;
        ai.rollRate = record->rollRate;
        ai.climbSine = record->climbSine;
        ai.diveSine = record->diveSine;
        ai.rotateSpeed = record->rotateSpeed;
        ai.approachSpeed = record->approachSpeed;
        ai.takeOffAcceleration = record->takeOffAcceleration;
        ai.brakeAcceleration = record->brakeAcceleration;
        ai.rotateAlpha = record->rotateAlpha;
        ai.acceleration = record->acceleration;
        ai.ceiling = record->ceiling;
        ai.minSpeed = record->minSpeed;
        ai.pitchRate = record->pitchRate;
        ai.cornerSpeed = record->cornerSpeed;
        ai.fuel = record->fuel;
        ai.maxSpeeds = *maxSpeeds;
        ai.belowMaxSpeeds = *belowMaxSpeeds;
        ai.pieceKinds = *pieceKinds;
    }

    for (size_t i = 0; i < kAirfieldSlots; ++i)
    {
        const std::optional<uint32_t> address = wordAt(*image, kAirfieldSlotsAddress + static_cast<uint32_t>(i * 4));
        const std::optional<AirfieldData> airfield = address ? airfieldAt(*image, *address) : std::nullopt;

        if (!airfield)
        {
            return std::nullopt;
        }

        tables.airfields[i] = *airfield;
    }

    const std::optional<AirfieldData> older = airfieldAt(*image, kOlderAirfieldAddress);

    if (!older)
    {
        return std::nullopt;
    }

    tables.olderAirfield = *older;

    for (size_t i = 0; i < kWeaponTypes; ++i)
    {
        const std::optional<uint32_t> address = wordAt(*image, kWeaponTypesAddress + static_cast<uint32_t>(i * 4));

        if (!address)
        {
            return std::nullopt;
        }

        if (*address == 0)
        {
            continue;
        }

        const std::optional<WeaponTypeRecord> record = recordAt<WeaponTypeRecord>(*image, *address);

        if (!record)
        {
            return std::nullopt;
        }

        WeaponTypeData& weapon = tables.weaponTypes[i];

        weapon.present = true;
        weapon.kind = record->kind;
        weapon.mass = record->mass;
        weapon.drag = record->drag;
        weapon.pylonKind = record->pylonKind;
        weapon.shotKind = record->shotKind;
        weapon.shotKindWhole = static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint16_t>(record->shotKind)) |
                                                    static_cast<uint32_t>(record->shotKindHigh) << 16);
    }

    const std::optional<GearContactRecord> gear = recordAt<GearContactRecord>(*image, kGearContactAddress);
    const std::optional<std::span<const uint8_t>> travel = image->bytesAt(kSwitchTravelAddress, 2 * kSwitchParts);
    const std::optional<uint32_t> clouds = wordAt(*image, kCloudGeneratorAddress);

    if (!gear || !travel || !clouds)
    {
        return std::nullopt;
    }

    tables.gearContact = {gear->contactHeight, gear->poseHeight, {gear->pointX, gear->pointY, gear->pointZ}};

    for (size_t i = 0; i < kSwitchParts; ++i)
    {
        tables.switchTravel[i] = static_cast<int16_t>((*travel)[2 * i] | (*travel)[2 * i + 1] << 8);
    }

    tables.cloudGenerator = *clouds;

    for (size_t t = 0; t < tables.sideKinds.size(); ++t)
    {
        for (size_t i = 0; i < tables.sideKinds[t].size(); ++i)
        {
            const std::optional<int16_t> kind =
                recordAt<int16_t>(*image, kSideKindsAddress + static_cast<uint32_t>(16 * t + 2 * i));

            tables.sideKinds[t][i] = kind ? *kind : int16_t{0};
        }
    }

    for (size_t i = 0; i < tables.smokeOffsets.size(); ++i)
    {
        const std::optional<std::span<const uint8_t>> bytes =
            image->bytesAt(kSmokeOffsetsAddress + static_cast<uint32_t>(8 * i), 6);

        if (!bytes)
        {
            return std::nullopt;
        }

        const auto word = [&bytes](size_t at) { return static_cast<int16_t>((*bytes)[at] | (*bytes)[at + 1] << 8); };

        tables.smokeOffsets[i] = {word(0), word(2), word(4)};
    }

    for (size_t i = 0; i < tables.engineNozzles.size(); ++i)
    {
        const std::optional<std::span<const uint8_t>> bytes =
            image->bytesAt(kEngineNozzlesAddress + static_cast<uint32_t>(6 * i), 6);

        if (!bytes)
        {
            return std::nullopt;
        }

        const auto word = [&bytes](size_t at) { return static_cast<int16_t>((*bytes)[at] | (*bytes)[at + 1] << 8); };

        tables.engineNozzles[i] = {word(0), word(2), word(4)};
    }

    for (size_t i = 0; i < tables.seatMotions.size(); ++i)
    {
        const uint32_t at = kSeatMotionsAddress + static_cast<uint32_t>(0x10 * i);
        const std::optional<std::span<const uint8_t>> bytes = image->bytesAt(at, 10);

        if (!bytes)
        {
            return std::nullopt;
        }

        const auto byte = [&bytes](size_t n) { return static_cast<uint32_t>((*bytes)[n]); };
        const auto wide = [&byte](size_t n)
        { return static_cast<int32_t>(byte(n) | byte(n + 1) << 8 | byte(n + 2) << 16 | byte(n + 3) << 24); };

        tables.seatMotions[i] = {wide(0), wide(4), static_cast<int16_t>(byte(8) | byte(9) << 8)};
    }

    for (size_t i = 0; i < tables.aiRadarModes.size(); ++i)
    {
        const std::optional<AiRadarModeRecord> mode = recordAt<AiRadarModeRecord>(
            *image, kAiRadarModesAddress + static_cast<uint32_t>(i * sizeof(AiRadarModeRecord)));

        if (!mode)
        {
            return std::nullopt;
        }

        tables.aiRadarModes[i] = {mode->period, mode->searchCosine, mode->trackCosine, mode->searchRange,
                                  mode->trackRange};
    }

    for (size_t i = 0; i < tables.collisionPoints.size(); ++i)
    {
        const std::optional<std::span<const uint8_t>> bytes =
            image->bytesAt(kCollisionPointsAddress + static_cast<uint32_t>(6 * i), 6);

        if (!bytes)
        {
            return std::nullopt;
        }

        const auto word = [&bytes](size_t at) { return static_cast<int16_t>((*bytes)[at] | (*bytes)[at + 1] << 8); };

        tables.collisionPoints[i] = {word(0), word(2), word(4)};
    }

    for (size_t i = 0; i < kCloudKinds; ++i)
    {
        const std::optional<uint32_t> kind = wordAt(*image, kCloudKindsAddress + static_cast<uint32_t>(i * 4));

        if (!kind)
        {
            return std::nullopt;
        }

        tables.cloudKinds[i] = *kind;
    }

    if (!readFlightModelTables(*image, tables.flight))
    {
        return std::nullopt;
    }

    const std::optional<WeatherRecord> atmosphere = recordAt<WeatherRecord>(*image, kAtmosphereAddress);

    if (!atmosphere)
    {
        return std::nullopt;
    }

    tables.atmosphere = *atmosphere;

    for (size_t i = 0; i < kFrameLevels; ++i)
    {
        const uint32_t at = kFrameLevelsAddress + static_cast<uint32_t>(i * 12);
        const std::optional<int32_t> period = intAt(*image, at);
        const std::optional<int32_t> spare = intAt(*image, at + 4);
        const std::optional<int32_t> times = intAt(*image, at + 8);

        if (!period || !spare || !times)
        {
            return std::nullopt;
        }

        tables.frameLevels[i] = {*period, *spare, *times};
    }

    const std::optional<uint32_t> fastTimeStep = wordAt(*image, kFastTimeStepAddress);

    if (!fastTimeStep)
    {
        return std::nullopt;
    }

    tables.fastTimeStep = *fastTimeStep;

    return tables;
}

} // namespace reborn::data
