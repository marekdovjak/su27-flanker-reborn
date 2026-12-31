#include "data/MissionSummary.h"

#include "data/GameText.h"

namespace reborn::data
{

namespace
{
constexpr uint8_t kPilotIsPlayer = 4;     // FlightGroupRecord::pilots
constexpr uint8_t kPilotIsOther = 5;      // the player who joins a network game
constexpr uint8_t kLastTableType = 0xD;   // the aircraft types' table's last; above it a Su-27's flight model
constexpr uint32_t kStepsADay = 0x151800; // 1/16 s each

MissionStart startOf(MissionFileKind kind)
{
    return kind == MissionFileKind::Track ? MissionStart::Play : MissionStart::Fly;
}

// The wind's speed in m/s from its parts, in 1/2 m/s each (mission.md "The weather's own numbers").
uint16_t windSpeed(const WeatherRecord& weather)
{
    const int64_t x = weather.windLowX;
    const int64_t y = weather.windLowY;
    const int64_t z = weather.windLowZ;
    const int64_t square = x * x + y * y + z * z;

    // The whole number w with (2w - 1)^2 <= the square of the speed in halves < (2w + 1)^2.
    int64_t speed = 0;

    while ((2 * speed + 1) * (2 * speed + 1) <= square)
    {
        ++speed;
    }

    return static_cast<uint16_t>(speed);
}
} // namespace

uint32_t MissionSummary::minuteOfDay() const
{
    return clock % kStepsADay / (16 * 60);
}

MissionSummary summariseMission(std::span<const uint8_t> file, MissionFileKind kind)
{
    MissionSummary summary;

    summary.kind = kind;

    Mission mission;

    summary.missionError = mission.open(file, startOf(kind));

    if (summary.missionError != MissionError::None)
    {
        return summary;
    }

    summary.version = mission.version();
    summary.clock = mission.head().clock;
    summary.side = mission.head().playerSide;
    summary.titleLength =
        static_cast<uint16_t>(gameTextToUtf8(mission.title(), GameTextLines::One, summary.titleBytes));

    // The player's group: the first whose first pilot is the player in a type the player can fly (sim.md "The player's
    // aircraft"); its side is the player's.
    MissionRecordCursor cursor = mission.records();
    MissionRecord record;

    while (cursor.next(record))
    {
        if (record.is(MissionRecordType::Weather))
        {
            const WeatherRecord weather = record.as<WeatherRecord>();

            summary.clouds = weather.clouds == 1;
            summary.wind = windSpeed(weather);
        }

        if (!record.is(MissionRecordType::FlightGroup))
        {
            continue;
        }

        const MissionFlightGroup group = record.flightGroup();

        if (!summary.joinable && group.group.pilots[0] == kPilotIsOther && group.group.type == 0)
        {
            summary.joinable = true;
            summary.otherSide = group.group.side;
        }

        if (summary.playerAircraft == 0 && group.group.pilots[0] == kPilotIsPlayer &&
            (group.group.type == 0 || group.group.type > kLastTableType))
        {
            summary.side = group.group.side;
            summary.playerType = group.group.type;
            summary.playerAircraft = group.aircraft();
        }
    }

    summary.state = MissionSummary::State::Sound;

    if (summary.playerAircraft == 0 && mission.recordsEnd() == MissionRecordsEnd::PastEnd)
    {
        summary.state = MissionSummary::State::RecordsLost;
    }
    else if (kind == MissionFileKind::Track)
    {
        TrackSteps steps;

        summary.trackError = mission.isTrack() ? steps.open(file, mission.stepsOffset()) : TrackError::NoRecords;

        if (summary.trackError == TrackError::None)
        {
            summary.trackSteps = steps.lastStep();
        }
        else
        {
            summary.state = MissionSummary::State::NoTrackRecords;
        }
    }

    return summary;
}

namespace
{
bool plainSides_ = false;
}

void namePlainSides(bool plain)
{
    plainSides_ = plain;
}

bool plainSides()
{
    return plainSides_;
}

std::string_view missionSideName(uint8_t side, uint8_t own)
{
    if (plainSides_ && side != 0 && side <= Mission::kMaxSide)
    {
        // The others are told apart by their order, as a list to choose from needs it.
        constexpr std::array<std::string_view, Mission::kMaxSide> kOthers{"Enemy", "Enemy 2", "Enemy 3", "Enemy 4"};

        return side == own ? std::string_view("Friend") : kOthers[side - (own != 0 && side > own ? 2u : 1u)];
    }

    constexpr std::array<std::string_view, Mission::kMaxSide + 1> kNames{"Unknown", "Russia", "Ukraine", "USA",
                                                                         "Turkey"};

    return kNames[side < kNames.size() ? side : 0];
}

std::string_view missionSummaryProblem(const MissionSummary& summary)
{
    switch (summary.state)
    {
    case MissionSummary::State::Sound:
        return {};
    case MissionSummary::State::Unreadable:
        return missionErrorText(summary.missionError);
    case MissionSummary::State::RecordsLost:
        return "the file is damaged: its aircraft and objects cannot be read";
    case MissionSummary::State::NoTrackRecords:
        return "the file holds no recorded flight";
    }

    return {};
}

size_t missionBriefingText(std::span<const uint8_t> file, MissionFileKind kind, std::span<char> out)
{
    Mission mission;

    if (mission.open(file, startOf(kind)) != MissionError::None)
    {
        return 0;
    }

    return gameTextToUtf8(mission.briefing(), GameTextLines::Many, out);
}

} // namespace reborn::data
