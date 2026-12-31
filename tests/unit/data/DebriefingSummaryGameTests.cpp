// The summary of the original's own debriefings recorded on this machine (REBORN_TRACES_DIR, debriefing.md "Tests"),
// its numbers against counts made straight over the events, each by its definition and none by the summary's way.
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/Debriefing.h"
#include "data/DebriefingSummary.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace reborn::data;

#if defined(REBORN_TRACES_DIR_STRING)
namespace
{
std::vector<uint8_t> bytesOf(const std::filesystem::path& path)
{
    std::vector<uint8_t> bytes;

    if (std::FILE* file = std::fopen(path.string().c_str(), "rb"))
    {
        std::array<uint8_t, 4096> part{};

        while (const size_t got = std::fread(part.data(), 1, part.size(), file))
        {
            bytes.insert(bytes.end(), part.begin(), part.begin() + static_cast<std::ptrdiff_t>(got));
        }

        std::fclose(file);
    }

    return bytes;
}

// A recording stopped in the end dialog has no events' length ("FM10" stands there): given here.
void giveLength(std::vector<uint8_t>& file)
{
    const size_t title = 4 + 2 + sizeof(MissionHeadRecord);

    if (file.size() < title + 2)
    {
        return;
    }

    const size_t at = title + 2 + (file[title] | (static_cast<size_t>(file[title + 1]) << 8)) + 2;

    if (file.size() < at + 4 || file[at] != 'F' || file[at + 1] != 'M')
    {
        return;
    }

    const size_t events = (file.size() - at - 4) / sizeof(DebriefingEvent);
    const uint32_t length = static_cast<uint32_t>(4 + events * sizeof(DebriefingEvent));

    for (size_t i = 0; i < 4; ++i)
    {
        file[at + i] = static_cast<uint8_t>(length >> (8 * i));
    }
}

bool flies(const DebriefingEvent& e)
{
    return e.objectClass == kDebriefPlayer || e.objectClass == kDebriefAiAircraft;
}

bool isShot(const DebriefingEvent& e)
{
    return e.objectClass == kDebriefMissile || e.objectClass == kDebriefBomb || e.objectClass == kDebriefShell;
}
} // namespace

TEST_CASE("debriefing summary: the recorded debriefings, counted another way")
{
    const std::filesystem::path root = REBORN_TRACES_DIR_STRING;
    size_t files = 0;
    size_t most = 0;
    auto summary = std::make_unique<DebriefingSummary>();

    for (const char* folder : {"debriefings", "m6g/debriefings", "m6g-live/debriefings"})
    {
        if (!std::filesystem::is_directory(root / folder))
        {
            continue;
        }

        for (const auto& entry : std::filesystem::directory_iterator(root / folder))
        {
            if (entry.path().extension() != ".tmp")
            {
                continue;
            }

            const std::string name = entry.path().filename().string();

            CAPTURE(name);

            std::vector<uint8_t> file = bytesOf(entry.path());

            giveLength(file);

            DebriefingReader reader;

            REQUIRE(reader.open(file));

            std::vector<DebriefingEvent> events;

            for (size_t i = 0; i < reader.eventCount(); ++i)
            {
                events.push_back(reader.event(i));
            }

            ++files;

            // By their definitions. No id comes twice in these files.
            std::set<uint16_t> own;     // the player's weapons
            std::set<uint16_t> ownHit;  // of them those that did damage
            std::set<uint16_t> lost;    // aircraft destroyed or gone off
            std::set<uint16_t> scarred; // aircraft damaged
            std::set<uint16_t> guided;
            std::set<uint16_t> groundGone; // ground objects with an id
            std::set<uint16_t> groundHurt;
            size_t noIdGone = 0;
            size_t noIdHurt = 0;
            uint16_t player = 0;

            for (const DebriefingEvent& e : events)
            {
                player = e.objectClass == kDebriefPlayer ? e.id : player;
            }

            for (const DebriefingEvent& e : events)
            {
                if ((e.what & kDebriefAdded) != 0 && isShot(e))
                {
                    if (e.value == player)
                    {
                        own.insert(e.id);
                    }

                    if (e.objectClass == kDebriefMissile)
                    {
                        guided.insert(e.id);
                    }
                }
            }

            for (const DebriefingEvent& e : events)
            {
                const bool damage = (e.what & (kDebriefDamaged | kDebriefDestroyed)) != 0;

                if (damage && own.contains(e.value))
                {
                    ownHit.insert(e.value);
                }

                if (flies(e) && (e.what & (kDebriefDestroyed | kDebriefExploded)) != 0)
                {
                    lost.insert(e.id);
                }

                if (flies(e) && (e.what & kDebriefDamaged) != 0)
                {
                    scarred.insert(e.id);
                }

                if ((e.what & kDebriefHitAround) != 0)
                {
                    const bool gone = (e.what & kDebriefDestroyed) != 0;

                    if (e.id == 0)
                    {
                        ++(gone ? noIdGone : noIdHurt);
                    }
                    else
                    {
                        (gone ? groundGone : groundHurt).insert(e.id);
                    }
                }
            }

            const auto without = [](const std::set<uint16_t>& all, const std::set<uint16_t>& these)
            {
                return static_cast<size_t>(
                    std::count_if(all.begin(), all.end(), [&](uint16_t id) { return !these.contains(id); }));
            };

            summary->make(events, nullptr, nullptr);
            CHECK(summary->leftOut() == 0);

            size_t fired = 0;
            size_t hit = 0;

            for (const DebriefingWeapon& weapon : summary->weapons())
            {
                fired += weapon.fired;
                hit += weapon.hit;
            }

            CHECK(fired == own.size());
            CHECK(hit == ownHit.size());

            DebriefingLoss air;
            DebriefingLoss ground;

            for (size_t side = 0; side < kDebriefingSides; ++side)
            {
                for (size_t group = 0; group < kDebriefingLossGroups; ++group)
                {
                    const DebriefingLoss& loss = summary->loss(side, static_cast<DebriefingGroup>(group));
                    DebriefingLoss& into = group == 0 ? air : ground;

                    into.destroyed += loss.destroyed;
                    into.damaged += loss.damaged;
                }
            }

            CHECK(air.destroyed == lost.size());
            CHECK(air.damaged == without(scarred, lost));
            CHECK(ground.destroyed == noIdGone + groundGone.size());
            CHECK(ground.damaged == noIdHurt + without(groundHurt, groundGone));

            size_t told = 0;
            uint32_t before = 0;

            for (const DebriefingLine& line : summary->lines())
            {
                told +=
                    line.what == DebriefingLine::What::Fired && line.weaponClass == kDebriefMissile ? line.count : 0;
                CHECK(before <= line.clock);
                before = line.clock;
            }

            CHECK(told == guided.size());
            most = std::max(most, summary->lines().size());
        }
    }

    MESSAGE(files << " recorded debriefings, at most " << most << " lines");
    CHECK((files != 0 || !std::filesystem::is_directory(root / "debriefings")));
}
#endif
